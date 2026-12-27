// The black market. Armed groups and crime families live off it, so losing a town no longer finishes them: they go to ground,
// keep earning, and step back out when the time is right. It is a money game about prices, police and bribes, nothing more.
#include "game.h"
const RacketDef RACKET[RACKETN] = {
    {"cocaine",
     "Cocaine",
     "Sells best in rich countries. The Andes and the roads north of them are the place to be.",
     {.92f, .92f, .95f}},
    {"heroin", "Heroin", "Steady demand in Europe and Asia.", {.80f, .52f, .28f}},
    {"synth", "Synthetic drugs", "Can be run from anywhere, so police close it down more slowly.", {.42f, .74f, .92f}},
    {"cannabis", "Cannabis", "Small profits. Worth little in countries that sell it in shops.", {.45f, .74f, .38f}},
    {"guns", "Guns", "Pays more the more wars there are.", {.80f, .32f, .28f}},
    {"fuel", "Stolen fuel", "Follows the world price of fuel.", {.30f, .34f, .40f}},
    {"gold", "Illegal gold", "Follows the world price of gold.", {.95f, .78f, .28f}},
    {"goods", "Smuggled goods", "Cigarettes, phones, fake brands. Quiet money.", {.66f, .52f, .82f}},
    {"protection", "Protection money", "Paid by every town where people fear the group. Needs turf.", {.90f, .50f, .62f}}};
vector<DrugRoute> drugRoutes;
static vector<int> turf;  // who runs the streets of each town, -1 nobody
static vector<float> grip, take;
static int turfDay = -99;
static uint32_t turfSeed = 0;
static const char* DRUGS = "drugs";
static bool ok(int n) { return n >= 0 && n < (int)G.nat.size() && n < (int)G.crime.size(); }
static bool gang(int n) { return ok(n) && G.nat[n].alive && G.nat[n].kind != STATE && G.crime[n].home >= 0; }
bool hiding(int n) { return ok(n) && G.nat[n].alive && G.crime[n].hidden; }
static float total(const Crime& c) {
  float s = 0;
  for (float x : c.make) s += x;
  return s;
}
static int best(const Crime& c) { return int(std::max_element(c.earn, c.earn + RACKETN) - c.earn); }
static void hist_(int a, int b, float v) {
  if (a != b) G.hist[K(a, b)] = (int8_t)clampv(G.hist[K(a, b)] + v, -100.f, 100.f);
}
// the country whose police have to deal with it
static int landlord(int g) {
  auto& c = G.crime[g];
  int h = hold(c.home), x = G.nat[g].host;
  if (h != g && G.nat[h].alive && G.nat[h].kind == STATE) return h;
  if (ok(x) && x != g && G.nat[x].alive) return x;
  int l = homeland(c.home);
  return ok(l) && l != g && G.nat[l].alive ? l : -1;
}
static float perHead(int n) { return G.nat[n].gdp / std::max(.05f, G.nat[n].pop); }
static float police0(int n) { return clampv(.25f + .1f * std::log(1 + perHead(n)), .2f, .75f); }
static float corrupt0(int n) { return clampv(.75f - .155f * std::log(1 + perHead(n)), .05f, .8f); }
static float chase(int g) {  // how much of the police really gets through to it
  int h = landlord(g);
  if (h < 0) return .1f;
  auto &c = G.crime[g], &s = G.crime[h];
  return s.police * (1 - .6f * c.bribe * (.4f + .6f * s.corrupt)) * clampv(.3f + G.nat[h].stab / 100, .3f, 1.1f);
}
static bool box(V2 p, float l0, float b0, float l1, float b1) {
  V2 a = lonlat(l0, b1), b = lonlat(l1, b0);
  return p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y;
}
static float suits(int r, int town) {  // how good a place it is for a trade
  V2 p = W.node[town];
  bool andes = box(p, -82, -20, -58, 13), north = box(p, -118, 6, -76, 33), asia = box(p, 92, 14, 107, 28),
       dry = box(p, 58, 26, 77, 40), rich = box(p, -11, 36, 30, 62), gulf = box(p, 32, 11, 62, 38),
       sahel = box(p, -18, 4, 34, 24);
  switch (r) {
    case K_COCAINE:
      return andes ? 1.25f : north ? 1.2f : rich ? 1 : sahel ? .7f : .5f;
    case K_HEROIN:
      return dry || asia ? 1.25f : north || rich ? .8f : .55f;
    case K_SYNTH:
      return asia || north || rich ? 1.15f : gulf ? 1.05f : .8f;
    case K_FUEL:
      return gulf || sahel || north ? 1.2f : .7f;
    case K_GOLD:
      return sahel || andes ? 1.25f : .6f;
    default:
      return 1;
  }
}

