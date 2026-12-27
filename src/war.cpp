// Movement, battles and the flowing front line. Ground is held cell by cell (about 3.7 km each), never as whole provinces.
#include "game.h"
#include <queue>
vector<std::pair<int, int>> dirtyBlocks;
bool allDirty = true;
vector<V2> frontDots;
static uint8_t warM[MAXN][MAXN], sideM[MAXN][MAXN], warN[MAXN];
static std::unordered_map<int, int> idx;
static std::unordered_map<int, vector<int>> grid;
static uint32_t frac = 0;
float rnd() {
  G.seed = G.seed * 1664525u + 1013904223u;
  return (G.seed >> 8) / 16777216.f;
}
bool atWar(int a, int b) { return a >= 0 && b >= 0 && a < MAXN && b < MAXN && warM[a][b]; }
bool inWar(int n) { return n >= 0 && n < MAXN && warN[n]; }
bool allied(int a, int b) {
  return a == b ||
         (a >= 0 && b >= 0 && a < MAXN && b < MAXN && (G.ally[a * MAXN + b] || G.nat[a].lord == b || G.nat[b].lord == a));
}
bool friendly(int a, int b) {
  return a == b || (a >= 0 && b >= 0 && a < MAXN && b < MAXN && !warM[a][b] && (sideM[a][b] || allied(a, b)));
}
bool pacted(int a, int b) { return G.pact[K(a, b)] > G.day(); }
Unit* unitById(int id) {
  auto i = idx.find(id);
  return i == idx.end() || G.units[i->second].dead ? nullptr : &G.units[i->second];
}
vector<int> enemiesOf(int n) {
  vector<int> r;
  for (int i = 0; i < (int)G.nat.size(); i++)
    if (atWar(n, i)) r.push_back(i);
  return r;
}
vector<int> townsOf(int n) {
  vector<int> r;
  for (int i = 0; i < W.NT; i++)
    if (G.ts[i].hold == n) r.push_back(i);
  return r;
}
static int gkey(V2 p) { return int(p.x / 2) * 4096 + int((p.y - W.y0) / 2); }
void rebuildIndex() {
  memset(warM, 0, sizeof warM);
  memset(sideM, 0, sizeof sideM);
  memset(warN, 0, sizeof warN);
  for (auto& w : G.wars) {
    for (int a : w.A)
      for (int b : w.B) warM[a][b] = warM[b][a] = 1;
    for (auto* s : {&w.A, &w.B})
      for (int a : *s) {
        warN[a] = 1;
        for (int b : *s) sideM[a][b] = 1;
      }
  }
  idx.clear();
  for (size_t i = 0; i < G.units.size(); i++) idx[G.units[i].id] = (int)i;
}
static void hashUnits() {
  grid.clear();
  for (size_t i = 0; i < G.units.size(); i++) {
    auto& u = G.units[i];
    if (!u.dead && warN[u.nat]) grid[gkey(u.p)].push_back((int)i);
  }
}
template <class F>
static void near(V2 p, float r, F f) {
  int k = int(r / 2) + 1, cx = int(p.x / 2), cy = int((p.y - W.y0) / 2);
  for (int x = cx - k; x <= cx + k; x++)
    for (int y = cy - k; y <= cy + k; y++) {
      auto it = grid.find(x * 4096 + y);
      if (it == grid.end()) continue;
      for (int i : it->second)
        if (!G.units[i].dead && len(G.units[i].p - p) <= r) f(G.units[i]);
    }
}
void removeDead() {
  size_t n = G.units.size();
  G.units.erase(std::remove_if(G.units.begin(), G.units.end(), [](const Unit& u) { return u.dead; }), G.units.end());
  if (n != G.units.size()) {
    idx.clear();
    for (size_t i = 0; i < G.units.size(); i++) idx[G.units[i].id] = (int)i;
  }
}

