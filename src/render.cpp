#include "render.h"
#include "imgui.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>
#include <glad/gl.h>
#include <webp/decode.h>
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
namespace view {
typedef std::array<float, 3> V3;
static const float FOV = .62f;
static const float TF = std::tan(FOV / 2);
static int SW = 1, SH = 1;
static float vp[16], dist = 1, hs = 1;
static V3 eye, R, U, F;
static Cam cam;
static string dir;
static vector<uint8_t> hd;
static int hW, hH;
static GLuint hTex, ovTex, ownTex, lutTex, warTex, layTex, gridVao, quadBuf;
static int gridN;
struct Prog {
  GLuint p = 0;
  std::map<string, GLint> u;
  GLint operator[](const char* n) {
    auto i = u.find(n);
    if (i != u.end()) return i->second;
    return u[n] = glGetUniformLocation(p, n);
  }
};
static Prog ter, lin;
struct Seg {
  float x0, y0, x1, y1, l0, l1;
};
struct Group {
  int s, n;
  float x, y;
};
struct Lines {
  GLuint vao = 0, buf = 0;
  vector<Group> g;
  int n = 0;
};
static std::map<string, Lines> lines;
static const float PAD = 150;

/* ---------- small maths ---------- */
static V3 cr(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
static float dt(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static V3 nm(V3 a) {
  float l = std::sqrt(dt(a, a));
  return {a[0] / l, a[1] / l, a[2] / l};
}
float height(V2 p) {
  float u = p.x / 3600 * hW - .5f, v = (p.y - W.y0) / (W.ny * W.U) * hH - .5f;
  int i = clampv((int)std::floor(u), 0, hW - 2), j = clampv((int)std::floor(v), 0, hH - 2);
  float a = clampv(u - i, 0.f, 1.f), b = clampv(v - j, 0.f, 1.f);
  const uint8_t* q = &hd[j * hW + i];
  float e = (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[hW] * (1 - a) + q[hW + 1] * a) * b;
  return e * e / 65025 * hs;
}
static void setCam(const Cam& v) {
  cam = v;
  dist = SH / 2.f / TF / v.z;
  hs = 1.5f + 2.1f * std::min(1.f, 5 / v.z);
  float s = std::sin(v.tilt), c = std::cos(v.tilt);
  eye = {v.x, v.y + dist * s, dist * c};
  F = nm({v.x - eye[0], v.y - eye[1], -eye[2]});
  R = {1, 0, 0};
  U = nm(cr(R, F));
  if (U[1] > 0)
    for (float& k : U) k = -k;
  float n = dist * .02f, f = dist * 40 + 60, a = float(SW) / SH, g = 1 / TF, A = (f + n) / (n - f), B = 2 * f * n / (n - f),
        t = -dt(R, eye), q = -dt(U, eye), w = dt(F, eye);
  float m[16] = {R[0] * g / a, U[0] * g, -A * F[0], F[0], R[1] * g / a, U[1] * g, -A * F[1], F[1],
                 R[2] * g / a, U[2] * g, -A * F[2], F[2], t * g / a,    q * g,    A * w + B, -w};
  std::copy(m, m + 16, vp);
}
V2 project(V2 p, float lift) {
  V3 d = {p.x - eye[0], p.y - eye[1], height(p) + lift - eye[2]};
  float w = dt(d, F);
  if (w <= dist * .02f) return {-9e3f, -9e3f};
  float k = SH / 2.f / TF / w;
  return {SW / 2.f + dt(d, R) * k, SH / 2.f - dt(d, U) * k};
}
V2 unproject(V2 s) {
  float k = TF / (SH / 2.f), a = (s.x - SW / 2.f) * k, b = (SH / 2.f - s.y) * k;
  V3 d;
  for (int i = 0; i < 3; i++) d[i] = F[i] + R[i] * a + U[i] * b;
  if (d[2] > -.02f) d[2] = -.02f;
  float h = 0;
  V2 p;
  for (int i = 0; i < 4; i++) {
    float t = (h - eye[2]) / d[2];
    p = {eye[0] + d[0] * t, eye[1] + d[1] * t};
    h = h * .3f + height(p) * .7f;
  }
  return p;
}
std::array<float, 4> bounds() {
  V2 c[5] = {unproject({0, 0}), unproject({(float)SW, 0}), unproject({0, (float)SH}), unproject({(float)SW, (float)SH}),
             unproject({SW / 2.f, 0})};
  std::array<float, 4> b = {1e9f, 1e9f, -1e9f, -1e9f};
  for (auto& p : c)
    b[0] = std::min(b[0], p.x), b[1] = std::min(b[1], p.y), b[2] = std::max(b[2], p.x), b[3] = std::max(b[3], p.y);
  float l = 26 * SW / cam.z;
  return {std::max(b[0], cam.x - l), std::max(b[1], cam.y - l), std::min(b[2], cam.x + l), std::min(b[3], cam.y + l)};
}

/* ---------- shaders ---------- */
static const char* HGT =
    "uniform sampler2D uH;uniform vec4 uW;uniform float uHs;\nfloat hraw(vec2 p){float "
    "e=texture(uH,vec2(p.x/3600.,(p.y-uW.x)/uW.y)).r;return e*e;}\nfloat hgt(vec2 p){vec2 s=vec2(.44,0.);return "
    "(hraw(p)*2.+hraw(p+s)+hraw(p-s)+hraw(p+s.yx)+hraw(p-s.yx))/6.*uHs;}\n";
static const char* NOI = R"(
float h2(vec2 p){uvec2 q=uvec2(ivec2(p))*uvec2(1597334673U,3812015801U);uint n=(q.x^q.y)*1597334673U;n^=n>>15;n*=2246822519U;return float(n>>8)/16777215.;}
float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){float a=.5,s=0.;for(int i=0;i<4;i++){s+=a*vn(p);p=mat2(1.6,1.2,-1.2,1.6)*p;a*=.5;}return s;}
)";
static const char* TV =
    "layout(location=0) in vec2 a;uniform vec4 uR;uniform mat4 uVP;out vec2 w;out float hh;void "
    "main(){w=uR.xy+a*uR.zw;hh=hgt(w);gl_Position=uVP*vec4(w,hh,1.);}";
static const char* TFS = R"(
in vec2 w;in float hh;out vec4 o;uniform sampler2D uT,uL,uM,uY;uniform usampler2D uO;uniform vec4 uUV;uniform vec3 uE;uniform float uZ,uTime,uMode,uDim,uBord,uRel,uNews;uniform vec2 uG;
// The control grid is smoothed here: each nearby cell votes, the strongest holder wins, and the gap to the runner-up gives the distance to the line.
uint A,B;float gap;
void holder(vec2 p,float st){vec2 g=vec2(p.x,p.y-uW.x)*uG.x/st-.5;ivec2 i=ivec2(floor(g));vec2 f=g-vec2(i);uint id[6]=uint[6](65535u,65535u,65535u,65535u,65535u,65535u);float v[6]=float[6](0.,0.,0.,0.,0.,0.);
 for(int y=-1;y<3;y++)for(int x=-1;x<3;x++){ivec2 c=ivec2((vec2(i+ivec2(x,y))+.5)*st);if(c.x<0||c.y<0||c.x>=textureSize(uO,0).x||c.y>=textureSize(uO,0).y)continue;uint k=texelFetch(uO,c,0).r;if(k==65535u)continue;vec2 d=vec2(x,y)-f;float wt=exp(-dot(d,d)*.62);for(int n=0;n<6;n++){if(id[n]==k||id[n]==65535u){id[n]=k;v[n]+=wt;break;}}}
 float a=-1.,b=0.,s=1e-4;A=65535u;B=65535u;for(int n=0;n<6;n++){s+=v[n];if(id[n]==65535u)break;if(v[n]>a){b=max(a,0.);B=A;a=v[n];A=id[n];}else if(v[n]>b){b=v[n];B=id[n];}}gap=(a-b)/s;}
vec4 lut(uint n,int r){return texelFetch(uL,ivec2(int(n),r),0);}
void main(){
 vec2 uv=(w-uUV.xy)/uUV.zw;vec3 c=texture(uT,uv).rgb;float water=smoothstep(.028,.075,c.b-c.r);
 float e=1.05;vec3 n=normalize(vec3(hraw(w-vec2(e,0))-hraw(w+vec2(e,0)),hraw(w-vec2(0,e))-hraw(w+vec2(0,e)),2.*e/uHs));vec3 L=normalize(vec3(-.62,-.58,.62));float df=dot(n,L)/L.z;float lit=mix(clamp(.32+.68*df,.35,1.55),1.,water);
 float near=smoothstep(14.,46.,uZ);if(near>0.){float g=fbm(w*9.)-.47,g2=fbm(w*34.+7.)-.47,g3=fbm(w*110.+3.)-.47;float veg=smoothstep(0.,.09,c.g-c.r+.02);c*=1.+near*(1.-water)*(g*(.40+.35*veg)+g2*.40+g3*.30*smoothstep(40.,80.,uZ));}
 c*=mix(1.,lit,uRel);vec3 V=normalize(uE-vec3(w,hh));if(water>.01){vec2 q=w*min(9.,60./uZ+uZ*.05)+uTime*.10;vec3 wn=normalize(vec3((fbm(q)-.47)*.34,(fbm(q+19.)-.47)*.34,1.));float sp=pow(max(dot(reflect(-L,wn),V),0.),36.),fr=pow(1.-max(V.z,0.),3.);c+=water*(vec3(.75,.85,.9)*sp*.10+vec3(.03,.07,.10)*fr);}
 float land=1.-water,lu=dot(c,vec3(.3,.6,.1));vec2 j=(vec2(vn(w*2.1),vn(w*2.1+31.))-.5)*.34+(vec2(vn(w*8.),vn(w*8.+5.))-.5)*.10;holder(w+j,max(1.,floor(uG.x/uZ*.45+.5)));
 if(A!=65535u&&(uMode<2.5||uMode>3.5)){vec4 na=lut(A,0),ca=lut(A,1);float k=ca.r*255.;bool war=B!=65535u&&texelFetch(uM,ivec2(int(A),int(B)),0).r>.5;float cl=B!=65535u?abs(lut(B,1).r*255.-k):0.;
  float px=B==65535u?1e3:gap/(length(vec2(dFdx(gap),dFdy(gap)))+1e-5);px=min(px,B==65535u?1e3:gap*uZ*2.2/uG.x*3.);
  vec3 z;if(uMode>3.5){vec3 y=lut(A,2).rgb;if(uMode>4.5){vec4 t=texture(uY,vec2((w.x+j.x)/3600.,(w.y+j.y-uW.x)/uW.y));if(t.a>.02)y=t.rgb/t.a;}z=mix(vec3(lu),c,.25)*.55;z=mix(z,y*(.62+.75*min(lu,.6)),.80);}
  else if(uMode>.5&&uMode<1.5){z=mix(c,na.rgb*(.30+1.05*min(lu,.62)),.60);}
  else if(uMode>1.5){z=mix(vec3(lu*.35+.03),na.rgb,.55);}
  else{vec3 dk=c*vec3(.40,.365,.34)+vec3(.012,.009,.007);z=k<.5?c*vec3(1.08,1.06,1.03):k<1.5?mix(c*vec3(.90,.38,.31),vec3(.38,.075,.06),.32):k<2.5?mix(c*vec3(.45,.60,.85),vec3(.05,.13,.27),.34):k<3.5?mix(c*vec3(.55,.52,.24),vec3(.24,.19,.03),.40):k<4.5?dk:k<5.5?mix(c,na.rgb*(.30+1.05*min(lu,.62)),.34):mix(c*vec3(.95,.62,.28),vec3(.42,.20,.03),.36);z=mix(c,z,uDim);}
  if(uNews>.5){vec3 y=vec3(0.);if(uMode>3.5){y=lut(A,2).rgb;if(uMode>4.5){vec4 t=texture(uY,vec2((w.x+j.x)/3600.,(w.y+j.y-uW.x)/uW.y));if(t.a>.02)y=t.rgb/t.a;}}
    else if(uMode<.5)y=k<.5?vec3(.20,.42,.92):k<1.5?vec3(.93,.13,.13):k<3.5?vec3(.20,.70,.42):k<4.5?vec3(0.):k<5.5?na.rgb*.8:vec3(.93,.5,.13);
    else y=na.rgb;
    float g=clamp(dot(c,vec3(.34,.5,.16)),0.,1.);g=.045+.47*(1.-exp(-g*1.9));z=vec3(g);bool on=dot(y,vec3(1.))>.03;
    if(on){float hd=smoothstep(.34,.20,length(fract(mat2(.7071,.7071,-.7071,.7071)*gl_FragCoord.xy/5.)-.5));z=mix(z,y*(.25+1.35*g),.76);z+=y*hd*.09;}
    if(on&&land>.02&&uBord>.5){vec3 ec=y.b>y.r+.25&&y.b>y.g+.2?vec3(.16,.82,.86):mix(y*1.25,vec3(1.),.22);vec2 ux=dFdx(uv),uy=dFdy(uv);float n1=0.,n2=0.,rr=4.+5.*fbm(w*uZ*.10);
     for(int i=0;i<8;i++){float a=float(i)*.7854;vec2 d=cos(a)*ux+sin(a)*uy;vec3 q=texture(uT,uv+d*1.8).rgb;n1=max(n1,smoothstep(.03,.07,q.b-q.r));q=texture(uT,uv+d*rr).rgb;n2+=smoothstep(.03,.07,q.b-q.r)*.125;}
     z=mix(z,ec,clamp(n2*1.3,0.,1.)*.50);z=mix(z,ec,n1*.80);}
    c=mix(c,z,land);
    if(uBord>.5&&B!=65535u&&land>.35){float wd=uZ>3.?1.6:1.15;vec3 bc=on?(y.b>y.r+.25&&y.b>y.g+.2?vec3(.16,.82,.86):mix(y*1.25,vec3(1.),.22)):vec3(.93);if(on){float jag=.55+.9*fbm(w*uZ*.11);c=mix(c,bc,smoothstep(9.*jag,0.,px)*.55);}c=mix(c,vec3(0.),smoothstep(wd+1.6,wd+.2,px)*.45);c=mix(c,war?vec3(1.,.25,.20):bc,smoothstep(war?wd+1.1:wd,.1,px)*(on||war?1.:.86));}
  }else{
  c=mix(c,z,land);
  if(uBord>.5&&B!=65535u&&land>.35){float wd=uZ>3.?1.15:.75;if(war){c*=mix(1.,.55,smoothstep(15.,0.,px)*.85);float dts=step(0.,sin(gl_FragCoord.x*.80)*sin(gl_FragCoord.y*.80)+.16);c=mix(c,vec3(1.,.985,.94),smoothstep(2.9,1.9,px)*mix(1.,dts,smoothstep(2.,6.,uZ)));}
   else{c=mix(c,na.rgb*.55,smoothstep(7.,0.,px)*.35);c=mix(c,vec3(.03),smoothstep(wd+1.3,wd+.2,px)*.62);c=mix(c,vec3(.95,.93,.88),smoothstep(wd,.1,px)*(uZ>3.?.80:.62));}}
  }
 }
 if(uNews>.5){vec2 q=mod(gl_FragCoord.xy,26.)-13.;float dt=smoothstep(1.4,.6,length(q));vec3 sea=vec3(.030,.031,.034)+vec3(lu*.10)+dt*.045;if(A==65535u)c=vec3(lu*.7+.03);c=mix(c,sea,water);o=vec4(c,1.);return;}
 float d=length(uE-vec3(w,hh)),fd=clamp((d/length(uE-vec3(uE.xy,0.))-1.55)*.5,0.,.62);c=mix(c,vec3(.30,.36,.42),fd*fd);o=vec4(pow(c,vec3(.98)),1.);})";
