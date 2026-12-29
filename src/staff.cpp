// Ministers: the people who run the economy, the factories, the building sites, recruiting and research for a player who
// would rather look at the front. They pay the same prices and follow the same rules as the player.
#include "game.h"

const char* STAFFNAME[STAFFN] = {"Treasury", "Arms factories", "Building", "Recruiting", "Research"};
const char* STAFFWHAT[STAFFN] = {
    "Sets taxes and spending, pays off debt, props up banks and settles strikes.",
    "Moves factories to whatever the army is short of, and buys oil, steel and shells before they run out.",
    "Builds industry, arms factories, steelworks and wells, puts depots behind your advance, and invests in goods and power "
    "stations the country is short of.",
    "Sets the draft and trains new brigades close to the front until the army is as big as you want.",
    "Always keeps the scientists on something useful."};

static void note(const string& s) {
  auto& d = G.staff.did;
  d.insert(d.begin(), dateStr(G.tick) + "|" + s);
  if (d.size() > 40) d.resize(40);
}
static string cashy(double v) {  // game money is in billions
  char b[40];
  if (v >= 1000)
    snprintf(b, 40, "$%.1fT", v / 1000);
  else if (v >= 1)
    snprintf(b, 40, "$%.1fB", v);
  else
    snprintf(b, 40, "$%.0fM", std::max(1., v * 1000));
  return b;
}
bool staffed(int job) { return G.player >= 0 && (G.staff.on >> job & 1); }
double staffKeep() {  // what they never touch
  if (G.player < 0) return 0;
  auto& c = G.nat[G.player];
  return (double)std::max(c.costs, c.income) * G.staff.keep * (inWar(G.player) ? .5 : 1);
}
static double spare() { return G.freeAll ? 1e9 : G.nat[G.player].money - staffKeep(); }
static bool nearFoe(int n, int t) {
  for (auto& a : W.adj[t])
    if (a.to < W.NT && atWar(n, hold(a.to))) return true;
  return false;
}
/* ---------- the treasury ---------- */
static void treasury(int n) {
  auto& c = G.nat[n];
  auto& e = G.eco[n];
  bool w = inWar(n), poor = c.lastNet < 0;
  double floor = staffKeep();
  if (c.kind != STATE) return;
  auto taxes = [&](float k) {
    for (float& b : e.band) b = clampv(b * k, .02f, .75f);
  };
  auto lean = [&](float& v, float to, float by) { v += clampv(to - v, -by, by); };
  int aim = G.staff.aim;
  lean(c.spend[4], w ? .8f : aim == 2 ? .6f : .5f, .05f);
  if (c.stab < 42) {  // calm comes before a balanced budget
    bool rich = c.money > floor || !poor;
    if (c.tax[0] > (rich ? .25f : .32f)) taxes(.97f);
    lean(c.spend[0], rich ? .70f : .52f, .03f);
    if (!rich)
      for (int i = 1; i < 4; i++) lean(c.spend[i], .38f, .015f);
  } else if (poor && c.money < floor * 3) {
    if (c.tax[0] < (c.stab > 55 ? .40f : .36f)) taxes(1.03f);
    if (c.tax[1] < .24f) c.tax[1] += .004f;
    lean(c.spend[0], .36f, .02f);
    for (int i = 1; i < 4; i++) lean(c.spend[i], .40f, .015f);
  } else if (!poor && c.money > floor * 2 && c.debt <= 0) {
    if (c.tax[0] > (aim == 0 ? .26f : .29f)) taxes(.985f);
    float top = aim == 0 ? .75f : .62f;
    if (c.lastNet > c.income * .06f)
      for (int i = 0; i < 4; i++)
        if (c.spend[i] < top) lean(c.spend[i], top, .01f);
  }
  if (std::fabs(c.tax[0] - G.staff.told) > .03f) {
    if (G.staff.told > 0) note(c.tax[0] > G.staff.told ? "Raised taxes to close the gap" : "Cut taxes");
    G.staff.told = c.tax[0];
  }
  if (c.debt > 0 && spare() > 0 && !G.freeAll && !w) {
    double p = std::min(c.debt, spare() * (debtShare(n) > .9f ? .4 : aim == 0 ? .10 : .05));
    c.debt -= p, c.money -= p;
    if (p > c.income * 5) note("Paid off " + cashy(p) + " of debt");
  }
  if (e.bank < 6 && ((spare() > ecoDay(n) * 7 && rescueBanks(n, 0).empty()) || rescueBanks(n, 2).empty()))
    note("Rescued the banks");
  if (e.shut > G.day() && debtShare(n) > .9f && poor && e.conf < 48 && callImf(n).empty()) note("Called in the IMF");
}
static void desk(int n) {  // questions that would otherwise stop the clock
  vector<std::array<int, 2>> say_;
  for (auto& a : G.asks) {
    if (a.from != n) continue;
    int g = clampv(a.data, 0, GOODN - 1);
    if (a.kind == 9)
      say_.push_back({a.id, spare() > G.eco[n].out[g] * 9 ? 0 : 2});
    else if (a.kind == 10)
      say_.push_back({a.id, G.nat[n].happy[WORKERS] < .35f || inWar(n) ? 0 : 1});
  }
  for (auto& s : say_) {
    for (auto& a : G.asks)
      if (a.id == s[0])
        note(a.kind == 9 ? (s[1] ? "Let a failing company go" : "Lent a failing company money") : "Settled a strike");
    answer(s[0], s[1]);
  }
}
/* ---------- arms ---------- */
static void kit(const Template& t, float* need) {
  for (uint8_t b : t.bns) {
    need[RIFLE] += BN[b].need[0];
    need[TRUCK] += BN[b].need[2];
    need[AFV] += BN[b].need[3];
    need[TANK] += BN[b].need[4];
    need[GUN] += BN[b].need[5];
    need[AA] += BN[b].need[6];
  }
}
static int armyAim(int n) { return int(brigadeCap(n) * G.staff.size + .5f); }
static void arms(int n) {
  auto& c = G.nat[n];
  bool w = inWar(n);
  // stores first: nothing works without fuel, steel and shells
  auto buy = [&](int what, float have, float want, const char* nm) {
    if (have >= want || G.freeAll) return;
    float unit = G.price[what] * 1.1f * (what == 2 ? .012f : 1);
    double cash = w ? std::max(0., c.money * .4) : std::max(0., spare() * .3);  // in a war this comes before any reserve
    float q = std::min(want - have, float(cash / std::max(.0001f, unit)));
    if (q > want * .05f && trade(n, what, q).empty() && G.day() - G.staff.shop[what] > 75)
      G.staff.shop[what] = G.day(), note(string("Bought ") + nm);
  };
  buy(0, c.oil, std::max(12.f, (c.oilUse - c.oilDay) * 45), "oil");
  buy(1, c.steel, std::max(12.f, (c.steelUse - c.steelDay) * 30), "steel");
  buy(2, c.stock[SHELL], c.want[SHELL] * (w ? .45f : .2f), "shells");
  if (c.oil > 220 && c.oilDay > c.oilUse) trade(n, 0, -50);
  if (c.steel > 280 && c.steelDay > c.steelUse) trade(n, 1, -60);
  // how many factories each line needs to cover what is used and fill the stores in about two months
  float goal[EQN], need[EQN] = {}, all = 0;
  for (int i = 0; i < EQN; i++)
    goal[i] = c.want[i] * (G.staff.aim == 2 && spare() > 0 ? 2.5f
                           : w || G.staff.aim == 2         ? 1.25f
                                                           : 1.f);  // stockpile while there is money
  if (staffed(SF_TROOPS) && brigades(n) < armyAim(n) && c.temps.size()) {
    float k[EQN] = {};
    for (auto& t : c.temps) kit(t, k);
    for (int i = 0; i < EQN; i++) goal[i] += k[i] * (w ? 2.f : 1.f) / c.temps.size() * 3;
  }
  int spoken = 0;
  for (auto& l : c.lines)
    if (l.eq == SHIP || l.eq == NUKE) spoken += l.fac;  // warships and warheads are the player's own business
  int room = std::max(0, c.facs - spoken);
  for (int i = 0; i < EQN; i++) {
    if (!eqOK(i) || i == SHIP || i == NUKE || goal[i] <= 0) continue;
    float gap = std::max(0.f, goal[i] - c.stock[i]);
    float a = (c.used[i] * .1f + gap / 60) * EQ[i].days;
    if (i == RIFLE || i == SHELL) a *= 1.35f;
    need[i] = std::min(a, room * .5f);
    all += need[i];
  }
  if (all <= 0) return;
  float k = all > room ? room / all : 1;
  if (!w && c.money < staffKeep() * .3 && !G.freeAll) k *= .6f;  // don't arm the country into debt
  for (int i = 0; i < EQN; i++) {
    if (need[i] <= 0 && !(eqOK(i) && i != SHIP && i != NUKE)) continue;
    Line* l = nullptr;
    for (auto& x : c.lines)
      if (x.eq == i) l = &x;
    if (!l && need[i] * k < .5f) continue;
    if (!l) {
      Line x;
      x.eq = (uint8_t)i, x.fac = 0;
      c.lines.push_back(x);
      l = &c.lines.back();
    }
    int to = int(need[i] * k + .5f), step_ = std::max(1, c.facs / 6);
    l->fac += clampv(to - l->fac, -step_, step_);
  }
  int used = 0;
  for (auto& l : c.lines) used += l.fac;
  for (; used > c.facs; used--) {
    Line* big = nullptr;
    for (auto& l : c.lines)
      if (l.eq != SHIP && l.eq != NUKE && l.fac > 0 && (!big || l.fac > big->fac)) big = &l;
    if (!big) break;
    big->fac--;
  }
}
/* ---------- building ---------- */
static void builders(int n) {
  auto& c = G.nat[n];
  bool w = inWar(n);
  int aim = G.staff.aim;
  std::map<int, int> made;
  auto put = [&](int t, Build b) {
    if (!build(n, t, b).empty()) return false;
    made[b]++, G.staff.built++;
    return true;
  };
  if (w) {
    int k = 0;
    for (auto& u : G.units) {  // depots follow the advance
      if (u.nat != n || u.dead || u.cutoff || u.supKm < 170 || u.a >= W.NT || k >= 3) continue;
      if (hold(u.a) == n && !G.ts[u.a].b[B_DEPOT] && G.ts[u.a].siege <= 0) k += put(u.a, B_DEPOT);
    }
  }
  // in a war the money goes to brigades first
  if (w && staffed(SF_TROOPS) && brigades(n) + (int)c.train.size() < armyAim(n) * .8f && spare() < staffKeep() * 4) return;
  if (c.kind == STATE || c.kind == UPRISING) {
    bool foeAir = false;
    for (auto& s : G.squads) foeAir |= atWar(n, s.nat);
    float need = spare() * .5;
    auto price = [&](int t, int b) { return BLD[b].money * (1 + .35f * G.ts[t].b[b]) * (.4f + .6f * c.wage); };
    for (int go = 0; go < 3; go++) {
      int bt = -1, bb = -1;
      float best = 0;
      for (int t : townsOf(n)) {
        auto& s = G.ts[t];
        if (s.unrest > .7f || s.siege > 0) continue;
        bool edge = w && nearFoe(n, t);
        auto& x = W.town[t];
        float f = s.legal != n ? .35f : s.core == n || s.core >= G.nat.size() ? 1.f : .6f;
        auto offer = [&](int b, float gain) {
          if (s.b[b] >= BLD[b].max || gain <= 0) return;
          float p = price(t, b);
          if (!G.freeAll && p > need) return;
          gain *= .85f + .3f * rnd();
          if (gain / p > best) best = gain / p, bt = t, bb = b;
        };
        if (edge) {
          if (aim != 0 && power(n) < 40 + c.lost) offer(B_FORT, .02f);
          continue;
        }
        offer(B_CIV, (.05f + .15f * x.money) * f * (aim == 0 ? 1.7f : aim == 1 ? 1.f : .45f));
        offer(B_FACTORY, .075f * (w ? 1.5f : 1.f) * (aim == 0 ? .45f : aim == 1 ? 1.f : 2.f) * (f > .5f));
        if (c.steelDay < c.steelUse * 1.1f) offer(B_MINE, (.03f + .2f * x.steel) * f * 2.2f);
        if (c.oilDay < c.oilUse * 1.1f && x.oil >= .004f) offer(B_WELL, .3f * x.oil * f * 5);
        if (foeAir && w && (t == c.cap || s.b[B_FACTORY] > 1)) offer(B_RAIL, .03f / (1 + s.b[B_RAIL]));
      }
      if (bt < 0 || !put(bt, (Build)bb)) break;
      need -= price(bt, bb);
    }
  }
  if (made.size()) {
    string s;
    for (auto& [b, k] : made) s += (s.empty() ? "" : ", ") + string(BLD[b].name) + (k > 1 ? " x" + std::to_string(k) : "");
    note("Started: " + s);
  }
  // goods and power stations the country is short of
  if (c.kind != STATE || G.day() % 6) return;
  auto& e = G.eco[n];
  int busy = 0;
  bool pw = false;
  for (auto& j : G.jobs) busy += j.nat == n, pw |= j.nat == n && j.kind == 1;
  if (busy >= 6) return;
  if (e.met[POWER] < .985f && year() >= 1895 && !pw) {
    int bp = -1;
    float lo = 1e9f;
    for (int p = 0; p < PLANTN; p++)
      if (plantOK(p))
        if (float v = plantCost(n, p) * (1 + plantDays(p) / 400.f); v < lo) lo = v, bp = p;
    if (bp >= 0 && (G.freeAll || plantCost(n, bp) < spare()) && buildPlant(n, bp).empty()) note("Ordered a power station");
    return;
  }
  int bg = -1;
  float lo = .985f;
  for (int g = 0; g < GOODN; g++) {
    bool twice = false;
    for (auto& j : G.jobs) twice |= j.nat == n && !j.kind && j.what == g;
    if (g == POWER || twice || e.need[g] <= 0 || e.met[g] >= lo) continue;
    if (!G.freeAll && investCost(n, g) > spare() * .6) continue;
    lo = e.met[g], bg = g;
  }
  if (bg >= 0 && invest(n, bg).empty()) note("Invested in " + string(GOOD[bg].name));
}
/* ---------- the army ---------- */
static void troops(int n) {
  auto& c = G.nat[n];
  bool w = inWar(n);
  int have = brigades(n) + (int)c.train.size(), want = armyAim(n);
  // the draft only goes as far as it has to
  bool thin = c.men < std::max(4, want - have) * 2.5f, losing = false;
  if (w) {
    float us = power(n), them = 0;
    for (int o : enemiesOf(n)) them += power(o);
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (o != n && G.nat[o].alive && allied(n, o) && inWar(o)) us += power(o) * .5f;
    losing = them > us * 1.15f;
  }
  int dr = c.kind ? 2 : w ? 1 + (losing || thin) + (losing && thin && have < want / 2) : have < want && c.men < 8 ? 1 : 0;
  if (c.stab < 45) dr = std::min(dr, c.kind ? 2 : 1);
  if (dr != c.draft && G.day() - G.staff.drafted < 20) dr = c.draft;  // no flapping about
  if (dr != c.draft) {
    note(dr > c.draft ? "Widened the draft" : "Eased the draft");
    c.draft = (uint8_t)dr, G.staff.drafted = G.day();
  }
  if (have >= want || c.temps.empty()) return;
  if (!G.freeAll && !(c.lastNet > 0 || c.money > -c.lastNet * 250)) return;
  if (!G.freeAll && spare() <= 0) return;
  size_t camp = w ? 8 : G.staff.aim == 2 ? 2 + std::min(6, c.facs / 5) : 2;
  int at = c.cap;
  if (w) {  // a quiet town as near the fighting as it gets, so they don't march across the country
    vector<int> edge, l = townsOf(n);
    for (int t : l)
      if (nearFoe(n, t)) edge.push_back(t);
    if (edge.size()) {
      int f = edge[rint_((int)edge.size())];
      float bd = 1e9f;
      for (int t : l) {
        auto& s = G.ts[t];
        if (s.legal != n || s.unrest > .6f || s.siege > 0 || nearFoe(n, t)) continue;
        if (float d = len(W.node[t] - W.node[f]); d < bd) bd = d, at = t;
      }
    }
  }
  std::map<string, int> made;
  for (int k = 0; k < (w || G.staff.aim == 2 ? 3 : 1) && c.train.size() < camp && have < want; k++) {
    // the best brigade there is kit for, then plainer ones
    int bi = -1;
    float bs = 0;
    for (size_t i = 0; i < c.temps.size(); i++) {
      float q[EQN] = {}, ok = 1, str = 0;
      kit(c.temps[i], q);
      if (c.temps[i].bns.empty()) continue;
      for (int j = 0; j < EQN; j++)
        if (eqOK(j) && q[j] > 0 && !G.freeAll) {
          if (q[j] > c.stock[j]) ok = 0;
          ok *= clampv(c.stock[j] / (q[j] * 3), .25f, 1.f);
        }
      if (!G.freeAll && templateCost(c.temps[i]) * (.4f + .6f * c.wage) > spare()) continue;
      for (uint8_t b : c.temps[i].bns) str += BN[b].atk + BN[b].def;
      float s = ok * str * (.5f + rnd());
      if (s > bs) bs = s, bi = (int)i;
    }
    if (bi < 0 || !recruit(n, c.temps[bi], at).empty()) break;
    made[c.temps[bi].name]++, have++, G.staff.raised++;
  }
  for (auto& [nm, k] : made) note("Training " + nm + (k > 1 ? " x" + std::to_string(k) : "") + " at " + W.town[at].name);
}
/* ---------- research ---------- */
static void lab(int n) {
  auto& c = G.nat[n];
  if (c.res >= 0) return;
  static const float like[3][6] = {
      {2.6f, .8f, .8f, .7f, 1.2f, 1.2f}, {1.5f, 1.2f, 1.2f, 1, 1.2f, 1.1f}, {.9f, 1.6f, 1.6f, 1.3f, 1.3f, 1.4f}};
  int b = -1;
  float bs = 0;
  for (int i = 0; i < 6; i++) {
    if (c.tech[i] >= 8 || (!G.freeAll && techCost(n, i) > spare())) continue;
    float s = like[clampv<int>(G.staff.aim, 0, 2)][i] / (1 + c.tech[i]);
    if (s > bs) bs = s, b = i;
  }
  if (b >= 0 && research(n, b).empty()) note("Research: " + string(TECH[b]));
}
void staffDay() {
  int n = G.player, d = G.day();
  if (n < 0 || n >= (int)G.nat.size() || !G.staff.on || !G.nat[n].alive || hiding(n)) return;
  if (staffed(SF_MONEY)) {
    desk(n);
    if (d % 4 == 0) treasury(n);
  }
  if (staffed(SF_ARMS) && d % 3 == 1) arms(n);
  if (staffed(SF_LAB)) lab(n);
  if (staffed(SF_TROOPS) && d % 2 == 0) troops(n);
  if (staffed(SF_BUILD) && d % 3 == 0) builders(n);
}
