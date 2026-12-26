#pragma once
#include "assets.h"
#include "garage.h"

namespace coupe {

inline constexpr float axle = 1.44f, wheelY = 0.40f, wheelX = 0.88f;
inline constexpr float nose = 2.31f, deck = -2.26f;
inline constexpr float cockpitBack = -1.29f, cockpitFront = 0.70f, sill = 0.68f;

struct Station { float z, width, shoulder, crown; };
inline const std::vector<Station> body = {
    {deck, 0.84f, 0.69f, 0.76f}, {-2.18f, 0.97f, 0.76f, 0.81f}, {-1.92f, 1.04f, 0.83f, 0.89f},
    {-1.46f, 1.07f, 0.87f, 0.94f}, {-0.93f, 1.01f, 0.82f, 0.96f}, {-0.27f, 0.97f, 0.78f, 0.94f},
    {0.50f, 0.99f, 0.77f, 0.91f}, {1.18f, 1.04f, 0.85f, 0.92f}, {1.48f, 1.04f, 0.85f, 0.90f},
    {1.86f, 1.00f, 0.74f, 0.81f}, {2.18f, 0.91f, 0.58f, 0.68f}, {nose, 0.78f, 0.49f, 0.56f}
};
inline const std::vector<Station> softTop = {
    {-1.53f,0.64f,0.84f,0.97f}, {-1.35f,0.69f,0.88f,1.14f}, {-0.93f,0.74f,0.87f,1.45f},
    {-0.45f,0.76f,0.88f,1.58f}, {0.09f,0.72f,1.07f,1.56f}, {0.32f,0.59f,1.37f,1.51f}
};

inline Station section(const std::vector<Station>& s, float z) {
    size_t j = 0;
    while (j + 2 < s.size() && z > s[j + 1].z) ++j;
    const auto& a = s[j > 0 ? j - 1 : 0];
    const auto& b = s[j];
    const auto& c = s[j + 1];
    const auto& d = s[std::min(j + 2, s.size() - 1)];
    float len = c.z - b.z, t = clampf((z - b.z) / len, 0, 1), t2 = t*t, t3 = t2*t;
    auto spline = [&](float Station::*value) {
        float left = (c.*value - a.*value) / (c.z - a.z);
        float right = (d.*value - b.*value) / (d.z - b.z);
        return (2*t3 - 3*t2 + 1)*(b.*value) + (t3 - 2*t2 + t)*left*len +
               (3*t2 - 2*t3)*(c.*value) + (t3 - t2)*right*len;
    };
    return {z, spline(&Station::width), spline(&Station::shoulder), spline(&Station::crown)};
}

template<class Point, class Material>
inline void skin(const std::vector<float>& us, const std::vector<float>& zs, Point point, Material material, bool outward = true) {
    auto vertex = [&](float u, float z) {
        constexpr float d = 0.001f;
        V3 across = point(std::min(u + d, us.back()), z) - point(std::max(u - d, us.front()), z);
        V3 along = point(u, std::min(z + d, zs.back())) - point(u, std::max(z - d, zs.front()));
        V3 n = normalize(cross(along, across)) * (outward ? 1.0f : -1.0f);
        return Vertex{point(u, z), n, {u, z}};
    };
    for (size_t j = 1; j < zs.size(); j++) for (size_t i = 1; i < us.size(); i++) {
        Vertex a = vertex(us[i-1], zs[j-1]), b = vertex(us[i-1], zs[j]);
        Vertex c = vertex(us[i], zs[j]), d = vertex(us[i], zs[j-1]);
        Mesh& m = material((us[i-1] + us[i])*0.5f, (zs[j-1] + zs[j])*0.5f);
        m.tri(a.p,b.p,c.p,a.n,b.n,c.n,a.uv,b.uv,c.uv);
        m.tri(a.p,c.p,d.p,a.n,c.n,d.n,a.uv,c.uv,d.uv);
    }
}

inline std::vector<float> samples(float lo, float hi, int steps) {
    std::vector<float> s;
    for (int i = 0; i <= steps; i++) s.push_back(lerpf(lo, hi, (float)i / steps));
    return s;
}

inline float arch(float z, float floor) {
    float q = (std::fabs(z) - axle) / 0.474f;
    return floor + (std::fabs(q) < 1 ? std::sqrt(std::max(0.0f, 1-q*q))*0.59f : 0);
}

inline V3 coachTop(float u, float z, float hood = 0, float haunch = 0) {
    Station s = section(body,z);
    if (z >= cockpitBack && z <= cockpitFront) {
        auto soften = [](float d) { float t=clampf(d,0,1); return t*t*(3-2*t); };
        float narrow = std::max(.095f*(1-soften((z-cockpitBack)*3.3f)),.12f*(1-soften((cockpitFront-z)*3.2f)));
        // Keep the surface continuous on either side of the opening.
        float amount = narrow*(1-clampf(std::fabs(u),0,1));
        u = std::copysign(std::max(0.f,std::fabs(u)-amount*2.5f*std::fabs(u)),u);
    } else if (z > cockpitBack-.18f && z < cockpitFront+.20f) {
        float t = z < cockpitBack ? (z-(cockpitBack-.18f))/.18f : (cockpitFront+.20f-z)/.20f;
        float narrow = (z < cockpitBack ? .095f : .12f)*clampf(t,0,1);
        u = std::copysign(std::fabs(u)*(1-narrow*(1-std::fabs(u))*2.5f),u);
    }
    float shoulders = std::exp(-std::pow((z+1.48f)*2.3f,2));
    float ridge = std::exp(-std::pow((z-1.56f)*2.16f,2));
    return {u * s.width * (1 + haunch*shoulders*.41f),
            lerpf(s.crown,s.shoulder,std::pow(std::fabs(u),3.8f)) + (1-u*u)*hood*ridge + u*u*haunch*shoulders*.45f,z};
}

inline Mesh coachwork(const Roadster& style) {
    Mesh m, opening;
    auto material = [&](float, float) -> Mesh& { return m; };
    auto length = samples(deck, nose, 38);
    length.insert(length.end(), {cockpitBack,cockpitFront});
    for (int s : {-1, 1}) for (int i = 0; i <= 14; i++)
        length.push_back(s * (axle + 0.474f * std::cos(i * PI / 14)));
    std::sort(length.begin(), length.end());
    auto top = [&](float u, float z) { return coachTop(u,z,style.nose,style.haunch); };
    auto flank = [&](float u, float z, int sgn) {
        V3 edge = top(1,z);
        float floor = lerpf(0.24f, 0.31f, clampf((std::fabs(z)-1.85f)*2.3f,0,1));
        float low = std::min(edge.y-0.026f, arch(z, floor));
        float recess = clampf((u - 0.15f) / 0.70f,0,1);
        recess *= recess*(3-2*recess);
        float width = edge.x + 0.027f*std::sin(u*PI) - (0.085f + 0.039f*std::exp(-z*z*2))*recess;
        return V3(sgn * width, lerpf(edge.y,low,u), z);
    };
    auto across = samples(-1,1,18);
    across.insert(across.end(),{-sill,sill});
    std::sort(across.begin(),across.end());
    auto down = samples(0,1,8);
    skin(across,length,top,[&](float u,float z) -> Mesh& {
        return z > cockpitBack && z < cockpitFront && std::fabs(u) < sill ? opening : m;
    });
    for (int s : {-1, 1}) {
        skin(down,length,[&](float u,float z) { return flank(u,z,s); },material,s > 0);
        // The inner lip rolls back into the wheel well instead of ending in a paper-thin edge.
        skin({0,0.32f,1},length,[&](float u,float z) {
            V3 p = flank(1,z,s);
            p.x -= s * u * 0.11f; p.y -= std::sin(u*PI*0.5f)*0.035f;
            return p;
        },material,s > 0);
    }
    for (float z : {deck,nose}) {
        for (size_t i = 1; i < across.size(); i++) {
            float u0 = across[i-1], u1 = across[i];
            V3 A = top(u0,z), B = top(u1,z);
            auto bottom = [&](float u) { return V3(flank(1,z,1).x*u,0.31f,z+(z < 0 ? 0.012f : -0.024f)); };
            m.quad(A,B,bottom(u1),bottom(u0),normalize({(u0+u1)*0.16f,0,z < 0 ? -1.0f : 1.0f}));
        }
    }
    m.quad({-0.63f,0.235f,deck},{0.63f,0.235f,deck},{0.63f,0.235f,nose},{-0.63f,0.235f,nose},{0,-1,0});
    return m;
}

inline void greenhouse(Mesh& roof, Mesh& glazing, Mesh& seals) {
    auto z = samples(-1.53f,0.32f,27);
    z.insert(z.end(), {-1.43f,-1.30f,-0.79f,-0.20f,-0.15f,0.22f});
    std::sort(z.begin(),z.end());
    const std::vector<float> u = {-1,-0.965f,-0.92f,-0.88f,-0.84f,-0.78f,-0.70f,-0.63f,-0.55f,-0.42f,-0.28f,-0.14f,
                                  0, 0.14f, 0.28f, 0.42f, 0.55f, 0.63f, 0.70f, 0.78f, 0.84f, 0.88f, 0.92f, 0.965f,1};
    auto point = [](float u,float z) {
        Station s = section(softTop,z);
        float shape = lerpf(3.5f,2.0f,clampf((z-.08f)/.24f,0,1));
        return V3(u*s.width, lerpf(s.crown,s.shoulder,std::pow(std::fabs(u),shape)), z-0.08f*u*u*clampf((z-.12f)/.20f,0,1));
    };
    skin(u,z,point,[&](float u,float z) -> Mesh& {
        float a = std::fabs(u);
        if (a > 0.94f || z < -1.43f || z > 0.22f) return roof;
        if (a > 0.86f || (z > -0.2f && z < -0.15f && a > 0.60f)) return seals;
        if (a > 0.63f && z > -.79f) return glazing;
        return z < -.79f && z > -1.30f && a < .55f ? glazing : roof;
    });
}

inline void windscreen(Mesh& glass, Mesh& surround) {
    auto u = samples(-1,1,22), v = samples(0,1,14);
    u.insert(u.end(),{-.955f,.955f});
    v.insert(v.end(),{.067f,.93f});
    std::sort(u.begin(),u.end()); std::sort(v.begin(),v.end());
    skin(u,v,[](float x,float t) {
        return V3(x*lerpf(.716f,.59f,t),lerpf(.950f-.148f*x*x,1.51f-.14f*x*x,t),
                  lerpf(.85f-.12f*x*x,.32f-.08f*x*x,t));
    },[&](float x,float t) -> Mesh& { return std::fabs(x) > .955f || t < .067f || t > .93f ? surround : glass; });
}

inline Mesh cockpit(const Roadster& style) {
    Mesh m;
    auto top = [&](float u,float z) { return coachTop(u,z,style.nose,style.haunch); };
    auto inner = [&](float u,float z) {
        V3 p = top(u,z);
        return V3(p.x*.78f,.49f,z*.82f-.045f);
    };
    for (int side : {-1,1}) {
        auto p = [&](float t,float z) { return top(side*sill,z)*(1-t) + inner(side*sill,z)*t; };
        skin(samples(0,1,4),samples(cockpitBack,cockpitFront,19),p,[&](float,float) -> Mesh& { return m; },side < 0);
    }
    for (float z : {cockpitBack,cockpitFront}) for (int i=0; i<12; i++) {
        float u = lerpf(-sill,sill,i/12.0f), v = lerpf(-sill,sill,(i+1)/12.0f);
        m.quad(top(u,z),top(v,z),inner(v,z),inner(u,z),normalize({0,.5f,z > 0 ? -1.0f : 1.0f}));
    }
    m.quad(inner(-sill,cockpitBack),inner(sill,cockpitBack),inner(sill,cockpitFront),inner(-sill,cockpitFront),{0,1,0});
    return m;
}

inline Mesh panelLines(const Roadster& style) {
    Mesh m;
    auto point = [&](float u,float z) {
        V3 p = coachTop(u,z,style.nose,style.haunch); p.y += .004f; return p;
    };
    auto sideLine = [&](float side,float a,float b,float u0,float u1,float width) {
        for (int i=0; i<16; ++i) {
            float t=i/16.f, n=(i+1)/16.f;
            float z=lerpf(a,b,t), v=lerpf(a,b,n), x=lerpf(u0,u1,t)*side, y=lerpf(u0,u1,n)*side;
            m.quad(point(x-width,z),point(x+width,z),point(y+width,v),point(y-width,v),{0,1,0});
        }
    };
    auto crossLine = [&](float z,float reach,float width) {
        for (int i=0; i<24; ++i) {
            float a=lerpf(-reach,reach,i/24.f), b=lerpf(-reach,reach,(i+1)/24.f);
            m.quad(point(a,z-width),point(b,z-width),point(b,z+width),point(a,z+width),{0,1,0});
        }
    };
    for (float s : {-1.f,1.f}) {
        sideLine(s,.89f,2.084f,.63f,.51f,.0038f);
        sideLine(s,-2.04f,-1.49f,.60f,.64f,.0039f);
        sideLine(s,cockpitBack,cockpitFront,sill+.008f,sill+.008f,.016f);
    }
    crossLine(2.084f,.51f,.0041f); crossLine(-1.49f,.64f,.004f);
    return m;
}

inline Mesh lathe(const std::vector<V2>& profile, int steps) {
    Mesh m;
    auto vertex = [&](size_t i,int j) {
        auto p = profile[i];
        auto a = profile[i > 0 ? i-1 : i], b = profile[std::min(i+1, profile.size()-1)];
        float t = (float)j / steps, angle = 2 * PI * t;
        float cs = std::cos(angle), sn = std::sin(angle);
        return Vertex{{cs*p.x,p.y,sn*p.x},normalize({cs*(b.y-a.y),a.x-b.x,sn*(b.y-a.y)}),{t,p.y}};
    };
    for (int j = 0; j < steps; j++) for (size_t i = 1; i < profile.size(); i++) {
        auto a = vertex(i-1,j), b = vertex(i,j), c = vertex(i,j+1), d = vertex(i-1,j+1);
        m.tri(a.p,b.p,c.p,a.n,b.n,c.n,a.uv,b.uv,c.uv);
        m.tri(a.p,c.p,d.p,a.n,c.n,d.n,a.uv,c.uv,d.uv);
    }
    return m;
}

inline Mesh tyre() {
    return lathe({{0.28f,0},{0.347f,0.008f},{0.376f,0.029f},{0.390f,0.065f},{0.391f,0.19f},
                  {0.382f,0.235f},{0.350f,0.254f},{0.275f,0.26f}},32);
}
inline Mesh rim() {
    return lathe({{0.265f,0},{0.276f,0.04f},{0.292f,0.053f},{0.291f,0.071f},{0.267f,0.076f},
                  {0.252f,0.054f},{0.246f,0.015f},{0.244f,0.00f}},32);
}
inline Mesh spokes(const WheelStyle& style) {
    Mesh m;
    for (int i = 0; i < style.spokes; i++) {
        float a = i * 2 * PI / style.spokes, span = 2*PI/style.spokes;
        auto pt = [&](float r, float t, float y) {
            return V3(std::cos(a+t)*r,y,std::sin(a+t)*r);
        };
        float d = span*style.width, tip = span*style.twist;
        V3 n = normalize({0.18f*std::sin(a),1,0.18f*std::cos(a)});
        m.quad(pt(.062f,-d*.72f,.025f),pt(.263f,tip-d*.29f,.046f),pt(.263f,tip+d*.29f,.067f),pt(.069f,d*.79f,.052f),n);
        if (style.split)
            m.quad(pt(.082f,-d*.23f,.036f),pt(.26f,tip-d*1.10f,.045f),pt(.26f,tip-d*.72f,.056f),pt(.075f,d*.46f,.049f),{0,1,0});
    }
    return m;
}

inline Mesh steeringMesh() {
    Mesh m;
    auto p = [](int i,int j) {
        float a = i*2*PI/32, b = j*2*PI/9;
        V3 d(std::cos(a),std::sin(a),0), n = d*std::cos(b)+V3(0,0,std::sin(b));
        return Vertex{d*.167f+n*.014f,n,{}};
    };
    auto tri = [&](Vertex a,Vertex b,Vertex c) { m.tri(a.p,b.p,c.p,a.n,b.n,c.n); };
    for (int i=0; i<32; ++i) for (int j=0; j<9; ++j) {
        Vertex a=p(i,j), b=p(i+1,j), c=p(i+1,j+1), d=p(i,j+1);
        tri(a,b,c); tri(a,c,d);
    }
    return m;
}

inline Mesh bumperInsert() {
    Mesh m;
    m.quad({-0.46f,-0.33f,0},{0.46f,-0.33f,0},{0.50f,0.14f,0},{-0.50f,0.14f,0},{0,0,1});
    m.quad({-0.50f,0.14f,0},{0.50f,0.14f,0},{0.43f,0.40f,0},{-0.43f,0.40f,0},{0,0,1});
    return m;
}

inline Mesh lamp(bool rear, bool surround) {
    const std::vector<V3> line = rear
        ? std::vector<V3>{{0.23f,0.683f,deck-0.014f},{0.48f,0.680f,deck-0.014f},{0.72f,0.697f,deck-0.012f},
                          {0.844f,0.728f,-2.220f},{0.92f,0.758f,-2.139f}}
        : std::vector<V3>{{0.37f,0.540f,nose+0.008f},{0.63f,0.537f,nose+0.01f},{0.77f,0.555f,2.27f},
                          {0.859f,0.617f,2.174f},{0.926f,0.664f,2.084f}};
    Mesh m;
    for (int side : {-1, 1}) for (size_t i=1; i<line.size(); i++) {
        auto p = [&](size_t j,float y) {
            V3 t = line[j];
            float h = (surround ? 0.051f : 0.018f) * (j == line.size()-1 ? 0.44f : 1.0f);
            return V3(t.x*side, t.y+h*y, t.z+(surround ? (rear ? 0.004f : -0.004f) : 0.0f));
        };
        m.quad(p(i-1,-1),p(i,-1),p(i,1),p(i-1,1),{0,0,rear ? -1.0f : 1.0f});
    }
    return m;
}

} // namespace coupe
