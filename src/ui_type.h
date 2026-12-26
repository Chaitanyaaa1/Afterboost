#pragma once
#include "gl.h"
#include "math3d.h"
#include "ui_font_atlas.h"
#include <cstdint>
#include <string_view>
#include <vector>

struct InterfaceType {
    struct Vertex { V2 pos, uv; float color[4]; };
    std::vector<Vertex> vertices;
    GLuint vao = 0, vbo = 0, atlas = 0, program = 0;

    void init(GLuint p) {
        program = p;
        std::vector<uint8_t> packed, pixels;
        uint32_t pending = 0;
        int bits = 0;
        for (const char* chunk : ui_atlas::pixels) for (const char* c = chunk; *c && *c != '='; ++c) {
            int v = *c >= 'A' && *c <= 'Z' ? *c-'A' : *c >= 'a' && *c <= 'z' ? *c-'a'+26 :
                    *c >= '0' && *c <= '9' ? *c-'0'+52 : *c == '+' ? 62 : 63;
            pending = (pending << 6) | v;
            bits += 6;
            if (bits >= 8) { bits -= 8; packed.push_back((uint8_t)(pending >> bits)); }
        }
        pixels.reserve(ui_atlas::width * ui_atlas::height);
        for (size_t i = 0; i < packed.size();) {
            uint8_t code = packed[i++];
            int count = (code & 127) + 1;
            if (code & 128) pixels.insert(pixels.end(),count,packed[i++]);
            else { pixels.insert(pixels.end(),packed.begin()+i,packed.begin()+i+count); i += count; }
        }
        glGenTextures(1,&atlas); glBindTexture(GL_TEXTURE_2D,atlas);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,ui_atlas::width,ui_atlas::height,0,GL_RED,GL_UNSIGNED_BYTE,pixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glGenVertexArrays(1,&vao); glBindVertexArray(vao);
        glGenBuffers(1,&vbo); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        auto attr = [](int i,int n,size_t offset) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i,n,GL_FLOAT,0,sizeof(Vertex),reinterpret_cast<void*>(offset));
        };
        attr(0,2,offsetof(Vertex,pos)); attr(1,2,offsetof(Vertex,uv)); attr(2,4,offsetof(Vertex,color));
    }

    static const ui_atlas::Glyph& glyph(char c, bool bold) {
        int code = c >= ' ' && c <= '~' ? c : '?';
        return ui_atlas::glyphs[(bold ? 95 : 0) + code - ' '];
    }
    static float width(std::string_view label, float size, bool bold, float tracking = 0) {
        float x = 0;
        for (char c : label) x += glyph(c,bold).advance*(size/(64*ui_atlas::em)) + tracking;
        return x;
    }
    void text(float x,float baseline,float size,bool bold,std::string_view label,const float* c,float tracking = 0) {
        float s = size/ui_atlas::em;
        for (char ch : label) {
            const auto& g = glyph(ch,bold);
            if (g.w) {
                float l=x+g.left*s, r=l+g.w*s, t=baseline-g.top*s, b=t-g.h*s;
                float u0=g.x/(float)ui_atlas::width, u1=(g.x+g.w)/(float)ui_atlas::width;
                float v0=g.y/(float)ui_atlas::height, v1=(g.y+g.h)/(float)ui_atlas::height;
                auto add = [&](float x,float y,float u,float v) { vertices.push_back({{x,y},{u,v},{c[0],c[1],c[2],c[3]}}); };
                add(l,t,u0,v0); add(l,b,u0,v1); add(r,b,u1,v1);
                add(l,t,u0,v0); add(r,b,u1,v1); add(r,t,u1,v0);
            }
            x += g.advance*s/64 + tracking;
        }
    }
    void flush(int w,int h) {
        if (vertices.empty()) return;
        glUseProgram(program);
        glUniform2f(glGetUniformLocation(program,"uScreen"),(float)w,(float)h);
        glUniform1i(glGetUniformLocation(program,"uFont"),0);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,atlas);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_DYNAMIC_DRAW);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES,0,(GLsizei)vertices.size());
        glDisable(GL_BLEND);
        vertices.clear();
    }
};
