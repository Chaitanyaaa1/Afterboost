// All GLSL 3.30 shaders.
#pragma once

// ---- shared chunks ---------------------------------------------------------
static const char* GLSL_HEAD = R"(#version 330 core
)";

static const char* GLSL_SKY = R"(
uniform vec3 uSunDir, uSunColor, uHorizon, uOpposite, uZenith;
uniform float uNight;
float hash21(vec2 p){ p = fract(p*vec2(123.34,456.21)); p += dot(p,p+45.32); return fract(p.x*p.y); }
float vnoise(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
  return mix(mix(hash21(i),hash21(i+vec2(1,0)),f.x), mix(hash21(i+vec2(0,1)),hash21(i+vec2(1,1)),f.x), f.y); }
float fbm(vec2 p){ float a=0.5, s=0.0; for(int i=0;i<5;i++){ s+=a*vnoise(p); p*=2.03; a*=0.5; } return s; }
vec3 skyBase(vec3 d){
  float h = clamp(d.y, 0.0, 1.0);
  vec3 horizon = mix(uOpposite,uHorizon,smoothstep(-0.7,0.92,dot(d.xz,normalize(uSunDir.xz))));
  vec3 c = mix(horizon,uZenith,smoothstep(0.0,0.77,h));
  float s = max(dot(d,uSunDir),0.0);
  c += uSunColor*mix(0.14,0.028,uNight)*pow(s,13.0);
  return c;
}
vec3 skyColor(vec3 d, bool detail){
  vec3 c = skyBase(d);
  if (detail && d.y > 0.0) {
    vec2 uv = d.xz/(d.y+0.18);
    float cl = smoothstep(mix(0.47,0.32,uNight),0.74,fbm(uv*2.4));
    vec3 clouds = mix(uHorizon*0.79+uZenith*0.30,uZenith*0.68,uNight);
    c = mix(c,clouds,cl*0.77*smoothstep(0.0,0.085,d.y));
  }
  c += uSunColor*mix(3.5,1.2,uNight)*smoothstep(0.99945,0.99968,dot(d,uSunDir));
  return c;
}
)";

// ---- instanced geometry ----------------------------------------------------
static const char* MESH_VS = R"(
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=4) in mat4 iModel;
layout(location=8) in vec4 iColor;
uniform mat4 uViewProj;
out vec3 vWorld, vNormal, vLocal, vLocalN;
out vec2 vUV;
out vec4 vColor;
flat out vec3 vExtent, vOrigin;
void main(){
  vec4 w = iModel*vec4(aPos,1.0);
  vWorld = w.xyz;
  vNormal = transpose(inverse(mat3(iModel)))*aNormal;
  vUV = aUV; vColor = iColor;
  vLocal = aPos; vLocalN = aNormal;
  vExtent = vec3(length(iModel[0].xyz),length(iModel[1].xyz),length(iModel[2].xyz));
  vOrigin = iModel[3].xyz;
  gl_Position = uViewProj*w;
}
)";

static const char* DEPTH_FS = R"(
void main(){}
)";

static const char* PBR_FS = R"(
in vec3 vWorld, vNormal, vLocal, vLocalN;
in vec2 vUV;
in vec4 vColor;
flat in vec3 vExtent, vOrigin;
out vec4 frag;
uniform sampler2D uAlbedo, uNormalMap, uORM, uRefl;
uniform sampler2D uShadow;
uniform mat4 uShadowMat;
uniform vec3 uCamPos;
uniform float uRough, uMetal, uUVScale;
uniform float uWetness, uFog;
uniform int uWorldUV, uWet, uUseRefl, uUseShadow, uDetail, uLightCount, uFinish;
uniform vec2 uScreen;
uniform vec4 uLightPos[16];
uniform vec4 uLightCol[16];
uniform vec4 uHeadPos, uHeadDir;
const float PI = 3.14159265;

float D_GGX(float nh, float a){ float a2=a*a; float d=nh*nh*(a2-1.0)+1.0; return a2/(PI*d*d+1e-6); }
float G_Smith(float nv, float nl, float r){ float k=(r+1.0)*(r+1.0)/8.0;
  return (nv/(nv*(1.0-k)+k))*(nl/(nl*(1.0-k)+k)); }
