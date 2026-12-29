// Countries and what they want from each other: starting the world, diplomacy, war and peace, the AI, and factions you make
// yourself.
#include "game.h"
#include <tuple>
static const char* NATO =
    "USA CAN GBR FRA DEU ITA ESP PRT NLD BEL LUX DNK NOR ISL GRC TUR POL CZE SVK HUN ROU BGR HRV SVN ALB MNE MKD EST LVA LTU FIN "
    "SWE ";
static const char* CSTO = "RUS BLR KAZ KGZ TJK ";
static const char* PACTS = "USA-JPN USA-KOR USA-AUS USA-PHL CHN-PRK AUS-NZL RUS-PRK SAU-PAK ";
static const char* FEUD =
    "IND-PAK:-60 KOR-PRK:-70 RUS-UKR:-85 ISR-IRN:-85 CHN-TWN:-60 GRC-TUR:-20 ARM-AZE:-55 USA-RUS:-40 USA-IRN:-60 USA-PRK:-60 "
    "SAU-IRN:-35 ETH-ERI:-45 CHN-IND:-25 DZA-MAR:-45 VEN-GUY:-45 SRB-KOS:-55 SDN-SDS:-30 USA-CHN:-25 JPN-PRK:-55 JPN-CHN:-20 "
    "COD-RWA:-55 ISR-SYR:-45 ISR-LBN:-40 THA-KHM:-35 AFG-PAK:-40 POL-RUS:-45 EST-RUS:-40 LVA-RUS:-40 LTU-RUS:-40 GBR-ARG:-25 "
    "BOL-CHL:-20 SAU-YEM:-30 ISR-PSX:-60 USA-VEN:-35 USA-CUB:-35 GBR-RUS:-40 MDA-RUS:-30 GEO-RUS:-45 EGY-ETH:-25 ";
static const char* MONA = "SAU ARE QAT KWT BHR OMN JOR MAR BRN SWZ ";
static const char* SOCI = "CHN CUB VNM LAO PRK ";
static const char* JUNT = "MMR MLI BFA NER SDN MDG GNB ";
static const char* RELI = "IRN AFG ";
static const char* NATI =
    "RUS BLR SYR ERI TKM AZE VEN NIC EGY DZA KAZ UZB TJK CMR COG GNQ TCD RWA UGA DJI ETH ZWE BDI KHM SDS GIN TGO LBY ";
static const char* DEMO = "USA CAN GBR FRA DEU ITA ESP JPN KOR AUS ";
int typeIdx(const string& c) {
  for (size_t i = 0; i < G.nat.size(); i++)
    if (G.nat[i].code == c) return (int)i;
  return -1;
}
static bool in(const char* l, const string& c) { return strstr(l, (c + " ").c_str()) != nullptr; }
string dateStr(int tick, bool hour) {
  static const char* mn[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  static const int md[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int d = tick / TICKS + dayNo(G.y0, G.m0, G.d0) - dayNo(G.y0, 1, 1), y = G.y0, m = 0;
  for (;;) {
    int L = y % 4 == 0 ? 366 : 365;
    if (d < L) break;
    d -= L;
    y++;
  }
  for (;; m++) {
    int L = md[m] + (m == 1 && y % 4 == 0);
    if (d < L) break;
    d -= L;
  }
  char b[64];
  if (hour)
    snprintf(b, 64, "%d %s %d  %02d:00", d + 1, mn[m], y, tick % TICKS * 24 / TICKS);
  else
    snprintf(b, 64, "%d %s %d", d + 1, mn[m], y);
  return b;
}
void say(const string& t, int k, V2 p, std::initializer_list<int> who) {
  bool me = false;
  for (int w : who) me |= w >= 0 && w == G.player;
  G.log.push_back({G.tick, t, (uint8_t)k, p, me});
  if (k >= 3) recNews(t, p, me);
  if (G.log.size() > 400) G.log.erase(G.log.begin(), G.log.begin() + 100);
}
static float hist(int a, int b) { return G.hist[K(a, b)]; }
static void addHist(int a, int b, float v) {
  if (a != b) G.hist[K(a, b)] = (int8_t)clampv(hist(a, b) + v, -100.f, 100.f);
}
static void setAlly(int a, int b, bool v) { G.ally[a * MAXN + b] = G.ally[b * MAXN + a] = v; }
static void setTrade(int a, int b, bool v) { G.trade[a * MAXN + b] = G.trade[b * MAXN + a] = v; }
static const char* FIRST[] = {"Adrian", "Mara", "Tomas", "Ilse",  "Karim", "Nadia", "Viktor", "Lena", "Omar", "Sofia",
                              "Daniel", "Yara", "Pavel", "Amara", "Hugo",  "Rana",  "Marcus", "Elif", "Joon", "Priya"};
static const char* LAST[] = {"Voss",  "Harlan", "Dekker", "Sabry",  "Moreau", "Lindqvist", "Okoro", "Petrak", "Rahal", "Castell",
                             "Novik", "Aldana", "Farouk", "Brandt", "Ito",    "Mendes",    "Kaya",  "Sorin",  "Walsh", "Duarte"};
static void people(Nation& n) {
  n.figs.clear();
  int fa = rint_(20), la = rint_(20);
  for (int i = 0; i < 6; i++) {
    Figure f;
    f.name = string(FIRST[(fa + i * 7) % 20]) + " " + LAST[(la + i * 3) % 20];
    f.role = (uint8_t)i;
    static const Cls c[] = {MIDDLE, MILITARY, BUSINESS, MILITARY, WORKERS, MIDDLE};
    f.cls = c[i];
    if (i == 4 && rnd() < .5f) f.cls = rnd() < .5f ? FARMERS : CLERGY;
    f.loyalty = .45f + rnd() * .4f;
    f.power = .15f + rnd() * .5f;
    f.wantPol = rint_(POLN);
    float b = -9;
    for (int o = 0; o < 3; o++)
      if (POL[f.wantPol].like[f.cls][o] > b) b = POL[f.wantPol].like[f.cls][o], f.wantOpt = o;
    n.figs.push_back(f);
  }
}
static void templates(Nation& n) {
  int y = year();
  if (n.kind == STATE && y < 1917) {
    n.temps = {{"Infantry Brigade", {INF, INF, INF, ARTY}}, {"Guards Brigade", {INF, INF, INF, INF, ARTY, ENGR}},
               {"Cavalry Brigade", {RECON, RECON, RECON}},  {"Light Brigade", {INF, INF, RECON}},
               {"Artillery Brigade", {ARTY, ARTY, ARTY}},   {"Pioneer Brigade", {INF, INF, ENGR, ENGR}},
               {"Reserve Brigade", {INF, INF, MILITIA}}};
    return;
  }
  if (n.kind == STATE && y < 1930) {
    n.temps = {{"Infantry Brigade", {INF, INF, INF, ARTY}}, {"Assault Brigade", {SOF, SOF, INF, ARTY}},
               {"Tank Brigade", {ARMOR, INF, INF, ARTY}},   {"Cavalry Brigade", {RECON, RECON, RECON}},
               {"Artillery Brigade", {ARTY, ARTY, ARTY}},   {"Pioneer Brigade", {INF, INF, ENGR, ENGR}},
               {"Reserve Brigade", {INF, INF, MILITIA}}};
    return;
  }
  if (n.kind == STATE && y < 1946) {
    n.temps = {{"Infantry Brigade", {INF, INF, INF, ARTY}},       {"Mechanised Brigade", {MECH, MOTOR, ARMOR, ARTY}},
               {"Armoured Brigade", {ARMOR, ARMOR, MOTOR, ARTY}}, {"Motor Brigade", {MOTOR, MOTOR, RECON, ARTY}},
               {"Artillery Brigade", {ARTY, ARTY, ARTY, AIRDEF}}, {"Commando Brigade", {SOF, SOF, ENGR}},
               {"Reserve Brigade", {INF, INF, MILITIA}}};
    return;
  }
  if (n.kind)
    n.temps = {
        {"Militia", {MILITIA, MILITIA, MILITIA}}, {"Fighters", {INF, INF, MILITIA, RECON}}, {"Raiders", {SOF, RECON, MOTOR}}};
  else {
    n.temps = {{"Infantry Brigade", {INF, INF, INF, ARTY}},
               {"Mechanised Brigade", {MECH, MECH, ARMOR, ARTY}},
               {"Armoured Brigade", {ARMOR, ARMOR, MECH, ARTY, AIRDEF}},
               {"Motor Brigade", {MOTOR, MOTOR, RECON, ARTY}},
               {"Artillery Brigade", {ARTY, ARTY, ARTY, AIRDEF}},
               {"Special Forces", {SOF, SOF, RECON}},
               {"Reserve Brigade", {INF, INF, MILITIA}}};
  }
}
void freshTemplates(int n) { templates(G.nat[n]); }
static void lines(Nation& n, int facs) {
  n.lines.clear();
  auto add = [&](int e, float s) {
    if (!eqOK(e)) return;
    int k = std::max(int(n.kind ? (e == RIFLE || e == SHELL) : e <= TRUCK), int(facs * s + .5f));
    if (k > 0) {
      Line l;
      l.eq = (uint8_t)e;
      l.fac = k;
      l.eff = .7f;
      n.lines.push_back(l);
    }
  };
  add(SHELL, .34f);
  add(RIFLE, .1f);
  add(TRUCK, .1f);
  if (!n.kind) {
    add(AFV, .12f);
    add(TANK, .1f);
    add(GUN, .08f);
    add(AA, .05f);
    add(BOMB, .05f);
    if (n.q > 1) add(JET, .06f);
  }
  add(DRONE, .05f);
  add(ROCKET, .03f);
  if (n.want[OWDRONE] > 0) add(OWDRONE, .05f);
  if (n.want[MISSILE] > 0) add(MISSILE, .05f);
  if (n.want[BALLISTIC] > 0) add(BALLISTIC, .05f);
  if (n.navy >= 6) add(SHIP, .025f);
}
static vector<Nation> first;
const vector<Nation>& modernNations() { return first; }
void newGame(int player, float aggr, const Scenario* sc) {
  vector<Nation> base;
  for (auto& n : G.nat)
    if (n.flag >= 0) {
      Nation b;
      b.code = n.code;
      b.name = n.name;
      b.cont = n.cont;
      b.cap = n.cap;
      b.seq[0] = n.seq[0];
      b.seq[1] = n.seq[1];
      b.navy = n.navy;
      b.q = n.q;
      b.pop = n.pop;
      b.gdp0 = n.gdp0;
      b.flag = n.flag;
      std::copy(n.col, n.col + 3, b.col);
      base.push_back(b);
    }
  if (first.empty()) first = base;
  uint32_t sd = G.seed;
  G = Game();
  G.seed = sd * 31 + 77;
  G.nat = first;
  G.nat.reserve(MAXN);
  G.player = player;
  G.aiAggr = aggr;
  G.hist.assign(MAXN * MAXN, 0);
  G.ally.assign(MAXN * MAXN, 0);
  G.trade.assign(MAXN * MAXN, 0);
  G.pact.assign(MAXN * MAXN, 0);
  G.ts.assign(W.NT, TownState());
  G.own.assign(W.area.size(), SEA);
  modernTowns();
  for (size_t c = 0; c < W.area.size(); c++)
    if (W.area[c] != SEA) G.own[c] = (uint16_t)W.town[W.area[c]].nat;
  bool old = false;
  if (sc) {
    scenarioWorld(*sc);
    G.scene = sc->title;
    old = sc->y < 2010;
    G.aiWars = 0;
  }
  G.crime.assign(MAXN, Crime());
  G.black.fill(1), G.black0.fill(1);
  for (int n = 0; n < MAXN; n++) ecoFresh(n);
  int N = (int)G.nat.size();
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    s.hold = s.legal = s.core = (uint16_t)W.town[t].nat;
  }
  for (size_t c = 0; c < W.area.size(); c++)
    if (G.own[c] != SEA) G.nat[G.own[c]].cells++;
  allDirty = true;
  dirtyBlocks.clear();
  for (int i = 0; i < N; i++)
    for (int j = 0; j < i; j++)
      G.hist[K(i, j)] = (int8_t)std::lround((rnd() + rnd() - 1) * 26 + (G.nat[i].cont == G.nat[j].cont ? 6 : 0));
  if (!old)
    for (const char* p = FEUD; *p; p = strchr(p, ' ') + 1) {
      int a = typeIdx(string(p, 3)), b = typeIdx(string(p + 4, 3));
      if (a >= 0 && b >= 0) G.hist[K(a, b)] = (int8_t)atoi(p + 8);
    }
  auto bloc = [&](const char* name, const char* l) {
    Bloc b;
    b.name = name;
    for (int i = 0; i < N; i++)
      if (in(l, G.nat[i].code)) b.m.push_back(i);
    for (int a : b.m)
      for (int c : b.m)
        if (a < c) {
          setAlly(a, c, true);
          G.hist[K(a, c)] = (int8_t)std::max<float>(hist(a, c), 40.f + rint_(25));
        }
    G.blocs.push_back(b);
  };
  if (!old) bloc("NATO", NATO), bloc("CSTO", CSTO);
  if (!old)
    for (const char* p = PACTS; *p; p = strchr(p, ' ') + 1) {
      int a = typeIdx(string(p, 3)), b = typeIdx(string(p + 4, 3));
      if (a >= 0 && b >= 0) setAlly(a, b, true), G.hist[K(a, b)] = 55;
    }
  vector<vector<int>> tl(N);
  for (int t = 0; t < W.NT; t++) tl[W.town[t].nat].push_back(t);
  for (int n = 0; n < N; n++) G.nat[n].alive = !tl[n].empty();
  if (sc) {
    scenarioPolitics(*sc);
    for (auto& w : sc->cmd)  // old enemies watch each other's borders from the first day
      if (w[0] == "war")
        for (size_t i = 2, m = std::find(w.begin(), w.end(), "/") - w.begin(); i < m; i++)
          for (size_t j = m + 1; j < w.size(); j++)
            if (typeIdx(w[i]) >= 0 && typeIdx(w[j]) >= 0) G.hist[K(typeIdx(w[i]), typeIdx(w[j]))] = -80;
  }
  rebuildIndex();
  economy();
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    float st = 0, oi = 0, sl = 0;
    for (int t : tl[n]) st += W.town[t].money, oi += W.town[t].oil, sl += W.town[t].steel;
    c.start = std::max(.02f, st);
    c.money = std::max(12.f, st * 50);
    c.men = std::max(15.f, c.pop * .9f) * (1 + (G.total - 1) * 1.6f);
    c.oil = std::max(20.f, oi * 50);
    c.steel = std::max(20.f, sl * 50);
    c.stab = 52 + rnd() * 20;
    c.aggr = std::pow(rnd(), 2.2f);
    auto& cd = c.code;
    if (!c.fixedIdeo)
      c.ideo = in(MONA, cd)   ? MONARCHY
               : in(SOCI, cd) ? SOCIALIST
               : in(JUNT, cd) ? JUNTA
               : in(RELI, cd) ? RELIGIOUS
               : in(NATI, cd) ? NATIONALIST
                              : DEMOCRACY;
    if (c.ideo != DEMOCRACY) {
      c.pol[0] = c.ideo == MONARCHY ? 1 : 2;
      c.pol[1] = 1;
    } else
      c.pol[0] = in(DEMO, cd) ? 0 : 1;
    c.pol[2] = c.ideo == SOCIALIST ? 0 : 1;
    c.pol[3] = 1;
    c.pol[4] = c.ideo == RELIGIOUS ? 2 : 1;
    c.pol[5] = 1;
    c.pol[6] = c.ideo == SOCIALIST ? 2 : 1;
    c.pol[7] = c.ideo == DEMOCRACY ? 0 : 1;
    c.think = n % 8;
    people(c);
    templates(c);
    float pc = c.gdp0 * 1000 / std::max(.05f, c.pop);
    c.wage = clampv(pc / 22000, .10f, 1.f);
    int div = std::max(n == player ? 3 : 1, c.seq[0]);
    int nb = std::max(2, int(div * 2.2f));
    if (sc && n < (int)G.brig.size() && (old || G.brig[n] >= 0)) nb = G.brig[n];
    if (old) {  // big old armies were paid far less than soldiers are now
      float raw = nb * .042f + c.seq[1] * .05f + c.navy * .03f;
      c.wage = clampv(std::min(c.wage, .28f * c.start / std::max(.01f, raw)), .02f, 1.f);
      if (nb > 18) c.draft = 2;
    }
    vector<int> bord;
    for (int t : tl[n])
      for (auto& a : W.adj[t])
        if (!W.edge[a.e].sea && W.town[a.to].nat != n) {
          bord.push_back(t);
          for (int k = 0; k < (hist(n, W.town[a.to].nat) < -30 ? 5 : hist(n, W.town[a.to].nat) > 34 ? 0 : 1); k++)
            bord.push_back(t);
          break;
        }  // more troops face old enemies
    vector<int> dep;
    vector<int> pl = tl[n];
    std::sort(pl.begin(), pl.end(), [](int a, int b) { return W.town[a].pop > W.town[b].pop; });
    for (int t : pl) {
      bool ok = dep.size() < 40;
      for (int d : dep)
        if (len(W.node[d] - W.node[t]) * W.kmPer(W.node[t].y) < 200) ok = false;
      if (ok) dep.push_back(t), G.ts[t].b[B_DEPOT] = 1;
    }
    int ab = std::max(c.seq[1] > 0 ? 1 : 0, std::min<int>(12, (c.seq[1] + 3) / 4));
    for (int i = 0; i < ab && i < (int)pl.size(); i++) G.ts[pl[i * 3 % pl.size()]].b[B_AIRBASE] = 2;
    G.ts[c.cap].b[B_CIV] = 1;
    if (year() >= 1960 && !c.kind) {  // missiles and guns round the places that matter
      int lv = c.code == "ISR" ? 3 : c.seq[1] > 12 ? 2 : c.seq[1] > 1 ? 1 : 0;
      G.ts[c.cap].b[B_RAIL] = (uint8_t)lv;
      for (int i = 0; i < std::min((int)pl.size(), lv * 3); i++) G.ts[pl[i]].b[B_RAIL] = (uint8_t)std::max(1, lv - 1);
    }
    for (int k = 0; k < nb; k++) {
      float r = rnd();
      int ti = c.q > .95f ? (r < .3f    ? 1
                             : r < .45f ? 2
                             : r < .6f  ? 3
                             : r < .68f ? 4
                                        : 0)
                          : (r < .1f    ? 1
                             : r < .16f ? 2
                             : r < .28f ? 3
                             : r < .36f ? 4
                                        : 0);
      if (k < 2) ti = 0;
      int t = k == 0 ? c.cap : (k % 3 == 0 || bord.empty()) ? tl[n][rint_((int)tl[n].size())] : bord[rint_((int)bord.size())];
      if (sc) {
        int p = scenarioPost(*sc, n, tl[n]);
        if (p >= 0) t = p;
      }
      auto& u = addUnit(n, c.temps[ti], t);
      u.org = .85f;
    }
    static int sid = 1;
    vector<int> bases;
    for (int t : tl[n])
      if (G.ts[t].b[B_AIRBASE]) bases.push_back(t);
    for (int k = 0; k < c.seq[1]; k++) {
      Squadron s;
      s.id = sid++;
      s.nat = n;
      float r = rnd();
      s.kind = k == 0 ? 0 : r < .4f ? 0 : r < .72f ? 1 : r < .92f || c.seq[1] < 20 ? 2 : 3;
      if (!sqOK(s.kind)) s.kind = k % 5 == 4 ? 3 : k % 2;
      if (!sqOK(s.kind)) s.kind = 0;
      s.base = bases.empty() ? c.cap : bases[k % bases.size()];
      s.name = std::to_string(k + 1) + " " + sqName(s.kind);
      s.mission = n == player                 ? (s.kind == 0 ? M_PATROL : M_CAS)
                  : s.kind == 0               ? M_PATROL
                  : s.kind == 1 && k % 3 == 0 ? M_INTERDICT
                                              : M_CAS;
      G.squads.push_back(s);
    }
  }
  rebuildIndex();
  for (int r = 0; r < 1; r++) {
    economy();
    for (auto& c : G.nat) {
      lines(c, c.facs);
      for (int i = 0; i < EQN; i++) c.stock[i] = c.want[i] * (i == SHELL ? 1.1f : .9f);
      c.stock[RIFLE] += 2500;
      c.stock[SHELL] += 1500;
      c.stock[TRUCK] += 150;
      c.money = std::max<double>(12, c.start * 50);
      c.debt = 0;
    }
  }
  for (int i = 0; i < N; i++)
    for (int j = 0; j < i; j++)
      if (hist(i, j) > 34 || (hist(i, j) > 12 && G.nat[i].cont == G.nat[j].cont && rnd() < .5f)) setTrade(i, j, true);
  if (!sc && !today.cmd.empty()) {
    scenarioWars(today);
    for (auto& u : G.units)
      if (u.nat == player) u.mode = DEFEND;
    for (auto& c : G.nat)
      if (c.alive && c.kind != STATE) c.aggr = .3f + rnd() * .5f;
    economy();
    for (auto& c : G.nat)
      if (c.alive && c.kind != STATE)
        for (int e : {ROCKET, OWDRONE, MISSILE, BALLISTIC}) c.stock[e] = c.want[e];
    G.asks.clear();
    G.log.clear();
  }
  if (sc) {
    scenarioWars(*sc);
    if (sc->y < 2010)
      for (int i = 0; i < (int)G.nat.size(); i++)
        if (inWar(i) && G.nat[i].alive) G.nat[i].stab = std::max(G.nat[i].stab, 64.f);
    for (auto& u : G.units) u.mode = u.nat == player ? DEFEND : ATTACK;
    G.asks.clear();
    G.log.clear();
    datedEvents();
  }
  startMarket();
  startNukes();
  startCrime();
  market();
  startParties();
  startCorps();
  startTradeBlocs();
  startFleets();
  recStart();
  if (player >= 0) supplyNet(player);
}