/* ---------- where it all starts ---------- */
void rootCrime(int n, int town, bool mob, const vector<std::pair<int, float>>& l) {
  if (!ok(n)) return;
  auto& c = G.crime[n];
  c.home = town;
  c.mob = mob;
  c.cells = std::max(c.cells, 9.f + std::min(40, brigades(n)) * 2.2f + (mob ? 24 : 0));
  std::fill(c.make, c.make + RACKETN, 0.f);
  for (auto& [r, v] : l) c.make[r] = v;
  if (l.size()) return;
  V2 p = W.node[town];
  c.make[K_PROTECT] = c.make[K_GOODS] = .6f;
  c.make[K_GUNS] = .5f;
  if (year() < 1960) return;
  if (box(p, -82, -20, -58, 13))
    c.make[K_COCAINE] = 1, c.make[K_GOLD] = .6f;
  else if (box(p, -118, 6, -60, 33))
    c.make[K_COCAINE] = .8f, c.make[K_SYNTH] = .5f;
  else if (box(p, 92, 14, 107, 28) || box(p, 58, 26, 77, 40))
    c.make[K_HEROIN] = 1;
  else if (box(p, 32, 11, 62, 38))
    c.make[K_FUEL] = 1;
  else if (box(p, -18, -12, 42, 24))
    c.make[K_GOLD] = .9f;
}
static void balance(float* need, float* have) {
  static const float like[4][6] = {// Europe, Asia, Africa, North America, South America, Oceania
                                   {1.1f, .25f, .3f, 1.3f, .8f, 1.2f},
                                   {1, .8f, .6f, .8f, .1f, .5f},
                                   {.7f, .9f, .5f, 1.4f, .3f, 1.1f},
                                   {1, .3f, .8f, 1, .7f, 1}};
  std::fill(need, need + RACKETN, 1.f);
  for (int k = 0; k < 4; k++) need[k] = 1;
  for (int n = 0; n < (int)G.nat.size(); n++) {
    auto& c = G.nat[n];
    if (!c.alive || c.kind) continue;
    int z = c.cont == "Europe"          ? 0
            : c.cont == "Asia"          ? 1
            : c.cont == "Africa"        ? 2
            : c.cont == "North America" ? 3
            : c.cont == "South America" ? 4
                                        : 5;
    float e = ecoDay(n);
    for (int k = 0; k < 4; k++) need[k] += e * like[k][z] * (G.crime[n].legal >> k & 1 ? .15f : 1);
  }
  need[K_GUNS] = 4 + std::min(20, (int)G.wars.size()) * .5f + G.clashes.size() * .5f + G.tension * .03f;
  need[K_FUEL] = clampv(G.world[FUEL], .4f, 3.f);
  need[K_GOLD] = clampv(G.world[GOLD], .4f, 3.f);
  std::fill(have, have + RACKETN, 7.f);  // small gangs nobody has heard of
  for (int g = 0; g < (int)G.nat.size(); g++)
    if (gang(g))
      for (int k = 0; k < RACKETN; k++) have[k] += G.crime[g].make[k] * (G.crime[g].hidden && !G.crime[g].mob ? .6f : 1);
}
void startCrime() {
  if ((int)G.crime.size() != MAXN) G.crime.assign(MAXN, Crime());
  for (int n = 0; n < (int)G.nat.size(); n++) {
    auto& c = G.crime[n];
    if (G.nat[n].kind == STATE) {
      c = Crime();
      c.police = police0(n), c.corrupt = corrupt0(n);
      if (year() > 2015)
        for (const char* k : {"CAN", "DEU", "URY", "NLD", "THA", "MLT", "LUX", "ZAF"})
          if (G.nat[n].code == k) c.legal = 1 << K_CANNABIS;
    } else if (c.home < 0)
      rootCrime(n, G.nat[n].cap, false, {});
  }
  float a[RACKETN], b[RACKETN];
  balance(a, b);
  for (int k = 0; k < RACKETN; k++) G.black0[k] = a[k] / b[k], G.black[k] = 1;
  turfDay = -99;
  turfCount();
  for (int g = 0; g < (int)G.nat.size(); g++)
    if (gang(g))
      for (int k = 0; k < RACKETN; k++) G.crime[g].earn[k] = G.crime[g].make[k] * .035f;
}