vec3 F_Schlick(float c, vec3 F0){ return F0+(1.0-F0)*pow(1.0-c,5.0); }

// Cook-Torrance BRDF for one light
vec3 brdf(vec3 N, vec3 V, vec3 L, vec3 alb, float rough, float metal){
  vec3 H = normalize(V+L);
  float nl = max(dot(N,L),0.0), nv = max(dot(N,V),1e-3), nh = max(dot(N,H),0.0);
  if (nl <= 0.0) return vec3(0.0);
  vec3 F0 = mix(vec3(0.04), alb, metal);
  vec3 F = F_Schlick(max(dot(H,V),0.0), F0);
  vec3 spec = D_GGX(nh, rough*rough) * G_Smith(nv,nl,rough) * F / (4.0*nv*nl+1e-4);
  vec3 kd = (1.0-F)*(1.0-metal);
  return (kd*alb/PI + spec)*nl;
}

float shadowFactor(vec3 p){
  vec4 s = uShadowMat*vec4(p,1.0);
  vec3 c = s.xyz/s.w*0.5+0.5;
  if (c.x<0.0||c.x>1.0||c.y<0.0||c.y>1.0||c.z>1.0) return 1.0;
  float sum=0.0; vec2 texel = 1.0/vec2(textureSize(uShadow,0));
  for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++)
    sum += (c.z-0.0012 > texture(uShadow, c.xy+vec2(x,y)*texel).r) ? 0.0 : 1.0;
  return sum/9.0;
}

// Normal mapping without stored tangents (screen-space derivative frame)
vec3 perturb(vec3 N, vec3 p, vec2 uv, vec3 m){
  vec3 dp1=dFdx(p), dp2=dFdy(p); vec2 du1=dFdx(uv), du2=dFdy(uv);
  vec3 dp2p=cross(dp2,N), dp1p=cross(N,dp1);
  vec3 T=dp2p*du1.x+dp1p*du2.x, B=dp2p*du1.y+dp1p*du2.y;
  float mx = max(dot(T,T),dot(B,B));
  if (mx < 1e-20) return N;
  float inv = inversesqrt(mx);
  return normalize(mat3(T*inv,B*inv,N)*m);
}

float aperture(vec2 uv, vec2 lo, vec2 hi, vec2 aa){
  vec2 k = smoothstep(lo-aa,lo+aa,uv)*(1.0-smoothstep(hi-aa,hi+aa,uv));
  return k.x*k.y;
}