static const char* LV =
    "layout(location=0) in vec2 q;layout(location=1) in vec4 s;layout(location=2) in vec2 L;uniform mat4 uVP;uniform vec2 "
    "uV;uniform float uPx,uLift;out vec2 e;out float al;out float hw;void main(){vec4 "
    "A=uVP*vec4(s.xy,hgt(s.xy)+uLift,1.),B=uVP*vec4(s.zw,hgt(s.zw)+uLift,1.);vec2 a=A.xy/A.w*uV,b=B.xy/B.w*uV,d=b-a;float "
    "l=length(d);d=l>.001?d/l:vec2(1,0);vec2 n=vec2(-d.y,d.x);float r=uPx*.5+1.;vec4 C=q.x<.5?A:B;vec2 "
    "p=(q.x<.5?a:b)+n*(q.y-.5)*2.*r+d*(q.x-.5)*2.*r;e=vec2((q.x<.5?-r:l+r),(q.y-.5)*2.*r);al=l;hw=mix(L.x,L.y,q.x);gl_Position="
    "vec4(p/uV*C.w,C.z-C.w*.0006,C.w);if(A.w<.01||B.w<.01)gl_Position=vec4(9,9,9,1);}";
static const char* LF =
    "in vec2 e;in float al;in float hw;out vec4 o;uniform vec4 uC;uniform float uPx,uTime;uniform vec4 uDash;void main(){float "
    "dx=max(max(-e.x,e.x-al),0.);float d=length(vec2(dx,e.y))-uPx*.5;float a=clamp(.5-d,0.,1.);if(uDash.x>0.){float "
    "t=fract(hw*uDash.x-uTime*uDash.z);a*=smoothstep(uDash.y,uDash.y-.06,t);}if(a<.01)discard;o=vec4(uC.rgb,uC.a*a);}";