/* ---------- strength ---------- */
static float base(const Unit& u, bool atk) {
  auto& n = G.nat[u.nat];
  float s = 0;
  for (uint8_t b : u.bns) {
    float v = atk ? BN[b].atk : BN[b].def;
    float t = b == ARMOR || b == MECH || b == ARTY ? 1 + .08f * n.tech[2] : 1 + .07f * n.tech[1];
    if ((b == ARMOR || b == MECH) && n.oil <= 0) v *= .5f;
    s += v * t;
  }
  if (n.kind && !atk) s *= 1.8f;  // fighters who know every street
  return s * u.hp * (.35f + .65f * u.org) * n.q * (1 + .25f * u.xp) * (1 + (atk ? .04f * n.tech[5] : 0)) *
         (u.sup > .4f ? 1 : .3f + 1.75f * u.sup);
}
float unitAtk(const Unit& u) { return base(u, true); }
float unitDef(const Unit& u) { return base(u, false); }
float unitSpeed(const Unit& u) {
  float v = 99;
  for (uint8_t b : u.bns) v = std::min(v, BN[b].speed);
  auto& n = G.nat[u.nat];
  return (u.bns.empty() ? 4 : v) * (1 + .06f * n.tech[4]) * (n.oil <= 0 && v > 5 ? .5f : 1) * (u.sup < .1f ? .6f : 1);
}
float unitWidth(const Unit& u) {
  float w = 0;
  for (uint8_t b : u.bns) w += BN[b].width;
  return std::max(.5f, w);
}
float unitMen(const Unit& u) {
  float w = 0;
  for (uint8_t b : u.bns) w += BN[b].men;
  return w * u.hp;
}
int unitIcon(const vector<uint8_t>& b) {
  int c[BNN] = {};
  for (uint8_t x : b) c[x]++;
  int best = INF, k = 0;
  for (int i = 0; i < BNN; i++) {
    int v = c[i] * (i == ARTY ? 1 : 2);
    if (v > k) k = v, best = i;
  }
  return best;
}
string uname(const Unit& u) { return u.name; }
static vector<float> pw;
static int pwT = -1;
float airPower(int n) {
  float s = 0;
  for (auto& q : G.squads)
    if (q.nat == n) s += q.planes * (q.kind == 0 ? 1.2f : q.kind == 2 ? .5f : .8f);
  return s / 12 * (1 + .1f * G.nat[n].tech[3]);
}
float power(int n) {
  if (pwT != G.day() || (int)pw.size() != (int)G.nat.size()) {
    pwT = G.day();
    pw.assign(G.nat.size(), 0);
    for (auto& u : G.units)
      if (!u.dead) pw[u.nat] += base(u, true) + base(u, false) * .6f;
    for (size_t i = 0; i < pw.size(); i++)
      if (G.nat[i].alive) pw[i] += airPower((int)i) * 14 + G.nat[i].navy * 4 + 1;
  }
  return n < (int)pw.size() ? pw[n] : 1;
}
int brigades(int n) {
  int k = 0;
  for (auto& u : G.units)
    if (u.nat == n && !u.dead) k++;
  return k + (int)G.nat[n].train.size();
}
int brigadeCap(int n) {
  auto& c = G.nat[n];
  if (c.kind == MILITANT)
    return int(4 + c.seq[0] * 1.5f + c.share * 900 + std::min(14.f, crimeIncome(n) * 22));  // cells, not a people's army
  if (c.kind == UPRISING && G.crime[n].home >= 0 && G.scene.empty())  // a small people can't field a big one's army
    return int((5 + c.seq[0] * 1.5f + c.share * 600) * (1 + .12f * c.draft) + std::min(8.f, crimeIncome(n) * 15));
  return int((8 + c.seq[0] * 2.9f + c.share * 900 + (c.kind ? 14 : 0)) * (1 + .3f * c.draft));
}