void facade(vec3 N,vec3 V,inout vec3 alb,inout float rough,inout float metal,inout vec3 emission) {
  bool xface = abs(vLocalN.x) > abs(vLocalN.z);
  bool curtain = uFinish == 6, shop = uFinish == 8;
  if (abs(vLocalN.y) > 0.5 || abs(vLocalN.x*vLocalN.z) > 0.34) return;
  float spans = xface ? vExtent.z : vExtent.x;
  vec2 size = vec2(spans,vExtent.y);
  vec2 local = vec2(xface?vLocal.z:vLocal.x,vLocal.y)+0.5;
  float style = hash21(floor(vOrigin.xz*0.51));
  vec2 bays = max(vec2(1),floor(size/vec2(shop?3.35:curtain?mix(2.04,3.23,style):mix(2.60,4.12,style),
                                           curtain?3.78:mix(2.98,3.47,style))+0.31));
  if (shop) bays.y = 1.0;
  vec2 coord = local*bays, cell = fract(coord), aa = clamp(fwidth(coord)*0.58,0.007,0.21);
  float jamb = mix(.16,.27,style);
  vec2 low = shop?vec2(.075,.11):curtain?vec2(.037,.13):vec2(jamb,.22);
  vec2 high = shop?vec2(.925,.87):curtain?vec2(.963,.89):vec2(1.0-jamb,mix(.76,.92,style));
  float recess = aperture(cell,low-0.03,high+0.034,aa);
  float glass = aperture(cell,low,high,aa);
  float mullion = smoothstep(0.031+aa.x,0.055+aa.x,abs(cell.x-0.5));
  if (!curtain) glass *= mix(0.34,1.0,mullion);
  float side = xface ? 3.0+step(0.0,vLocalN.x) : 9.0+step(0.0,vLocalN.z);
  vec2 id = floor(coord)+floor(vOrigin.xz*0.31)+vec2(side*21.0,vOrigin.y*0.27);
  float seed = hash21(id);
  float curtains = 0.48+0.52*smoothstep(.19,.49,abs(cell.x-0.50 + (seed-.5)*.27));
  float slats = 1.0 - 0.23*smoothstep(.61,.89,fract(cell.y*11.0))*(1.0-smoothstep(.031,.075,aa.y));
  float blinds = mix(1.0,curtains*slats,step(0.38,hash21(id+24.7)));
  float occupancy = hash21(floor(vOrigin.xz*0.27)+vec2(floor(coord.y)*.13,28));
  float inside = step(mix(shop ? .42:.92,shop ? .17:.48+occupancy*.33,uNight),seed);
  vec3 lit = mix(vec3(1.0,.57,.25),vec3(.63,.80,1.0),smoothstep(.18,.82,hash21(id+59.3)));
  float rooms = inside*blinds*(.26+.74*hash21(id+17.0))*mix(.40,1.0,smoothstep(.17,.62,cell.y));
  vec3 ray = reflect(-V,N);
  vec3 reflectance = skyBase(normalize(vec3(ray.x,max(ray.y,.015),ray.z)));
  float fresnel = .28+.57*pow(1.0-max(dot(N,V),0.0),3.0);
  float sill = aperture(cell,vec2(low.x-.05,low.y-.059),vec2(high.x+.05,low.y-.021),aa);
  alb *= 1.0-0.39*recess;
  alb += vColor.rgb*sill*(curtain ? 0.0 : .095);
  alb = mix(alb,mix(vec3(.028,.043,.052),vec3(.046,.066,.071),seed)*vColor.rgb,glass);
  rough = mix(rough,curtain?.23:.31,glass);
  metal = mix(metal,.30,glass);
  emission += glass*(reflectance*fresnel*(curtain?.60:.32) + lit*rooms*mix(.21,1.20,uNight));
  if (!curtain) alb *= 1.0 - .095*recess*(1.0-smoothstep(.05,.23,cell.y));
}

