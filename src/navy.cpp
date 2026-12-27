// Fleets, sea battles, blockades and landings on enemy coasts.
#include "game.h"
#include <queue>
static float kmBetween(V2 a, V2 b) { return len(a - b) * W.kmPer((a.y + b.y) / 2); }
static bool isSea(V2 p) {
  int c = W.cell(p);
  return c >= 0 && W.area[c] == SEA;
}
static bool wet(V2 a, V2 b) {  // open water all the way
  float d = len(b - a);
  int n = std::max(1, int(d / .3f));
  for (int i = 0; i <= n; i++)
    if (!isSea(a + (b - a) * (float(i) / n))) return false;
  return true;
}
static float fleetPower(const Fleet& f) { return f.ships * (.25f + .75f * f.org) * (.6f + .4f * G.nat[f.nat].q); }
Fleet* fleetById(int id) {
  for (auto& f : G.fleets)
    if (f.id == id) return &f;
  return nullptr;
}
V2 offshore(int t) {  // where ships lie off a port
  if (W.link[t].empty()) return W.node[t];
  V2 a = W.node[t], b = W.node[W.link[t][0]];
  float bd = 1e9f;
  for (int s : W.link[t])
    if (len(W.node[s] - a) < bd) bd = len(W.node[s] - a), b = W.node[s];
  V2 d = (b - a) * (1 / std::max(.01f, bd));
  V2 s = {-d.y, d.x};
  for (float k = .5f; k < bd; k += .25f) {
    V2 p = a + d * k;
    if (isSea(p) && isSea(p + s * .9f) && isSea(p - s * .9f) && isSea(p + d * .9f)) return a + d * std::min(bd, k + .9f);
  }
  return b;
}
static int nodeNear(V2 p, bool clear = true) {
  int b = -1;
  float bd = 1e9f;
  for (int pass = clear ? 0 : 1; pass < 2 && b < 0; pass++)
    for (int s = W.NT; s < W.NN; s++) {
      float d = len(W.node[s] - p);
      if (d < bd && d < 70 && (pass || wet(p, W.node[s]))) bd = d, b = s;
    }
  return b;
}
// ships at sea that could reach a spot in a day or so, friends and enemies apart
void seaPower(int n, V2 p, float& mine, float& theirs) {
  mine = theirs = 0;
  float R = year() < 1920 ? 320.f : 450.f;
  for (auto& f : G.fleets) {
    bool foe = atWar(n, f.nat);
    if (!foe && !friendly(n, f.nat)) continue;
    if (std::fabs(f.p.y - p.y) > 60 || std::fabs(f.p.x - p.x) > 120) continue;
    float d = kmBetween(f.p, p);
    if (d < R) (foe ? theirs : mine) += fleetPower(f) * (1.2f - d / R);
  }
}
const vector<uint8_t>& seaShut(int n) {  // sea nodes an enemy fleet closes to our traffic
  static vector<vector<uint8_t>> all(MAXN);
  static vector<int> at(MAXN, -9);
  static uint32_t seed = 0;
  if (seed != G.seed) seed = G.seed, std::fill(at.begin(), at.end(), -9);
  auto& v = all[n];
  if ((int)v.size() == W.NN && at[n] >= 0 && G.tick >= at[n] && G.tick - at[n] < 8) return v;
  at[n] = G.tick;
  v.assign(W.NN, 0);
  if (!inWar(n)) return v;
  float R = year() < 1920 ? 320.f : 450.f;
  static vector<float> k;
  k.assign(W.NN, 0);
  bool any = false;
  for (auto& f : G.fleets) {
    bool foe = atWar(n, f.nat);
    if (foe) any = true;
  }
  if (!any) return v;
  for (auto& f : G.fleets) {
    bool foe = atWar(n, f.nat);
    if (!foe && !friendly(n, f.nat)) continue;
    float pw = fleetPower(f) * (foe ? 1 : -1.5f), r = R / W.kmPer(f.p.y);
    for (int s = W.NT; s < W.NN; s++) {
      V2 d = W.node[s] - f.p;
      if (std::fabs(d.x) > r || std::fabs(d.y) > r) continue;
      float l = len(d) / r;
      if (l < 1) k[s] += pw * (1.2f - l);
    }
  }
  for (int s = W.NT; s < W.NN; s++) v[s] = k[s] > .8f;
  return v;
}
// the way by water. Either end can be a port; enemy waters count as three times longer
bool seaRoute(int n, int from, int to, vector<int>& out, float* km) {
  static vector<float> g;
  static vector<int> fr, st;
  static int stamp = 0;
  if ((int)g.size() != W.NN) g.assign(W.NN, 0), fr.assign(W.NN, 0), st.assign(W.NN, 0), stamp = 0;
  out.clear();
  if (from < 0 || to < 0) return false;
  if (from == to) return true;
  const vector<uint8_t>* shut = n >= 0 ? &seaShut(n) : nullptr;
  stamp += 2;
  using Q = std::pair<float, int>;
  std::priority_queue<Q, vector<Q>, std::greater<Q>> h;
  g[from] = 0;
  st[from] = stamp;
  fr[from] = -1;
  h.push({0, from});
  while (!h.empty()) {
    int u = h.top().second;
    h.pop();
    if (st[u] == stamp + 1) continue;
    st[u] = stamp + 1;
    if (u == to) {
      if (km) *km = g[u];
      for (int c = to; c != from; c = fr[c]) out.push_back(c);
      std::reverse(out.begin(), out.end());
      return true;
    }
    for (auto& a : W.adj[u]) {
      int v = a.to;
      if (!W.edge[a.e].sea || st[v] == stamp + 1 || (v < W.NT && v != to)) continue;
      float k = g[u] + W.edge[a.e].km * (shut && (*shut)[v] ? 3 : 1);
      if (st[v] != stamp || k < g[v]) st[v] = stamp, g[v] = k, fr[v] = u, h.push({k, v});
    }
  }
  return false;
}
static bool sail(Fleet& f, V2 to, int n = -1) {
  if (wet(f.p, to) && len(to - f.p) < 40) {
    f.path.clear();
    f.goal = to;
    f.moving = true;
    return true;
  }
  int a = nodeNear(f.p), b = nodeNear(to);
  vector<int> p;
  if (a < 0 || b < 0 || !seaRoute(n, a, b, p)) return false;
  p.insert(p.begin(), a);
  vector<int> q;  // straighten it over open water
  V2 at = f.p;
  for (size_t i = 0; i < p.size();) {
    size_t j = i;
    for (size_t k = i + 1; k < p.size() && k < i + 9; k++)
      if (wet(at, W.node[p[k]])) j = k;
    if (j + 1 >= p.size() && wet(at, to)) break;
    q.push_back(p[j]);
    at = W.node[p[j]];
    if (wet(at, to)) break;
    i = j + 1;
  }
  f.path = q;
  f.goal = to;
  f.moving = true;
  return true;
}
string orderFleet(Fleet& f, V2 to) {
  if (!isSea(to)) return "Ships need water";
  return sail(f, to) ? "" : "No way there by sea";
}
static int portNear(int n, V2 p, bool own = false) {
  int b = -1;
  float bd = 1e9f;
  for (int t = 0; t < W.NT; t++)
    if (W.link[t].size() && (hold(t) == n || (!own && friendly(n, hold(t))))) {
      float d = len(W.node[t] - p) * (hold(t) == n ? 1 : 1.3f);
      if (d < bd) bd = d, b = t;
    }
  return b;
}
static int mainPort(int n) {
  int b = -1;
  float bs = -1;
  for (int t = 0; t < W.NT; t++)
    if (hold(t) == n && W.link[t].size()) {
      float s = W.town[t].pop * (1 + W.link[t].size() * .1f);
      if (s > bs) bs = s, b = t;
    }
  return b;
}
static string nth(int k) {
  int a = k % 10, b = k % 100;
  return std::to_string(k) + (b > 10 && b < 14 ? "th" : a == 1 ? "st" : a == 2 ? "nd" : a == 3 ? "rd" : "th");
}
static Fleet& addFleet(int n, float ships, int port) {
  Fleet f;
  f.id = G.uid++;
  f.nat = n;
  f.ships = ships;
  int k = 1;
  for (bool hit = true; hit;) {
    hit = false;
    for (auto& x : G.fleets)
      if (x.nat == n && x.no == k) hit = true, k++;
  }
  f.no = k;
  f.name = nth(k) + (ships >= 8 ? " Fleet" : ships >= 3 ? " Squadron" : " Flotilla");
  f.p = f.goal = offshore(port);
  f.home = port;
  G.fleets.push_back(f);
  return G.fleets.back();
}
void startFleets() {
  G.fleets.clear();
  G.landings.clear();
  int N = (int)G.nat.size();
  vector<vector<int>> ports(N);
  for (int t = 0; t < W.NT; t++)
    if (W.link[t].size()) ports[hold(t)].push_back(t);
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive || ports[n].empty()) {
      c.navy = 0;
      continue;
    }
    if (c.navy < .8f) continue;
    int k = clampv(int(c.navy / 12 + .6f), 1, 8);
    int far = 0;
    vector<int> pick{mainPort(n)};
    while ((int)pick.size() < k) {
      int b = -1;
      float bs = 0;
      for (int t : ports[n]) {
        float d = 1e9f;
        for (int q : pick) d = std::min(d, len(W.node[q] - W.node[t]));
        float home = len(W.node[t] - W.node[c.cap]);  // most of a navy stays in home waters, the rest watches far coasts
        if ((int)pick.size() * 5 < k * 3 && home > 170 && !far) continue;
        float s = std::min(d, 500.f) * std::sqrt(W.town[t].pop + .02f);
        if (s > bs) bs = s, b = t;
      }
      if (b < 0) {
        if ((int)pick.size() * 5 < k * 3 && far < 1) {
          far++;
          continue;
        }
        break;
      }
      pick.push_back(b);
    }
    float w = 0;
    for (size_t i = 0; i < pick.size(); i++) w += i ? 1 : 1.5f;
    for (size_t i = 0; i < pick.size(); i++) addFleet(n, c.navy * (i ? 1 : 1.5f) / w, pick[i]);
  }
}
static void loseShips(Fleet& f, float k) {
  k = std::min(k, f.ships);
  f.ships -= k;
  f.hurt += k;
  auto& n = G.nat[f.nat];
  n.navy = std::max(0.f, n.navy - k);
  n.shipsLost += k;
}
static string whereAt(V2 p) {
  int b = -1;
  float bd = 60;
  for (int t = 0; t < W.NT; t++)
    if (W.town[t].pop > .05f && len(W.node[t] - p) < bd) bd = len(W.node[t] - p), b = t;
  return b >= 0 ? "off " + W.town[b].name : string("on the open sea");
}
static string shipWord(float k) {
  int n = std::max(1, (int)std::lround(k));
  return std::to_string(n) + (n == 1 ? " warship" : " warships");
}
static void goHome(Fleet& f) {
  int t = portNear(f.nat, f.p);
  if (t >= 0) sail(f, offshore(t));
}
float hitShips(int by, V2 p, float R, float k) {  // bombs or missiles landing among ships
  float s = 0;
  for (auto& f : G.fleets)
    if (canHit(by, f.nat) && len(f.p - p) < R) {
      float l = std::min(f.ships, k * (.7f + .6f * rnd()));
      loseShips(f, l);
      f.org = std::max(0.f, f.org - .05f * k);
      s += l;
      break;
    }
  return s;
}
static void seaFights() {
  int F = (int)G.fleets.size();
  float R = year() < 1920 ? 70.f : year() < 1950 ? 150.f : 230.f;
  vector<float> hit(F, 0), en(F, 0);
  vector<int> foes(F, 0);
  vector<std::pair<int, int>> pr;
  for (int i = 0; i < F; i++)
    for (int j = 0; j < i; j++) {
      auto &a = G.fleets[i], &b = G.fleets[j];
      if (!atWar(a.nat, b.nat) || std::fabs(a.p.x - b.p.x) > 60 || std::fabs(a.p.y - b.p.y) > 60) continue;
      if (kmBetween(a.p, b.p) > R) continue;
      pr.push_back({i, j});
      foes[i]++, foes[j]++;
    }
  for (auto [i, j] : pr) {
    float a = fleetPower(G.fleets[i]), b = fleetPower(G.fleets[j]);
    hit[i] += b / foes[j], en[i] += b;
    hit[j] += a / foes[i], en[j] += a;
  }
  for (int i = 0; i < F; i++) {
    auto& f = G.fleets[i];
    if (!foes[i]) {
      if (f.fight && f.hurt > .5f && f.nat == G.player)
        say(f.name + " is out of the battle. " + shipWord(f.hurt) + " lost", 2, f.p, {f.nat});
      f.fight = false;
      f.hurt = 0;
      continue;
    }
    float me = fleetPower(f);
    if (!f.fight && !f.rest) {
      int o = -1;
      for (auto [a, b] : pr)
        if (a == i || b == i) o = a == i ? b : a;
      if (o >= 0 && !G.fleets[o].fight && (f.nat == G.player || G.fleets[o].nat == G.player || me + en[i] > 22))
        say(G.nat[f.nat].name + " and " + G.nat[G.fleets[o].nat].name + " are fighting at sea " + whereAt(f.p), 3, f.p,
            {f.nat, G.fleets[o].nat});
    }
    f.fight = true;
    loseShips(f, .0055f * hit[i]);
    f.org = std::max(0.f, f.org - .05f * hit[i] / (hit[i] + me + .1f));
    if (rnd() < .25f) G.booms.push_back({f.p + V2{(rnd() - .5f) * 2.2f, (rnd() - .5f) * 1.6f}, 1.1f, 1});
    bool out = f.org < .32f || (f.job != J_MANUAL && en[i] > me * 2.6f);
    if (out && !f.rest) {
      f.rest = true;
      f.escort = 0;
      goHome(f);
      if (f.nat == G.player) say(f.name + " broke off and is heading for port", 2, f.p, {f.nat});
    }
  }
  for (auto& f : G.fleets)
    if (f.ships < .35f && (f.nat == G.player || f.hurt > 2))
      say(G.nat[f.nat].name + "'s " + f.name + " has been sunk", f.nat == G.player ? 2 : 3, f.p, {f.nat});
  G.fleets.erase(std::remove_if(G.fleets.begin(), G.fleets.end(), [](const Fleet& f) { return f.ships < .35f; }), G.fleets.end());
}
void moveFleets() {
  float km = year() < 1946 ? 46.f : 60.f;
  bool war = !G.wars.empty();
  for (auto& f : G.fleets) {
    float left = km * (f.fight && !f.rest ? .25f : 1) / W.kmPer(f.p.y);
    while (f.moving && left > 1e-4f) {
      // cut corners across open water instead of zigzagging from node to node
      while (f.path.size() > 1 && len(W.node[f.path[1]] - f.p) < 90 && wet(f.p, W.node[f.path[1]])) f.path.erase(f.path.begin());
      if (f.path.size() == 1 && len(f.goal - f.p) < 60 && wet(f.p, f.goal)) f.path.clear();
      V2 q = f.path.empty() ? f.goal : W.node[f.path[0]], d = q - f.p;
      float l = len(d);
      if (l > .02f) f.ang = std::atan2(d.y, d.x);
      if (l <= left) {
        f.p = q;
        left -= l;
        if (f.path.empty())
          f.moving = false;
        else
          f.path.erase(f.path.begin());
      } else
        f.p = f.p + d * (left / l), left = 0;
    }
  }
  if (war) seaFights();
}
/* ---------- shells from the sea ---------- */
float navalGuns(int n, int town, V2 p) {  // help from ships lying off a coastal fight
  if (town < 0 || W.link[town].empty()) return 0;
  float s = 0;
  for (auto& f : G.fleets)
    if (!f.rest && (f.nat == n || (friendly(n, f.nat) && inWar(f.nat))) && len(f.p - p) < 20 && kmBetween(f.p, p) < 130)
      s += fleetPower(f);
  return std::min(.45f, s * .022f);
}
static void shelling() {
  for (auto& f : G.fleets) {
    if (f.moving || f.rest || f.fight || f.target < 0 || (f.job != J_SHELL && !f.escort)) continue;
    int t = f.target;
    if (!atWar(f.nat, hold(t)) || kmBetween(f.p, W.node[t]) > 130) continue;
    float k = std::min(1.6f, fleetPower(f) / 9);
    G.ts[t].hit = std::min(1.5f, G.ts[t].hit + .012f * k);
    if (G.ts[t].b[B_FORT] && rnd() < .004f * k) G.ts[t].b[B_FORT]--;
    for (auto& u : G.units)
      if (!u.dead && atWar(f.nat, u.nat) && len(u.p - W.node[t]) < 1.8f) {
        float c = u.dug ? .6f : 1, m = unitMen(u);
        u.org = std::max(.05f, u.org - .006f * k * c);
        u.hp = std::max(.1f, u.hp - .0005f * k * c);
        G.nat[u.nat].lost += m - unitMen(u);
      }
    if (rnd() < .2f * k) G.booms.push_back({W.node[t] + V2{(rnd() - .5f) * 1.2f, (rnd() - .5f) * 1.2f}, .9f, 1});
  }
}