/* ---------- turf ---------- */
float crimeReach(int n) {  // map units, ten to a degree
  if (!gang(n)) return 0;
  auto& c = G.crime[n];
  return 9 + 11 * std::sqrt(total(c)) + std::min(30.f, c.cells) * .3f;
}
void turfCount() {
  if (turfDay == G.day() && turfSeed == G.seed && turf.size() == (size_t)W.NT) return;
  turfDay = G.day(), turfSeed = G.seed;
  turf.assign(W.NT, -1);
  grip.assign(W.NT, 0);
  take.assign(MAXN, 0);
  for (int g = 0; g < (int)G.nat.size(); g++) {
    if (!gang(g)) continue;
    auto& c = G.crime[g];
    float R = crimeReach(g), m = std::sqrt(clampv(c.make[K_PROTECT] / 3, .05f, 1.6f)) * (c.hidden && !c.mob ? .7f : 1);
    V2 o = W.node[c.home];
    int land = homeland(c.home);
    for (int t = 0; t < W.NT; t++) {
      float d = len(W.node[t] - o), k = hold(t) == g ? 1.2f : 0;
      if (d < R) k = std::max(k, (1 - d / R) * m * (homeland(t) == land ? 1 : .35f));
      if (k > grip[t] && k > .04f) grip[t] = k, turf[t] = g;
    }
  }
  for (int t = 0; t < W.NT; t++)
    if (turf[t] >= 0) grip[t] = std::min(1.f, grip[t]), take[turf[t]] += W.town[t].money * grip[t];
  // where the drugs go: the two best customers for whatever a group sells most of
  drugRoutes.clear();
  for (int g = 0; g < (int)G.nat.size(); g++) {
    if (!gang(g)) continue;
    auto& c = G.crime[g];
    int p = int(std::max_element(c.make, c.make + 4) - c.make);
    if (c.make[p] < .4f) continue;
    float a = 0, b = 0;
    int x = -1, y = -1, land = landlord(g);
    for (int n = 0; n < (int)G.nat.size(); n++) {
      if (!G.nat[n].alive || G.nat[n].kind || n == land || G.crime[n].legal >> p & 1) continue;
      float d = len(W.node[G.nat[n].cap] - W.node[c.home]), v = std::sqrt(ecoDay(n)) / (1 + d / 350);
      if (v > a)
        b = a, y = x, a = v, x = n;
      else if (v > b)
        b = v, y = n;
    }
    if (x >= 0) drugRoutes.push_back({g, x, (uint8_t)p, c.make[p]});
    if (y >= 0 && c.make[p] > 1.4f) drugRoutes.push_back({g, y, (uint8_t)p, c.make[p] * .6f});
  }
}
float gripOn(int t, int* who) {
  if (turf.size() != (size_t)W.NT || turfSeed != G.seed) turfCount();
  int g = turf[t];
  if (g >= 0 && !gang(g)) g = -1;
  if (who) *who = g;
  return g >= 0 ? grip[t] : 0;
}