void main(){
  vec3 Ng = normalize(vNormal);
  vec3 V = normalize(uCamPos-vWorld);
  if (dot(Ng,V) < 0.0) Ng = -Ng;
  if (uFinish == 5) {
    vec3 R = reflect(-V,Ng);
    float sheen = pow(1.0-max(dot(Ng,V),0.0),3.0);
    vec3 glass = skyBase(normalize(vec3(R.x,max(R.y,0.03),R.z)));
    frag = vec4(mix(vec3(.08,.115,.14),glass*1.45,sheen*.72+.28),.13+.47*sheen);
    return;
  }
  if (uFinish == 9) {
    vec2 p = vWorld.xz;
    float waves = sin(p.x*.12+p.y*.19)*.025+cos(p.y*.31-p.x*.06)*.012;
    vec3 N = normalize(vec3(waves,1.0,waves*.4+sin(p.y*.19)*.015));
    vec3 R = reflect(-V,N);
    float f = .22+.63*pow(1.0-max(dot(V,N),0.0),3.0);
    vec3 c = mix(vColor.rgb,skyBase(normalize(vec3(R.x,max(R.y,.02),R.z))),f);
    c += uSunColor * pow(max(dot(R,uSunDir),0.0),90.0) * .27;
    frag = vec4(c,1.0);
    return;
  }
  vec2 uv = vUV;
  if (uWorldUV == 1) {
    vec3 a = abs(Ng);
    uv = a.y > a.x && a.y > a.z ? vWorld.xz : (a.x > a.z ? vWorld.zy : vWorld.xy);
  }
  uv *= uUVScale;
  vec3 alb = pow(texture(uAlbedo,uv).rgb, vec3(2.2));
  vec4 orm = texture(uORM,uv);
  vec3 N = Ng;
  if (uDetail == 1) N = perturb(Ng, vWorld, uv, texture(uNormalMap,uv).xyz*2.0-1.0);
  float emis = vColor.a;
  vec3 emissive = vColor.rgb*emis;
  if (emis <= 0.0) alb *= vColor.rgb;
  float ao = orm.r, rough = clamp(orm.g*uRough,0.05,1.0), metal = clamp(uMetal,0.0,1.0);
  if (uFinish >= 6 && uFinish <= 8) facade(Ng,V,alb,rough,metal,emissive);
  if (uFinish == 10) {
    float band = sin(vWorld.y*.43+sin(vWorld.x*.057)*.29+sin(vWorld.z*.045)*.21)*.5+.5;
    alb *= mix(vec3(.64,.53,.54),vec3(1.32,1.28,1.01),smoothstep(.20,.81,band));
  }
  if (uFinish == 11) {
    float snow = smoothstep(.49,.74,vLocal.y + .18*Ng.y + .14*vnoise(vWorld.xz*.11));
    alb = mix(alb,vec3(.64,.71,.74)*(.75+.25*ao),snow*.95);
  }
  if (uFinish == 3) {
    float tread = smoothstep(0.05,0.085,vUV.y)*(1.0-smoothstep(0.20,0.235,vUV.y));
    float grooves = smoothstep(0.27,0.46,abs(fract(vUV.y*34.0+sin(vUV.x*201.06)*0.17)-0.5));
    alb *= 1.0 - 0.41*grooves*tread;
  }

  float wet = 0.0;
  if (uWet == 1 && uWetness > 0.01) {
    float n = uDetail == 1 ? fbm(vWorld.xz*0.085) : vnoise(vWorld.xz*0.095);
    float puddle = smoothstep(0.50,0.62,n);
    wet = mix(0.26, 1.0, puddle)*uWetness;
    rough = mix(rough,mix(rough*0.6,0.055,puddle),uWetness);
    N = normalize(mix(N, vec3(0,1,0), uWetness*(0.36+puddle*0.59)));
    alb *= mix(1.0,mix(0.76,0.45,puddle),uWetness);
  }

  float shadow = uUseShadow == 1 ? mix(0.58,1.0,shadowFactor(vWorld+Ng*0.08)) : 1.0;
  vec3 col = brdf(N,V,uSunDir,alb,rough,metal) * uSunColor * shadow;

  for(int i=0;i<uLightCount;i++){
    vec3 d = uLightPos[i].xyz - vWorld; float dist2 = dot(d,d), R = uLightPos[i].w;
    if (dist2 > R*R) continue;
    vec3 L = d/sqrt(dist2);
    float win = clamp(1.0-pow(dist2/(R*R),2.0),0.0,1.0);
    float cone = smoothstep(0.15,0.75,L.y);
    col += brdf(N,V,L,alb,max(rough,0.12),metal) * uLightCol[i].rgb * win*win*cone/(dist2*0.08+1.0);
  }
  { // player headlights
    vec3 d = uHeadPos.xyz - vWorld; float dist = length(d); vec3 L = d/max(dist,1e-3);
    float cone = smoothstep(0.82,0.96,dot(-L,uHeadDir.xyz));
    col += brdf(N,V,L,alb,max(rough,0.2),metal) * vec3(0.62,0.86,1.0)*uHeadDir.w*cone/(1.0+dist*dist*0.012);
  }

  // image-based ambient from the analytic sky
  float nv = max(dot(N,V),1e-3);
  vec3 F0 = mix(vec3(0.04),alb,metal);
  vec3 F = F0+(max(vec3(1.0-rough),F0)-F0)*pow(1.0-nv,5.0);
  vec3 bounce = mix(uOpposite*.56+uZenith*.32,vec3(.065,.070,.115),uNight);
  vec3 irr = mix(bounce,skyBase(normalize(vec3(N.x,abs(N.y)+0.35,N.z))),N.y*.32+.42)*mix(1.56,1.14,uNight);
  vec3 R = reflect(-V,N);
  vec3 env = mix(skyBase(normalize(vec3(R.x,max(R.y,0.02),R.z))), irr, rough);
  if (R.y < 0.0) env = mix(env, vec3(0.03,0.025,0.03), clamp(-R.y*4.0,0.0,1.0));
  col += (irr*alb*(1.0-metal)*(1.0-F) + env*F*(1.0-rough*0.6))*ao;
  if (uFinish == 1 || uFinish == 2) {
    vec3 r = reflect(-V,Ng);
    float fresnel = 0.045 + 0.955*pow(1.0-max(dot(Ng,V),0.0),4.0);
    float belt = exp(-abs(r.y-0.20)*8.0)*0.45 + exp(-abs(r.y-0.61)*19.0)*0.39;
    float strip = pow(max(abs(r.x),abs(r.z)),22.0)*smoothstep(-0.18,0.55,r.y);
    vec3 cool = mix(mix(uOpposite,uHorizon,smoothstep(-0.8,0.9,r.x))*1.4,
                    mix(vec3(0.38,0.54,0.91),vec3(0.83,0.36,0.53),smoothstep(-0.8,0.9,r.x)),uNight);
    vec3 coat = cool*(belt+strip*0.56)*fresnel;
    if (uFinish == 1) {
      col += coat*0.36 + alb*(.079+.088*max(Ng.y,0.0));
    } else {
      col = col*0.42 + coat*0.73 + vec3(0.010,0.015,0.026);
    }
  } else if (uFinish == 4) col += alb*0.35;

  // planar reflection on the wet road
  if (uUseRefl == 1 && wet > 0.0) {
    vec2 sc = gl_FragCoord.xy/uScreen + N.xz*0.035;
    vec3 refl = textureLod(uRefl, clamp(sc,0.002,0.998), rough*7.0).rgb;
    float fres = 0.06 + 0.94*pow(1.0-max(dot(N,V),0.0),3.5);
    col = col*(1.0-fres*wet*0.6) + refl*clamp(fres*1.5,0.0,1.0)*wet;
  }

  col += emissive;
  float dist = length(uCamPos-vWorld);
  vec3 hz = skyBase(normalize(vec3(vWorld.x-uCamPos.x, 12.0, vWorld.z-uCamPos.z)));
  col = mix(col, hz, 1.0-exp(-max(dist-28.0,0.0)*uFog));
  frag = vec4(col,1.0);
}
)";

