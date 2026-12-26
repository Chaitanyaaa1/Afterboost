// Afterboost - a small racing game: C++17, SDL2, OpenGL 3.3 core.
#include <SDL.h>
#include "gl.h"
#include "assets.h"
#include "car_model.h"
#include "frontend.h"
#include "scenery.h"
#include "shaders.h"
#include "ui_type.h"
#include "vehicle_detail.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

// ============================================================ GL helpers
static GLuint compile(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, sizeof log, nullptr, log); std::fprintf(stderr, "Shader error:\n%s\n", log); std::exit(1); }
    return s;
}
static GLuint program(const char* vs, const char* fs, bool sky = false) {
    GLuint p = glCreateProgram();
    GLuint a = compile(GL_VERTEX_SHADER, std::string(GLSL_HEAD) + vs);
    GLuint b = compile(GL_FRAGMENT_SHADER, std::string(GLSL_HEAD) + (sky ? GLSL_SKY : "") + fs);
    glAttachShader(p, a); glAttachShader(p, b); glLinkProgram(p);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, nullptr, log); std::fprintf(stderr, "Link error:\n%s\n", log); std::exit(1); }
    glDeleteShader(a); glDeleteShader(b);
    return p;
}
static GLint U(GLuint p, const char* n) { return glGetUniformLocation(p, n); }
static void setM(GLuint p, const char* n, const M4& m) { glUniformMatrix4fv(U(p, n), 1, 0, m.m); }
static void set3(GLuint p, const char* n, const V3& v) { glUniform3f(U(p, n), v.x, v.y, v.z); }
static void set1i(GLuint p, const char* n, int v) { glUniform1i(U(p, n), v); }
static void set1f(GLuint p, const char* n, float v) { glUniform1f(U(p, n), v); }
static void bindTex(int unit, GLenum target, GLuint tex) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(target, tex); }

static GLuint texture2D(int w, int h, GLint internal, GLenum format, GLenum type, const void* data, GLint filter, GLint wrap) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_NEAREST ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    return t;
}

struct Target {
    GLuint fbo = 0, color = 0, depth = 0; int w = 0, h = 0;
    void create(int W, int H, bool wantColor, bool wantDepth, bool mips = false) {
        destroy(); w = std::max(1, W); h = std::max(1, H);
        glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        if (wantColor) {
            color = texture2D(w, h, GL_RGBA16F, GL_RGBA, GL_FLOAT, nullptr, GL_LINEAR, GL_CLAMP_TO_EDGE);
            if (mips) { glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); }
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
        } else { glDrawBuffer(GL_NONE_); glReadBuffer(GL_NONE_); }
        if (wantDepth) {
            depth = texture2D(w, h, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr, GL_NEAREST, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { std::fprintf(stderr, "Framebuffer incomplete\n"); std::exit(1); }
    }
    void bind() const { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, w, h); }
    void destroy() {
        if (fbo) glDeleteFramebuffers(1, &fbo);
        if (color) glDeleteTextures(1, &color);
        if (depth) glDeleteTextures(1, &depth);
        fbo = color = depth = 0;
    }
};

struct MultisampleTarget {
    GLuint fbo = 0, buffers[2] = {0,0};
    void destroy() {
        if (fbo) {
            glDeleteFramebuffers(1,&fbo);
            glDeleteRenderbuffers(2,buffers);
            fbo = 0;
        }
    }
    void create(int w, int h) {
        GLint samples = 0;
        glGetIntegerv(GL_MAX_SAMPLES,&samples);
        samples = std::min(samples,4);
        if (samples < 2) return;
        glGenFramebuffers(1,&fbo); glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glGenRenderbuffers(2,buffers);
        const GLenum formats[] = {GL_RGBA16F,GL_DEPTH_COMPONENT24};
        const GLenum attachments[] = {GL_COLOR_ATTACHMENT0,GL_DEPTH_ATTACHMENT};
        for (int i=0; i<2; i++) {
            glBindRenderbuffer(GL_RENDERBUFFER,buffers[i]);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,formats[i],w,h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,attachments[i],GL_RENDERBUFFER,buffers[i]);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) destroy();
        glBindRenderbuffer(GL_RENDERBUFFER,0);
    }
    void resolve(const Target& target) const {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,target.fbo);
        glBlitFramebuffer(0,0,target.w,target.h,0,0,target.w,target.h,GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }
};

// ============================================================ instanced batches
struct Instance { M4 model; float color[4]; };
enum Finish { Textured, ClearCoat, TintedGlass, Rubber, LicencePlate, Windscreen,
              CurtainFacade, PunchedFacade, ShopFacade, Water, Strata, Snowline };
struct Material { int tex; float rough, metal, uvScale; bool worldUV, wet, ground; Finish finish = Textured; };
struct Batch {
    GLuint vao = 0, vbo = 0, ebo = 0, ibo = 0;
    int indices = 0;
    std::vector<Instance> inst;
    Material mat{};

    void add(const M4& m, V3 color = V3(1, 1, 1), float emissive = 0) { inst.push_back({m, {color.x, color.y, color.z, emissive}}); }

    void create(const Mesh& mesh, const Material& m) {
        mat = m; indices = (int)mesh.i.size();
        glGenVertexArrays(1, &vao); glBindVertexArray(vao);
        glGenBuffers(1, &vbo); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, mesh.v.size() * sizeof(Vertex), mesh.v.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &ebo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.i.size() * 4, mesh.i.data(), GL_STATIC_DRAW);
        auto attr = [](int loc, int n, size_t stride, size_t off, int divisor) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, n, GL_FLOAT, 0, (GLsizei)stride, reinterpret_cast<const void*>(off));
            glVertexAttribDivisor(loc, divisor);
        };
        attr(0, 3, sizeof(Vertex), offsetof(Vertex, p), 0);
        attr(1, 3, sizeof(Vertex), offsetof(Vertex, n), 0);
        attr(2, 2, sizeof(Vertex), offsetof(Vertex, uv), 0);
        glGenBuffers(1, &ibo); glBindBuffer(GL_ARRAY_BUFFER, ibo);
        for (int c = 0; c < 4; c++) attr(4 + c, 4, sizeof(Instance), c * 16, 1);
        attr(8, 4, sizeof(Instance), offsetof(Instance, color), 1);
        glBindVertexArray(0);
    }
    void upload(GLenum usage) {
        glBindBuffer(GL_ARRAY_BUFFER, ibo);
        glBufferData(GL_ARRAY_BUFFER, inst.size() * sizeof(Instance), inst.data(), usage);
    }
    void destroy() {
        GLuint buffers[] = {vbo, ebo, ibo};
        glDeleteBuffers(3,buffers);
        glDeleteVertexArrays(1,&vao);
        vao = vbo = ebo = ibo = 0;
        inst.clear();
    }
    void draw() const {
        if (inst.empty()) return;
        glBindVertexArray(vao);
        glDrawElementsInstanced(GL_TRIANGLES, indices, GL_UNSIGNED_INT, nullptr, (GLsizei)inst.size());
    }
};

// ============================================================ HUD
struct Hud {
    struct HV { float x, y, r, g, b, a; };
    std::vector<HV> v; GLuint vao = 0, vbo = 0, prog = 0;
    void init() {
        prog = program(HUD_VS, HUD_FS);
        glGenVertexArrays(1, &vao); glBindVertexArray(vao);
        glGenBuffers(1, &vbo); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, sizeof(HV), nullptr);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, 0, sizeof(HV), reinterpret_cast<const void*>(8));
    }
    void tri(V2 a, V2 b, V2 c, const float* col) {
        for (V2 p : {a, b, c}) v.push_back({p.x, p.y, col[0], col[1], col[2], col[3]});
    }
    void rect(float x, float y, float w, float h, const float* c) {
        tri({x, y}, {x + w, y}, {x + w, y + h}, c); tri({x, y}, {x + w, y + h}, {x, y + h}, c);
    }
    void circle(float x, float y, float r, const float* c, int sides = 16) {
        for (int i = 0; i < sides; i++) {
            float a = i * 2 * PI / sides, b = (i + 1) * 2 * PI / sides;
            tri({x, y}, {x + std::cos(a) * r, y + std::sin(a) * r}, {x + std::cos(b) * r, y + std::sin(b) * r}, c);
        }
    }
    void line(V2 a, V2 b, float w, const float* c) {
        float dx = b.x - a.x, dy = b.y - a.y, l = std::sqrt(dx * dx + dy * dy);
        if (l < 1e-4f) return;
        float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
        tri({a.x + nx, a.y + ny}, {a.x - nx, a.y - ny}, {b.x - nx, b.y - ny}, c);
        tri({a.x + nx, a.y + ny}, {b.x - nx, b.y - ny}, {b.x + nx, b.y + ny}, c);
    }
    void ring(float x, float y, float r, float w, const float* c) {
        for (int i = 0; i < 48; i++) {
            float a = i * 2 * PI / 48, b = (i + 1) * 2 * PI / 48;
            line({x + std::cos(a) * r, y + std::sin(a) * r}, {x + std::cos(b) * r, y + std::sin(b) * r}, w, c);
        }
    }
    void neonRing(float x, float y, float r, float u, const float* color, bool glow) {
        if (glow) {
            float halo[] = {color[0], color[1], color[2], 0.09f};
            ring(x, y, r, 11 * u, halo); halo[3] = 0.19f; ring(x, y, r, 5 * u, halo);
        }
        for (int i=0; i<64; i++) {
            float a=i*2*PI/64, b=(i+1)*2*PI/64;
            stroke({x+std::cos(a)*r,y+std::sin(a)*r},{x+std::cos(b)*r,y+std::sin(b)*r},1.2f*u,color);
        }
    }
    void stroke(V2 a,V2 b,float weight,const float* c) {
        float dx=b.x-a.x, dy=b.y-a.y, len=std::hypot(dx,dy);
        if (len<0.01f) return;
        V2 axis{dx/len,dy/len}, n{-axis.y,axis.x};
        a.x-=axis.x*weight*0.3f; a.y-=axis.y*weight*0.3f;
        b.x+=axis.x*weight*0.3f; b.y+=axis.y*weight*0.3f;
        line(a,b,weight,c);
        auto vertex = [&](V2 p,float off,float alpha) {
            v.push_back({p.x+n.x*off,p.y+n.y*off,c[0],c[1],c[2],alpha});
        };
        for (float side : {-1.f,1.f}) {
            float i = side*weight*0.5f, o = i+side*0.65f;
            vertex(a,i,c[3]); vertex(b,i,c[3]); vertex(b,o,0);
            vertex(a,i,c[3]); vertex(b,o,0); vertex(a,o,0);
        }
    }
    void flush(int w, int h) {
        glUseProgram(prog); glUniform2f(U(prog, "uScreen"), (float)w, (float)h);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(HV), v.data(), GL_DYNAMIC_DRAW);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
        glDisable(GL_BLEND); v.clear();
    }
};

// ============================================================ renderer
static bool setVsync(bool enabled) {
    if (SDL_GL_SetSwapInterval(enabled ? 1 : 0) != 0)
        std::fprintf(stderr, "Could not %s VSync: %s\n", enabled ? "enable" : "disable", SDL_GetError());
    return SDL_GL_GetSwapInterval() != 0;
}
struct Lamp { V3 pos, color; };
enum class ViewKind { Race, Circuit, Car, Driver };

struct Renderer {
    GLuint pbr = 0, depthProg = 0, sky = 0, vol = 0, combine = 0, down = 0, up = 0, grade = 0, fxaa = 0, fx = 0, emptyVao = 0;
    GLuint pauseBlur = 0, pauseBG = 0;
    GLuint tex[TEX_COUNT][3] = {{0}}, luts[LUT_PRESETS] = {0};
    Target shadow, scene, refl, volT, hdr, ldr, bloomT[6];
    Target pauseH, pauseV;
    MultisampleTarget msaa;
    bool pauseBackdropValid = false;
    Hud hud;
    InterfaceType type;
    std::vector<Batch> world;          // static scenery, uploaded once
    std::vector<Batch> studio;
    Region worldRegion = Region::Coast;
    std::array<Batch,optionCount(ROADSTERS)> carBody, carTub, carPanels;
    std::array<Batch,optionCount(WHEELS)> carSpokes;
    std::array<Batch,cabin::Count> carDetails;
    Batch carRoof, carGlass, carSeals, screenGlass, screenFrame, carWheel, carRim, carDisc, carTrim, carMirrors,
          carInset, carPlate, carExhaust, carHead, carHeadSeal, carTail, carTailSeal, carFlame, itemPickup, signs, trails, pools;
    std::vector<Lamp> lamps;
    const std::vector<Lamp> studioLamps = {{{2.4f,5.2f,2.8f},{13.5f,11.7f,10.3f}},{{-2.8f,4.4f,-2.2f},{6.7f,9.8f,13.5f}}};
    V3 camPos, camAt;
    bool camInit = false;
    float cameraShake = 0, shakePhase = 0;
    using TailPair = std::array<V3, 2>;
    struct TrailFrame { std::array<TailPair, NUM_CARS> tails; float time = -1; };
    std::array<TrailFrame, 10> trailFrames;
    size_t trailNext = 0;
    float lastTrailTime = -1;
    int W = 0, H = 0, renderW = 0, renderH = 0;
    bool previewResolution = false;
    Quality quality = High;