/* ---------- control of the ground ---------- */
static void markDirty(int c) {
  static vector<uint8_t> seen;
  int bw = W.W / 64 + 1;
  if (seen.size() != size_t(bw * (W.H / 64 + 1))) seen.assign(bw * (W.H / 64 + 1), 0);
  int bx = c % W.W / 64, by = c / W.W / 64;
  if (dirtyBlocks.empty()) std::fill(seen.begin(), seen.end(), 0);
  if (!seen[by * bw + bx]) {
    seen[by * bw + bx] = 1;
    dirtyBlocks.push_back({bx, by});
  }
}
void setCell(int c, uint16_t n) {
  uint16_t o = G.own[c];
  if (o == n) return;
  if (o != SEA && o < G.nat.size()) G.nat[o].cells--;
  if (n != SEA) G.nat[n].cells++;
  G.own[c] = n;
  recCell(c);
  markDirty(c);
}
void restoreArea(int t, int n) {
  auto& b = W.areaBox[t];
  for (int y = b[1]; y <= b[3]; y++)
    for (int x = b[0]; x <= b[2]; x++) {
      int c = y * W.W + x;
      if (W.area[c] == t) setCell(c, (uint16_t)n);
    }
}
static std::unordered_map<int, int> active;  // areas where the ground is still changing hands
struct Press {
  int c = -1;
  uint32_t st = 0;
  float own = 0, en = 0;
  uint16_t who = 0;
  float near = 9;
};
static vector<Press> pm(1 << 20);
static Press& pcell(int c) {
  uint32_t h = uint32_t(c) * 2654435761u >> 12;
  for (;; h = (h + 1) & ((1 << 20) - 1)) {
    auto& p = pm[h];
    if (p.st != frac) {
      p = Press();
      p.st = frac;
      p.c = c;
      return p;
    }
    if (p.c == c) return p;
  }
}
static Press* pfind(int c) {
  uint32_t h = uint32_t(c) * 2654435761u >> 12;
  for (;; h = (h + 1) & ((1 << 20) - 1)) {
    auto& p = pm[h];
    if (p.st != frac) return nullptr;
    if (p.c == c) return &p;
  }
}
static float noise(int c) {
  uint32_t h = uint32_t(c) * 2246822519u;
  h ^= h >> 13;
  h *= 3266489917u;
  return (h >> 16 & 1023) / 1023.f;
}
void takeTown(int t, int n) {
  auto& s = G.ts[t];
  int old = s.hold;
  if (old == n) return;
  s.hold = (uint16_t)n;
  active[t] = 0;
  if (s.b[B_FORT]) s.b[B_FORT]--;
  auto& w = W.town[t];
  auto& O = G.nat[old];
  auto& N = G.nat[n];
  bool big = w.pop > .06f;
  for (auto& q : G.squads)
    if (q.base == t && !friendly(q.nat, n)) {
      q.planes *= .5f;
      q.base = -1;
    }
  if (O.cap == t && s.legal == old) {
    O.stab -= 12;
    press(P_CAPITAL, n, old, t);
    say(N.name + " captured " + w.name + ", capital of " + O.name, n == G.player ? 1 : old == G.player ? 2 : 3, w.p, {n, old});
  } else if (old == G.player)
    say(big ? w.name + " has fallen to " + N.name : N.name + " took the ground at " + w.name, 2, w.p, {n, old});
  else if (n == G.player)
    say(w.name + " is ours", 1, w.p, {n, old});
}
static bool touches(int c, int n) {
  int x = c % W.W;
  for (int d : {-1, 1, -W.W, W.W}) {
    int q = c + d;
    if (q < 0 || q >= (int)G.own.size() || (d == -1 && !x) || (d == 1 && x == W.W - 1)) continue;
    if (G.own[q] != SEA && friendly(n, G.own[q])) return true;
  }
  return false;
}
static uint16_t rightful(int c, int n) {
  int l = G.ts[W.area[c]].legal;
  return uint16_t(l != n && l < (int)G.nat.size() && G.nat[l].alive && friendly(n, l) ? l : n);
}
static vector<int> touched;
void territory() {
  frac++;
  touched.clear();
  if (G.wars.empty()) {
    active.clear();
    return;
  }
  // every brigade presses on the ground around it, further when fresh and well supplied
  for (auto& u : G.units) {
    if (u.dead || !warN[u.nat]) continue;
    int c0 = W.cell(u.p);
    if (c0 < 0 || (u.e >= 0 && W.edge[u.e].sea) || u.a >= W.NT) continue;
    int a0 = W.area[c0];
    float ru = a0 != SEA ? W.town[a0].rough : 0;
    bool rec = false;
    for (uint8_t b : u.bns) rec |= b == RECON || b == SOF;
    float R = (4.6f + (rec ? 1.6f : 0)) * (1 - .3f * ru) * (.6f + .4f * u.org),
          p0 = (.3f + .7f * u.org * u.hp) * (u.rest ? .3f : 1) * (.7f + .1f * u.bns.size()) * (u.sup > .1f ? 1 : .5f);
    int k = int(R) + 1, cx = c0 % W.W, cy = c0 / W.W;
    for (int y = std::max(0, cy - k); y <= std::min(W.H - 1, cy + k); y++)
      for (int x = std::max(0, cx - k); x <= std::min(W.W - 1, cx + k); x++) {
        int c = y * W.W + x;
        uint16_t o = G.own[c];
        if (o == SEA) continue;
        float d = std::sqrt(float((x - cx) * (x - cx) + (y - cy) * (y - cy)));
        if (d > R) continue;
        float p = p0 * (1 - d / (R + .6f));
        bool foe = warM[u.nat][o];
        if (!foe && !friendly(u.nat, o)) continue;
        auto& q = pcell(c);
        if (foe) {
          if (q.en == 0) touched.push_back(c);
          if (p > q.en) q.who = (uint16_t)u.nat;
          q.en += p;
          q.near = std::min(q.near, d);
        } else
          q.own += p;
      }
  }
  for (int c : touched) {
    auto* q = pfind(c);
    if (!q || q->en < q->own * 1.12f + .04f + .22f * noise(c)) continue;
    int o = G.own[c], n = q->who;
    if (!warM[n][o] || !(q->near < 1.5f || touches(c, n))) continue;
    int t = W.area[c];
    int tc = W.cell(W.town[t].p);
    if (c == tc) {
      if (q->own > .05f) continue;
      auto& ts = G.ts[t];
      if ((ts.siege += 1) < siegeTicks(t)) continue;
      ts.siege = 0;
      takeTown(t, rightful(c, n));
    }
    setCell(c, rightful(c, n));
    if (!active.count(t))
      active[t] = 0;
    else
      active[t] = std::min(active[t], 4);
  }
  // ground nobody is defending drifts to whoever holds the town, spreading out from their side
  vector<int> done, flip;
  for (auto& [t, age] : active) {
    int h = G.ts[t].hold;
    auto& b = W.areaBox[t];
    int left = 0;
    flip.clear();
    for (int y = b[1]; y <= b[3]; y++)
      for (int x = b[0]; x <= b[2]; x++) {
        int c = y * W.W + x;
        if (W.area[c] != t) continue;
        uint16_t o = G.own[c];
        if (o == h || (friendly(h, o) && o != h)) continue;
        left++;
        auto* q = pfind(c);
        bool held = false;
        if (q) held = atWar(h, o) ? q->own > .02f : q->en > .02f;
        if (held || !(atWar(h, o) || G.ts[t].legal == h || !G.nat[o].alive) || !touches(c, h)) continue;
        if (noise(c + G.tick * 7919) < .34f) flip.push_back(c);
      }
    for (int c : flip) setCell(c, rightful(c, h));
    if (!left)
      done.push_back(t);
    else if (++age > 700)
      done.push_back(t);
  }
  for (int t : done) active.erase(t);
}