static const char* LIGHT_FX_FS = R"(
in vec2 vUV;
in vec4 vColor;
out vec4 frag;
uniform int uEffect, uGlow;
uniform float uTime;
float ink(float d, float w){
  return 1.0-smoothstep(w,w+clamp(fwidth(d),0.002,0.055),abs(d));
}
void main(){
  vec2 q = vUV*2.0-1.0;
  float intensity;
  if (uEffect == 0) {
    vec2 a = abs(q);
    float frame = ink(max(a.y, a.x + max(a.y-0.57,0.0)*0.40)-0.90,0.012);
    float marks = step(0.58,a.x)*step(a.x,0.84)*ink(fract(q.y*7.0)-0.5,0.12);
    float emblem;
    if (vColor.a < 0.5) {
      emblem = ink(max(a.x*1.45,a.y)+a.y*0.58-0.55,0.027);
      emblem += ink(a.x*1.9+a.y-0.28,0.032);
      emblem += ink(q.y,0.025)*step(a.x,0.52)*step(0.25,a.x);
    } else if (vColor.a < 1.5) {
      emblem = ink(abs(length(q*vec2(1.8,1.0))-0.46),0.027)*step(0.10,a.x+a.y*0.2);
      emblem += ink(q.x+q.y*0.22,0.055)*step(a.y,0.64);
    } else {
      emblem = ink(a.x*1.7+q.y-0.33,0.05)*step(a.x,0.39);
      emblem += ink(a.x*1.7+q.y+0.13,0.042)*step(a.x,0.39);
    }
    float scan = pow(max(0.0,1.0-abs(fract(vUV.y-uTime*0.35)-0.5)*6.0),2.0);
    float grid = 0.55+0.45*sin(vUV.y*178.0);
    intensity = (0.09 + frame*0.95 + marks*0.39 + emblem*2.6 + scan*0.29)*grid;
  } else if (uEffect == 1) {
    intensity = vColor.a * pow(max(0.0,1.0-abs(q.y)), uGlow == 1 ? 2.0 : 4.4);
  } else {
    intensity = pow(max(0.0,1.0-dot(q,q)),3.3)*vColor.a;
  }
  frag = vec4(vColor.rgb*intensity,0.0);
}
)";