    // ---------------------------------------------------------------- setup
    void init(const Track& track) {
        pbr = program(MESH_VS, PBR_FS, true);
        depthProg = program(MESH_VS, DEPTH_FS);
        sky = program(FULL_VS, SKY_FS, true);
        vol = program(FULL_VS, VOL_FS);
        combine = program(FULL_VS, COMBINE_FS);
        down = program(FULL_VS, DOWN_FS);
        up = program(FULL_VS, UP_FS);
        grade = program(FULL_VS, GRADE_FS);
        fxaa = program(FULL_VS, FXAA_FS);
        fx = program(MESH_VS, LIGHT_FX_FS);
        pauseBlur = program(FULL_VS, PAUSE_BLUR_FS);
        pauseBG = program(FULL_VS, PAUSE_BG_FS);
        glGenVertexArrays(1, &emptyVao);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        for (int t = 0; t < TEX_COUNT; t++) {
            PBRImage img = makeTexture(t);
            const uint8_t* src[3] = {img.albedo.data(), img.normal.data(), img.orm.data()};
            for (int k = 0; k < 3; k++) {
                tex[t][k] = texture2D(img.size, img.size, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, src[k], GL_LINEAR, GL_REPEAT);
                glGenerateMipmap(GL_TEXTURE_2D);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            }
        }
        for (int p = 0; p < LUT_PRESETS; p++) {
            std::vector<uint8_t> d(32 * 32 * 32 * 3);
            size_t o = 0;
            for (int b = 0; b < 32; b++)
                for (int g = 0; g < 32; g++)
                    for (int r = 0; r < 32; r++) {
                        V3 c = gradeColor(p, V3(r / 31.0f, g / 31.0f, b / 31.0f));
                        d[o++] = (uint8_t)(c.x * 255 + 0.5f); d[o++] = (uint8_t)(c.y * 255 + 0.5f); d[o++] = (uint8_t)(c.z * 255 + 0.5f);
                    }
            glGenTextures(1, &luts[p]); glBindTexture(GL_TEXTURE_3D, luts[p]);
            glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB8, 32, 32, 32, 0, GL_RGB, GL_UNSIGNED_BYTE, d.data());
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(GL_TEXTURE_3D, w, GL_CLAMP_TO_EDGE);
        }
        shadow.create(2048, 2048, false, true);
        hud.init();
        type.init(program(UI_TYPE_VS,UI_TYPE_FS));
        signs.create(panelMesh(),{TEX_PAINT,1,0,1,false,false,false});
        itemPickup.create(cylinderMesh(1, 1, 16),{TEX_PAINT,.2f,.6f,1,false,false,false});
        buildWorld(track);
        buildStudio();
        buildCarMeshes();
    }

    // ---------------------------------------------------------------- procedural world
    void buildWorld(const Track& t) {
        for (Batch& b : world) b.destroy();
        world.clear(); lamps.clear(); signs.inst.clear();
        worldRegion = t.region;
        const RegionInfo& info = regionInfo(t.region);
        bool city = t.region == Region::Coast || t.region == Region::Pacific;
        const Material road{TEX_ASPHALT, 1.0f, 0.0f, 1.0f, false, true, true};
        const Material groundMat{city ? TEX_CONCRETE : TEX_STONE, .98f, .03f, city ? .095f : .035f, true, false, true};
        const Material kerbM{TEX_CONCRETE, 0.8f, 0.0f, 0.5f, true, false, true};
        const Material concrete{TEX_CONCRETE, 1.0f, 0.0f, 0.3f, true, false, false};
        const Material metal{TEX_PAINT, 0.65f, 0.58f, 1.0f, true, false, false};
        const Material solid{TEX_PAINT, 1.0f, 0.0f, 1.0f, true, false, false};
        int n = t.size();

        Mesh rm; V3 up(0, 1, 0);
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            V3 a = t.p[i] - t.side[i] * (ROAD_HALF + 0.2f), b = t.p[i] + t.side[i] * (ROAD_HALF + 0.2f);
            V3 c = t.p[j] + t.side[j] * (ROAD_HALF + 0.2f), d = t.p[j] - t.side[j] * (ROAD_HALF + 0.2f);
            float v0 = i / 6.0f, v1 = (i + 1) / 6.0f;
            rm.tri(a, b, c, up, up, up, {0, v0}, {2.4f, v0}, {2.4f, v1});
            rm.tri(a, c, d, up, up, up, {0, v0}, {2.4f, v1}, {0, v1});
        }
        Batch roadB; roadB.create(rm, road); roadB.add(M4::identity()); world.push_back(roadB);

        Mesh ground;
        ground.quad({-2350,-.072f,-2350},{2350,-.072f,-2350},{2350,-.072f,2350},{-2350,-.072f,2350},up);
        Batch gb; gb.create(ground, groundMat); gb.add(M4::identity(), info.ground); world.push_back(std::move(gb));

        Mesh box = boxMesh();
        Batch paint, kerb, barrier, pole, neon, stand, ramps, pads;
        paint.create(box, kerbM); kerb.create(box, kerbM); barrier.create(box, concrete); stand.create(box, concrete);
        pole.create(cylinderMesh(1, 0.7f, 8), metal);
        neon.create(box, solid);
        ramps.create(prism({{-4.6f,0},{4.55f,0},{4.55f,1.08f},{.6f,.67f}},2.73f,2.55f),
                     {TEX_PAINT,.54f,.45f,1,false,false,false});
        pads.create(box, solid);

        auto frame = [&](int i, float off, float y) {
            V3 p = t.p[i] + t.side[i] * off; p.y = y;
            return translate(p) * rotY(std::atan2(t.dir[i].x, t.dir[i].z));
        };

        if (city) {
            Mesh footpath;
            for (int i = 0; i < n; ++i) for (int s : {-1,1}) {
                int j = t.wrap(i+1);
                V3 a = t.p[i]+t.side[i]*(s*10.95f), b = t.p[i]+t.side[i]*(s*15.3f);
                V3 c = t.p[j]+t.side[j]*(s*15.3f), d = t.p[j]+t.side[j]*(s*10.95f);
                a.y = b.y = c.y = d.y = .13f;
                footpath.quad(a,b,c,d,up);
            }
            Batch paths; paths.create(footpath,groundMat); paths.add(M4::identity(),{.83f,.81f,.75f});
            world.push_back(std::move(paths));
        }

        const V3 edge = city ? V3(.82f,.83f,.81f) : V3(.94f,.86f,.67f);
        for (int i = 2; i < n - 2; i += 8)
            paint.add(frame(i, 0, 0.008f) * scaleM(.15f,.01f,4.12f), city ? edge : V3(.92f,.70f,.32f), .04f);
        for (int i = 0; i < n; i += 3) {
            for (int s = -1; s <= 1; s += 2) {
                paint.add(frame(i, s * (ROAD_HALF - .31f), .009f) * scaleM(.13f,.012f,3.16f),edge,.045f);
                if (t.curv[i] > .010f)
                    kerb.add(frame(i, s * (ROAD_HALF + .65f), .029f) * scaleM(1.08f,.087f,3.13f),
                             (i / 3) % 2 ? edge : V3(.58f,.23f,.15f));
            }
        }
        for (int i = 0; i < n; i += 4)
            for (int s = -1; s <= 1; s += 2) {
                if (city) {
                    barrier.add(frame(i,s*(BARRIER_OFF+.33f),.42f)*scaleM(.43f,.92f,4.20f),{.54f,.56f,.55f});
                    neon.add(frame(i,s*(BARRIER_OFF+.33f),.92f)*scaleM(.21f,.12f,4.14f),{.29f,.33f,.36f});
                } else {
                    neon.add(frame(i,s*(BARRIER_OFF+.26f),.64f)*scaleM(.14f,.26f,4.14f),{.53f,.57f,.57f});
                    neon.add(frame(i,s*(BARRIER_OFF+.44f),.40f)*scaleM(.20f,.89f,.21f),{.41f,.44f,.45f});
                }
                if (i % 16 == 0)
                    neon.add(frame(i,s*(BARRIER_OFF+.15f),city ? .79f : .71f)*scaleM(.095f,.10f,.32f),
                             info.accent,.31f+info.night*.66f);
            }

        for (int k = 0; k < NUM_RAMPS; k++) {
            int i = t.rampIndex(k);
            ramps.add(frame(t.wrap(i-3),0,.005f),{.36f,.38f,.40f});
            for (int s = -1; s <= 1; s += 2)
                neon.add(frame(t.wrap(i-3),s*2.15f,.63f)*rotX(-.108f)*scaleM(.13f,.05f,7.4f),{1.0f,.59f,.13f},.82f);
        }
        for (int k = 0; k < NUM_BOOST_PADS; k++) {
            int i = t.boostIndex(k);
            pads.add(frame(i, 0, 0.12f) * scaleM(4.2f, 0.22f, 3.5f), V3(0.05f, 0.78f, 1.0f), 2.0f);
            for (int stripe = -1; stripe <= 1; stripe++)
                neon.add(frame(i, stripe * 1.05f, 0.26f) * scaleM(0.18f, 0.08f, 2.8f), V3(0.8f, 1.0f, 1.0f), 3.0f);
        }

        std::vector<V3> cutCenters;
        for (int k = 0; k < NUM_SHORTCUTS; k++) {
            int a = t.shortcutStart(k), b = t.shortcutEnd(k);
            V3 p0 = t.p[a], p3 = t.p[b];
            V3 bend = t.side[a] * (t.shortcutSide(k) * 25.0f);
            V3 p1 = p0 + (p3 - p0) * (1.0f / 3.0f) + bend;
            V3 p2 = p0 + (p3 - p0) * (2.0f / 3.0f) + bend;
            Mesh cut;
            V3 prev = p0;
            V3 mint(0.16f, 1.0f, 0.49f);
            signs.add(frame(a, t.shortcutSide(k) * 5.5f, 5.6f) * scaleM(3.3f, 1.8f, 1), mint, 2);
            for (int i = -14; i <= 3; i += 2)
                pads.add(frame(t.wrap(a + i), t.shortcutSide(k) * 5.4f, 0.023f) * scaleM(1.8f, 0.018f, 0.28f), mint, 1.6f);
            for (int s = 1; s <= 24; s++) {
                float q = s / 24.0f, r = 1 - q;
                V3 next = p0 * (r*r*r) + p1 * (3*r*r*q) + p2 * (3*r*q*q) + p3 * (q*q*q);
                V3 side = normalize(cross(next - prev, up)) * 3.2f;
                cut.quad(prev - side, prev + side, next + side, next - side, up);
                cutCenters.push_back(next);
                prev = next;
            }
            Batch shortcut; shortcut.create(cut, road); shortcut.add(M4::identity());
            world.push_back(shortcut);
        }

        // street lamps (their positions double as real-time light sources)
        for (int i = 14, k = 0; i < n - 14; i += city ? 32 : 79, k++) {
            float s = k % 2 ? 1.0f : -1.0f;
            pole.add(frame(i, s * 12.4f, 0) * scaleM(0.16f, 7.8f, 0.16f), V3(0.35f, 0.37f, 0.42f));
            pole.add(frame(i, s * 11.15f, 7.75f) * scaleM(2.6f, 0.12f, 0.16f) * translate(V3(0, -0.5f, 0)), V3(0.35f, 0.37f, 0.42f));
            V3 hp = t.p[i] + t.side[i] * (s * 9.6f);
            V3 color = s < 0 ? V3(.83f,.91f,1.0f) : V3(1.0f,.79f,.53f);
            neon.add(frame(i, s * 9.6f, 7.65f) * scaleM(.92f,.15f,.51f), color, .42f+info.night*2.1f);
            lamps.push_back({V3(hp.x, 7.4f, hp.z), color * (4.0f+info.night*21.0f)});
        }

        // start gantry, chequered line and neon arches
        for (int k = -7; k < 7; k++)
            for (int r = 0; r < 2; r++) {
                float c = (k + r) & 1 ? 0.03f : 1.6f;
                paint.add(frame(r, k + 0.5f, 0.012f) * scaleM(1.0f, 0.01f, 1.0f), V3(c, c, c));
            }
        const int arches[] = {0, n / 5, (2 * n) / 5, (7 * n) / 10};
        const V3 acol[] = {info.accent,V3(.70f,.80f,.92f),info.accent,V3(.57f,.92f,.72f)};
        for (int a = 0; a < 4; a++) {
            int i = arches[a];
            for (int s = -1; s <= 1; s += 2) {
                stand.add(frame(i, s * 12.0f, 4.3f) * scaleM(0.8f, 8.6f, 0.8f), V3(0.25f, 0.25f, 0.3f));
                neon.add(frame(i, s * 11.55f, 4.3f) * scaleM(.10f,8.4f,.18f),acol[a],.5f+info.night*1.45f);
            }
            stand.add(frame(i, 0, 8.9f) * scaleM(24.8f, 0.8f, 0.8f), V3(0.25f, 0.25f, 0.3f));
            neon.add(frame(i, 0, 8.42f) * scaleM(23.2f,.12f,.86f),acol[a],.6f+info.night*1.5f);
            if (t.region == Region::Pacific)
                signs.add(frame(i,0,10.2f)*scaleM(8.2f,2.35f,1),acol[a],float(a%2));
        }

        // Grandstand with illuminated deck edges.
        for (int i = 25; city && i < 105; i += 9) {
            if (t.distanceTo(t.p[i] - t.side[i] * 25.0f) < 16) continue;
            for (int step = 0; step < 4; step++) {
                stand.add(frame(i, -(15.0f + step * 1.6f), 0.5f + step * 0.5f) * scaleM(1.6f, 1.0f + step, 8.6f), V3(0.28f, 0.34f, 0.54f));
                neon.add(frame(i, -(14.25f + step * 1.6f), 0.94f + step) * scaleM(0.07f, 0.08f, 8.3f),
                         info.accent, .28f+info.night*.55f);
            }
        }

        if (t.region == Region::Pacific) {
            const V3 holo[] = {{.11f,.70f,1.0f},{.97f,.28f,.60f},{.45f,.49f,1.0f},{1.0f,.59f,.25f}};
            for (int i = 68, k = 0; i < n - 40; i += 104, k++) {
                float s = k % 2 ? -1.0f : 1.0f, y = 4.6f + (k % 3) * 1.2f;
                signs.add(frame(i,s*13.9f,y)*rotY(s*.38f)*scaleM(4.6f,2.4f,1),holo[k%4],float(k%2));
                pole.add(frame(i,s*14.15f,.04f)*scaleM(.16f,y-1.05f,.16f),{.42f,.46f,.50f});
                neon.add(frame(i,s*13.9f,y-1.2f)*scaleM(1.7f,.12f,.36f),holo[k%4],1.35f);
            }
        }
        signs.upload(GL_STATIC_DRAW);

        for (Batch* b : {&paint, &kerb, &barrier, &pole, &neon, &stand, &ramps, &pads}) world.push_back(std::move(*b));
        buildScenery(t,cutCenters);
        for (Batch& b : world) b.upload(GL_STATIC_DRAW);
    }

    void buildScenery(const Track& t,const std::vector<V3>& cutCenters) {
        using namespace scenery;
        District district(t,cutCenters);
        district.generate();
        const Material stone{TEX_STONE,1,0,.32f,true,false,false};
        const Material plaster{TEX_CONCRETE,.95f,.01f,.18f,true,false,false};
        const Material foliage{TEX_STONE,1,0,.25f,true,false,false};
        Mesh block = boxMesh(), bevel = chamferedBlock();
        auto build = [&](Shape shape,const Mesh& mesh,const Material& m) {
            if (district.pieces[shape].empty()) return;
            Batch batch; batch.create(mesh,m);
            batch.inst.reserve(district.pieces[shape].size());
            for (const auto& piece : district.pieces[shape]) batch.add(piece.pose,piece.tint,piece.emission);
            world.push_back(std::move(batch));
        };
        build(Stone,bevel,stone); build(Plaster,block,plaster);
        build(CurtainWall,bevel,{TEX_STONE,.79f,.14f,.24f,true,false,false,CurtainFacade});
        build(PunchedWall,bevel,{TEX_STONE,1,0,.23f,true,false,false,PunchedFacade});
        build(Storefront,block,{TEX_STONE,.84f,.15f,.24f,true,false,false,ShopFacade});
        build(Trim,block,{TEX_PAINT,.76f,.22f,1,false,false,false});
        build(Roof,prism({{-.5f,0},{.5f,0},{0,1}},.5f,.5f),stone);
        build(Trunk,cylinderMesh(1,.82f,9),stone);
        build(Palm,palmCrown(),foliage); build(Pine,pineCrown(),foliage);
        build(Shrub,sphereMesh(10,6),foliage);
        build(Mesa,relief(Mesa),{TEX_STONE,1,0,.043f,true,false,false,Strata});
        build(Mountain,relief(Mountain),{TEX_STONE,1,0,.061f,true,false,false,Snowline});
        build(Dune,relief(Dune),{TEX_STONE,.95f,0,.026f,true,false,false});
        build(scenery::Water,panelMesh(),{TEX_PAINT,1,0,1,false,false,true,Finish::Water});
    }

    void buildStudio() {
        Batch floor, walls, lights;
        floor.create(boxMesh(),{TEX_CONCRETE,1,.07f,.26f,true,false,true});
        walls.create(scenery::chamferedBlock(),{TEX_PAINT,.88f,.12f,.48f,true,false,false});
        lights.create(boxMesh(),{TEX_PAINT,.67f,0,1,false,false,false});
        floor.add(translate({0,-.114f,0})*scaleM(29,.20f,29),{.25f,.29f,.33f});
        walls.add(translate({0,3.2f,-4.9f})*scaleM(19,6.4f,.64f),{.078f,.091f,.117f});
        walls.add(translate({-5.5f,3.2f,0})*scaleM(.65f,6.4f,14),{.088f,.11f,.14f});
        for (int i=-2; i<=2; ++i) {
            walls.add(translate({i*2.45f,2.42f,-4.49f})*scaleM(2.34f,2.96f,.13f),{.112f,.134f,.162f});
            lights.add(translate({i*2.45f,3.99f,-4.32f})*scaleM(2.29f,.064f,.17f),{.77f,.88f,1.0f},1.35f);
        }
        lights.add(translate({.3f,5.2f,2.1f})*scaleM(6.5f,.15f,.31f),{1.0f,.89f,.76f},2.5f);
        studio = {std::move(floor),std::move(walls),std::move(lights)};
        for (Batch& b : studio) b.upload(GL_STATIC_DRAW);
    }

    void buildCarMeshes() {
        const Material paint{TEX_PAINT,.30f,.32f,1,false,false,false,ClearCoat};
        const Material glass{TEX_PAINT,.14f,.12f,1,false,false,false,Windscreen};
        const Material rubber{TEX_PAINT,.89f,.04f,1,false,false,false,Rubber};
        const Material seal{TEX_PAINT,.85f,.04f,1,false,false,false};
        const Material cloth{TEX_FABRIC,.94f,.02f,1,false,false,false};
        const Material alloy{TEX_PAINT,.30f,.71f,1,false,false,false,ClearCoat};
        const Material lens{TEX_PAINT,.52f,.32f,1,false,false,false};
        const Material plate{TEX_PLATE,.65f,.20f,1,false,false,false,LicencePlate};
        Mesh roof, windows, seals;
        coupe::greenhouse(roof, windows, seals);
        for (int i=0; i<optionCount(ROADSTERS); ++i) {
            carBody[i].create(coupe::coachwork(ROADSTERS[i]),paint);
            carTub[i].create(coupe::cockpit(ROADSTERS[i]),seal);
            carPanels[i].create(coupe::panelLines(ROADSTERS[i]),seal);
        }
        carRoof.create(roof,cloth);
        carGlass.create(windows, glass); carSeals.create(seals, seal);
        Mesh windscreen, frame;
        coupe::windscreen(windscreen,frame);
        screenFrame.create(frame,paint); screenGlass.create(windscreen,glass);
        carWheel.create(coupe::tyre(), rubber);
        carRim.create(coupe::rim(), alloy);
        for (int i=0; i<optionCount(WHEELS); ++i) carSpokes[i].create(coupe::spokes(WHEELS[i]),alloy);
        carDisc.create(cylinderMesh(1, 1, 24), alloy);
        carTrim.create(scenery::chamferedBlock(), seal); carInset.create(coupe::bumperInsert(), seal);
        carMirrors.create(sphereMesh(14,9),paint);
        carPlate.create(panelMesh(), plate);
        carExhaust.create(coupe::lathe({{0.85f,0},{1,0.13f},{1,0.76f},{0.92f,0.92f},{0.73f,0.96f},{0.65f,0.64f},{0.64f,0.14f}},20), alloy);
        carHead.create(coupe::lamp(false, false), lens); carHeadSeal.create(coupe::lamp(false, true), seal);
        carTail.create(coupe::lamp(true, false), lens); carTailSeal.create(coupe::lamp(true, true), seal);
        carFlame.create(prism({{-0.35f, 0.0f}, {0.8f, 0.0f}, {0.25f, 0.22f}, {-0.2f, 0.20f}}, 0.12f, 0.02f), lens);
        trails.create(panelMesh(), lens); pools.create(panelMesh(), lens);
        carDetails[cabin::Rounded].create(sphereMesh(14,9),seal);
        carDetails[cabin::Cloth].create(sphereMesh(14,9),cloth);
        carDetails[cabin::Head].create(cabin::headMesh(),seal);
        carDetails[cabin::Cushion].create(scenery::chamferedBlock(),cloth);
        carDetails[cabin::Fittings].create(boxMesh(),lens);
        carDetails[cabin::Rod].create(cylinderMesh(1,.88f,12),lens);
        carDetails[cabin::Steering].create(coupe::steeringMesh(),seal);
    }

    template<class F> void opaqueVehicles(F fn) {
        for (Batch& b : carBody) fn(b);
        for (Batch& b : carTub) fn(b);
        for (Batch& b : carPanels) fn(b);
        for (Batch& b : carSpokes) fn(b);
        for (Batch& b : carDetails) fn(b);
        for (Batch* b : {&carRoof,&carSeals,&screenFrame,&carWheel,&carRim,&carDisc,&carMirrors,
                         &carTrim,&carInset,&carPlate,&carExhaust,&carHeadSeal,&carTailSeal,&carHead,&carTail,&carFlame}) fn(*b);
    }

    template<class F> void movingBatches(F fn) {
        opaqueVehicles(fn);
        for (Batch* b : {&screenGlass,&carGlass,&itemPickup,&pools,&trails}) fn(*b);
    }

    static CarLook raceCar(const GarageSetup& setup, int k) {
        if (k == 0) return setup.car;
        const int models[] = {0,3,4,6}, alternates[] = {0,7,8,9};
        return {setup.car.model == models[k] ? alternates[k] : models[k],0,k*2,0};
    }
    static DriverLook racePilot(const GarageSetup& setup, int k) {
        if (k == 0) return setup.driver;
        const int pilots[] = {0,1,4,8}, alternates[] = {0,3,5,9};
        return {setup.driver.pilot == pilots[k] ? alternates[k] : pilots[k],0,k+2};
    }

    M4 carPose(const Car& c, const Roadster& style) const {
        float roll = clampf(dot(c.vel, c.right()) * 0.008f + c.steer * c.speed() * 0.0009f, -0.07f, 0.07f);
        return translate(c.pos) * rotY(c.heading) * rotZ(roll) * scaleM(style.width,style.height,style.length);
    }

    static V3 tailPoint(const M4& m, int side) {
        float x = side * 0.72f, y = 0.697f, z = coupe::deck - 0.012f;
        return {m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12],
                m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13],
                m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14]};
    }

    void resetMotion() {
        trailFrames = {}; trailNext = 0; lastTrailTime = -1;
        camInit = false; cameraShake = shakePhase = 0;
    }

    void recordTrails(const Race& race, const GarageSetup& setup, float time) {
        if (lastTrailTime >= 0 && time - lastTrailTime < 0.032f) return;
        TrailFrame& f = trailFrames[trailNext];
        f.time = lastTrailTime = time;
        for (int k = 0; k < NUM_CARS; k++) {
            M4 m = carPose(race.cars[k],ROADSTERS[raceCar(setup,k).model]);
            f.tails[k] = {tailPoint(m, -1), tailPoint(m, 1)};
        }
        trailNext = (trailNext + 1) % trailFrames.size();
    }

    void addVehicle(const Car& c,CarLook look,DriverLook pilot,bool braking) {
        const Roadster& model = ROADSTERS[look.model];
        const WheelStyle& wheels = WHEELS[look.wheels];
        const V3 color = look.paint ? PAINTS[look.paint].color : model.paint;
        const V3 accent = model.accent, tail(1,.026f,.09f), carbon(.046f,.057f,.071f), silver(.64f,.66f,.67f);
        M4 base = translate(c.pos)*rotY(c.heading);
        M4 m = carPose(c,model);
        carBody[look.model].add(m,color);
        carTub[look.model].add(m,{.086f,.097f,.11f});
        carPanels[look.model].add(m,carbon*.92f);
        screenFrame.add(m,color*.77f);
        screenGlass.add(m);
        if (look.roof) {
            carRoof.add(m,carbon*.92f); carGlass.add(m); carSeals.add(m,carbon);
        }
        auto detail = [&](cabin::Shape part,const M4& pose,V3 tint,float e) { carDetails[part].add(pose,tint,e); };
        cabin::furniture(m,c.steer,accent,detail);
        cabin::driver(m,pilot,look.roof != 0,c.steer,detail);

        carHeadSeal.add(m,carbon); carTailSeal.add(m,carbon);
        carHead.add(m,{.72f,.88f,1},2.4f);
        carTail.add(m,tail,braking ? 5.1f : 1.9f);
        carInset.add(m*translate({0,.435f,coupe::deck-.010f})*scaleM(1.61f,.26f,1),carbon);
        carInset.add(m*translate({0,.387f,coupe::nose+.005f})*scaleM(1.22f,.22f,1),carbon);
        carPlate.add(m*translate({0,.464f,coupe::deck-.017f})*scaleM(.40f,.108f,1));
        carTrim.add(m*translate({0,.636f,coupe::deck-.007f})*scaleM(.095f,.020f,.022f),silver,.11f);

        auto part = [&](V3 p,V3 s,V3 tint) { carTrim.add(m*translate(p)*scaleM(s.x,s.y,s.z),tint); };
        switch (model.kit) {
        case BodyKit::Touring:
            part({0,.295f,2.31f},{1.50f,.083f,.18f},carbon);
            part({0,.347f,2.324f},{.92f,.032f,.040f},silver*.62f);
            break;
        case BodyKit::Aero:
            part({0,.270f,2.304f},{1.81f,.088f,.31f},carbon);
            part({0,.997f,-2.04f},{1.81f,.074f,.33f},color*.62f);
            for (int s : {-1,1}) part({s*.61f,.869f,-2.065f},{.048f,.24f,.135f},carbon);
            break;
        case BodyKit::Speedster:
            for (int s : {-1,1}) {
                detail(cabin::Rounded,m*translate({s*.36f,.947f,-1.52f})*scaleM(.212f,.17f,.49f),color,0);
                part({s*.70f,.325f,2.224f},{.34f,.069f,.25f},carbon);
            }
            break;
        case BodyKit::Rally:
            part({0,.295f,2.334f},{1.49f,.104f,.23f},silver*.47f);
            for (int s : {-1,1}) part({s*.67f,.527f,2.318f},{.29f,.14f,.108f},carbon);
            break;
        case BodyKit::Classic:
            part({0,.352f,2.34f},{1.56f,.065f,.135f},silver);
            part({0,.412f,-2.279f},{1.67f,.048f,.103f},silver);
            for (int s : {-1,1})
                carDisc.add(m*translate({s*.58f,.523f,2.315f})*rotX(PI/2)*scaleM(.106f,.026f,.106f),silver,.71f);
            break;
        }

        for (int s : {-1,1}) {
            part({s*.884f,.251f,.03f},{.119f,.049f,1.89f},carbon);
            carTrim.add(m*translate({s*.925f,.226f,.03f})*scaleM(.029f,.016f,1.79f),accent,1.12f);
            part({s*.805f,.891f,.538f},{.19f,.062f,.103f},carbon);
            M4 mirror = m*translate({s*.917f,.941f,.568f})*rotY(-s*.24f);
            carMirrors.add(mirror*scaleM(.147f,.062f,.101f),color);
            carMirrors.add(mirror*translate({0,0,-.075f})*scaleM(.118f,.045f,.031f),{.23f,.28f,.33f});
            part({s*.967f,.733f,-.43f},{.036f,.022f,.172f},silver*.55f);
            carExhaust.add(m*translate({s*.57f,.33f,coupe::deck+.023f})*rotX(-PI/2)*scaleM(.096f,.081f,.040f),silver);
            for (int fr : {-1,1}) {
                float steer = fr > 0 ? -c.steer * .42f : 0;
                M4 w = base*translate({s*coupe::wheelX*model.width,coupe::wheelY*model.height,fr*coupe::axle*model.length}) *
                       rotY(steer)*rotX(c.wheelSpin)*rotZ(-s*PI/2)*scaleM(model.height,model.height,model.height);
                M4 rim = w*translate({0,.058f,0});
                carWheel.add(w*translate({0,-.132f,0}),{.081f,.078f,.088f});
                carRim.add(rim,wheels.color); carSpokes[look.wheels].add(rim,wheels.color*.88f);
                carDisc.add(w*translate({0,.041f,0})*scaleM(.235f,.015f,.235f),silver*.34f);
                carDisc.add(rim*translate({0,.034f,0})*scaleM(.07f,.030f,.07f),silver*.47f);
            }
            if (c.boosting && c.speed() > 5.0f)
                carFlame.add(m*translate({s*.57f,.32f,coupe::deck-.10f})*rotY(PI)*scaleM(.65f,.31f,.88f),accent,4);
        }
    }

    void updateCars(const Race& race, const GarageSetup& setup, bool braking, float time) {
        const V3 tail(1,.026f,.09f);
        float dark = regionInfo(race.track.region).night;
        movingBatches([](Batch& b) { b.inst.clear(); });
        for (int k = 0; k < NUM_CARS; k++) {
            const Car& c = race.cars[k];
            CarLook look = raceCar(setup,k);
            const Roadster& model = ROADSTERS[look.model];
            M4 m = carPose(c,model);
            addVehicle(c,look,racePilot(setup,k),k==0 && braking);
            pools.add(translate({c.pos.x,0.012f,c.pos.z}) * rotY(c.heading) * rotX(-PI / 2) * scaleM(4.6f,6.0f,1),
                      model.accent, (c.boosting ? .74f : .16f+.24f*dark) / (1 + c.pos.y * 2));
            for (int s = -1; s <= 1; s += 2) {
                V3 head = tailPoint(m, s);
                if (std::fabs(c.speed()) < 7.0f) continue;
                float trailLength = c.boosting ? .29f : .12f+.08f*dark;
                for (size_t j = 0; j < trailFrames.size(); j++) {
                    const TrailFrame& f = trailFrames[(trailNext + trailFrames.size() - 1 - j) % trailFrames.size()];
                    float age = time - f.time;
                    if (f.time < 0 || age > trailLength) break;
                    V3 back = f.tails[k][(s + 1) / 2], d = head - back;
                    float len = length(d);
                    if (len > 5) break; // do not draw across a shortcut
                    if (len > 0.012f) {
                        V3 mid = (head + back) * 0.5f;
                        V3 normal = normalize(cross(d, camPos - mid));
                        if (dot(normal, normal) < 0.5f) normal = c.right();
                        V3 across = normal * (c.boosting ? 0.13f : 0.092f);
                        V3 third = normalize(cross(d, across));
                        M4 ribbon = translate(mid);
                        ribbon.m[0] = d.x; ribbon.m[1] = d.y; ribbon.m[2] = d.z;
                        ribbon.m[4] = across.x; ribbon.m[5] = across.y; ribbon.m[6] = across.z;
                        ribbon.m[8] = third.x; ribbon.m[9] = third.y; ribbon.m[10] = third.z;
                        trails.add(ribbon,tail,(1-age/trailLength)*(c.boosting ? 1.3f : .17f+.31f*dark));
                    }
                    head = back;
                }
            }
        }
        for (int k = 0; k < NUM_ITEMS; k++) {
            if (race.cars[0].collectedItems & (1u << k)) continue;
            int i = race.track.itemIndex(k);
            V3 p = race.track.p[i] + race.track.side[i] * ((k % 2) ? 4.2f : -4.2f) + V3(0, 1.05f, 0);
            itemPickup.add(translate(p) * rotZ(PI / 2) * scaleM(0.48f, 0.18f, 0.48f), V3(1.0f, 0.72f, 0.06f), 3.5f);
        }
        movingBatches([](Batch& b) { if (!b.inst.empty()) b.upload(GL_DYNAMIC_DRAW); });
    }

    Car preview(const Race& race,const RaceSession& session,float time) {
        Car car;
        movingBatches([](Batch& b) { b.inst.clear(); });
        if (session.garageTab == GarageTab::Circuits) {
            const Track& t = race.track;
            int i = t.wrap(-9);
            car.pos = t.p[i]; car.heading = std::atan2(t.dir[i].x,t.dir[i].z);
            camPos = t.p[i]-t.side[i]*3.4f+V3(0,5.15f,0);
            camAt = t.p[t.wrap(i+73)]+t.side[i]*15.f+V3(0,5.2f,0);
        } else {
            bool driver = session.garageTab == GarageTab::Driver;
            car.heading = std::sin(time*.53f)*(driver ? .18f : .40f) - (driver ? .19f : .09f);
            camPos = driver ? V3(2.54f,2.18f,1.57f) : V3(5.06f,2.54f,5.28f);
            camAt = driver ? V3(.27f,1.12f,-.31f) : V3(0,.75f,0);
            CarLook look = session.garage.car;
            if (driver) look.roof = 0;
            addVehicle(car,look,session.garage.driver,false);
            movingBatches([](Batch& b) { if (!b.inst.empty()) b.upload(GL_DYNAMIC_DRAW); });
        }
        return car;
    }

    // ---------------------------------------------------------------- frame
    int bloomLevels() const { return quality == Low ? 3 : quality == Medium ? 4 : 6; }
    bool resize(int w, int h, const Options& opt, const UiRect* preview) {
        bool windowChanged = w != W || h != H;
        W = w; H = h;
        if (preview) { w = std::max(1,(int)std::round(preview->w)); h = std::max(1,(int)std::round(preview->h)); }
        bool changed = w != renderW || h != renderH || opt.quality != quality || previewResolution != (preview != nullptr);
        if (changed) {
            renderW = w; renderH = h; quality = opt.quality; previewResolution = preview != nullptr;
            float scale = previewResolution ? 1.f : quality == Low ? .70f : quality == Medium ? .88f : 1.f;
            scene.create((int)(w * scale), (int)(h * scale), true, true);
            ldr.create(scene.w, scene.h, true, false);
            refl.destroy(); volT.destroy(); hdr.destroy();
            msaa.destroy();
            for (Target& b : bloomT) b.destroy();
            if (quality == High) {
                msaa.create(scene.w,scene.h);
                volT.create(scene.w / 3, scene.h / 3, true, false);
                hdr.create(scene.w, scene.h, true, false);
            }
        }
        if (opt.reflections && !refl.fbo) {
            int div = quality == Low ? 3 : 2;
            refl.create(scene.w / div, scene.h / div, true, true, true);
        }
        if (opt.glow && !bloomT[0].fbo)
            for (int i = 0; i < bloomLevels(); i++) bloomT[i].create(scene.w >> (i + 1), scene.h >> (i + 1), true, false);
        return changed || windowChanged;
    }

    void fullscreen() { glBindVertexArray(emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3); }

    void setLights(GLuint p, const V3& focus, const Car& player, int limit, bool stage, bool headlights) {
        const auto& lights = stage ? studioLamps : lamps;
        std::vector<std::pair<float, int>> order;
        order.reserve(lights.size());
        for (int i = 0; i < (int)lights.size(); i++) { V3 d = lights[i].pos - focus; order.push_back({dot(d, d), i}); }
        int count = std::min(limit, (int)order.size());
        std::partial_sort(order.begin(), order.begin() + count, order.end());
        float pos[64] = {0}, col[64] = {0};
        for (int i = 0; i < count; i++) {
            const Lamp& l = lights[order[i].second];
            float* a = &pos[i * 4]; a[0] = l.pos.x; a[1] = l.pos.y; a[2] = l.pos.z; a[3] = 26.0f;
            float* b = &col[i * 4]; b[0] = l.color.x; b[1] = l.color.y; b[2] = l.color.z;
        }
        set1i(p, "uLightCount", count);
        glUniform4fv(U(p, "uLightPos"), count, pos);
        glUniform4fv(U(p, "uLightCol"), count, col);
        V3 f = player.forward(), hp = player.pos + f * 2.35f + V3(0, 0.65f, 0);
        V3 hd = normalize(f + V3(0, -0.09f, 0));
        float h1[4] = {hp.x, hp.y, hp.z, 0}, h2[4] = {hd.x, hd.y, hd.z, headlights ? 7.0f : 0.f};
        glUniform4fv(U(p, "uHeadPos"), 1, h1);
        glUniform4fv(U(p, "uHeadDir"), 1, h2);
    }

    void useMaterial(const Material& m) {
        for (int k = 0; k < 3; k++) bindTex(k, GL_TEXTURE_2D, tex[m.tex][k]);
        set1f(pbr, "uRough", m.rough); set1f(pbr, "uMetal", m.metal); set1f(pbr, "uUVScale", m.uvScale);
        set1i(pbr, "uWorldUV", m.worldUV); set1i(pbr, "uWet", m.wet);
        set1i(pbr, "uFinish", m.finish);
    }

    void skyUniforms(GLuint p,const RegionInfo& env) {
        set3(p,"uSunDir",normalize(env.sun)); set3(p,"uSunColor",env.sunlight);
        set3(p,"uHorizon",env.horizon); set3(p,"uOpposite",env.opposite); set3(p,"uZenith",env.zenith);
        set1f(p,"uNight",env.night);
    }

    void drawScene(const M4& viewProj,const V3& eye,const M4& shadowMat,const Car& player,const Options& opt,
                   const RegionInfo& env,float time,ViewKind kind,bool mirrored) {
        const bool stage = kind == ViewKind::Car || kind == ViewKind::Driver;
        // sky first, without depth
        glDisable(GL_DEPTH_TEST);
        glUseProgram(sky);
        setM(sky, "uInvViewProj", inverse(viewProj)); set3(sky, "uCamPos", eye);
        skyUniforms(sky,env);
        set1i(sky, "uDetail", opt.quality != Low && !mirrored);
        fullscreen();
        glEnable(GL_DEPTH_TEST);

        glUseProgram(pbr);
        setM(pbr, "uViewProj", viewProj); setM(pbr, "uShadowMat", shadowMat);
        set3(pbr, "uCamPos", eye);
        skyUniforms(pbr,env);
        set1f(pbr,"uWetness",env.wetness); set1f(pbr,"uFog",env.fog);
        set1i(pbr, "uAlbedo", 0); set1i(pbr, "uNormalMap", 1); set1i(pbr, "uORM", 2);
        set1i(pbr, "uShadow", 3); set1i(pbr, "uRefl", 4);
        glUniform2f(U(pbr, "uScreen"), (float)scene.w, (float)scene.h);
        set1i(pbr, "uUseRefl", !mirrored && opt.reflections && env.wetness > .01f);
        set1i(pbr, "uDetail", opt.quality != Low);
        set1i(pbr, "uUseShadow", opt.quality == High);
        setLights(pbr,player.pos+player.forward()*36.0f,player,opt.quality==Low ? 4 : opt.quality==Medium ? 8 : 12,
                  stage,kind==ViewKind::Race);
        bindTex(3, GL_TEXTURE_2D, shadow.depth);
        bindTex(4, GL_TEXTURE_2D, mirrored ? tex[TEX_PAINT][0] : refl.color);  // no feedback loop
        for (const Batch& b : stage ? studio : world) {
            if (mirrored && b.mat.ground) continue;   // the mirror plane itself is not reflected
            useMaterial(b.mat); b.draw();
        }
        opaqueVehicles([&](const Batch& b) { if (!b.inst.empty()) { useMaterial(b.mat); b.draw(); } });
        if (!itemPickup.inst.empty()) { useMaterial(itemPickup.mat); itemPickup.draw(); }
        if (!screenGlass.inst.empty()) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0);
            useMaterial(screenGlass.mat);
            carGlass.draw(); screenGlass.draw();
            glDepthMask(1); glDisable(GL_BLEND);
        }
        if (stage) return;
        glUseProgram(fx);
        setM(fx, "uViewProj", viewProj);
        set1f(fx, "uTime", time); set1i(fx, "uGlow", opt.glow);
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glDepthMask(0);
        set1i(fx, "uEffect", 0); signs.draw();
        set1i(fx, "uEffect", 1); trails.draw();
        if (!mirrored && opt.glow) { set1i(fx, "uEffect", 2); pools.draw(); }
        glDepthMask(1); glDisable(GL_BLEND);
    }

    void updateCamera(const Car& c, const Options& opt, float dt) {
        V3 f = c.forward(), wantPos, wantAt;
        if (c.landed) cameraShake = 0.28f;
        cameraShake = std::max(0.0f, cameraShake - dt);
        shakePhase += dt * 52.0f;
        if (opt.camera == 0)      { wantPos = c.pos - f * 7.7f + c.right() * 0.40f + V3(0, 2.93f, 0); wantAt = c.pos + f * 4.1f + V3(0, 0.92f, 0); }
        else if (opt.camera == 1) { wantPos = c.pos - f * 15.0f + V3(0, 7.5f, 0); wantAt = c.pos + f * 6.0f; }
        else                      { wantPos = c.pos + f * 0.9f + V3(0, 1.55f, 0); wantAt = c.pos + f * 20.0f + V3(0, 0.9f, 0); }
        float shake = cameraShake * 0.16f;
        wantPos += V3(std::sin(shakePhase) * shake, std::cos(shakePhase * 1.7f) * shake, 0);
        wantAt += V3(std::sin(shakePhase * 1.3f) * shake * 0.4f, 0, 0);
        if (!camInit || opt.camera == 2) { camPos = wantPos; camAt = wantAt; camInit = true; return; }
        float k = 1 - std::exp(-9 * dt), k2 = 1 - std::exp(-16 * dt);
        camPos += c.vel * dt;   // keeps the chase distance constant at speed
        camAt += c.vel * dt;
        camPos += (wantPos - camPos) * k;
        camAt += (wantAt - camAt) * k2;
    }

    void render(const Car& player,const RegionInfo& region,const Options& opt,float time,ViewKind kind) {
        pauseBackdropValid = false;
        const bool stage = kind == ViewKind::Car || kind == ViewKind::Driver;
        const RegionInfo studioEnvironment{"","","",{}, {},
            {.21f,.25f,.34f},{.20f,.23f,.32f},{.12f,.15f,.22f},{.48f,.84f,.31f},{2.37f,2.21f,2.06f},
            0,0,0,.09f};
        const RegionInfo& env = stage ? studioEnvironment : region;
        const float raceFov = 64.0f + clampf(player.speed()/75.0f,0,1)*14.0f + (player.boosting ? 4.0f : 0.0f);
        float fov = (kind==ViewKind::Car ? 33.0f : kind==ViewKind::Driver ? 34.0f : kind==ViewKind::Circuit ? 63.0f : raceFov)*PI/180;
        M4 proj = perspective(fov,(float)renderW/renderH,stage ? .09f : .40f,stage ? 44.0f : 2200.0f);
        M4 view = lookAt(camPos, camAt, V3(0, 1, 0));
        M4 vp = proj * view;

        const bool shadows = opt.quality == High;
        const bool volumetric = shadows && !stage;
        M4 shadowMat = M4::identity();
        if (shadows) {
            V3 focus = player.pos + player.forward() * (stage ? 0.f : 40.0f);
            M4 lv = lookAt(normalize(env.sun)*250.0f,V3(0,0,0),V3(0,1,0));
            float lx = lv.m[0] * focus.x + lv.m[4] * focus.y + lv.m[8] * focus.z + lv.m[12];
            float ly = lv.m[1] * focus.x + lv.m[5] * focus.y + lv.m[9] * focus.z + lv.m[13];
            float lz = lv.m[2] * focus.x + lv.m[6] * focus.y + lv.m[10] * focus.z + lv.m[14];
            const float E = stage ? 8.0f : 94.0f, texel = 2 * E / 2048;
            lx = std::floor(lx / texel) * texel; ly = std::floor(ly / texel) * texel;
            shadowMat = ortho(lx - E, lx + E, ly - E, ly + E, -lz - 220, -lz + 220) * lv;
            shadow.bind(); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(depthProg); setM(depthProg, "uViewProj", shadowMat);
            for (const Batch& b : stage ? studio : world) if (!b.mat.ground) b.draw();
            for (const Batch& b : carBody) b.draw();
            for (const Batch* b : {&carRoof,&screenFrame,&carWheel,&carDetails[cabin::Cloth],&carDetails[cabin::Head]}) b->draw();
        }

        // 2. planar reflection: the scene mirrored about the road plane y = 0
        if (opt.reflections && env.wetness > .01f) {
            M4 mirroredVP = vp * scaleM(1, -1, 1);
            refl.bind(); glClear(GL_DEPTH_BUFFER_BIT);
            drawScene(mirroredVP,{camPos.x,-camPos.y,camPos.z},shadowMat,player,opt,env,time,kind,true);
            bindTex(4, GL_TEXTURE_2D, refl.color);
            glGenerateMipmap(GL_TEXTURE_2D);       // blurrier levels serve rougher asphalt
        }

        // 3. main HDR pass
        scene.bind();
        if (msaa.fbo) glBindFramebuffer(GL_FRAMEBUFFER,msaa.fbo);
        glClear(GL_DEPTH_BUFFER_BIT);
        drawScene(vp,camPos,shadowMat,player,opt,env,time,kind,false);
        glDisable(GL_DEPTH_TEST);
        if (msaa.fbo) msaa.resolve(scene);

        GLuint composite = scene.color;
        if (volumetric) {
            volT.bind(); glUseProgram(vol);
            set1i(vol, "uDepth", 0); set1i(vol, "uShadow", 1);
            bindTex(0, GL_TEXTURE_2D, scene.depth); bindTex(1, GL_TEXTURE_2D, shadow.depth);
            setM(vol, "uInvViewProj", inverse(vp)); setM(vol, "uShadowMat", shadowMat);
            set3(vol,"uCamPos",camPos); set3(vol,"uSunDir",normalize(env.sun));
            set3(vol,"uSunColor",env.sunlight); set1f(vol,"uNight",env.night);
            setLights(vol,player.pos+player.forward()*30.0f,player,8,false,kind==ViewKind::Race);
            fullscreen();
            hdr.bind(); glUseProgram(combine);
            set1i(combine, "uScene", 0); set1i(combine, "uVol", 1);
            bindTex(0, GL_TEXTURE_2D, scene.color); bindTex(1, GL_TEXTURE_2D, volT.color);
            fullscreen();
            composite = hdr.color;
        }

        // 5. bloom: progressive downsample, then additive upsample
        if (opt.glow) {
            const int levels = bloomLevels();
            glUseProgram(down); set1i(down, "uSrc", 0);
            for (int i = 0; i < levels; i++) {
                bloomT[i].bind(); set1i(down, "uFirst", i == 0);
                bindTex(0, GL_TEXTURE_2D, i == 0 ? composite : bloomT[i - 1].color);
                fullscreen();
            }
            glUseProgram(up); set1i(up, "uSrc", 0);
            glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
            for (int i = levels - 2; i >= 0; i--) { bloomT[i].bind(); bindTex(0, GL_TEXTURE_2D, bloomT[i + 1].color); fullscreen(); }
            glDisable(GL_BLEND);
        }

        // Tone map, grade and weather are cached in LDR while paused.
        ldr.bind(); glUseProgram(grade);
        set1i(grade, "uScene", 0); set1i(grade, "uBloom", 1); set1i(grade, "uLUT", 2); set1i(grade, "uUseBloom", opt.glow);
        set1i(grade,"uRain",opt.rain && env.rain > 0); set1f(grade,"uRainStrength",env.rain);
        set1i(grade, "uDetail", opt.quality != Low);
        set1f(grade, "uTime", time); set1f(grade, "uBrightness", opt.brightness);
        set1f(grade, "uMotion", opt.motionBlur ? clampf((std::fabs(player.speed()) - 6.0f) / 50.0f, 0, 1) : 0);
        set1f(grade, "uTurn", player.steer);
        set1f(grade, "uAspect", (float)renderW/renderH);
        bindTex(0, GL_TEXTURE_2D, composite); bindTex(1, GL_TEXTURE_2D, bloomT[0].color); bindTex(2, GL_TEXTURE_3D, luts[opt.grade]);
        fullscreen();
    }

    void present(bool paused,const UiRect* preview) {
        if (paused && !pauseBackdropValid) {
            int w = std::max(1,W/12), h = std::max(1,H/12);
            if (pauseH.w != w || pauseH.h != h || !pauseH.fbo) {
                pauseH.create(w,h,true,false); pauseV.create(w,h,true,false);
            }
            glUseProgram(pauseBlur); set1i(pauseBlur,"uSrc",0);
            pauseH.bind(); bindTex(0,GL_TEXTURE_2D,ldr.color);
            glUniform2f(U(pauseBlur,"uAxis"),0.050f*H/W,0);
            fullscreen();
            pauseV.bind(); bindTex(0,GL_TEXTURE_2D,pauseH.color);
            glUniform2f(U(pauseBlur,"uAxis"),0,0.066f);
            fullscreen();
            pauseBackdropValid = true;
        }
        glBindFramebuffer(GL_FRAMEBUFFER,0); glViewport(0,0,W,H);
        if (preview) {
            glClearColor(.034f,.048f,.067f,1);
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport((int)std::round(preview->x),H-(int)std::round(preview->y+preview->h),renderW,renderH);
        }
        GLuint p = paused ? pauseBG : fxaa;
        glUseProgram(p); set1i(p,"uSrc",0);
        bindTex(0,GL_TEXTURE_2D,paused ? pauseV.color : ldr.color);
        if (!paused) set1i(fxaa,"uFilter",quality != Low || previewResolution);
        fullscreen();
        if (preview) glViewport(0,0,W,H);
    }

    // ---------------------------------------------------------------- HUD + minimap
    void drawHud(const Race& race, const Options& opt, bool autopilot, float fps) {
        const Car& me = race.cars[0];
        float u = std::min(H / 720.0f, W / 640.0f);
        const float white[4] = {0.88f, 0.96f, 1, 1}, dim[4] = {0.64f, 0.79f, 0.91f, 0.92f}, panel[4] = {0.014f, 0.021f, 0.065f, 0.82f};
        const float cyan[4] = {0.18f, 0.9f, 1.0f, 1}, yellow[4] = {1.0f, 0.85f, 0.32f, 1}, red[4] = {1.0f, 0.23f, 0.38f, 1};
        const float pink[4] = {1.0f, 0.28f, 0.69f, 1}, mint[4] = {0.30f, 1, 0.65f, 1};
        auto fontSize = [&](float px) { return std::max(8.5f*u,px*9.15f); };
        auto text = [&](float x,float y,float px,const std::string& label,const float* c) {
            type.text(x,y,fontSize(px),true,label,c,.24f*u);
        };
        auto width = [&](const std::string& label,float px) {
            return InterfaceType::width(label,fontSize(px),true,.24f*u);
        };
        auto clockStr = [](float t) {
            char b[32]; int m = (int)t / 60; std::snprintf(b, sizeof b, "%d:%05.2f", m, t - m * 60); return std::string(b);
        };
        char buf[64];

        // ---- minimap, bottom left ----
        const Track& t = race.track;
        float size = 194 * u, mx = 18 * u, my = 18 * u;
        float mapCx = mx + size * 0.5f, mapCy = my + size * 0.5f, mapR = size * 0.5f;
        hud.circle(mapCx, mapCy, mapR, panel, 48);
        float s = (mapR - 15 * u) / t.mapRadius;
        auto map = [&](const V3& p) {      // top-down view with +Z up the screen
            return V2{mapCx - (p.x - t.center.x) * s, mapCy + (p.z - t.center.y) * s};
        };
        const float edge[4] = {0.15f, 0.69f, 0.85f, 0.9f}, asphalt[4] = {0.14f, 0.24f, 0.40f, 1};
        int mapStep = std::max(4,t.size()/240);
        for (int i = 0; i < t.size(); i += mapStep) {
            V2 a = map(t.p[i]), b = map(t.p[std::min(i + mapStep, t.size()) % t.size()]);
            hud.line(a, b, 5.5f * u, asphalt); hud.line(a, b, 1.7f * u, edge);
        }
        hud.line(map(t.p[0] - t.side[0] * 14.0f), map(t.p[0] + t.side[0] * 14.0f), 3 * u, white);
        const float rampDot[4] = {1.0f, 0.42f, 0.08f, 1}, boostDot[4] = {0.05f, 0.9f, 1.0f, 1}, itemDot[4] = {1.0f, 0.78f, 0.05f, 1};
        for (int k = 0; k < NUM_RAMPS; k++) { V2 a = map(t.p[t.rampIndex(k)]); hud.tri({a.x, a.y + 4 * u}, {a.x - 3 * u, a.y - 3 * u}, {a.x + 3 * u, a.y - 3 * u}, rampDot); }
        for (int k = 0; k < NUM_BOOST_PADS; k++) { V2 a = map(t.p[t.boostIndex(k)]); hud.rect(a.x - 2.5f * u, a.y - 2.5f * u, 5 * u, 5 * u, boostDot); }
        for (int k = 0; k < NUM_ITEMS; k++) if (!(me.collectedItems & (1u << k))) {
            V2 a = map(t.p[t.itemIndex(k)] + t.side[t.itemIndex(k)] * ((k % 2) ? 4.2f : -4.2f));
            hud.circle(a.x, a.y, 2.2f * u, itemDot);
        }
        for (int k = 0; k < NUM_SHORTCUTS; k++) { V2 a = map(t.p[t.shortcutStart(k)]); hud.circle(a.x, a.y, 3.1f * u, mint); }
        static const float dots[NUM_CARS][4] = {{1, 0.26f, 0.58f, 1}, {0.2f, 0.62f, 1, 1}, {1, 0.72f, 0.1f, 1}, {0.75f, 0.60f, 1, 1}};
        for (int k = 1; k < NUM_CARS; k++) { V2 a = map(race.cars[k].pos); hud.circle(a.x, a.y, 4.2f * u, dots[k]); }
        {   // player arrow showing heading
            V2 a = map(me.pos);
            V2 d{-me.forward().x, me.forward().z}, n{-d.y, d.x};
            auto at = [&](float along, float across) { return V2{a.x + d.x * along * u + n.x * across * u, a.y + d.y * along * u + n.y * across * u}; };
            hud.tri(at(12, 0), at(-8, 8), at(-8, -8), white);
            hud.tri(at(9, 0), at(-6, 5.5f), at(-6, -5.5f), dots[0]);
        }
        hud.neonRing(mapCx, mapCy, mapR - 2 * u, u, cyan, opt.glow);
        text(mapCx - width("NAV",1.3f*u)*0.5f, mapCy + (mapR - 22 * u), 1.3f * u, "NAV", cyan);

        // ---- race info ----
        hud.rect(18 * u, H - 144 * u, 290 * u, 126 * u, panel);
        hud.rect(18 * u, H - 20 * u, 290 * u, 2 * u, cyan);
        std::snprintf(buf, sizeof buf, "LAP %d/%d", std::min(std::max(me.lapsDone + 1, 1), TOTAL_LAPS), TOTAL_LAPS);
        text(32 * u, H - 48 * u, 3 * u, buf, white);
        std::snprintf(buf, sizeof buf, "POS %d/%d", race.position(), NUM_CARS);
        text(182 * u, H - 48 * u, 3 * u, buf, yellow);
        text(32 * u, H - 76 * u, 2.4f * u, "TIME " + clockStr(me.finished ? me.finishTime : race.time), dim);
        text(32 * u, H - 100 * u, 2.4f * u, "BEST " + (me.bestLap > 0 ? clockStr(me.bestLap) : std::string("--")), cyan);
        text(32 * u, H - 124 * u, 2.4f * u, "SCORE " + std::to_string(me.score), yellow);

        // ---- analog dashboard ----
        float kmh = length(me.vel) * 3.6f;
        float dashX = W - 310 * u, dashY = 16 * u, dashW = 292 * u, dashH = 154 * u;
        hud.rect(dashX, dashY, dashW, dashH, panel);
        auto dial = [&](float cx, float cy, float value, float maxValue, bool tach) {
            const float face[4] = {0.025f, 0.038f, 0.091f, 0.96f};
            const float* color = tach ? pink : cyan;
            hud.circle(cx, cy, 47 * u, face, 48);
            hud.neonRing(cx, cy, 47 * u, u, color, opt.glow);
            auto point = [&](float ratio,float radius) {
                float a = gaugeAngle(ratio);
                return V2{cx+std::cos(a)*radius*u,cy+std::sin(a)*radius*u};
            };
            int ticks = tach ? 17 : 16;
            for (int i=0; i<=ticks; ++i) {
                float ratio = i/(float)ticks;
                bool major = i%4 == 0;
                const float* col = tach && ratio >= 0.79f ? red : ratio <= value/maxValue ? color : dim;
                hud.stroke(point(ratio,major ? 36.f : 39.5f),point(ratio,43),(major ? 1.6f : .8f)*u,col);
                if (major) {
                    auto n = std::to_string(tach ? i/2 : i*15);
                    V2 p = point(ratio,29.3f);
                    type.text(p.x-InterfaceType::width(n,8.7f*u,true)*.5f,p.y-2.8f*u,8.7f*u,true,n,tach && ratio>.79f ? red : dim);
                }
            }
            if (tach) for (int i=0; i<14; ++i)
                hud.line(point(.79f + .21f*i/14,45),point(.79f + .21f*(i+1)/14,45),1.2f*u,red);
            hud.stroke({cx,cy},point(value/maxValue,34.5f),1.75f*u,color);
            hud.circle(cx, cy, 3.5f * u, white);
        };
        float dY = dashY + 97 * u, speedX = dashX + 83 * u, rpmX = dashX + 209 * u;
        dial(speedX, dY, kmh, 240, false);
        dial(rpmX, dY, me.rpm, 8500, true);
        std::string speedLabel = std::to_string((int)kmh), rpmLabel = std::to_string((int)me.rpm);
        text(speedX - width(speedLabel,1.8f*u)*0.5f, dashY + 32 * u, 1.8f * u, speedLabel, white);
        text(speedX - width("KM/H",1.9f*u)*0.5f, dashY + 11 * u, 1.9f * u, "KM/H", cyan);
        text(rpmX - width(rpmLabel,1.8f*u)*0.5f, dashY + 32 * u, 1.8f * u, rpmLabel, white);
        text(rpmX - width("RPM",1.9f*u)*0.5f, dashY + 11 * u, 1.9f * u, "RPM", pink);
        std::string gearLabel = "G" + std::to_string(me.gear);
        text(dashX + dashW * 0.5f - width(gearLabel,2.0f*u)*0.5f,
                 dashY + dashH - 18 * u, 2.0f * u, gearLabel, yellow);

        float boostX = W - 310 * u, boostY = 180 * u, boostW = 292 * u;
        hud.rect(boostX, boostY, boostW, 22 * u, panel);
        text(boostX + 8 * u, boostY + 6 * u, 1.6f * u, "BOOST", cyan);
        hud.rect(boostX + 64 * u, boostY + 6 * u, 218 * u, 10 * u, asphalt);
        const float boostColor[4] = {0.05f, 0.78f, 1.0f, 1};
        hud.rect(boostX + 64 * u, boostY + 6 * u, 218 * u * me.boost, 10 * u, boostColor);

        auto centred = [&](float y, float px, const std::string& str, const float* c) { text(W / 2 - width(str,px) / 2, y, px, str, c); };
        if (race.started && race.countdown > 0) {
            std::snprintf(buf, sizeof buf, "%d", (int)std::ceil(race.countdown - 0.2f));
            centred(H * 0.62f, 12 * u, race.countdown > 0.2f ? buf : "GO!", yellow);
        } else if (race.started && race.time < 1.0f) centred(H * 0.62f, 10 * u, "GO!", cyan);
        if (me.finished) {
            hud.rect(W / 2 - 240 * u, H * 0.52f, 480 * u, 160 * u, panel);
            std::snprintf(buf, sizeof buf, "FINISHED P%d", race.playerPlace);
            centred(H * 0.52f + 100 * u, 6 * u, buf, yellow);
            centred(H * 0.52f + 56 * u, 3 * u, "TOTAL " + clockStr(me.finishTime), white);
            centred(H * 0.52f + 22 * u, 3 * u, "SCORE " + std::to_string(me.score), cyan);
            centred(H * 0.52f + 4 * u, 2.0f * u, "ESC FOR RACE OPTIONS", white);
        } else {
            V3 td = t.dir[me.idx];
            if (dot(me.forward(), td) < -0.35f && race.countdown <= 0) centred(H * 0.72f, 5 * u, "WRONG WAY", yellow);
            else for (int k = 0; k < NUM_SHORTCUTS; k++) {
                int ahead = t.wrap(t.shortcutStart(k) - me.idx);
                if (ahead < 46)
                    centred(H * 0.72f, 2.1f * u, t.shortcutSide(k) > 0 ? "SHORTCUT / RIGHT LANE" : "SHORTCUT / LEFT LANE", mint);
            }
        }
        std::snprintf(buf, sizeof buf, "%s%s  %s  VSYNC %s  %d FPS", autopilot ? "BOT  " : "",
                      race.manualTransmission ? "MANUAL" : "AUTO",
                      qualityName(opt.quality), opt.vsync ? "ON" : "OFF", (int)fps);
        text(W - width(buf,1.65f*u) - 18 * u, H - 30 * u, 1.65f * u, buf, dim);
    }

    void drawTitle(const Race& race, const RaceSession& session) {
        GarageTab tab = session.garageTab;
        GarageLayout m(tab,W,H);
        const Track& t = race.track;
        const RegionInfo& region = regionInfo(t.region);
        const GarageSetup& g = session.garage;
        const Roadster& car = ROADSTERS[g.car.model];
        const Pilot& pilot = PILOTS[g.driver.pilot];
        const float u = m.u;
        const bool compact = u < .65f;
        const float shell[] = {.063f,.081f,.106f,1}, tile[] = {.086f,.111f,.144f,1};
        const float focus[] = {.133f,.187f,.224f,1}, edges[] = {.168f,.220f,.258f,1};
        const float txt[] = {.94f,.96f,.97f,1}, muted[] = {.64f,.71f,.77f,1};
        const float ink[] = {.027f,.068f,.080f,1}, aqua[] = {.44f,.91f,.85f,1};
        const float routeTint[] = {region.accent.x,region.accent.y,region.accent.z,1};
        const float scrim[] = {.027f,.041f,.056f,.89f};
        auto rect = [&](UiRect r,const float* c) { hud.rect(r.x,H-r.y-r.h,r.w,r.h,c); };
        auto box = [&](float x,float y,float w,float h,const float* c) { rect(m.at(x,y,w,h),c); };
        auto line = [&](float x,float y,float w) { box(x,y,w,std::max(1.f,1/u),edges); };
        auto fontSize = [&](float size) { return std::max(8.6f,size*u); };
        auto text = [&](float x,float y,float size,bool bold,std::string_view label,const float* c,float track=0.f) {
            type.text(m.x+x*u,H-m.y-y*u,fontSize(size),bold,label,c,track*u);
        };
        auto right = [&](float x,float y,float size,bool bold,std::string_view label,const float* c,float track=0.f) {
            text(x-InterfaceType::width(label,fontSize(size),bold,track*u)/u,y,size,bold,label,c,track);
        };
        auto lengthTag = [](float length) {
            char value[16]; std::snprintf(value,sizeof value,"%.2f km",length*.001f); return std::string(value);
        };
        auto sequence = [](int i,int count) {
            char value[18]; std::snprintf(value,sizeof value,"%02d / %02d",i+1,count); return std::string(value);
        };

        box(0,5,20,3,aqua);
        text(30,13,12,true,"WORLD ROAD SERIES",aqua,2.8f);
        text(-2,74,70,true,"AFTERBOOST",txt,-.8f);
        right(980,36,13,true,"WORLD TOUR / EVENT SELECT",muted,2.15f);
        right(980,63,20,true,"3 LAPS / 4 DRIVERS",txt,1.f);
        line(0,88,980);

        const char* tabs[] = {"01  Circuits","02  Vehicle","03  Driver"};
        for (int i=0; i<3; ++i) {
            bool active = i == (int)tab;
            rect(m.tabButton(i),active ? focus : shell);
            if (active) box(i*122.0f,135,118,2,aqua);
            text(i*122.0f+13,123,17,true,tabs[i],active ? txt : muted);
        }
        text(379,123,17,compact,std::string(car.name)+"  /  "+pilot.name,muted);
        right(979,123,14,true,region.location,routeTint,1.7f);

        box(0,146,334,367,shell);
        text(15,173,12,true,tab==GarageTab::Circuits ? "EVENT" : tab==GarageTab::Car ? "YOUR GARAGE" : "YOUR PROFILE",aqua,1.9f);
        text(15,201,27,true,tab==GarageTab::Circuits ? "Select circuit" : tab==GarageTab::Car ? "Build your roadster" : "Customize driver",txt);
        for (int i=0; i<m.rows(); ++i) {
            UiRect r = m.field(i);
            float y = (r.y-m.y)/u;
            const bool active = session.selected == i;
            bool chosen = tab==GarageTab::Circuits && i==(int)t.region;
            rect(r,active || chosen ? focus : tile);
            if (chosen || active) box(15,y,2,r.h/u,chosen ? routeTint : aqua);
            if (tab == GarageTab::Circuits) {
                const auto& option = REGIONS[i];
                char idx[5]; std::snprintf(idx,sizeof idx,"%02d",i+1);
                text(28,y+30,14,true,idx,chosen ? routeTint : muted,.5f);
                text(59,y+21,18,true,option.name,txt);
                text(59,y+37,10,true,option.location,muted,.8f);
                if (chosen) right(305,y+29,13,true,lengthTag(t.length_),routeTint);
            } else {
                const char* carLabels[] = {"BODY","PAINT","WHEELS","CONVERTIBLE ROOF"};
                const char* carValues[] = {car.name, PAINTS[g.car.paint].name, WHEELS[g.car.wheels].name,g.car.roof ? "Closed / soft top" : "Open / roadster"};
                const int carIndices[] = {g.car.model,g.car.paint,g.car.wheels,g.car.roof};
                const char* personLabels[] = {"DRIVER","RACE SUIT","HEADWEAR"};
                const char* personValues[] = {pilot.name,SUITS[g.driver.suit].name,HEADGEAR[g.driver.head].name};
                const int personIndices[] = {g.driver.pilot,g.driver.suit,g.driver.head};
                bool vehicle = tab == GarageTab::Car;
                text(28,y+37,22,true,"<",active ? aqua : muted);
                right(306,y+37,22,true,">",active ? aqua : muted);
                text(57,y+20,11,true,vehicle ? carLabels[i] : personLabels[i],muted,1.15f);
                text(57,y+42,18,true,vehicle ? carValues[i] : personValues[i],txt);
                right(279,y+22,11,true,sequence(vehicle?carIndices[i]:personIndices[i],GarageSetup::count(tab,i)),aqua,.6f);
            }
        }

        box(365,161,tab==GarageTab::Circuits ? 132.f : 157.f,26,scrim);
        text(376,179,12,true,tab==GarageTab::Circuits ? "REGION PREVIEW" : tab==GarageTab::Car ? "LIVE GARAGE VIEW" : "LIVE DRIVER VIEW",txt,1.05f);
        for (int i=0; i<23; ++i) {
            const float fade[] = {.024f,.035f,.046f,.83f*i/22};
            box(349,421+i*4.0f,631,4.0f,fade);
        }
        text(366,468,31,true,tab==GarageTab::Circuits ? region.name : tab==GarageTab::Car ? car.name : pilot.name,txt);
        text(368,491,15,compact,tab==GarageTab::Circuits ? region.description : tab==GarageTab::Car ? car.type : pilot.type,muted,.2f);
        if (tab == GarageTab::Circuits) {
            box(818,357,144,138,scrim);
            const float cx = m.x+890*u, cy = H-(m.y+417*u), s = 47*u/t.mapRadius;
            auto project = [&](V3 p) { return V2{cx-(p.x-t.center.x)*s,cy+(p.z-t.center.y)*s}; };
            int step = std::max(2,t.size()/125);
            for (int i=0; i<t.size(); i+=step)
                hud.line(project(t.p[i]),project(t.p[std::min(i+step,t.size())%t.size()]),1.8f*u,routeTint);
            V2 start = project(t.p[0]); hud.circle(start.x,start.y,3.2f*u,txt);
            text(830,486,12,true,"LAP",muted,1.f);
            right(951,486,15,true,lengthTag(t.length_),txt);
        }
        line(349,512,631);

        rect(m.gearbox(),session.selected==m.gearboxIndex() ? focus : shell);
        text(16,551,12,true,"TRANSMISSION",muted,1.6f);
        text(16,575,20,true,race.manualTransmission ? "Manual  /  E + Q" : "Automatic",txt);
        right(318,570,22,true,"<  >",aqua);

        const bool difficultyFocused = session.selected == m.difficultyIndex();
        rect(m.difficulty(),difficultyFocused ? focus : shell);
        text(357,545,12,true,"DIFFICULTY",difficultyFocused ? aqua : muted,1.6f);
        const char* pace[] = {"Relaxed rivals","Standard pace","Faster rivals"};
        right(728,545,13,compact,pace[(int)race.difficulty],muted);
        for (int i=0; i<DIFFICULTY_COUNT; ++i) {
            UiRect r = m.difficultyButton(i);
            bool chosen = i == (int)race.difficulty;
            const char* label = difficultyName(Difficulty(i));
            rect(r,chosen ? aqua : tile);
            float center = (r.x + r.w/2 - m.x) / u;
            text(center-InterfaceType::width(label,fontSize(16),true)/(2*u),571,16,true,label,chosen ? ink : txt);
        }

        rect(m.launch(),aqua);
        if (session.selected == m.launchIndex()) box(751,586,229,3,txt);
        text(768,566,26,true,"Start race",ink);
        right(963,565,20,true,">",ink);

        line(0,606,980);
        text(0,631,14,compact,compact ? "WASD / ARROWS  |  LEFT SHIFT BOOST  |  E/Q SHIFT  |  ESC PAUSE" :
             "WASD / ARROWS: DRIVE     LEFT SHIFT: BOOST     E / Q: SHIFT     ESC: PAUSE",muted);
        right(980,631,14,compact,compact ? "TAB: PANEL  /  ENTER: CONFIRM" : "Tab: switch panel   /   Enter: confirm",muted);
    }

    void drawPause(const RaceSession& session,const Options& opt) {
        Page page = session.page;
        MenuLayout m(page,W,H);
        float u=m.u, x=m.left(), right=m.right(), value=m.valueStart(), mid=W*0.5f;
        const float ink[] = {0.087f,0.122f,0.142f,1}, muted[] = {0.13f,0.18f,0.20f,0.78f};
        const float bar[] = {0.117f,0.162f,0.174f,0.96f}, line[] = {0.16f,0.22f,0.26f,0.27f};
        const float focus[] = {0.92f,0.95f,0.96f,0.21f}, paper[] = {0.965f,0.956f,0.926f,0.91f};
        const float accent[] = {0.75f,0.843f,0.865f,0.94f}, light[] = {0.96f,0.97f,0.95f,1};
        auto rect = [&](float x,float y,float w,float h,const float* c) { hud.rect(x,H-y-h,w,h,c); };
        auto fontSize = [&](float px) { return std::max(9.5f,px*1.45f*u); };
        auto trackingPx = [&](float tracking) { return tracking*.66f*u; };
        auto text = [&](float x,float y,float px,const std::string& label,const float* c,float tracking=1.3f) {
            type.text(x,H-y-px*u,fontSize(px),true,label,c,trackingPx(tracking));
        };
        auto center = [&](float x,float y,float px,const std::string& label,const float* c,float tracking=1.3f) {
            float len = InterfaceType::width(label,fontSize(px),true,trackingPx(tracking));
            text(x-len*0.5f,y,px,label,c,tracking);
        };
        auto hair = [&](float x,float y,float w) { rect(x,y,w,std::max(u,1.f),line); };
        auto field = [&](float x,float y,float w,const char* label,const float* bg) {
            rect(x,y,w,26*u,bg);
            center(x+w*0.5f,y+7*u,11,label,ink);
        };
        auto selection = [&](int i) {
            if (i != session.selected) return;
            rect(x,m.rowTop(i),right-x,m.rowHeight(),focus);
            rect(x,m.rowTop(i),2*u,m.rowHeight(),bar);
        };

        hair(0,m.navHeight(),(float)W);
        const char* tabs[] = {"HOME","GRAPHICS","CONTROLS"};
        const int current = page==Page::Pause ? 0 : page==Page::Graphics ? 1 : 2;
        if (W/u > 754) text(19*u,26*u,11,"AFTERBOOST",muted,2.1f);
        for (int i=0; i<3; i++) {
            std::string label = i==current ? std::string("- ")+tabs[i]+" -" : tabs[i];
            center(m.tabCenter(i),26*u,13,label,i==current ? ink : muted,2.1f);
        }
        center(mid,m.top-36*u,11,current==0 ? "RACE SESSION" : current==1 ? "DISPLAY" : "- KEYBOARD -",ink,2.0f);
        rect(x,m.top,right-x,22*u,bar);
        text(x+7*u,m.top+5*u,11,current==0 ? "RACE PAUSED" : current==1 ? "SETTINGS" : "MAPPING",light,1.6f);

        if (page==Page::Pause) {
            const char* labels[] = {"Resume","Restart","Graphics settings","Controls list","Quit to main menu"};
            const char* buttons[] = {"CONTINUE","RESTART","OPEN","OPEN","QUIT"};
            for (int i=0; i<m.rows; i++) {
                float y=m.rowTop(i);
                selection(i);
                text(x+8*u,y+12*u,13,labels[i],ink,0.9f);
                field(value,y+7*u,right-value-8*u,buttons[i],i==session.selected ? accent : paper);
            }
        } else if (page==Page::Graphics) {
            const char* labels[] = {"Quality","Rain","Reflections","Neon glow","Motion blur","Brightness","VSync","Back"};
            const bool enabled[] = {opt.rain,opt.reflections,opt.glow,opt.motionBlur,opt.vsync};
            for (int i=0; i<m.rows; i++) {
                float y=m.rowTop(i);
                selection(i);
                text(x+8*u,y+12*u,13,labels[i],ink,0.9f);
                if (i==0) {
                    float pitch=MenuLayout::qualityWidth*u/3, start=m.qualityStart();
                    for (int q=0; q<3; q++)
                        field(start+q*pitch,y+7*u,pitch-2*u,qualityName(Quality(q)),q==opt.quality ? accent : paper);
                } else if (i<=4 || i==6) {
                    float cx=value+(right-value-12*u)*0.5f;
                    bool on = enabled[i==6 ? 4 : i-1];
                    rect(cx-9*u,y+11*u,18*u,18*u,paper);
                    if (on) rect(cx-6*u,y+14*u,12*u,12*u,bar);
                    text(cx+20*u,y+15*u,10,on ? "ON" : "OFF",muted);
                } else if (i==5) {
                    float track=right-12*u-value, pos=value+(opt.brightness-0.6f)*track;
                    hair(value,y+29*u,track);
                    rect(pos-3*u,y+28*u,6*u,std::max(2*u,1.f),light);
                    center(value+track*0.5f,y+6*u,10,std::to_string((int)std::round(opt.brightness*100))+"%",ink);
                } else field(value,y+7*u,right-value-8*u,"HOME",paper);
            }
        } else {
            const char* labels[] = {"Accelerate","Brake / reverse","Steer","Speed boost","Shift - manual only","Pause / resume"};
            const char* keys[] = {"W OR UP","S OR DOWN","A/D OR < / >","LEFT SHIFT","E / Q","ESC"};
            for (int i=0; i<6; i++) {
                float y=m.top+(33+i*39)*u;
                text(x+8*u,y+10*u,13,labels[i],ink,0.9f);
                field(value,y+5*u,right-value-8*u,keys[i],paper);
            }
            text(x+8*u,m.top+282*u,10,"BRAKE WHILE TURNING TO DRIFT",muted);
            text(x+8*u,m.top+304*u,10,"MINT LANES MARK SHORTCUTS",muted);
            selection(0);
            text(x+8*u,m.rowTop(0)+12*u,13,"Back",ink,0.9f);
            field(value,m.rowTop(0)+7*u,right-value-8*u,"HOME",paper);
        }
        hair(0,m.footer(),(float)W);
        text(17*u,m.footer()+17*u,10,"ARROWS SELECT / SPACE CONFIRM",muted,1.5f);
        rect(m.closeX(),m.footer()+8*u,96*u,30*u,paper);
        center(m.closeX()+48*u,m.footer()+18*u,10,"CLOSE",ink,2.3f);
    }

    void drawMenu(const Race& race,const RaceSession& session,const Options& opt) {
        if (session.page==Page::Title) drawTitle(race,session);
        else if (!session.active()) drawPause(session,opt);
    }
};

