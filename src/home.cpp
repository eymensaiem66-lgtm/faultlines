// Running a country: budget, factories, politics and the supply network.
#include "game.h"
#include <queue>
vector<SupplyLine> supplyLines;
constexpr float SK = .12f, MK = .16f;
float templateCost(const Template& t) {
  float m = 0;
  for (uint8_t b : t.bns) m += .5f + BN[b].men / 1400;
  return m;
}
static const float eqBase[8] = {1, 1, 1, 1, 1, 1, 1, 1};

/* ---------- supply: factory -> depot -> brigade, along real roads you can cut ---------- */
static vector<float> c1, c2;
static vector<int> f1, f2, e1, e2;
static bool openEdge(int n, int e) {
  auto& x = W.edge[e];
  if (x.sea) return true;
  if (!friendly(n, hold(x.a)) || !friendly(n, hold(x.b))) return false;
  for (float t : {.2f, .4f, .6f, .8f}) {
    int c = W.cell(along(x, false, t));
    if (c >= 0 && G.own[c] != SEA && !friendly(n, G.own[c])) return false;
  }
  return true;
}
static const vector<uint8_t>* shutNow;
static void flood(int n, const vector<std::pair<float, int>>& src, vector<float>& c, vector<int>& f, vector<int>& fe, bool sea,
                  float cap) {
  c.assign(W.NN, 1e9f);
  f.assign(W.NN, -1);
  fe.assign(W.NN, -1);
  using Q = std::pair<float, int>;
  std::priority_queue<Q, vector<Q>, std::greater<Q>> h;
  for (auto& s : src)
    if (s.first < c[s.second]) c[s.second] = s.first, h.push(s);
  while (!h.empty()) {
    auto [k, u] = h.top();
    h.pop();
    if (k > c[u] + .01f || k > cap) continue;
    float hu = u < W.NT && G.ts[u].hit > .2f ? 3 : 1;
    for (auto& a : W.adj[u]) {
      auto& e = W.edge[a.e];
      float w;
      if (e.sea) {
        if (!sea || (*shutNow)[std::max(u, a.to)]) continue;
        w = e.km * .1f + (u < W.NT || a.to < W.NT ? 230 : 0);
      } else
        w = e.km * (e.rail ? .34f : e.lvl == 2 ? .8f : e.lvl ? 1 : 3) * hu * (1 + W.town[a.to].rough * .4f);
      if (k + w >= c[a.to] || (a.to < W.NT && !friendly(n, hold(a.to)))) continue;
      if (!openEdge(n, a.e)) continue;
      c[a.to] = k + w;
      f[a.to] = u;
      fe[a.to] = a.e;
      h.push({k + w, a.to});
    }
  }
}
void supplyNet(int n) {
  auto& N = G.nat[n];
  bool sea = true;
  shutNow = &seaShut(n);
  vector<std::pair<float, int>> A, B;
  bool any = false;
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    if (s.hold == n) {
      if (t == N.cap || W.town[t].factory || s.b[B_FACTORY] || (N.kind && s.legal == n)) A.push_back({0, t}), any = true;
    } else if (s.b[B_DEPOT] && friendly(n, s.hold) && inWar(n))
      B.push_back({140, t});
  }
  if (!any)
    for (int t = 0; t < W.NT; t++)
      if (G.ts[t].hold == n) {
        A.push_back({60, t});
        break;
      }
  flood(n, A, c1, f1, e1, sea, 9000);
  for (int t = 0; t < W.NT; t++)
    if (G.ts[t].hold == n && G.ts[t].b[B_DEPOT] && c1[t] < 1e8f) B.push_back({25 + c1[t] * .1f, t});
  for (auto& a : A) B.push_back({40, a.second});
  flood(n, B, c2, f2, e2, sea, 1500);
  // troops clearing an enemy town are fed along the road they came in on
  for (auto& u : G.units) {
    int t = u.a;
    if (u.nat != n || u.dead || u.e >= 0 || t >= W.NT || friendly(n, hold(t)) || c2[t] < 1e8f) continue;
    for (auto& a : W.adj[t]) {
      auto& e = W.edge[a.e];
      if (e.sea || c2[a.to] > 1e8f) continue;
      bool ok = true;
      for (float q : {.3f, .6f}) {
        int c = W.cell(along(e, false, e.a == t ? 1 - q : q));  // measured from the friendly end
        if (c >= 0 && G.own[c] != SEA && !friendly(n, G.own[c])) ok = false;
      }
      float k = c2[a.to] + e.km * 1.3f;
      if (ok && k < c2[t]) c2[t] = k, f2[t] = a.to, e2[t] = a.e;
    }
  }
  std::map<std::pair<int, int>, int> use;
  bool show = n == G.player;
  auto trace = [&](int p, vector<int>& f, vector<int>& fe, vector<int>* path) {
    int g = 0;
    while (f[p] >= 0 && g++ < 500) {
      if (show) use[{f[p], p}]++;
      if (path) path->push_back(p);
      p = f[p];
    }
    if (path) std::reverse(path->begin(), path->end());
    return p;
  };
  std::unordered_map<int, int> inc;
  for (auto& c : G.convoys)
    if (c.nat == n && !c.dead) inc[c.unit]++;
  for (auto& u : G.units) {
    if (u.nat != n || u.dead) continue;
    int at = u.a;
    if (u.e >= 0) {
      int b = W.edge[u.e].a == u.a ? W.edge[u.e].b : W.edge[u.e].a;
      if (b < W.NN && c2[b] < c2[u.a]) at = b;
      int c = W.cell(u.p);
      (void)c;
    }
    if (u.a >= W.NT) {
      u.cutoff = false;
      u.supKm = 400;
      continue;
    }
    u.supKm = c2[at];
    u.cutoff = c2[at] > 1e8f;
    if (u.cutoff) {
      u.homeDepot = -1;
      continue;
    }
    vector<int> path;
    int d = trace(at, f2, e2, &path);
    u.homeDepot = d;
    if (show && c1[d] < 1e8f && c1[d] > 0) trace(d, f1, e1, nullptr);
    if (!inWar(n) && n != G.player) continue;
    float need = 0;
    for (uint8_t b : u.bns) need += BN[b].need[1];
    if (u.sup + inc[u.id] * .45f < .8f && inc[u.id] < 3 && N.stock[SHELL] > need) {
      Convoy c;
      c.id = G.uid++;
      c.nat = n;
      c.unit = u.id;
      c.depot = d;
      c.load = .45f;
      c.a = d;
      c.path = path;
      c.p = W.node[d];
      N.stock[SHELL] -= need * 1.8f;
      N.used[SHELL] += need * 1.8f;
      G.convoys.push_back(c);
    }
  }
  if (show) {
    supplyLines.clear();
    for (auto& [k, v] : use) {
      int e = -1;
      for (auto& a : W.adj[k.first])
        if (a.to == k.second && (e < 0 || W.edge[a.e].km < W.edge[e].km)) e = a.e;
      if (e >= 0) supplyLines.push_back({k.first, k.second, e, v});
    }
  }
}
void logistics() {
  for (auto& c : G.convoys) {
    auto* u = unitById(c.unit);
    auto& N = G.nat[c.nat];
    if (!u) {
      N.stock[SHELL] += 20;
      c.dead = true;
      continue;
    }
    float left = 60 * (1 + .1f * N.tech[4]) * (N.stock[TRUCK] > 0 ? 1 : .6f);
    while (left > 0 && !c.dead) {
      if (c.e < 0) {
        if (c.path.empty()) {
          u->sup = std::min(1.f, u->sup + c.load);
          c.dead = true;
          break;
        }
        int b = c.path[0];
        c.path.erase(c.path.begin());
        c.e = -1;
        for (auto& a : W.adj[c.a])
          if (a.to == b && (c.e < 0 || W.edge[a.e].km < W.edge[c.e].km)) c.e = a.e;
        if (c.e < 0) {
          c.dead = true;
          break;
        }
        c.t = 0;
        c.rail = W.edge[c.e].rail;
      }
      auto& e = W.edge[c.e];
      float v = e.sea ? 4 : c.rail ? 2.2f : e.lvl ? 1 : .5f, d = e.km * (1 - c.t) / v;
      if (left >= d) {
        left -= d;
        c.a = e.a == c.a ? e.b : e.a;
        c.e = -1;
      } else {
        c.t += left * v / e.km;
        left = 0;
      }
    }
    if (c.dead) continue;
    if (c.e >= 0 && W.edge[c.e].sea && G.tick % 3 == 0 && seaShut(c.nat)[std::max(W.edge[c.e].a, W.edge[c.e].b)] && rnd() < .5f) {
      c.dead = true;
      if (c.nat == G.player && rnd() < .3f) say("A supply ship was sunk", 2, c.p, {c.nat});
      continue;
    }
    if (c.e >= 0) {
      auto& e = W.edge[c.e];
      bool f = e.a == c.a;
      c.p = along(e, c.rail, f ? c.t : 1 - c.t, &c.ang);
      if (!f) c.ang += 3.14159f;
    } else
      c.p = W.node[c.a];
    int q = W.cell(c.p);
    if (q >= 0 && G.own[q] != SEA && atWar(c.nat, G.own[q])) {
      c.dead = true;
      N.stock[TRUCK] = std::max(0.f, N.stock[TRUCK] - 15);
      G.booms.push_back({c.p, 1, 1});
      if (c.nat == G.player && rnd() < .3f) say("A supply convoy was ambushed", 2, c.p, {c.nat});
    }
  }
  G.convoys.erase(std::remove_if(G.convoys.begin(), G.convoys.end(), [](const Convoy& c) { return c.dead; }), G.convoys.end());
  for (auto& u : G.units) {
    if (u.dead) continue;
    bool w = inWar(u.nat), pl = u.nat == G.player;
    auto& N = G.nat[u.nat];
    float ts = 1 + .1f * N.tech[4];
    if (w || pl) {
      u.sup -= u.fight ? .018f : u.vx > 0 ? .0055f : .0028f;
      float ease = clampv(1.2f - u.supKm / (700 * ts), 0.f, 1.f);
      if (!u.cutoff && N.stock[SHELL] > 20 && u.sup < .9f) {
        float g = (.004f + .008f * ease);
        u.sup += g;
        N.stock[SHELL] -= g * 60;
      }
      if (!u.cutoff && G.freeAll && pl) u.sup = 1;
      u.sup = clampv(u.sup, 0.f, 1.f);
    } else
      u.sup = 1;
    if (!u.fight) {
      float k = .15f + .85f * std::min(1.f, u.sup * 2);
      u.org = std::min(1.f, u.org + (u.vx > 0 ? .0022f : .0065f) * k * ts);
      if (u.vx <= 0 && u.path.empty()) {
        if (!u.dug && u.org > .7f) u.dug = true;
      } else
        u.dug = false;
      if (u.rest && u.org > .55f) u.rest = false;
      if (u.hp < 1 && u.sup > .3f && !u.cutoff && N.men > .5f) {
        float h = std::min(1 - u.hp, .0032f);
        float need[EQN] = {};
        for (uint8_t b : u.bns) {
          need[RIFLE] += BN[b].need[0];
          need[TRUCK] += BN[b].need[2];
          need[AFV] += BN[b].need[3];
          need[TANK] += BN[b].need[4];
          need[GUN] += BN[b].need[5];
          need[AA] += BN[b].need[6];
          need[DRONE] += BN[b].need[7];
        }
        float ok = 1;
        for (int i = 0; i < EQN; i++)
          if (need[i] > 0 && i != DRONE && eqOK(i)) ok = std::min(ok, N.stock[i] / (need[i] * h + .001f));
        if (G.freeAll && pl) ok = 1;
        ok = clampv(ok, .12f, 1.f);
        h *= ok;
        for (int i = 0; i < EQN; i++) {
          N.stock[i] = std::max(0.f, N.stock[i] - need[i] * h);
          N.used[i] += need[i] * h;
        }
        u.hp += h;
        N.men -= unitMen(u) / 1000 * h / std::max(.1f, u.hp);
        u.xp = std::max(0.f, u.xp - h * .5f);
      }
    } else
      u.xp = std::min(1.f, u.xp + .0006f);
    if (u.sup <= 0) {
      u.org = std::max(0.f, u.org - .006f);
      u.hp -= .0012f;
      if (u.hp < .08f) {
        u.dead = true;
        if (pl) say(u.name + " collapsed without supplies", 2, u.p, {u.nat});
      }
    }
  }
  for (auto& s : G.ts)
    if (s.siege > 0) s.siege = std::max(0.f, s.siege - .25f);
  for (auto& s : G.ts)
    if (s.hit > 0) s.hit = std::max(0.f, s.hit - .004f);
}

