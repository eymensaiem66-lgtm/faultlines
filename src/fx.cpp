// Smoke, fire, missiles and aircraft. The simulation only says "this flew from here to there and hit"; everything seen is made
// here.
#include "fx.h"
namespace fx {
float shake = 0, speedK = 1.9f;
static ImDrawList* dl;
static std::array<float, 4> B;
static unsigned tGlow, tPuff, tRing;
static float clockT = 0;
static uint32_t sd = 77;
static float rn() {  // its own dice, so watching never changes the war
  sd ^= sd << 13, sd ^= sd >> 17, sd ^= sd << 5;
  return (sd & 0xffffff) / 16777216.f;
}
static float rr(float a, float b) { return a + (b - a) * rn(); }
static bool vis(V2 p, float m) { return p.x > B[0] - m && p.x < B[2] + m && p.y > B[1] - m && p.y < B[3] + m; }
static ImVec2 iv(V2 p) { return {p.x, p.y}; }
static float zs() { return clampv(std::pow(ui::cam.z / 12.f, .55f), .42f, 2.1f) * ui::S; }  // effects grow with zoom, but gently
static ImU32 rgba(float r, float g, float b, float a) {
  auto k = [](float v) { return (int)(clampv(v, 0.f, 1.f) * 255); };
  return IM_COL32(k(r), k(g), k(b), k(a));
}
// seen from straight above, height would be invisible, so it also pushes things up the screen
static V2 at(V2 w, float h) {
  V2 p = view::project(w, h);
  p.y -= h * ui::cam.z * .75f * (1 - ui::cam.tilt);
  return p;
}
static void sprite(unsigned t, V2 p, float r, ImU32 c, float ang = 0) {
  if (!(c >> 24) || r < .3f) return;
  if (!ang) {
    dl->AddImage((ImTextureID)(intptr_t)t, {p.x - r, p.y - r}, {p.x + r, p.y + r}, {0, 0}, {1, 1}, c);
    return;
  }
  float x = std::cos(ang) * r, y = std::sin(ang) * r;
  dl->AddImageQuad((ImTextureID)(intptr_t)t, {p.x - x + y, p.y - y - x}, {p.x + x + y, p.y + y - x}, {p.x + x - y, p.y + y + x},
                   {p.x - x - y, p.y - y + x}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, c);
}
void glow(V2 p, float r, ImU32 c) { sprite(tGlow, p, r, c); }
void flash(ImDrawList* d, V2 p, float r, float k) {
  if (!tGlow) return;
  dl = d;
  view::blendAdd(d, true);
  sprite(tGlow, p, r * 2.6f, rgba(1, .62f, .25f, .75f * k));
  sprite(tGlow, p, r, rgba(1, .95f, .8f, k));
  view::blendAdd(d, false);
}

/* ---------- particles ---------- */
enum K : uint8_t { SMOKE, DUST, FIRE, SPARK, FLASH, RING, SPLASH, FLARE };
struct Pt {
  V2 w, v;
  float h, vh, t, life, r, grow, ang, tone;
  K k;
};
static vector<Pt> ps;
static void add(K k, V2 w, float h, V2 v, float vh, float life, float r, float grow, float tone = 0) {
  if (ps.size() < 5200) ps.push_back({w, v, h, vh, 0, life, r, grow, rn() * 6.28f, tone, k});
}
struct Emit {
  V2 p;
  float t, life, k, next;
  bool sea;
};
static vector<Emit> em;
struct Later {
  float t;
  V2 p;
  float h, k;
  uint8_t kind;
};
static vector<Later> later;
static const V2 WIND = {.13f, -.05f};
static V2 dir(float a, float l) { return {std::cos(a) * l, std::sin(a) * l}; }
static float u1() { return 9.f / std::max(4.f, ui::cam.z); }  // a world length that looks alike at every zoom
static void explode(V2 p, float h, float k, bool air = false) {
  float w = u1() * k;
  int c = W.cell(p);
  bool sea = c >= 0 && W.area[c] == SEA;
  add(FLASH, p, h, {}, 0, .16f, 38 * k, 40);
  add(RING, p, h, {}, 0, .55f, 8 * k, 130 * k, air);
  for (int i = 0; i < 9; i++)
    add(FIRE, p + dir(rn() * 6.28f, rn() * .14f * w), h + rn() * .1f * w, dir(rn() * 6.28f, rr(.05f, .55f) * w), rr(.1f, .8f) * w,
        rr(.35f, .85f), rr(8, 17) * k, rr(10, 26) * k);
  for (int i = 0; i < 16; i++) add(SPARK, p, h, dir(rn() * 6.28f, rr(.5f, 2.3f) * w), rr(.4f, 2.4f) * w, rr(.4f, 1.f), 1.4f, 0);
  if (air) {
    for (int i = 0; i < 7; i++)
      add(SMOKE, p + dir(rn() * 6.28f, .1f * w), h, dir(rn() * 6.28f, rr(.05f, .3f) * w), rr(-.05f, .1f) * w, rr(1.2f, 2.6f),
          rr(7, 13) * k, rr(7, 14), .55f);
    snd::play(snd::FLAK, p, .8f * k);
    return;
  }
  if (sea) {
    for (int i = 0; i < 14; i++)
      add(SPLASH, p + dir(rn() * 6.28f, .08f * w), 0, dir(rn() * 6.28f, rr(.02f, .22f) * w), rr(.9f, 2.6f) * w, rr(.6f, 1.2f),
          rr(5, 10) * k, 9);
    snd::play(snd::SPLASH, p, k);
  } else {
    for (int i = 0; i < 12; i++) {
      float a = i * .5236f + rn() * .3f;
      add(DUST, p + dir(a, .1f * w), 0, dir(a, rr(.5f, .9f) * w), rr(.02f, .15f) * w, rr(.8f, 1.6f), rr(7, 12) * k,
          rr(12, 20) * k);
    }
    if (k > .55f) em.push_back({p, 0, rr(3.5f, 6.f) * (.5f + k * .6f), k, 0, false});
    snd::play(k > 1.15f ? snd::BIGBOOM : snd::BOOM, p, k);
  }
  if (ui::cam.z > 4) shake = std::min(1.f, shake + .20f * k * clampv(ui::cam.z / 25, .15f, 1.f));
}
static void small(V2 p, float k) {
  float w = u1() * k;
  int c = W.cell(p);
  if (c >= 0 && W.area[c] == SEA) {
    for (int i = 0; i < 7; i++)
      add(SPLASH, p, 0, dir(rn() * 6.28f, rr(.02f, .15f) * w), rr(.7f, 1.9f) * w, rr(.5f, 1.f), rr(4, 8) * k, 7);
    snd::play(snd::SPLASH, p, .5f * k);
    return;
  }
  add(FLASH, p, 0, {}, 0, .16f, 30 * k, 30);
  for (int i = 0; i < 4; i++)
    add(FIRE, p, 0, dir(rn() * 6.28f, rr(.05f, .3f) * w), rr(.1f, .5f) * w, rr(.25f, .5f), rr(5, 10) * k, 14 * k);
  for (int i = 0; i < 5; i++)
    add(DUST, p, 0, dir(rn() * 6.28f, rr(.1f, .45f) * w), rr(.05f, .3f) * w, rr(.8f, 1.7f), rr(5, 9) * k, rr(8, 14) * k);
  snd::play(snd::ARTY, p, .6f * k);
}

/* ---------- the bomb ---------- */
struct Mush {
  V2 p;
  float t, k;
};
static vector<Mush> mush;
static float white = 0;
static void mushroom(V2 p) {
  for (auto& m : mush)
    if (m.t < .15f && len(m.p - p) < .5f) return;
  if (mush.size() > 170) mush.erase(mush.begin());
  mush.push_back({p, 0, rr(.85f, 1.2f)});
  if (vis(p, 3)) {
    static float lastW = -99;  // one flash for the first, not a strobe
    if (std::fabs(clockT - lastW) > 14) white = std::max(white, ui::cam.z > 6 ? .62f : .2f);
    lastW = clockT;
    shake = std::min(1.6f, shake + (ui::cam.z > 6 ? 1.2f : .3f));
  }
  static float last = -9;
  if (std::fabs(clockT - last) > .35f) last = clockT, snd::play(snd::NUKEBOOM, p, 1.5f);
}
static float nz() { return clampv(std::pow(ui::cam.z / 12.f, .62f), .20f, 2.6f) * ui::S; }
static bool coming(V2 p);
static void scarsDraw() {  // scorched ground, and a sick glow while it's still hot
  int day = G.day();
  float z = ui::cam.z;
  for (auto& s : G.scars) {
    if (!vis(s.p, 3) || (day - s.day < 12 && coming(s.p))) continue;
    float a = 1 - (day - s.day) / 3650.f, hot = std::max(0.f, 1 - (day - s.day) / 400.f),
          r = std::max(5 * ui::S, 1.15f * z * s.k);
    V2 q = view::project(s.p);
    sprite(tPuff, q, r * 1.5f, rgba(.05f, .045f, .04f, .80f * a), s.k * 9);
    sprite(tPuff, q, r * .9f, rgba(.02f, .02f, .02f, .75f * a), s.k * 5);
    if (hot > 0) sprite(tGlow, q, r * 2.1f, rgba(.62f, .72f, .16f, .20f * hot));
  }
}
static void mushDraw(float dt) {
  for (auto& m : mush) m.t += dt;
  mush.erase(std::remove_if(mush.begin(), mush.end(), [](const Mush& m) { return m.t > 13; }), mush.end());
  float z = nz();
  auto up = [&](V2 p, float h) {
    V2 s = view::project(p);
    s.y -= h * z;
    return s;
  };
  for (auto& m : mush) {
    if (!vis(m.p, 12)) continue;
    float t = m.t, k = m.k, fade = clampv((13 - t) / 5, 0.f, 1.f), rise = 1 - std::exp(-t * .75f), H = 118 * k * rise,
          hot = std::exp(-t * .62f);
    if (t < .12f) continue;
    // ground dust running outwards
    for (int i = 0; i < 18; i++) {
      float a = i * .349f + m.k * 7, q = (1 - std::exp(-t * 1.5f)) * 92 * k * (.85f + .15f * std::sin(i * 5.3f));
      V2 c = view::project(m.p) + V2{std::cos(a) * q * z, std::sin(a) * q * z * .55f};
      sprite(tPuff, c, (16 + t * 5) * k * z, rgba(.45f, .39f, .32f, .30f * fade * std::exp(-t * .16f)), a + t * .1f);
    }
    // the stem
    for (int i = 0; i < 12; i++) {
      float u = i / 11.f, w = (15 - 7 * std::sin(u * 3.14f)) * k;
      V2 c = up(m.p, H * u) + V2{std::sin(t * .6f + i * 1.7f) * 2.4f * z, 0};
      float g = .30f + .10f * u;
      sprite(tPuff, c, w * 1.25f * z, rgba(g + hot * .65f, g * .92f + hot * .30f, g * .85f, .72f * fade), i * 1.3f + t * .25f);
    }
    // the cap rolls outwards and over
    float R = (20 + 34 * (1 - std::exp(-t * .55f))) * k;
    for (int ring = 0; ring < 3; ring++)
      for (int i = 0; i < 15; i++) {
        float a = i * .4189f + ring * .21f + t * .05f, rr_ = R * (ring == 0 ? 1.f : ring == 1 ? .68f : .30f), roll = t * .9f + i;
        V2 c = up(m.p, H +
                           (ring == 0   ? 0
                            : ring == 1 ? 9
                                        : 15) *
                               k +
                           std::sin(roll) * 3 * k) +
               V2{std::cos(a) * rr_ * z, std::sin(a) * rr_ * z * .42f};
        float g = (ring == 0   ? .34f
                   : ring == 1 ? .46f
                               : .58f) +
                  .08f * std::sin(a - 2.3f),
              under = std::max(0.f, std::sin(a)) * hot;
        sprite(tPuff, c, (15 + 5 * std::sin(i * 3.1f)) * k * z * (1 + t * .03f),
               rgba(g + under * .9f + hot * .35f, g * .95f + under * .4f + hot * .12f, g * .9f, .74f * fade), a + t * .2f);
      }
  }
  view::blendAdd(dl, true);
  for (auto& m : mush) {
    if (!vis(m.p, 30)) continue;
    float t = m.t, k = m.k;
    V2 q = view::project(m.p);
    if (t < 2.2f) {
      float f = std::exp(-t * 2.4f);
      sprite(tGlow, q, (90 + 210 * std::min(1.f, t * 5)) * k * z, rgba(1, .72f, .38f, .85f * f));
      sprite(tGlow, q, (40 + 70 * std::min(1.f, t * 4)) * k * z, rgba(1, .97f, .9f, std::min(1.f, 1.5f * f)));
    }
    for (int i = 0; i < 2; i++) {
      float u = (t - i * .28f) / 2.4f;
      if (u > 0 && u < 1)
        sprite(tRing, q, (20 + 330 * std::pow(u, .62f)) * k * z, rgba(1, .93f, .82f, (1 - u) * (1 - u) * (i ? .35f : .7f)));
    }
    float hot = std::exp(-t * .55f);
    if (hot > .03f) sprite(tGlow, up(m.p, 118 * k * (1 - std::exp(-t * .75f))), 62 * k * z, rgba(1, .45f, .15f, .55f * hot));
  }
  view::blendAdd(dl, false);
  if (white > .01f) {
    auto d = ImGui::GetIO().DisplaySize;
    dl->AddRectFilled({0, 0}, d, rgba(1, .97f, .9f, white * .8f));
    white *= std::exp(-dt * 2.6f);
  }
}

/* ---------- missiles ---------- */
struct Trail {
  V2 w;
  float h, t, k;
};
struct Shot {
  V2 a, b, q, pq;
  float h = 0, u = 0, dur = 2, side = 0, age = 0;
  int w = 1, nat = 0, end = 0;  // end: 0 not known yet, 1 hits, 2 shot down
  float boomK = 1;
  bool started = false, chased = false, big = false;
  float delay = 0;
  vector<Trail> tr;
  float drop = 0;
};
static std::unordered_map<int, Shot> shots;
static bool coming(V2 p) {  // still in the air on screen
  for (auto& [i, s] : shots)
    if (s.big && len(s.b - p) < 1.2f) return true;
  return false;
}
struct Hunter {  // a defence missile going up to meet one
  V2 a;
  int id;
  float t;
  vector<Trail> tr;
};
static vector<Hunter> hunters;
static vector<std::pair<vector<Trail>, float>> old;  // smoke left behind when the missile is gone
static void where(const Shot& s, float u, V2& q, float& h) {
  V2 d = s.b - s.a;
  float L = std::max(.01f, len(d));
  V2 n = {-d.y / L, d.x / L};
  float e = u;
  h = 0;
  float off = 0;
  if (s.w == 4) {
    e = std::pow(u, 1.5f) * (1 - .12f * std::sin(u * 3.14159f));
    h = std::sin(std::pow(u, .8f) * 3.14159f) * std::min(14.f, L * .40f + 1.0f * u1());
  } else if (s.w == 1) {
    h = std::sin(u * 3.14159f) * std::min(5.f, L * .4f + .4f * u1());
    off = s.side * std::sin(u * 3.14159f) * .16f * L * .3f;
  } else if (s.w == 3) {
    e = u * u * (1.25f - .25f * u);
    h = std::min(1.f, u * 7) * .35f * u1() + std::sin(std::min(1.f, u * 6) * 3.14159f) * .8f * u1();
    off = std::sin(u * 7.5f + s.side * 3) * std::min(.8f, L * .05f) * std::sin(u * 3.14159f);
  } else {
    h = std::min(1.f, u * 9) * .5f * u1() * (u > .93f ? (1 - u) / .07f : 1);
    off = s.side * std::min(1.6f, L * .10f) * std::sin(u * 3.14159f) + std::sin(clockT * 3 + s.side * 20) * .04f * u1();
  }
  q = s.a + d * e + n * off;
}
static void trailDraw(const vector<Trail>& tr, float fade, float width, bool fire) {
  float z = zs();
  V2 pp, last = {-1e9f, 0};
  for (size_t i = 0; i < tr.size(); i++) {
    auto& a = tr[i];
    float al = std::max(0.f, 1 - a.t / fade) * a.k;
    if (al < .01f) {
      last.x = -1e9f;
      continue;
    }
    V2 p = at(a.w + WIND * (a.t * .35f * u1()), a.h);
    if (fire) {
      if (last.x > -1e8f && len(p - pp) < 400)
        dl->AddLine(iv(pp), iv(p), rgba(1, .5f + .4f * al, .2f + .5f * al, al), std::max(1.f, width * z * al));
    } else {
      float w = (width * .55f + a.t * 3.4f) * z;
      int n = last.x > -1e8f ? clampv(int(len(p - last) / std::max(1.5f, w * .55f)), 1, 14) : 1;
      for (int k = 1; k <= n; k++) {
        V2 q = n > 1 ? last + (p - last) * (float(k) / n) : p;
        float v = std::fmod((i * 7 + k) * .6180339f, 1.f), c = .74f + .20f * v;
        sprite(tPuff, {q.x + (v - .5f) * w * .7f, q.y + (std::fmod(v * 7, 1.f) - .5f) * w * .7f}, w * (.85f + .5f * v),
               rgba(c, c, c * 1.02f, (a.k > .5f ? .46f : .30f) * al), v * 6 + a.t * .3f);
      }
    }
    pp = last = p;
  }
}
static void shotsStep(float dt) {
  // take over every new missile the simulation has launched
  for (auto& f : G.flights) {
    if (f.kind < 10 || f.t <= 0 || shots.count(f.id)) continue;
    Shot s;
    s.a = f.from;
    s.b = f.to;
    s.big = f.kind == 15;
    s.w = std::min(4, f.kind - 10);
    s.nat = f.nat;
    s.side = std::fmod(f.id * .6180339f, 1.f) * 2 - 1;
    {  // launchers stand apart and don't all fire at once
      V2 d = s.b - s.a;
      float L = std::max(.01f, len(d)), o = std::min(L * .09f, (s.w == 1 ? .22f : .62f) * u1());
      s.a = s.a + V2{-d.y / L, d.x / L} * (s.side * o) + dir(f.id * 2.4f, o * .35f);
      s.b = s.b + dir(f.id * 2.4f, (s.w == 1 ? .30f : .20f) * u1());
      int k = 0;
      for (auto& [i, x] : shots) k += x.nat == f.nat && x.w == s.w && x.age < .05f;
      s.delay = std::min(26, k) * speedK * (s.big ? .035f : s.w == 1 ? .045f : s.w == 4 ? .17f : .11f);
    }
    s.dur = speedK * (s.w == 1 ? .75f : s.w == 2 ? 2.1f : s.w == 3 ? 1.35f : 1.25f);
    s.q = s.pq = f.from;
    shots[f.id] = s;
  }
  static std::set<int> live;
  live.clear();
  for (auto& f : G.flights)
    if (f.kind >= 10) {
      live.insert(f.id);
      auto it = shots.find(f.id);
      if (it != shots.end() && f.t < 1) it->second.dur = std::max(it->second.dur, .1f);
    }
  for (auto it = shots.begin(); it != shots.end();) {
    auto& s = it->second;
    bool lost = !live.count(it->first) && !s.end;
    if (s.delay > 0) {
      s.delay -= dt;
      ++it;
      continue;
    }
    if (!s.started) {
      s.started = true;
      float w = u1();
      if (vis(s.a, 3)) {
        add(FLASH, s.a, 0, {}, 0, .25f, s.w == 4 ? 46 : 22, 30);
        for (int i = 0; i < (s.w == 4 ? 14 : 5); i++)
          add(DUST, s.a, 0, dir(rn() * 6.28f, rr(.15f, .7f) * w * (s.w == 4 ? 1.3f : .6f)), rr(.02f, .2f) * w, rr(.9f, 2.f),
              rr(6, 11), rr(10, 18), .8f);
      }
      snd::play(s.w == 1 ? snd::ROCKETS : snd::LAUNCH, s.a, s.w == 4 ? 1.1f : s.w == 2 ? .35f : .6f);
    }
    // a slow drone waits for the simulation; everything else flies at its own pace
    float simT = 1;
    for (auto& f : G.flights)
      if (f.id == it->first) simT = f.t;
    float cap = simT >= 1 || s.end ? 1.f : std::min(.93f, simT + .35f);
    s.u = std::min(cap, s.u + dt / s.dur);
    s.age += dt;
    s.pq = s.q;
    float ph = s.h;
    where(s, s.u, s.q, s.h);
    s.drop -= dt;
    bool burn = s.w == 1 || s.w == 3 || (s.w == 4 && s.u < .55f) || (s.w == 4 && s.u > .8f);
    if (s.drop <= 0 && dt > 0)
      s.drop = s.w == 2 ? .06f : .022f, s.tr.push_back({s.q, s.h, 0,
                                                        s.w == 2 ? .28f
                                                        : burn   ? (s.w == 4 && s.u < .5f ? 1.f : .75f)
                                                                 : .16f});
    (void)ph;
    for (auto& a : s.tr) a.t += dt;
    if (s.tr.size() > 240) s.tr.erase(s.tr.begin());
    if (s.end == 2 && !s.chased && s.u > .5f) {
      s.chased = true;
      hunters.push_back({s.b + dir(rn() * 6.28f, rr(.15f, .5f) * u1()), it->first, 0, {}});
      if (rn() < .5f) hunters.push_back({s.b + dir(rn() * 6.28f, rr(.2f, .7f) * u1()), it->first, -.12f, {}});
      snd::play(snd::LAUNCH, s.b, .5f);
    }
    bool down = s.end == 2 && s.u >= .86f;
    if (down || (s.end && s.u >= 1) || (lost && s.u >= 1)) {
      if (vis(s.q, 6)) {
        if (down)
          explode(s.q, s.h, .62f + (s.w == 4) * .2f, true);
        else if (s.end && !s.big)
          explode(s.b, 0, s.boomK * rr(.85f, 1.15f));
      }
      if (s.big && !down && s.end) mushroom(s.b);
      old.push_back({std::move(s.tr), s.w == 4 ? 5.f : 3.2f});
      it = shots.erase(it);
    } else
      ++it;
  }
  for (auto& h : hunters) {
    h.t += dt;
    auto it = shots.find(h.id);
    if (h.t < 0) continue;
    if (it == shots.end()) {
      old.push_back({std::move(h.tr), 2.6f});
      h.t = 99;
      continue;
    }
    auto& s = it->second;
    float k = clampv((s.u - .5f) / .36f, 0.f, 1.f);
    V2 q;
    float hh;
    where(s, .86f, q, hh);
    k = k * k * (3 - 2 * k);
    V2 p = h.a + (q - h.a) * k;
    if (dt > 0) h.tr.push_back({p, hh * (1 - (1 - k) * (1 - k)), 0, .8f});
    for (auto& a : h.tr) a.t += dt;
  }
  hunters.erase(std::remove_if(hunters.begin(), hunters.end(), [](const Hunter& h) { return h.t > 90; }), hunters.end());
  for (auto& o : old)
    for (auto& a : o.first) a.t += dt;
  old.erase(std::remove_if(old.begin(), old.end(), [](auto& o) { return o.first.empty() || o.first.back().t > o.second; }),
            old.end());
}
static void missileBody(const Shot& s) {
  V2 q2;
  float h2;
  where(s, std::min(1.f, s.u + .012f), q2, h2);
  V2 p = at(s.q, s.h), n = at(q2, h2), d = n - p;
  float l = len(d);
  if (l < .01f) return;
  d = d * (1 / l);
  float z = zs() * (s.w == 4 ? 8.5f : s.w == 3 ? 8 : s.w == 2 ? 6 : 4.6f);
  auto P = [&](float x, float y) { return ImVec2(p.x + (d.x * x - d.y * y) * z, p.y + (d.y * x + d.x * y) * z); };
  ImU32 k = ui::sideCol(s.nat, 1), dk = IM_COL32(24, 26, 30, 255), lt = IM_COL32(228, 230, 233, 255);
  if (s.w == 2) {  // delta wing
    dl->AddTriangleFilled(P(1.15f, 0), P(-.75f, 1.0f), P(-.75f, -1.0f), dk);
    dl->AddTriangleFilled(P(.95f, 0), P(-.62f, .82f), P(-.62f, -.82f), k);
    dl->AddLine(P(1.05f, 0), P(-.9f, 0), dk, .22f * z);
    float a = clockT * 40;
    dl->AddLine(P(-.95f, std::sin(a) * .5f), P(-.95f, -std::sin(a) * .5f), IM_COL32(230, 230, 230, 150), 1);
  } else {
    float w = s.w == 1 ? .13f : .19f;
    if (s.w == 3)
      dl->AddQuadFilled(P(.15f, 0), P(-.2f, .95f), P(-.42f, .95f), P(-.2f, 0), lt),
          dl->AddQuadFilled(P(.15f, 0), P(-.2f, -.95f), P(-.42f, -.95f), P(-.2f, 0), lt);
    dl->AddQuadFilled(P(-.75f, 0), P(-1.2f, .5f), P(-1.2f, .3f), P(-1.05f, 0), k);
    dl->AddQuadFilled(P(-.75f, 0), P(-1.2f, -.5f), P(-1.2f, -.3f), P(-1.05f, 0), k);
    dl->AddQuadFilled(P(.75f, w), P(.75f, -w), P(-1.1f, -w), P(-1.1f, w), lt);
    dl->AddTriangleFilled(P(1.35f, 0), P(.75f, w), P(.75f, -w), k);
    dl->AddQuadFilled(P(-.2f, w), P(-.2f, -w), P(-.38f, -w), P(-.38f, w), k);
  }
}

/* ---------- aircraft ---------- */
struct Craft {
  V2 q, b, home;
  float ang = 0, bank = 0, age = 0, drop = 0, delay = 0, fade = 0, after = 0, turn = 1, size = 1, loss = -1;
  int kind = 0, nat = 0, n = 3;
  bool ran = false, over = false;
  vector<Trail> tr;
};
static std::unordered_map<int, Craft> crafts;
struct Fall {
  V2 q, v;
  float h, t, ang;
};
static vector<Fall> falls;
struct Bomb {
  V2 a, b;
  float t, h, k;
};
static vector<Bomb> bombs;
static float planeR(int k) { return k == 3 ? 16.f : k == 2 ? 9.5f : 9.5f; }
static V2 slot(const Craft& c, int i) {  // places in the formation
  float s = 1.45f * planeR(c.kind) * zs() / ui::cam.z;
  V2 o = i == 0 ? V2{0, 0} : i == 1 ? V2{-s * .9f, s * .8f} : i == 2 ? V2{-s * .9f, -s * .8f} : V2{-s * 1.8f, 0};
  float a = std::cos(c.ang), b = std::sin(c.ang);
  return {o.x * a - o.y * b, o.x * b + o.y * a};
}
static void bombRun(Craft& c);
static void craftsStep(float dt) {
  for (auto& f : G.flights) {
    if (f.kind >= 10 || f.back || crafts.count(f.id) || crafts.size() > 60 || !vis(f.to, 10) || ui::cam.z < 1.6f) continue;
    Craft c;
    c.b = f.to;
    c.home = f.from;
    V2 d = f.to - f.from;
    float L = std::max(.01f, len(d)), run = std::min(L, 15 * u1());
    c.q = f.to - d * (run / L);
    c.ang = std::atan2(d.y, d.x);
    c.kind = f.kind;
    c.nat = f.nat;
    c.n = f.kind == 3 ? 3 : f.manual ? 4 : f.kind == 2 ? 2 : 3;
    c.turn = f.id & 1 ? 1.f : -1.f;
    int k = 0;
    for (auto& [i, x] : crafts) k += len(x.b - c.b) < 4 * u1() && !x.over;
    c.delay = std::min(8, k) * .5f * speedK / 1.9f;
    float gap = 3.4f * planeR(c.kind) * zs() / ui::cam.z * ((k + 1) / 2) * (k & 1 ? 1 : -1);  // each flight keeps its own lane
    V2 side = V2{-d.y / L, d.x / L} * gap;
    c.q = c.q + side;
    c.b = c.b + side * .35f;
    c.ang = std::atan2(c.b.y - c.q.y, c.b.x - c.q.x);
    crafts[f.id] = c;
  }
  float quick = 1.9f / speedK;
  for (auto it = crafts.begin(); it != crafts.end();) {
    auto& c = it->second;
    if (c.delay > 0) {
      c.delay -= dt;
      ++it;
      continue;
    }
    if (c.age == 0 && dt > 0 && c.kind != 2) snd::play(snd::JETPASS, c.b, .7f);
    c.age += dt;
    float sp = (c.kind == 2 ? 4.2f : c.kind == 3 ? 5.2f : 7.5f) * u1() * quick;
    V2 to = c.b - c.q;
    float along_ = to.x * std::cos(c.ang) + to.y * std::sin(c.ang), t = 0;
    if (!c.over) {
      if (along_ < .9f * u1() && !c.ran) c.ran = true, bombRun(c);
      if (along_ < -.8f * u1()) c.over = true;
    } else {
      c.after += dt;
      V2 h = c.home - c.q;
      float want = std::atan2(h.y, h.x), df = std::remainder(want - c.ang, 6.28318f);
      if (std::fabs(df) > 2.2f) df = c.turn * std::fabs(df);  // break hard to one side, then head home
      t = clampv(df * 2.f, -1.f, 1.f) * std::min(1.f, c.after * 3);
      c.ang += t * dt * (c.kind == 3 ? .95f : 1.7f) * quick;
    }
    c.bank += (t - c.bank) * std::min(1.f, dt * 5 * quick);
    c.q = c.q + dir(c.ang, sp * dt);
    c.fade = std::min(1.f, c.age * 2.5f) * clampv((4.2f / quick - c.after) * 1.5f, 0.f, 1.f);
    c.drop -= dt;
    if (c.drop <= 0 && dt > 0 && c.kind != 2) c.drop = .035f, c.tr.push_back({c.q, 1.f * u1(), 0, c.fade});
    if (c.tr.size() > 80) c.tr.erase(c.tr.begin());
    for (auto& a : c.tr) a.t += dt;
    if (c.after > 4.2f / quick || c.age > 14)
      it = crafts.erase(it);
    else
      ++it;
  }
  for (auto& b : bombs) {
    b.t += dt;
    if (b.t >= .55f) {
      if (vis(b.b, 4)) explode(b.b, 0, b.k);
    }
  }
  bombs.erase(std::remove_if(bombs.begin(), bombs.end(), [](const Bomb& b) { return b.t >= .55f; }), bombs.end());
  for (auto& f : falls) {
    f.t += dt;
    f.ang += dt * 7;
    f.q = f.q + f.v * dt;
    f.h -= dt * .75f * u1() * (.4f + f.t);
    if (dt > 0 && rn() < .8f) add(SMOKE, f.q, f.h, {}, .05f, rr(1.2f, 2.2f), 4, 9, .12f), add(FIRE, f.q, f.h, {}, 0, .25f, 5, 6);
    if (f.h <= 0) explode(f.q, 0, .6f), f.t = 99;
  }
  falls.erase(std::remove_if(falls.begin(), falls.end(), [](const Fall& f) { return f.t > 20; }), falls.end());
}
static void craftBody(const Craft& c, int i, bool shadow) {
  V2 w = c.q + slot(c, i);
  float h = (c.kind == 2 ? .55f : c.kind == 3 ? 1.5f : 1.1f) * u1();
  V2 p = at(shadow ? w + V2{.16f * u1(), .24f * u1()} * (h / u1()) : w, shadow ? 0 : h);
  float z = zs() * planeR(c.kind), a = std::cos(c.ang), b = std::sin(c.ang), rl = 1 - .45f * std::fabs(c.bank);
  ImU32 k = shadow ? IM_COL32(0, 0, 0, 70) : ui::sideCol(c.nat, 1), dk = shadow ? k : IM_COL32(22, 25, 30, 255),
        md = shadow ? k : IM_COL32(120, 128, 138, 255);
  auto thin = [&](ImU32 q) { return (q & 0x00ffffffu) | ImU32((q >> 24) * c.fade) << 24; };
  k = thin(k), dk = thin(dk), md = thin(md);
  auto P = [&](float x, float y) { return ImVec2(p.x + (a * x - b * y * rl) * z, p.y + (b * x + a * y * rl) * z); };
  auto both = [&](std::initializer_list<ImVec2> v, ImU32 q) {
    for (int s : {1, -1}) {
      ImVec2 o[8];
      int n = 0;
      for (auto& e : v) o[n++] = P(e.x, e.y * s);
      if (s < 0) std::reverse(o, o + n);
      dl->AddConvexPolyFilled(o, n, q);
    }
  };
  if (c.kind == 3) {  // big swept bomber
    both({{.42f, .05f}, {-.28f, 1.12f}, {-.46f, 1.12f}, {-.16f, .05f}}, md);
    both({{-.72f, .03f}, {-.98f, .40f}, {-1.08f, .40f}, {-.95f, .03f}}, md);
    if (!shadow)
      for (float y : {.38f, .68f, -.38f, -.68f})
        dl->AddLine(P(.12f - std::fabs(y) * .35f, y), P(-.12f - std::fabs(y) * .35f, y), dk, .09f * z);
    dl->AddQuadFilled(P(1.0f, .06f), P(1.0f, -.06f), P(-1.05f, -.05f), P(-1.05f, .05f), k);
    dl->AddTriangleFilled(P(1.16f, 0), P(1.0f, .06f), P(1.0f, -.06f), k);
  } else if (c.kind == 2) {
    dl->AddQuadFilled(P(.62f, .16f), P(.62f, -.16f), P(-.25f, -.13f), P(-.25f, .13f), k);
    dl->AddTriangleFilled(P(.85f, 0), P(.62f, .16f), P(.62f, -.16f), md);
    dl->AddLine(P(-.2f, 0), P(-1.15f, 0), k, .13f * z);
    dl->AddLine(P(-1.15f, .2f), P(-1.15f, -.2f), md, .08f * z);
    if (!shadow) {
      dl->AddCircleFilled(P(.15f, 0), 1.0f * z, IM_COL32(210, 220, 230, 22), 24);
      for (int j = 0; j < 2; j++) {
        float t = clockT * 26 + j * 1.5708f + i;
        ImVec2 m = P(.15f, 0);
        dl->AddLine({m.x + std::cos(t) * z, m.y + std::sin(t) * z}, {m.x - std::cos(t) * z, m.y - std::sin(t) * z},
                    IM_COL32(20, 22, 26, 210), .07f * z);
      }
    }
  } else {  // fast jet
    both({{.30f, .07f}, {-.45f, .74f}, {-.66f, .74f}, {-.52f, .07f}}, k);
    both({{-.62f, .05f}, {-.92f, .36f}, {-1.05f, .36f}, {-.98f, .05f}}, k);
    dl->AddQuadFilled(P(.62f, .09f), P(.62f, -.09f), P(-.95f, -.10f), P(-.95f, .10f), md);
    dl->AddTriangleFilled(P(1.18f, 0), P(.62f, .09f), P(.62f, -.09f), md);
    if (!shadow) dl->AddLine(P(.66f, 0), P(.34f, 0), dk, .10f * z);
  }
}

/* ---------- what the simulation reports ---------- */
static void take(Boom& b) {
  bool see = vis(b.p, 6) && ui::cam.z > 1.6f;
  switch (b.kind) {
    case 6:
      if (auto it = shots.find(b.id); b.id && it != shots.end())
        it->second.end = 1;
      else
        mushroom(b.p);
      break;
    case 2:
    case 0:
      if (auto it = shots.find(b.id); b.id && it != shots.end()) {
        it->second.end = b.kind == 2 ? 2 : 1;
        it->second.boomK = it->second.w == 4 ? 1.6f : it->second.w == 3 ? 1.1f : it->second.w == 2 ? .75f : .5f;
      } else if (see && !b.id)
        explode(b.p, b.kind == 2 ? .6f * u1() : 0, .9f, b.kind == 2);
      break;
    case 1:
      if (see) small(b.p, .8f);
      break;
    case 4: {
      auto it = crafts.find(b.id);
      if (it != crafts.end())
        it->second.size = b.t;
      else if (see)
        explode(b.p, 0, .6f);
      break;
    }
    case 5: {
      auto it = crafts.find(b.id);
      if (it != crafts.end()) it->second.loss = b.t;
      break;
    }
  }
}
static void bombRun(Craft& c) {  // bombs walk across the target, and the guns below answer
  float a = c.ang;
  int k = c.kind, n = k == 3 ? 10 : k == 2 ? 3 : c.size > 1.5f ? 5 : 3;
  float s = (k == 3 ? .24f : .17f) * u1();
  for (int i = 0; i < n; i++) {
    V2 q = c.b + dir(a, (i - (n - 1) * .5f) * s) + dir(rn() * 6.28f, rn() * .13f * u1());
    bombs.push_back({q - dir(a, .7f * u1()), q, -.085f * i, 1.1f * u1(), (k == 3 ? .74f : .58f) * rr(.8f, 1.2f)});
  }
  if (c.loss >= 0) {
    for (int i = 0; i < 10; i++)
      later.push_back({rn() * 1.1f, c.b + dir(rn() * 6.28f, rr(.2f, 1.5f) * u1()), rr(.8f, 1.6f) * u1(), .3f, 5});
    for (int i = 0; i < 6 && k != 3; i++)
      add(FLARE, c.q, 1.f * u1(), dir(a + (i & 1 ? 1.3f : -1.3f) + rr(-.3f, .3f), rr(.3f, .8f) * u1()), rr(-.2f, .1f) * u1(),
          rr(.7f, 1.4f), 5, -2);
    if (c.loss > .8f)
      falls.push_back({c.q + dir(a, .3f * u1()), dir(a + rr(-.4f, .4f), 2.4f * u1()), 1.1f * u1(), 0, rn() * 6}),
          c.n = std::max(1, c.n - 1);
  }
}
static vector<Boom> pings;
static void particles(float dt) {
  for (auto& l : later) {
    l.t -= dt;
    if (l.t <= 0) {
      add(FLASH, l.p, l.h, {}, 0, .12f, 20, 10);
      for (int i = 0; i < 4; i++) add(SMOKE, l.p, l.h, dir(rn() * 6.28f, .12f * u1()), 0, rr(1.f, 1.9f), rr(4, 7), 7, .16f);
      if (rn() < .4f) snd::play(snd::FLAK, l.p, .35f);
    }
  }
  later.erase(std::remove_if(later.begin(), later.end(), [](const Later& l) { return l.t <= 0; }), later.end());
  for (auto& e : em) {
    e.t += dt;
    e.next -= dt;
    float left = 1 - e.t / e.life;
    if (dt > 0 && e.next <= 0 && left > 0) {
      e.next = .07f;
      float w = u1();
      add(SMOKE, e.p + dir(rn() * 6.28f, .07f * w), 0, WIND * w * rr(2.f, 4.f), rr(1.1f, 1.7f) * w, rr(1.8f, 3.2f),
          rr(3.5f, 6) * (.5f + .6f * e.k), rr(6, 10) * (.6f + .5f * e.k), rr(.05f, .20f));
      if (rn() < left) add(FIRE, e.p + dir(rn() * 6.28f, .08f * w), 0, {}, rr(.1f, .35f) * w, rr(.25f, .5f), rr(5, 9) * e.k, 5);
    }
  }
  em.erase(std::remove_if(em.begin(), em.end(), [](const Emit& e) { return e.t > e.life; }), em.end());
  for (auto& p : ps) {
    p.t += dt;
    p.w = p.w + p.v * dt;
    p.h += p.vh * dt;
    float drag = p.k == SMOKE ? .5f : p.k == DUST ? 2.2f : p.k == FIRE ? 2.4f : p.k == FLARE ? 1.2f : .4f;
    float q = std::max(0.f, 1 - drag * dt);
    p.v = p.v * q;
    if (p.k == SPARK || p.k == SPLASH) p.vh -= 3.2f * u1() * dt;
    if (p.h < 0) p.h = 0, p.vh = 0;
  }
  ps.erase(std::remove_if(ps.begin(), ps.end(), [](const Pt& p) { return p.t >= p.life; }), ps.end());
}
static void drawPts(bool fire) {
  float z = zs();
  for (auto& p : ps) {
    bool hot = p.k == FIRE || p.k == SPARK || p.k == FLASH || p.k == FLARE;
    if (hot != fire || !vis(p.w, 5)) continue;
    float u = p.t / p.life, r = std::max(.5f, p.r + p.grow * p.t) * z;
    V2 s = at(p.w, p.h);
    switch (p.k) {
      case SMOKE: {
        float a = std::min(1.f, u * 6) * (1 - u) * .55f, c = p.tone + u * .30f;
        sprite(tPuff, s, r, rgba(c, c, c * 1.03f, a), p.ang + p.t * .25f);
        break;
      }
      case DUST: {
        float a = (1 - u) * (1 - u) * .55f, c = p.tone;
        sprite(tPuff, s, r, c > 0 ? rgba(c, c, c, a) : rgba(.52f, .46f, .38f, a), p.ang);
        break;
      }
      case SPLASH:
        sprite(tPuff, s, r, rgba(.86f, .93f, .97f, (1 - u) * .8f), p.ang);
        break;
      case RING:
        sprite(tRing, s, r, rgba(1, .97f, .9f, (1 - u) * (1 - u) * .7f));
        break;
      case FIRE: {
        float a = (1 - u) * .9f;
        sprite(tPuff, s, r, rgba(1, .62f - .45f * u, .22f - .2f * u, a * .75f), p.ang);
        sprite(tGlow, s, r * .55f, rgba(1, .75f - .4f * u, .35f - .33f * u, a * .5f));
        break;
      }
      case FLASH:
        sprite(tGlow, s, r * (1 + u), rgba(1, .74f, .42f, (1 - u) * .7f));
        sprite(tGlow, s, r * .45f, rgba(1, 1, .95f, 1 - u));
        break;
      case FLARE:
        sprite(tGlow, s, 9 * z, rgba(1, .6f, .3f, .8f * (1 - u)));
        sprite(tGlow, s, 3.5f * z, rgba(1, 1, .85f, 1 - u));
        break;
      case SPARK: {
        V2 q = at(p.w - p.v * .06f, std::max(0.f, p.h - p.vh * .06f));
        dl->AddLine(iv(q), iv(s), rgba(1, .8f - .4f * u, .4f - .3f * u, 1 - u), 1.5f * z);
        break;
      }
    }
  }
}
static void burning() {  // towns that have been hit keep smoking
  if (ui::cam.z < 5) return;
  int n = 0;
  float w = u1(), z = zs();
  for (int t = 0; t < W.NT && n < 40; t++) {
    float h = G.ts[t].hit;
    if (h < .22f || !vis(W.node[t], 2) || (h > 2.5f && coming(W.node[t]))) continue;
    n++;
    int k = h > 1 ? 3 : h > .5f ? 2 : 1;
    for (int j = 0; j < k; j++) {
      V2 o = W.node[t] + dir(t * 1.7f + j * 2.2f, .17f * w * (j + .4f));
      for (int i = 0; i < 9; i++) {
        float u = std::fmod(clockT * .16f + i / 9.f + j * .37f + t * .13f, 1.f);
        V2 s = at(o + WIND * (u * u * 5.5f * w), u * 3.4f * w);
        float c = .10f + u * .28f;
        sprite(tPuff, s, (3.5f + 15 * u) * z, rgba(c, c, c, .46f * std::min(1.f, u * 8) * (1 - u) * std::min(1.f, h * 1.6f)),
               i * 2.1f + u);
      }
    }
  }
}
void reset() {
  ps.clear(), em.clear(), later.clear(), shots.clear(), hunters.clear(), old.clear(), crafts.clear(), falls.clear(),
      bombs.clear(), pings.clear();
  shake = 0;
  mush.clear(), white = 0;
}
void draw(ImDrawList* d, float real, const std::array<float, 4>& b) {
  if (!tGlow) tGlow = view::spriteTexture(0), tPuff = view::spriteTexture(1), tRing = view::spriteTexture(2);
  dl = d;
  B = b;
  static const float sk[] = {1.9f, 2.6f, 2.0f, 1.5f, .95f, .55f};
  speedK = sk[clampv(ui::speed, 0, 5)];
  float dt = ui::paused && !ui::replaying ? 0 : std::min(real, .1f);
  clockT += dt;
  if (clockT > 5000) clockT = 0;
  shake = std::max(0.f, shake - real * 1.9f);
  shotsStep(0);  // new launches first, so a hit reported in the same breath still has a missile to belong to
  for (auto& x : G.booms) {
    if (x.kind == 3)
      pings.push_back(x);
    else
      take(x);
  }
  G.booms.clear();
  shotsStep(dt);
  craftsStep(dt);
  particles(dt);
  scarsDraw();
  if (ui::cam.z < 1.6f)  // from high up you only see the arcs
    for (auto& [id, s] : shots)
      if (s.big && s.delay <= 0 && s.tr.size() > 1) {
        for (size_t i = 1; i < s.tr.size(); i++)
          dl->AddLine(iv(at(s.tr[i - 1].w, s.tr[i - 1].h)), iv(at(s.tr[i].w, s.tr[i].h)),
                      rgba(1, .9f, .75f, .55f * i / s.tr.size()), 1.4f * ui::S);
        dl->AddCircleFilled(iv(at(s.q, s.h)), 2.2f * ui::S, IM_COL32(255, 240, 210, 255));
      }
  if (ui::cam.z < 1.2f) {
    mushDraw(dt);
    return;
  }
  burning();
  // where hostile missiles are heading
  vector<V2> ringed;
  for (auto& [id, s] : shots) {
    if (G.player < 0 || s.w == 1 || s.delay > 0 || !vis(s.b, 2)) continue;
    bool mine = s.nat == G.player || friendly(s.nat, G.player);
    bool dup = false;  // one ring for a whole salvo
    for (auto& q : ringed) dup |= len(q - s.b) < .7f * u1();
    if (dup) continue;
    ringed.push_back(s.b);
    V2 p = view::project(s.b);
    float k = 1 - s.u, r = (9 + 26 * k) * zs();
    ImU32 c = mine ? IM_COL32(150, 220, 255, int(150 * (.4f + .6f * s.u))) : IM_COL32(255, 90, 70, int(210 * (.4f + .6f * s.u)));
    for (int i = 0; i < 4; i++) {
      float a = i * 1.5708f + s.u * 2.4f;
      dl->PathArcTo(iv(p), r, a, a + .9f, 10);
      dl->PathStroke(c, 0, 1.6f * ui::S);
    }
  }
  for (auto& [id, c] : crafts)
    if (vis(c.q, 6) && ui::cam.z > 2.2f && c.delay <= 0)
      for (int i = 0; i < c.n; i++) craftBody(c, i, true);
  for (auto& [id, s] : shots)
    if (s.delay <= 0 && s.h > .3f * u1()) sprite(tGlow, view::project(s.q), 9 * zs(), IM_COL32(0, 0, 0, 130));
  for (auto& o : old) trailDraw(o.first, o.second, 2.6f, false);
  for (auto& [id, s] : shots) trailDraw(s.tr, s.w == 4 ? 5 : 3.2f, s.w == 4 ? 4.2f : s.w == 2 ? 1.1f : 2.6f, false);
  for (auto& h : hunters) trailDraw(h.tr, 2.6f, 2, false);
  for (auto& [id, c] : crafts)
    if (c.kind != 2 && c.tr.size() > 2 && ui::cam.z > 2.2f)
      for (int i = 0; i < c.n; i++) {
        V2 o = slot(c, i), pp;
        for (size_t j = 0; j < c.tr.size(); j++) {
          V2 p = at(c.tr[j].w + o, c.tr[j].h);
          float a = std::max(0.f, 1 - c.tr[j].t / 1.9f) * c.tr[j].k;
          if (j && a > 0) dl->AddLine(iv(pp), iv(p), rgba(1, 1, 1, .26f * a), (1.1f + c.tr[j].t * 2.4f) * zs());
          pp = p;
        }
      }
  drawPts(false);
  view::blendAdd(dl, true);
  for (auto& [id, s] : shots) {
    if (s.delay > 0 || !vis(s.q, 12)) continue;
    V2 p = at(s.q, s.h);
    float z = zs();
    bool re = s.w == 4 && s.u > .74f;
    if (s.w != 2) trailDraw(s.tr, re ? .55f : .28f, s.w == 4 ? 4.5f : 3, true);
    if (s.w == 2) continue;
    float fl = .8f + .2f * std::sin(clockT * 55 + id);
    float g = s.w == 4 ? (s.u < .5f ? 34 : re ? 40 : 7) : s.w == 3 ? 17 : 13;
    sprite(tGlow, p, g * z * fl, re ? rgba(1, .55f, .28f, .9f) : rgba(1, .68f, .32f, .75f));
    sprite(tGlow, p, g * .4f * z, rgba(1, .97f, .85f, 1));
    if (s.w == 4 && s.u < .16f) {  // the launch pad lights up
      V2 q = view::project(s.a);
      sprite(tGlow, q, 70 * z * (1 - s.u / .16f), rgba(1, .6f, .25f, .5f * (1 - s.u / .16f)));
    }
  }
  for (auto& h : hunters)
    if (h.tr.size()) {
      V2 p = at(h.tr.back().w, h.tr.back().h);
      trailDraw(h.tr, .25f, 2.4f, true);
      sprite(tGlow, p, 12 * zs(), rgba(.75f, .9f, 1, .95f));
    }
  for (auto& [id, c] : crafts)
    if (c.kind != 2 && c.delay <= 0 && vis(c.q, 5) && ui::cam.z > 4)
      for (int i = 0; i < c.n; i++) {
        V2 p = at(c.q + slot(c, i), (c.kind == 3 ? 1.5f : 1.1f) * u1());
        float z = zs() * planeR(c.kind), a = std::cos(c.ang), s = std::sin(c.ang);
        if (c.kind != 3)
          sprite(tGlow, {p.x - a * z * 1.05f, p.y - s * z * 1.05f}, 4.5f * zs() * (.85f + .3f * rn()),
                 rgba(1, .6f, .3f, .9f * c.fade));
      }
  drawPts(true);
  view::blendAdd(dl, false);
  for (auto& [id, s] : shots)
    if (s.delay <= 0 && vis(s.q, 12) && ui::cam.z > 1.6f) missileBody(s);
  for (auto& b2 : bombs)
    if (b2.t > 0 && vis(b2.b, 3)) {
      float u = b2.t / .55f;
      V2 p = at(b2.a + (b2.b - b2.a) * u, b2.h * (1 - u * u)),
         q = at(b2.a + (b2.b - b2.a) * std::max(0.f, u - .06f), b2.h * (1 - std::max(0.f, u - .06f) * std::max(0.f, u - .06f)));
      dl->AddLine(iv(q), iv(p), IM_COL32(18, 20, 22, 255), 2.4f * zs());
    }
  for (auto& [id, c] : crafts)
    if (vis(c.q, 6) && ui::cam.z > 1.6f && c.delay <= 0)
      for (int i = 0; i < c.n; i++) craftBody(c, i, false);
  mushDraw(dt);
  // the little ring that answers a click
  for (auto& p : pings) {
    p.t -= real * 1.4f;
    if (p.t <= 0) continue;
    float k = 1 - p.t / .5f;
    dl->AddCircle(iv(view::project(p.p)), (4 + 13 * k) * ui::S, IM_COL32(255, 230, 150, int(230 * (1 - k))), 0, 2 * ui::S);
  }
  pings.erase(std::remove_if(pings.begin(), pings.end(), [](const Boom& x) { return x.t <= 0; }), pings.end());
}
}  // namespace fx