// ============================================================ engine sound
struct Audio { float freq = 55, load = 0, volume = 0.12f, phase = 0, phase2 = 0, smoothF = 55, lp = 0; };
static void audioCallback(void* user, Uint8* stream, int len) {
    Audio& a = *static_cast<Audio*>(user);
    float* out = reinterpret_cast<float*>(stream);
    int n = len / (int)sizeof(float);
    for (int i = 0; i < n; i++) {
        a.smoothF += (a.freq - a.smoothF) * 0.002f;
        a.phase = std::fmod(a.phase + a.smoothF / 44100.0f, 1.0f);
        a.phase2 = std::fmod(a.phase2 + a.smoothF * 0.503f / 44100.0f, 1.0f);
        float s = (a.phase * 2 - 1) * 0.6f + (a.phase2 < 0.5f ? 0.4f : -0.4f);
        a.lp += (s - a.lp) * (0.08f + 0.18f * a.load);
        out[i] = a.lp * a.volume * (0.55f + 0.45f * a.load);
    }
}

static SDL_AudioDeviceID openAudio(Audio& audio) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    SDL_AudioSpec want{};
    want.freq = 44100; want.format = AUDIO_F32SYS; want.channels = 1; want.samples = 1024;
    want.callback = audioCallback; want.userdata = &audio;
    return SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
}