/* ---------- money ---------- */
float crimeIncome(int n) {
  if (!ok(n)) return 0;
  auto& c = G.crime[n];
  if (G.nat[n].kind == STATE) {
    float e = ecoDay(n);
    return c.tax - c.lost * .3f - e * (.02f * std::max(0.f, c.police - police0(n)) + .016f * std::max(0.f, c.clean - .2f));
  }
  if (c.home < 0) return 0;
  float s = 0;
  for (float x : c.earn) s += x;
  return s;
}
float crimeBribes(int n) { return gang(n) ? crimeIncome(n) * G.crime[n].bribe * .3f : 0; }
float racketCost(int n, int r) {
  auto& c = G.crime[n];
  return (3 + 2.4f * c.make[r]) / std::max(.4f, suits(r, std::max(0, c.home)));
}
string growRacket(int n, int r) {
  if (!gang(n)) return "Not possible";
  auto& c = G.crime[n];
  bool fr = G.freeAll && n == G.player;
  if (c.make[r] >= 6) return "It's as big as it can get";
  if (r < 4 && year() < 1960) return "There is no market for it yet";
  if (total(c) > 4 + c.cells * .3f && !fr) return "Not enough people to run more. Hidden members grow by themselves over time";
  float k = racketCost(n, r);
  if (!fr) {
    if (G.nat[n].money < k) return "Not enough money";
    G.nat[n].money -= k;
  }
  c.make[r] = std::min(6.f, c.make[r] + .5f);
  c.heat = std::min(100.f, c.heat + 2);
  return "";
}
float gunCost(int e) { return EQ[e].money * .16f * 1.9f * (G.black.size() ? G.black[K_GUNS] : 1); }
string buyGuns(int n, int e, int q) {
  auto& N = G.nat[n];
  bool fr = G.freeAll && n == G.player;
  float k = gunCost(e) * q;
  if (!eqOK(e)) return "Nobody makes those yet";
  if (N.money < k && !fr) return "Not enough money";
  if (!fr) N.money -= k;
  N.stock[e] += q;
  G.black[K_GUNS] = std::min(3.5f, G.black[K_GUNS] + k * .004f);
  if (N.kind == STATE && rnd() < std::min(.35f, .04f + k * .01f)) {  // somebody talked
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (o != n && G.nat[o].alive && G.nat[o].ideo == DEMOCRACY && G.nat[o].kind == STATE) hist_(n, o, -4);
    say(N.name + " has been caught buying weapons on the black market", 5, W.node[N.cap], {n});
    press(P_CRIME, n, -1, N.cap, 4);
  }
  return "";
}
string hireGunmen(int n) {
  if (!gang(n)) return "Not possible";
  auto& c = G.crime[n];
  bool fr = G.freeAll && n == G.player;
  if (c.hidden) return "You are in hiding. Step out into the open first";
  if (c.cells < 5 && !fr) return "Not enough people left to recruit from";
  if (brigades(n) >= brigadeCap(n) && !fr) return "You can't lead more fighters than this. Earn more or take more land";
  if (G.nat[n].money < 1.6 && !fr) return "Not enough money";
  int t = G.nat[n].cap;
  if (hold(t) != n) {
    auto l = townsOf(n);
    if (l.empty()) return "You hold no town to gather them in";
    t = l[0];
  }
  if (!fr) G.nat[n].money -= 1.6, c.cells -= 2.5f;
  auto& u = addUnit(n, G.nat[n].temps[0], t);
  u.org = .7f;
  u.mode = n == G.player ? DEFEND : ATTACK;
  return "";
}
string openFront(int n) {
  if (!gang(n)) return "Not possible";
  auto& c = G.crime[n];
  float k = 2 + c.front * 7;
  if (c.front >= .99f) return "Every shop on the street is yours already";
  if (G.nat[n].money < k) return "Not enough money";
  G.nat[n].money -= k;
  c.front = std::min(1.f, c.front + .15f);
  return "";
}
string scarePolice(int n) {
  if (!gang(n)) return "Not possible";
  auto& c = G.crime[n];
  int h = landlord(n);
  if (h < 0) return "There are no police to frighten";
  if (G.day() - c.actDay < 20) return "Lie low for " + std::to_string(20 - G.day() + c.actDay) + " more days";
  if (G.nat[n].money < .8) return "Not enough money";
  G.nat[n].money -= .8;
  c.actDay = G.day();
  c.heat = std::min(100.f, c.heat + 14);
  auto& s = G.crime[h];
  s.police = std::max(.08f, s.police - .07f);
  s.corrupt = std::min(.95f, s.corrupt + .04f);
  G.nat[h].stab -= 1.5f;
  hist_(n, h, -8);
  say("Police stations in " + W.town[c.home].name + " are staying shut after threats from " + G.nat[n].name, 5, W.node[c.home],
      {n, h});
  return "";
}
string muscleIn(int n, int g) {
  if (!gang(n) || !gang(g) || n == g) return "Not possible";
  auto &c = G.crime[n], &v = G.crime[g];
  if (allied(n, g)) return "They are your friends";
  if (G.day() - c.actDay < 15) return "Lie low for " + std::to_string(15 - G.day() + c.actDay) + " more days";
  if (len(W.node[c.home] - W.node[v.home]) > crimeReach(n) + crimeReach(g)) return "They are too far away";
  if (G.nat[n].money < 1) return "Not enough money";
  G.nat[n].money -= 1;
  c.actDay = G.day();
  float me = c.cells + brigades(n) * 4 + 5, you = v.cells + brigades(g) * 4 + 5;
  bool win = rnd() < clampv(me / (me + you) + .05f, .1f, .85f);
  int r = int(std::max_element(v.make, v.make + RACKETN) - v.make);
  hist_(n, g, -20);
  c.heat = std::min(100.f, c.heat + 8), v.heat = std::min(100.f, v.heat + 5);
  if (win) {
    float k = std::min(v.make[r], .6f);
    v.make[r] -= k, c.make[r] = std::min(6.f, c.make[r] + k * .85f);
    v.cells *= .9f;
    if (n == G.player || g == G.player)
      say(G.nat[n].name + " took over part of the " + string(RACKET[r].name) + " trade from " + G.nat[g].name,
          n == G.player ? 1 : 2, W.node[v.home], {n, g});
    return "";
  }
  c.cells *= .88f;
  if (n == G.player || g == G.player)
    say(G.nat[g].name + " threw " + G.nat[n].name + " out of its streets", g == G.player ? 1 : 2, W.node[v.home], {n, g});
  return n == G.player ? "They were waiting for us. We lost people" : "";
}
string raidGang(int n, int g) {
  if (!ok(n) || !gang(g) || n == g) return "Not possible";
  auto &s = G.crime[n], &c = G.crime[g];
  float k = .4f + ecoDay(n) * .05f;
  if (landlord(g) != n) return "They aren't on your soil";
  if (G.day() - c.raidDay < 12) return "They are on their guard. Wait " + std::to_string(12 - G.day() + c.raidDay) + " more days";
  if (G.nat[n].money < k) return "Not enough money";
  G.nat[n].money -= k;
  c.raidDay = G.day();
  bool win = rnd() < clampv(.22f + .75f * chase(g) + c.heat * .002f, .1f, .92f);
  int r = best(c);
  bool mine = n == G.player || g == G.player;
  if (!win) {
    if (mine)
      say("A raid on " + G.nat[g].name + " found empty rooms. Somebody warned them", g == G.player ? 1 : 2, W.node[c.home],
          {n, g});
    G.nat[n].stab -= .4f;
    return n == G.player ? "Empty rooms. Somebody warned them" : "";
  }
  float v = (float)std::max(0., G.nat[g].money) * .18f * (1 - .5f * c.front);
  G.nat[g].money -= v, G.nat[n].money += v;
  s.seized += v;
  c.make[r] *= .85f;
  c.cells = std::max(0.f, c.cells - (7 + rnd() * 5) * (1 - .3f * c.front));
  c.heat = std::min(100.f, c.heat + 6);
  G.nat[n].stab = std::min(100.f, G.nat[n].stab + .4f);
  hist_(n, g, -6);
  if (mine || (c.make[r] > 2.5f && rnd() < .25f))
    say("Police in " + G.nat[n].name + " raided " + G.nat[g].name + " and seized " +
            (r < 4         ? DRUGS
             : r == K_GUNS ? "guns"
                           : "cash"),
        n == G.player   ? 1
        : g == G.player ? 2
                        : 5,
        W.node[c.home], {n, g});
  if (mine && rnd() < .5f) press(P_CRIME, n, g, c.home, 1);
  return "";
}
string legalise(int n, int d, bool on) {
  if (!ok(n) || d > 3) return "Not possible";
  auto& c = G.crime[n];
  auto& N = G.nat[n];
  c.legal = on ? c.legal | 1 << d : c.legal & ~(1 << d);
  float k = on ? 1.f : -.5f;
  bool soft = d == K_CANNABIS;
  N.happy[CLERGY] = clampv(N.happy[CLERGY] - k * (soft ? .05f : .16f), 0.f, 1.f);
  N.happy[MIDDLE] = clampv(N.happy[MIDDLE] - k * (soft ? -.03f : .10f), 0.f, 1.f);
  N.stab -= soft ? 1 : 5;
  say(N.name + (on ? " now sells " : " has banned ") +
          string(d == K_SYNTH     ? "synthetic drugs"
                 : d == K_HEROIN  ? "heroin"
                 : d == K_COCAINE ? "cocaine"
                                  : "cannabis") +
          (on ? " in licensed shops" : " again"),
      5, W.node[N.cap], {n});
  return "";
}