/* ---------- opinions, always with reasons ---------- */
float opinion(int a, int b, vector<Reason>* why) {  // what a thinks of b
  auto& A = G.nat[a];
  auto& B = G.nat[b];
  float s = 0;
  auto add = [&](const string& t, float v) {
    if (std::fabs(v) < 1) return;
    s += v;
    if (why) why->push_back({t, v});
  };
  float h = hist(a, b);
  add(h > 0 ? "Good history together" : "Bad blood from the past", h * .7f);
  if (atWar(a, b)) add("At war", -80);
  for (int e = 0; e < (int)G.nat.size(); e++)
    if (e != a && e != b && G.nat[e].alive) {
      if (atWar(a, e) && atWar(b, e))
        add("Fighting the same enemy, " + G.nat[e].name, 26);
      else if (atWar(a, e) && allied(b, e))
        add("Friends with their enemy " + G.nat[e].name, -26);
      else if (atWar(b, e) && allied(a, e))
        add("At war with their ally " + G.nat[e].name, -34);
    }
  int common = 0;
  for (auto& x : G.blocs)
    if (std::count(x.m.begin(), x.m.end(), a) && std::count(x.m.begin(), x.m.end(), b)) add("Both in " + x.name, 14);
  (void)common;
  if (G.trade[a * MAXN + b]) add("Trade makes both richer", 9);
  if (sameMarket(a, b)) add("In the same trade bloc", 6);
  if (A.ideo == RELIGIOUS && b < (int)G.nat.size()) {
    bool same = nationFaith(a) == nationFaith(b);
    add(same ? "Share a faith" : "Follow another faith", same ? 8 : -6);
  }
  if (A.ideo == B.ideo)
    add(string("Both are ") + (A.ideo == DEMOCRACY ? "democracies" : "the same kind of government"), 7);
  else if ((A.ideo == DEMOCRACY && (B.ideo == JUNTA || B.ideo == NATIONALIST)) ||
           (B.ideo == DEMOCRACY && (A.ideo == JUNTA || A.ideo == NATIONALIST)))
    add("Very different governments", -7);
  int taken = 0, mine = 0;
  for (int t = 0; t < W.NT; t += 1) {
    auto& x = G.ts[t];
    if (x.hold == b && x.core == a) mine++;
    if (x.hold == b && x.core != b && x.core < 200) taken++;
  }
  if (mine) add("Holds land they see as theirs", -std::min(45.f, 12.f + mine * 2));
  if (taken > 4 && !allied(a, b)) add("Afraid of its conquests", -std::min(30.f, 4 + taken * .25f));
  float r = power(b) / std::max(1.f, power(a));
  if (r > 3 && !allied(a, b) && A.cont == B.cont) add("Too strong and too close", -8);
  if (B.kind == MILITANT && A.kind != MILITANT) add("Sees them as outlaws", -22);
  if (B.host == a) add("They rebelled against us", -50);
  if (A.sponsor == b) add("Pays our bills", 45);
  if (A.lord == b) add("Answers to them", 25);
  return clampv(s, -100.f, 100.f);
}
vector<int> wouldJoin(int a, int b) {
  vector<int> r;
  for (int c = 0; c < (int)G.nat.size(); c++)
    if (c != a && c != b && G.nat[c].alive && !hiding(c) && allied(c, b) && !allied(c, a) && !atWar(c, a)) r.push_back(c);
  return r;
}
static War* warById(int id) {
  for (auto& w : G.wars)
    if (w.id == id) return &w;
  return nullptr;
}
static bool has(const vector<int>& v, int x) { return std::count(v.begin(), v.end(), x) > 0; }
static void ask(int kind, int from, int vs, int war, const string& t, const string& x, vector<string> o, int data = 0) {
  for (auto& a : G.asks)
    if (a.kind == kind && a.from == from) return;
  Ask a;
  a.id = G.uid++;
  a.kind = (uint8_t)kind;
  a.from = from;
  a.vs = vs;
  a.war = war;
  a.title = t;
  a.text = x;
  a.opts = o;
  a.data = data;
  G.asks.push_back(a);
}
void askPlayer(int kind, int from, int data, const string& t, const string& x, const vector<string>& o) {
  ask(kind, from, -1, -1, t, x, o, data);
}
void joinWar(War& w, int n, bool sideA) {
  auto& s = sideA ? w.A : w.B;
  auto& o = sideA ? w.B : w.A;
  if (has(s, n) || has(o, n) || hiding(n)) return;
  for (int e : s)
    if (atWar(e, n)) return;
  for (int e : o) {
    setAlly(n, e, false);
    setTrade(n, e, false);
    addHist(n, e, -20);
    if (G.nat[n].lord == e) G.nat[n].lord = -1;
  }
  s.push_back(n);
  int lead = s[0];
  rebuildIndex();
  say(G.nat[n].name + " joined the war on the side of " + G.nat[lead].name, 3, W.node[G.nat[n].cap], {n, w.A[0], w.B[0]});
}
string declareWar(int a, int b, bool quiet) {
  if (a == b || !G.nat[a].alive || !G.nat[b].alive) return "Not possible";
  if (atWar(a, b)) return "Already at war";
  if (hiding(a) || hiding(b)) return G.nat[hiding(a) ? a : b].name + " is in hiding. There is nobody to fight";
  if (!quiet && allied(a, b)) return "Break the alliance first";
  if (!quiet && pacted(a, b)) return "A truce or pact still holds";
  auto& A = G.nat[a];
  bool cb = A.claim.count(b) && A.claim[b] <= G.day();
  A.claim.erase(b);
  setAlly(a, b, false);
  setTrade(a, b, false);
  for (int k = (int)G.tblocs.size() - 1; k >= 0; k--)
    if (has(G.tblocs[k].m, a) && has(G.tblocs[k].m, b)) leaveMarket(a, k, true);
  if (A.lord == b) A.lord = -1;
  if (G.nat[b].lord == a) G.nat[b].lord = -1;
  War w;
  w.id = G.uid++;
  w.since = G.day();
  w.A = {a};
  w.B = {b};
  w.name = A.name + "-" + G.nat[b].name + " war";
  int id = w.id;
  G.wars.push_back(w);
  if (A.kind == STATE && G.nat[b].kind == STATE) G.lastWar = G.day();
  rebuildIndex();
  addHist(a, b, -40);
  A.stab -= cb ? 1 : 7;
  G.nat[b].stab += 5;
  for (int c = 0; c < (int)G.nat.size(); c++)
    if (c != a && c != b && G.nat[c].alive)
      addHist(c, a, (cb ? -1.f : -4.f) - (hist(c, b) > 25 ? 8 : 0) + (hist(c, b) < -35 ? 7 : 0));
  G.tension = std::min(100.f, G.tension + (A.kind || G.nat[b].kind ? .3f : 1.5f + std::sqrt(power(b)) * .12f));
  endClash(a, b, true);
  press(P_WAR, a, b, G.nat[b].cap);
  say(A.name + " declared war on " + G.nat[b].name, 3, W.node[G.nat[b].cap], {a, b});
  for (int c : wouldJoin(a, b)) {
    if (c == G.player)
      ask(0, b, a, id, G.nat[b].name + " calls for help", A.name + " has invaded your ally. Refusing ends the alliance.",
          {"Join the war", "Stay out"});
    else if (G.nat[c].lord == b || opinion(c, b) + rnd() * 40 > 20)
      if (auto* p = warById(id)) joinWar(*p, c, false);
  }
  for (int c = 0; c < (int)G.nat.size(); c++)
    if (c != a && c != b && G.nat[c].alive && G.nat[b].kind != MILITANT && allied(c, a) && !allied(c, b) && !inWar(c)) {
      auto* p = warById(id);
      if (!p) break;
      if (G.nat[c].lord == a && c != G.player)
        joinWar(*p, c, true);
      else if (a != G.player && c == G.player && !quiet)
        ask(0, a, b, id, A.name + " wants you in its war",
            "It attacked " + G.nat[b].name + " and asks for your army. You can say no.", {"Join the war", "Stay out"}, 1);
      else if (a != G.player && c != G.player && opinion(c, b) < -25 && rnd() < .3f)
        joinWar(*p, c, true);
    }
  return "";
}
string callAlly(int n, int c, int war) {
  auto* w = warById(war);
  if (!w) return "That war is over";
  bool A = has(w->A, n);
  if (has(w->A, c) || has(w->B, c)) return "Already in this war";
  if (!allied(n, c)) return "Not your ally";
  auto& o = A ? w->B : w->A;
  for (int e : o)
    if (allied(c, e)) return G.nat[c].name + " is also allied with the other side";
  float v = opinion(c, n) - opinion(c, o[0]) * .6f + (A ? 0 : 30) - (power(o[0]) > power(c) * 4 ? 25 : 0);
  if (v > 38) {
    joinWar(*w, c, A);
    return "";
  }
  addHist(n, c, -5);
  return G.nat[c].name + (power(o[0]) > power(c) * 4 ? " is afraid of " + G.nat[o[0]].name : " sees nothing in it for them");
}
static float worth(int t) { return W.town[t].money + W.town[t].men * 2 + .002f; }
static float taken(const vector<int>& by, int of) {
  float a = 0, b = 0;
  for (int t = 0; t < W.NT; t++)
    if (G.ts[t].legal == of) {
      a += worth(t);
      if (has(by, G.ts[t].hold)) b += worth(t);
    }
  return a > 0 ? b / a : 1;
}
float warScore(const War& w, bool A) {
  auto& s = A ? w.A : w.B;
  auto& o = A ? w.B : w.A;
  float a = 0, b = 0;
  for (auto& [n, d] : w.dead) (has(s, n) ? a : b) += d;
  return clampv((taken(s, o[0]) - taken(o, s[0])) * 100 + (b - a) / (a + b + 8000) * 14, -100.f, 100.f);
}
bool wouldAccept(const War& w, int from, Terms t, string* why) {
  bool A = has(w.A, from);
  auto& o = A ? w.B : w.A;
  int to = o[0];
  float sc = warScore(w, A), mo = (G.day() - w.since) / 30.f,
        tired = mo * 1.5f + G.nat[to].tired * .5f + std::max(0.f, 45 - G.nat[to].stab) * .5f;
  auto say1 = [&](const char* s) {
    if (why) *why = s;
  };
  if (mo < .7f) {
    say1("The war has only just started");
    return false;
  }
  if (t == WHITE) {
    if ((sc + tired * .6f > 2 && sc > -25) || (mo > 8 && std::fabs(sc) < 15)) return true;
    say1("They think they can still win");
    return false;
  }
  if (t == KEEP) {
    if (taken(A ? w.A : w.B, to) < .003f) {
      say1("You hold none of their land");
      return false;
    }
    if (sc + tired > 14) return true;
    say1("They are not beaten badly enough to give up land");
    return false;
  }
  if (t == PUPPET) {
    if (sc + tired * .5f > 60) return true;
    say1("They would rather keep fighting than obey you");
    return false;
  }
  return sc < 5;
}
void setLord(int n, int l) {
  G.nat[n].lord = l;
  for (int k = 0; k < (int)G.nat.size(); k++)
    if (k != l) {
      setAlly(n, k, false);
      if (G.nat[k].lord == n) G.nat[k].lord = -1;
    }
  for (auto& b : G.blocs) b.m.erase(std::remove(b.m.begin(), b.m.end(), n), b.m.end());
  G.hist[K(n, l)] = 30;
}
void sendHome() {
  for (auto& u : G.units) {
    if (u.dead) continue;
    int c = W.cell(u.p);
    if (u.e >= 0 && W.edge[u.e].sea) continue;
    bool ok = c < 0 || G.own[c] == SEA || friendly(u.nat, G.own[c]) || atWar(u.nat, G.own[c]);
    if (ok) continue;
    int b = -1;
    float bd = 1e9f;
    for (int t = 0; t < W.NT; t++)
      if (G.ts[t].hold == u.nat) {
        float d = len(W.node[t] - u.p);
        if (d < bd) bd = d, b = t;
      }
    if (b < 0) {
      u.dead = true;
      continue;
    }
    u.a = b;
    u.e = -1;
    u.t = 0;
    u.path.clear();
    u.p = W.node[b];
  }
  removeDead();
  rebuildIndex();
}
static bool other(int skip, int a, int b) {
  for (auto& w : G.wars)
    if (w.id != skip && ((has(w.A, a) && has(w.B, b)) || (has(w.B, a) && has(w.A, b)))) return true;
  return false;
}
void die(int n) {
  auto& c = G.nat[n];
  if (!c.alive) return;
  c.alive = false;
  c.lord = -1;
  c.lines.clear();
  c.train.clear();
  c.sites.clear();
  for (auto& u : G.units)
    if (u.nat == n) u.dead = true;
  removeDead();
  G.squads.erase(std::remove_if(G.squads.begin(), G.squads.end(), [&](const Squadron& s) { return s.nat == n; }), G.squads.end());
  for (int k = 0; k < (int)G.nat.size(); k++) {
    setAlly(n, k, false);
    setTrade(n, k, false);
    if (G.nat[k].lord == n) G.nat[k].lord = -1;
    if (G.nat[k].sponsor == n) G.nat[k].sponsor = -1;
  }
  for (auto& b : G.blocs) b.m.erase(std::remove(b.m.begin(), b.m.end(), n), b.m.end());
  for (auto& b : G.tblocs) b.m.erase(std::remove(b.m.begin(), b.m.end(), n), b.m.end());
  for (size_t i = 0; i < G.wars.size();) {
    auto& w = G.wars[i];
    for (auto* s : {&w.A, &w.B}) s->erase(std::remove(s->begin(), s->end(), n), s->end());
    if (w.A.empty() || w.B.empty()) {
      auto& s = w.A.empty() ? w.B : w.A;
      for (int t = 0; t < W.NT; t++)
        if (G.ts[t].legal == n && has(s, G.ts[t].hold)) G.ts[t].legal = G.ts[t].hold;
      G.wars.erase(G.wars.begin() + i);
    } else
      i++;
  }
  rebuildIndex();
  say(c.name + (c.kind ? " has been wiped out" : " no longer exists"), 3, W.node[c.cap], {n});
  if (n == G.player) G.over = true;
}
void makePeace(int id, Terms t, int by) {
  auto* p = warById(id);
  if (!p) return;
  War w = *p;
  bool A = has(w.A, by);
  auto& me = A ? w.A : w.B;
  auto& op = A ? w.B : w.A;
  auto& win = t == CEDE ? op : me;
  auto& los = t == CEDE ? me : op;
  vector<int> back;
  for (int k = 0; k < W.NT; k++) {
    auto& s = G.ts[k];
    int h = s.hold, l = s.legal;
    if (h != l && ((has(win, h) && has(los, l)) || (has(los, h) && has(win, l))) && !other(id, h, l)) {
      if ((t == KEEP || t == CEDE) && has(win, h))
        s.legal = s.hold;
      else
        back.push_back(k);
    } else if (h == l && (t == WHITE || t == PUPPET) && (has(me, h) || has(op, h))) {
      auto& b = W.areaBox[k];
      bool mix = false;
      for (int y = b[1]; y <= b[3] && !mix; y++)
        for (int x = b[0]; x <= b[2] && !mix; x++) {
          int c = y * W.W + x;
          mix = W.area[c] == k && G.own[c] != l;
        }
      if (mix) back.push_back(k);
    }
  }
  for (int k : back) {
    G.ts[k].hold = G.ts[k].legal;
    restoreArea(k, G.ts[k].legal);
  }
  for (int a : w.A)
    for (int b : w.B) G.pact[K(a, b)] = G.day() + 365;
  G.wars.erase(std::find_if(G.wars.begin(), G.wars.end(), [&](const War& x) { return x.id == id; }));
  rebuildIndex();
  if (t == PUPPET) setLord(op[0], by);
  G.tension = std::max(0.f, G.tension - 3);
  const string res = t == WHITE
                         ? G.keepNote ? "with everyone holding the ground they stood on" : "with everyone back where they started"
                     : t == PUPPET ? "with " + G.nat[op[0]].name + " as a puppet of " + G.nat[by].name
                                   : "with " + G.nat[win[0]].name + " keeping what it took";
  if (w.A.size() && w.B.size()) press(P_PEACE, w.A[0], w.B[0], G.nat[w.B[0]].cap);
  say("The " + w.name + " ended " + res, 4, W.node[G.nat[w.B[0]].cap], {w.A[0], w.B[0], by});
  sendHome();
}
string offerPeace(int n, int id, Terms t) {
  auto* w = warById(id);
  if (!w) return "That war is over";
  bool A = has(w->A, n);
  auto& s = A ? w->A : w->B;
  auto& o = A ? w->B : w->A;
  if (s[0] != n) return "Only " + G.nat[s[0]].name + ", who leads your side, can make peace";
  string y;
  if (!wouldAccept(*w, n, t, &y)) return G.nat[o[0]].name + " said no. " + y;
  makePeace(id, t, n);
  return "";
}
void annex(int n, int by, int how) {  // 0 take everything, 1 keep what is held, 2 puppet
  vector<int> foes = enemiesOf(n);
  if (how == 0) {
    for (int t = 0; t < W.NT; t++) {
      auto& s = G.ts[t];
      if (s.legal == n) {
        if (!has(foes, s.hold)) s.hold = (uint16_t)by;
        s.legal = s.hold;
        restoreArea(t, s.hold);
      } else if (s.hold == n) {
        s.hold = G.nat[s.legal].alive ? s.legal : (uint16_t)by;
        restoreArea(t, s.hold);
      }
    }
    die(n);
    sendHome();
    return;
  }
  bool left = false;
  for (auto& s : G.ts) left |= s.legal == n && s.hold == n;
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    if (s.legal == n && has(foes, s.hold)) {
      if (how == 2 || (!left && t == G.nat[n].cap))
        s.hold = (uint16_t)n, restoreArea(t, n);
      else
        s.legal = s.hold;
    } else if (s.hold == n && s.legal != n) {
      s.hold = G.nat[s.legal].alive ? s.legal : (uint16_t)by;
      restoreArea(t, s.hold);
    }
  }
  for (int f : foes) G.pact[K(n, f)] = G.day() + 500;
  for (size_t i = 0; i < G.wars.size();) {
    auto& w = G.wars[i];
    for (auto* s : {&w.A, &w.B}) s->erase(std::remove(s->begin(), s->end(), n), s->end());
    if (w.A.empty() || w.B.empty())
      G.wars.erase(G.wars.begin() + i);
    else
      i++;
  }
  rebuildIndex();
  if (how == 2) setLord(n, by);
  auto& c = G.nat[n];
  c.stab = 45;
  if (G.ts[c.cap].hold != n) {
    float b = -1;
    for (int t = 0; t < W.NT; t++)
      if (G.ts[t].hold == n && worth(t) > b) b = worth(t), c.cap = t;
    if (b < 0) die(n);
  }
  sendHome();
}
void warCheck() {
  for (int n = 0; n < (int)G.nat.size(); n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    bool pend = false;
    for (auto& a : G.asks) pend |= a.kind == 3 && a.vs == n;
    if (pend || hiding(n)) continue;
    float all = 0, lost = 0;
    int own = 0, best = -1;
    float bw = -1;
    std::map<int, float> got;
    for (int t = 0; t < W.NT; t++) {
      auto& s = G.ts[t];
      if (s.hold == n) {
        own++;
        if (worth(t) > bw) bw = worth(t), best = t;
      }
      if (s.legal == n) {
        all += worth(t);
        if (s.hold != n && atWar(n, s.hold)) lost += worth(t), got[s.hold] += worth(t);
      }
    }
    if (!inWar(n)) {
      if (!own) {
        if (!goHide(n)) die(n);
      } else if (G.ts[c.cap].hold != n)
        c.cap = best;
      continue;
    }
    bool army = false;
    for (auto& u : G.units)
      if (u.nat == n && !u.dead) {
        army = true;
        break;
      }
    if (c.kind) {
      if (!own && !army) {
        if (!goHide(n)) die(n);
      } else if (own && G.ts[c.cap].hold != n)
        c.cap = best;
      continue;
    }
    float f = all > 0 ? lost / all : 1;
    bool cap = G.ts[c.cap].hold != n;
    if (!((cap && f > .5f && n != G.player) || f > .82f || !own)) continue;
    // a small country does not give up to rebels who came out of the hills last week
    if (own)
      for (auto& w : G.wars)
        for (auto i = got.begin(); i != got.end();)
          if (G.nat[i->first].kind && G.day() - w.since < (G.scene.empty() ? 240 : 45) &&
              ((has(w.A, n) && has(w.B, i->first)) || (has(w.B, n) && has(w.A, i->first))))
            i = got.erase(i);
          else
            ++i;
    int v = -1;
    for (auto& g : got)
      if (v < 0 || g.second > got[v]) v = g.first;
    if (v < 0) {
      if (!own) die(n);
      continue;
    }
    press(P_FALL, v, n, c.cap);
    say(c.name + " surrendered to " + G.nat[v].name, 3, W.node[c.cap], {n, v});
    if (v == G.player)
      ask(3, v, n, -1, c.name + " surrenders", "What happens to the country?",
          {"Take all of it", "Keep what I hold", "Make it a puppet"});
    else {
      float r = rnd();
      annex(n, v, c.kind || G.nat[v].kind ? 0 : r < (G.scene.empty() ? .10f : .35f) ? 0 : r < .75f ? 1 : 2);
    }
  }
  for (size_t i = 0; i < G.wars.size(); i++) {
    War w = G.wars[i];
    if ((G.day() + w.id) % 14) continue;
    int L[2] = {w.A[0], w.B[0]};
    for (int k = 0; k < 2; k++) {
      int x = L[k], y = L[1 - k];
      if (x == G.player) continue;
      float sc = warScore(w, k == 0), mo = (G.day() - w.since) / 30.f;
      if (mo < 2 || (w.grand && mo < 40 && !(sc < -45 && mo > 9))) continue;
      if (G.nat[x].kind || G.nat[y].kind) mo *= .4f;
      int t = -1;
      if (sc < -24 && rnd() < .35f && !G.nat[x].kind)
        t = CEDE;
      else if (sc > 25 && mo > 5 && rnd() < .25f)
        t = KEEP;
      else if ((mo > 7 || G.nat[x].stab < 28) && std::fabs(sc) < 12 && rnd() < .3f)
        t = WHITE;
      if (t < 0 && G.scene.empty() && !w.grand && !G.nat[x].kind && !G.nat[y].kind && mo > 3 && rnd() < .05f * (mo - 2) &&
          std::fabs(sc) < 45)
        t = sc < -20 ? CEDE : sc > 25 ? KEEP : WHITE;
      if (t < 0) continue;
      if (y == G.player) {
        static const char* tx[] = {"Everyone goes back to where they started.", "They keep the land they have taken from you.",
                                   "", "You keep all the land you have taken."};
        ask(1, x, y, w.id, G.nat[x].name + " wants peace", tx[t], {"Accept", "Keep fighting"}, t);
        break;
      }
      if (wouldAccept(w, x, (Terms)t)) {
        makePeace(w.id, (Terms)t, x);
        i--;
        break;
      }
    }
  }
}
string makeDeal(int n, int o, int what) {  // 0 trade, 1 non-aggression, 2 alliance, 3 envoys, 4 money, 5 threaten, 6 case for
                                           // war, 7 break ties, 8 ask for land access is part of alliance, 9 arms
  auto& N = G.nat[n];
  auto& O = G.nat[o];
  vector<Reason> w;
  float op = opinion(o, n, &w);
  auto worst = [&]() {
    std::sort(w.begin(), w.end(), [](const Reason& a, const Reason& b) { return a.v < b.v; });
    return w.size() && w[0].v < 0 ? ". Their reason: " + w[0].t : string(". You have too little in common");
  };
  if (atWar(n, o) && what != 5) return "You are at war with them";
  switch (what) {
    case 0:
      if (G.trade[n * MAXN + o]) {
        setTrade(n, o, false);
        addHist(n, o, -8);
        return "";
      }
      if (op < 2 && !(G.freeAll && n == G.player)) return O.name + " won't trade" + worst();
      setTrade(n, o, true);
      addHist(n, o, 4);
      return "";
    case 1:
      if (pacted(n, o)) return "Already in force";
      if (op < -12) return O.name + " refused" + worst();
      G.pact[K(n, o)] = G.day() + 730;
      addHist(n, o, 4);
      return "";
    case 2:
      if (allied(n, o)) return "Already allies";
      if (O.lord >= 0) return O.name + " answers to " + G.nat[O.lord].name;
      if (op < 32) return O.name + " refused" + worst();
      for (int e : enemiesOf(n))
        if (allied(e, o)) return O.name + " is allied with your enemy " + G.nat[e].name;
      setAlly(n, o, true);
      rebuildIndex();
      say(N.name + " and " + O.name + " signed an alliance", 4, W.node[O.cap], {n, o});
      return "";
    case 3: {
      if (N.envoy > 0) return "Your envoys are busy for " + std::to_string(N.envoy) + " more days";
      float c = std::max(1.f, N.income);
      if (N.money < c && !G.freeAll) return "Not enough money";
      N.money -= G.freeAll ? 0 : c;
      N.envoy = 10;
      addHist(n, o, 11);
      return "";
    }
    case 4: {
      float c = float(std::max(2., N.money * .2));
      if (N.money < c) return "Not enough money";
      N.money -= c;
      O.money += c;
      addHist(n, o, std::min(30.f, 6 + c / std::max(.3f, O.income) * 1.5f));
      return "";
    }
    case 5:
      addHist(n, o, -18);
      G.tension += 1;
      return "";
    case 6: {
      float c = std::max(2.f, N.income * 2);
      if (N.claim.count(o)) return N.claim[o] > G.day() ? "Your people are still building it" : "Your case is ready";
      if (N.money < c && !G.freeAll) return "Not enough money";
      N.money -= G.freeAll ? 0 : c;
      N.claim[o] = G.day() + 30;
      addHist(n, o, -8);
      return "";
    }
    case 7:
      if (O.lord == n) {
        O.lord = -1;
        addHist(n, o, 25);
        return "";
      }
      setAlly(n, o, false);
      for (auto& b : G.blocs)
        if (has(b.m, n) && has(b.m, o)) {
          for (int m : b.m)
            if (m != n) setAlly(n, m, false), addHist(n, m, -15);
          b.m.erase(std::remove(b.m.begin(), b.m.end(), n), b.m.end());
          say(N.name + " left " + b.name, 5, W.node[N.cap], {n});
        }
      addHist(n, o, -25);
      rebuildIndex();
      return "";
    case 9: {
      float q = N.stock[RIFLE] * .2f, s = N.stock[SHELL] * .2f;
      if (q < 200) return "You have too few rifles to send";
      N.stock[RIFLE] -= q;
      N.stock[SHELL] -= s;
      O.stock[RIFLE] += q;
      O.stock[SHELL] += s;
      addHist(n, o, 14);
      if (O.kind && O.sponsor < 0) O.sponsor = n;
      return "";
    }
  }
  return "";
}
void answer(int id, int opt) {
  auto it = std::find_if(G.asks.begin(), G.asks.end(), [&](const Ask& a) { return a.id == id; });
  if (it == G.asks.end()) return;
  Ask a = *it;
  G.asks.erase(it);
  if (a.kind >= 20) return a.kind < 40 ? partyAnswer(a.kind, a.from, a.data, opt) : corpAnswer(a.kind, a.from, a.data, opt);
  int n = G.player;
  if (n < 0) return;
  auto& N = G.nat[n];
  auto* w = warById(a.war);
  switch (a.kind) {
    case 0:
      if (!opt && w && (has(w->A, a.from) || has(w->B, a.from)))
        joinWar(*w, n, has(w->A, a.from));
      else if (opt) {
        addHist(n, a.from, a.data ? -10 : -35);
        if (!a.data) {
          setAlly(n, a.from, false);
          rebuildIndex();
        }
      }
      break;
    case 1:
      if (!opt && w) makePeace(a.war, (Terms)a.data, a.from);
      break;
    case 2:
      if (!opt)
        makeDeal(a.from, n, a.data);
      else
        addHist(n, a.from, -5);
      break;
    case 3:
      if (G.nat[a.vs].alive) annex(a.vs, n, opt);
      break;
    case 5:
      if (opt < (int)a.fx.size()) {
        auto& f = a.fx[opt];
        float k = 4 + N.income * 7;
        N.money += f[0] * k;
        N.stab += f[1];
        N.men += f[2];
        N.steel += f[3];
        N.happy[WORKERS] = clampv(N.happy[WORKERS] + f[4], 0.f, 1.f);
        N.happy[MILITARY] = clampv(N.happy[MILITARY] + f[5], 0.f, 1.f);
        if (N.money < 0) N.debt -= N.money, N.money = 0;
      }
      break;
    case 8:
      if (auto* c = clashOf(n, a.from)) {
        if (opt == 1) c->autoHit = true;
        if (opt < 2) hitBack(n, a.from, .8f);
        if (opt == 3) declareWar(n, a.from, true);
      }
      break;
    case 11:
    case 12:
    case 13:
      crimeAnswer(a.kind, a.from, a.data, opt);
      break;
    case 9:
    case 10:
      ecoAnswer(n, a.kind, a.data, opt);
      break;
    case 7:
      if (!opt) runDated(a.data);
      break;
    case 6:
      if (a.data < (int)N.figs.size()) {
        auto f = N.figs[a.data];
        if (!opt)
          setPolicy(n, f.wantPol, f.wantOpt);
        else {
          N.figs[a.data].loyalty = std::max(0.f, f.loyalty - .2f);
          N.happy[f.cls] = std::max(0.f, N.happy[f.cls] - .05f * f.power * 2);
        }
      }
      break;
  }
}
static void events() {
  if (G.player < 0 || G.asks.size() || G.day() % 60 || rnd() > .8f) return;
  struct E {
    const char *t, *x, *a, *b;
    std::array<float, 6> fa, fb;
  };
  static const E ev[] = {{"Harvest failure",
                          "Drought has ruined crops across the country and shops are running low.",
                          "Import food",
                          "Ration it",
                          {-1, 0, 0, 0, .04f, 0},
                          {0, -6, 0, 0, -.08f, 0}},
                         {"General strike",
                          "Unions have shut the ports and want better pay.",
                          "Meet their demands",
                          "Send in the police",
                          {-1.2f, 3, 0, 0, .12f, 0},
                          {0, -7, 0, 0, -.15f, .04f}},
                         {"Arms dealer",
                          "A dealer offers surplus steel plate, no questions asked.",
                          "Buy the lot",
                          "Walk away",
                          {-.8f, 0, 0, 45, 0, .04f},
                          {0, 1, 0, 0, 0, 0}},
                         {"Barracks scandal",
                          "A paper has printed photos of rotten food in army kitchens.",
                          "Pay to fix it",
                          "Deny everything",
                          {-.6f, 2, 0, 0, 0, .12f},
                          {0, -3, 0, 0, 0, -.12f}},
                         {"Veterans' tour",
                          "Veterans offer to visit schools and town halls to raise volunteers.",
                          "Fund the tour",
                          "Not now",
                          {-.4f, 0, 25, 0, 0, .05f},
                          {0, 0, 0, 0, 0, -.02f}},
                         {"Bank wobble",
                          "A major lender is close to collapse.",
                          "Bail it out",
                          "Let it fail",
                          {-1.8f, 2, 0, 0, -.03f, 0},
                          {-.3f, -9, 0, 0, -.05f, 0}},
                         {"Championship win",
                          "The national team has won it all and the streets are full.",
                          "Declare a holiday",
                          "Back to work",
                          {-.4f, 6, 0, 0, .08f, 0},
                          {0, 2, 0, 0, -.02f, 0}}};
  auto& e = ev[rint_(7)];
  Ask a;
  a.id = G.uid++;
  a.kind = 5;
  a.title = e.t;
  a.text = e.x;
  a.opts = {e.a, e.b};
  a.fx = {e.fa, e.fb};
  G.asks.push_back(a);
}