static void updateAudio(SDL_AudioDeviceID dev, Audio& audio, bool active, const Car& player, bool accelerating) {
    if (!dev) return;
    bool playing = SDL_GetAudioDeviceStatus(dev) == SDL_AUDIO_PLAYING;
    if (!active) {
        if (playing) SDL_PauseAudioDevice(dev, 1);
        return;
    }
    SDL_LockAudioDevice(dev);
    audio.freq = 48.0f + (player.rpm - 900.0f) / 7600.0f * 168.0f;
    audio.load = accelerating || player.boosting ? 1.0f : 0.2f;
    SDL_UnlockAudioDevice(dev);
    if (!playing) SDL_PauseAudioDevice(dev, 0);
}

// ============================================================ helpers
static void saveBMP(const char* path, int w, int h) {
    std::vector<uint8_t> px((size_t)w * h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    int row = (w * 3 + 3) & ~3; uint32_t size = 54 + row * h;
    uint8_t hd[54] = {'B', 'M'};
    auto put = [&](int off, uint32_t v) { for (int i = 0; i < 4; i++) hd[off + i] = (v >> (8 * i)) & 255; };
    put(2, size); put(10, 54); put(14, 40); put(18, w); put(22, h); hd[26] = 1; hd[28] = 24;
    FILE* f = std::fopen(path, "wb");
    if (!f) { std::fprintf(stderr, "Cannot write %s\n", path); return; }
    std::fwrite(hd, 1, 54, f);
    std::vector<uint8_t> line(row, 0);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) { const uint8_t* p = &px[((size_t)y * w + x) * 4]; line[x * 3] = p[2]; line[x * 3 + 1] = p[1]; line[x * 3 + 2] = p[0]; }
        std::fwrite(line.data(), 1, row, f);
    }
    std::fclose(f);
}