// ---- full-screen passes ----------------------------------------------------
static const char* FULL_VS = R"(
out vec2 vUV;
void main(){
  vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2);
  vUV = p; gl_Position = vec4(p*2.0-1.0,0.0,1.0);
}
)";

static const char* SKY_FS = R"(
in vec2 vUV; out vec4 frag;
uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform int uDetail;
void main(){
  vec4 w = uInvViewProj*vec4(vUV*2.0-1.0,1.0,1.0);
  frag = vec4(skyColor(normalize(w.xyz/w.w-uCamPos),uDetail == 1),1.0);
}
)";

// Ray-marched street lamps and headlights with light moon haze.
static const char* VOL_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uDepth, uShadow;
uniform mat4 uInvViewProj, uShadowMat;
uniform vec3 uCamPos, uSunDir, uSunColor;
uniform float uNight;
uniform vec4 uLightPos[16];
uniform vec4 uLightCol[16];
uniform vec4 uHeadPos, uHeadDir;
uniform int uLightCount;
float ign(vec2 p){ return fract(52.9829189*fract(dot(p,vec2(0.06711056,0.00583715)))); }
void main(){
  float z = texture(uDepth,vUV).r;
  vec4 w = uInvViewProj*vec4(vUV*2.0-1.0, z*2.0-1.0, 1.0);
  vec3 wp = w.xyz/w.w;
  vec3 rd = wp-uCamPos; float dist = length(rd); rd /= dist;
  float maxT = min(dist, 110.0);
  const int STEPS = 20;
  float dt = maxT/float(STEPS);
  float t = dt*ign(gl_FragCoord.xy);
  float g = 0.62, mu = dot(rd,uSunDir);
  float phase = (1.0-g*g)/(4.0*3.14159*pow(1.0+g*g-2.0*g*mu,1.5));
  vec3 acc = vec3(0.0); float T = 1.0;
  for(int i=0;i<STEPS;i++, t+=dt){
    vec3 p = uCamPos+rd*t;
    float dens = mix(0.0025,0.0075,uNight)*exp(-max(p.y,0.0)/11.0);
    vec4 s = uShadowMat*vec4(p,1.0); vec3 c = s.xyz/s.w*0.5+0.5;
    float vis = 1.0;
    if (c.x>0.0&&c.x<1.0&&c.y>0.0&&c.y<1.0&&c.z<1.0) vis = (c.z-0.002 > texture(uShadow,c.xy).r) ? 0.0 : 1.0;
    vec3 Li = uSunColor*.64*phase*vis + vec3(0.022,0.017,0.05);
    for(int k=0;k<uLightCount;k++){
      vec3 d = uLightPos[k].xyz-p; float d2 = dot(d,d);
      if (d2 > 140.0) continue;
      float cone = smoothstep(0.78,0.95, d.y*inversesqrt(d2));
      Li += uLightCol[k].rgb*cone*0.55*(1.0-d2/140.0)/(1.0+d2*0.06);
    }
    { vec3 d = p-uHeadPos.xyz; float l = length(d);
      float cone = smoothstep(0.90,0.985,dot(d/max(l,1e-3),uHeadDir.xyz));
      Li += vec3(0.62,0.86,1.0)*uHeadDir.w*cone*0.06/(1.0+l*l*0.02); }
    acc += T*Li*dens*dt;
    T *= exp(-dens*dt*0.6);
  }
  if (z >= 0.99999) { T = 1.0; acc *= 0.6; }
  frag = vec4(acc,T);
}
)";

static const char* COMBINE_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uScene, uVol;
void main(){
  vec3 c = texture(uScene,vUV).rgb;
  vec2 tx = 1.0/vec2(textureSize(uVol,0));
  vec4 v = (texture(uVol,vUV+tx*vec2(-0.7,-0.7)) + texture(uVol,vUV+tx*vec2(0.7,-0.7)) +
            texture(uVol,vUV+tx*vec2(-0.7,0.7)) + texture(uVol,vUV+tx*vec2(0.7,0.7)))*0.25;
  frag = vec4(c*v.a+v.rgb,1.0);
}
)";

