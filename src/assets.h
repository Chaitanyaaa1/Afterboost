// Everything is generated in code: PBR texture sets, meshes and grading LUTs.
#pragma once
#include "math3d.h"
#include <cstdint>
#include <functional>
#include <vector>

// ---- tileable noise ----------------------------------------------------------
inline float hashf(int x, int y, int s) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}
inline float tnoise(float u, float v, int period, int seed) {
    float x = u * period, y = v * period;
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto H = [&](int a, int b) { return hashf(((a % period) + period) % period, ((b % period) + period) % period, seed); };
    return lerpf(lerpf(H(xi, yi), H(xi + 1, yi), fx), lerpf(H(xi, yi + 1), H(xi + 1, yi + 1), fx), fy);
}
inline float tfbm(float u, float v, int period, int seed, int oct = 4) {
    float s = 0, a = 0.5f, total = 0;
    for (int i = 0; i < oct; i++) { s += a * tnoise(u, v, period << i, seed + i); total += a; a *= 0.5f; }
    return s / total;
}

// ---- PBR texture sets ----------------------------------------------------------
struct PBRImage { int size; std::vector<uint8_t> albedo, normal, orm; };
struct Texel { V3 color; float height, rough, ao, emissive; };

inline PBRImage makePBR(int size, float bump, const std::function<Texel(float, float)>& f) {
    PBRImage img{size, {}, {}, {}};
    img.albedo.resize(size * size * 4); img.normal.resize(size * size * 4); img.orm.resize(size * size * 4);
    std::vector<float> h(size * size);
    auto b = [](float v) { return (uint8_t)(clampf(v, 0, 1) * 255 + 0.5f); };
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            Texel t = f((x + 0.5f) / size, (y + 0.5f) / size);
            int i = y * size + x; h[i] = t.height;
            uint8_t* a = &img.albedo[i * 4]; a[0] = b(t.color.x); a[1] = b(t.color.y); a[2] = b(t.color.z); a[3] = 255;
            uint8_t* o = &img.orm[i * 4]; o[0] = b(t.ao); o[1] = b(t.rough); o[2] = 0; o[3] = b(t.emissive);
        }
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = h[y * size + (x + 1) % size] - h[y * size + (x + size - 1) % size];
            float dy = h[((y + 1) % size) * size + x] - h[((y + size - 1) % size) * size + x];
            V3 n = normalize(V3(-dx * bump, -dy * bump, 1));
            uint8_t* o = &img.normal[(y * size + x) * 4];
            o[0] = b(n.x * 0.5f + 0.5f); o[1] = b(n.y * 0.5f + 0.5f); o[2] = b(n.z * 0.5f + 0.5f); o[3] = 255;
        }
    return img;
}

enum TexId { TEX_ASPHALT, TEX_CONCRETE, TEX_PAINT, TEX_STONE, TEX_PLATE, TEX_FABRIC, TEX_COUNT };