// Runs a whole race with the computer driving all four cars; no window needed.
static bool mechanicsTest(const Track& t) {
    auto seed = [&](Car& c, int idx, float speed, float lane = 0.0f) {
        c.idx = idx;
        c.pos = t.p[idx] + t.side[idx] * lane;
        c.heading = std::atan2(t.dir[idx].x, t.dir[idx].z);
        c.vel = c.forward() * speed;
        c.offset = lane;
    };
    Controls in;
    Car jump; seed(jump, t.rampIndex(0), 24.0f);
    stepCar(jump, in, t, 1.0f / 120.0f);
    if (jump.airtime <= 0) { std::fprintf(stderr, "Ramp test failed\n"); return false; }
    bool landed = false;
    for (int i = 0; i < 360; i++) { stepCar(jump, in, t, 1.0f / 120.0f); landed = landed || jump.landed; }
    if (!landed || jump.score < 100) { std::fprintf(stderr, "Jump landing/score test failed\n"); return false; }

    int clearIdx = t.size() / 2 + 30;
    Car boosted, unboosted; seed(boosted, clearIdx, 20.0f); seed(unboosted, clearIdx, 20.0f);
    Controls accel; accel.throttle = 1;
    Controls boost = accel; boost.boost = true;
    stepCar(boosted, boost, t, 1.0f / 60.0f);
    stepCar(unboosted, accel, t, 1.0f / 60.0f);
    if (boosted.boost >= 1.0f || boosted.speed() <= unboosted.speed()) { std::fprintf(stderr, "Boost test failed\n"); return false; }
    Car pad; seed(pad, t.boostIndex(0), 0.0f); pad.boost = 0.2f;
    stepCar(pad, in, t, 1.0f / 120.0f);
    if (pad.boost <= 0.2f || pad.score < 50) { std::fprintf(stderr, "Boost pad test failed\n"); return false; }

    Car manual; seed(manual, clearIdx, 20.0f);
    Controls shift; shift.manual = true; shift.gear = 1;
    stepCar(manual, shift, t, 1.0f / 120.0f);
    float lowGearRpm = manual.rpm;
    shift.gear = 5;
    stepCar(manual, shift, t, 1.0f / 120.0f);
    if (manual.gear != 5 || manual.rpm >= lowGearRpm) { std::fprintf(stderr, "Manual transmission test failed\n"); return false; }

    for (int k = 0; k < NUM_SHORTCUTS; k++) {
        Race cut; cut.track = t; cut.reset(); cut.started = true; cut.countdown = 0;
        int start = t.shortcutStart(k), side = t.shortcutSide(k);
        seed(cut.cars[0], start, 20.0f, -side * 5.5f);
        cut.step(accel, false, RaceSession::step);
        if (cut.cars[0].idx != start) { std::fprintf(stderr, "Shortcut triggered in the wrong lane\n"); return false; }
        seed(cut.cars[0], start, 20.0f, side * 5.5f);
        cut.step(accel, false, RaceSession::step);
        int d = std::abs(cut.cars[0].idx - t.shortcutEnd(k));
        if (std::min(d, t.size() - d) > 2 || cut.cars[0].score < 200) { std::fprintf(stderr, "Shortcut lane test failed\n"); return false; }
    }

    Race pickup; pickup.track = t; pickup.reset(); pickup.started = true; pickup.countdown = 0;
    int item = 0, itemIdx = pickup.track.itemIndex(item);
    seed(pickup.cars[0], itemIdx, 0.0f, -4.2f);
    pickup.cars[0].progress = (float)itemIdx;
    pickup.step(Controls(), false, 1.0f / 120.0f);
    if (!(pickup.cars[0].collectedItems & 1u) || pickup.cars[0].score < 100) { std::fprintf(stderr, "Item collection test failed\n"); return false; }

    Race points; points.track = t; points.reset(); points.started = true; points.countdown = 0;
    int driftIdx = points.track.size() / 2 + 30;
    seed(points.cars[0], driftIdx, 28.0f);
    points.cars[0].progress = (float)driftIdx;
    points.cars[0].vel += points.cars[0].right() * 9.0f;
    Controls drifting; drifting.brake = 1; drifting.steer = 1;
    for (int i = 0; i < 12; i++) points.step(drifting, false, 1.0f / 120.0f);
    if (points.cars[0].score <= 0) { std::fprintf(stderr, "Drift scoring test failed\n"); return false; }

    Race pass; pass.track = t; pass.reset(); pass.started = true; pass.countdown = 0;
    int passIdx = 90;
    seed(pass.cars[0], passIdx, 40.0f);
    pass.cars[0].progress = 90.0f;
    pass.cars[1].progress = 90.1f;
    if (pass.position() != 2) { std::fprintf(stderr, "Overtake setup failed\n"); return false; }
    pass.step(Controls(), false, 0.1f);
    if (pass.cars[0].score < 200) { std::fprintf(stderr, "Overtake scoring test failed\n"); return false; }
    return true;
}