/* ---------- factions you invent ---------- */
void giveTown(int t, int n) {
  auto& s = G.ts[t];
  int o = s.hold;
  s.hold = s.legal = (uint16_t)n;
  restoreArea(t, n);
  auto& c = G.nat[n];
  if (!c.alive) {
    c.alive = true;
    c.cap = t;
    c.money = 40;
    c.men = 50;
    c.oil = 40;
    c.steel = 40;
    c.stab = 60;
    c.stock[RIFLE] = 6000;
    c.stock[SHELL] = 4000;
    c.stock[TRUCK] = 200;
    if (c.temps.empty()) templates(c);
  }
  if (G.nat[o].cap == t) {
    float b = -1;
    for (int k = 0; k < W.NT; k++)
      if (G.ts[k].hold == o && worth(k) > b) b = worth(k), G.nat[o].cap = k;
  }
}
void paint(V2 p, float r, int n) {
  int k = int(r * W.G) + 1, c0 = W.cell(p);
  if (c0 < 0) return;
  int cx = c0 % W.W, cy = c0 / W.W;
  for (int y = std::max(0, cy - k); y <= std::min(W.H - 1, cy + k); y++)
    for (int x = std::max(0, cx - k); x <= std::min(W.W - 1, cx + k); x++) {
      int c = y * W.W + x;
      if (G.own[c] == SEA || (x - cx) * (x - cx) + (y - cy) * (y - cy) > k * k) continue;
      int t = W.area[c];
      if (W.cell(W.town[t].p) == c && G.ts[t].hold != n) {
        int o = G.ts[t].hold;
        G.ts[t].hold = G.ts[t].legal = (uint16_t)n;
        if (!G.nat[n].alive) {
          giveTown(t, n);
          restoreArea(t, o);
        }
      }
      setCell(c, (uint16_t)n);
    }
}
void dig(int id, int h, int town, float radius) {
  V2 c = W.node[town];
  int k = int((radius + 1) * W.G) + 2, c0 = W.cell(c), cx = c0 % W.W, cy = c0 / W.W;
  for (int y = std::max(0, cy - k); y <= std::min(W.H - 1, cy + k); y++)
    for (int x = std::max(0, cx - k); x <= std::min(W.W - 1, cx + k); x++) {
      int q = y * W.W + x;
      if (G.own[q] == SEA || (G.own[q] != h && G.own[q] != id)) continue;
      float dx = float(x - cx) / W.G, dy = float(y - cy) / W.G, a = std::atan2(dy, dx), q0 = std::max(1.f, radius * .22f),
            r = radius + .55f + q0 * (.45f * std::sin(a * 3 + id) + .3f * std::sin(a * 7 + id * 2) + .15f * std::sin(a * 13));
      if (dx * dx + dy * dy < r * r) setCell(q, (uint16_t)id);
    }
  for (int t = 0; t < W.NT; t++) {
    if (G.ts[t].hold != id || len(W.node[t] - c) > radius + .01f) continue;
    int q = W.cell(W.node[t]);
    if (q >= 0)
      for (int dy = -3; dy <= 3; dy++)
        for (int dx = -3; dx <= 3; dx++) {
          int z = q + dy * W.W + dx;
          if (z >= 0 && z < (int)G.own.size() && G.own[z] == h && dx * dx + dy * dy < 11) setCell(z, (uint16_t)id);
        }
  }
}
int createFaction(const FactionSpec& s, string& err) {
  if (s.name.empty()) {
    err = "Give it a name";
    return -1;
  }
  if (s.town < 0) {
    err = "Pick a home town on the map";
    return -1;
  }
  int id = -1;
  for (size_t i = 0; i < G.nat.size(); i++)
    if (!G.nat[i].alive && G.nat[i].flag < 0 && G.nat[i].host >= 0) {
      id = (int)i;
      break;
    }
  if (id < 0) {
    if ((int)G.nat.size() >= MAXN - 2) {
      err = "The world is full of factions already";
      return -1;
    }
    G.nat.push_back(Nation());
    id = (int)G.nat.size() - 1;
  }
  int h = G.ts[s.town].hold;
  auto& H = G.nat[h];
  Nation n;
  n.name = s.name;
  n.code = "F" + std::to_string(id);
  n.cont = H.cont;
  n.custom = s.flag;
  std::copy(s.col, s.col + 3, n.col);
  n.kind = s.kind;
  n.ideo = s.ideo;
  n.cap = s.town;
  n.host = h;
  n.sponsor = s.sponsor;
  n.alive = true;
  n.q = s.kind == STATE ? H.q * .95f : clampv(H.q * .8f, .65f, .95f);
  n.wage = s.kind == STATE ? H.wage : std::min(.25f, H.wage);
  n.stab = s.kind == STATE ? 60 : 72;
  n.aggr = .5f;
  n.seq[0] = s.kind == MILITANT ? s.force : s.kind ? (G.scene.empty() ? std::max(3, int(s.force * .7f)) : 5) : 3 + s.force / 2;
  std::copy(H.pol, H.pol + POLN, n.pol);
  if (s.ideo == RELIGIOUS) n.pol[4] = 2;
  if (s.ideo == SOCIALIST) n.pol[2] = 0, n.pol[6] = 2;
  if (s.kind) n.draft = 2;
  for (int k = 0; k < (int)G.nat.size(); k++) {
    G.hist[K(id, k)] = (int8_t)(k == id ? 0 : clampv(-hist(h, k) * .35f + (s.kind == MILITANT ? -12 : 0), -60.f, 40.f));
    setAlly(id, k, false);
    setTrade(id, k, false);
    G.pact[K(id, k)] = 0;
  }
  n.host = h;
  people(n);
  templates(n);
  G.nat[id] = n;
  if (id < (int)G.realm.size()) freshRealm(id);
  ecoFresh(id);
  {
    auto &a = G.eco[id], &b = G.eco[h];  // it starts with the prices and power stations it grew up with
    std::copy(b.price, b.price + GOODN, a.price);
    std::copy(b.met, b.met + GOODN, a.met);
    std::copy(b.mix, b.mix + PLANTN, a.mix);
    std::copy(b.mul, b.mul + GOODN, a.mul);
    a.idx = b.idx, a.level = b.level, a.cpi = b.cpi, a.rate = a.rateAim = b.rate + 2, a.conf = 45;
  }
  auto& N = G.nat[id];
  N.happy[MILITARY] = .75f;
  vector<int> got{s.town};
  V2 c = W.node[s.town];
  for (int t = 0; t < W.NT; t++)
    if (!s.hidden && t != s.town && G.ts[t].hold == h && len(W.node[t] - c) <= s.radius) got.push_back(t);
  float st = 0;
  for (int t : got) {
    auto& x = G.ts[t];
    st += W.town[t].money;
    if (s.hidden) break;
    x.hold = (uint16_t)id;
    x.core = (uint16_t)id;
    if (s.kind == STATE) x.legal = (uint16_t)id;
    x.unrest = .05f;
  }
  N.start = std::max(.03f, st);
  N.pop = 0;
  for (int t : got) N.pop += W.town[t].pop;
  N.gdp0 = std::max(.3f, H.gdp * st / std::max(.01f, H.start));
  G.crime[id] = Crime();
  if (s.kind != STATE && !s.hidden) G.ts[s.town].legal = (uint16_t)id;
  if (!s.hidden) G.ts[s.town].b[B_DEPOT] = 1;
  if (!s.hidden) {
    // a ragged patch of ground around those towns, not whole districts
    dig(id, h, s.town, s.radius);
    if (h != id && H.cap == s.town) {
      float b = -1;
      for (int t = 0; t < W.NT; t++)
        if (G.ts[t].hold == h && worth(t) > b) b = worth(t), H.cap = t;
    }
    if (s.kind == UPRISING) {
      int turned = 0;
      for (auto& u : G.units)
        if (!u.dead && u.nat == h && len(u.p - c) < s.radius * 1.3f && turned < s.force / 2 + 1 && rnd() < .55f) {
          u.nat = id;
          u.mode = s.play ? DEFEND : ATTACK;
          u.org = .7f;
          u.path.clear();
          turned++;
        }
    }  // some of the garrison changes sides
    for (auto& u : G.units)
      if (!u.dead && u.nat == h) {
        u.org *= len(u.p - c) < s.radius * 3 ? .35f : .8f;
        u.rest = true;
      }
    H.stab = std::max(5.f, H.stab - 12);  // the old army is caught off guard
  }
  for (int i = 0; i < s.force && !s.hidden; i++) {
    int ti = s.kind == STATE ? (i % 4 == 1 ? 3 : i % 5 == 4 ? 1 : 0) : s.kind == MILITANT ? (i % 3 == 2 ? 2 : i % 2) : i % 2;
    auto& u = addUnit(id, N.temps[ti], got[i % got.size()]);
    u.org = .9f;
    u.mode = s.play ? DEFEND : ATTACK;
  }
  rebuildIndex();
  N.money = 14 + s.force * 2;
  N.men = 30 + N.pop * 8;
  N.oil = 60;
  N.steel = 60;
  N.stock[RIFLE] = 4000 + s.force * 900;
  N.stock[SHELL] = 5000 + s.force * 1300;
  N.stock[TRUCK] = 200 + s.force * 25;
  N.stock[DRONE] = 60;
  if (s.kind == STATE) {
    N.stock[AFV] = 60;
    N.stock[TANK] = 30;
    N.stock[GUN] = 40;
    N.stock[AA] = 10;
  }
  if (!s.hidden) economy();
  lines(N, std::max(3, N.facs));
  if (s.sponsor >= 0 && s.sponsor != h) G.hist[K(id, s.sponsor)] = 60;
  if (s.kind != STATE) rootCrime(id, s.town, s.hidden, {});
  if (s.hidden) {
    G.crime[id].hidden = 1;
    G.crime[id].cells += s.force * 2.2f;
    G.pact[K(id, h)] = G.day() + 9999;
    return id;
  }
  say(s.name + " has declared " +
          (s.kind == STATE      ? "independence from "
           : s.kind == UPRISING ? "an uprising against "
                                : "a fight against ") +
          H.name,
      3, c, {id, h});
  if (s.war) {
    War w;
    w.id = G.uid++;
    w.since = G.day();
    w.A = {id};
    w.B = {h};
    w.name = s.name + (s.kind == STATE ? " war of independence" : s.kind == UPRISING ? " uprising" : " insurgency");
    G.wars.push_back(w);
    rebuildIndex();
  } else
    G.pact[K(id, h)] = G.day() + 180;
  sendHome();
  if (s.play) playAs(id);
  return id;
}
void playAs(int n) {
  for (auto& u : G.units) {
    if (u.nat == G.player) u.mode = ATTACK;
    if (u.nat == n) u.mode = DEFEND;
  }
  G.player = n;
  G.asks.clear();
  G.over = false;
  supplyLines.clear();
  if (n >= 0) supplyNet(n);
}