inline PBRImage makeTexture(int id) {
    switch (id) {
    case TEX_ASPHALT:
        return makePBR(512, .58f, [](float u, float v) {
            float grain = tnoise(u, v, 192, 1), patch = tfbm(u, v, 6, 9);
            float stone = tnoise(u, v, 96, 5) > 0.78f ? 0.09f : 0.0f;
            float c = 0.17f + grain * 0.10f + stone + (patch - 0.5f) * 0.10f;
            return Texel{V3(c, c, c * 1.04f), grain*.31f + stone*2, .58f + patch*.3f, .88f + grain*.12f, 0};
        });
    case TEX_CONCRETE:
        return makePBR(256, .70f, [](float u, float v) {
            float a = tfbm(u, v, 5, 31), g = tnoise(u, v, 128, 33);
            float seam = (u < 0.012f || v < 0.012f) ? 1.0f : 0.0f;
            float c = .61f + (a-.5f)*.19f + (g-.5f)*.075f - seam*.18f;
            return Texel{V3(c,c,c),g*.14f-seam*.38f,.73f+a*.19f,1.0f-seam*.36f,0};
        });
    case TEX_PAINT:
        return makePBR(256, 0.35f, [](float u, float v) {
            float flake = tnoise(u, v, 200, 41);
            float c = 0.93f + flake * 0.07f;
            return Texel{V3(c, c, c), flake, 0.75f + flake * 0.25f, 1.0f, 0};
        });
    case TEX_PLATE:
        return makePBR(128, 0.0f, [](float u,float v) {
            constexpr int mark[][5] = {{5,7,7,7,5},{7,1,2,2,2},{0,0,7,0,0},{7,5,5,5,7},{5,5,7,1,1},{7,1,7,4,7}};
            int x = (int)((1-u)*24)-1, y = (int)((1-v)*9)-2;
            bool ink = x >= 0 && x < 23 && y >= 0 && y < 5 && x % 4 != 3 &&
                       (mark[x/4][y] & (4 >> (x%4))) != 0;
            bool edge = u < 0.035f || u > 0.965f || v < 0.06f || v > 0.94f;
            float c = ink ? 0.10f : edge ? 0.28f : 0.79f;
            return Texel{V3(c*0.91f,c,c),0,0.65f,1,0};
        });
    case TEX_FABRIC:
        return makePBR(128,.36f,[](float u,float v) {
            float strand = tnoise(u,v,94,62), weave = std::sin(u*PI*64)*std::sin(v*PI*64);
            float c = .78f + .13f*strand + .040f*weave;
            return Texel{{c,c,c},.12f*weave+.1f*strand,.90f,.93f+.07f*strand,0};
        });
    default:
        return makePBR(256, .53f, [](float u, float v) {
            float grit = tnoise(u, v, 125, 51), patch = tfbm(u, v, 7, 52);
            float c = .76f + (grit-.5f)*.11f + (patch-.5f)*.22f;
            return Texel{{c,c,c},grit*.20f+patch*.63f,.86f,.86f+.14f*patch,0};
        });
    }
}

// ---- meshes --------------------------------------------------------------------
struct Vertex { V3 p, n; V2 uv; };
struct Mesh {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    void tri(V3 a, V3 b, V3 c, V3 na, V3 nb, V3 nc, V2 ta = {}, V2 tb = {}, V2 tc = {}) {
        uint32_t s = (uint32_t)v.size();
        v.push_back({a, na, ta}); v.push_back({b, nb, tb}); v.push_back({c, nc, tc});
        i.push_back(s); i.push_back(s + 1); i.push_back(s + 2);
    }
    void quad(V3 a, V3 b, V3 c, V3 d, V3 n) {
        tri(a, b, c, n, n, n, {0, 0}, {1, 0}, {1, 1});
        tri(a, c, d, n, n, n, {0, 0}, {1, 1}, {0, 1});
    }
};