static bool frontendTest() {
    Race race; race.track.build(); race.reset();
    RaceSession session;
    Options opt;
    constexpr int w = 960, h = 540;
    auto key = [&](SDL_Scancode code, bool repeat = false) {
        SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.scancode = code; e.key.repeat = repeat;
        session.input(e, race, opt, w, h);
    };
    auto point = [&](float x,float y) {
        SDL_Event e{}; e.type = SDL_MOUSEBUTTONDOWN; e.button.button = SDL_BUTTON_LEFT;
        e.button.x = (int)x; e.button.y = (int)y;
        session.input(e,race,opt,w,h);
    };
    auto click = [&](int row, float x) {
        MenuLayout layout(session.page, w, h);
        point(x,layout.rowTop(row)+14*layout.u);
    };
    auto garageClick = [&](UiRect r, float fraction = .5f) { point(r.x+r.w*fraction,r.y+r.h*.5f); };
    int frames = 0;
    auto advance = [&](float dt) { return session.advance(race, Controls(), true, dt, [&] { frames++; }); };
    auto fail = [](const char* what) { std::fprintf(stderr, "Frontend test failed: %s\n", what); return false; };

    key(SDL_SCANCODE_RETURN); key(SDL_SCANCODE_ESCAPE);
    if (race.started || session.page != Page::Title) return fail("setup does not start the race by selecting a track");
    GarageLayout circuits(GarageTab::Circuits,w,h);
    key(SDL_SCANCODE_LEFT);
    if (race.track.region != Region::Atlas) return fail("circuit selection wraps");
    for (int i=0; i<REGION_COUNT; ++i) {
        garageClick(circuits.field(i));
        if ((int)race.track.region != i || race.started || race.track.size() == 0) return fail("every circuit is selectable");
    }
    if (race.difficulty != Difficulty::Moderate) return fail("default match uses the original opponent difficulty");
    for (int i=0; i<DIFFICULTY_COUNT; ++i) {
        garageClick(circuits.difficultyButton(i));
        if ((int)race.difficulty != i || race.started) return fail("mouse selects any difficulty without starting the race");
    }
    garageClick(circuits.field((int)Region::Pacific));
    garageClick(circuits.tabButton((int)GarageTab::Car));
    GarageLayout vehicle(GarageTab::Car,w,h);
    if (session.garageTab != GarageTab::Car) return fail("vehicle tab");
    for (int i=0; i<vehicle.rows(); ++i) {
        garageClick(vehicle.field(i),.04f);
        if (session.garage.field(GarageTab::Car,i) != GarageSetup::count(GarageTab::Car,i)-1)
            return fail("vehicle selections wrap backwards, including the soft top");
        key(SDL_SCANCODE_RIGHT);
        if (session.garage.field(GarageTab::Car,i) != 0) return fail("vehicle selector returns to its first choice");
        garageClick(vehicle.field(i),.96f);
    }
    key(SDL_SCANCODE_TAB);
    GarageLayout driver(GarageTab::Driver,w,h);
    if (session.garageTab != GarageTab::Driver) return fail("keyboard driver tab");
    for (int i=0; i<driver.rows(); ++i) {
        for (int n=0; n<GarageSetup::count(GarageTab::Driver,i); ++n) {
            garageClick(driver.field(i),.96f);
            if (session.garage.field(GarageTab::Driver,i) != (n+1)%GarageSetup::count(GarageTab::Driver,i))
                return fail("driver customization can reach every option");
        }
        key(SDL_SCANCODE_LEFT);
    }
    garageClick(driver.gearbox());
    if (!race.manualTransmission || race.difficulty != Difficulty::Challenging)
        return fail("garage transmission selection preserves difficulty across circuits and tabs");
    key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_RIGHT);
    if (race.difficulty != Difficulty::Peaceful || race.started) return fail("keyboard difficulty selection wraps");
    key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_SPACE);
    if (!session.active() || !race.started || race.track.region != Region::Pacific || race.difficulty != Difficulty::Peaceful ||
        session.garage.car.model != 1 || session.garage.car.paint != 1 || session.garage.car.wheels != 1 || session.garage.car.roof != 1 ||
        session.garage.driver.pilot != optionCount(PILOTS)-1 || session.garage.driver.suit != optionCount(SUITS)-1 ||
        session.garage.driver.head != optionCount(HEADGEAR)-1) return fail("starting the race uses the selected difficulty, circuit, vehicle and driver");
    std::array<Uint8, SDL_NUM_SCANCODES> keys{};
    keys[SDL_SCANCODE_W] = keys[SDL_SCANCODE_A] = keys[SDL_SCANCODE_S] = 1;
    Controls in = session.drivingInput(keys.data());
    if (in.throttle != 1 || in.steer != -1 || in.brake != 1 || in.boost) return fail("W, A and S mapping");
    keys[SDL_SCANCODE_A] = 0;
    keys[SDL_SCANCODE_D] = 1;
    if (session.drivingInput(keys.data()).steer != 1) return fail("D steers right");
    keys[SDL_SCANCODE_LEFT] = 1;
    if (session.drivingInput(keys.data()).steer != 0) return fail("opposing steering inputs cancel");
    keys.fill(0);
    keys[SDL_SCANCODE_UP] = keys[SDL_SCANCODE_RIGHT] = keys[SDL_SCANCODE_DOWN] = 1;
    in = session.drivingInput(keys.data());
    if (!in.throttle || in.steer != 1 || !in.brake || in.boost) return fail("arrow mapping");

    advance(0);
    advance(0.75f);
    float countdown = race.countdown, clock = session.visualTime;
    key(SDL_SCANCODE_E);
    if (race.cars[0].gear != 2) return fail("manual shift up");
    key(SDL_SCANCODE_Q);
    if (race.cars[0].gear != 1) return fail("manual shift down");
    key(SDL_SCANCODE_ESCAPE);
    key(SDL_SCANCODE_ESCAPE, true);
    advance(10);
    key(SDL_SCANCODE_E);
    keys[SDL_SCANCODE_LSHIFT] = 1;
    if (session.page != Page::Pause || race.countdown != countdown || session.visualTime != clock ||
        race.cars[0].gear != 1 || session.drivingInput(keys.data()).boost)
        return fail("pause freezes countdown and ignores repeats and shifts");
    key(SDL_SCANCODE_ESCAPE);
    if (advance(10) || race.countdown != countdown) return fail("no countdown catch-up on resume");
    advance(7);
    if (race.time <= 0 || race.cars[0].speed() < 5) return fail("race continues after countdown pause");

    keys.fill(0);
    keys[SDL_SCANCODE_W] = keys[SDL_SCANCODE_SPACE] = keys[SDL_SCANCODE_RSHIFT] = 1;
    auto drive = [&] { session.advance(race, session.drivingInput(keys.data()), false, RaceSession::step, [&] { frames++; }); };
    const float charge = race.cars[0].boost;
    drive();
    if (race.cars[0].boosting || race.cars[0].boost != charge) return fail("Space and Right Shift do not trigger boost");
    keys[SDL_SCANCODE_LSHIFT] = 1;
    drive();
    if (!race.cars[0].boosting || race.cars[0].boost >= charge) return fail("Left Shift triggers boost");

    auto fixedTime = race.time;
    clock = session.visualTime;
    int fixedFrames = frames;
    std::array<V3, NUM_CARS> positions;
    for (int i = 0; i < NUM_CARS; i++) positions[i] = race.cars[i].pos;
    race.manualTransmission = false;
    int gear = race.cars[0].gear;
    key(SDL_SCANCODE_E);
    if (race.cars[0].gear != gear) return fail("automatic ignores shift up");
    key(SDL_SCANCODE_Q);
    if (race.cars[0].gear != gear) return fail("automatic ignores shift down");
    key(SDL_SCANCODE_ESCAPE);
    key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_SPACE);
    if (session.page != Page::Graphics) return fail("open graphics settings");
    MenuLayout graphics(session.page, w, h);
    click(0, graphics.qualityStart() + 8 * graphics.u);
    for (int row = 1; row <= 4; row++) click(row, graphics.right() - 20 * graphics.u);
    click(5, graphics.valueStart() + 10 * graphics.u);
    SDL_Event drag{}; drag.type = SDL_MOUSEMOTION; drag.motion.x = w;
    session.input(drag, race, opt, w, h);
    click(6,graphics.right()-20*graphics.u);
    if (opt.quality != Low || opt.rain || opt.reflections || opt.glow || opt.motionBlur || opt.vsync || opt.brightness != 1.6f)
        return fail("live quality, switches and brightness slider");
    const Options saved = opt;
    advance(10);
    if (frames != fixedFrames || race.time != fixedTime || session.visualTime != clock) return fail("pause freezes race and frame effects");
    for (int i = 0; i < NUM_CARS; i++) if (length(race.cars[i].pos - positions[i]) != 0) return fail("pause freezes every car");
    key(SDL_SCANCODE_ESCAPE);
    if (!session.active() || advance(10) || race.time != fixedTime || !(opt == saved)) return fail("Esc resumes directly from graphics");
    if (!advance(0.25f) || race.time <= fixedTime || race.time > fixedTime + 0.26f ||
        length(race.cars[0].pos - positions[0]) == 0) return fail("resume advances only new frame time");

    key(SDL_SCANCODE_ESCAPE);
    MenuLayout pause(Page::Pause, w, h);
    point(pause.tabCenter(1),pause.navHeight()*0.5f);
    if (session.page != Page::Graphics) return fail("graphics tab opens while paused");
    point(pause.tabCenter(2),pause.navHeight()*0.5f);
    if (session.page != Page::Controls) return fail("controls tab opens while paused");
    point(pause.closeX()+20*pause.u,pause.footer()+20*pause.u);
    if (!session.active() || advance(0.5f)) return fail("close resumes without simulating the paused time");
    key(SDL_SCANCODE_ESCAPE);
    click(3, pause.left() + 20);
    if (session.page != Page::Controls) return fail("open controls list");
    key(SDL_SCANCODE_SPACE);
    if (session.page != Page::Pause) return fail("return from controls");
    click(1, pause.left() + 20);
    if (!session.active() || race.time != 0 || race.countdown != 3.2f || !(opt == saved) ||
        race.track.region != Region::Pacific || race.difficulty != Difficulty::Peaceful || session.garage.car.model != 1)
        return fail("restart resets race only");
    key(SDL_SCANCODE_ESCAPE); key(SDL_SCANCODE_SPACE);
    if (!session.active()) return fail("resume button");
    key(SDL_SCANCODE_ESCAPE);
    click(4, pause.left() + 20);
    if (session.page != Page::Title || race.started || !(opt == saved) || race.track.region != Region::Pacific ||
        race.difficulty != Difficulty::Peaceful ||
        session.garage.car.roof != 1 || session.garage.driver.pilot != optionCount(PILOTS)-1)
        return fail("returning to garage keeps difficulty, circuit and customization");
    return true;
}