static bool mk(Prog& P, const string& v, const string& f, string& err) {
  auto one = [&](GLenum t, const string& s) {
    GLuint o = glCreateShader(t);
    string x = "#version 330 core\n" + s;
    const char* p = x.c_str();
    glShaderSource(o, 1, &p, nullptr);
    glCompileShader(o);
    GLint ok;
    glGetShaderiv(o, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char b[2000];
      glGetShaderInfoLog(o, 2000, nullptr, b);
      err = b;
    }
    glAttachShader(P.p, o);
  };
  P.p = glCreateProgram();
  one(GL_VERTEX_SHADER, v);
  one(GL_FRAGMENT_SHADER, f);
  glLinkProgram(P.p);
  GLint ok;
  glGetProgramiv(P.p, GL_LINK_STATUS, &ok);
  if (!ok && err.empty()) {
    char b[2000];
    glGetProgramInfoLog(P.p, 2000, nullptr, b);
    err = b;
  }
  return ok != 0;
}

/* ---------- textures; satellite tiles are unpacked on worker threads ---------- */
static float aniso = 1;
static GLuint mkTex(GLenum f) {
  GLuint t;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, w, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
  return t;
}
struct Img {
  int w = 0, h = 0;
  vector<uint8_t> d;
};
static Img webp(const string& f) {
  Img m;
  FILE* h = fopen(f.c_str(), "rb");
  if (!h) return m;
  fseek(h, 0, SEEK_END);
  vector<uint8_t> b(ftell(h));
  rewind(h);
  size_t n = fread(b.data(), 1, b.size(), h);
  fclose(h);
  if (!WebPGetInfo(b.data(), n, &m.w, &m.h)) {
    m.w = 0;
    return m;
  }
  m.d.resize(size_t(m.w) * m.h * 3);
  if (!WebPDecodeRGBInto(b.data(), n, m.d.data(), m.d.size(), m.w * 3)) m.w = 0;
  return m;
}
static GLuint up(const Img& m) {
  GLuint t = mkTex(GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, m.w, m.h, 0, GL_RGB, GL_UNSIGNED_BYTE, m.d.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  if (aniso > 1) glTexParameterf(GL_TEXTURE_2D, 0x84FE, std::min(8.f, aniso));
  return t;
}
struct Tile {
  GLuint t = 0;
  int used = 0;
  bool bad = false;
};
static std::map<string, Tile> tiles;
static std::deque<string> want;
static vector<std::pair<string, Img>> done;
static std::mutex mu;
static std::condition_variable cv;
static std::atomic<int> busy{0};
static int frame = 0;
static std::set<std::pair<int, int>> sBase, sHd;
static void worker() {
  for (;;) {
    string k;
    {
      std::unique_lock<std::mutex> l(mu);
      cv.wait(l, [] { return !want.empty(); });
      k = want.back();
      want.pop_back();
    }
    Img m = webp(dir + "/tiles/" + k + ".webp");
    std::lock_guard<std::mutex> l(mu);
    done.push_back({k, std::move(m)});
  }
}
static GLuint tile(const string& k) {
  auto& t = tiles[k];
  if (!t.used) {
    std::lock_guard<std::mutex> l(mu);
    want.push_back(k);
    busy++;
    cv.notify_one();
  }
  t.used = frame;
  return t.t;
}
int loading() { return busy; }
static void collect() {
  std::pair<string, Img> d;
  for (int i = 0; i < 2; i++) {
    {
      std::lock_guard<std::mutex> l(mu);
      if (done.empty()) break;
      d = std::move(done.back());
      done.pop_back();
    }
    busy--;
    auto& t = tiles[d.first];
    if (d.second.w)
      t.t = up(d.second);
    else
      t.bad = true;
  }
  if (frame % 30 == 0 && tiles.size() > 34) {
    vector<std::pair<int, string>> l;
    for (auto& [k, t] : tiles)
      if (t.t && frame - t.used > 60) l.push_back({t.used, k});
    std::sort(l.begin(), l.end());
    for (size_t i = 0; i < l.size() && tiles.size() > 28; i++) {
      glDeleteTextures(1, &tiles[l[i].second].t);
      tiles.erase(l[i].second);
    }
  }
}
unsigned loadTexture(const string& f, int* w, int* h) {
  int a, b, n;
  uint8_t* d = nullptr;
  bool wp = f.size() > 5 && f.substr(f.size() - 5) == ".webp";
  if (wp) {
    std::ifstream q(f, std::ios::binary);
    vector<uint8_t> v((std::istreambuf_iterator<char>(q)), std::istreambuf_iterator<char>());
    if (v.size()) d = WebPDecodeRGBA(v.data(), v.size(), &a, &b);
  } else
    d = stbi_load(f.c_str(), &a, &b, &n, 4);
  if (!d) return 0;
  GLuint t = mkTex(GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, a, b, 0, GL_RGBA, GL_UNSIGNED_BYTE, d);
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  if (wp)
    WebPFree(d);
  else
    stbi_image_free(d);
  if (w) *w = a;
  if (h) *h = b;
  return t;
}

unsigned spriteTexture(int kind) {
  const int n = 128;
  vector<uint8_t> d(n * n * 4, 255);
  auto h = [](int x, int y) {
    uint32_t k = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
    k = (k ^ k >> 13) * 1274126177u;
    return ((k ^ k >> 16) & 65535) / 65535.f;
  };
  auto noise = [&](float x, float y) {
    int i = (int)std::floor(x), j = (int)std::floor(y);
    float a = x - i, b = y - j;
    a = a * a * (3 - 2 * a), b = b * b * (3 - 2 * b);
    return (h(i, j) * (1 - a) + h(i + 1, j) * a) * (1 - b) + (h(i, j + 1) * (1 - a) + h(i + 1, j + 1) * a) * b;
  };
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) {
      float u = (x + .5f) / n * 2 - 1, v = (y + .5f) / n * 2 - 1, r = std::sqrt(u * u + v * v), a;
      if (kind == 0)
        a = std::pow(std::max(0.f, 1 - r), 2.2f);
      else if (kind == 1) {
        float f = noise(u * 3 + 9, v * 3 + 9) * .55f + noise(u * 7 + 31, v * 7) * .3f + noise(u * 15, v * 15 + 50) * .15f;
        a = clampv((1.02f - r - (1 - f) * .62f) * 2.6f, 0.f, 1.f) * (.55f + .45f * f);
        uint8_t c = uint8_t(255 * (.72f + .28f * clampv(f * 1.2f - v * .25f, 0.f, 1.f)));
        d[(y * n + x) * 4] = d[(y * n + x) * 4 + 1] = d[(y * n + x) * 4 + 2] = c;
      } else {
        float k = (r - .86f) / .09f;
        a = std::exp(-k * k) + (r < .86f ? .18f * r * r : 0);
      }
      d[(y * n + x) * 4 + 3] = uint8_t(255 * clampv(a, 0.f, 1.f));
    }
  GLuint t = mkTex(GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, d.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  return t;
}
void blendAdd(ImDrawList* d, bool on) {
  if (on)
    d->AddCallback([](const ImDrawList*, const ImDrawCmd*) { glBlendFunc(GL_SRC_ALPHA, GL_ONE); }, nullptr);
  else
    d->AddCallback(
        [](const ImDrawList*, const ImDrawCmd*) {
          glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        },
        nullptr);
}

/* ---------- lines draped on the ground ---------- */
static void setLines(const string& name, vector<Seg>& v) {
  auto key = [](const Seg& s) { return int(s.x0 / PAD) * 1000 + int((s.y0 + 3000) / PAD); };
  std::stable_sort(v.begin(), v.end(), [&](const Seg& a, const Seg& b) { return key(a) < key(b); });
  auto& L = lines[name];
  L.g.clear();
  L.n = (int)v.size();
  int last = -1;
  for (int i = 0; i < L.n; i++) {
    int k = key(v[i]);
    if (k != last) L.g.push_back({i, 0, float(k / 1000) * PAD, float(k % 1000) * PAD - 3000}), last = k;
    L.g.back().n++;
  }
  if (!L.vao) {
    glGenVertexArrays(1, &L.vao);
    glGenBuffers(1, &L.buf);
    glBindVertexArray(L.vao);
    glBindBuffer(GL_ARRAY_BUFFER, quadBuf);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, false, 0, nullptr);
  }
  glBindVertexArray(L.vao);
  glBindBuffer(GL_ARRAY_BUFFER, L.buf);
  glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Seg), v.data(), GL_DYNAMIC_DRAW);
}
static void drawLines(const char* name, V3 c, float a, float px, std::array<float, 4> dash, const std::array<float, 4>& b,
                      float time) {
  auto it = lines.find(name);
  if (it == lines.end() || !it->second.n || a <= 0) return;
  auto& L = it->second;
  glUniform4f(lin["uC"], c[0], c[1], c[2], a);
  glUniform1f(lin["uPx"], px);
  glUniform1f(lin["uLift"], 0);
  glUniform4fv(lin["uDash"], 1, dash.data());
  glUniform1f(lin["uTime"], time);
  glBindVertexArray(L.vao);
  glBindBuffer(GL_ARRAY_BUFFER, L.buf);
  int s = 0, n = 0;
  auto flush = [&] {
    if (!n) return;
    size_t o = s * sizeof(Seg);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, false, 24, (void*)o);
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, false, 24, (void*)(o + 16));
    glVertexAttribDivisor(2, 1);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, n);
    n = 0;
  };
  for (auto& g : L.g) {
    if (g.x > b[2] + 30 || g.x + PAD < b[0] - 30 || g.y > b[3] + 30 || g.y + PAD < b[1] - 30) continue;
    if (n && s + n == g.s)
      n += g.n;
    else {
      flush();
      s = g.s;
      n = g.n;
    }
  }
  flush();
}
static void push(vector<Seg>& v, const vector<V2>& p, bool rev = false) {
  float l = 0;
  int n = (int)p.size();
  for (int i = 0; i + 1 < n; i++) {
    V2 a = rev ? p[n - 1 - i] : p[i], b = rev ? p[n - 2 - i] : p[i + 1];
    float d = len(b - a);
    v.push_back({a.x, a.y, b.x, b.y, l, l + d});
    l += d;
  }
}
static vector<int> supKey;
static void supplyLayer() {
  vector<int> k;
  for (auto& s : supplyLines) k.push_back(s.e * 2 + (W.edge[s.e].a == s.a));
  if (k == supKey) return;
  supKey = k;
  vector<Seg> v;
  for (auto& s : supplyLines) {
    auto& e = W.edge[s.e];
    auto& p = e.rail && e.rpts.size() > 1 ? e.rpts : e.pts;
    if (p.size() > 1)
      push(v, p, e.a != s.a);
    else {
      vector<V2> q{W.node[s.a], W.node[s.b]};
      push(v, q);
    }
  }
  setLines("sup", v);
}