/* ---------- the AI ---------- */
void aiCommand(int n) {
  auto& N = G.nat[n];
  vector<Unit*> all;
  for (auto& u : G.units)
    if (u.nat == n && !u.dead && u.mode != MANUAL) all.push_back(&u);
  if (all.empty()) return;
  if (all.size() > 40) std::rotate(all.begin(), all.begin() + rint_((int)all.size()), all.end());
  int orders = 0;  // finding routes is slow, so a big army gets its orders over a few days
  struct Front {
    int from, to;
    float need, have = 0, foe = 0;
    bool enemyTown;
  };
  vector<Front> F;
  std::unordered_map<int, vector<Unit*>> foeAt, ownAt;
  for (auto& u : G.units)
    if (!u.dead) {
      int t = u.e >= 0 && u.t > .5f ? (W.edge[u.e].a == u.a ? W.edge[u.e].b : W.edge[u.e].a) : u.a;
      if (atWar(n, u.nat))
        foeAt[t].push_back(&u);
      else if (friendly(n, u.nat))
        ownAt[u.path.empty() ? t : u.path.back()].push_back(&u);
    }
  std::unordered_map<int, int> best;
  for (auto& e : W.edge) {
    if (e.sea) continue;
    for (int k = 0; k < 2; k++) {
      int a = k ? e.b : e.a, b = k ? e.a : e.b;
      if (friendly(n, hold(a)) && atWar(n, hold(b))) F.push_back({a, b, 0, 0, 0, true});
    }
  }
  auto defs = [&](int t) {
    float s = 0;
    auto i = foeAt.find(t);
    if (i != foeAt.end())
      for (auto* u : i->second) s += unitDef(*u);
    return s * (year() < 1919 ? 1.45f : 1.f) * (1 + .5f * W.town[t].rough + .15f * G.ts[t].b[B_FORT]);
  };
  std::unordered_map<int, float> need;
  std::unordered_map<int, vector<int>> tgt;
  for (auto& f : F) {
    float d = 0;
    auto i = foeAt.find(f.to);
    if (i != foeAt.end())
      for (auto* u : i->second) d += G.nat[u->nat].sit > G.day() ? .25f : 1;
    need[f.from] = std::max(need[f.from], 1 + d * .7f + (G.ts[f.from].hold == n ? .5f : 0) + (f.from == N.cap ? 3 : 0) +
                                              3 / (1 + len(W.node[f.from] - W.node[N.cap]) * W.kmPer(W.node[N.cap].y) / 120) +
                                              worth(f.from) * .5f);
    need[f.from] = std::min(need[f.from], 9.f);
    tgt[f.from].push_back(f.to);
  }
  // how much of the army is away, and whether home itself is invaded
  int away = 0;
  for (auto* u : all) away += u->a < W.NT && G.ts[u->a].legal != n;
  bool invaded = false;
  for (int t = 0; t < W.NT; t++)
    if (G.ts[t].legal == n && (G.ts[t].siege > 0 || (G.ts[t].hold != n && atWar(n, G.ts[t].hold)))) {
      invaded = true;
      for (auto& a : W.adj[t])
        if (!W.edge[a.e].sea && a.to < W.NT && need.count(a.to)) need[a.to] *= 1.5f;
      if (hold(t) == n && G.ts[t].siege > 0) need[t] = std::max(need[t], 3.f);
    }
  int rim = 0;
  for (auto& [t, l] : tgt) rim += G.ts[t].legal == n;
  bool thin = all.size() < rim * 1.3f;  // too few brigades to leave the border towns empty
  bool full = away > (thin ? .22f : invaded ? .4f : .72f) * all.size() && !N.kind;
  float reach = year() < 1919 ? 210 : year() < 1960 ? 420 : 520;  // no further from a depot than this
  if (hold(N.cap) == n)
    need[N.cap] = std::max(need[N.cap], all.size() > 25 ? 3.f : all.size() > 8 ? 2.f : 1.f);  // someone always guards the capital
  std::unordered_map<int, float> load;
  for (auto& [t, l] : ownAt) load[t] = (float)l.size();
  std::unordered_map<int, int> claim;
  std::unordered_map<int, int> inside, many;
  std::unordered_map<int, float> sent;  // strength already ordered at a town, so they don't all pile onto one
  for (auto* u : all)
    if (u->path.size() && atWar(n, hold(u->path.back() < W.NT ? u->path.back() : u->a)))
      sent[u->path.back()] += unitAtk(*u), many[u->path.back()]++;
  for (auto* u : all)
    if (u->a < W.NT && u->e < 0 && atWar(n, hold(u->a))) sent[u->a] += unitAtk(*u), many[u->a]++;
  for (auto* u : all) {
    if (orders > 45) break;
    if (u->fight == 1 || u->rest || u->org < .45f || !u->path.empty() || (u->e >= 0 && W.edge[u->e].sea) || u->a >= W.NT)
      continue;
    int at = u->e >= 0 && u->t > .5f ? (W.edge[u->e].a == u->a ? W.edge[u->e].b : W.edge[u->e].a) : u->a;
    if (u->e < 0 && atWar(n, hold(at)) && ++inside[at] <= 4) continue;  // clearing the city they stand in, the rest move on
    if (at == N.cap && load[at] <= need[at]) continue;
    if (u->cutoff && u->sup < .8f && !N.kind) {  // trapped: march for the nearest safe town
      int b = -1;
      float bd = 1e9f;
      for (int t = 0; t < W.NT; t++)
        if (friendly(n, hold(t)) && t != at && (G.ts[t].b[B_DEPOT] || G.ts[t].legal == n)) {
          float d = len(W.node[t] - u->p);
          if (d < bd) bd = d, b = t;
        }
      if (b >= 0 && bd < 60) orders++, orderTown(*u, b);
      continue;
    }
    auto it = tgt.find(at);
    if (u->fight == 2) continue;
    if (it != tgt.end()) {
      if (u->mode == ATTACK && N.sit <= G.day() && u->org > .62f && u->hp > .4f && u->sup > .38f) {
        int pick = -1;
        float bs = 0;
        for (int q : it->second) {
          if (G.ts[q].legal != n && (full || u->cutoff || u->supKm > reach)) continue;
          if (G.ts[q].legal != n && G.nat[hold(q)].sit > G.day()) continue;  // a quiet front stays quiet from both sides
          float d = defs(q);
          if ((d <= 0 && claim[q]) || sent[q] > 2.6f * d + 40 || many[q] >= 12) continue;
          float m = 0;
          for (auto& a : W.adj[q])
            if (!W.edge[a.e].sea) {
              auto o = ownAt.find(a.to);
              if (o != ownAt.end())
                for (auto* x : o->second)
                  if (x->org > .45f) m += unitAtk(*x);
            }
          float r = d > 0 ? m / d : 9, bar = N.kind ? 1.4f : (year() < 1918 ? 1.9f : 1.28f) + (n % 5) * .06f;
          if (r < bar) continue;
          float g = (.02f + worth(q)) * std::min(r, 3.f) * (G.ts[q].legal == n ? 2 : 1) * (q == G.nat[hold(q)].cap ? 3 : 1) *
                    (G.ts[q].b[B_DEPOT] ? 1.6f : 1) / (1 + W.town[q].rough);
          if (g > bs) bs = g, pick = q;
        }
        bool lone = false;
        if (pick >= 0 && load[at] < 2)
          for (int q : it->second)
            if (q != pick && defs(q) > (G.ts[at].legal == n ? .01f : unitDef(*u) * .5f))
              lone = true;  // never open a gate behind you
        if (pick >= 0 && !lone && ++orders && orderTown(*u, pick)) {
          claim[pick]++;
          sent[pick] += unitAtk(*u);
          many[pick]++;
          load[at]--;
          continue;
        }
      }
      if (load[at] <= need[at] + 1.5f) {
        if (u->e < 0 && u->mode != MANUAL && !it->second.empty()) {
          int q = it->second[u->id % it->second.size()];
          int e = -1;
          for (auto& a : W.adj[at])
            if (a.to == q && !W.edge[a.e].sea) e = a.e;
          if (e >= 0 && W.edge[e].km > 26 && defs(q) > 0 && G.nat[hold(q)].sit <= G.day()) {
            u->path = {q};
            u->stop = .27f;
          }
        }
        continue;
      }  // hold forward, on the road between the towns
    }
    if (F.empty()) continue;
    float bs = 1e9f;
    int b = -1;
    for (auto& [t, nd] : need) {
      float d = len(W.node[t] - u->p) * W.kmPer(u->p.y), c = d + load[t] / nd * 190;
      if (c < bs && t != at) bs = c, b = t;
    }
    if (b >= 0 && bs < 9000 && ++orders && orderTown(*u, b, u->mode == DEFEND)) {
      bool ok = true, sea = false;
      for (int q : u->path) {
        if (q < W.NT && atWar(n, hold(q))) ok = false;
        sea |= q >= W.NT;
      }
      float en = 0;
      if (sea)
        for (int j : enemiesOf(n)) en += G.nat[j].navy;
      if (!ok || (sea && en > N.navy * 1.6f + 2)) {
        u->path.clear();
        need[b] *= .6f;
      } else
        load[b]++, load[at]--;
    }
  }
  aiLanding(n, all, !F.empty());
}
void aiThink(int n) {
  if (hiding(n)) return;
  auto& c = G.nat[n];
  bool w = inWar(n);
  if (c.oil < 15 && c.money > 5) trade(n, 0, std::min(15.f, float(c.money) * .3f));
  if (c.steel < 15 && c.money > 8) trade(n, 1, std::min(15.f, float(c.money) * .3f));
  if (c.stock[SHELL] < c.want[SHELL] * .25f && c.money > 6) trade(n, 2, float(c.money) * .2f / .014f);
  if (c.oil > 200 && c.oilDay > c.oilUse) trade(n, 0, -60);
  if (c.steel > 260) trade(n, 1, -80);
  c.draft = w ? (c.men < 20 ? 3 : 2) : c.kind ? 2 : 0;
  c.spend[4] = w ? .8f : .5f;
  if (c.stab < 40)
    c.spend[0] = .7f, c.tax[0] = .27f;
  else if (c.lastNet < 0)
    c.tax[0] = std::min(.4f, c.tax[0] + .02f), [&] {
      c.spend[0] = std::max(.3f, c.spend[0] - .05f);
      for (int i = 1; i < 4; i++) c.spend[i] = std::max(.38f, c.spend[i] - .012f);
    }();
  else if (c.money > c.income * 60) {
    c.tax[0] = std::max(.24f, c.tax[0] - .01f);
    if (year() > 1990)
      for (int i = 0; i < 4; i++) c.spend[i] = std::min(.8f, c.spend[i] + .01f);
  }
  if (w && c.money > 8) {  // bring depots up behind a long advance
    int put = 0;
    for (auto& u : G.units)
      if (u.nat == n && !u.dead && !u.cutoff && u.supKm > 190 && u.a < W.NT && hold(u.a) == n && !G.ts[u.a].b[B_DEPOT] &&
          put < 3 && rnd() < .3f)
        put += build(n, u.a, B_DEPOT).empty();
  }
  if (c.lines.size()) {  // move factories from what is piling up to what is running out
    int moves = w ? std::max(2, c.facs / 8) : rnd() < .4f ? 1 : 0, used = 0;
    for (auto& l : c.lines) used += l.fac;
    auto ratio = [&](const Line& l) { return c.stock[l.eq] / std::max(1.f, c.want[l.eq]); };
    for (int k = 0; k < moves; k++) {
      int wi = -1, bi = -1;
      float lo = 1e9f, hi = -1;
      for (size_t i = 0; i < c.lines.size(); i++) {
        auto& l = c.lines[i];
        if (!eqOK(l.eq) || l.eq == SHIP) continue;
        float q = ratio(l) * (l.eq == RIFLE || l.eq == SHELL ? .7f : 1.f) + l.fac * .02f;
        if (q < lo) lo = q, wi = (int)i;
        if (q > hi && l.fac > 0) hi = q, bi = (int)i;
      }
      if (wi < 0) break;
      if (used < c.facs)
        c.lines[wi].fac++, used++;
      else if (bi >= 0 && bi != wi && hi > lo * 1.5f + .1f)
        c.lines[bi].fac--, c.lines[wi].fac++;
      else
        break;
    }
  }
  for (int go = w && G.total > 1.5f ? 3 : 1; go-- > 0;) {
    int k = brigades(n), cap = brigadeCap(n);
    if ((c.lastNet > 0 || (w && c.money > -c.lastNet * 100)) && c.train.size() < (w ? (G.total > 1.5f ? 12u : 4u) : 1u) &&
        k < cap * (w ? 1.f : .7f) && c.temps.size()) {
      float r = rnd();
      int t = c.kind                   ? rint_(3)
              : r < .45f               ? 0
              : r < .6f                ? 3
              : r < .75f && c.q > .85f ? 1
              : r < .85f && c.q > .9f  ? 2
              : r < .93f               ? 4
                                       : 6;
      if (recruit(n, c.temps[std::min<int>(t, (int)c.temps.size() - 1)], c.cap).size())
        recruit(n, c.temps[c.kind ? 0 : std::min<size_t>(6, c.temps.size() - 1)], c.cap);
    }
  }
  if (c.res < 0 && c.money > techCost(n, 0) * 1.5f) research(n, rint_(6));
  if (!w && c.money > 25 && rnd() < .4f) {
    vector<int> l = townsOf(n);
    if (l.size())
      build(n, l[rint_((int)l.size())], rnd() < .5f ? B_CIV : rnd() < .5f ? B_FACTORY : rnd() < .5f ? B_MINE : B_WELL);
  }
  if (w && c.money > 15 && rnd() < .25f) {
    auto l = townsOf(n);
    for (int i = 0; i < 6 && l.size(); i++) {
      int t = l[rint_((int)l.size())];
      bool edge = false;
      for (auto& a : W.adj[t])
        if (a.to < W.NT && atWar(n, hold(a.to))) edge = true;
      if (edge) {
        build(n, t, rnd() < .6f ? B_FORT : B_DEPOT);
        break;
      }
    }
  }
  vector<int> nb;
  {
    static vector<vector<int>> NB;
    static int d = -99;
    if (G.day() - d > 9 || d > G.day() || NB.size() != G.nat.size()) {
      d = G.day();
      NB.assign(G.nat.size(), {});
      for (auto& e : W.edge)
        if (!e.sea) {
          int a = hold(e.a), b = hold(e.b);
          if (a != b) {
            if (!has(NB[a], b)) NB[a].push_back(b);
            if (!has(NB[b], a)) NB[b].push_back(a);
          }
        }
    }
    nb = NB[n];
  }
  if (nb.size() && rnd() < .5f) addHist(n, nb[rint_((int)nb.size())], (rnd() - .5f) * 6 - G.tension * .012f * (.5f + c.aggr));
  if (rnd() < .06f) {
    int o = nb.size() && rnd() < .6f ? nb[rint_((int)nb.size())] : rint_((int)G.nat.size());
    if (o != n && G.nat[o].alive && !atWar(n, o)) {
      float r = opinion(n, o);
      if (r > 12 && !G.trade[n * MAXN + o]) {
        if (o == G.player)
          ask(2, n, o, -1, c.name + " offers trade", "Both countries would earn more every day.", {"Sign", "Decline"}, 0);
        else
          makeDeal(n, o, 0);
      } else if (G.aiWars && r > 48 && !allied(n, o) && c.lord < 0 && G.nat[o].lord < 0) {
        int f = 0;
        for (int j = 0; j < (int)G.nat.size(); j++) f += j != n && allied(n, j);
        if (f < 5) {
          if (o == G.player)
            ask(2, n, o, -1, c.name + " offers an alliance", "You would defend each other if attacked.", {"Sign", "Decline"}, 2);
          else
            makeDeal(n, o, 2);
        }
      } else if (r < -30 && G.nat[o].kind == STATE)
        for (auto& x : G.nat)
          if (x.alive && x.kind && x.host == o && x.sponsor < 0) {
            x.sponsor = n;
            if (o == G.player || &x == &G.nat[std::max(0, G.player)])
              say(c.name + " is now arming " + x.name, 3, W.node[x.cap], {o, int(&x - G.nat.data())});
            break;
          }
    }
  }
  // a quiet group doesn't stay quiet forever
  if (c.kind && !w && c.host >= 0 && G.aiWars && G.nat[c.host].alive && !pacted(n, c.host) && G.day() > 20 && brigades(n) > 2 &&
      rnd() < (G.crime[n].make[K_PROTECT] > 0 ? .02f : .05f) * c.aggr * G.aiAggr)
    declareWar(n, c.host);
  if (!G.aiWars || w || c.kind || c.lord >= 0 || G.day() < 25 || c.stab < 36) return;
  // armies go in cold only against armed groups at home. Between countries it starts with a crisis, and most of those burn out
  if (rnd() < .07f * c.aggr * G.aiAggr)
    for (int o : nb) {
      auto& O = G.nat[o];
      if (!O.alive || O.kind == STATE || O.host != n || allied(n, o) || pacted(n, o) || opinion(n, o) > -20) continue;
      float d = power(o) + (O.sponsor >= 0 ? std::min(power(n) * .5f, power(O.sponsor) * .1f) : 0);
      if (power(n) < d * 1.2f) continue;
      declareWar(n, o);
      return;
    }
  if (G.scene.empty() || year() > 2015)
    aiClash(n);
  else if (rnd() < .3f)
    aiClash(n);
}
/* ---------- how countries end up at war ---------- */
struct Flash {
  char a[4], b[4];
  float war, hits;  // chances in a year, in a world of normal temper
};
static const Flash FLASH[] = {
    {"CHN", "TWN", .11f, .25f}, {"PRK", "KOR", .07f, .40f}, {"RUS", "UKR", .30f, .60f}, {"IND", "PAK", .04f, .40f},
    {"ISR", "IRN", 0, .90f},    {"ISR", "LBN", .05f, .60f}, {"ISR", "SYR", .02f, .45f}, {"ETH", "ERI", .08f, .20f},
    {"AZE", "ARM", .04f, .25f}, {"RWA", "COD", .07f, .30f}, {"SDN", "SDS", .04f, .25f}, {"VEN", "GUY", .04f, .15f},
    {"THA", "KHM", .02f, .45f}, {"AFG", "PAK", .03f, .50f}, {"PAK", "AFG", 0, .30f},    {"SRB", "KOS", .03f, .10f},
    {"DZA", "MAR", .02f, .15f}, {"USA", "IRN", 0, .30f},    {"SAU", "IRN", 0, .10f},    {"CHN", "IND", .003f, .15f},
    {"USA", "VEN", 0, .10f},    {"TUR", "SYR", .01f, .10f}, {"RUS", "GEO", .006f, .03f}};