/* ---------- finding a way ---------- */
bool route(int n, int from, int to, vector<int>& out, bool noSea) {
  static vector<float> g;
  static vector<int> fr, st;
  static int stamp = 0;
  if ((int)g.size() != W.NN) {
    g.assign(W.NN, 0);
    fr.assign(W.NN, 0);
    st.assign(W.NN, 0);
  }
  out.clear();
  if (from == to) return true;
  auto pass = [&](int v) { return v >= W.NT || friendly(n, hold(v)) || atWar(n, hold(v)); };
  if (!pass(to)) return false;
  stamp += 2;
  using Q = std::pair<float, int>;
  std::priority_queue<Q, vector<Q>, std::greater<Q>> h;
  g[from] = 0;
  st[from] = stamp;
  fr[from] = -1;
  h.push({0, from});
  float kk = W.kmPer(W.node[to].y) * .13f;
  while (!h.empty()) {
    int u = h.top().second;
    h.pop();
    if (st[u] == stamp + 1) continue;
    st[u] = stamp + 1;
    if (u == to) {
      for (int c = to; c != from; c = fr[c]) out.push_back(c);
      std::reverse(out.begin(), out.end());
      return true;
    }
    for (auto& a : W.adj[u]) {
      int v = a.to;
      if (st[v] == stamp + 1 || !pass(v)) continue;
      auto& e = W.edge[a.e];
      float c = e.km;
      if (e.sea) {
        if (noSea) continue;
        c = c * .16f + (u < W.NT ? 460 : v < W.NT ? 140 : 0);
        if (v < W.NT && atWar(n, hold(v))) continue;  // storming a coast has to be planned as a landing
      } else {
        c *= (e.lvl == 2 ? .85f : e.lvl ? 1 : 2) * (1 + W.town[v].rough * .6f);
        if (atWar(n, hold(v))) c *= 2.2f;
      }
      float k = g[u] + c;
      if (st[v] != stamp || k < g[v]) {
        st[v] = stamp;
        g[v] = k;
        fr[v] = u;
        h.push({k + len(W.node[v] - W.node[to]) * kk, v});
      }
    }
  }
  return false;
}
static int edgeOf(int a, int b) {
  int r = -1;
  for (auto& x : W.adj[a])
    if (x.to == b && (r < 0 || W.edge[x.e].km < W.edge[r].km)) r = x.e;
  return r;
}
static int other(const Unit& u) { return W.edge[u.e].a == u.a ? W.edge[u.e].b : W.edge[u.e].a; }
static float pathCost(const vector<int>& p, int a) {
  float s = 0;
  for (int b : p) {
    int e = edgeOf(a, b);
    if (e >= 0) s += W.edge[e].km * (W.edge[e].sea ? .3f : 1);
    a = b;
  }
  return s;
}
bool orderTown(Unit& u, int town, bool noSea) {
  vector<int> p, q;
  u.stop = 1;
  if (u.e < 0) {
    if (!route(u.nat, u.a, town, p, noSea)) return false;
    u.path = p;
    return true;
  }
  int b = other(u);
  bool f = route(u.nat, b, town, p, noSea), k = route(u.nat, u.a, town, q, noSea);
  float km = W.edge[u.e].km, cf = f ? pathCost(p, b) + km * (1 - u.t) : 1e9f, ck = k ? pathCost(q, u.a) + km * u.t : 1e9f;
  if (!f && !k) return false;
  if (cf <= ck)
    u.path = p;
  else {
    u.a = b;
    u.t = 1 - u.t;
    u.path = q;
  }
  return true;
}
string orderTo(Unit& u, V2 w) {
  int c = W.cell(w);
  if (c < 0) return "Off the map";
  int t = W.area[c];
  if (t == SEA) return "Pick somewhere on land";
  int h = G.ts[t].hold;
  if (!friendly(u.nat, h) && !atWar(u.nat, h) && !friendly(u.nat, G.own[c]) && !atWar(u.nat, G.own[c]))
    return "You are not at war with " + G.nat[h].name;
  float bd = len(W.town[t].p - w) * .8f;
  int be = -1;
  float bt = 0;
  for (auto& a : W.adj[t]) {
    auto& e = W.edge[a.e];
    if (e.sea) continue;
    for (int i = 1; i < 20; i++) {
      float d = len(along(e, false, i / 20.f) - w);
      if (d < bd) bd = d, be = a.e, bt = i / 20.f;
    }
  }
  if (be < 0) return orderTown(u, t) ? "" : "No way to get there";
  auto& e = W.edge[be];
  if (u.e == be) {
    float cur = W.edge[be].a == u.a ? u.t : 1 - u.t;
    int to = bt >= cur ? e.b : e.a;
    if (other(u) != to) {
      u.t = 1 - u.t;
      u.a = other(u);
    }
    u.path.clear();
    u.stop = to == e.b ? bt : 1 - bt;
    return "";
  }
  Unit x = u, y = u;
  bool ka = orderTown(x, e.a), kb = orderTown(y, e.b);
  float ca = ka ? pathCost(x.path, x.e >= 0 ? other(x) : x.a) + e.km * bt : 1e9f,
        cb = kb ? pathCost(y.path, y.e >= 0 ? other(y) : y.a) + e.km * (1 - bt) : 1e9f;
  if (!ka && !kb) return "No way to get there";
  if (ca <= cb) {
    u = x;
    u.path.push_back(e.b);
    u.stop = bt;
  } else {
    u = y;
    u.path.push_back(e.a);
    u.stop = 1 - bt;
  }
  if (u.stop < .02f) u.stop = .02f;
  return "";
}
static void place(Unit& u) {
  if (u.e < 0) {
    u.p = W.node[u.a];
    return;
  }
  auto& e = W.edge[u.e];
  bool f = e.a == u.a;
  float an;
  u.p = along(e, false, f ? u.t : 1 - u.t, &an);
  u.ang = f ? an : an + 3.14159f;
}
Unit& addUnit(int n, const Template& t, int town) {
  Unit u;
  u.id = G.uid++;
  u.nat = n;
  u.no = ++G.nat[n].cnt;
  int k = u.no % 100, s = u.no % 10;
  u.bns = t.bns;
  u.name = std::to_string(u.no) + (k > 10 && k < 14 ? "th" : s == 1 ? "st" : s == 2 ? "nd" : s == 3 ? "rd" : "th") + " " + t.name;
  u.a = town;
  u.p = W.node[town];
  u.mode = n == G.player ? DEFEND : ATTACK;
  G.units.push_back(u);
  idx[u.id] = (int)G.units.size() - 1;
  return G.units.back();
}
static void fallBack(Unit& u, V2 from) {
  u.rest = true;
  int best = -1;
  float bs = -1e9f;
  auto good = [&](int v) {
    if (v >= W.NT || !friendly(u.nat, hold(v))) return false;
    bool bad = false;
    near(W.node[v], .9f, [&](Unit& x) {
      if (warM[u.nat][x.nat]) bad = true;
    });
    return !bad;
  };
  if (u.e >= 0 && !W.edge[u.e].sea) {
    int b = other(u);
    float da = len(W.node[u.a] - from), db = len(W.node[b] - from);
    if (good(u.a) && (da >= db || !good(b))) {
      int a = u.a;
      u.a = b;
      u.t = 1 - u.t;
      (void)a;
      u.path.clear();
      u.stop = 1;
      return;
    }
    if (good(b)) {
      u.path.clear();
      u.stop = 1;
      return;
    }
  } else
    for (auto& a : W.adj[u.a])
      if (!W.edge[a.e].sea && good(a.to)) {
        float s = len(W.node[a.to] - from) * 10 - W.edge[a.e].km * .1f;
        if (s > bs) bs = s, best = a.to;
      }
  if (best >= 0) {
    u.path = {best};
    u.stop = 1;
    return;
  }
  u.path.clear();
  u.rest = false;
  if (u.org < .05f) u.hp -= .02f;  // nowhere to go: fight on until it breaks
}
void moveUnits() {
  for (auto& u : G.units) {
    if (u.dead) continue;
    if (u.e < 0 && u.path.empty()) {
      u.vx = 0;
      continue;
    }
    if (u.fight == 1 && !u.rest) {
      u.vx = 0;
      continue;
    }
    float left = unitSpeed(u) * 2 * .36f * (u.rest ? 1.35f : 1) * (u.fight == 2 ? u.vx : 1);
    V2 p0 = u.p;
    bool halted = false;
    for (int hop = 0; hop < 6 && left > .01f; hop++) {
      if (u.e < 0) {
        if (u.path.empty()) break;
        int b = u.path[0];
        if (b < W.NT && !friendly(u.nat, hold(b)) && !atWar(u.nat, hold(b))) {
          u.path.clear();
          break;
        }
        int e = edgeOf(u.a, b);
        if (e < 0) {
          u.path.clear();
          break;
        }
        u.e = e;
        u.t = 0;
        u.path.erase(u.path.begin());
      }
      auto& e = W.edge[u.e];
      int b = other(u);
      float v = e.sea ? 9 : (e.lvl == 2 ? 1.15f : e.lvl ? 1 : .55f) / (1 + (b < W.NT ? W.town[b].rough * .7f : 0));
      if (!e.sea) {
        int c = W.cell(u.p);
        if (c >= 0 && G.own[c] != SEA && atWar(u.nat, G.own[c])) v *= year() < 1918 ? .15f : .38f;
      }
      float end = u.path.empty() ? u.stop : 1, km = e.km + (e.sea && u.a < W.NT ? 180 : 0), can = left * v / km, need = end - u.t;
      if (can < need) {
        u.t += can;
        left = 0;
        break;
      }
      left -= std::max(0.f, need) * km / v;
      u.t = end;
      if (end >= .999f) {
        u.a = b;
        u.e = -1;
        u.t = 0;
        if (u.rest && u.path.empty()) break;
      } else {
        halted = true;
        break;
      }
    }
    place(u);
    u.vx = u.fight == 2 ? u.vx : len(u.p - p0);
    if (halted) u.vx = 0;
    if (u.e >= 0 && W.edge[u.e].sea && warN[u.nat]) {
      float en, me;
      seaPower(u.nat, u.p, me, en);
      float r = en / (en + me + 2);
      if (en > .8f && r > .35f) {
        u.hp -= r * r * .035f;
        if (u.hp < .08f) {
          u.dead = true;
          if (u.nat == G.player) say(u.name + " was sunk at sea", 2, u.p, {u.nat});
        }
      }
    }
  }
}