/* ---------- going to ground and coming back ---------- */
void leaveWars(int n, int days) {
  for (size_t i = 0; i < G.wars.size();) {
    auto& w = G.wars[i];
    bool A = std::count(w.A.begin(), w.A.end(), n), B = std::count(w.B.begin(), w.B.end(), n);
    if (!A && !B) {
      i++;
      continue;
    }
    for (int o : A ? w.B : w.A) G.pact[K(n, o)] = std::max(G.pact[K(n, o)], G.day() + days);
    auto& s = A ? w.A : w.B;
    s.erase(std::remove(s.begin(), s.end(), n), s.end());
    if (s.empty())
      G.wars.erase(G.wars.begin() + i);
    else
      i++;
  }
  rebuildIndex();
}
bool goHide(int n) {
  if (!gang(n) || G.crime[n].hidden || total(G.crime[n]) <= .01f) return false;
  auto& c = G.crime[n];
  auto& N = G.nat[n];
  int h = landlord(n);
  if (h < 0) return false;
  leaveWars(n, 45);
  for (auto& u : G.units)
    if (u.nat == n && !u.dead) u.dead = true, c.cells += 2.5f;
  removeDead();
  G.squads.erase(std::remove_if(G.squads.begin(), G.squads.end(), [&](const Squadron& s) { return s.nat == n; }), G.squads.end());
  G.fleets.erase(std::remove_if(G.fleets.begin(), G.fleets.end(), [&](const Fleet& f) { return f.nat == n; }), G.fleets.end());
  G.landings.erase(std::remove_if(G.landings.begin(), G.landings.end(), [&](const Landing& l) { return l.nat == n; }),
                   G.landings.end());
  N.train.clear(), N.sites.clear();
  N.lord = -1, N.navy = 0;
  c.hidden = 1;
  for (int k = (int)G.clashes.size() - 1; k >= 0; k--)
    if (G.clashes[k].a == n || G.clashes[k].b == n) endClash(G.clashes[k].a, G.clashes[k].b, true);
  for (int t = 0; t < W.NT; t++) {
    if (hold(t) == n) {
      int o = homeland(t);
      giveTown(t, ok(o) && o != n && G.nat[o].alive && !G.nat[o].kind ? o : h);
    }
    if (G.ts[t].legal == n) G.ts[t].legal = G.ts[t].hold;
    if (G.ts[t].core == n) G.ts[t].core = (uint16_t)std::max(0, homeland(t));
  }
  for (size_t q = 0; q < G.own.size(); q++)
    if (G.own[q] == n) setCell((int)q, G.ts[W.area[q]].hold);
  c.cells = clampv(c.cells, 9.f, 90.f);
  c.heat = std::min(100.f, c.heat + 15);
  c.hideDay = G.day();
  c.hideTill = G.day() + 40 + rint_(90);
  N.cap = c.home;
  rebuildIndex();
  removeDead();
  say(N.name + " has lost its last ground and gone into hiding", n == G.player ? 2 : 5, W.node[c.home], {n, h});
  press(P_CRIME, n, h, c.home, 2);
  turfDay = -99;
  return true;
}
vector<int> wayBack(int n) {
  vector<std::pair<float, int>> l;
  if (!gang(n)) return {};
  auto& c = G.crime[n];
  float R = std::max(18.f, crimeReach(n));
  int land = homeland(c.home);
  std::unordered_map<int, int> men;
  for (auto& u : G.units)
    if (!u.dead && u.a < W.NT) men[u.a]++;
  for (int t = 0; t < W.NT; t++) {
    int h = hold(t);
    float d = len(W.node[t] - W.node[c.home]);
    if (d > R || G.nat[h].kind || !G.nat[h].alive || G.nat[h].cap == t || allied(h, n)) continue;
    if (W.town[t].name.find(" of ") != string::npos) continue;
    float v = G.ts[t].unrest * 2 + (t == c.home ? .7f : 0) - d / R - men[t] * .4f - std::min(2.f, W.town[t].pop) * .3f +
              (homeland(t) == land ? .5f : 0) + W.town[t].rough * .4f;
    l.push_back({v, t});
  }
  std::sort(l.rbegin(), l.rend());
  vector<int> r;
  for (auto& [v, t] : l) {
    bool close = false;
    for (int q : r) close |= len(W.node[q] - W.node[t]) < 3;
    if (!close) r.push_back(t);
    if (r.size() > 4) break;
  }
  return r;
}
string surface(int n, int t, bool quiet) {
  if (!gang(n) || !G.crime[n].hidden) return "Not possible";
  auto& c = G.crime[n];
  auto& N = G.nat[n];
  int h = hold(t);
  if (c.cells < 6) return "Not enough people. Wait until more have joined";
  if (h == n || G.nat[h].kind || G.nat[h].cap == t) return "Not here";
  c.hidden = 0;
  c.home = t;
  N.cap = t;
  N.host = h;
  N.alive = true;
  float r = clampv(.6f + c.cells * .03f, .8f, 3.2f) * (quiet ? .8f : 1);
  vector<int> got{t};
  for (int q = 0; q < W.NT; q++)
    if (q != t && hold(q) == h && G.nat[h].cap != q && len(W.node[q] - W.node[t]) <= r) got.push_back(q);
  for (int q : got) G.ts[q].hold = (uint16_t)n;
  G.ts[t].legal = (uint16_t)n;
  G.ts[t].b[B_DEPOT] = 1;
  dig(n, h, t, r);
  if (N.temps.empty()) freshTemplates(n);
  int k = clampv(int(c.cells / 6), 2, 14);
  for (int i = 0; i < k; i++) {
    auto& u = addUnit(n, N.temps[i % std::min(2, (int)N.temps.size())], got[i % got.size()]);
    u.org = .85f;
    u.mode = n == G.player ? DEFEND : ATTACK;
  }
  c.cells *= .55f;
  N.stock[RIFLE] = std::max(N.stock[RIFLE], 2500.f + k * 800);
  N.stock[SHELL] = std::max(N.stock[SHELL], 3000.f + k * 900);
  N.stock[TRUCK] = std::max(N.stock[TRUCK], 100.f + k * 20);
  rebuildIndex();
  c.dealDay = G.day();
  if (quiet)
    G.pact[K(n, h)] = G.day() + 120 + rint_(120);
  else {
    G.pact[K(n, h)] = 0;
    c.heat = std::min(100.f, c.heat + 20);
  }
  say(N.name + (quiet ? " has taken over the streets of " : " is back and has seized ") + W.town[t].name,
      n == G.player   ? 1
      : h == G.player ? 2
                      : 3,
      W.node[t], {n, h});
  press(P_CRIME, n, h, t, 3);
  if (!quiet) declareWar(n, h, true);
  sendHome();
  turfDay = -99;
  return "";
}
string truceOffer(int n, int o, double pay) {
  if (!gang(n) || !atWar(n, o)) return "You aren't at war with them";
  auto& c = G.crime[n];
  if (G.nat[n].money < pay) return "Not enough money";
  if (G.day() - c.dealDay < 20) return "Nobody there is ready to talk yet. Try again in a few weeks";
  c.dealDay = G.day();
  float want = (1.5f + G.nat[o].income * 4) * (1.25f - G.crime[o].corrupt) * clampv(power(o) / (power(n) + 60) * .1f, .6f, 2.f);
  if (pay < want * .7f) return "They laughed at the offer";
  if (pay < want && rnd() > (pay / want - .7f) / .3f) return "They want more than that";
  G.nat[n].money -= pay;
  G.nat[o].money += pay * .5f;
  leaveWars(n, 300);
  sendHome();
  G.crime[o].corrupt = std::min(.95f, G.crime[o].corrupt + .05f);
  say(G.nat[o].name + " has quietly stopped fighting " + G.nat[n].name, 4, W.node[c.home], {n, o});
  return "";
}