static bool bombed(int o) {  // it, or a close friend, could answer with nuclear weapons
  if (G.nat[o].stock[NUKE] >= 1) return true;
  for (int j = 0; j < (int)G.nat.size(); j++)
    if (j != o && G.nat[j].alive && allied(o, j) && G.nat[j].stock[NUKE] >= 1) return true;
  return false;
}
bool wouldMarch(int n, int o) {  // a crisis that has boiled over: is anyone mad enough to send the army?
  auto &c = G.nat[n], &d = G.nat[o];
  if (!G.aiWars || inWar(n) || c.tired > 8 || c.stab < 45 || c.lord >= 0) return false;
  if (d.kind != STATE) return power(n) > power(o) * 1.3f;
  if (G.day() - G.lastWar < 420 / std::max(.2f, G.aiAggr)) return false;
  if (bombed(o) || (c.ideo == DEMOCRACY && opinion(n, o) > -70)) return false;
  bool touch = false;
  for (auto& e : W.edge)
    if (!e.sea && ((hold(e.a) == n && hold(e.b) == o) || (hold(e.a) == o && hold(e.b) == n))) {
      touch = true;
      break;
    }
  if (!touch) return false;
  float f = power(o);
  for (int j : wouldJoin(n, o)) f += power(j) * .7f;
  return power(n) > f * 1.4f && rnd() < .3f;
}
static void flashpoints() {  // every eight days
  if (!G.aiWars || G.freeze || G.day() < 40 || year() < 2015 || !G.scene.empty()) return;
  for (auto& f : FLASH) {
    int a = typeIdx(f.a), b = typeIdx(f.b);
    if (a < 0 || b < 0 || a == G.player || !G.nat[a].alive || !G.nat[b].alive || G.nat[a].kind || G.nat[b].kind) continue;
    if (atWar(a, b) || allied(a, b) || pacted(a, b) || G.nat[a].lord >= 0 || G.nat[a].stab < 30) continue;
    float k = 8 / 230.f * G.aiAggr * (.8f + G.tension / 120) * clampv(-hist(a, b) / 45.f, 0.f, 1.6f);
    if (clashOf(a, b)) {
      k *= 2;
    } else if (rnd() < f.hits * k && canReach(a, b)) {
      startClash(a, b);
      continue;
    }
    if (f.war > 0 && !inWar(a) && G.nat[a].tired < 12 && G.day() - G.lastWar > 90 && power(a) > power(b) * .75f &&
        rnd() < f.war * k) {
      endClash(a, b, true);
      declareWar(a, b, true);
    }
  }
}
static void aiAir(int n) {
  for (auto& s : G.squads)
    if (s.nat == n && s.kind != 0 && s.kind != 2 && s.base >= 0 && rnd() < .3f) {
      if (rnd() < .5f) {
        s.mission = M_CAS;
        continue;
      }
      int b = -1;
      float bs = 1e9f;
      for (int t = 0; t < W.NT; t++)
        if (atWar(n, hold(t)) && (G.ts[t].b[B_DEPOT] || G.ts[t].b[B_FACTORY] || G.ts[t].b[B_AIRBASE])) {
          float d = len(W.node[t] - W.node[s.base]) * (.7f + rnd() * .6f);
          if (d < bs) bs = d, b = t;
        }
      if (b >= 0) {
        s.mission = M_STRIKE;
        s.target = b;
      }
    }
}

