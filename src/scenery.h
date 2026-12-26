#pragma once
#include "assets.h"
#include "game.h"
#include <array>

namespace scenery {

enum Shape { Stone, Plaster, CurtainWall, PunchedWall, Storefront, Trim, Roof, Trunk, Palm, Pine, Shrub,
             Mesa, Mountain, Dune, Water, ShapeCount };
struct Piece { M4 pose; V3 tint; float emission; };
using Props = std::array<std::vector<Piece>, ShapeCount>;

inline Mesh chamferedBlock() {
    const V2 ring[] = {{-.46f,-.5f},{.46f,-.5f},{.5f,-.46f},{.5f,.46f},{.46f,.5f},{-.46f,.5f},{-.5f,.46f},{-.5f,-.46f}};
    Mesh m;
    for (int i = 0; i < 8; ++i) {
        V2 a = ring[i], b = ring[(i + 1) % 8];
        V3 p(a.x,-.5f,a.y), q(b.x,-.5f,b.y), up(0,1,0);
        m.quad(p,q,q+up,p+up,normalize(V3(b.y-a.y,0,a.x-b.x)));
        m.tri({0,.5f,0},p+up,q+up,up,up,up);
        m.tri({0,-.5f,0},q,p,up*-1,up*-1,up*-1);
    }
    return m;
}

inline Mesh palmCrown() {
    Mesh m;
    for (int i = 0; i < 10; ++i) {
        float seed = hashf(i,20,8), angle = i * 2.399963f;
        V3 f(std::cos(angle),0,std::sin(angle)), s(-f.z,0,f.x);
        auto rib = [&](float t) {
            float h = std::sin(t * PI * .9f) * (.28f + seed*.37f) - t*t*(.30f+seed*.44f);
            return f*(t*(.64f+seed*.36f)) + V3(0,h,0);
        };
        for (int j=0; j<10; ++j) {
            float a = j*.1f, b = (j+1)*.1f, t = lerpf(.11f,.91f,j/10.f);
            V3 p = rib(a), q = rib(b), across = s*(.014f*(1-a)+.002f);
            m.quad(p-across,p+across,q+across,q-across,{0,1,0});
            float w = std::sin(t*PI)*(.18f+seed*.10f);
            for (int sign : {-1,1}) {
                V3 n = s*(float)sign;
                V3 root = rib(t), heel = rib(t+.054f), mid = rib(t+.078f)+n*w*.61f+V3(0,-w*.39f,0);
                V3 tip = rib(std::min(.999f,t+.17f))+n*w+V3(0,-w*.86f,0);
                V3 normal = normalize(cross(heel-root,mid-root))*(float)sign;
                m.tri(root,heel,mid,normal,normal,normal);
                m.tri(root,mid,tip,normal,normal,normalize(normal+V3(0,.8f,0)));
            }
        }
    }
    return m;
}

inline Mesh relief(Shape kind) {
    constexpr int sides = 26, rings = 5;
    Mesh m;
    auto ring = [&](int i, int j) {
        float a = i * (2 * PI / sides), s = hashf(i % sides, (int)kind, 76);
        if (kind == Dune) {
            float r = j / (float)rings;
            return V3(r*std::cos(a) + 0.33f*(1-r), (1-r*r)*(0.67f+0.33f*std::cos(a)*r), r*std::sin(a));
        }
        constexpr float mesaR[] = {0.14f,.47f,.57f,.66f,.99f,1.12f};
        constexpr float mesaY[] = {1,0.99f,.94f,.55f,.15f,0};
        constexpr float peakR[] = {.02f,.20f,.44f,.61f,.83f,1.12f};
        constexpr float peakY[] = {1,.83f,.65f,.43f,.17f,0};
        float r = (kind == Mesa ? mesaR[j] : peakR[j])*(.80f + s*.38f);
        float h = (kind == Mesa ? mesaY[j] : peakY[j]);
        h += (hashf(i % sides,j,63)-.5f)*.14f*std::sin(h*PI);
        float bias = kind == Mountain ? .28f*(1-h) : .06f*h;
        return V3(std::cos(a)*r+bias,h,std::sin(a)*r);
    };
    auto normal = [&](V3 p) {
        float x = p.x - .33f, yy = .85f + .33f*p.x;
        return normalize(V3(x*2.0f, yy, p.z*1.45f));
    };
    for (int i = 0; i < sides; ++i) {
        if (kind != Dune) m.tri({0,1,0},ring(i,0),ring(i+1,0),{0,1,0},{0,1,0},{0,1,0});
        for (int j = 0; j < rings; ++j) {
            V3 a = ring(i,j), b = ring(i+1,j), c = ring(i+1,j+1), d = ring(i,j+1);
            if (kind == Dune) {
                if (j > 0) m.tri(a,b,c,normal(a),normal(b),normal(c));
                m.tri(a,c,d,normal(a),normal(c),normal(d));
            } else {
                V3 n = normalize(cross(b-a,d-a));
                if (dot(n,V3(a.x,0,a.z)) < 0) n = n * -1;
                m.quad(a,b,c,d,n);
            }
        }
    }
    return m;
}

inline Mesh pineCrown() {
    Mesh m;
    for (int tier = 0; tier < 5; ++tier) {
        float y = .15f + tier*.15f, radius = 1.0f-tier*.155f;
        auto p = [&](int k) {
            float a = k * (PI/8), r = radius * (.78f + .30f*hashf(k % 16,tier,93));
            return V3(r*std::cos(a),y-.08f*hashf(k % 16,tier,94),r*std::sin(a));
        };
        for (int k = 0; k < 16; ++k) {
            V3 a = p(k), b = p(k+1), top(0,y+.26f,0), low(0,y-.035f,0);
            V3 n = normalize(V3(a.x+b.x, 1.8f, a.z+b.z));
            m.tri(a,b,top,n,n,{0,1,0});
            m.tri(a,low,b,{0,-1,0},{0,-1,0},{0,-1,0});
        }
    }
    return m;
}

struct District {
    const Track& track;
    const std::vector<V3>& shortcuts;
    Props pieces;
    struct Lot { V3 pos; float radius; };
    std::vector<Lot> lots;

