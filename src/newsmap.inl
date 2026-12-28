// The map as a news video would show it: names, round flags, arcs between enemies and a target on the story. Part of
// mapui.cpp.
V2 newsAt = {-1e9f, 0};
string newsLine;
std::map<int, float> cast;
float castTime = 0;
struct CastBeam {
  int a, b;
  float t0, t1;
  bool blue;
};
struct CastShip {
  V2 a, b;
  float t0, t1;
};
static vector<CastBeam> castBeams;
static vector<CastShip> castShips;
void castOn(int n, float t) {
  if (n >= 0) cast[n] = t;
}
void castOff(int n) { cast.erase(n); }
void castBeam(int a, int b, float t0, float t1, bool blue) { castBeams.push_back({a, b, t0, t1, blue}); }
void castShip(V2 a, V2 b, float t0, float t1) { castShips.push_back({a, b, t0, t1}); }
static float popIn(int n) {  // a little overshoot as an emblem lands
  auto it = cast.find(n);
  if (it == cast.end()) return 1;
  float u = clampv((castTime - it->second) / .42f, 0.f, 1.f) - 1;
  return std::max(.02f, 1 + 2.5f * u * u * u + 1.5f * u * u);
}
static const ImU32 YEL = IM_COL32(255, 235, 40, 255), INK = IM_COL32(14, 14, 14, 255);
static ImU32 fade(ImU32 c, float a) { return (c & 0xffffff) | ImU32((c >> 24) * a) << 24; }
void roundFlag(ImDrawList* d, ImVec2 c, float r, const Nation& N) {
  d->AddCircleFilled({c.x, c.y + r * .12f}, r + 2.2f * S, IM_COL32(0, 0, 0, 130), 28);
  if (N.flag >= 0) {
    int x = N.flag % 16, y = N.flag / 16;
    float U = 1 / 16.f, V = 45.f / flagH, cut = .16f;  // the middle of the flag
    d->AddImageRounded((ImTextureID)(intptr_t)flagTex, {c.x - r, c.y - r}, {c.x + r, c.y + r}, {(x + cut) * U, y * V + .001f},
                       {(x + 1 - cut) * U, (y + 1) * V - .001f}, IM_COL32_WHITE, r);
    d->AddCircle(c, r, IM_COL32(0, 0, 0, 150), 28, 1.2f * S);
  } else {
    float w = r * 1.7f;
    drawFlag(d, {c.x - w / 2, c.y - w * .34f}, w, N);
  }
}
static void dashes(ImVec2 a, ImVec2 b, float bow, ImU32 c, float th, float t) {  // a dashed arc that runs from a to b
  float dx = b.x - a.x, dy = b.y - a.y, L = std::hypot(dx, dy);
  if (L < 26 * S || L > 9000) return;
  ImVec2 m = {(a.x + b.x) / 2 + dy / L * L * bow * (dx < 0 ? -1.f : 1.f), (a.y + b.y) / 2 - std::fabs(dx) * bow};
  auto at = [&](float u) {
    float v = 1 - u;
    return ImVec2(v * v * a.x + 2 * u * v * m.x + u * u * b.x, v * v * a.y + 2 * u * v * m.y + u * u * b.y);
  };
  float st = 13 * S / L, on = st * .62f, u = std::fmod(t * 16 * S / L, st) - st;
  for (; u < 1; u += st) {
    float x = std::max(0.f, u), y = std::min(1.f, u + on);
    if (y > x) dl->AddLine(at(x), at(y), c, th);
  }
}
static const ImU32 STATUS[5] = {IM_COL32(150, 150, 150, 255), IM_COL32(240, 34, 34, 255), IM_COL32(250, 208, 26, 255),
                                IM_COL32(238, 128, 34, 255), IM_COL32(52, 200, 92, 255)};