static bool audioPauseTest() {
    SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE);
    Audio audio;
    SDL_AudioDeviceID dev = openAudio(audio);
    bool ok = dev != 0;
    if (dev) {
        Race race; race.track.build(); race.reset();
        RaceSession session;
        session.enterRace(race);
        auto sync = [&] { updateAudio(dev, audio, session.active(), race.cars[0], false); };
        sync();
        ok = SDL_GetAudioDeviceStatus(dev) == SDL_AUDIO_PLAYING;
        session.escape(); sync();
        ok = ok && SDL_GetAudioDeviceStatus(dev) == SDL_AUDIO_PAUSED;
        float frozenPhase = audio.phase;
        SDL_Delay(45);
        ok = ok && audio.phase == frozenPhase;
        session.escape(); sync();
        ok = ok && SDL_GetAudioDeviceStatus(dev) == SDL_AUDIO_PLAYING;
        SDL_CloseAudioDevice(dev);
    }
    SDL_Quit();
    if (!ok) std::fprintf(stderr, "Audio pause/resume test failed\n");
    return ok;
}

static int simTest() {
    Track legacy; legacy.buildRoute(route(ORIGINAL_ROUTE,1.35f));
    if (!mechanicsTest(legacy)) return 2;
    std::printf("ramp, landing, boost pads, boost, manual gearing, shortcut, item, drift and overtake tests passed\n");
    if (!frontendTest() || !audioPauseTest()) return 2;
    std::printf("garage, difficulty selection, Left Shift boost, live graphics, pause, restart and quit tests passed\n");
    const float start = gaugeAngle(0), middle = gaugeAngle(.5f), end = gaugeAngle(1);
    if (std::cos(start) >= 0 || std::sin(start) >= 0 || std::sin(middle) < .99f ||
        std::cos(end) <= 0 || std::sin(end) >= 0 || gaugeAngle(-1) != start || gaugeAngle(2) != end) {
        std::fprintf(stderr,"Gauge sweep does not run from lower left across the top to lower right\n");
        return 2;
    }
    for (int n=1; n<=32; ++n) {
        if (gaugeAngle(n/32.f) >= gaugeAngle((n-1)/32.f)) {
            std::fprintf(stderr,"Gauge sweep must be clockwise at every reading\n");
            return 2;
        }
    }
    std::printf("clockwise calibrated speedometer and tachometer sweep passed\n");

    Race race;
    for (int region=0; region<REGION_COUNT; ++region) {
        race.track.build(Region(region));
        const Track& t = race.track;
        const char* name = regionInfo(t.region).name;
        if (t.length_ <= legacy.length_ || t.max.x-t.min.x <= legacy.max.x-legacy.min.x ||
            t.max.y-t.min.y <= legacy.max.y-legacy.min.y) {
            std::fprintf(stderr,"%s is not larger than the original circuit\n",name); return 2;
        }
        float minSep = 1e9f;
        for (int i=0; i<t.size(); i+=4) for (int j=i+92; j<t.size() && j<i+t.size()-90; j+=4) {
            V3 d = t.p[i] - t.p[j];
            minSep = std::min(minSep,dot(d,d));
        }
        if (std::sqrt(minSep) < 2*BARRIER_OFF+10) {
            std::fprintf(stderr,"%s has intersecting or overlapping road sections\n",name); return 2;
        }
        if (!mechanicsTest(t)) { std::fprintf(stderr,"Mechanics regression on %s\n",name); return 2; }
        float rivalTime[DIFFICULTY_COUNT] = {};
        for (int d=0; d<DIFFICULTY_COUNT; ++d) {
            race.difficulty = Difficulty(d);
            race.reset(); race.started = true;
            for (int step = 0; step < 120 * 650 && race.finishers < NUM_CARS; ++step)
                race.step(Controls(), true, RaceSession::step);
            if (race.finishers != NUM_CARS || race.playerPlace < 1 || race.playerPlace > NUM_CARS ||
                race.cars[0].lapsDone != TOTAL_LAPS || race.score < 250) {
                std::fprintf(stderr,"%s (%s) did not complete a scored four-driver race (finishers: %d)\n",
                             name,difficultyName(race.difficulty),race.finishers);
                return 2;
            }
            for (int i=1; i<NUM_CARS; ++i) rivalTime[d] += race.cars[i].finishTime / (NUM_CARS - 1);
            if (d > 0 && rivalTime[d] >= rivalTime[d-1] * 0.99f) {
                std::fprintf(stderr,"%s rivals not meaningfully faster on %s (%.1f s vs %.1f s)\n",
                             name,difficultyName(race.difficulty),rivalTime[d],rivalTime[d-1]);
                return 2;
            }
        }
        std::printf("%s: %.0f m (original %.0f m), %d/%d finished at each difficulty; mean rival times %.1f / %.1f / %.1f s\n",
                    name,t.length_,legacy.length_,race.finishers,NUM_CARS,rivalTime[0],rivalTime[1],rivalTime[2]);
    }
    return 0;
}