    explicit District(const Track& t, const std::vector<V3>& cut) : track(t), shortcuts(cut) {}

    void place(Shape shape, const M4& pose, V3 color, float e = 0) { pieces[shape].push_back({pose,color,e}); }
    void part(Shape shape, const M4& base, V3 p, V3 size, V3 color, float e = 0) {
        place(shape,base*translate(p)*scaleM(size.x,size.y,size.z),color,e);
    }
    bool clear(V3 p, float margin, float fromRoad = 14.0f) const {
        for (int i = 0; i < track.size(); i += 6) {
            V3 d = track.p[i] - p;
            if (dot(d,d) < (margin + fromRoad + 1.5f)*(margin + fromRoad + 1.5f)) return false;
        }
        for (V3 q : shortcuts) if (length(q-p) < margin + 6.5f) return false;
        return true;
    }
    bool occupy(V3 p, float radius) {
        if (!clear(p,radius)) return false;
        for (const Lot& lot : lots) if (length(lot.pos-p) < lot.radius+radius+1.0f) return false;
        lots.push_back({p,radius});
        return true;
    }
    bool landscaped(V3 p, float size) const {
        if (!clear(p,size,10.5f)) return false;
        for (const Lot& lot : lots) if (length(lot.pos-p) < lot.radius+size*.65f) return false;
        return true;
    }

    void rooftop(const M4& m,float w,float h,float d,V3 color,int seed) {
        part(Stone,m,{w*.18f,h+1.0f,-d*.11f},{w*.31f,2.0f,d*.35f},color*.78f);
        for (int i = 0; i < 3; ++i) {
            float z = (i-1)*d*.21f;
            part(Trim,m,{-w*.18f,h+.44f,z},{1.8f,.88f,1.22f},{.47f,.50f,.51f});
            if (i == seed % 3) part(Trim,m,{w*.31f,h+2.2f,z},{.15f,4.4f,.15f},{.43f,.45f,.49f});
        }
    }

