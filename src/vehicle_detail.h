#pragma once
#include "car_model.h"

namespace cabin {

enum Shape { Rounded, Cloth, Head, Cushion, Fittings, Rod, Steering, Count };
inline constexpr V3 upholstery(.073f,.085f,.093f), graphite(.067f,.075f,.089f), hardware(.37f,.38f,.39f);

inline Mesh headMesh() {
    Mesh mesh = sphereMesh(22,15);
    auto curve = [](float y) {
        float a=clampf((y+.89f)*1.82f,0,1);
        a *= a*(3-2*a);
        return V3(lerpf(.68f,1.0f,a),lerpf(.74f,1.04f,a),.11f*(1-a)-.06f*y);
    };
    for (Vertex& v : mesh.v) {
        const V3 p = v.p, s=curve(p.y), d=(curve(p.y+.003f)-curve(p.y-.003f))*(1/.006f);
        v.p={p.x*s.x,p.y,p.z*s.y+s.z};
        v.n=normalize({p.x/s.x,p.y-p.x*p.x*d.x/s.x-p.z*(p.z*d.y+d.z)/s.y,p.z/s.y});
    }
    return mesh;
}

template<class Emit>
void furniture(const M4& m, float steer, V3 accent, Emit put) {
    auto part = [&](Shape shape,V3 p,V3 s,V3 color,float pitch=0) {
        put(shape,m*translate(p)*rotX(pitch)*scaleM(s.x,s.y,s.z),color,0);
    };
    for (float x : {-.36f,.36f}) {
        part(Cushion,{x,.62f,-.52f},{.49f,.15f,.63f},upholstery);
        part(Cushion,{x,.86f,-.84f},{.46f,.51f,.154f},graphite,-.18f);
        part(Cushion,{x,1.10f,-.89f},{.25f,.25f,.138f},upholstery,-.18f);
        for (float s : {-1.f,1.f}) {
            part(Rounded,{x+s*.205f,.87f,-.77f},{.058f,.21f,.079f},upholstery,-.19f);
            part(Rounded,{x+s*.188f,.69f,-.48f},{.066f,.067f,.30f},upholstery);
            part(Fittings,{x+s*.202f,.80f,-.46f},{.012f,.018f,.26f},accent*.40f);
        }
        V3 a(x-.17f,.93f,-1.11f), b(x-.137f,1.15f,-1.12f);
        V3 c(x+.137f,1.15f,-1.12f), d(x+.17f,.93f,-1.11f);
        for (auto endpoints : {std::array<V3,2>{a,b},{b,c},{c,d}})
            put(Rod,m*segmentPose(endpoints[0],endpoints[1],.030f),hardware*.27f,0);
    }
    part(Cushion,{0,.859f,.56f},{1.30f,.204f,.31f},graphite);
    part(Cushion,{.36f,.923f,.465f},{.43f,.143f,.26f},upholstery,.11f);
    part(Fittings,{0,.755f,.02f},{.173f,.145f,.62f},graphite);
    part(Fittings,{0,.858f,.255f},{.076f,.042f,.15f},hardware);
    put(Fittings,m*translate({.353f,.944f,.334f})*scaleM(.20f,.035f,.014f),accent,.59f);
    M4 wheel = m*translate({.36f,.976f,.238f})*rotX(-.29f)*rotZ(-steer*.63f);
    put(Steering,wheel,graphite*.73f,0);
    put(Cushion,wheel*scaleM(.115f,.076f,.035f),upholstery,0);
    for (int s : {-1,1})
        put(Fittings,wheel*translate({s*.091f,0,0})*scaleM(.131f,.026f,.016f),hardware*.60f,0);
    put(Fittings,wheel*translate({0,-.087f,0})*scaleM(.028f,.134f,.018f),hardware*.60f,0);
}

template<class Emit>
void driver(const M4& m, const DriverLook& style, bool roof, float steer, Emit put) {
    const Pilot& p = PILOTS[style.pilot];
    const HeadStyle& gear = HEADGEAR[style.head];
    const V3 jacket = style.suit ? SUITS[style.suit].color : p.suit;
    float seat = (p.height-1)*.24f - (roof ? .073f : 0);
    auto orb = [&](V3 at,V3 size,V3 color,float tilt=0,Shape shape=Rounded) {
        put(shape,m*translate(at)*rotX(tilt)*scaleM(size.x,size.y,size.z),color,0);
    };
    auto limb = [&](V3 a,V3 b,float radius,V3 color) {
        V3 mid=(a+b)*.5f;
        put(Cloth,m*segmentPose(mid,mid+(b-a)*.62f,radius),color,0);
    };
    V3 chest(.36f,.979f+seat,-.52f);
    orb(chest,{.182f*p.build,.222f,.120f},jacket,-.16f,Cloth);
    orb({.36f,.781f,-.565f},{.173f*p.build,.101f,.12f},jacket*.77f,0,Cloth);
    orb({.36f,1.035f+seat,-.395f},{.011f,.117f,.008f},jacket*.47f,-.16f,Cloth);
    for (int s : {-1,1}) {
        V3 shoulder(.36f+s*.164f*p.build,1.091f+seat,-.502f);
        V3 elbow(.36f+s*.235f,.883f+seat*.55f,-.248f);
        float a = s * .98f - steer*.64f;
        V3 hand(.36f+.156f*std::sin(a),.973f+.155f*std::cos(a),.207f-.042f*std::cos(a));
        orb(shoulder,{.082f,.083f,.086f},jacket,0,Cloth);
        orb(shoulder+V3(0,.055f,-.014f),{.067f,.031f,.070f},jacket*.53f,0,Cloth);
        limb(elbow,shoulder,.069f,jacket);
        limb(elbow,hand,.051f,jacket*.84f);
        orb(hand,{.042f,.047f,.038f},p.skin*.81f,-.42f);
        limb({.36f+s*.098f,.71f,-.51f},{.36f+s*.107f,.69f,-.043f},.075f,jacket*.74f);
        limb({.36f+s*.107f,.68f,-.043f},{.36f+s*.110f,.53f,.37f},.054f,jacket*.73f);
        limb({.36f+s*.095f,1.145f+seat,-.412f},{.36f+s*.056f,.856f+seat,-.386f},.019f,graphite);
    }
    orb({.36f,1.163f+seat,-.476f},{.073f,.056f,.072f},jacket*.73f);
    V3 head(.36f+steer*.012f,1.309f+seat,-.456f);
    auto face = [&](float x,float y,float z,V3 size,V3 color,float pitch=0) {
        orb(head+V3(x*p.face,y,z),{size.x*p.face,size.y,size.z},color,pitch);
    };
    if (gear.type == Headwear::FullFace) {
        face(0,.012f,0,{.140f,.159f,.148f},gear.shell);
        face(0,.023f,.108f,{.114f,.055f,.047f},gear.trim*.52f,-.12f);
        face(0,-.079f,.070f,{.110f,.038f,.069f},gear.shell*.72f);
        face(0,.138f,.039f,{.031f,.014f,.072f},gear.trim);
        return;
    }
    face(0,-.128f,-.02f,{.056f,.075f,.056f},p.skin*.81f);
    orb(head,{.104f*p.face,.137f,.103f},p.skin,0,Head);
    face(0,-.015f,.100f,{.022f,.035f,.027f},p.skin*1.08f,-.20f);
    face(0,-.067f,.104f,{.029f,.006f,.006f},p.skin*.69f);
    for (int s : {-1,1}) {
        face(s*.098f,-.010f,-.005f,{.022f,.034f,.026f},p.skin*.86f);
        face(s*.043f,.025f,.089f,{.026f,.016f,.013f},p.skin*.64f);
        face(s*.043f,.024f,.099f,{.015f,.007f,.006f},{.34f,.31f,.28f});
        face(s*.043f,.023f,.104f,{.006f,.006f,.004f},p.hair*.55f);
        face(s*.044f,.051f,.084f,{.023f,.006f,.009f},p.hair);
    }
    if (gear.type == Headwear::Jet) {
        face(0,.044f,-.020f,{.130f,.116f,.134f},gear.shell);
        for (int s : {-1,1}) face(s*.105f,-.037f,-.031f,{.031f,.097f,.097f},gear.shell*.89f);
        face(0,.123f,.064f,{.087f,.013f,.044f},gear.trim);
        return;
    }
    if (p.cut != Hair::Shaved) {
        float volume = p.cut == Hair::Buzz || p.cut == Hair::Fade ? .036f : .069f;
        face(0,.094f,-.033f,{.109f,volume,.102f},p.hair,-.14f);
        if (p.cut != Hair::Buzz)
            face(0,.037f,-.072f,{.103f,.093f,.054f},p.hair);
        if (p.cut == Hair::Sweep) face(-.034f,.102f,.025f,{.086f,.049f,.078f},p.hair,-.33f);
        if (p.cut == Hair::Ponytail) {
            face(0,.054f,-.119f,{.048f,.047f,.045f},p.hair);
            face(0,-.073f,-.141f,{.052f,.127f,.052f},p.hair,.27f);
        }
        if (p.cut == Hair::Bun) face(0,.121f,-.109f,{.063f,.060f,.061f},p.hair);
        if (p.cut == Hair::Bob)
            for (int s : {-1,1}) face(s*.089f,-.014f,-.021f,{.037f,.120f,.089f},p.hair,-.18f);
        if (p.cut == Hair::Curls || p.cut == Hair::Afro)
            for (int k=0; k<9; ++k) {
                float a = k*2*PI/9, r = p.cut == Hair::Afro ? .079f : .056f;
                face(std::cos(a)*.081f,.082f+.023f*(k%3),std::sin(a)*.073f-.031f,{r,r,r},p.hair*(.89f+.045f*(k%4)));
            }
    }
    if (gear.type == Headwear::Cap) {
        face(0,.100f,-.003f,{.116f,.069f,.116f},gear.shell);
        face(0,.079f,.109f,{.101f,.017f,.097f},gear.shell*.89f,.14f);
        face(0,.122f,.089f,{.027f,.024f,.008f},gear.trim);
    } else if (gear.type == Headwear::Shades) {
        for (int s : {-1,1}) {
            face(s*.046f,.025f,.106f,{.039f,.023f,.014f},gear.trim);
            face(s*.046f,.025f,.115f,{.033f,.017f,.011f},gear.shell);
        }
        face(0,.029f,.111f,{.023f,.006f,.007f},gear.trim);
    }
}
}