/* ---------- control ---------- */
void refreshColours() {
  uint8_t d[2 * MAXN * 4] = {};
  static uint8_t w[MAXN * MAXN];
  memset(w, 0, sizeof w);
  int me = G.player, N = (int)G.nat.size();
  bool pw = me >= 0 && inWar(me);
  for (int i = 0; i < N; i++) {
    auto& c = G.nat[i];
    for (int k = 0; k < 3; k++) d[i * 4 + k] = uint8_t(clampv(c.col[k], 0.f, 1.f) * 255);
    d[i * 4 + 3] = 255;
    int cl = me < 0 ? 5 : i == me ? 0 : atWar(me, i) ? 1 : clashOf(me, i) ? 6 : friendly(me, i) ? 2 : 4;
    if (cl == 4 && pw)
      for (int j = 0; j < N; j++)
        if (atWar(me, j) && atWar(i, j)) cl = 3;
    d[(MAXN + i) * 4] = (uint8_t)cl;
    for (int j = 0; j < N; j++) w[j * MAXN + i] = atWar(i, j) ? 255 : 0;
  }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glBindTexture(GL_TEXTURE_2D, lutTex);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, MAXN, 2, GL_RGBA, GL_UNSIGNED_BYTE, d);
  glBindTexture(GL_TEXTURE_2D, warTex);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, MAXN, MAXN, GL_RED, GL_UNSIGNED_BYTE, w);
}