/* ---------- the clock ---------- */
void daily() {
  market();
  economy();
  politics();
  int d = G.day();
  datedEvents();
  clashes();
  voices();
  nukes();
  underworld();
  realms();
  corpsDay();
  aiForms();
  for (int n = d % 7; n < (int)G.nat.size(); n += 7) aiMoney(n);
  staffDay();
  static int seen = 0;
  if (seen != year()) {
    int was = seen;
    seen = year();
    if (was == seen - 1 && d > 0) {
      for (auto [y, t] : {std::pair<int, const char*>{1917, "Tanks have arrived. You can design tank brigades now"},
                          {1938, "Armoured carriers let infantry keep up with tanks"},
                          {1960, "Helicopters are ready for service"}})
        if (y == seen) {
          say(t, 1, G.player >= 0 ? W.node[G.nat[G.player].cap] : V2{1950, 0}, {G.player});
          for (int i = 0; i < (int)G.nat.size(); i++)
            if (G.nat[i].alive && G.nat[i].kind == STATE) {
              if (i != G.player)
                templates(G.nat[i]), lines(G.nat[i], G.nat[i].facs);
              else if (y == 1917)
                G.nat[i].temps.push_back({"Tank Brigade", {ARMOR, INF, INF, ARTY}});
            }
        }
    }
  }
  if (d % 8 == 1) flashpoints();
  if (d % 7 == 3) unrest();
  if (d % 3 == 0) warCheck();
  events();
  G.tension = std::max(0.f, G.tension * .9975f - .01f);
  removeDead();
  recDay();
  if (G.day() % 20 == 0)
    for (auto& c : G.nat)
      for (auto& [o, day] : c.claim) (void)o, (void)day;
}
void step() {
  G.tick++;
  moveUnits();
  navyTick();
  fight();
  territory();
  airWar();
  logistics();
  if (G.tick % TICKS == 0)
    daily();
  else if (G.tick % 4 == 0)
    removeDead();
  for (auto& c : G.nat) c.stock[SHELL] = std::max(0.f, c.stock[SHELL]);
  int N = (int)G.nat.size(), d = G.day();
  for (int n = G.tick % TICKS; n < N; n += TICKS) {  // countries think at different hours so no single moment is heavy
    if (!G.nat[n].alive) continue;
    bool w = inWar(n);
    if (n == G.player || (w && (d + n / TICKS) % 3 == 0) || (d + n / TICKS) % 25 == 0) supplyNet(n);
    if (w && (d + n / TICKS) % 2 == 0 && !(G.freeze && n != G.player)) aiCommand(n);
    if (n != G.player && !G.freeze && (d + n / TICKS) % 8 == 0) {
      aiThink(n);
      if (w) aiAir(n), aiStrikes(n);
    }
  }
}