/* ---------- decisions for the player ---------- */
static void prompts() {
  int P = G.player;
  if (P < 0 || !G.nat[P].alive || G.asks.size() || G.day() < 20 || rnd() > .16f) return;
  auto& N = G.nat[P];
  if (N.kind == STATE) {
    int g = -1;
    for (int i = 0, seen = 0; i < (int)G.nat.size(); i++)
      if (gang(i) && landlord(i) == P && crimeIncome(i) > .05f && !atWar(i, P) && rnd() < 1.f / ++seen) g = i;
    if (g < 0) return;
    auto& c = G.crime[g];
    if (rnd() < .55f) {
      askPlayer(11, g, 0, "A bag of money",
                "A lawyer nobody has met before left " + string("a bag in a minister's car. It comes from ") + G.nat[g].name +
                    ". They want the police to look the other way for a while.",
                {"Keep the money", "Send it back", "Follow the lawyer"});
    } else if (c.hidden)
      askPlayer(13, g, 0, "We know where they sleep",
                "An informer gave up a safe house used by " + G.nat[g].name + " near " + W.town[c.home].name +
                    ". The police can go in tonight, or watch it for longer.",
                {"Go in tonight", "Keep watching"});
    return;
  }
  if (!gang(P)) return;
  int h = landlord(P);
  int rival = -1;
  for (int i = 0, seen = 0; i < (int)G.nat.size(); i++)
    if (i != P && gang(i) && !atWar(i, P) && !allied(i, P) &&
        len(W.node[G.crime[i].home] - W.node[G.crime[P].home]) < crimeReach(i) + crimeReach(P) && rnd() < 1.f / ++seen)
      rival = i;
  if (rival >= 0 && rnd() < .5f)
    askPlayer(12, rival, 1, G.nat[rival].name + " wants to talk",
              "They say there is enough for everyone. You stay on your side of town, they stay on theirs.",
              {"Shake hands", "Take their streets instead"});
  else if (h >= 0)
    askPlayer(12, h, 0, "A friend at the harbour",
              "A customs chief in " + G.nat[h].name + " has gambling debts. For $1.5B he will forget how to count containers.",
              {"Pay him", "Not worth it"});
}
void crimeAnswer(int kind, int from, int data, int opt) {
  int P = G.player;
  if (!ok(P) || !ok(from)) return;
  auto &me = G.crime[P], &c = G.crime[from];
  auto &N = G.nat[P], &F = G.nat[from];
  if (kind == 11 && gang(from)) {
    if (!opt) {
      float v = clampv((float)F.money * .15f, .3f, 6.f);
      N.money += v, F.money -= v;
      me.corrupt = std::min(.95f, me.corrupt + .08f), me.police = std::max(.05f, me.police - .1f);
      c.heat *= .6f;
      if (rnd() < .3f)
        N.stab -= 4, say("Newspapers in " + N.name + " have found out about the money from " + F.name, 2, W.node[N.cap], {P});
    } else if (opt == 1)
      hist_(P, from, -6);
    else {
      c.raidDay = -99;
      string e = raidGang(P, from);
      if (e.size()) say(e, 2, W.node[c.home], {P});
    }
  } else if (kind == 12 && data == 1) {
    if (!opt)
      hist_(P, from, 25), G.pact[K(P, from)] = G.day() + 365;
    else
      me.actDay = -99, muscleIn(P, from);
  } else if (kind == 12 && !opt) {
    if (N.money < 1.5) return;
    N.money -= 1.5;
    me.front = std::min(1.f, me.front + .2f), me.heat *= .75f;
    c.corrupt = std::min(.95f, c.corrupt + .02f);
  } else if (kind == 13 && gang(from)) {
    if (!opt) {
      c.raidDay = -99;
      raidGang(P, from);
    } else
      c.heat = std::min(100.f, c.heat + 30);
  }
}