    void cityBlock(V3 p, float yaw, float w, float d, float h, int style, bool close, int seed) {
        const M4 m = translate(p)*rotY(yaw);
        V3 ivory(.91f,.83f,.70f), plaster(.66f,.72f,.77f), dark(.32f,.36f,.38f);
        bool deco = style == 0, condo = style == 1, tower = style == 2;
        constexpr V3 paint[] = {{.92f,.76f,.63f},{.76f,.87f,.80f},{.89f,.80f,.82f},{.94f,.87f,.71f},{.80f,.87f,.93f}};
        V3 wall = deco ? paint[(unsigned)seed%5] : condo ? V3(.82f,.83f,.79f) : tower ? plaster*.78f : V3(.77f,.61f,.49f);
        V3 pane = tower ? V3(.67f,.82f,.98f) : deco ? V3(.93f,.80f,.68f) : V3(.78f,.83f,.79f);
        float lobby = tower ? 6.3f : 4.25f;
        part(Stone,m,{0,.43f,0},{w+2.6f,.86f,d+2.4f},wall*.68f);
        part(Storefront,m,{0,lobby*.5f,0},{w*.98f,lobby,d*.98f},pane);
        part(Stone,m,{0,lobby+.08f,0},{w+.32f,.55f,d+.32f},wall);
        if (close && (deco || !tower)) {
            for (int side : {-1,1}) {
                V3 awning = paint[(unsigned)(seed+1)%5]*.48f;
                part(Trim,m,{0,3.08f,side*(d*.5f+.57f)},{w*.64f,.28f,1.50f},deco?awning:dark);
                part(Trim,m,{0,2.95f,side*(d*.5f+.91f)},{w*.45f,.076f,.21f},{1,.81f,.55f},.85f);
                if (deco) for (float x : {-w*.22f,w*.22f}) {
                    part(Plaster,m,{x,1.28f,side*(d*.5f+.98f)},{.13f,2.58f,.15f},ivory*.93f);
                    part(Trim,m,{x,1.2f,side*(d*.5f+.066f)},{.16f,2.38f,.086f},awning*.63f);
                }
            }
        }
        float high = h - lobby;
        float xS = tower ? .83f : .96f, dS = tower ? .81f : .96f;
        part(tower ? CurtainWall : PunchedWall,m,{0,lobby+high*.5f,0},{w*xS,high,d*dS},tower ? pane : wall);

        if (deco) {
            part(Plaster,m,{0,h+.2f,0},{w+.24f,.68f,d+.2f},ivory);
            part(PunchedWall,m,{0,h+2.1f,0},{w*.74f,4.2f,d*.72f},wall*1.04f);
            part(Stone,m,{0,h+4.35f,0},{w*.79f,.43f,d*.77f},ivory);
            part(Stone,m,{0,h+5.4f,0},{w*.42f,1.8f,d*.41f},wall);
            if (close) for (int s : {-1,1}) for (int i : {-2,-1,1,2})
                part(Plaster,m,{i*w*.146f,lobby+high*.5f,s*d*.493f},{.28f,high,.38f},ivory);
            if (close) {
                part(Plaster,m,{0,lobby+high*.68f,0},{w*.978f,.27f,d*.989f},ivory);
                for (int s : {-1,1}) {
                    part(Plaster,m,{0,lobby+high*.66f,s*d*.498f},{w*.54f,.16f,.46f},ivory*.82f);
                    part(Trim,m,{0,lobby+high*.33f,s*d*.49f},{w*.39f,.18f,.42f},wall*.83f);
                }
            }
        } else if (condo) {
            if (close) for (float y = lobby + 2.9f; y < h-1; y += 3.05f) {
                for (int s : {-1,1}) {
                    part(Plaster,m,{w*.04f,y,s*(d*.48f+.42f)},{w*.80f,.23f,1.28f},ivory);
                    part(Trim,m,{w*.04f,y+.87f,s*(d*.48f+.96f)},{w*.79f,.091f,.09f},dark);
                }
            }
            part(Stone,m,{0,h+.15f,0},{w*.99f,.49f,d*.99f},wall);
            rooftop(m,w,h,d,wall,seed);
        } else if (tower) {
            part(CurtainWall,m,{w*.04f,h+4.0f,-d*.04f},{w*.63f,8,d*.57f},pane*.87f);
            part(Trim,m,{w*.04f,h+8.13f,-d*.04f},{w*.66f,.35f,d*.60f},dark);
            part(Trim,m,{w*.31f,lobby+high*.5f,0},{.35f,high,d*.82f},plaster*.54f);
            if (close) for (float y=lobby+11; y<h; y+=13.2f)
                part(Trim,m,{0,y,0},{w*.845f,.24f,d*.829f},plaster*.68f);
            rooftop(m,w*.55f,h+8,d*.57f,wall,seed);
        } else {
            part(Trim,m,{0,h+.21f,0},{w+0.38f,.42f,d+.38f},dark);
            rooftop(m,w,h,d,wall,seed);
            if (close) {
                part(Trim,m,{w*.29f,lobby+.88f,d*.51f},{w*.29f,1.05f,.18f},V3(.38f,.85f,.96f),1.1f);
                part(Trim,m,{-w*.31f,lobby+high*.51f,d*.52f},{.54f,high*.53f,.22f},V3(.90f,.24f,.38f),.76f);
            }
        }
    }