static const char* DOWN_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uSrc;
uniform int uFirst;
vec3 tap(vec2 o){
  vec3 c = texture(uSrc, vUV+o/vec2(textureSize(uSrc,0))).rgb;
  if (uFirst == 1) { float l = max(max(c.r,c.g),c.b); c *= max(l-1.1,0.0)/max(l,1e-4); c = min(c, vec3(12.0)); }
  return c;
}
void main(){
  vec3 c = tap(vec2(0))*4.0 + tap(vec2(-1,-1)) + tap(vec2(1,-1)) + tap(vec2(-1,1)) + tap(vec2(1,1));
  frag = vec4(c/8.0,1.0);
}
)";

static const char* UP_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uSrc;
void main(){
  vec2 t = 1.0/vec2(textureSize(uSrc,0));
  vec3 c = vec3(0.0);
  for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++)
    c += texture(uSrc, vUV+vec2(x,y)*t).rgb * float((2-abs(x))*(2-abs(y)));
  frag = vec4(c/16.0,1.0);
}
)";

// Exposure, bloom, ACES tone map, 3D LUT colour grade, vignette
static const char* GRADE_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uScene, uBloom;
uniform sampler3D uLUT;
uniform int uUseBloom, uRain, uDetail;
uniform float uBrightness, uTime, uMotion, uTurn, uAspect, uRainStrength;
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }
float rainLayer(vec2 uv, float scale, float rate){
  vec2 p = vec2((uv.x*uAspect+uv.y*0.20)*scale,(uv.y+uTime*rate)*scale*0.21);
  vec2 id = floor(p);
  float seed = fract(sin(dot(id,vec2(127.1,311.7)))*43758.5453);
  vec2 f = fract(p);
  float x = f.x-mix(0.22,0.78,seed);
  float y = (f.y-0.12)/mix(0.11,0.40,seed);
  return (1.0-smoothstep(0.025,0.13,abs(x)))*smoothstep(0.0,0.19,y)*
         (1.0-smoothstep(0.25,1.0,y))*smoothstep(0.59,0.89,seed);
}
void main(){
  vec3 c = texture(uScene,vUV).rgb;
  vec2 q = vUV-vec2(0.5,0.46);
  if (uMotion > 0.0) {
    vec2 d = (q*0.022+vec2(uTurn*0.004,0))*uMotion;
    c = c*0.54 + texture(uScene,vUV-d*0.53).rgb*0.30 + texture(uScene,vUV-d).rgb*0.16;
  }
  if (uUseBloom == 1) c += texture(uBloom,vUV).rgb*0.22;
  if (uRain == 1) {
    float r = rainLayer(vUV,55.0,0.88)*0.16;
    if (uDetail == 1) r += rainLayer(vUV+vec2(0.36,0.25),91.0,0.61)*0.07;
    c += uRainStrength*r*vec3(0.31,0.50,0.73)*(0.70+min(length(c),1.5));
  }
  c = aces(c*0.95*uBrightness);
  c = pow(c, vec3(1.0/2.2));
  c = texture(uLUT, c*(31.0/32.0)+0.5/32.0).rgb;
  c *= 1.0-dot(q,q)*0.55;
  c += (fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453)-0.5)/255.0;
  frag = vec4(c,1.0);
}
)";