/* ---------- day by day ---------- */
void underworld() {
  int N = (int)G.nat.size(), d = G.day();
  if ((int)G.crime.size() != MAXN) return;
  if (d % 3 == 0 || turf.size() != (size_t)W.NT || turfSeed != G.seed) turfCount();
  float need[RACKETN], have[RACKETN];
  balance(need, have);
  for (int k = 0; k < RACKETN; k++) {
    float to = clampv(std::pow(need[k] / have[k] / std::max(1e-4f, G.black0[k]), .8f), .35f, 3.5f);
    G.black[k] = clampv(G.black[k] + (to - G.black[k]) * .04f + (rnd() - .5f) * .02f, .3f, 4.f);
  }
  vector<float> lost(N, 0), paid(N, 0);
  for (int g = 0; g < N; g++) {
    if (!gang(g)) continue;
    auto& c = G.crime[g];
    int h = landlord(g);
    float eff = chase(g), leak = clampv(.08f + .45f * eff + c.heat * .0025f - c.front * .14f, .04f, .85f), sum = 0;
    float k = (1 - leak) * (c.hidden && !c.mob ? .6f : 1) * (inWar(g) ? .8f : 1);
    for (int r = 0; r < RACKETN; r++) {
      float v = r == K_PROTECT ? c.make[r] * .02f * std::min(3.f, take[g]) : c.make[r] * .05f * suits(r, c.home) * G.black[r];
      v *= k;
      c.earn[r] += (v - c.earn[r]) * .15f;
      sum += c.earn[r];
    }
    if (c.hidden) G.nat[g].money = std::min(G.nat[g].money, 400.);
    float aim =
        clampv(6 + std::min(1.f, sum * 2.2f) * 55 + G.ts[c.home].unrest * 14 + (G.nat[g].sponsor >= 0 ? 12 : 0), 0.f, 90.f);
    c.cells = std::max(0.f, c.cells + (aim - c.cells) * (aim > c.cells ? .015f : .006f) - eff * (c.hidden ? .16f : .05f));
    c.heat = clampv(c.heat * (1 - .008f - .012f * c.bribe) + sum * .12f + (inWar(g) ? .25f : 0), 0.f, 100.f);
    if (h >= 0) lost[h] += sum, paid[h] += c.bribe * std::min(1.f, sum * 3);
    if (c.hidden && c.cells < 2 && d - c.hideDay > 60 && g != G.player &&
        rnd() < .02f) {  // the last of them have been caught or gone home
      say("The last leaders of " + G.nat[g].name + " have been arrested", 5, W.node[c.home], {g, h});
      if (h >= 0) press(P_CRIME, h, g, c.home, 5);
      c = Crime();
      die(g);
    }
  }
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive || c.kind) continue;
    auto& s = G.crime[n];
    float e = ecoDay(n);
    s.lost += (lost[n] - s.lost) * .1f;
    s.seized *= .98f;
    float ta = 0;
    static const float duty[4] = {.0022f, .0010f, .0016f, .0030f};
    for (int k = 0; k < 4; k++)
      if (s.legal >> k & 1) ta += e * duty[k];
    s.tax += (ta - s.tax) * .03f;
    float to = clampv(corrupt0(n) + std::min(.3f, paid[n] * .05f) - (s.clean - .2f) * .45f, .03f, .95f);
    s.corrupt += (to - s.corrupt) * .006f;
    if (n != G.player) {
      float want = clampv(police0(n) + std::min(.2f, s.lost / std::max(.2f, e) * .8f) - (inWar(n) ? .08f : 0), .1f, .95f);
      s.police += (want - s.police) * .01f;
    } else if (s.police > .7f)
      c.stab -= (s.police - .7f) * .03f;
  }
  if (d % 7 != 5) return;
  for (int t = 0; t < W.NT; t++)
    if (turf[t] >= 0 && turf[t] < N) G.ts[t].unrest = std::max(G.ts[t].unrest, std::min(.45f, G.ts[t].unrest + .006f * grip[t]));
  if (G.freeze) return;
  for (int g = 0; g < N; g++) {
    if (!gang(g)) continue;
    auto& c = G.crime[g];
    auto& A = G.nat[g];
    int h = landlord(g);
    // police
    if (h >= 0 && h != G.player && !atWar(g, h) && rnd() < G.crime[h].police * .10f * (.4f + c.heat * .02f)) raidGang(h, g);
    if (!gang(g)) continue;
    // a government that can't finish them off settles for quiet
    if (h >= 0 && atWar(g, h) && g != G.player && h != G.player && A.kind == MILITANT) {
      for (auto& w : G.wars) {
        bool a = std::count(w.A.begin(), w.A.end(), g), b = std::count(w.B.begin(), w.B.end(), g);
        if ((!a && !b) || w.grand || w.A.size() + w.B.size() > 3 || d - w.since < 35) continue;
        if (rnd() > .05f + .18f * G.crime[h].corrupt * c.bribe + std::max(0.f, 55 - G.nat[h].stab) * .003f) continue;
        leaveWars(g, 200 + rint_(200));
        say(G.nat[h].name + " and " + A.name + " have stopped fighting. Nobody will say what was agreed", 4, W.node[c.home],
            {g, h});
        sendHome();
        break;
      }
    }
    if (g == G.player) continue;
    // spending
    double cash = A.money;
    c.bribe = clampv(.25f + c.heat * .006f, .1f, .9f);
    if (cash > 6 && rnd() < .30f) {
      int r = -1;
      float b = 0;
      for (int k = 0; k < RACKETN; k++) {
        if (c.make[k] <= 0 && rnd() > .06f) continue;
        float v = (.4f + c.make[k]) * G.black[k] * suits(k, c.home) * (.6f + rnd() * .8f);
        if (v > b) b = v, r = k;
      }
      if (r >= 0 && total(c) < (c.mob ? 9 : 8)) growRacket(g, r);
    } else if (cash > 8 && c.front < .8f && rnd() < .1f)
      openFront(g);
    if (!c.hidden) {
      if (cash > 5 && A.stock[RIFLE] < 3000) buyGuns(g, RIFLE, 800);
      if (cash > 5 && A.stock[SHELL] < 4000) buyGuns(g, SHELL, 900);
      if (cash > 9 && brigades(g) < brigadeCap(g) * (inWar(g) ? 1.f : .75f) && c.cells > 9 && rnd() < .5f) hireGunmen(g);
    }
    if (rnd() < .02f) {
      int v = -1;
      for (int o = 0, seen = 0; o < N; o++)
        if (o != g && gang(o) && G.hist[K(g, o)] < -20 && rnd() < 1.f / ++seen) v = o;
      if (v >= 0) muscleIn(g, v);
    }
    // coming back
    if (c.hidden && d >= c.hideTill && h >= 0) {
      auto& H = G.nat[h];
      bool shaky = H.stab < 32 || (inWar(h) && H.stab < 45);
      if (c.mob ? !shaky || rnd() > .05f : (c.cells < 15 || rnd() > (shaky ? .35f : .16f))) continue;
      auto l = wayBack(g);
      if (l.size()) surface(g, l[rint_(std::min(3, (int)l.size()))], rnd() < (c.mob || A.ideo == ANARCHIST ? .9f : .45f));
    }
  }
  prompts();
}