    void village(V3 p, float yaw, float w, float d, float h, bool nordic, int seed) {
        M4 m = translate(p)*rotY(yaw);
        V3 colors[] = {{.61f,.24f,.17f},{.77f,.72f,.55f},{.31f,.42f,.43f},{.72f,.47f,.27f}};
        V3 wall = nordic ? colors[seed%4] : V3(.82f,.66f,.46f) * (.83f+hashf(seed,13,16)*.3f);
        part(Stone,m,{0,.31f,0},{w+.75f,.62f,d+.72f},wall*.67f);
        part(PunchedWall,m,{0,.55f+h*.5f,0},{w,h,d},wall);
        if (nordic) {
            part(Roof,m,{0,h+.52f,0},{w+.68f,h*.69f,d+.73f},{.25f,.29f,.31f});
            part(Stone,m,{w*.07f,h*1.32f+.64f,-d*.18f},{.81f,h*.88f,.83f},wall*.72f);
            part(Trim,m,{0,1.31f,d*.50f+.045f},{1.22f,2.08f,.14f},{.34f,.24f,.17f});
            for (int s : {-1,1}) part(Plaster,m,{s*w*.463f,h*.5f+.55f,d*.50f+.01f},{.2f,h+.09f,.19f},{.77f,.76f,.68f});
        } else {
            part(Stone,m,{0,h+.56f,0},{w+.24f,.46f,d+.24f},wall*.91f);
            part(Plaster,m,{-w*.23f,h+1.53f,d*.14f},{w*.32f,1.75f,d*.49f},wall*1.03f);
            if (seed%3 == 0) {
                part(PunchedWall,m,{w*.30f,h+h*.18f,-d*.25f},{w*.31f,h*.89f,d*.43f},wall*.95f);
                part(Stone,m,{w*.30f,h*1.63f,-d*.25f},{w*.33f,.38f,d*.47f},wall*.82f);
            }
            for (int s : {-1,1})
                part(Trim,m,{s*w*.34f,2.18f,d*.55f},{w*.27f,.17f,1.9f},{.49f,.27f,.14f});
        }
    }

    void workshop(V3 p, float yaw, float width, int seed) {
        M4 m = translate(p)*rotY(yaw);
        V3 block(.79f,.69f,.55f), metal(.38f,.39f,.39f);
        part(Stone,m,{0,2.1f,0},{width,4.2f,11},block);
        part(Trim,m,{0,4.35f,0},{width+.65f,.54f,11.45f},metal);
        for (int i : {-1,1}) {
            part(Trim,m,{i*width*.227f,1.68f,5.53f},{width*.38f,3.36f,.13f},metal*.80f);
            for (int row = 0; row < 6; ++row)
                part(Trim,m,{i*width*.227f,.63f+row*.44f,5.61f},{width*.36f,.038f,.055f},metal*1.21f);
        }
        part(Storefront,m,{0,1.84f,-7.9f},{5.6f,3.68f,5.1f},block*.80f);
        rooftop(m,width,4.63f,11,block,seed);
    }