static void silver(ImVec2 c, float r, int cell) {  // a coat of arms
  const int C = 15, R = 12;
  float U = 1.f / C, V = 1.f / R, x = cell % C * U, y = cell / C * V;
  auto t = (ImTextureID)(intptr_t)emblemTex;
  auto put = [&](float o, float k, ImU32 col) {
    dl->AddImage(t, {c.x - r * k + o, c.y - r * k + o * 1.4f}, {c.x + r * k + o, c.y + r * k + o * 1.4f}, {x + .0008f, y + .001f},
                 {x + U - .0008f, y + V - .001f}, col);
  };
  put(0, 1.05f, IM_COL32(0, 0, 0, 105));
  put(1.6f * S, 1, IM_COL32(0, 0, 0, 190));
  put(0, 1, IM_COL32(255, 255, 255, 242));
}
static void curved(ImVec2 c, float r, float sz, ImU32 col, const string& s) {  // words along the bottom of a circle
  float sp = sz * .16f, w = 0;
  vector<std::pair<string, float>> g;
  for (size_t i = 0; i < s.size();) {
    size_t n = 1;
    while (i + n < s.size() && (s[i + n] & 0xC0) == 0x80) n++;
    string q = s.substr(i, n);
    if (n == 1 && q[0] >= 'a' && q[0] <= 'z') q[0] -= 32;
    float a = fNewsB->CalcTextSizeA(sz, 1e9f, 0, q.c_str()).x;
    g.push_back({q, a}), w += a + sp, i += n;
  }
  float at = -(w - sp) / 2;
  for (auto& [q, a] : g) {
    float th = -(at + a / 2) / r, cs = std::cos(th), sn = std::sin(th);  // 0 is straight down
    ImVec2 o = {c.x - std::sin(th) * r, c.y + std::cos(th) * r};
    int v0 = dl->VtxBuffer.Size;
    dl->AddText(fNewsB, sz, {o.x - a / 2, o.y - sz * .72f}, col, q.c_str());
    for (int v = v0; v < dl->VtxBuffer.Size; v++) {
      auto& p = dl->VtxBuffer[v].pos;
      float x = p.x - o.x, y = p.y - o.y;
      p = {o.x + x * cs - y * sn, o.y + x * sn + y * cs};
    }
    at += a + sp;
  }
}
static void beam(ImVec2 a, ImVec2 b, float t, float from = 0, float to = 1, bool blue = false, float al = 1) {  // one state fighting another
  float dx = b.x - a.x, dy = b.y - a.y, L = std::hypot(dx, dy);
  if (L < 20 * S || L > 9000 || to - from < .004f) return;
  ImVec2 v[41];
  float bow = .10f;
  ImVec2 m = {(a.x + b.x) / 2, (a.y + b.y) / 2 - std::fabs(dx) * bow};
  auto at = [&](float u) {
    float w = 1 - u;
    return ImVec2(w * w * a.x + 2 * u * w * m.x + u * u * b.x, w * w * a.y + 2 * u * w * m.y + u * u * b.y);
  };
  auto col = [&](int k) { return blue ? IM_COL32(40, 190, 235, int(k * al)) : IM_COL32(255, 20, 40, int(k * al)); };
  for (int i = 0; i <= 40; i++) v[i] = at(from + (to - from) * i / 40.f);
  dl->AddPolyline(v, 41, col(30), 0, 13 * S);
  dl->AddPolyline(v, 41, col(60), 0, 7 * S);
  dl->AddPolyline(v, 41, blue ? IM_COL32(110, 226, 255, int(240 * al)) : IM_COL32(225, 22, 42, int(235 * al)), 0, 2.4f * S);
  float u = std::fmod(t * .42f, 1.35f);
  if (to < 1 && from <= 0) u = to;  // still being drawn: the spark leads
  if (u <= 1 && u >= from && u <= to && al > .5f) {
    ImVec2 q = at(u);
    dl->AddImage((ImTextureID)(intptr_t)glowTex, {q.x - 15 * S, q.y - 15 * S}, {q.x + 15 * S, q.y + 15 * S}, {0, 0}, {1, 1},
                 blue ? IM_COL32(130, 225, 255, 235) : IM_COL32(255, 120, 110, 235));
    dl->AddCircleFilled(q, 2.6f * S, IM_COL32(255, 245, 240, 255), 14);
  }
}
static void hotSpots() {
  float t = (float)ImGui::GetTime();
  vector<V2> seen;
  for (auto& b : G.battles) {
    if (!vis(b.p) || seen.size() > 90) continue;
    V2 s = view::project(b.p);
    bool near = false;
    for (auto& q : seen) near |= len(q - s) < 20 * S;
    if (near) continue;
    seen.push_back(s);
    float r = (24 + 3 * std::sin(t * 3 + s.x)) * S;
    dl->AddImage((ImTextureID)(intptr_t)glowTex, {s.x - r, s.y - r}, {s.x + r, s.y + r}, {0, 0}, {1, 1}, IM_COL32(255, 30, 20, 215));
    dl->AddCircleFilled({s.x, s.y}, 3.4f * S, IM_COL32(255, 62, 48, 255), 16);
  }
}
static void shipBadge(V2 s) {
  ImVec2 v[6], o[6];
  float r = 11.5f * S;
  for (int i = 0; i < 6; i++) {
    float a = i * 1.0472f + .5236f;
    v[i] = {s.x + std::cos(a) * r, s.y + std::sin(a) * r};
    o[i] = {s.x + std::cos(a) * (r + 1.8f * S), s.y + std::sin(a) * (r + 1.8f * S)};
  }
  dl->AddConvexPolyFilled(o, 6, IM_COL32(6, 16, 30, 200));
  dl->AddConvexPolyFilled(v, 6, IM_COL32(22, 84, 152, 255));
  auto P = [&](float x, float y) { return ImVec2(s.x + x * S, s.y + y * S); };
  ImVec2 hull[4] = {P(-7.5f, 1), P(8, .4f), P(5.4f, 4), P(-6, 4)}, top[4] = {P(-3.4f, 1), P(-2.4f, -2), P(2, -2), P(3.2f, 1)};
  ImU32 w = IM_COL32(240, 246, 252, 255);
  dl->AddConvexPolyFilled(hull, 4, w);
  dl->AddConvexPolyFilled(top, 4, w);
  dl->AddRectFilled(P(-.8f, -5), P(.6f, -2), w);
}
static void warships() {  // fleets as blue hexagons
  if (cam.z > 9) return;  // close up the real counters take over
  vector<V2> seen;
  for (auto& f : G.fleets) {
    int st = newsState(f.nat);
    if ((st != 1 && st != 2 && f.nat != G.player) || !vis(f.p) || seen.size() > 70) continue;
    V2 s = view::project(f.p);
    bool near = false;
    for (auto& q : seen) near |= len(q - s) < 27 * S;
    if (near) continue;
    seen.push_back(s);
    shipBadge(s);
  }
}
V2 nationMid(int n) {
  for (auto& l : nl)
    if (l.n == n) return l.p;
  return W.node[G.nat[n].cap];
}
static void newsLabels() {
  static vector<ImVec4> used;
  used.clear();
  auto clear = [&](ImVec4 r) {
    for (auto& q : used)
      if (r.x < q.z && r.z > q.x && r.y < q.w && r.w > q.y) return false;
    used.push_back(r);
    return true;
  };
  float now = (float)ImGui::GetTime();
  V2 aim = newsMap && newsAt.x > -1e8f ? view::project(newsAt) : V2{-1e6f, -1e6f};
  static std::unordered_map<int, ImVec2> aside;  // how far each emblem has stepped from its country's middle
  auto end = [&](int n) {
    V2 p = view::project(nationMid(n));
    auto it = aside.find(n);
    return it == aside.end() ? iv(p) : ImVec2(p.x + it->second.x, p.y + it->second.y);
  };
  auto shown = [&](int n) { return newsMap && (newsState(n) || n == newsFocus); };
  if (newsMap) {
    if (cast.empty() && castBeams.empty()) hotSpots();
    auto arc = [&](int a, int b) {
      if (a < 0 || b < 0 || !G.nat[a].alive || !G.nat[b].alive) return;
      bool sa = G.nat[a].kind == STATE, sb = G.nat[b].kind == STATE;
      if (!sa && !sb) return;
      ImVec2 p = end(a), q = end(b);
      if (sa && sb)
        beam(p, q, now + a * .37f);
      else
        dashes(p, q, .17f, IM_COL32(0, 0, 0, 120), 3.6f * S, now), dashes(p, q, .17f, IM_COL32(255, 72, 60, 215), 1.7f * S, now);
    };
    for (auto& c : castBeams) {
      if (castTime < c.t0) continue;
      float in = clampv((castTime - c.t0) / .55f, 0.f, 1.f), out = (castTime - c.t1) / .45f;
      in = 1 - (1 - in) * (1 - in) * (1 - in);
      if (out <= 0)
        beam(end(c.a), end(c.b), now + c.a * .37f, 0, in, c.blue);
      else if (out < 1) {  // it snaps in the middle and falls away
        float g = .5f * (1 - (1 - out) * (1 - out));
        beam(end(c.a), end(c.b), now, 0, .5f - g, c.blue, 1 - out), beam(end(c.a), end(c.b), now, .5f + g, 1, c.blue, 1 - out);
      }
    }
    for (auto& c : castShips)
      if (castTime >= c.t0 && castTime <= c.t1) {
        float u = (castTime - c.t0) / (c.t1 - c.t0);
        shipBadge(view::project(c.a + (c.b - c.a) * u));
      }
    if (!cast.empty() || !castBeams.empty()) goto drawn;
    for (auto& w : G.wars)
      if (w.A.size() && w.B.size()) {
        for (int a : w.A) arc(a, w.B[0]);
        for (size_t i = 1; i < w.B.size(); i++) arc(w.A[0], w.B[i]);
      }
    for (auto& c : G.clashes) arc(c.a, c.b);
    warships();
  drawn:
    vector<const NLabel*> o;  // the headline's country first, then the biggest
    for (auto& l : nl)
      if (shown(l.n) && vis(l.p, 30 / cam.z)) o.push_back(&l);
    auto rank = [&](int n) { return n == newsFocus ? 0 : newsLine.find(G.nat[n].name) != string::npos ? 1 : 2; };
    std::stable_sort(o.begin(), o.end(), [&](const NLabel* a, const NLabel* b) { return rank(a->n) < rank(b->n); });
    for (auto* lp : o) {
      auto& l = *lp;
      auto& N = G.nat[l.n];
      int s = newsState(l.n), cell = newsEmblem(l.n);
      V2 p = view::project(l.p);
      float px = l.r * cam.z;
      if (px < 7 * S && N.kind != STATE && l.n != newsFocus) continue;
      float r = cell >= 0 ? clampv(px * .44f, 15 * S, 74 * S) : clampv(px * .17f, 8 * S, 16 * S);
      if (rank(l.n) < 2) r = std::max(r, (cell >= 0 ? 34 : 13) * S);
      float pop = popIn(l.n);
      bool ring = false, ok = false;
      float full = r;
      V2 home = p;
      for (int go = 0; go < 4 && !ok; go++, r *= .72f) {  // smaller and smaller until it fits
        if (go && r < 13 * S) break;
        ring = cell >= 0 && r > 40 * S;
        full = ring ? r * 1.42f : r;
        p = home;
        V2 d = p - aim;  // step aside so the target stays in view
        float near = len(d), want = full + 28 * S;
        if (near < want) {
          V2 dir = near > 2 ? d * (1 / near) : V2{0, -1};
          if (dir.x > .3f) dir = V2{-.6f, dir.y < 0 ? -.8f : .8f};  // its labels are on the right
          p = aim + dir * want;
        }
        ok = clear({p.x - full, p.y - full, p.x + full, p.y + full});
        if (ok) break;
      }
      if (!ok) {
        aside.erase(l.n);
        continue;
      }
      ImVec2 c = {p.x, p.y};
      aside[l.n] = {p.x - home.x, p.y - home.y};
      r *= pop;
      if (cell < 0)
        roundFlag(dl, c, r, N);
      else {
        if (ring) {
          float R = r * 1.42f, a = now * .25f + l.n;
          dl->AddCircleFilled(c, R, IM_COL32(0, 0, 0, 46), 72);
          dl->AddCircle(c, R, IM_COL32(0, 0, 0, 120), 72, 3.4f * S);
          dl->PathArcTo(c, R, a, a + 3.5f, 48);
          dl->PathStroke(IM_COL32(240, 240, 244, 225), 0, 1.7f * S);
          dl->PathArcTo(c, R, a + 3.6f, a + 6.18f, 40);
          dl->PathStroke(IM_COL32(226, 40, 58, 235), 0, 1.7f * S);
        }
        silver(ring ? ImVec2(c.x, c.y - r * .06f) : c, r, cell);
      }
      if (pop < .8f) continue;
      if (ring) {
        float sz = clampv(r * .24f, 11 * S, 17 * S), R = r * 1.42f - sz * .62f;
        curved(c, R, sz, IM_COL32(250, 250, 250, 245), N.name);
        if (s) {
          dl->AddCircleFilled({c.x, c.y - r * 1.42f}, 5.4f * S, IM_COL32(12, 12, 12, 255), 18);
          dl->AddCircleFilled({c.x, c.y - r * 1.42f}, 3.9f * S, STATUS[s], 18);
        }
        continue;
      }
      if (px < 20 * S && cam.z < 3 && rank(l.n) > 1) continue;
      float sz = clampv(px * .16f, 12 * S, 16 * S), dot = s ? 12 * S : 0;
      ImVec2 z = fNewsB->CalcTextSizeA(sz, 1e9f, 0, N.name.c_str());
      ImVec2 a = {c.x - (z.x + dot) / 2 - 6 * S, c.y + r + 4 * S}, b = {c.x + (z.x + dot) / 2 + 6 * S, c.y + r + 5.5f * S + z.y};
      if (!clear({a.x, a.y, b.x, b.y})) continue;
      dl->AddRectFilled(a, b, IM_COL32(14, 14, 14, 225));
      if (s) dl->AddCircleFilled({a.x + 10 * S, (a.y + b.y) / 2}, 3.6f * S, STATUS[s], 16);
      dl->AddText(fNewsB, sz, {a.x + 6 * S + dot, a.y + 1 * S}, IM_COL32(248, 248, 248, 255), N.name.c_str());
    }
    used.push_back({aim.x - 24 * S, aim.y - 24 * S, aim.x + 130 * S, aim.y + 22 * S});
  }
  for (auto& l : nl) {
    if (!vis(l.p) || shown(l.n)) continue;
    float px = l.r * cam.z, sz = clampv(px * .30f, 0.f, 24 * S),
          a = clampv((sz - 9 * S) / (3 * S), 0.f, 1.f) * clampv((24 - cam.z) / 8, 0.f, 1.f);
    if (a < .03f) continue;
    V2 p = view::project(l.p);
    const string& t = G.nat[l.n].name;
    ImVec2 z = fNewsB->CalcTextSizeA(sz, 1e9f, 0, t.c_str());
    if (z.x > px * 2.4f || !clear({p.x - z.x / 2, p.y - z.y / 2, p.x + z.x / 2, p.y + z.y / 2})) continue;
    float dim = newsMap ? .62f : .88f;  // names step back when there is a story
    dl->AddText(fNewsB, sz, {p.x - z.x / 2 + 1, p.y - z.y / 2 + 1.5f}, IM_COL32(0, 0, 0, int(190 * a)), t.c_str());
    dl->AddText(fNewsB, sz, {p.x - z.x / 2, p.y - z.y / 2}, IM_COL32(255, 255, 255, int(255 * dim * a)), t.c_str());
  }
}
static void newsTarget() {  // corner brackets, coordinates and a place name
  if (bare || newsAt.x < -1e8f || !vis(newsAt)) return;
  V2 s = view::project(newsAt);
  float t = (float)ImGui::GetTime(), r = (19 + 2.5f * std::sin(t * 2.6f)) * S, k = 8 * S, th = 2.2f * S;
  for (int i = 0; i < 4; i++) {
    float x = i & 1 ? 1.f : -1.f, y = i & 2 ? 1.f : -1.f;
    ImVec2 c = {s.x + x * r, s.y + y * r};
    for (int q = 0; q < 2; q++) {
      ImU32 col = q ? YEL : IM_COL32(0, 0, 0, 150);
      dl->AddLine(c, {c.x - x * k, c.y}, col, q ? th : th + 2.5f * S);
      dl->AddLine(c, {c.x, c.y - y * k}, col, q ? th : th + 2.5f * S);
    }
  }
  float u = std::fmod(t * .55f, 1.f);
  dl->AddCircle({s.x, s.y}, (5 + 34 * u) * S, IM_COL32(255, 60, 48, int(210 * (1 - u))), 40, 2.4f * S);
  dl->AddCircleFilled({s.x, s.y}, 5.2f * S, IM_COL32(0, 0, 0, 170), 18);
  dl->AddCircleFilled({s.x, s.y}, 3.8f * S, IM_COL32(255, 60, 48, 255), 18);
  const float R = 3600 / 2 / 3.14159265f;
  float lon = newsAt.x / 10 - 169, lat = (std::atan(std::exp(-newsAt.y / (R * 1.25f))) - .785398f) * 57.29578f / .4f;
  if (lon > 180) lon -= 360;
  char b[48];
  snprintf(b, 48, "%.2f\xC2\xB0%c  %.2f\xC2\xB0%c", std::fabs(lat), lat < 0 ? 'S' : 'N', std::fabs(lon), lon < 0 ? 'W' : 'E');
  float sz = 13 * S, x = s.x + r + 8 * S;
  auto tag = [&](float y, const string& w, ImU32 bg, ImU32 fg) {
    ImVec2 z = fNewsB->CalcTextSizeA(sz, 1e9f, 0, w.c_str());
    dl->AddRectFilled({x, y}, {x + z.x + 12 * S, y + z.y + 1.5f * S}, bg);
    dl->AddText(fNewsB, sz, {x + 6 * S, y + 1 * S}, fg, w.c_str());
  };
  tag(s.y - 21 * S, b, IM_COL32(10, 10, 10, 215), YEL);
  int c = W.cell(newsAt), at = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
  if (at >= 0) {
    string w = W.town[at].name;
    for (char& q : w)
      if (q >= 'a' && q <= 'z') q -= 32;
    tag(s.y + 1 * S, w, YEL, INK);
  }
}
void newsEdges(ImVec2 o, ImVec2 z) {  // dark corners
  auto* d = ImGui::GetBackgroundDrawList();
  ImU32 a = IM_COL32(0, 0, 0, 150), n = 0;
  float w = z.x * .20f, h = z.y * .20f;
  d->AddRectFilledMultiColor(o, {o.x + w, o.y + z.y}, a, n, n, a);
  d->AddRectFilledMultiColor({o.x + z.x - w, o.y}, {o.x + z.x, o.y + z.y}, n, a, a, n);
  d->AddRectFilledMultiColor(o, {o.x + z.x, o.y + h}, a, a, n, n);
  d->AddRectFilledMultiColor({o.x, o.y + z.y - h}, {o.x + z.x, o.y + z.y}, n, n, a, a);
}