/* ---------- the air war ---------- */
void airWar() {
  float dt = 1;
  for (auto& q : G.squads) {
    auto& N = G.nat[q.nat];
    q.ready = std::min(1.f, q.ready + .012f * (q.kind == 3 ? .6f : 1));
    if (q.base < 0) {
      for (int t = 0; t < W.NT; t++)
        if (G.ts[t].hold == q.nat && (G.ts[t].b[B_AIRBASE] || t == N.cap)) {
          q.base = t;
          break;
        }
      q.ready = std::min(q.ready, .2f);
      continue;
    }
    if (q.planes < 12 && N.stock[JET] > .02f) {
      q.planes += .02f;
      N.stock[JET] -= .02f;
    }
    if (q.planes < 2 || q.ready < .95f || q.mission == M_IDLE || q.mission == M_PATROL ||
        (N.oil < 1 && !(G.freeAll && q.nat == G.player)))
      continue;
    V2 b = W.node[q.base];
    float R = sqRange(q.kind) / W.kmPer(b.y);
    int tg = -1;
    V2 to{};
    if (q.mission == M_CAS) {
      float bd = R;
      for (auto& x : G.battles)
        if (friendly(q.nat, x.A.nat) || friendly(q.nat, x.D.nat)) {
          float d = len(x.p - b);
          if (d < bd) bd = d, to = x.p, tg = x.id;
        }
    } else if (q.mission == M_STRIKE && q.target >= 0) {
      if (atWar(q.nat, hold(q.target)) && len(W.node[q.target] - b) < R)
        tg = q.target, to = W.node[tg];
      else
        q.target = -1;
    } else if (q.mission == M_INTERDICT) {
      float bd = R;
      for (auto& c : G.convoys)
        if (atWar(q.nat, c.nat)) {
          float d = len(c.p - b);
          if (d < bd) bd = d, to = c.p, tg = c.id;
        }
    }
    if (tg < 0) continue;
    Flight f;
    f.id = G.uid++;
    f.nat = q.nat;
    f.sq = q.id;
    f.from = f.p = b;
    f.to = to;
    f.kind = q.kind;
    f.mission = q.mission;
    f.target = tg;
    V2 d = to - b;
    f.ang = std::atan2(d.y, d.x);
    q.ready = 0;
    N.oil = std::max(0.f, N.oil - .12f * q.planes / 12);
    G.flights.push_back(f);
  }
  missiles();
  for (auto& f : G.flights) {
    if (f.kind >= 10) continue;
    float v = f.kind == 2 ? 230 : 900;
    float km = std::max(20.f, len(f.to - f.from) * W.kmPer(f.from.y));
    f.t += v * dt / km;
    if (!f.back) {
      f.p = f.from + (f.to - f.from) * std::min(1.f, f.t);
      if (f.t < 1) continue;
      f.back = true;
      f.t = 0;
      f.ang += 3.14159f;
      Squadron* q = nullptr;
      for (auto& s : G.squads)
        if (s.id == f.sq) q = &s;
      if (!q) {
        f.dead = true;
        continue;
      }
      auto& N = G.nat[f.nat];
      float pw = q->planes / 12 * (1 + .1f * N.tech[3]) * (f.kind == 3 ? 1.8f : f.kind == 0 ? .5f : 1);
      bool guided = N.stock[BOMB] > 4 * q->planes / 12;
      if (guided) {
        N.stock[BOMB] -= 4 * q->planes / 12;
        N.used[BOMB] += 4;
        pw *= 1.7f;
      }
      float flak = 0;
      int foe = -1;
      for (auto& u : G.units)
        if (!u.dead && canHit(f.nat, u.nat) && len(u.p - f.to) < 2.2f) {
          foe = u.nat;
          for (uint8_t b : u.bns) flak += b == AIRDEF ? 1 : .03f;
        }
      int c = W.cell(f.to), t = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
      if (t >= 0 && canHit(f.nat, hold(t))) flak += G.ts[t].b[BUILDN - 1] * .8f, foe = hold(t);
      float caps = 0;
      for (auto& s : G.squads)
        if (s.mission == M_PATROL && canHit(f.nat, s.nat) && s.base >= 0 && s.ready > .5f &&
            len(W.node[s.base] - f.to) < sqRange(s.kind) * .6f / W.kmPer(f.to.y))
          caps += s.planes / 12;
      float loss = std::min(q->planes, (flak * .55f + caps * .9f) / (1 + .1f * N.tech[5]) *
                                           (f.kind == 2   ? 1.3f
                                            : f.kind == 0 ? .6f
                                                          : 1));
      q->planes -= loss;
      if (loss > .5f && (f.nat == G.player || foe == G.player))
        say(std::to_string(std::max(1, (int)std::lround(loss))) + " aircraft shot down near " +
                (t >= 0 ? W.town[t].name : string("the coast")),
            f.nat == G.player ? 2 : 1, f.to, {f.nat, foe});
      pw *= 1 - std::min(.8f, caps * .3f);
      if (f.mission == M_STRIKE && t >= 0) {
        auto& s = G.ts[t];
        s.hit = std::min(3.f, s.hit + pw);
        s.unrest = std::min(1.f, s.unrest + .02f);
        int k = f.aim >= 0 && f.aim < BUILDN ? f.aim : f.target % BUILDN;
        for (int j = 0; j < BUILDN; j++) {
          int i = (k + j) % BUILDN;
          if (s.b[i] && rnd() < (i == f.aim ? .6f : .35f) * pw) {
            s.b[i]--;
            if (f.nat == G.player || hold(t) == G.player)
              say(string(BLD[i].name) + " hit in " + W.town[t].name, f.nat == G.player ? 1 : 2, f.to, {f.nat, hold(t)});
            break;
          }
        }
      }
      if (f.manual)
        if (float k = hitShips(f.nat, f.to, 2, 1.1f * pw); k > .4f && (f.nat == G.player || foe == G.player))
          say("Bombers hit " + std::to_string(std::max(1, (int)std::lround(k))) + " warships", f.nat == G.player ? 1 : 2, f.to,
              {f.nat, foe});
      for (auto& u : G.units)
        if (!u.dead && canHit(f.nat, u.nat) && len(u.p - f.to) < (f.mission == M_CAS || f.manual ? 1.1f : .7f)) {
          float k = f.mission == M_CAS || f.aim == 100 ? 1.2f : f.manual ? .8f : .5f;
          u.org = std::max(0.f, u.org - .10f * pw * k * (u.dug ? .6f : 1));
          float m = unitMen(u);
          u.hp -= .022f * pw * k * (u.dug ? .6f : 1);
          G.nat[u.nat].lost += m - unitMen(u);
          if (u.hp < .08f) u.dead = true, N.kills++;
        }
      if (foe >= 0 && !atWar(f.nat, foe) && clashOf(f.nat, foe)) clashHit(f.nat, foe, .55f * pw, t);
      if (f.mission == M_INTERDICT)
        for (auto& c2 : G.convoys)
          if (canHit(f.nat, c2.nat) && len(c2.p - f.to) < 1.6f) {
            c2.dead = true;
            if (c2.nat == G.player) say("A supply convoy was bombed", 2, c2.p, {c2.nat});
          }
      if (f.manual && f.nat == G.player)
        say(q->name + " hit " + (t >= 0 ? W.town[t].name : string("the coast")), 1, f.to, {f.nat, foe});
      G.booms.push_back({f.to, f.manual ? 1.6f : 1.f, 4, f.id});
      if (f.manual) recHit(f.to, 0);
      if (flak > .5f || caps > .3f || loss > .3f) G.booms.push_back({f.to, loss, 5, f.id});
    } else {
      f.p = f.to + (f.from - f.to) * std::min(1.f, f.t);
      if (f.t >= 1) f.dead = true;
    }
  }
  G.flights.erase(std::remove_if(G.flights.begin(), G.flights.end(), [](const Flight& f) { return f.dead; }), G.flights.end());
  G.convoys.erase(std::remove_if(G.convoys.begin(), G.convoys.end(), [](const Convoy& c) { return c.dead; }), G.convoys.end());
}