    void palm(V3 p,float h,int seed) {
        V3 lean(.10f*(hashf(seed,2,26)-.33f),0,.11f*(hashf(seed,5,20)-.5f));
        for (int i = 0; i < 4; ++i) {
            auto at = [&](float q) { return p+V3(0,h*q,0)+lean*(h*q*q); };
            place(Trunk,segmentPose(at(i*.25f),at((i+1)*.25f),.24f*(1-i*.15f)),{.46f,.36f,.25f});
        }
        V3 c = p + V3(0,h,0) + lean*h;
        place(Palm,translate(c)*rotY(hashf(seed,8,15)*2*PI)*scaleM(h*.47f,h*.49f,h*.47f),{.23f,.43f,.19f});
    }

    void pine(V3 p,float h,int seed) {
        place(Trunk,translate(p)*scaleM(h*.024f,h*.46f,h*.024f),{.29f,.22f,.17f});
        place(Pine,translate(p)*rotY(seed*.87f)*scaleM(h*.24f,h,h*.24f),V3(.17f,.33f,.24f)*(.65f+.42f*hashf(seed,13,17)));
    }

    void cactus(V3 p,float h) {
        V3 c(.30f,.43f,.24f);
        place(Trunk,translate(p)*scaleM(h*.085f,h,h*.08f),c);
        for (int s : {-1,1}) {
            V3 foot = p+V3(s*h*.04f,h*(s>0?.50f:.39f),h*.03f), elbow = foot+V3(s*h*.24f,h*.06f,0);
            place(Trunk,segmentPose(foot,elbow,h*.060f),c);
            place(Trunk,segmentPose(elbow,elbow+V3(0,h*.26f,0),h*.055f),c);
        }
    }

