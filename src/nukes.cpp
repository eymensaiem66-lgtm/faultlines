// The bomb: who has it, how others get it, what it does to a city, and what it does to everybody's harvest.
#include "game.h"
const char* NUKEAIM[4] = {"Capital first", "Biggest cities", "Bases and armies", "Everything"};
struct Due {
  int n, foe, day, count;
};
static vector<Due> due;
static std::unordered_map<int, vector<V2>> group;  // when hundreds fly, one missile on the screen stands for several warheads
static std::map<int, int> hitBy;                   // who has used it on whom this month
static float rk(int t) { return W.town[t].pop; }
void startNukes() {
  due.clear(), group.clear(), hitBy.clear();
  G.scars.clear();
  G.soot = 0, G.nukeDead = 0;
  int y = year();
  struct Row {
    const char* c;
    int from, a50, a62, a75, a90, now, rule;
  };
  // warheads ready to use, very roughly
  static const Row T[] = {{"USA", 1946, 300, 2500, 2500, 2500, 1700, 1},
                          {"RUS", 1950, 20, 1200, 2500, 2500, 1700, 1},
                          {"GBR", 1953, 0, 150, 200, 200, 225, 1},
                          {"FRA", 1961, 0, 10, 150, 300, 290, 1},
                          {"CHN", 1965, 0, 0, 120, 200, 600, 0},
                          {"ISR", 1968, 0, 0, 15, 60, 90, 1},
                          {"IND", 1975, 0, 0, 1, 10, 180, 0},
                          {"PAK", 1999, 0, 0, 0, 0, 170, 1},
                          {"PRK", 2007, 0, 0, 0, 0, 50, 1},
                          {"ZAF", 1982, 0, 0, 0, 6, 0, 0}};
  for (auto& c : G.nat) {
    c.nuke = 0, c.nukeOn = 0, c.nukeRule = 1, c.nukeSeen = 0;
    c.stock[NUKE] = 0;
  }
  for (auto& r : T) {
    int n = typeIdx(r.c);
    if (n < 0 || !G.nat[n].alive || y < r.from) continue;
    int k = y < 1956 ? r.a50 : y < 1970 ? r.a62 : y < 1983 ? r.a75 : y < 2000 ? r.a90 : r.now;
    if (!k) continue;
    G.nat[n].nuke = 1;
    G.nat[n].stock[NUKE] = (float)k;
    G.nat[n].nukeRule = (uint8_t)r.rule;
  }
  if (y > 2005)
    if (int i = typeIdx("IRN"); i >= 0) G.nat[i].nuke = .55f;
}
float nukeRange(int n) {
  if (year() < 1959) return 5200;
  auto& c = G.nat[n].code;
  return c == "USA" || c == "RUS" || c == "GBR" || c == "FRA" || c == "CHN" ? 20000
         : c == "PRK"                                                       ? 13000
         : G.nat[n].tech[5] >= 3                                            ? 14000
                                                                            : 4200;
}
static float km(V2 a, V2 b) { return len(a - b) * W.kmPer((a.y + b.y) / 2); }
vector<int> nukeTargets(int n, int foe, int what, int count) {
  vector<std::pair<float, int>> l;
  vector<float> army(W.NT, 0);
  if (what > 1)
    for (auto& u : G.units)
      if (!u.dead && u.nat == foe && u.a < W.NT) army[u.a] += 1;
  float R = nukeRange(n);
  V2 from = W.node[G.nat[n].cap];
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    if (s.hold != foe || s.hit > 2.5f) continue;
    if (R < 15000 && km(from, W.node[t]) > R) continue;
    float mil = s.b[B_AIRBASE] * 1.5f + s.b[B_DEPOT] + s.b[B_FACTORY] + army[t] * 2 + (W.town[t].factory ? 1 : 0);
    float v = what == 0   ? (t == G.nat[foe].cap ? 1e6f : rk(t))
              : what == 1 ? rk(t)
              : what == 2 ? mil * 10 + rk(t) * .05f
                          : rk(t) + mil * .4f;
    if (v > 0) l.push_back({v, t});
  }
  std::sort(l.rbegin(), l.rend());
  vector<int> r;
  for (auto& x : l)
    if ((int)r.size() < count) r.push_back(x.second);
  return r;
}
static float shield(int foe) {  // share of warheads stopped on the way
  float k = std::min(.22f, .02f + G.nat[foe].tech[5] * .012f + G.ts[G.nat[foe].cap].b[B_RAIL] * .025f);
  return year() < 1970 ? (year() < 1959 ? .25f : .02f) : k;
}
static float backStock(int foe, int hits) {
  auto& F = G.nat[foe];
  float s = F.stock[NUKE];
  if (s < 1) return 0;
  return std::max(1.f, s * std::max(.35f, 1 - hits * .006f));
}
NukeGuess nukeGuess(int n, int foe, int what, int count) {
  NukeGuess g;
  auto l = nukeTargets(n, foe, what, count);
  float q = 1 - shield(foe);
  for (int t : l) g.deaths += rk(t) * .36f * q;
  g.hits = (int)l.size();
  g.back = backStock(foe, g.hits);
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (o != foe && o != n && G.nat[o].alive && allied(o, foe) && !friendly(o, n)) g.back += G.nat[o].stock[NUKE] * .4f;
  g.soot = G.soot + (1 - G.soot) * (1 - std::exp(-.0012f * (g.hits + g.back)));
  return g;
}
void nukeUsed(int n, int foe) {  // the whole world hears about it
  auto& N = G.nat[n];
  int k = n * MAXN + foe, m = foe * MAXN + n;
  bool answer = hitBy.count(m) && G.day() - hitBy[m] < 60;
  bool fresh = !hitBy.count(k) || G.day() - hitBy[k] > 25;
  hitBy[k] = G.day();
  if (!fresh) return;
  G.tension = 100;
  say(N.name + " has launched nuclear weapons at " + G.nat[foe].name, 3, W.node[G.nat[foe].cap], {n, foe});
  press(P_NUKE, n, foe, G.nat[foe].cap, answer ? 2 : 1);
  if (answer) return;
  N.stab = std::max(0.f, N.stab - 12);
  auto& e = G.eco[n];
  e.conf = std::max(0.f, e.conf - 30);
  for (int o = 0; o < (int)G.nat.size(); o++) {
    if (o == n || !G.nat[o].alive) continue;
    bool pal = allied(o, n);
    G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - (pal ? 35 : 75));
    if (!pal && o != G.player && G.nat[o].kind == STATE) G.nat[o].sanction[n] = 1;
  }
}
string nukeLaunch(int n, int foe, int what, int count, bool answer) {
  auto& N = G.nat[n];
  bool fr = G.freeAll && n == G.player;
  if (year() < 1945) return "Nobody has built one yet";
  if (N.stock[NUKE] < 1 && !fr) return N.nuke >= 1 ? "No warheads left" : "You have no nuclear weapons";
  if (foe < 0 || foe == n || !G.nat[foe].alive) return "Pick a country";
  count = clampv(count, 1, 3000);
  if (!fr) count = std::min(count, (int)N.stock[NUKE]);
  auto l = nukeTargets(n, foe, what, count);
  if (l.empty()) return "Your missiles can't reach them";
  if (!atWar(n, foe)) {
    G.pact[K(n, foe)] = 0;
    if (allied(n, foe)) return "They are your ally";
    string e = declareWar(n, foe, true);
    if (!atWar(n, foe)) return e.empty() ? "You can't attack them" : e;
  }
  if (!fr) N.stock[NUKE] -= l.size();
  vector<V2> pads;
  for (int t = 0; t < W.NT; t++)
    if (G.ts[t].hold == n && (G.ts[t].b[B_AIRBASE] || t == N.cap || (G.ts[t].b[B_DEPOT] && t % 3 == 0)))
      pads.push_back(W.node[t]);
  if (pads.empty()) pads.push_back(W.node[N.cap]);
  int show = std::min<int>(110, (int)l.size());
  vector<int> ids;
  for (int i = 0; i < (int)l.size(); i++) {
    V2 to = W.node[l[i]];
    if (i >= show) {
      group[ids[i % show]].push_back(to);
      continue;
    }
    Flight f;
    f.id = G.uid++;
    f.nat = n;
    f.sq = -2;
    V2 best = pads[rint_((int)pads.size())];
    f.from = f.p = best;
    f.to = to;
    f.kind = 15;
    f.mission = M_STRIKE;
    f.target = 0;
    f.t = -.03f * (i % 40);
    V2 d = f.to - f.from;
    f.ang = std::atan2(d.y, d.x);
    ids.push_back(f.id);
    G.flights.push_back(f);
  }
  bool first = !answer;
  nukeUsed(n, foe);
  if (first) {
    float back = backStock(foe, (int)l.size());
    if (back >= 1 && !(foe == G.player)) due.push_back({foe, n, G.day() + (rnd() < .6f ? 0 : 1), (int)back});
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (o != foe && o != n && o != G.player && G.nat[o].alive && G.nat[o].stock[NUKE] >= 1 && allied(o, foe) && !allied(o, n) &&
          rnd() < .45f)
        due.push_back({o, n, G.day() + 1 + rint_(3), std::max(1, int(G.nat[o].stock[NUKE] * (.15f + rnd() * .35f)))});
  }
  return "";
}
static void blast(int by, V2 p, bool see, int id) {
  int c = W.cell(p), t = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
  if (t >= 0 && len(W.node[t] - p) > 1.2f) {
    for (int k : {t})
      if (len(W.node[k] - p) > 3) t = -1;
  }
  int foe = t >= 0 ? hold(t) : -1;
  if (foe >= 0 && rnd() < shield(foe)) {
    if (see) G.booms.push_back({p, 1, 2, id});
    return;
  }
  if (see) G.booms.push_back({p, 1, 6, id});
  recHit(p, 5);
  G.scars.push_back({p, G.day(), .8f + rnd() * .5f});
  if (G.scars.size() > 4000) G.scars.erase(G.scars.begin());
  G.soot = std::min(1.f, G.soot + .0012f * (1 - G.soot));
  if (t >= 0) {
    auto& x = G.ts[t];
    auto& w = W.town[t];
    float dead = w.pop * (.28f + rnd() * .16f);
    G.nukeDead += dead;
    w.pop -= dead;
    w.men *= .45f, w.money *= .42f, w.steel *= .5f, w.oil *= .8f;
    G.nat[foe].pop = std::max(.01f, G.nat[foe].pop - dead);
    x.hit = 3, x.unrest = std::min(1.f, x.unrest + .3f);
    for (auto& b : x.b) b = (uint8_t)(b * (rnd() < .3f ? .5f : 0));
    G.nat[foe].stab = std::max(0.f, G.nat[foe].stab - 1.4f);
    G.nat[foe].men *= .996f;
    if (G.nat[foe].stock[NUKE] > 1) G.nat[foe].stock[NUKE] *= .996f;
  }
  for (auto& u : G.units)
    if (!u.dead && len(u.p - p) < 1.7f) {
      float m = unitMen(u), d = 1 - len(u.p - p) / 1.7f;
      u.hp -= .25f + d * .9f;
      u.org = 0;
      G.nat[u.nat].lost += m * std::min(1.f, .25f + d);
      if (u.hp < .08f) u.dead = true;
    }
  hitShips(by, p, 2.2f, 6);
  for (auto& q : G.squads)
    if (q.base == t && t >= 0) q.planes *= .1f;
}
bool nukeLand(Flight& f) {
  f.dead = true;
  blast(f.nat, f.to, true, f.id);
  if (auto it = group.find(f.id); it != group.end()) {
    int k = 0;
    for (auto& p : it->second) blast(f.nat, p, k++ < 1, 0);
    group.erase(it);
  }
  return true;
}
string nukeProgramme(int n, int how) {
  auto& N = G.nat[n];
  if (year() < 1939) return "Physicists only have theories so far";
  if (N.nuke >= 1) return "You already have the bomb";
  if (N.kind == MILITANT) return "You need a real state for this";
  N.nukeOn = (uint8_t)how;
  if (how == 1) {
    N.nukeSeen = G.day();
    say(N.name + " has announced a nuclear weapons programme", 5, W.node[N.cap], {n});
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (o != n && G.nat[o].alive && !allied(o, n)) G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 14);
    G.tension = std::min(100.f, G.tension + 5);
  }
  return "";
}
static void caught(int n) {
  auto& N = G.nat[n];
  N.nukeSeen = G.day();
  N.nukeOn = 1;
  G.tension = std::min(100.f, G.tension + 7);
  say("Inspectors have found a secret bomb programme in " + N.name, 2, W.node[N.cap], {n});
  press(P_NUKE, n, -1, N.cap, 3);
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (o != n && G.nat[o].alive && !allied(o, n)) {
      G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 24);
      if (o != G.player && G.nat[o].kind == STATE && G.nat[o].ideo == DEMOCRACY && power(o) > 60) G.nat[o].sanction[n] = 1;
    }
  // the neighbour who hates them most may not wait
  int who = -1;
  float worst = -45;
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (o != n && o != G.player && G.nat[o].alive && canReach(o, n) && !inWar(o)) {
      float q = G.hist[K(n, o)] + (km(W.node[G.nat[o].cap], W.node[N.cap]) > 2200 ? 40.f : 0.f);
      if (q < worst) worst = q, who = o;
    }
  if (who >= 0 && !atWar(who, n) && rnd() < .6f) startClash(who, n);
}
void nukes() {
  int day = G.day();
  if (due.size()) {
    auto l = due;
    due.clear();
    for (auto& d : l) {
      if (d.day > day) {
        due.push_back(d);
        continue;
      }
      if (!G.nat[d.n].alive || !G.nat[d.foe].alive || G.nat[d.n].stock[NUKE] < 1 || d.n == G.player) continue;
      G.pact[K(d.n, d.foe)] = 0;
      nukeLaunch(d.n, d.foe, d.count > 60 ? 3 : 0, d.count, true);
    }
  }
  G.soot = std::max(0.f, G.soot * .9987f - .00002f);
  while (G.scars.size() && day - G.scars.front().day > 3650) G.scars.erase(G.scars.begin());
  if (day % 10 == 0)  // fallout
    for (auto& s : G.scars)
      if (day - s.day < 300)
        if (int c = W.cell(s.p); c >= 0 && W.area[c] != SEA) {
          int t = W.area[c];
          G.ts[t].unrest = std::min(1.f, G.ts[t].unrest + .02f), G.ts[t].hit = std::max(G.ts[t].hit, 1.2f);
        }
  static int cold = -999;
  if (cold > day) cold = -999;
  if (G.soot > .08f && day - cold > 150) {
    cold = day;
    say(G.soot > .4f ? "Nuclear winter. The sun is a brown smudge and nothing grows"
                     : "Smoke from burned cities is dimming the sun. Harvests are failing in countries nobody bombed",
        2, W.node[G.player >= 0 ? G.nat[G.player].cap : 0], {G.player});
  }
  if (G.soot > .1f)  // hunger
    for (int n = day % 5; n < (int)G.nat.size(); n += 5) {
      auto& N = G.nat[n];
      if (!N.alive) continue;
      auto& e = G.eco[n];
      float h = std::max(0.f, .97f - e.met[FOOD]) +
                std::max(0.f, e.price[FOOD] / std::max(.05f, e.level) - 1.25f) * .22f * std::max(0.f, 1.05f - N.wage);
      N.pop *= 1 - h * .012f;
      N.stab = std::max(0.f, N.stab - h * 3);
    }
  for (int n = 0; n < (int)G.nat.size(); n++) {
    auto& N = G.nat[n];
    if (!N.alive) continue;
    if (N.nukeOn && N.nuke < 1 && year() >= 1939) {
      float d = ecoDay(n), cost = d * .035f + .004f;
      bool fr = G.freeAll && n == G.player;
      if (N.money > cost || fr) {
        if (!fr) N.money -= cost;
        float sp = (N.nukeOn == 2 ? .0008f : .0012f) *
                   clampv(.45f + .35f * N.q + .12f * N.tech[5] + std::min(.5f, d * .12f), .3f, 2.f) * (year() < 1946 ? .8f : 1);
        N.nuke = std::min(1.f, N.nuke + (G.instant && n == G.player ? 1.f : sp));
      }
      if (N.nukeOn == 2 && rnd() < .0011f * (.4f + N.nuke)) caught(n);
      if (N.nuke >= 1) {
        N.nukeOn = 0;
        N.stock[NUKE] += 3;
        N.nukeSeen = day;
        G.tension = std::min(100.f, G.tension + 9);
        N.stab = std::min(100.f, N.stab + 6);
        say(N.name + " has tested a nuclear weapon", 5, W.node[N.cap], {n});
        press(P_NUKE, n, -1, N.cap, 4);
        for (int o = 0; o < (int)G.nat.size(); o++)
          if (o != n && G.nat[o].alive && !allied(o, n)) G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 12);
      }
    }
    if (n == G.player || N.kind == MILITANT || G.freeze) continue;
    if (N.nuke < 1) {  // a frightened country starts thinking about it
      if (!N.nukeOn && day % 30 == n % 30 && year() > 1945 && N.gdp > 25 && rnd() < .004f + (N.nuke > .3f ? .03f : 0)) {
        bool scared = false;
        for (int o = 0; o < (int)G.nat.size(); o++)
          if (G.nat[o].alive && G.nat[o].stock[NUKE] > 1 && G.hist[K(n, o)] < -45) scared = true;
        for (int o = 0; o < (int)G.nat.size() && scared; o++)
          if (G.nat[o].stock[NUKE] > 20 && allied(n, o)) scared = false;  // somebody else's umbrella will do
        if (scared) N.nukeOn = 2;
      }
      continue;
    }
    if (N.stock[NUKE] < 1 || !inWar(n) || N.nukeRule == 0 || !G.nukeFirst) continue;
    // losing the war at home
    float mine = 0, lost = 0;
    static std::map<int, std::pair<int, float>> memo;
    auto& m = memo[n];
    if (m.first != day / 3 + 1) {
      for (int t = 0; t < W.NT; t++)
        if (homeland(t) == n && G.ts[t].legal == n) {
          mine += W.town[t].money;
          if (G.ts[t].hold != n && atWar(n, G.ts[t].hold)) lost += W.town[t].money;
        }
      m = {day / 3 + 1, lost / std::max(1e-6f, mine)};
    }
    bool cap = homeland(N.cap) == n && G.ts[N.cap].hold != n;
    float bad = m.second + (cap ? .2f : 0);
    if (bad < (N.nukeRule == 2 ? .10f : .22f) || rnd() > (N.nukeRule == 2 ? .12f : .06f)) continue;
    int foe = -1;
    float bf = 0;
    for (int o : enemiesOf(n)) {
      float v = power(o) * (G.nat[o].stock[NUKE] > 20 ? .3f : 1);
      if (v > bf) bf = v, foe = o;
    }
    if (foe >= 0)
      nukeLaunch(n, foe,
                 G.nat[foe].stock[NUKE] > 20 ? 3
                 : rnd() < .5f               ? 2
                                             : 1,
                 G.nat[foe].stock[NUKE] > 20 ? (int)N.stock[NUKE] : std::min((int)N.stock[NUKE], 3 + rint_(14)));
  }
}