/* ---------- money, factories, people ---------- */
float techCost(int n, int i) {
  auto& N = G.nat[n];
  return std::round((14 + 11 * N.tech[i]) * std::pow(std::max(.3f, N.income), .75f) + 6);
}
int techDays(int n, int i) { return int(40 + 22 * G.nat[n].tech[i]); }
static bool pay(int n, float m, float s = 0, float men = 0) {
  auto& N = G.nat[n];
  if (G.freeAll && n == G.player) return true;
  if (N.money < m || N.steel < s || N.men < men) return false;
  N.money -= m;
  N.steel -= s;
  N.men -= men;
  return true;
}
string research(int n, int i) {
  auto& N = G.nat[n];
  if (N.res >= 0) return "Already researching " + string(TECH[N.res]);
  if (N.tech[i] >= 8) return "Fully researched";
  if (!pay(n, techCost(n, i))) return "Not enough money";
  N.res = i;
  N.resLeft = N.resAll = (float)techDays(n, i);
  return "";
}
string build(int n, int t, Build b) {
  auto& N = G.nat[n];
  auto& s = G.ts[t];
  auto& B = BLD[b];
  if (s.hold != n) return "Not your town";
  if (s.b[b] >= B.max) return "Fully built up here";
  if (b == B_WELL && W.town[t].oil < .004f) return "There is no oil here";
  int busy = 0;
  for (auto& x : N.sites) {
    busy++;
    if (x.town == t) return "Already building here";
  }
  int slots = 3 + int(std::sqrt(std::max(0.f, N.income)) * 1.5f);
  if (busy >= slots && !(G.freeAll && n == G.player)) return "All " + std::to_string(slots) + " building crews are busy";
  float k = 1 + .35f * s.b[b];
  if (!pay(n, B.money * k * (.4f + .6f * N.wage), B.steel * k)) return "Not enough money or steel";
  N.sites.push_back({t, (uint8_t)b, G.instant && n == G.player ? 0 : B.days});
  return "";
}
string recruit(int n, const Template& t, int town) {
  auto& N = G.nat[n];
  if (t.bns.empty()) return "The formation is empty";
  if (brigades(n) >= brigadeCap(n) && !(G.freeAll && n == G.player))
    return "Your army is at its limit. Raise the draft or take more land";
  if (N.train.size() > 24) return "Training camps are full";
  float men = 0, need[EQN] = {};
  for (uint8_t b : t.bns) {
    men += BN[b].men;
    need[RIFLE] += BN[b].need[0];
    need[TRUCK] += BN[b].need[2];
    need[AFV] += BN[b].need[3];
    need[TANK] += BN[b].need[4];
    need[GUN] += BN[b].need[5];
    need[AA] += BN[b].need[6];
  }
  bool fr = G.freeAll && n == G.player;
  if (!fr) {
    for (int i = 0; i < EQN; i++)
      if (eqOK(i) && need[i] > N.stock[i] + .01f)
        return string("Not enough ") + eqName(i) + ": need " + std::to_string((int)need[i]) + ", have " +
               std::to_string((int)N.stock[i]);
    if (N.men < men / 1000) return "Not enough men";
    if (!pay(n, templateCost(t) * (.4f + .6f * N.wage), 0, men / 1000)) return "Not enough money";
    for (int i = 0; i < EQN; i++)
      if (eqOK(i)) N.stock[i] -= need[i], N.used[i] += need[i];
  }
  int d = G.instant && n == G.player ? 1 : 12 + int(t.bns.size()) * 3;
  N.train.push_back({t, d, d, town});
  return "";
}
void setPolicy(int n, int p, int o) {
  auto& N = G.nat[n];
  if (N.pol[p] == o) return;
  N.pol[p] = (uint8_t)o;
  N.polCd = 30;
  for (auto& f : N.figs)
    if (f.wantPol == p) f.loyalty = clampv(f.loyalty + (f.wantOpt == o ? .25f : -.15f), 0.f, 1.f);
}
string trade(int n, int w, float q) {
  auto& N = G.nat[n];
  float p = G.price[w];
  float* s = w == 0 ? &N.oil : w == 1 ? &N.steel : &N.stock[SHELL];
  float u = w == 2 ? .012f : 1;
  if (q > 0) {
    if (!pay(n, q * u * p * 1.1f)) return "Not enough money";
    *s += q;
  } else {
    if (*s < -q) return "You don't have that much";
    *s += q;
    N.money += -q * u * p * .85f;
  }
  G.price[w] = clampv(p * (1 + q * u / 4000), .3f, 6.f);
  return "";
}
void economy() {
  int N = (int)G.nat.size();
  vector<float> mo(N), me(N), oi(N), st(N), va(N);
  vector<int> fa(N);
  float tot = 0;
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    auto& w = W.town[t];
    int n = s.hold;
    float f = (s.legal != n                 ? .35f
               : s.core == n || s.core >= N ? 1
                                            : .6f) *
              (1 - .5f * s.unrest) * (1 - std::min(.7f, s.hit * .3f));
    mo[n] += (w.money * (1 + .15f * s.b[B_CIV]) + .05f * s.b[B_CIV]) * f;
    me[n] += w.men * f;
    oi[n] += w.oil * (1 + .3f * s.b[B_WELL]) * f;
    st[n] += (w.steel * (1 + .2f * s.b[B_MINE]) + .03f * s.b[B_MINE]) * f;
    fa[n] += s.b[B_FACTORY] + (w.factory ? 1 : 0);
    float v = w.money + w.men * 2;
    va[n] += v;
    tot += v;
  }
  vector<int> bc(N);
  vector<float> bu(N);
  for (auto& u : G.units)
    if (!u.dead) {
      bc[u.nat]++;
      bu[u.nat] += .010f * u.bns.size();
    }
  vector<int> sq(N);
  for (auto& s : G.squads) sq[s.nat]++;
  static vector<uint8_t> mk1;  // who shares a trade bloc
  mk1.assign(MAXN * MAXN, 0);
  for (auto& b : G.tblocs)
    for (int x : b.m)
      for (int y : b.m) mk1[x * MAXN + y] = x != y;
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    c.share = va[n] / tot;
    float hap = 0;
    for (float h : c.happy) hap += h / CLSN;
    float ord = .6f + .4f * std::min(1.f, c.stab / 55);
    float base = mo[n] * ord * (1 + .06f * c.tech[0]) * (.85f + .3f * c.spend[3]) * (.92f + .16f * c.spend[2]);
    float pm = 0;
    for (int p = 0; p < POLN; p++) pm += POL[p].money[c.pol[p]];
    base *= 1 + pm;
    float drag = std::max(0.f, c.tax[0] - .3f) * .5f + std::max(0.f, c.tax[1] - .2f) * .7f;
    base *= 1 - drag - .04f * c.draft;
    auto& e = G.eco[n];
    base *= e.idx;
    c.gdp = c.gdp0 * std::max(.02f, base / std::max(.001f, c.start)) + (c.kind ? .5f : 0);
    float tr = 0;
    for (int j = 0; j < N; j++)
      if (int k = mk1[n * MAXN + j] * 5 + G.trade[n * MAXN + j] * 4; k && G.nat[j].alive && !atWar(n, j))
        tr += std::min(.05f * base, .035f * std::sqrt(base * std::max(.01f, mo[j]))) * std::min(5, k) / 4.f;
    tr = std::min(tr, base * .32f);
    tr *= 1 - .7f * c.block;
    c.parts[0] = base * .45f * c.tax[0] / .3f;
    c.parts[1] = base * .35f * c.tax[1] / .2f;
    {  // customs and sales tax: more trade, more duty
      float av = 0, im = 0;
      for (int g = 0; g < GOODN; g++) av += (c.tax[2] + e.tar[g]) * e.imp[g], im += e.imp[g];
      tr *= .4f + .6f * e.access;
      c.parts[2] = base * .2f + tr * (im > 0 ? av / im : c.tax[2]) / .1f + c.parts[6];
    }
    c.trade = tr;
    float inc = c.parts[0] + c.parts[1] + c.parts[2];
    if (c.sponsor >= 0 && G.nat[c.sponsor].alive) {
      c.parts[7] = .25f + G.nat[c.sponsor].income * .02f;
      inc += c.parts[7];
      G.nat[c.sponsor].money -= c.parts[7];
    } else
      c.parts[7] = c.kind == MILITANT ? .05f : 0, inc += c.parts[7];
    if (float k = crimeIncome(n) - crimeBribes(n); k != 0) c.parts[7] += k, inc += k;
    c.income = inc;
    float sp = 0;
    for (int i = 0; i < 4; i++) sp += base * (year() > 1990 && !c.kind ? .37f : .24f) * c.spend[i];
    c.upkeep = (bu[n] + sq[n] * .05f + c.navy * .03f) * c.wage * (.6f + .8f * c.spend[4]) * (inWar(n) ? 1.3f : 1);
    float interest = float(c.debt) * e.bond / 36500;
    // factories
    c.facs = fa[n] + int(c.seq[1] * .0f +
                         std::pow(std::max(.1f, c.start), .6f) * 1.6f * G.total * std::min(1.f, base / std::max(.01f, c.start)) +
                         (c.kind ? 2 : 1));
    int used = 0;
    c.steelUse = 0;
    float mk = 0;
    for (int i = 0; i < EQN; i++) c.made[i] = c.made[i] * .9f, c.used[i] *= .9f;
    int over = -c.facs;
    for (auto& l : c.lines) over += l.fac;
    for (; over > 0; over--) {  // lost factories come off the biggest line, so small ones like missiles keep going
      auto big = std::max_element(c.lines.begin(), c.lines.end(), [](const Line& a, const Line& b) { return a.fac < b.fac; });
      if (big == c.lines.end() || big->fac < 1) break;
      big->fac--;
    }
    for (auto& l : c.lines) {
      l.fac = std::max(0, std::min(l.fac, c.facs - used));
      used += l.fac;
      auto& e = EQ[l.eq];
      if (!l.fac || (l.eq == NUKE && c.nuke < 1)) continue;
      l.eff = std::min(1.f, l.eff + .008f);
      float pw = l.fac * l.eff * (1 + .05f * c.tech[0]) * ord;
      float units = pw / e.days;
      float sn = units * e.steel * SK, mn = units * e.money * MK;
      float ok = G.freeAll && n == G.player ? 1 : clampv(std::min(c.steel / (sn + .0001f), c.money > 0 ? 1.f : .4f), 0.f, 1.f);
      units *= ok;
      if (l.eq == SHIP)
        c.navy += units;
      else
        c.stock[l.eq] += units;
      c.made[l.eq] += units * .1f;
      c.steel -= sn * ok;
      c.steelUse += sn * ok;
      mk += mn * ok;
      c.oil = std::max(0.f, c.oil - units * e.oil * .1f);
    }
    c.costs = sp + c.upkeep + mk + interest;
    c.parts[3] = sp;
    c.parts[4] = mk;
    c.parts[5] = interest;
    float net = c.income - c.costs;
    if (c.lord >= 0 && G.nat[c.lord].alive) {
      float t = base * .15f;
      net -= t;
      G.nat[c.lord].money += t;
    }
    c.lastNet = net;
    c.money += net;
    if (c.kind != STATE && (c.money < 0 || c.debt > 0)) {  // nobody lends to an armed group. Out of cash means men go home
      if (c.money < 0) {
        c.stab -= .05f;
        if (rnd() < .03f && brigades(n) > 3)
          for (auto& u : G.units)
            if (u.nat == n && !u.dead && u.fight != 1) {
              if (n == G.player) say(u.name + " has gone home. There was no money to pay them", 2, u.p, {n});
              u.dead = true;
              break;
            }
      }
      c.money = std::max(0., c.money), c.debt = 0;
    }
    if (c.money < 0) {
      if (e.shut > G.day() && c.kind == STATE) {  // nobody lends, so the printing presses run
        float k = float(-c.money) / yearOf(n);
        e.push += k * 170;
        e.conf = std::max(0.f, e.conf - k * 90);
        e.cbDebt -= float(c.money);
      } else
        c.debt -=
            c.money *
            (n == G.player ? 1.f : clampv(c.gdp / std::max(.01f, base * 365), .1f, 1.f));  // small states borrow on a small scale
      c.money = 0;
    }
    if (c.debt > 0 && c.money > base * 60 && n != G.player) {
      double p = std::min(c.debt, c.money * (debtShare(n) > .4f ? .01 : .001));
      c.debt -= p;
      c.money -= p;
    }
    c.menDay = me[n] * G.total * (1 + .8f * c.draft) *
                   (c.pol[5] == 2 ? 1.3f
                    : c.pol[5]    ? 1.1f
                                  : 1) *
                   (c.kind ? 1.6f : 1) * 10 +
               (c.kind ? .06f : 0);
    c.men = std::min(c.men + c.menDay, std::max(150.f, c.menDay * 900));
    c.oilDay = oi[n];
    c.oilUse = (year() < 1930 ? .15f : 1.f) * bc[n] * .0045f * (inWar(n) ? 2 : 1) + sq[n] * .012f + c.navy * .012f;
    c.oil = clampv(c.oil + c.oilDay - c.oilUse, 0.f, 400 + c.oilDay * 250);
    c.steelDay = st[n];
    c.steel = clampv(c.steel + st[n], 0.f, 400 + st[n] * 250);
    for (float& w : c.want) w = 0;
  }
  for (auto& u : G.units)
    if (!u.dead)
      for (uint8_t b : u.bns) {
        auto& w = G.nat[u.nat].want;
        auto& q = BN[b].need;
        w[RIFLE] += q[0] * .25f;
        w[SHELL] += q[1] * 25;
        w[TRUCK] += q[2] * .3f;
        w[AFV] += q[3] * .3f;
        w[TANK] += q[4] * .3f;
        w[GUN] += q[5] * .3f;
        w[AA] += q[6] * .3f;
        w[DRONE] += q[7] * .8f;
      }
  for (auto& s : G.squads) {
    auto& w = G.nat[s.nat].want;
    w[JET] += 1;
    w[BOMB] += 12;
  }
  for (int n = 0; n < N; n++)
    if (G.nat[n].alive)
      for (int e : {ROCKET, OWDRONE, MISSILE, BALLISTIC}) G.nat[n].want[e] = strikeWant(n, e, bc[n]);
  for (auto& c : G.nat)
    for (int i = 0; i < EQN; i++)
      if (!eqOK(i)) c.want[i] = c.stock[i] = 0;
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    for (auto it = c.sites.begin(); it != c.sites.end();) {
      if (G.ts[it->town].hold != n) {
        it = c.sites.erase(it);
        continue;
      }
      if (--it->left <= 0) {
        G.ts[it->town].b[it->kind]++;
        if (n == G.player && !staffed(SF_BUILD))
          say(string(BLD[it->kind].name) + " finished in " + W.town[it->town].name, 1, W.node[it->town], {n});
        it = c.sites.erase(it);
      } else
        ++it;
    }
    for (size_t i = 0; i < c.train.size();) {
      if (--c.train[i].left > 0) {
        i++;
        continue;
      }
      int t = c.train[i].town;
      if (t < 0 || G.ts[t].hold != n) t = G.ts[c.cap].hold == n ? c.cap : -1;
      if (t < 0)
        for (int k = 0; k < W.NT; k++)
          if (G.ts[k].hold == n) {
            t = k;
            break;
          }
      if (t < 0) {
        c.train.erase(c.train.begin() + i);
        continue;
      }
      Template tp = c.train[i].t;
      c.train.erase(c.train.begin() + i);
      auto& u = addUnit(n, tp, t);
      u.org = .6f;
      if (n == G.player && staffed(SF_TROOPS)) u.mode = (Mode)G.staff.stance;
      if (n == G.player) say(u.name + " is ready at " + W.town[t].name, 1, u.p, {n});
    }
    if (c.res >= 0 && (c.resLeft -= .8f + .4f * c.spend[2]) <= 0) {
      c.tech[c.res]++;
      if (n == G.player)
        say(string(TECH[c.res]) + " level " + std::to_string((int)c.tech[c.res]) + " finished", 1, W.node[c.cap], {n});
      c.res = -1;
    }
    if (n == G.player || G.day() % 5 == n % 5) {
      auto& h = c.hist;
      if (h.gdp.size() > 720)
        for (auto* v : {&h.gdp, &h.men, &h.land, &h.dead, &h.stab, &h.ammo}) v->erase(v->begin());
      h.gdp.push_back(c.gdp);
      h.men.push_back(c.men);
      h.land.push_back(c.cells * .0137f);
      h.dead.push_back(c.lost);
      h.stab.push_back(c.stab);
      h.ammo.push_back(c.stock[SHELL]);
    }
  }
  float base[3] = {1, .8f, 1};
  for (int i = 0; i < 3; i++)
    G.price[i] = clampv(G.price[i] + (base[i] * (1 + G.tension / 110) - G.price[i]) * .01f + (rnd() - .5f) * .02f, .3f, 6.f);
  (void)eqBase;
}