void setLayer(bool town, const vector<std::array<float, 3>>& col) {
  auto b = [](float v) { return (uint8_t)(clampv(v, 0.f, 1.f) * 255); };
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  if (!town) {
    uint8_t d[MAXN * 4] = {};
    for (size_t i = 0; i < col.size() && i < (size_t)MAXN; i++)
      for (int k = 0; k < 4; k++) d[i * 4 + k] = k < 3 ? b(col[i][k]) : 255;
    glBindTexture(GL_TEXTURE_2D, lutTex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 2, MAXN, 1, GL_RGBA, GL_UNSIGNED_BYTE, d);
    return;
  }
  // one pixel for each 3 by 3 block of ground, plus a margin over the water so coasts keep their colour
  static vector<uint16_t> who;
  static int w = 0, h = 0;
  if (who.empty()) {
    w = W.W / 3, h = W.H / 3;
    who.assign(size_t(w) * h, SEA);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++)
        for (int k = 0; k < 9 && who[size_t(y) * w + x] == SEA; k++) {
          static const int o[9] = {4, 1, 3, 5, 7, 0, 2, 6, 8};
          who[size_t(y) * w + x] = W.area[size_t(y * 3 + o[k] / 3) * W.W + x * 3 + o[k] % 3];
        }
    glBindTexture(GL_TEXTURE_2D, layTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  }
  vector<uint32_t> c(col.size());
  for (size_t i = 0; i < col.size(); i++) c[i] = b(col[i][0]) | b(col[i][1]) << 8 | b(col[i][2]) << 16 | 0xff000000u;
  vector<uint32_t> px(who.size());
  for (size_t i = 0; i < who.size(); i++) px[i] = who[i] < c.size() ? c[who[i]] : 0;
  glBindTexture(GL_TEXTURE_2D, layTex);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
}
static void syncControl() {
  if (G.own.empty()) return;
  glBindTexture(GL_TEXTURE_2D, ownTex);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
  if (allDirty) {
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W.W, W.H, GL_RED_INTEGER, GL_UNSIGNED_SHORT, G.own.data());
    allDirty = false;
    dirtyBlocks.clear();
    return;
  }
  if (dirtyBlocks.empty()) return;
  glPixelStorei(GL_UNPACK_ROW_LENGTH, W.W);
  for (auto& [x, y] : dirtyBlocks) {
    int X = x * 64, Y = y * 64;
    glTexSubImage2D(GL_TEXTURE_2D, 0, X, Y, std::min(64, W.W - X), std::min(64, W.H - Y), GL_RED_INTEGER, GL_UNSIGNED_SHORT,
                    &G.own[size_t(Y) * W.W + X]);
  }
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  dirtyBlocks.clear();
}