static const char* FXAA_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uSrc;
uniform int uFilter;
float lum(vec3 c){ return dot(c,vec3(0.299,0.587,0.114)); }
void main(){
  vec2 t = 1.0/vec2(textureSize(uSrc,0));
  vec3 m = texture(uSrc,vUV).rgb;
  if (uFilter == 0) {
    vec3 n = texture(uSrc,vUV+vec2(0,t.y)).rgb, s = texture(uSrc,vUV-vec2(0,t.y)).rgb;
    vec3 e = texture(uSrc,vUV+vec2(t.x,0)).rgb, w = texture(uSrc,vUV-vec2(t.x,0)).rgb;
    float h = abs(lum(e)-lum(w)), v = abs(lum(n)-lum(s));
    float amount = smoothstep(0.065,0.30,max(h,v))*0.31;
    frag = vec4(mix(m,h > v ? (e+w)*0.5 : (n+s)*0.5,amount),1.0);
    return;
  }
  float a=lum(texture(uSrc,vUV+vec2(-1,-1)*t).rgb), b=lum(texture(uSrc,vUV+vec2(1,-1)*t).rgb),
        c=lum(texture(uSrc,vUV+vec2(-1,1)*t).rgb), d=lum(texture(uSrc,vUV+vec2(1,1)*t).rgb), e=lum(m);
  float mn=min(e,min(min(a,b),min(c,d))), mx=max(e,max(max(a,b),max(c,d)));
  if (mx-mn < max(0.038,mx*0.14)) { frag = vec4(m,1.0); return; }
  vec2 dir = vec2(-((a+b)-(c+d)), (a+c)-(b+d));
  float red = max((a+b+c+d)*0.03125, 1.0/128.0);
  dir = clamp(dir/(min(abs(dir.x),abs(dir.y))+red), vec2(-8.0), vec2(8.0))*t;
  vec3 r1 = 0.5*(texture(uSrc,vUV-dir/6.0).rgb+texture(uSrc,vUV+dir/6.0).rgb);
  vec3 r2 = r1*0.5+0.25*(texture(uSrc,vUV-dir*0.5).rgb+texture(uSrc,vUV+dir*0.5).rgb);
  float l2 = lum(r2);
  frag = vec4((l2<mn||l2>mx)?r1:r2, 1.0);
}
)";

static const char* PAUSE_BLUR_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uAxis;
void main(){
  vec3 c = texture(uSrc,vUV).rgb*0.227027;
  c += (texture(uSrc,vUV+uAxis*1.384615).rgb+texture(uSrc,vUV-uAxis*1.384615).rgb)*0.316216;
  c += (texture(uSrc,vUV+uAxis*3.230769).rgb+texture(uSrc,vUV-uAxis*3.230769).rgb)*0.070270;
  frag = vec4(c,1.0);
}
)";

static const char* PAUSE_BG_FS = R"(
in vec2 vUV; out vec4 frag;
uniform sampler2D uSrc;
void main(){
  vec3 warm = vec3(0.66,0.63,0.56);
  vec3 olive = vec3(0.52,0.56,0.49);
  vec3 cool = vec3(0.69,0.79,0.86);
  float sky = smoothstep(0.28,0.95,vUV.y)*smoothstep(0.25,0.84,vUV.x);
  vec3 tint = mix(warm,olive,(0.87-vUV.x*0.68)*smoothstep(0.07,0.94,vUV.y));
  tint = mix(tint,cool,sky*0.94);
  vec3 scene = texture(uSrc,vUV).rgb;
  vec3 frost = tint+(scene-vec3(0.23,0.24,0.26))*0.27;
  float grain = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))))-0.5;
  frag = vec4(frost+grain*0.009,1.0);
}
)";

// ---- HUD -------------------------------------------------------------------
static const char* HUD_VS = R"(
layout(location=0) in vec2 aPos;
layout(location=1) in vec4 aColor;
uniform vec2 uScreen;
out vec4 vColor;
void main(){ vColor=aColor; gl_Position = vec4(aPos/uScreen*2.0-1.0,0.0,1.0); }
)";
static const char* HUD_FS = R"(
in vec4 vColor; out vec4 frag;
void main(){ frag = vColor; }
)";

static const char* UI_TYPE_VS = R"(
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aColor;
uniform vec2 uScreen;
out vec2 vUV; out vec4 vColor;
void main(){
  vUV = aUV; vColor = aColor;
  gl_Position = vec4(aPos/uScreen*2.0-1.0,0,1);
}
)";

static const char* UI_TYPE_FS = R"(
in vec2 vUV; in vec4 vColor; out vec4 frag;
uniform sampler2D uFont;
void main(){
  float d = texture(uFont,vUV).r;
  vec2 texel = vUV*vec2(textureSize(uFont,0));
  float scale = max(length(dFdx(texel)),length(dFdy(texel)));
  float edge = .5-.10*smoothstep(3.5,9.0,scale);
  float w = clamp(fwidth(d)*.63,.017,.36);
  frag = vec4(vColor.rgb,vColor.a*smoothstep(edge-w,edge+w,d));
}
)";