/* ---------- saving ---------- */
struct Ar {
  FILE* f;
  bool out;
  bool ok = true;
  size_t left = ~size_t(0);  // when reading: bytes still in the file, so a bad count can't ask for the moon
  void raw(void* p, size_t n) {
    if (!out && ok && n <= left && left != ~size_t(0)) left -= n;
    if (n && ok && (out ? fwrite(p, 1, n, f) : fread(p, 1, n, f)) != n) ok = false;
  }
  template <class T>
  std::enable_if_t<std::is_trivially_copyable_v<T>> io(T& v) {
    raw(&v, sizeof v);
  }
  void io(string& s) {
    uint32_t n = (uint32_t)s.size();
    raw(&n, 4);
    if (n > 1u << 24 || (!out && n > left)) {
      ok = false;
      return;
    }
    s.resize(n);
    raw(&s[0], n);
  }
  template <class T>
  void io(vector<T>& v) {
    uint32_t n = (uint32_t)v.size();
    raw(&n, 4);
    if (n > 1u << 28 || (!out && n > left)) {
      ok = false;
      return;
    }
    v.resize(n);
    if constexpr (std::is_trivially_copyable_v<T>)
      raw(v.data(), n * sizeof(T));
    else
      for (auto& x : v) io(x);
  }
  template <class A, class B>
  void io(std::map<A, B>& m) {
    uint32_t n = (uint32_t)m.size();
    raw(&n, 4);
    if (out)
      for (auto& [a, b] : m) {
        A k = a;
        io(k);
        io(b);
      }
    else {
      m.clear();
      while (n-- && ok) {
        A a;
        B b;
        io(a);
        io(b);
        m[a] = b;
      }
    }
  }
  void io(Template& t) {
    io(t.name);
    io(t.bns);
  }
  void io(Figure& f) {
    io(f.name);
    io(f.role);
    io(f.cls);
    io(f.loyalty);
    io(f.power);
    io(f.wantPol);
    io(f.wantOpt);
  }
  void io(Unit& u) {
    io(u.id);
    io(u.nat);
    io(u.no);
    io(u.name);
    io(u.bns);
    io(u.hp);
    io(u.org);
    io(u.sup);
    io(u.xp);
    io(u.a);
    io(u.e);
    io(u.t);
    io(u.path);
    io(u.stop);
    io(u.mode);
    io(u.p);
    io(u.ang);
    io(u.dug);
    io(u.rest);
  }
  void io(Squadron& s) {
    io(s.id);
    io(s.nat);
    io(s.kind);
    io(s.planes);
    io(s.ready);
    io(s.base);
    io(s.mission);
    io(s.target);
    io(s.name);
  }
  void io(War& w) {
    io(w.grand);
    io(w.id);
    io(w.since);
    io(w.A);
    io(w.B);
    io(w.dead);
    io(w.name);
  }
  void io(Bloc& b) {
    io(b.name);
    io(b.m);
  }
  void io(TBloc& b) {
    io(b.name);
    io(b.tag);
    io(b.col);
    io(b.m);
  }
  void io(ReplayNews& n) {
    io(n.t);
    io(n.p);
    io(n.mine);
  }
  void io(ReplayDay& d) {
    io(d.day);
    io(d.runs);
    io(d.wars);
    io(d.dots);
    io(d.hits);
    io(d.news);
  }
  void io(Replay& r) {
    io(r.first);
    io(r.base);
    io(r.days);
  }
  void io(WorldCard& c) {
    io(c.title);
    io(c.by);
    io(c.about);
    io(c.date);
    io(c.sides);
  }
  void io(Paper& p) {
    io(p.id);
    io(p.tick);
    io(p.a);
    io(p.b);
    io(p.kind);
    io(p.at);
    io(p.paper);
    io(p.head);
    io(p.sub);
    io(p.body);
    io(p.mine);
    io(p.seen);
  }
  void io(Msg& m) {
    io(m.id);
    io(m.day);
    io(m.from);
    io(m.vs);
    io(m.kind);
    io(m.text);
    io(m.opts);
    io(m.act);
    io(m.done);
    io(m.seen);
    io(m.said);
  }
  void io(Fleet& f) {
    io(f.id);
    io(f.nat);
    io(f.no);
    io(f.name);
    io(f.ships);
    io(f.org);
    io(f.p);
    io(f.goal);
    io(f.ang);
    io(f.path);
    io(f.moving);
    io(f.fight);
    io(f.rest);
    io(f.job);
    io(f.target);
    io(f.home);
    io(f.escort);
  }
  void io(Landing& l) {
    io(l.id);
    io(l.nat);
    io(l.port);
    io(l.town);
    io(l.since);
    io(l.units);
    io(l.phase);
    io(l.done);
    io(l.escort);
    io(l.told);
  }
  void io(Party& p) {
    io(p.name);
    io(p.tag);
    io(p.boss);
    io(p.lean);
    io(p.sort);
    io(p.gov);
    io(p.banned);
    io(p.made);
    io(p.seats);
    io(p.votes);
    io(p.base);
    io(p.cash);
    io(p.men);
    io(p.heat);
    io(p.arms);
    io(p.reach);
    io(p.col);
  }
  void io(Realm& r) {
    io(r.leader);
    io(r.title);
    io(r.real);
    io(r.last);
    io(r.lead);
    io(r.next);
    io(r.since);
    io(r.every);
    io(r.fair);
    io(r.street);
    io(r.p);
  }
  void io(Role& r) {
    io(r.kind);
    io(r.nat);
    io(r.id);
    io(r.cap);
    io(r.plan);
    io(r.backer);
    io(r.power);
    io(r.vow);
    io(r.cd);
    io(r.woo);
    io(r.due);
    io(r.lastAsk);
    io(r.branch);
    io(r.report);
  }
  void io(Contract& c) {
    io(c.id);
    io(c.nat);
    io(c.eq);
    io(c.qty);
    io(c.left);
    io(c.pay);
    io(c.days);
    io(c.till);
    io(c.units);
  }
  void io(Corp& c) {
    io(c.name);
    io(c.field);
    io(c.alive);
    io(c.mine);
    io(c.nat);
    io(c.hq);
    io(c.col);
    io(c.cash);
    io(c.debt);
    for (float* f : {&c.quality, &c.brand, &c.price, &c.wage, &c.lab, &c.ads, &c.sales, &c.profit, &c.year, &c.share, &c.stake,
                     &c.value, &c.royal, &c.heat, &c.men})
      io(*f);
    io(c.idea);
    io(c.ideaLeft);
    io(c.ideaAll);
    io(c.done);
    io(c.site);
    io(c.pull);
    io(c.deal);
    io(c.log);
  }
  void io(Nation::Train& t) {
    io(t.t);
    io(t.left);
    io(t.all);
    io(t.town);
  }
  void io(Hist& h) {
    io(h.gdp);
    io(h.men);
    io(h.land);
    io(h.dead);
    io(h.stab);
    io(h.ammo);
  }
  void io(Nation& n) {
    io(n.code);
    io(n.name);
    io(n.cont);
    io(n.flag);
    io(n.custom);
    io(n.alive);
    io(n.kind);
    io(n.ideo);
    io(n.cap);
    io(n.lord);
    io(n.host);
    io(n.sponsor);
    io(n.col);
    io(n.q);
    io(n.pop);
    io(n.gdp0);
    io(n.gdp);
    io(n.wage);
    io(n.nuke);
    io(n.nukeOn);
    io(n.nukeRule);
    io(n.nukeSeen);
    io(n.sanction);
    io(n.money);
    io(n.debt);
    io(n.infl);
    io(n.fx);
    io(n.tax);
    io(n.spend);
    io(n.income);
    io(n.men);
    io(n.oil);
    io(n.steel);
    io(n.stock);
    io(n.lines);
    io(n.draft);
    io(n.stab);
    io(n.tired);
    io(n.happy);
    io(n.pol);
    io(n.figs);
    io(n.tech);
    io(n.res);
    io(n.resLeft);
    io(n.resAll);
    io(n.temps);
    io(n.sites);
    io(n.train);
    io(n.navy);
    io(n.aggr);
    io(n.lost);
    io(n.kills);
    io(n.start);
    io(n.seq);
    io(n.cnt);
    io(n.envoy);
    io(n.claim);
    io(n.hist);
    io(n.sit);
    io(n.block);
    io(n.shipsLost);
  }
  std::tuple<vector<string>, vector<std::array<float, 5>>, vector<int>> towns;
  void io(Dated& d) {
    io(d.day);
    io(d.a);
    io(d.b);
    io(d.c);
    io(d.n);
    io(d.p);
    io(d.what);
    io(d.text);
    io(d.done);
  }
  void io(Game& g) {
    io(g.tick);
    io(g.seed);
    io(g.player);
    io(g.uid);
    io(g.nat);
    io(g.ts);
    io(g.units);
    io(g.squads);
    io(g.wars);
    io(g.blocs);
    io(g.tblocs);
    io(g.fleets);
    io(g.landings);
    io(g.clashes);
    io(g.papers);
    io(g.eco);
    io(g.cap0);
    io(g.use0);
    io(g.world);
    io(g.ratio0);
    io(g.asset);
    io(g.jobs);
    io(g.realm);
    io(g.role);
    io(g.corps);
    io(g.offers);
    io(g.crime);
    io(g.black);
    io(g.black0);
    io(g.formed);
    io(g.size0);
    io(g.scars);
    io(g.nukeDead);
    io(g.soot);
    io(g.nukeFirst);
    io(g.msgs);
    io(g.hist);
    io(g.ally);
    io(g.trade);
    io(g.pact);
    io(g.price);
    io(g.tension);
    io(g.lastWar);
    io(g.aiWars);
    io(g.freeze);
    io(g.freeAll);
    io(g.instant);
    io(g.aiAggr);
    io(g.y0);
    io(g.m0);
    io(g.d0);
    io(g.total);
    io(g.follow);
    io(g.scene);
    io(g.dated);
    vector<string> tn;
    vector<std::array<float, 5>> tv;
    vector<int> to;
    if (out)
      for (auto& t : W.town) tn.push_back(t.name), tv.push_back({t.money, t.men, t.oil, t.steel, t.pop}), to.push_back(t.nat);
    io(tn);
    io(tv);
    io(to);
    if (!out) {
      if (tn.size() != W.town.size() || tv.size() != tn.size() || to.size() != tn.size()) {
        ok = false;
        return;
      }
      towns = {tn, tv, to};
    }
    vector<uint32_t> r;
    if (out)
      for (size_t i = 0; i < g.own.size();) {
        size_t j = i;
        while (j < g.own.size() && g.own[j] == g.own[i] && j - i < 65535) j++;
        r.push_back(uint32_t(g.own[i]) << 16 | uint32_t(j - i));
        i = j;
      }
    io(r);
    if (!out) {
      g.own.clear();
      g.own.reserve(W.area.size());
      for (uint32_t v : r) g.own.insert(g.own.end(), v & 65535, uint16_t(v >> 16));
      if (g.own.size() != W.area.size()) ok = false;
    }
  }
};
// A file from a stranger can say anything, so nothing in it is used as an index until it has been checked.
static bool sane(Game& g) {
  int N = (int)g.nat.size(), E = (int)W.edge.size();
  if (N < 1 || N > MAXN || g.ts.size() != (size_t)W.NT || g.own.size() != W.area.size() || g.player >= N || g.player < -1)
    return false;
  size_t M = size_t(MAXN) * MAXN;
  if (g.hist.size() != M || g.ally.size() != M || g.trade.size() != M || g.pact.size() != M) return false;
  if (g.y0 < 1 || g.y0 > 9999 || g.m0 < 1 || g.m0 > 12 || g.d0 < 1 || g.d0 > 31 || g.tick < 0 || g.tick > 50000000) return false;
  auto nat = [&](int n) { return n >= 0 && n < N; };
  auto natOr = [&](int n) { return n >= -1 && n < N; };
  auto town = [&](int t) { return t >= 0 && t < W.NT; };
  auto node = [&](int v) { return v >= 0 && v < W.NN; };
  auto num = [](float v) { return std::isfinite(v) && std::fabs(v) < 1e12f; };
  auto spot = [&](V2 p) { return num(p.x) && num(p.y) && std::fabs(p.x) < 1e5f && std::fabs(p.y) < 1e5f; };
  auto bns = [](const vector<uint8_t>& b) {
    for (uint8_t x : b)
      if (x >= BNN) return false;
    return b.size() < 64;
  };
  for (size_t c = 0; c < g.own.size(); c++)
    if ((g.own[c] == SEA) != (W.area[c] == SEA) || (g.own[c] != SEA && g.own[c] >= N)) return false;
  if (g.eco.size() != MAXN || g.cap0.size() != MAXN || g.use0.size() != MAXN) return false;
  for (auto& e : g.eco) {
    const float* f = &e.mul[0];
    size_t k = offsetof(Eco, shut) / sizeof(float);
    for (size_t i = 0; i < k; i++)
      if (!num(f[i])) return false;
    for (int i = 0; i < GOODN; i++)
      if (e.own[i] > 2) return false;
    if (e.strike >= GOODN || e.index > 2 || !num(e.imfLeft) || !num(e.pegAt) || !(e.level > 0)) return false;
  }
  for (auto* v : {&g.cap0, &g.use0})
    for (auto& a : *v)
      for (float x : a)
        if (!num(x) || x < 0) return false;
  for (float x : g.world)
    if (!num(x)) return false;
  if (g.realm.size() != MAXN || g.corps.size() > 400 || g.offers.size() > 200) return false;
  for (auto& r : g.realm) {
    if (r.p.size() > 40 || r.lead < -1 || r.lead >= (int)r.p.size() || !num(r.every) || !num(r.fair) || !num(r.street))
      return false;
    for (auto& p : r.p) {
      if (p.lean >= LEANN || p.sort >= SORTN) return false;
      for (float v : {p.seats, p.votes, p.base, p.cash, p.men, p.heat, p.arms, p.reach[0], p.reach[1], p.reach[2], p.reach[3]})
        if (!num(v)) return false;
    }
  }
  {
    auto& r = g.role;
    if (r.kind > 2 || !num(r.cap) || r.backer < -1 || r.backer >= N || r.branch.size() > 9999 || r.report.size() > 40)
      return false;
    if (r.kind == 1 && (r.nat < 0 || r.nat >= N || r.id < 0 || r.id >= (int)g.realm[r.nat].p.size())) return false;
    if (r.kind == 2 && (r.id < 0 || r.id >= (int)g.corps.size())) return false;
    for (auto& [t, k] : r.branch)
      if (t < 0 || t >= W.NT || k < 0 || k > 5) return false;
    for (float v : r.woo)
      if (!num(v)) return false;
  }
  auto fine = [&](const Contract& c) { return c.nat >= 0 && c.nat < N && c.eq < EQN && num(c.qty) && num(c.left) && num(c.pay); };
  for (auto& c : g.offers)
    if (!fine(c)) return false;
  for (auto& c : g.corps) {
    if (c.field >= FIELDN || c.nat < 0 || c.nat >= N || c.hq < 0 || c.hq >= W.NT || c.site.size() > 2000 || c.idea < -1 ||
        c.idea > 3)
      return false;
    if (!std::isfinite(c.cash) || !std::isfinite(c.debt) || !num(c.quality) || !num(c.price) || !num(c.value) || !num(c.profit))
      return false;
    for (auto& s : c.site)
      if (s.town < 0 || s.town >= W.NT || !num(s.size) || !num(s.hp)) return false;
    for (auto& [n, v] : c.pull)
      if (n < 0 || n >= N || !num(v)) return false;
    for (auto& d : c.deal)
      if (!fine(d)) return false;
  }
  if (g.crime.size() != MAXN) return false;
  for (auto& c : g.crime) {
    const float* f = &c.make[0];
    for (size_t i = 0; i < offsetof(Crime, home) / sizeof(float); i++)
      if (!num(f[i])) return false;
    if (c.home < -1 || c.home >= W.NT || c.hidden > 1 || c.mob > 1 || c.legal > 15) return false;
  }
  for (int i = 0; i < 9; i++)
    if (!(g.black[i] > 0) || !num(g.black[i]) || !(g.black0[i] > 0) || !num(g.black0[i])) return false;
  for (float x : g.ratio0)
    if (!num(x)) return false;
  for (float x : g.asset)
    if (!num(x)) return false;
  if (g.size0.size() != MAXN || g.scars.size() > 9999) return false;
  for (auto& s : g.scars)
    if (!spot(s.p) || !num(s.k)) return false;
  if (!num(g.soot) || g.jobs.size() > 9999 || g.formed.size() > 9999) return false;
  for (auto& j : g.jobs)
    if (!nat(j.nat) || j.kind > 1 || j.what >= (j.kind ? (int)PLANTN : (int)GOODN) || !num(j.add)) return false;
  for (auto& t : g.ts)
    if (t.hold >= N || t.legal >= N || t.core >= N || !num(t.unrest) || !num(t.hit) || !num(t.siege)) return false;
  auto joined = [&](int a, int b) {
    for (auto& x : W.adj[a])
      if (x.to == b) return true;
    return false;
  };
  for (auto& u : g.units) {
    if (!nat(u.nat) || !node(u.a) || u.e < -1 || u.e >= E || !bns(u.bns) || u.mode > ATTACK || !spot(u.p) || !num(u.hp) ||
        !num(u.org) || !num(u.sup) || !num(u.t) || !num(u.xp) || !num(u.stop))
      return false;
    if (u.e >= 0 && W.edge[u.e].a != u.a && W.edge[u.e].b != u.a) return false;
    if (u.e < 0 && u.a >= W.NT && u.path.empty()) return false;
    int at = u.e < 0 ? u.a : W.edge[u.e].a == u.a ? W.edge[u.e].b : W.edge[u.e].a;
    for (int v : u.path) {
      if (!node(v) || !joined(at, v)) return false;
      at = v;
    }
  }
  for (auto& q : g.squads)
    if (!nat(q.nat) || q.kind > 3 || q.base < -1 || q.base >= W.NT || q.target < -1 ||
        (q.mission == M_STRIKE && q.target >= W.NT) || q.mission > M_INTERDICT || !num(q.planes) || !num(q.ready))
      return false;
  for (auto& w : g.wars) {
    if (w.A.empty() || w.B.empty()) return false;
    for (auto* s : {&w.A, &w.B})
      for (int n : *s)
        if (!nat(n)) return false;
    for (auto& [n, d] : w.dead)
      if (!nat(n)) return false;
  }
  for (auto& b : g.blocs)
    for (int n : b.m)
      if (!nat(n)) return false;
  for (auto& b : g.tblocs)
    for (int n : b.m)
      if (!nat(n)) return false;
  for (auto& f : g.fleets) {
    if (!nat(f.nat) || f.job > J_SHELL || f.target < -1 || f.target >= W.NT || f.home < -1 || f.home >= W.NT || !spot(f.p) ||
        !spot(f.goal) || !num(f.ships) || !num(f.org))
      return false;
    for (int v : f.path)
      if (!node(v)) return false;
  }
  for (auto& l : g.landings)
    if (!nat(l.nat) || !town(l.port) || !town(l.town) || W.link[l.port].empty() || W.link[l.town].empty()) return false;
  for (auto& c : g.clashes)
    if (!nat(c.a) || !nat(c.b) || !num(c.heat)) return false;
  for (auto& p : g.papers)
    if (!natOr(p.a) || !natOr(p.b) || !spot(p.at)) return false;
  for (auto& m : g.msgs)
    if (!nat(m.from) || !natOr(m.vs) || m.opts.size() != m.act.size() || m.said >= (int)m.opts.size()) return false;
  for (auto& d : g.dated)
    if (!natOr(d.a) || !natOr(d.b) || !natOr(d.c)) return false;
  for (auto& n : g.nat) {
    if (!town(n.cap) || !natOr(n.lord) || !natOr(n.host) || !natOr(n.sponsor) || n.kind > MILITANT || n.ideo >= IDEON ||
        n.res < -1 || n.res > 5 || n.flag > 4000)
      return false;
    if (n.custom.layout >= LAYOUTN || n.custom.emblem >= EMBLEMN || n.nukeRule > 2 || !num(n.nuke) || n.draft > 3) return false;
    for (auto p : n.pol)
      if (p > 2) return false;
    for (auto& f : n.figs)
      if (f.role > 5 || f.cls < 0 || f.cls >= CLSN || f.wantPol < 0 || f.wantPol >= POLN || f.wantOpt < 0 || f.wantOpt > 2)
        return false;
    for (auto& l : n.lines)
      if (l.eq >= EQN || l.fac < 0 || l.fac > 100000) return false;
    for (auto& t : n.temps)
      if (!bns(t.bns)) return false;
    if (n.temps.empty() && n.alive) return false;
    for (auto& s : n.sites)
      if (!town(s.town) || s.kind >= BUILDN) return false;
    for (auto& t : n.train)
      if (!town(t.town) || !bns(t.t.bns)) return false;
    for (auto& [o, d] : n.claim)
      if (!nat(o)) return false;
    if (!num((float)n.money) || !num(n.oil) || !num(n.steel) || !num(n.men) || !num(n.navy) || !num(n.stab)) return false;
  }
  return true;
}
static bool saneTape(const Replay& r) {
  size_t n = 0;
  for (uint32_t v : r.base) n += v & 65535;
  if (n != W.area.size()) return false;
  for (auto& d : r.days) {
    if (d.runs.size() & 1) return false;
    for (size_t i = 0; i + 1 < d.runs.size(); i += 2)
      if (d.runs[i] + size_t(d.runs[i + 1] & 65535) > n) return false;
  }
  return true;
}
static void ioStaff(Ar& a, Staff& s) {
  a.io(s.on), a.io(s.aim), a.io(s.stance), a.io(s.keep), a.io(s.size), a.io(s.told), a.io(s.shop), a.io(s.built), a.io(s.raised),
      a.io(s.drafted);
  a.io(s.did);
}
constexpr uint32_t SAVEV = 0x464C5337, SHAREV = 0x464C5734;
bool saveGame(const string& f) {
  FILE* h = fopen((f + ".tmp").c_str(), "wb");
  if (!h) return false;
  Ar a{h, true};
  uint32_t v = SAVEV;
  a.io(v);
  a.io(G);
  a.io(rec);
  a.io(G.box), a.io(G.boom);
  ioStaff(a, G.staff);
  bool ok = a.ok;
  fclose(h);
  if (!ok) return false;
  remove(f.c_str());
  return rename((f + ".tmp").c_str(), f.c_str()) == 0;
}
bool loadGame(const string& f, string& err) {
  FILE* h = fopen(f.c_str(), "rb");
  if (!h) {
    err = "No save found";
    return false;
  }
  Ar a{h, false};
  fseek(h, 0, SEEK_END);
  a.left = (size_t)ftell(h);
  rewind(h);
  uint32_t v = 0;
  a.io(v);
  Game g;
  Replay tape;
  if (v == SHAREV) {
    WorldCard c;
    a.io(c);
    a.io(v);
  }
  if (v == SAVEV) {
    a.io(g), a.io(tape);
    if (a.ok && a.left) a.io(g.box), a.io(g.boom);  // saves from before these rules end here
    if (!(g.boom >= .1f && g.boom <= 10)) g.boom = 1;
    if (a.ok && a.left) ioStaff(a, g.staff);  // and saves from before ministers end here
    auto& s = g.staff;
    if (!a.ok || s.aim > 2 || s.stance > ATTACK || !(s.keep >= 0 && s.keep <= 400) || !(s.size >= 0 && s.size <= 1) ||
        !std::isfinite(s.told) || s.did.size() > 40)
      a.ok = false;
  }
  fclose(h);
  if (v != SAVEV || !a.ok || !sane(g)) {
    err = "That file is from another version or is damaged";
    return false;
  }
  bool keep = !tape.days.empty() && saneTape(tape);
  G = std::move(g);
  auto& [tn, tv, to] = a.towns;
  for (int t = 0; t < W.NT; t++) {
    auto& w = W.town[t];
    w.name = tn[t];
    w.money = tv[t][0], w.men = tv[t][1], w.oil = tv[t][2], w.steel = tv[t][3], w.pop = tv[t][4];
    w.nat = to[t];
  }
  G.nat.reserve(MAXN);
  for (auto& n : G.nat) n.cells = 0;
  for (uint16_t c : G.own)
    if (c != SEA) G.nat[c].cells++;
  rebuildIndex();
  economy();
  allDirty = true;
  dirtyBlocks.clear();
  supplyLines.clear();
  if (G.player >= 0) supplyNet(G.player);
  recStart();
  if (keep) rec = std::move(tape);
  return true;
}
bool shareWorld(const string& f, const WorldCard& card) {
  FILE* h = fopen(f.c_str(), "wb");
  if (!h) return false;
  Ar a{h, true};
  uint32_t v = SHAREV;
  WorldCard c = card;
  Replay none;
  int me = G.player;
  a.io(v);
  a.io(c);
  v = SAVEV;
  a.io(v);
  G.player = -1;
  a.io(G);
  a.io(none);
  a.io(G.box), a.io(G.boom);
  G.player = me;
  fclose(h);
  return a.ok;
}
bool readCard(const string& f, WorldCard& c) {
  FILE* h = fopen(f.c_str(), "rb");
  if (!h) return false;
  Ar a{h, false};
  fseek(h, 0, SEEK_END);
  a.left = (size_t)ftell(h);
  rewind(h);
  uint32_t v = 0;
  a.io(v);
  if (v == SHAREV) a.io(c);
  fclose(h);
  c.file = f;
  if (c.title.size() > 80) c.title.resize(80);
  if (c.by.size() > 40) c.by.resize(40);
  if (c.about.size() > 600) c.about.resize(600);
  if (c.sides.size() > 12) c.sides.resize(12);
  return v == SHAREV && a.ok;
}
bool loadWorldFile(const string& f, string& err) { return loadGame(f, err); }