/* ---------- battles: no dice, every factor is kept so the interface can show it ---------- */
static void hurt(Unit& u, float org, float hp) {
  hp = std::min(hp, u.hp);
  u.org = std::max(0.f, u.org - org);
  float m = unitMen(u);
  u.hp -= hp;
  float d = m - unitMen(u);
  G.nat[u.nat].lost += d;
  for (auto& w : G.wars)
    if (std::count(w.A.begin(), w.A.end(), u.nat) || std::count(w.B.begin(), w.B.end(), u.nat)) {
      w.dead[u.nat] += d;
      break;
    }
}
void fight() {
  vector<Battle> old;
  old.swap(G.battles);
  for (auto& u : G.units) u.fight = 0;
  if (G.wars.empty()) return;
  hashUnits();
  std::map<int, vector<int>> on;
  const float REACH = 1.02f;
  for (size_t i = 0; i < G.units.size(); i++) {
    auto& u = G.units[i];
    if (u.dead || !warN[u.nat] || u.rest || (u.e < 0 && u.path.empty())) continue;
    if (u.e >= 0 && u.path.empty() && u.t >= u.stop - .001f) continue;
    V2 dir;
    if (u.e >= 0) {
      if (W.edge[u.e].sea && other(u) >= W.NT) continue;
      auto& e = W.edge[u.e];
      float an;
      along(e, false, e.a == u.a ? u.t : 1 - u.t, &an);
      if (e.a != u.a) an += 3.14159f;
      dir = {std::cos(an), std::sin(an)};
    } else {
      V2 d = W.node[u.path[0]] - u.p;
      float l = len(d);
      dir = l > 0 ? d * (1 / l) : V2{};
    }
    int tg = -1;
    float bd = 9;
    near(u.p, REACH, [&](Unit& x) {
      if (!warM[u.nat][x.nat] || (x.e >= 0 && W.edge[x.e].sea)) return;
      V2 d = x.p - u.p;
      float l = len(d);
      if (l > .42f && dot(d, dir) < l * .25f) return;
      if (l < bd) bd = l, tg = int(&x - G.units.data());
    });
    if (tg >= 0) on[tg].push_back((int)i);
  }
  for (auto& [ti, al] : on) {
    auto& T = G.units[ti];
    if (T.dead || T.fight == 2) continue;
    vector<int> D, A;
    near(T.p, .95f, [&](Unit& x) {
      if (!x.dead && x.fight == 0 && friendly(T.nat, x.nat) && !x.rest) D.push_back(int(&x - G.units.data()));
    });
    if (T.rest) D.push_back(ti);
    if (D.empty()) continue;
    for (int i : al)
      if (!G.units[i].fight && !G.units[i].dead) A.push_back(i);
    if (A.empty()) continue;
    Battle b;
    b.p = (G.units[A[0]].p + T.p) * .5f;
    int c = W.cell(T.p);
    b.town = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
    float ru = b.town >= 0 ? W.town[b.town].rough : 0;
    bool inTown = b.town >= 0 && len(W.town[b.town].p - T.p) < .55f;
    std::unordered_set<int> dir;
    for (int i : A) {
      V2 d = G.units[i].p - T.p;
      dir.insert(int((std::atan2(d.y, d.x) + 3.1416f) / 1.05f));
    }
    int dirs = std::min<int>(4, (int)dir.size());
    float room = (5 + 5 * dirs) * (1 - .35f * ru);  // battalions that fit on this stretch of front
    auto sortBy = [&](vector<int>& v, bool atk) {
      std::sort(v.begin(), v.end(), [&](int x, int y) { return base(G.units[x], atk) > base(G.units[y], atk); });
    };
    sortBy(A, true);
    sortBy(D, false);
    float ws = 0;
    vector<int> F, E, wait;
    for (int i : A) {
      float w = unitWidth(G.units[i]);
      if (ws + w <= room || F.empty())
        ws += w, F.push_back(i);
      else
        wait.push_back(i);
    }
    ws = 0;
    int dw = 0;
    for (int i : D) {
      float w = unitWidth(G.units[i]);
      if (ws + w <= room * 1.2f || E.empty())
        ws += w, E.push_back(i);
      else
        dw++;
    }
    b.A.nat = G.units[F[0]].nat;
    b.D.nat = T.nat;
    b.id = T.id;
    float a = 0, d = 0, engs = 0, dg = 0;
    for (int i : F) {
      auto& u = G.units[i];
      a += base(u, true);
      b.A.sup += u.sup / F.size();
      b.A.org += u.org / F.size();
      for (uint8_t q : u.bns) engs += q == ENGR;
    }
    for (int i : E) {
      auto& u = G.units[i];
      d += base(u, false);
      b.D.sup += u.sup / E.size();
      b.D.org += u.org / E.size();
      dg += u.dug ? 1.f / E.size() : 0;
    }
    b.A.n = (int)F.size();
    b.A.wait = (int)wait.size();
    b.A.dirs = dirs;
    b.D.n = (int)E.size();
    b.D.wait = dw;
    float aa = airPower(b.A.nat), da = airPower(b.D.nat);
    b.air = (aa - da) / (aa + da + 5) * .22f;
    b.terrain = 1 + .5f * ru;
    b.fort = 1 + (inTown ? .15f * G.ts[b.town].b[B_FORT] : 0);
    b.city = inTown ? 1 + std::min(.4f, std::sqrt(W.town[b.town].pop) * .18f) : 1;
    b.dug = 1 + (year() < 1919 ? 1.0f : .2f) * dg;  // trenches
    b.eng = 1 + std::min(.2f, engs * .06f);
    b.flank = 1 + .13f * (dirs - 1);
    bool sea = G.units[F[0]].e >= 0 && W.edge[G.units[F[0]].e].sea;
    float ga = navalGuns(b.A.nat, b.town, b.p), gd = navalGuns(b.D.nat, b.town, b.p);
    b.sea = ga - gd;
    int sofs = 0, bn = 0;
    for (int i : F)
      for (uint8_t q : G.units[i].bns) sofs += q == SOF || q == ENGR, bn++;
    b.beach = sea ? .55f + .2f * std::min(1.f, 2.f * sofs / std::max(1, bn)) : 1;  // marines and engineers cope better
    a *= (1 + b.air) * b.flank * b.eng * b.beach * (1 + ga);
    d *= (1 + gd) * (1 - b.air) * b.terrain * b.fort * b.city * b.dug;
    b.A.str = a;
    b.D.str = d;
    b.r = a / (a + d + .01f);
    float la0 = G.nat[b.A.nat].lost, ld0 = G.nat[b.D.nat].lost;
    for (int i : E) {
      auto& u = G.units[i];
      u.fight = 1;
      hurt(u, a / E.size() * .00085f / (.5f + .5f * G.nat[u.nat].q), a / E.size() * .000105f / (.5f + .5f * G.nat[u.nat].q));
    }
    for (int i : F) {
      auto& u = G.units[i];
      u.fight = 2;
      u.dug = false;
      hurt(u, d / F.size() * .00062f / (.5f + .5f * G.nat[u.nat].q), d / F.size() * .000095f / (.5f + .5f * G.nat[u.nat].q));
      u.vx = len(u.p - T.p) < .34f ? 0 : clampv((b.r - .48f) * 1.7f, 0.f, .6f);
    }
    for (int i : wait) {
      G.units[i].fight = 2;
      G.units[i].vx = len(G.units[i].p - T.p) < .5f ? 0 : .3f;
    }
    b.lossA = G.nat[b.A.nat].lost - la0;
    b.lossD = G.nat[b.D.nat].lost - ld0;
    for (auto& o : old)
      if (o.id == b.id) {
        b.days = o.days + 1;
        b.lossA += o.lossA;
        b.lossD += o.lossD;
      }
    for (int i : E) {
      auto& u = G.units[i];
      if (u.hp < .1f || (u.cutoff && u.org < .03f && u.sup < .05f)) {
        u.dead = true;
        G.nat[b.A.nat].kills++;
        if (u.nat == G.player || b.A.nat == G.player)
          say(u.name + (u.cutoff ? " surrendered" : " was destroyed"), u.nat == G.player ? 2 : 1, u.p, {u.nat, b.A.nat});
      } else if (u.org < .16f) {
        u.fight = 0;
        fallBack(u, G.units[F[0]].p);
      }
    }
    for (int i : F) {
      auto& u = G.units[i];
      if (u.hp < .1f) {
        u.dead = true;
        G.nat[b.D.nat].kills++;
      } else if (u.org < .18f) {
        u.path.clear();
        if (u.e >= 0) u.stop = u.t;
        u.rest = true;
        u.fight = 0;
        if (u.e >= 0) fallBack(u, T.p);
      }
    }
    G.battles.push_back(b);
  }
}