// Convex side profile (z, y) extruded along x; widths can narrow with height.
inline Mesh prism(const std::vector<V2>& prof, float halfLo, float halfHi) {
    Mesh m;
    float y0 = 1e9f, y1 = -1e9f, cz = 0, cy = 0;
    for (const V2& q : prof) { y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); cz += q.x; cy += q.y; }
    cz /= prof.size(); cy /= prof.size();
    auto hw = [&](float y) { return lerpf(halfLo, halfHi, y1 > y0 ? (y - y0) / (y1 - y0) : 0); };
    V3 centre(0, cy, cz);
    auto face = [&](V3 a, V3 b, V3 c) {
        V3 n = normalize(cross(b - a, c - a));
        if (dot(n, (a + b + c) * (1.0f / 3) - centre) < 0) n = n * -1.0f;
        m.tri(a, b, c, n, n, n, {a.z, a.y}, {b.z, b.y}, {c.z, c.y});
    };
    size_t k = prof.size();
    auto P = [&](size_t i, float s) { return V3(s * hw(prof[i].y), prof[i].y, prof[i].x); };
    for (size_t i = 0; i < k; i++) {
        size_t j = (i + 1) % k;
        face(P(i, -1), P(j, -1), P(j, 1));
        face(P(i, -1), P(j, 1), P(i, 1));
    }
    for (size_t i = 1; i + 1 < k; i++) {
        face(P(0, -1), P(i, -1), P(i + 1, -1));
        face(P(0, 1), P(i, 1), P(i + 1, 1));
    }
    return m;
}
inline Mesh boxMesh() { // unit cube centred on the origin
    return prism({{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}, 0.5f, 0.5f);
}

inline Mesh panelMesh() {
    Mesh m;
    m.quad({-0.5f, -0.5f, 0}, {0.5f, -0.5f, 0}, {0.5f, 0.5f, 0}, {-0.5f, 0.5f, 0}, {0, 0, 1});
    return m;
}
// Cylinder or cone along +Y from 0 to 1 with radius r0 at the bottom and r1 at the top.
inline Mesh cylinderMesh(float r0, float r1, int seg) {
    Mesh m;
    for (int s = 0; s < seg; s++) {
        float a = 2 * PI * s / seg, b = 2 * PI * (s + 1) / seg;
        V3 da(std::cos(a), 0, std::sin(a)), db(std::cos(b), 0, std::sin(b));
        V3 A = da * r0, B = db * r0, C = db * r1 + V3(0, 1, 0), D = da * r1 + V3(0, 1, 0);
        V3 na = normalize(da + V3(0, r0 - r1, 0)), nb = normalize(db + V3(0, r0 - r1, 0));
        float u0 = (float)s / seg, u1 = (float)(s + 1) / seg;
        m.tri(A, B, C, na, nb, nb, {u0, 0}, {u1, 0}, {u1, 1});
        m.tri(A, C, D, na, nb, na, {u0, 0}, {u1, 1}, {u0, 1});
        V3 up(0, 1, 0), dn(0, -1, 0);
        m.tri(V3(0, 1, 0), D, C, up, up, up);
        m.tri(V3(0, 0, 0), B, A, dn, dn, dn);
    }
    return m;
}

inline Mesh sphereMesh(int slices, int stacks) {
    Mesh m;
    auto point = [&](int i, int j) {
        float a = i * (2 * PI / slices), b = j * (PI / stacks);
        return V3(std::sin(b) * std::cos(a), std::cos(b), std::sin(b) * std::sin(a));
    };
    for (int j = 0; j < stacks; j++) for (int i = 0; i < slices; i++) {
        V3 a = point(i,j), b = point(i + 1,j), c = point(i + 1,j + 1), d = point(i,j + 1);
        float u = (float)i/slices, v = (float)j/stacks;
        float u1 = (float)(i+1)/slices, v1 = (float)(j+1)/stacks;
        if (j > 0) m.tri(a,b,c,a,b,c,{u,v},{u1,v},{u1,v1});
        if (j + 1 < stacks) m.tri(a,c,d,a,c,d,{u,v},{u1,v1},{u,v1});
    }
    return m;
}

inline M4 segmentPose(V3 a, V3 b, float radius) {
    V3 d = b - a, y = normalize(d);
    V3 x = normalize(cross(std::fabs(y.y) > 0.93f ? V3(1,0,0) : V3(0,1,0), y)), z = cross(x,y);
    M4 m = translate(a);
    m.m[0] = x.x * radius; m.m[1] = x.y * radius; m.m[2] = x.z * radius;
    m.m[4] = d.x; m.m[5] = d.y; m.m[6] = d.z;
    m.m[8] = z.x * radius; m.m[9] = z.y * radius; m.m[10] = z.z * radius;
    return m;
}

// ---- colour-grading lookup tables --------------------------------------------
constexpr int LUT_PRESETS = 5;

inline V3 gradeColor(int preset, V3 c) {
    float l = c.x * 0.2126f + c.y * 0.7152f + c.z * 0.0722f;
    auto sat = [&](V3 x, float s) { float g = x.x * 0.2126f + x.y * 0.7152f + x.z * 0.0722f; return V3(g, g, g) + (x - V3(g, g, g)) * s; };
    auto curve = [](float v, float k) { float s = v * v * (3 - 2 * v); return lerpf(v, s, k); };
    V3 o = c;
    if (preset == 0) {
        o = sat(c, 1.14f) + V3(0.035f, 0.0f, -0.02f) * l + V3(0.012f, 0.0f, 0.028f) * (1 - l);
        o = V3(curve(o.x, 0.2f), curve(o.y, 0.2f), curve(o.z, 0.2f));
    } else if (preset == 1) {
        o = c + V3(-0.07f, 0.015f, 0.07f) * (1 - l) * (1 - l) + V3(0.08f, 0.02f, -0.08f) * l;
        o = V3(curve(o.x, 0.35f), curve(o.y, 0.35f), curve(o.z, 0.35f));
    } else if (preset == 2) {
        float g = curve(l, 0.55f); o = V3(g * 1.02f, g, g * 0.97f);
    } else if (preset == 4) {
        o = sat(c, 1.06f);
    }
    return V3(clampf(o.x, 0, 1), clampf(o.y, 0, 1), clampf(o.z, 0, 1));
}