/* ---------- landings ---------- */
int seaLift(int n) {  // brigades that can be carried at once
  float k = G.nat[n].navy;
  return k < .8f ? 0 : std::min(30, 1 + int(k * .55f));
}
int liftUsed(int n) {
  int k = 0;
  for (auto& l : G.landings)
    if (l.nat == n) k += (int)l.units.size();
  return k;
}
bool embarked(int unit) {
  for (auto& l : G.landings)
    if (std::count(l.units.begin(), l.units.end(), unit)) return true;
  return false;
}
static int farEnd(const Unit& u) { return W.edge[u.e].a == u.a ? W.edge[u.e].b : W.edge[u.e].a; }
static bool afloat(const Unit& u) { return u.a >= W.NT || (u.e >= 0 && W.edge[u.e].sea); }
string planLanding(int n, vector<int> ids, int town, bool escort) {
  if (town < 0 || W.link[town].empty()) return "Ships can't land there. Pick a town on the coast";
  int foe = hold(town);
  if (!atWar(n, foe)) return "You are not at war with " + G.nat[foe].name;
  int room = seaLift(n) - liftUsed(n);
  if (seaLift(n) < 1) return "You have no ships to carry anyone";
  if (room < 1) return "Every transport is already in use";
  vector<Unit*> l;
  for (int i : ids)
    if (auto* u = unitById(i))
      if (u->nat == n && !u->dead && !u->fight && !afloat(*u) && !embarked(i)) l.push_back(u);
  if (l.empty()) return "Pick brigades that are on land and not fighting";
  std::sort(l.begin(), l.end(), [&](Unit* a, Unit* b) { return a->org * a->hp > b->org * b->hp; });
  if ((int)l.size() > room) l.resize(room);
  V2 mid;
  for (auto* u : l) mid = mid + u->p * (1.f / l.size());
  // the port everyone can reach soonest
  vector<std::pair<float, int>> c;
  for (int t = 0; t < W.NT; t++)
    if (W.link[t].size() && friendly(n, hold(t))) c.push_back({len(W.node[t] - mid) + len(W.node[t] - W.node[town]) * .15f, t});
  std::sort(c.begin(), c.end());
  int port = -1;
  vector<int> way;
  float km = 0;
  for (size_t i = 0; i < c.size() && i < 14 && port < 0; i++) {
    if (!route(n, l[0]->a, c[i].second, way, true)) continue;
    if (seaRoute(n, c[i].second, town, way, &km)) port = c[i].second;
  }
  if (port < 0) return "None of your ports can reach it by sea";
  Landing L;
  L.id = G.uid++;
  L.nat = n;
  L.port = port;
  L.town = town;
  L.since = G.tick;
  L.escort = escort;
  for (auto* u : l) {
    if (u->a == port && u->e < 0)
      u->path.clear();
    else if (!orderTown(*u, port, true))
      continue;
    u->mode = MANUAL;
    L.units.push_back(u->id);
  }
  if (L.units.empty()) return "They can't reach " + W.town[port].name;
  G.landings.push_back(L);
  return "";
}
static void callEscort(Landing& L) {
  vector<std::pair<float, Fleet*>> c;
  for (auto& f : G.fleets)
    if (f.nat == L.nat && !f.rest && !f.fight && f.org > .5f && !f.escort) c.push_back({len(f.p - W.node[L.port]), &f});
  std::sort(c.begin(), c.end(), [](auto& a, auto& b) { return a.first < b.first; });
  float a, b, have = 0;
  seaPower(L.nat, W.node[L.town], a, b);
  int k = 0;
  for (auto& [d, f] : c) {
    if (k >= 4 || (k && have > b * 1.6f + 4)) break;
    f->escort = L.id;
    f->target = L.town;
    if (!sail(*f, offshore(L.town))) {
      f->escort = 0;
      continue;
    }
    have += fleetPower(*f);
    k++;
  }
}
void endLanding(int id, bool back) {
  for (auto& L : G.landings)
    if (L.id == id) {
      for (int i : L.units)
        if (auto* u = unitById(i)) {
          if (u->nat != G.player) u->mode = ATTACK;
          if (!back) continue;
          if (!afloat(*u)) {
            u->path.clear();
            continue;
          }
          vector<int> p;
          int from = u->a;
          if (u->e >= 0) {
            int o = farEnd(*u);
            if (o < W.NT && !friendly(u->nat, hold(o)))
              u->a = o, u->t = 1 - u->t, from = farEnd(*u);
            else
              from = o;
          }
          int port = friendly(u->nat, hold(L.port)) ? L.port : portNear(u->nat, u->p);
          if (port >= 0 && (from == port || seaRoute(u->nat, from, port, p))) u->path = p, u->stop = 1;
        }
    }
  for (auto& f : G.fleets)
    if (f.escort == id) f.escort = 0, f.target = -1;
  G.landings.erase(std::remove_if(G.landings.begin(), G.landings.end(), [&](const Landing& l) { return l.id == id; }),
                   G.landings.end());
}
void landingsTick() {
  for (size_t k = 0; k < G.landings.size(); k++) {
    auto& L = G.landings[k];
    auto& us = L.units;
    us.erase(std::remove_if(us.begin(), us.end(), [](int i) { return !unitById(i); }), us.end());
    const string& at = W.town[L.town].name;
    float days = (G.tick - L.since) / float(TICKS);
    bool mine = L.nat == G.player;
    bool foe = atWar(L.nat, hold(L.town)), ours = friendly(L.nat, hold(L.town));
    if (us.empty()) {
      if (mine || hold(L.town) == G.player)
        say("The landing at " + at + " was wiped out", mine ? 2 : 1, W.node[L.town], {L.nat, hold(L.town)});
      endLanding(L.id, false), k--;
      continue;
    }
    if (!foe && !(ours && L.phase == 2)) {
      if (mine) say("The landing at " + at + " was called off", 0, W.node[L.town], {L.nat});
      endLanding(L.id, true), k--;
      continue;
    }
    if (L.phase == 0) {
      int here = 0;
      for (int i : us) {
        auto* u = unitById(i);
        bool ok = u->a == L.port && u->e < 0;
        here += ok;
        if (!ok && u->path.empty() && u->e < 0 && !u->fight) orderTown(*u, L.port, true);
      }
      if (!friendly(L.nat, hold(L.port)) || days > 25) {
        endLanding(L.id, false), k--;
        continue;
      }
      if (here == (int)us.size() || (days > (mine ? 18 : 9) && here * 2 >= (int)us.size() && here)) {
        us.erase(std::remove_if(us.begin(), us.end(),
                                [&](int i) {
                                  auto* u = unitById(i);
                                  bool away = u->a != L.port || u->e >= 0;
                                  if (away && !mine) u->mode = ATTACK;
                                  return away;
                                }),
                 us.end());
        L.phase = 1;
        L.since = G.tick;
        if (L.escort) callEscort(L);
        if (mine) say("The landing force is loading at " + W.town[L.port].name, 0, W.node[L.port], {L.nat});
      }
    } else if (L.phase == 1) {
      float need = (year() < 1950 ? 3.f : 1.5f) + us.size() * (year() < 1950 ? .4f : .25f);
      L.done = std::min(1.f, days / need);
      if (days < need) continue;
      bool wait = false, near = false;
      for (auto& f : G.fleets)
        if (f.escort == L.id) {
          wait = true;
          near |= kmBetween(f.p, W.node[L.town]) < 220 && !f.fight;
        }
      if (wait && !near && days < need + 14) continue;
      vector<int> p;
      if (!seaRoute(L.nat, L.port, L.town, p)) {
        endLanding(L.id, false), k--;
        continue;
      }
      for (int i : us) {
        auto* u = unitById(i);
        u->path = p;
        u->stop = 1;
        u->rest = false;
        u->dug = false;
        u->org = std::max(u->org, .75f);
      }
      L.phase = 2;
      L.since = G.tick;
      if (mine) say("The landing force has sailed for " + at, 0, W.node[L.port], {L.nat});
    } else {
      int sea = 0, back = 0, ashore = 0;
      bool beach = false;
      for (int i : us) {
        auto* u = unitById(i);
        if (!afloat(*u)) {
          (u->a == L.town ? ashore : back)++;
          continue;
        }
        sea++;
        beach |= u->fight == 2;
        if (u->path.empty() && u->e >= 0 && farEnd(*u) == L.town && !ours &&
            (u->org < .2f || u->t >= .999f || u->rest || u->stop < .99f)) {
          // thrown back: turn the boats around
          vector<int> p;
          int s = u->a;
          u->a = L.town;
          u->t = 1 - u->t;
          u->stop = 1;
          u->rest = true;
          if (s != L.port && seaRoute(L.nat, s, L.port, p)) u->path = p;
        }
      }
      if (beach && !L.told) {
        L.told = true;
        say(G.nat[L.nat].name + " is storming the beaches at " + at, 3, W.node[L.town], {L.nat, hold(L.town)});
      }
      if (ours && ashore) {
        press(P_LAND, L.nat, G.ts[L.town].legal, L.town);
        say(G.nat[L.nat].name + " has landed at " + at, mine ? 1 : 3, W.node[L.town], {L.nat, G.ts[L.town].legal});
        for (int i : us)
          if (auto* u = unitById(i)) u->org = std::max(u->org, .45f);
        endLanding(L.id, false), k--;
      } else if (!sea && !ashore) {
        say("The landing at " + at + " was beaten back", mine ? 2 : 0, W.node[L.town], {L.nat, hold(L.town)});
        endLanding(L.id, false), k--;
      } else if (days > 70)
        endLanding(L.id, true), k--;
    }
  }
}
void aiLanding(int n, vector<Unit*>& idle, bool front) {
  auto& N = G.nat[n];
  if (N.kind || N.sit > G.day() || n == G.player) return;
  int room = std::min(10, seaLift(n) - liftUsed(n)), now = 0;
  for (auto& l : G.landings) now += l.nat == n;
  if (room < 2 || now >= (N.navy > 40 ? 3 : N.navy > 15 ? 2 : 1)) return;
  float own = N.navy, en = 0;
  for (int j = 0; j < (int)G.nat.size(); j++)
    if (atWar(n, j))
      en += G.nat[j].navy;
    else if (j != n && G.nat[j].alive && friendly(n, j) && inWar(j))
      own += G.nat[j].navy * .4f;
  if (own < en * .8f) return;  // never sail an army past a stronger navy
  if (rnd() > (front ? (N.navy > 15 ? .06f : .02f) : .2f)) return;
  int need = std::min(room, 3);
  vector<Unit*> can;
  for (auto* u : idle)
    if (u->path.empty() && u->e < 0 && u->a < W.NT && u->org > .8f && u->hp > .7f && !u->fight) can.push_back(u);
  if ((int)can.size() < need + (front ? 4 : 0)) return;
  auto& shut = seaShut(n);
  Unit* lead = can[rint_((int)can.size())];
  bool old = year() < 1950;
  float reach = N.navy > 15 ? (old ? 4200.f : 14000.f) : N.navy > 8 ? (old ? 1300.f : 2500.f) : 900.f, bs = 0;
  int b = -1;
  for (int k = 0; k < 260; k++) {
    int t = rint_(W.NT);
    if (W.link[t].empty() || !atWar(n, hold(t)) || G.nat[hold(t)].sit > G.day() || shut[W.link[t][0]]) continue;
    float d = kmBetween(W.node[t], lead->p);
    if (d > reach) continue;
    float def = 0;
    for (auto& u : G.units)
      if (!u.dead && atWar(n, u.nat) && len(u.p - W.node[t]) < 5) def += unitDef(u) * (len(u.p - W.node[t]) < 1.5f ? 1 : .4f);
    float s = (.35f + std::sqrt(W.town[t].pop) + (G.nat[hold(t)].cap == t ? 1.f : 0) +
               (G.ts[t].core == n || friendly(n, G.ts[t].core) ? .8f : 0)) /
              (1 + def / 70) / (1 + d / 600) * (.7f + .6f * rnd());
    if (s > bs) bs = s, b = t;
  }
  if (b < 0) return;
  std::sort(can.begin(), can.end(), [&](Unit* x, Unit* y) { return len(x->p - lead->p) < len(y->p - lead->p); });
  vector<int> ids;
  for (auto* u : can)
    if ((int)ids.size() < room && len(u->p - lead->p) < 60) ids.push_back(u->id);
  if ((int)ids.size() < need) return;
  float force = 0, def = 0;
  for (int i : ids) force += unitAtk(*unitById(i));
  for (auto& u : G.units)
    if (!u.dead && atWar(n, u.nat) && len(u.p - W.node[b]) < 5) def += unitDef(u);
  if (force < def * 1.3f) return;
  vector<int> way;
  int from = -1;
  float bd = 1e9f;
  for (int t = 0; t < W.NT; t++)
    if (W.link[t].size() && friendly(n, hold(t)) && len(W.node[t] - lead->p) < bd) bd = len(W.node[t] - lead->p), from = t;
  if (from < 0 || !seaRoute(n, from, b, way)) return;
  for (int v : way)
    if (v >= W.NT && shut[v]) return;
  planLanding(n, ids, b, true);
}