bool init(const string& assets, string& err) {
  dir = assets;
  GLint mx;
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mx);
  if (mx < W.W) {
    err = "This graphics card can't hold the map (needs textures of " + std::to_string(W.W) + " pixels, it allows " +
          std::to_string(mx) + ")";
    return false;
  }
  glGetFloatv(0x84FF, &aniso);
  while (glGetError()) {
  }
  if (!mk(ter, string(HGT) + TV, string(HGT) + NOI + TFS, err) || !mk(lin, string(HGT) + LV, LF, err)) return false;
  {
    const int n = 72;
    vector<float> v;
    vector<uint16_t> ix;
    for (int j = 0; j <= n; j++)
      for (int i = 0; i <= n; i++) v.push_back(float(i) / n), v.push_back(float(j) / n);
    for (int j = 0; j < n; j++)
      for (int i = 0; i < n; i++) {
        int a = j * (n + 1) + i;
        for (int k : {a, a + 1, a + n + 1, a + 1, a + n + 2, a + n + 1}) ix.push_back((uint16_t)k);
      }
    gridN = (int)ix.size();
    glGenVertexArrays(1, &gridVao);
    glBindVertexArray(gridVao);
    GLuint b[2];
    glGenBuffers(2, b);
    glBindBuffer(GL_ARRAY_BUFFER, b[0]);
    glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, false, 0, nullptr);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 2, ix.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    float q[] = {0, 0, 1, 0, 0, 1, 1, 1};
    glGenBuffers(1, &quadBuf);
    glBindBuffer(GL_ARRAY_BUFFER, quadBuf);
    glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
  }
  int n;
  uint8_t* h = stbi_load((dir + "/height.png").c_str(), &hW, &hH, &n, 1);
  if (!h) {
    err = "assets/height.png is missing";
    return false;
  }
  hd.assign(h, h + size_t(hW) * hH);
  stbi_image_free(h);
  hTex = mkTex(GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, hW, hH, 0, GL_RED, GL_UNSIGNED_BYTE, hd.data());
  Img o = webp(dir + "/tiles/world.webp");
  if (!o.w) {
    err = "assets/tiles/world.webp is missing";
    return false;
  }
  ovTex = up(o);
  ownTex = mkTex(GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, W.W, W.H, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, nullptr);
  lutTex = mkTex(GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, MAXN, 3, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  layTex = mkTex(GL_LINEAR);
  {
    const uint8_t z[4] = {};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, z);
  }
  warTex = mkTex(GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, MAXN, MAXN, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
  while (GLenum e = glGetError()) err = "OpenGL error " + std::to_string(e) + " while making textures";
  if (!err.empty()) return false;
  for (auto& b : W.base) sBase.insert({b[0], b[1]});
  for (auto& b : W.hd) sHd.insert({b[0], b[1]});
  vector<Seg> r[3], rl;
  for (auto& e : W.edge) {
    if (e.sea) continue;
    if (e.pts.size() > 1) push(r[std::min<int>(2, e.lvl)], e.pts);
    if (e.rail && e.rpts.size() > 1) push(rl, e.rpts);
  }
  setLines("track", r[0]);
  setLines("road", r[1]);
  setLines("main", r[2]);
  setLines("rail", rl);
  for (int i = 0; i < 2; i++) std::thread(worker).detach();
  setCam(cam);
  return true;
}
void resize(int w, int h) {
  SW = std::max(1, w);
  SH = std::max(1, h);
}
void draw(const Cam& c, const MapStyle& s) {
  frame++;
  collect();
  setCam(c);
  syncControl();
  supplyLayer();
  auto b = bounds();
  float z = c.z;
  glViewport(0, 0, SW, SH);
  if (s.news)
    glClearColor(.032f, .033f, .036f, 1);
  else
    glClearColor(.035f, .085f, .13f, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDisable(GL_SCISSOR_TEST);
  auto bind = [](int i, GLuint t) {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_2D, t);
  };
  auto common = [&](Prog& p) {
    glUseProgram(p.p);
    bind(3, hTex);
    glUniform1i(p["uH"], 3);
    glUniform4f(p["uW"], W.y0, W.ny * W.U, 0, 0);
    glUniform1f(p["uHs"], hs);
    glUniformMatrix4fv(p["uVP"], 1, false, vp);
  };
  common(ter);
  bind(1, ownTex);
  glUniform1i(ter["uO"], 1);
  bind(2, lutTex);
  glUniform1i(ter["uL"], 2);
  bind(5, layTex);
  glUniform1i(ter["uY"], 5);
  bind(4, warTex);
  glUniform1i(ter["uM"], 4);
  glUniform1i(ter["uT"], 0);
  glUniform3f(ter["uE"], eye[0], eye[1], eye[2]);
  glUniform1f(ter["uZ"], z);
  glUniform1f(ter["uTime"], s.time);
  glUniform1f(ter["uMode"], (float)s.mode);
  glUniform1f(ter["uDim"], s.dim);
  glUniform1f(ter["uBord"], s.borders);
  glUniform1f(ter["uRel"], s.relief);
  glUniform1f(ter["uNews"], s.news);
  glUniform2f(ter["uG"], (float)W.G, 0);
  glBindVertexArray(gridVao);
  auto patch = [&](GLuint t, float x, float y, float w, std::array<float, 4> uv) {
    bind(0, t);
    glUniform4f(ter["uR"], x, y, w, w);
    glUniform4fv(ter["uUV"], 1, uv.data());
    glDrawElements(GL_TRIANGLES, gridN, GL_UNSIGNED_SHORT, nullptr);
  };
  float u = W.U;
  std::array<float, 4> all = {0, W.y0, W.nx * u, W.ny * u};
  int i0 = std::max(0, int(b[0] / u)), i1 = std::min(W.nx - 1, int(b[2] / u)), j0 = std::max(0, int((b[1] - W.y0) / u)),
      j1 = std::min(W.ny - 1, int((b[3] - W.y0) / u));
  for (int j = j0; j <= j1; j++)
    for (int i = i0; i <= i1; i++) {
      float x = i * u, y = W.y0 + j * u;
      GLuint base = z > 1.7f && sBase.count({i, j}) ? tile("0-" + std::to_string(i) + "-" + std::to_string(j)) : 0;
      std::array<float, 4> uv = {x, y, u, u};
      if (z <= 8.5f) {
        patch(base ? base : ovTex, x, y, u, base ? uv : all);
        continue;
      }
      for (int a = 0; a < 2; a++)
        for (int d = 0; d < 2; d++) {
          float h = u / 2, X = x + a * h, Y = y + d * h;
          if (X > b[2] || Y > b[3] || X + h < b[0] || Y + h < b[1]) continue;
          int q = i * 2 + a, r = j * 2 + d;
          GLuint t = Y + h > c.y - 900 / z && sHd.count({q, r}) ? tile("1-" + std::to_string(q) + "-" + std::to_string(r)) : 0;
          patch(t ? t : base ? base : ovTex, X, Y, h, t ? std::array<float, 4>{X, Y, h, h} : base ? uv : all);
        }
    }
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  common(lin);
  glUniform2f(lin["uV"], SW / 2.f, SH / 2.f);
  auto L = [&](const char* n, V3 col, float a, float w, std::array<float, 4> d = {0, 0, 0, 0}) {
    if (s.news) {  // thin pale lines, and only close up
      if (z < 7 || w < .7f) return;
      float g = (col[0] + col[1] + col[2]) / 3;
      col = {g, g, g}, a *= .7f;
    }
    drawLines(n, col, a, w, d, b, s.time);
  };
  if (s.roads) {
    if (z > 8) L("track", {.16f, .14f, .12f}, .34f * std::min(1.f, (z - 8) / 10), std::min(2.f, .6f + z * .02f));
    float rw = std::min(5.5f, .55f + std::pow(z, .72f) * .19f), ra = clampv((z - 2) / 4, 0.f, 1.f);
    if (z > 5) {
      L("road", {.10f, .09f, .08f}, .45f * ra, rw * .8f + 1.5f);
      L("main", {.08f, .07f, .06f}, .55f * ra, rw * 1.25f + 1.8f);
    }
    if (z > 2) {
      L("road", {.36f, .35f, .34f}, .95f * ra, rw * .8f);
      if (z > 9)
        L("main", {.55f, .52f, .46f}, .95f, rw * 1.25f);
      else
        L("main", {.42f, .40f, .37f}, .95f * ra, rw * 1.25f);
    }
    if (z > 7) {
      float a = std::min(.9f, (z - 6) / 6);
      L("rail", {.07f, .07f, .08f}, a, 1.2f);
      L("rail", {.07f, .07f, .08f}, a, 5, {z / 7, .2f, 0, 0});
    }
  }
  if (s.supply && z > 1.2f && s.mode < 4 && !s.news) {
    L("sup", {.25f, .65f, 1}, .16f, 6 + std::min(4.f, z * .08f));
    L("sup", {.50f, .80f, 1}, .62f, 1.1f);
    L("sup", {.85f, .96f, 1}, .9f, 1.9f, {z / 30, .22f, .9f, 0});
  }
  glDepthMask(GL_TRUE);
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(0);
  glActiveTexture(GL_TEXTURE0);
}
static GLuint cFbo = 0, cTex = 0, cDep = 0;
static int cW = 0, cH = 0;
void canvas(int w, int h) {
  if (!w) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return;
  }
  if (w != cW || h != cH) {
    if (cFbo) glDeleteFramebuffers(1, &cFbo), glDeleteTextures(1, &cTex), glDeleteRenderbuffers(1, &cDep);
    cW = w, cH = h;
    cTex = mkTex(GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenRenderbuffers(1, &cDep);
    glBindRenderbuffer(GL_RENDERBUFFER, cDep);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glGenFramebuffers(1, &cFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, cFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, cTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, cDep);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, cFbo);
}
void takeCanvas(vector<uint8_t>& d) {
  d.resize(size_t(cW) * cH * 3);
  glBindFramebuffer(GL_FRAMEBUFFER, cFbo);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, cW, cH, GL_RGB, GL_UNSIGNED_BYTE, d.data());
}
void showCanvas(int w, int h) {
  glBindFramebuffer(GL_READ_FRAMEBUFFER, cFbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(.02f, .03f, .04f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  float k = std::min(float(w) / cW, float(h) / cH) * .92f;
  int x = int(w - cW * k) / 2, y = int(h - cH * k) / 2;
  glBlitFramebuffer(0, 0, cW, cH, x, y, x + int(cW * k), y + int(cH * k), GL_COLOR_BUFFER_BIT, GL_LINEAR);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
void freeTexture(unsigned t) { glDeleteTextures(1, &t); }
unsigned newsPhoto(V2 at, float zoom, const MapStyle& st, int w, int h) {
  int ow = SW, oh = SH;
  Cam was = cam, c;
  c.x = at.x, c.y = at.y, c.z = zoom, c.tilt = .5f;
  MapStyle s = st;
  s.supply = false, s.news = false;
  canvas(w, h);
  resize(w, h);
  draw(c, s);
  vector<uint8_t> d;
  takeCanvas(d);
  canvas(0, 0);
  resize(ow, oh);
  setCam(was);
  vector<uint8_t> o(size_t(w) * h * 4);
  uint32_t r = 991;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const uint8_t* p = &d[(size_t(h - 1 - y) * w + x) * 3];
      float l = (p[0] * .45f + p[1] * .42f + p[2] * .13f) / 255;
      l = clampv(std::pow(l, .62f) * 1.28f - .04f, 0.f, 1.f);
      r = r * 1664525u + 1013904223u;
      float dots = (std::sin((x + y) * 1.57f) * std::sin((x - y) * 1.57f)) * .07f;
      l = clampv(l + dots + ((r >> 24) / 255.f - .5f) * .10f, 0.f, 1.f);
      uint8_t* q = &o[(size_t(y) * w + x) * 4];
      q[0] = uint8_t(24 + l * 200), q[1] = uint8_t(23 + l * 190), q[2] = uint8_t(22 + l * 168), q[3] = 255;
    }
  GLuint t = mkTex(GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, o.data());
  return t;
}
void saveArea(const string& f, int x, int y, int w, int h) {
  x = clampv(x, 0, SW - 1), y = clampv(y, 0, SH - 1);
  w = std::min(w, SW - x), h = std::min(h, SH - y);
  if (w < 8 || h < 8) return;
  vector<uint8_t> d(size_t(w) * h * 3);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(x, SH - y - h, w, h, GL_RGB, GL_UNSIGNED_BYTE, d.data());
  stbi_flip_vertically_on_write(1);
  stbi_write_png(f.c_str(), w, h, 3, d.data(), w * 3);
}
void screenshot(const string& f) {
  vector<uint8_t> d(size_t(SW) * SH * 3);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, SW, SH, GL_RGB, GL_UNSIGNED_BYTE, d.data());
  stbi_flip_vertically_on_write(1);
  stbi_write_png(f.c_str(), SW, SH, 3, d.data(), SW * 3);
}
}  // namespace view