// ============================================================ main
int main(int argc, char* argv[]) {
    const char* shot = nullptr;
    float shotTime = 0;
    int width = 1280, height = 720;
    bool autopilot = false, mute = false, startInGarage = false;
    Region region = Region::Coast;
    GarageTab startingTab = GarageTab::Circuits;
    Options opt;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--simtest") return simTest();
        else if (a == "--shot" && i + 2 < argc) { shot = argv[++i]; shotTime = (float)std::atof(argv[++i]); }
        else if (a == "--region" && i + 1 < argc) {
            int n = std::atoi(argv[++i]);
            if (n >= 1 && n <= REGION_COUNT) region = Region(n - 1);
            else std::fprintf(stderr,"Use --region with a circuit number from 1 to %d\n",REGION_COUNT);
        } else if (a == "--preview" && i + 1 < argc) {
            std::string mode = argv[++i];
            if (mode=="circuits" || mode=="car" || mode=="driver") {
                startInGarage = true;
                startingTab = mode=="car" ? GarageTab::Car : mode=="driver" ? GarageTab::Driver : GarageTab::Circuits;
            } else std::fprintf(stderr,"Use --preview circuits, car or driver\n");
        }
        else if (a == "--size" && i + 2 < argc) { width = std::atoi(argv[++i]); height = std::atoi(argv[++i]); }
        else if (a == "--grade" && i + 1 < argc) opt.grade = std::max(0, std::min(LUT_PRESETS - 1, std::atoi(argv[++i])));
        else if (a == "--camera" && i + 1 < argc) opt.camera = std::max(0, std::min(2, std::atoi(argv[++i])));
        else if (a == "--graphics" && i + 1 < argc) {
            std::string mode = argv[++i];
            if (mode == "low") opt.quality = Low;
            else if (mode == "mid" || mode == "medium") opt.quality = Medium;
            else if (mode == "high") opt.quality = High;
            else std::fprintf(stderr, "Unknown graphics mode '%s'; using %s\n", mode.c_str(), qualityName(opt.quality));
        }
        else if (a == "--vsync" && i + 1 < argc) {
            std::string mode = argv[++i];
            if (mode == "on") opt.vsync = true;
            else if (mode == "off") opt.vsync = false;
            else std::fprintf(stderr, "Unknown VSync mode '%s'; using default\n", mode.c_str());
        }
        else if (a == "--autopilot") autopilot = true;
        else if (a == "--mute") mute = true;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);  // required on macOS
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window* window = SDL_CreateWindow("Afterboost", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) { std::fprintf(stderr, "Window failed: %s\n", SDL_GetError()); return 1; }
    SDL_SetWindowMinimumSize(window, 540, 360);
    SDL_GLContext ctx = SDL_GL_CreateContext(window);
    if (!ctx) { std::fprintf(stderr, "OpenGL 3.3 context failed: %s\n", SDL_GetError()); return 1; }
    opt.vsync = setVsync(opt.vsync);
    loadGL();

    Race race; race.track.build(region); race.reset();
    RaceSession session;
    session.showGarage(startingTab,race);
    if (!startInGarage && (autopilot || shot)) session.enterRace(race);
    static Renderer ren; ren.init(race.track);

    Audio audio;
    SDL_AudioDeviceID dev = !shot && !mute ? openAudio(audio) : 0;
    auto updateMotion = [&] {
        ren.updateCamera(race.cars[0], opt, RaceSession::step);
        ren.recordTrails(race,session.garage,session.visualTime);
    };

    if (shot && session.active()) {
        autopilot = true;
        session.frameBoundary = false;
        for (int i = 0; i < (int)(shotTime / RaceSession::step); i++)
            session.advance(race, Controls(), true, RaceSession::step, updateMotion);
        session.resetView = !ren.camInit;
    }

    const float counterFrequency = (float)SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter(), lastPresent = last;
    float fps = 60;
    float garageTime = shot ? shotTime : 0.f, previewTime = garageTime;
    bool running = true, sceneValid = false;
    while (running) {
        Options before = opt;
        Page previousPage = session.page;
        GarageTab previousTab = session.garageTab;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (!shot) {
                int windowW, windowH; SDL_GetWindowSize(window, &windowW, &windowH);
                session.input(e, race, opt, windowW, windowH);
            }
        }
        if (!running) break;
        if (before.vsync != opt.vsync) opt.vsync = setVsync(opt.vsync);
        if (ren.worldRegion != race.track.region) { ren.buildWorld(race.track); sceneValid = false; }
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        Controls in = session.drivingInput(keys);

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = std::min(0.1f, (float)(now - last) / counterFrequency);
        last = now;
        if (session.resetView) {
            ren.resetMotion();
            if (session.active()) updateMotion();
            session.resetView = false;
            sceneValid = false;
        }
        bool moved = !shot && session.advance(race, in, autopilot, dt, updateMotion);
        updateAudio(dev, audio, session.active(), race.cars[0], in.throttle > 0 || autopilot);

        int w, h; SDL_GL_GetDrawableSize(window, &w, &h);
        if (w < 64 || h < 64) { sceneValid = false; SDL_Delay(30); continue; }
        bool garage = session.page == Page::Title;
        UiRect preview = GarageLayout(session.garageTab,w,h).preview();
        if (garage && !shot) {
            garageTime += dt;
            if (session.garageTab != GarageTab::Circuits && garageTime - previewTime >= 1.0f/30.0f) {
                previewTime = garageTime;
                sceneValid = false;
            }
        }
        if (ren.resize(w,h,opt,garage ? &preview : nullptr) || moved || !(opt == before) ||
            (garage && (previousTab != session.garageTab || previousPage != Page::Title))) sceneValid = false;
        if (sceneValid && session.active() && previousPage == Page::Race) { SDL_Delay(1); continue; }
        if (!sceneValid) {
            const auto& region = regionInfo(race.track.region);
            if (garage) {
                Car display = ren.preview(race,session,previewTime);
                ViewKind kind = ViewKind((int)session.garageTab + 1);
                ren.render(display,region,opt,previewTime,kind);
            } else {
                ren.updateCars(race,session.garage,session.braking,session.visualTime);
                ren.render(race.cars[0],region,opt,session.visualTime,ViewKind::Race);
            }
            sceneValid = true;
        }
        float presentedDt = (float)(now - lastPresent) / counterFrequency;
        if (presentedDt > 0 && session.active()) fps = lerpf(fps, 1.0f / presentedDt, 0.05f);
        lastPresent = now;
        bool paused = !session.active() && race.started;
        ren.present(paused,garage ? &preview : nullptr);
        if (session.active()) ren.drawHud(race,opt,autopilot,shot ? 60 : fps);
        ren.drawMenu(race, session, opt);
        ren.hud.flush(w, h);
        ren.type.flush(w,h);
        if (shot) { saveBMP(shot, w, h); running = false; }
        SDL_GL_SwapWindow(window);
        if (!session.active() && !opt.vsync) SDL_Delay(16);
    }

    if (dev) SDL_CloseAudioDevice(dev);
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