    void generate() {
        const bool coast = track.region == Region::Coast, pacific = track.region == Region::Pacific;
        const bool fjord = track.region == Region::Fjord, atlas = track.region == Region::Atlas;
        const bool urban = coast || pacific;
        float shore = track.min.y - (fjord ? 30.0f : 26.0f);
        if (coast || fjord)
            place(Water,translate({track.center.x,-.036f,shore-910.0f})*rotX(-PI/2)*scaleM(3650,1820,1),
                  coast ? V3(.055f,.22f,.26f) : V3(.070f,.18f,.24f));
        if (coast) {
            float width = track.max.x-track.min.x+220;
            V3 p(track.center.x,0,shore+.08f);
            part(Trim,translate(p),{0,.09f,0},{width,.26f,1.15f},{.59f,.62f,.59f});
            part(Trim,translate(p),{0,.82f,.21f},{width,.075f,.079f},{.33f,.39f,.40f});
            for (float x = -width*.5f; x <= width*.5f; x += 5.5f)
                part(Trim,translate(p),{x,.53f,.21f},{.086f,.65f,.086f},{.34f,.38f,.39f});
        }

        int step = urban ? 35 : 78;
        for (int i = 12; i < track.size() - 12; i += step) for (int s : {-1,1}) {
            float a = hashf(i,s,(int)track.region + 41);
            V3 p = track.p[i] + track.side[i] * (s * (urban ? (31+a*7) : (35+a*16)));
            if ((coast || fjord) && p.z < shore+8) continue;
            float yaw = std::atan2(track.dir[i].x,track.dir[i].z)+ PI*.5f;
            if (urban) {
                float w = 15 + 9*a, d = 12 + 8*hashf(i,s,53);
                if (!occupy(p,std::hypot(w,d)*.5f+.4f)) continue;
                int style = coast ? (a > .64f ? 1 : 0) : (a > .52f ? 2 : 3);
                float h = style == 0 ? 13 + 16*a : style == 1 ? 22 + 26*a : style == 2 ? 30 + 55*a : 13 + 18*a;
                cityBlock(p,yaw,w,d,h,style,true,i);
            } else if (((i/step+s+3)%7 < 2 || i < 180) && a > .22f) {
                float w = 9+9*a;
                if (!occupy(p,w*.74f)) continue;
                if (fjord || atlas) village(p,yaw,w,w*.66f,4.1f + 3*a,fjord,i);
                else workshop(p,yaw,w,i);
            }
        }

        if (urban) {
            constexpr float grid = 56.0f;
            for (int z = (int)std::floor((track.min.y-205)/grid); z <= (track.max.y+270)/grid; ++z)
                for (int x = (int)std::floor((track.min.x-240)/grid); x <= (track.max.x+240)/grid; ++x) {
                    float seed = hashf(x,z,54), mix = hashf(x,z,55);
                    if (seed < (coast ? .22f : .11f)) continue;
                    V3 p(x*grid+mix*7,0,z*grid+seed*8);
                    if (coast && p.z < shore+55) continue;
                    float w = 15+mix*14, d = 16+seed*11;
                    if (!occupy(p,std::hypot(w,d)*.5f)) continue;
                    bool skyline = seed > (coast ? .81f : .44f);
                    float h = skyline ? 32+mix*mix*(coast ? 91 : 127) : 11+seed*24;
                    cityBlock(p,0,w,d,h,skyline ? 2 : coast ? 1 : 3,track.distanceTo(p) < 99,x-z+48);
                }
        } else {
            Shape kind = fjord ? Mountain : atlas ? Dune : Mesa;
            int n = fjord ? 46 : atlas ? 47 : 39;
            for (int i = 0; i < n; ++i) {
                float a = i*(2*PI/n), g = hashf(i,43,48), f = hashf(i,17,83);
                float rx = (track.max.x-track.min.x)*.5f, rz = (track.max.y-track.min.y)*.5f;
                V3 p(track.center.x+std::cos(a)*(rx+170+g*270),-.07f,track.center.y+std::sin(a)*(rz+170+f*320));
                if (fjord && p.z < shore+65) continue;
                float r = (fjord ? 142 : atlas ? 95 : 56)+g*(fjord ? 210 : atlas ? 141 : 137);
                if (!clear(p,r*1.2f)) continue;
                float h = fjord ? 112+g*255 : atlas ? 14+g*57 : 43+g*101;
                V3 tint = fjord ? V3(.43f,.48f,.49f) : atlas ? V3(.84f,.55f,.29f) : V3(.73f,.34f,.22f);
                place(kind,translate(p)*rotY(a+g)*scaleM(r,h,r*(.78f+f*.51f)),tint*(.75f+f*.35f));
            }
        }

        for (int i = 7; i < track.size() - 8; i += (urban ? 20 : 14)) for (int s : {-1,1}) {
            float a = hashf(i,s,140), b = hashf(i,s,141);
            float off = (urban ? 15 : 17)+a*(urban ? 9 : 30);
            V3 p = track.p[i] + track.side[i]*(s*off);
            if (!landscaped(p,2) || ((coast || fjord) && p.z < shore+4)) continue;
            if (coast || (atlas && b > .63f)) {
                palm(p,5.4f+a*7.6f,i+s);
                if (coast && b > .76f) {
                    M4 m = translate(p)*rotY(std::atan2(track.dir[i].x,track.dir[i].z));
                    part(Stone,m,{0,.17f,0},{2.15f,.34f,2.35f},{.54f,.51f,.46f});
                    part(Shrub,m,{0,.38f,0},{.93f,.21f,.96f},{.35f,.52f,.26f});
                }
            }
            else if (fjord) {
                pine(p,5+a*10,i+s);
                V3 near = p+track.dir[i]*5.0f+track.side[i]*(s*3.8f);
                if (landscaped(near,2)) pine(near,4+b*9,i+8);
            } else if (!urban && !atlas && b > .53f) cactus(p,1.7f+a*2.8f);
            else {
                float r = urban ? 1.35f+a*1.35f : .47f+a*.91f;
                if (pacific) place(Trunk,translate(p)*scaleM(.14f,2.3f,.14f),{.35f,.28f,.19f});
                place(Shrub,translate(p+V3(0,pacific ? 2.65f : r*.42f,0))*scaleM(r,r*(pacific?.8f:.5f),r*.76f),
                      pacific ? V3(.22f,.42f,.28f) : V3(.28f,.36f,.16f));
            }
        }
    }
};
}