/* ---------- admirals ---------- */
static void admiral(Fleet& f) {
  auto& N = G.nat[f.nat];
  bool own = f.nat == G.player;
  if (f.rest) {
    if (f.org > .85f)
      f.rest = false;
    else if (!f.moving && portNear(f.nat, f.p) >= 0 && kmBetween(offshore(portNear(f.nat, f.p)), f.p) > 40)
      goHome(f);
    return;
  }
  if (own && f.job == J_MANUAL) return;
  if (f.escort || f.fight) return;
  if (f.org < .5f) {
    f.rest = true;
    goHome(f);
    return;
  }
  FleetJob j = own ? f.job : J_AUTO;
  if (!inWar(f.nat)) {
    if (j == J_AUTO && f.home >= 0 && hold(f.home) == f.nat && !f.moving && kmBetween(f.p, offshore(f.home)) > 60)
      sail(f, offshore(f.home));
    return;
  }
  float me = fleetPower(f);
  auto stand = [&](int t) {
    f.target = t;
    V2 o = offshore(t);
    if (kmBetween(f.p, o) > 30 && !(f.moving && len(f.goal - o) < 1)) return sail(f, o);
    return true;
  };
  if (j == J_SHELL || j == J_BLOCKADE) {
    if (f.target >= 0 && !atWar(f.nat, hold(f.target))) f.target = -1;
    if (f.target >= 0) {
      stand(f.target);
      return;
    }
  }
  float far = j == J_GUARD ? 700.f : N.navy > 30 ? (year() < 1945 ? 3500.f : 7000.f) : N.navy > 10 ? 2200.f : 1200.f;
  V2 base = f.home >= 0 && hold(f.home) == f.nat ? W.node[f.home] : f.p;
  // someone we can beat
  Fleet* foe = nullptr;
  float bs = 0;
  if (j == J_AUTO || j == J_HUNT || j == J_GUARD)
    for (auto& o : G.fleets)
      if (atWar(f.nat, o.nat)) {
        float d = kmBetween(j == J_GUARD ? base : f.p, o.p), a, b;
        if (d > far || kmBetween(base, o.p) > far) continue;
        seaPower(o.nat, o.p, a, b);
        if (me * 1.05f < a && j != J_HUNT) continue;
        float s = (j == J_AUTO ? .8f : 2.f) / (300 + d);
        if (s > bs) bs = s, foe = &o;
      }
  int port = -1;
  if (j != J_GUARD && j != J_HUNT)
    for (int e : enemiesOf(f.nat)) {
      if (G.nat[e].sit > G.day()) continue;
      int t = f.target >= 0 && hold(f.target) == e && W.link[f.target].size() ? f.target : mainPort(e);
      if (t < 0) continue;
      float d = kmBetween(f.p, W.node[t]), a, b;
      if (d > far * 1.5f || kmBetween(base, W.node[t]) > far) continue;
      seaPower(e, W.node[t], a, b);
      if (a > me * .8f) continue;
      for (auto& o : G.fleets)
        if (&o != &f && o.nat == f.nat && o.target == t) d += 900;
      float s = (f.target == t ? 1.3f : 1.f) * (1 + std::min(1.f, power(e) / 400)) / (900 + d);
      if (s > bs) bs = s, port = t, foe = nullptr;
    }
  if (foe) {
    f.target = -1;
    V2 g = foe->p;
    if (!f.moving || len(f.goal - g) > 6) sail(f, isSea(g) ? g : offshore(portNear(foe->nat, g)));
  } else if (port >= 0)
    stand(port);
  else {
    f.target = -1;
    int h = f.home >= 0 && hold(f.home) == f.nat ? f.home : mainPort(f.nat);
    if (h >= 0 && kmBetween(f.p, offshore(h)) > 60 && !f.moving) sail(f, offshore(h));
  }
}
void navyTick() {  // called every tick, does its thinking spread over the day
  moveFleets();
  shelling();
  landingsTick();
  int h = G.tick % TICKS;
  for (size_t i = 0; i < G.fleets.size(); i++) {
    auto& f = G.fleets[i];
    if (!f.fight) {
      bool port = false;
      if (f.org < 1 && !f.moving) {
        int t = portNear(f.nat, f.p);
        port = t >= 0 && kmBetween(W.node[t], f.p) < 90;
      }
      if (port) f.org = std::min(1.f, f.org + .010f);
    }
    if ((int)i % TICKS == h && !(G.freeze && f.nat != G.player)) admiral(f);
  }
  if (h) return;
  int N = (int)G.nat.size();
  vector<float> sum(N, 0);
  G.fleets.erase(std::remove_if(G.fleets.begin(), G.fleets.end(), [](const Fleet& f) { return !G.nat[f.nat].alive; }),
                 G.fleets.end());
  // aircraft hunt ships near their bases
  if (year() >= 1935 && !G.wars.empty())
    for (auto& f : G.fleets) {
      if (!inWar(f.nat)) continue;
      float k = 0;
      for (auto& s : G.squads)
        if ((s.kind == 1 || s.kind == 3) && s.base >= 0 && s.mission != M_IDLE && atWar(s.nat, f.nat) &&
            kmBetween(W.node[s.base], f.p) < 650)
          k += s.planes * s.ready;
      if (k > 0) {
        loseShips(f, std::min(.006f * f.ships + .01f, k * .0007f));
        f.org = std::max(0.f, f.org - std::min(.05f, k * .0005f));
      }
    }
  for (auto& f : G.fleets) sum[f.nat] += f.ships;
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    float d = c.navy - sum[n];
    if (d < -.02f) {
      float k = c.navy / std::max(.01f, sum[n]);
      for (auto& f : G.fleets)
        if (f.nat == n) f.ships *= k;
    } else if (d >= .5f) {  // ships from the yards join whoever is in port
      Fleet* b = nullptr;
      for (auto& f : G.fleets)
        if (f.nat == n && !f.moving && !f.fight && f.ships < 30) {
          int t = portNear(n, f.p, true);
          if (t >= 0 && kmBetween(W.node[t], f.p) < 90 && (!b || f.ships < b->ships)) b = &f;
        }
      if (b)
        b->ships += d;
      else if (d >= (sum[n] > 0 ? 3 : 1)) {
        int t = mainPort(n);
        if (t >= 0) addFleet(n, d, t);
      }
    }
    // how much of the coast is closed
    c.block = 0;
    if (!inWar(n)) continue;
    auto& shut = seaShut(n);
    float all = 0, cl = 0;
    for (int t = 0; t < W.NT; t++)
      if (hold(t) == n && W.link[t].size()) {
        float p = W.town[t].pop + .01f;
        bool x = true;
        for (int s : W.link[t]) x &= shut[s] > 0;
        all += p;
        if (x) cl += p;
      }
    c.block = all > 0 ? cl / all : 0;
  }
}
void splitFleet(int id) {
  auto* f = fleetById(id);
  if (!f || f->ships < 2) return;
  float h = f->ships / 2;
  f->ships -= h;
  int port = f->home >= 0 ? f->home : 0;
  Fleet x = *f;
  auto& g = addFleet(x.nat, h, port);
  g.p = x.p + V2{.8f, .5f};
  if (!isSea(g.p)) g.p = x.p;
  g.goal = g.p;
  g.org = x.org;
  g.job = x.job;
}
void mergeFleets(const vector<int>& ids) {
  Fleet* a = nullptr;
  for (int i : ids) {
    auto* f = fleetById(i);
    if (!f) continue;
    if (!a) {
      a = f;
      continue;
    }
    if (f->nat != a->nat || kmBetween(f->p, a->p) > 200) continue;
    a->org = (a->org * a->ships + f->org * f->ships) / (a->ships + f->ships);
    a->ships += f->ships;
    f->ships = 0;
  }
  G.fleets.erase(std::remove_if(G.fleets.begin(), G.fleets.end(), [](const Fleet& f) { return f.ships <= 0; }), G.fleets.end());
}