/* ---------- politics: people with opinions ---------- */
void politics() {
  int N = (int)G.nat.size();
  vector<float> occ(N), all(N);
  for (auto& s : G.ts) {
    all[s.hold]++;
    if (s.core != s.hold && s.core < N) occ[s.hold]++;
  }
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    bool w = inWar(n);
    float dead = 0;
    int since = 0;
    for (auto& x : G.wars)
      for (auto* s : {&x.A, &x.B})
        if (std::count(s->begin(), s->end(), n)) {
          dead += x.dead[n];
          since = std::max(since, G.day() - x.since);
        }
    c.tired = clampv(c.tired + (w ? .03f + dead / std::max(2e4f, c.pop * 2e4f) * .15f : -.15f), 0.f, 60.f);
    float tg[CLSN];
    for (int k = 0; k < CLSN; k++) {
      tg[k] = .52f;
      for (int p = 0; p < POLN; p++) tg[k] += POL[p].like[k][c.pol[p]] * .6f;
    }
    float ti = c.tax[0] - .3f, tc = c.tax[1] - .2f;
    tg[WORKERS] += -ti * .9f + (c.spend[0] - .5f) * .5f + (c.spend[1] - .5f) * .25f;
    tg[MIDDLE] += -ti * 1.1f + (c.spend[1] - .5f) * .3f + (c.spend[2] - .5f) * .35f;
    tg[BUSINESS] += -tc * 1.6f - (c.tax[2] - .1f) * 1.2f + (c.spend[3] - .5f) * .35f;
    tg[MILITARY] += (c.spend[4] - .5f) * .8f + (w ? .05f : 0);
    tg[FARMERS] += (c.spend[3] - .5f) * .3f - (c.tax[2] - .1f) * .5f;
    auto& e = G.eco[n];
    tg[WORKERS] += (e.minWage - .45f) * .25f + (40 - e.hours) * .008f * (year() > 1955) + (e.dole - .4f) * .12f +
                   (65 - e.retire) * .010f - (e.jobless - .06f) * 1.3f - (e.vat[0] - .05f) * .8f - (1 - e.met[FOOD]) * 1.6f;
    tg[MIDDLE] += -(e.vat[1] - .2f) * .8f - (e.capGain - .2f) * .25f - std::max(0.f, .95f - e.met[POWER]) * 1.2f -
                  (e.jobless - .06f) * .5f + (e.shares - 1) * .04f;
    tg[BUSINESS] += -(e.minWage - .45f) * .3f - (40 - e.hours) * .006f * (year() > 1955) - e.windfall * .2f -
                    (e.capGain - .2f) * .4f + (e.conf - 65) * .002f - (e.closed ? .08f : 0);
    tg[FARMERS] += clampv((e.price[CROPS] / std::max(.05f, e.level) - 1) * .15f, -.1f, .1f) + e.sub[CROPS] * .4f;
    float inf = std::min(.45f, std::max(0.f, c.infl - 5) * .006f), tr = c.tired * .005f;
    float sum = 0;
    static const float wt[CLSN] = {.27f, .22f, .13f, .15f, .15f, .08f};
    for (int k = 0; k < CLSN; k++) {
      tg[k] = clampv(tg[k] - inf - (k == MILITARY ? tr * .4f : tr) - (k != MILITARY ? .05f * c.draft : 0), 0.f, 1.f);
      c.happy[k] += (tg[k] - c.happy[k]) * .03f;
      sum += c.happy[k] * wt[k];
    }
    float fl = 0, fw = .001f;
    for (auto& f : c.figs) {
      fl += f.loyalty * f.power;
      fw += f.power;
      f.loyalty = clampv(
          f.loyalty + ((c.pol[f.wantPol] == f.wantOpt ? .75f : .45f) * .5f + c.happy[f.cls] * .5f - f.loyalty) * .006f, 0.f, 1.f);
    }
    float ps = 0;
    for (int p = 0; p < POLN; p++) ps += POL[p].stab[c.pol[p]];
    c.support = sum * 100;
    float g = 12 + sum * 78 + ps + (c.wage - .42f) * 26 - (c.ideo == JUNTA ? 9 : 0) -
              (c.kind ? 0
               : w    ? 3
                      : 0) +
              (fl / fw - .5f) * 16 - (all[n] ? occ[n] / all[n] * 28 : 0) - (c.money <= 0 ? 6 : 0);
    c.stab = clampv(c.stab + clampv(g - c.stab, -1.f, 1.f) * .15f, 0.f, 100.f);
    if (c.polCd > 0) c.polCd--;
    if (c.envoy > 0) c.envoy--;
    if (c.kind == STATE && c.happy[MILITARY] < .22f && c.stab < 26 && rnd() < .006f) {
      press(P_COUP, n, -1, c.cap);
      say("The army has seized power in " + c.name, 5, W.node[c.cap], {n});
      newGov(n, -2, {}, 2);
      c.ideo = JUNTA;
      c.stab = 45;
      c.happy[MILITARY] = .8f;
      c.pol[5] = 2;
      c.pol[0] = 2;
    }
    if (n == G.player && G.asks.empty() && c.figs.size() && G.day() % 45 == 20) {
      auto& f = c.figs[rint_((int)c.figs.size())];
      if (c.pol[f.wantPol] != f.wantOpt) {
        Ask a;
        a.id = G.uid++;
        a.kind = 6;
        a.data = int(&f - c.figs.data());
        a.title = f.name + " wants a word";
        a.text = "Your " + string(ROLE[f.role]) + " speaks for the " + CLS[f.cls] +
                 " and wants a change: " + POL[f.wantPol].name + " should be \"" + POL[f.wantPol].opt[f.wantOpt] + "\".";
        a.opts = {"Agree", "Refuse"};
        G.asks.push_back(a);
      }
    }
  }
}
void unrest() {  // weekly: anger in the towns, and what grows out of it
  int N = (int)G.nat.size();
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    auto& c = G.nat[s.hold];
    float g = .02f + (t * 7919 % 101) * .0016f + (W.town[t].money < W.town[t].pop * .02f ? .06f : 0) +
              (s.core != s.hold && s.core < N ? .35f + (c.pol[7] * .15f) : 0) + std::max(0.f, 54 - c.stab) * .012f -
              (c.pol[1] * .06f) + (s.legal != s.hold ? .15f : 0) +
              (townFaith(t) != nationFaith(s.hold) ? (c.pol[4] == 2 ? .11f
                                                      : c.pol[7]    ? .06f
                                                                    : .02f)
                                                   : 0);
    s.unrest = clampv(s.unrest + (g - s.unrest) * .06f, 0.f, 1.f);
  }
  // people join a rising on their own while it is alive and holds ground
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive || c.kind == STATE || hiding(n) || (!inWar(n) && n == G.player) ||
        brigades(n) >= brigadeCap(n) * (inWar(n) ? 1.f : .7f) || rnd() > (inWar(n) ? .62f : .10f))
      continue;
    vector<int> l = townsOf(n);
    if (l.empty()) continue;
    int t = l[rint_((int)l.size())];
    auto& u = addUnit(n, c.temps[rnd() < .7f ? 0 : 1], t);
    u.org = .7f;
    u.mode = n == G.player ? DEFEND : ATTACK;
    if (n == G.player) say("Volunteers have formed " + u.name + " in " + W.town[t].name, 1, u.p, {n});
  }
  if (G.freeze || G.nat.size() > MAXN - 40) return;
  for (int tries = 0; tries < 30; tries++) {
    int t = rint_(W.NT);
    auto& s = G.ts[t];
    if (s.unrest < .30f || W.town[t].pop < .05f || W.town[t].name.find(" of ") != string::npos ||
        rnd() > s.unrest * .34f * G.aiAggr)
      continue;
    auto& H = G.nat[s.hold];
    if (H.kind || !H.alive) continue;
    bool garrison = false;
    for (auto& u : G.units)
      if (!u.dead && u.nat == s.hold && len(u.p - W.node[t]) < 1.2f) garrison = true;
    if (garrison && rnd() < .7f) continue;
    if (s.core < N && !G.nat[s.core].alive && s.core != s.hold) {
      int k = s.core, h = s.hold;
      auto& R = G.nat[k];
      R.alive = true;
      R.cap = t;
      R.money = 20;
      R.men = 60;
      R.stab = 70;
      R.lord = -1;
      R.stock[RIFLE] = 9000;
      R.stock[SHELL] = 6000;
      R.stock[TRUCK] = 300;
      for (int q = 0; q < W.NT; q++)
        if (G.ts[q].core == k && G.ts[q].hold == h && len(W.node[q] - W.node[t]) < 9) {
          giveTown(q, k);
        }
      for (int i = 0; i < 4; i++) addUnit(k, R.temps[0], t);
      War w;
      w.id = G.uid++;
      w.since = G.day();
      w.A = {k};
      w.B = {h};
      w.name = R.name + " uprising";
      G.wars.push_back(w);
      rebuildIndex();
      press(P_RISING, k, h, t);
      say(R.name + " has risen up against " + H.name, 3, W.node[t], {k, h});
      break;
    }
    FactionSpec f;
    static const char* nm[] = {" Liberation Front", " Resistance", " People's Army", " Free Council", " Brigades"};
    f.name = W.town[t].name + nm[rint_(5)];
    f.kind = rnd() < .6f ? UPRISING : MILITANT;
    f.ideo = (Ideo)rint_(IDEON);
    f.town = t;
    f.radius = 2.5f + rnd() * 2;
    f.force = 2 + rint_(4);
    f.sponsor = -1;
    f.war = true;
    f.play = false;
    for (int i = 0; i < 3; i++)
      for (int k = 0; k < 3; k++) f.flag.c[i][k] = .15f + rnd() * .75f;
    f.flag.layout = (uint8_t)rint_(6);
    f.flag.emblem = (uint8_t)rint_(7);
    for (int k = 0; k < 3; k++) f.col[k] = f.flag.c[0][k];
    string e;
    createFaction(f, e);
    break;
  }
}
