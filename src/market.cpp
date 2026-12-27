// Goods, prices, jobs, banks and debt. Every country makes and uses forty goods. What one factory needs another has to make, dig
// up or import, so a shortage at the bottom works its way up.
#include "game.h"
#include <fstream>
#include <sstream>
//                     key           name                    group trade from  poor   rich  work
const GoodDef GOOD[GOODN] = {
    {"crops", "Crops", 0, true, 0, .075f, .006f, 2.2f, "Eaten, fed to animals and turned into food and drinks."},
    {"livestock", "Meat and milk", 0, true, 0, .03f, .004f, 1.8f, "Most of it goes to food factories."},
    {"fish", "Fish", 0, true, 0, .014f, .002f, 1.6f, "Needs fuel for the boats."},
    {"timber", "Timber", 0, true, 0, .012f, .001f, 1.2f, "For paper, furniture and building."},
    {"cotton", "Cotton and wool", 0, true, 0, .003f, .0005f, 1.8f, "For clothing."},
    {"coal", "Coal", 0, true, 0, .006f, .0005f, .9f, "For power stations, steel and cement."},
    {"crude", "Crude oil", 0, true, 1880, .0f, .0f, .2f, "Refineries turn it into fuel and plastics."},
    {"gas", "Natural gas", 0, true, 1930, .004f, .006f, .2f, "For power stations, heating and fertiliser."},
    {"iron", "Iron ore", 0, true, 0, 0, 0, .6f, "For steel."},
    {"ore", "Copper and other ores", 0, true, 0, 0, 0, .7f, "Smelted into metals."},
    {"rare", "Rare earths", 0, true, 1965, 0, .0003f, .6f, "Tiny amounts, but no chips or missiles without them."},
    {"gold", "Gold and gems", 0, true, 0, .002f, .003f, .7f, "Mostly dug up to be put back in a vault."},
    {"cement", "Cement and stone", 1, true, 0, .006f, .004f, .8f, "For building."},
    {"power", "Electricity", 1, false, 1895, .012f, .016f, .3f, "Nearly everything stops without it."},
    {"fuel", "Fuel", 1, true, 1890, .022f, .02f, .2f, "For lorries, ships, tractors and anyone with a car."},
    {"steel", "Steel", 1, true, 0, .003f, .002f, .6f, "For cars, machines, ships and buildings."},
    {"metals", "Copper and aluminium", 1, true, 0, .001f, .001f, .6f, "For wiring, cars and electronics."},
    {"chemicals", "Chemicals", 1, true, 0, .004f, .006f, .5f, "For medicine, plastics and farming."},
    {"fertiliser", "Fertiliser", 1, true, 1910, .003f, .0005f, .4f, "Harvests fall without it."},
    {"plastics", "Plastics", 1, true, 1935, .003f, .004f, .7f, "In almost everything."},
    {"paper", "Paper and packaging", 1, true, 0, .006f, .007f, .7f, "Food needs wrapping."},
    {"food", "Food", 2, true, 0, .16f, .055f, 1.f, "Prices here decide whether people stay calm."},
    {"drinks", "Drinks and tobacco", 2, true, 0, .03f, .02f, .6f, "Easy to tax."},
    {"clothing", "Clothing", 2, true, 0, .045f, .022f, 1.8f, "Poor countries climb the ladder with it."},
    {"medicine", "Medicine", 2, true, 0, .012f, .02f, .5f, "Hospitals can't work without it."},
    {"furniture", "Furniture and household goods", 2, true, 0, .02f, .022f, 1.2f, "People buy it when times are good."},
    {"chips", "Computer chips", 3, true, 1968, .0005f, .001f, .4f, "Electronics, cars and weapons all wait for them."},
    {"electronics", "Electronics", 3, true, 1925, .012f, .022f, .7f, "Phones, computers and everything with a screen."},
    {"cars", "Cars and lorries", 3, true, 1903, .012f, .032f, .8f, "A long supply chain with a lot of jobs."},
    {"machinery", "Machinery", 3, true, 0, .03f, .035f, .9f, "Every new factory needs it."},
    {"planes", "Ships and aircraft", 3, true, 0, .003f, .008f, .7f, "Few countries can."},
    {"weapons", "Arms industry", 3, true, 0, .008f, .010f, .7f, "Sold abroad. Your own army's orders are under Production."},
    {"building", "Construction", 4, false, 0, .08f, .085f, 1.3f, "Homes, roads and factories."},
    {"shops", "Shops and trade", 4, false, 0, .11f, .10f, 1.6f, "Where most people find their first job."},
    {"haulage", "Transport", 4, false, 0, .05f, .045f, 1.f, "Lorries, trains and buses. Runs on fuel."},
    {"software", "Telecoms and software", 4, true, 1950, .02f, .055f, .6f, "Small, rich and easy to move abroad."},
    {"banking", "Banking and insurance", 4, true, 0, .025f, .065f, .6f, "Lends to everyone else."},
    {"tourism", "Tourism", 4, true, 1920, .012f, .028f, 1.4f, "Disappears the moment there's a war on."},
    {"housing", "Housing", 4, false, 0, .07f, .13f, .2f, "Rents and mortgages."},
    {"services", "Health, schools and offices", 4, false, 0, .12f, .19f, 1.4f, "Paid for mostly by the state."}};
const char* PLANTNAME[PLANTN] = {"Coal", "Gas", "Oil", "Nuclear", "Hydro", "Wind", "Solar"};
static const int PLANTFROM[PLANTN] = {0, 1950, 1910, 1957, 0, 1990, 1998};
static vector<GoodUse> IN[GOODN];
const vector<GoodUse>& madeFrom(int g) {
  if (IN[STEEL].empty()) {
    IN[CROPS] = {{FERTILISER, .07f}, {FUEL, .05f}, {MACHINERY, .02f}};
    IN[LIVESTOCK] = {{CROPS, .32f}};
    IN[FISH] = {{FUEL, .12f}};
    IN[TIMBER] = {{FUEL, .06f}};
    IN[COTTON] = {{FERTILISER, .08f}, {FUEL, .03f}};
    IN[COAL] = {{MACHINERY, .05f}, {POWER, .04f}};
    IN[CRUDE] = {{MACHINERY, .05f}};
    IN[GAS] = {{MACHINERY, .05f}};
    IN[IRON] = {{MACHINERY, .06f}, {FUEL, .05f}};
    IN[ORE] = {{MACHINERY, .06f}, {POWER, .05f}};
    IN[RARE] = {{CHEMICALS, .15f}};
    IN[GOLD] = {{MACHINERY, .05f}, {POWER, .04f}};
    IN[CEMENT] = {{COAL, .10f}, {POWER, .08f}};
    IN[POWER] = {};
    IN[FUEL] = {{CRUDE, .62f}};
    IN[STEEL] = {{IRON, .22f}, {COAL, .17f}, {POWER, .06f}};
    IN[METALS] = {{ORE, .38f}, {POWER, .14f}};
    IN[CHEMICALS] = {{CRUDE, .08f}, {GAS, .10f}, {POWER, .05f}};
    IN[FERTILISER] = {{GAS, .30f}, {CHEMICALS, .10f}};
    IN[PLASTICS] = {{CRUDE, .12f}, {CHEMICALS, .28f}};
    IN[PAPER] = {{TIMBER, .26f}, {POWER, .07f}};
    IN[FOOD] = {{CROPS, .20f}, {LIVESTOCK, .18f}, {FISH, .04f}, {PAPER, .04f}, {POWER, .02f}};
    IN[DRINKS] = {{CROPS, .14f}, {PAPER, .05f}};
    IN[CLOTHING] = {{COTTON, .20f}, {CHEMICALS, .06f}, {POWER, .03f}};
    IN[MEDICINE] = {{CHEMICALS, .20f}};
    IN[FURNITURE] = {{TIMBER, .16f}, {PLASTICS, .09f}, {STEEL, .05f}};
    IN[CHIPS] = {{RARE, .05f}, {CHEMICALS, .12f}, {POWER, .08f}};
    IN[ELECTRONICS] = {{CHIPS, .22f}, {METALS, .09f}, {PLASTICS, .08f}};
    IN[CARS] = {{STEEL, .16f}, {ELECTRONICS, .09f}, {CHIPS, .03f}, {PLASTICS, .06f}, {METALS, .05f}};
    IN[MACHINERY] = {{STEEL, .18f}, {ELECTRONICS, .07f}, {METALS, .06f}};
    IN[PLANES] = {{STEEL, .12f}, {METALS, .09f}, {ELECTRONICS, .10f}, {MACHINERY, .09f}};
    IN[WEAPONS] = {{STEEL, .16f}, {ELECTRONICS, .08f}, {CHEMICALS, .06f}, {RARE, .01f}};
    IN[BUILDING] = {{CEMENT, .14f}, {STEEL, .08f}, {TIMBER, .05f}, {MACHINERY, .04f}};
    IN[SHOPS] = {{HAULAGE, .06f}, {POWER, .04f}};
    IN[HAULAGE] = {{FUEL, .20f}, {CARS, .05f}};
    IN[SOFTWARE] = {{ELECTRONICS, .06f}, {POWER, .04f}};
    IN[BANKING] = {{SOFTWARE, .06f}};
    IN[TOURISM] = {{FOOD, .10f}, {HAULAGE, .10f}};
    IN[HOUSING] = {{BUILDING, .08f}, {POWER, .03f}};
    IN[SERVICES] = {{MEDICINE, .07f}, {POWER, .02f}, {SOFTWARE, .02f}};
  }
  return IN[g];
}
static const float FUELUSE = .42f;  // what a coal, gas or oil station burns for each unit of power
static std::map<string, vector<std::pair<int, float>>> special;
static std::map<string, std::array<float, PLANTN>> mixes;
vector<float> priceLog[GOODN], worldLog[GOODN];
static bool on(int g) { return year() >= GOOD[g].from; }
bool plantOK(int p) { return year() >= PLANTFROM[p]; }
void loadEconomy(const string& dir) {
  special.clear(), mixes.clear();
  std::ifstream f(dir + "/economy.txt");
  string l;
  while (std::getline(f, l)) {
    std::stringstream s(l);
    string k, c, w;
    s >> k >> c;
    if (k != "goods" && k != "power") continue;
    std::array<float, PLANTN> m = {};
    while (s >> w) {
      size_t e = w.find('=');
      if (e == string::npos) continue;
      string n = w.substr(0, e);
      float v = (float)atof(w.c_str() + e + 1);
      if (k == "goods") {
        for (int g = 0; g < GOODN; g++)
          if (n == GOOD[g].key) special[c].push_back({g, v});
      } else {
        static const char* pn[] = {"coal", "gas", "oil", "nuclear", "hydro", "wind", "solar"};
        for (int p = 0; p < PLANTN; p++)
          if (n == pn[p]) m[p] = v;
      }
    }
    if (k == "power") mixes[c] = m;
  }
}
void ecoFresh(int n) {
  if ((int)G.eco.size() < MAXN) G.eco.resize(MAXN);
  auto& e = G.eco[n];
  memset(&e, 0, sizeof e);
  for (int g = 0; g < GOODN; g++) e.mul[g] = e.met[g] = e.price[g] = 1, e.keep[g] = 15;
  e.mix[PW_COAL] = 1;
  e.quota = e.idx = e.wage = e.cpi = e.slow = e.shares = e.access = e.level = 1;
  e.jobless = .06f;
  e.conf = 70;
  e.rate = e.rateAim = 3.5f;
  e.bond = 5;
  e.bank = 12;
  bool old = year() < 1955;
  e.band[0] = .10f, e.band[1] = .24f, e.band[2] = .38f, e.band[3] = .48f;
  e.allowance = .25f;
  e.capGain = .20f;
  e.vat[0] = .05f, e.vat[1] = .20f, e.vat[2] = .25f;
  e.minWage = old ? .2f : .45f;
  e.hours = old ? 52 : 40;
  e.retire = old ? 70 : 65;
  e.dole = old ? .1f : .4f;
  e.freeBank = !old && G.nat.size() > (size_t)n && G.nat[n].ideo == DEMOCRACY;
  e.tax = .3f;
}
/* ---------- who holds which homeland ---------- */
struct Part {
  int o;
  float m, r;  // share of its people and business, share of its oil and gas
};
static vector<vector<Part>> parts;
static void split() {
  int N = (int)G.nat.size();
  static vector<float> all, oil;
  all.assign(MAXN, 0), oil.assign(MAXN, 0);
  if ((int)G.size0.size() != MAXN) return;
  for (int o = 0; o < MAXN; o++) all[o] = G.size0[o][0], oil[o] = G.size0[o][1];
  static vector<std::array<float, 2>> t;
  t.assign(size_t(N) * MAXN, {0, 0});
  for (int i = 0; i < W.NT; i++) {
    auto& w = W.town[i];
    auto& s = G.ts[i];
    float k = (s.legal != s.hold                 ? .35f
               : s.core == s.hold || s.core >= N ? 1
                                                 : .6f) *
              (1 - .5f * s.unrest) * (1 - std::min(.7f, s.hit * .3f));
    auto& q = t[size_t(s.hold) * MAXN + w.nat];
    q[0] += w.money * k / std::max(1e-6f, all[w.nat]);
    q[1] += oil[w.nat] > 1e-6f ? w.oil * k / oil[w.nat] : w.money * k / std::max(1e-6f, all[w.nat]);
  }
  parts.assign(N, {});
  for (int n = 0; n < N; n++)
    for (int o = 0; o < MAXN; o++)
      if (auto& q = t[size_t(n) * MAXN + o]; q[0] > 1e-5f || q[1] > 1e-5f) parts[n].push_back({o, q[0], q[1]});
}
static float rich(int n, float avg) {
  auto& c = G.nat[n];
  float pc = c.gdp0 / std::max(.05f, c.pop);
  return clampv((std::log(std::max(.001f, pc / avg)) + 1.9f) / 3.3f, 0.f, 1.f);
}
void startMarket() {
  int N = (int)G.nat.size();
  madeFrom(0);
  G.eco.assign(MAXN, Eco());
  G.jobs.clear();
  for (int n = 0; n < MAXN; n++) ecoFresh(n);
  G.cap0.assign(MAXN, {});
  G.use0.assign(MAXN, {});
  G.asset = {1, 1, 1};
  for (int g = 0; g < GOODN; g++) priceLog[g].clear(), worldLog[g].clear(), G.world[g] = 1;
  G.size0.assign(MAXN, {0, 0});
  for (auto& w : W.town) G.size0[w.nat][0] += w.money, G.size0[w.nat][1] += w.oil;
  split();
  // homelands, not today's owners: a town keeps making what it always made, whoever runs it
  vector<float> size(MAXN), oil(MAXN), stl(MAXN);
  for (auto& w : W.town) size[w.nat] += w.money, oil[w.nat] += w.oil, stl[w.nat] += w.steel;
  float gd = 0, pp = 0;
  for (auto& c : G.nat)
    if (size[&c - &G.nat[0]] > 0) gd += c.gdp0, pp += c.pop;
  float avg = gd / std::max(1.f, pp);
  vector<std::array<float, GOODN>> w(N), F(N), x(N), use(N);
  vector<std::array<float, PLANTN>> mix(N);
  for (int o = 0; o < N; o++) {
    if (size[o] <= 0) continue;
    auto& c = G.nat[o];
    float r = rich(o, avg);
    float tot = 0;
    for (int g = 0; g < GOODN; g++) {
      F[o][g] = on(g) ? GOOD[g].poor * (1 - r) + GOOD[g].rich * r : 0;
      tot += F[o][g];
    }
    for (int g = 0; g < GOODN; g++) F[o][g] *= size[o] / tot;
    static const float lo[5] = {1.6f, .5f, .8f, .12f, .4f}, hi[5] = {.45f, 1.2f, .9f, 1.6f, 1.3f};
    for (int g = 0; g < GOODN; g++) {
      int k = GOOD[g].group;
      w[o][g] = on(g) ? (lo[k] * (1 - r) + hi[k] * r) * size[o] : 0;
    }
    w[o][CLOTHING] *= 1.6f - r;
    w[o][CHIPS] *= r * r * .25f;
    w[o][PLANES] *= .3f, w[o][RARE] *= .1f, w[o][CARS] *= .5f, w[o][IRON] *= .4f, w[o][ORE] *= .4f, w[o][COAL] *= .4f,
        w[o][GAS] *= .4f;
    if (year() > 1990)
      if (auto it = special.find(c.code); it != special.end())
        for (auto [g, m] : it->second)
          if (on(g)) w[o][g] *= m;
    w[o][CRUDE] = on(CRUDE) ? oil[o] : 0;
    if (year() <= 1990)
      w[o][GAS] = on(GAS) ? oil[o] * .8f + .02f * size[o] : 0, w[o][STEEL] = stl[o], w[o][IRON] = stl[o] * .7f + .1f * size[o],
      w[o][COAL] = stl[o] * .7f + .2f * size[o];
    auto& m = mix[o];
    if (auto it = mixes.find(c.code); it != mixes.end() && year() > 2005)
      m = it->second;
    else {
      m = year() < 1955   ? std::array<float, PLANTN>{75, 0, 5, 0, 20, 0, 0}
          : year() < 1995 ? std::array<float, PLANTN>{48, 14, 16, r > .7f && year() > 1972 ? 10.f : 0.f, 20, 0, 0}
                          : std::array<float, PLANTN>{26, 34, 6, 0, 24, 5, 5};
      if (c.cont == "Africa" && year() > 1990) m = {8, 26, 12, 0, 46, 4, 4};
    }
    float s = 0;
    for (int p = 0; p < PLANTN; p++) s += m[p] = plantOK(p) ? m[p] : 0;
    if (s <= 0) m[PW_COAL] = s = 1;
    for (float& v : m) v /= s;
  }
  vector<float> k(N, 1);
  for (int it = 0; it < 60; it++) {
    std::array<float, GOODN> W0 = {}, U = {};
    for (int o = 0; o < N; o++) {
      if (size[o] <= 0) continue;
      use[o] = F[o];
      for (int h = 0; h < GOODN; h++)
        for (auto& q : IN[h])
          if (on(q.g)) use[o][q.g] += q.k * x[o][h];
      float e = x[o][POWER] * FUELUSE;
      if (on(POWER)) use[o][COAL] += e * mix[o][PW_COAL], use[o][GAS] += e * mix[o][PW_GAS], use[o][FUEL] += e * mix[o][PW_OIL];
      for (int g = 0; g < GOODN; g++) U[g] += use[o][g], W0[g] += w[o][g] * k[o];
    }
    for (int o = 0; o < N; o++) {
      if (size[o] <= 0) continue;
      float va = 0;
      for (int g = 0; g < GOODN; g++) {
        x[o][g] = !on(g) ? 0 : GOOD[g].trade ? U[g] * w[o][g] * k[o] / std::max(1e-9f, W0[g]) : use[o][g];
        float in = 0;
        for (auto& q : IN[g]) in += on(q.g) ? q.k : 0;
        if (g == POWER) in += FUELUSE * (mix[o][0] + mix[o][1] + mix[o][2]);
        va += x[o][g] * (1 - in);
      }
      k[o] = clampv(k[o] * std::pow(size[o] / std::max(1e-9f, va), .5f), .02f, 50.f);
    }
  }
  for (int o = 0; o < N; o++)
    for (int g = 0; g < GOODN; g++) G.cap0[o][g] = x[o][g], G.use0[o][g] = F[o][g];
  G.ratio0.fill(0);
  for (int n = 0; n < N; n++) {
    auto& e = G.eco[n];
    ecoFresh(n);
    auto& c = G.nat[n];
    if (parts[n].size()) {
      float s = 0;
      for (float& v : e.mix) v = 0;
      for (auto& p : parts[n])
        for (int i = 0; i < PLANTN; i++) e.mix[i] += mix[p.o][i] * p.m * size[p.o], s += mix[p.o][i] * p.m * size[p.o];
      if (s > 0)
        for (float& v : e.mix) v /= s;
      else
        e.mix[0] = 1;
    }
    for (auto& p : parts[n])
      for (int g = 0; g < GOODN; g++) {
        float q = g == CRUDE || g == GAS ? p.r : p.m;
        e.out[g] += x[p.o][g] * q, e.need[g] += use[p.o][g] * p.m;
      }
    for (int g = 0; g < GOODN; g++) e.cap[g] = e.out[g] * 1.12f, e.order[g] = e.out[g], e.stock[g] = e.need[g] * 15;
    float r = rich(n, avg);
    e.jobless = .035f + .05f * (1 - r) + rnd() * .03f;
    e.rate = e.rateAim = year() > 1990 ? 2.2f + 6 * (1 - r) + rnd() * 1.5f : 4;
    e.conf = 55 + 30 * r;
    e.reserves = c.start * (12 + 20 * r);
    if (c.kind == STATE && year() > 1990) {  // debts most states already carry
      static const char* heavy = "JPN ITA USA GRC FRA GBR ESP BEL PRT CAN SGP LBN SDN VEN EGY PAK BRA IND ARG UKR ";
      c.debt = c.gdp0 * (.28f + .35f * rnd() + (strstr(heavy, (c.code + " ").c_str()) ? .55f : 0) + (c.code == "JPN" ? 1.1f : 0));
      if (strstr("NOR ARE KWT QAT SAU SGP CHN ", (c.code + " ").c_str()))
        e.fund[0] = c.start * (c.code == "NOR" || c.code == "KWT" ? 400.f : 90.f), c.debt *= .3;
    }
    if (!G.scene.size()) {
      static const std::pair<const char*, float> hot[] = {
          {"ARG", 28}, {"TUR", 30}, {"VEN", 170}, {"IRN", 41}, {"NGA", 17}, {"EGY", 12}, {"SDN", 90}, {"ZWE", 26},
          {"LBN", 15}, {"MMR", 27}, {"HTI", 28},  {"MWI", 28}, {"ETH", 13}, {"AGO", 17}, {"UKR", 9},  {"RUS", 7},
          {"KAZ", 11}, {"BOL", 21}, {"SSD", 60},  {"CUB", 15}, {"YEM", 22}, {"SYR", 25}};
      for (auto& h : hot)
        if (c.code == h.first)
          c.infl = h.second, e.rate = e.rateAim = std::min(60.f, h.second * 1.1f), e.conf -= std::min(22.f, 6 + h.second * .3f);
    }
    if (c.ideo == SOCIALIST)
      for (int g = 0; g < GOODN; g++) e.own[g] = g != FOOD && g != SHOPS && g != CLOTHING && g != TOURISM;
    else
      for (int g : {(int)CRUDE, (int)GAS})
        if (c.ideo != DEMOCRACY || c.code == "NOR" || c.code == "BRA" || c.code == "MEX") e.own[g] = 1;
  }
}

/* ---------- small sums ---------- */
float ecoDay(int n) { return std::max(.001f, G.nat[n].gdp / std::max(.01f, G.nat[n].gdp0) * G.nat[n].start); }
float yearOf(int n) { return std::max(.05f, G.nat[n].gdp); }
float debtShare(int n) { return float(G.nat[n].debt) / yearOf(n); }
const char* rating(int n) {
  auto& e = G.eco[n];
  if (e.shut > G.day()) return "D";
  float s = e.conf - debtShare(n) * 21 - std::max(0.f, G.nat[n].infl - 6) * 1.2f;
  return s > 68 ? "AAA" : s > 60 ? "AA" : s > 51 ? "A" : s > 42 ? "BBB" : s > 33 ? "BB" : s > 20 ? "B" : "CCC";
}
// ten equal groups of people, from the poorest to the richest, as multiples of the average wage
static const float DEC[10] = {.18f, .32f, .45f, .58f, .72f, .88f, 1.06f, 1.32f, 1.72f, 2.77f};
float bandRate(const Eco& e, float drift) {
  float t = 0;
  for (float d : DEC) {
    float y = d * (1 + drift), left = std::max(0.f, y - e.allowance);
    static const float edge[3] = {.6f, 1.3f, 2.6f};
    float a = std::min(left, edge[0]), b = clampv(left - edge[0], 0.f, edge[1] - edge[0]),
          c = clampv(left - edge[1], 0.f, edge[2] - edge[1]), f = std::max(0.f, left - edge[2]);
    t += (a * e.band[0] + b * e.band[1] + c * e.band[2] + f * e.band[3]) / (1 + drift);
  }
  return t / 10;
}
static const Eco& plain() {
  static Eco e;
  static bool ok = false;
  if (!ok) {
    ok = true;
    memset(&e, 0, sizeof e);
    e.band[0] = .10f, e.band[1] = .24f, e.band[2] = .38f, e.band[3] = .48f, e.allowance = .25f;
  }
  return e;
}
static bool pays(int n, double m) {
  auto& N = G.nat[n];
  if (G.freeAll && n == G.player) return true;
  if (N.money < m) return false;
  N.money -= m;
  return true;
}
static string money(double v) {
  char b[40];
  snprintf(b, 40, v >= 100 ? "$%.0fB" : v >= 1 ? "$%.1fB" : "$%.0fM", v >= 1 ? v : v * 1000);
  return b;
}

/* ---------- one day ---------- */
void market() {
  int N = (int)G.nat.size(), day = G.day();
  if ((int)G.eco.size() < MAXN || (int)G.cap0.size() < MAXN) return;
  madeFrom(0);
  split();
  static vector<float> gdp;
  gdp.assign(N, 0);
  float all = 0;
  for (int n = 0; n < N; n++)
    if (G.nat[n].alive) all += gdp[n] = ecoDay(n);
  std::array<float, GOODN> bid = {}, offer = {};
  static vector<std::array<float, GOODN>> want, spare;
  want.assign(N, {}), spare.assign(N, {});
  for (auto it = G.jobs.begin(); it != G.jobs.end();) {
    if (!G.nat[it->nat].alive) {
      it = G.jobs.erase(it);
      continue;
    }
    if (G.eco[it->nat].met[BUILDING] > .6f || day % 2) it->left--;
    if (it->left > 0) {
      ++it;
      continue;
    }
    auto& e = G.eco[it->nat];
    if (it->kind)
      e.plant[it->what] += it->add;
    else
      e.add[it->what] += it->add;
    if (it->nat == G.player)
      say(string("Finished: ") + (it->kind ? string("a new ") +
                                                 (it->what == PW_NUCLEAR ? "nuclear"
                                                  : it->what == PW_HYDRO ? "hydro"
                                                  : it->what == PW_SOLAR ? "solar"
                                                  : it->what == PW_WIND  ? "wind"
                                                  : it->what == PW_GAS   ? "gas"
                                                  : it->what == PW_OIL   ? "oil"
                                                                         : "coal") +
                                                 " power station"
                                           : "new capacity for " + string(GOOD[it->what].name)),
          1, W.node[G.nat[it->nat].cap], {it->nat});
    it = G.jobs.erase(it);
  }
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    auto& e = G.eco[n];
    if (!c.alive) continue;
    std::array<float, GOODN> cap = {}, F = {};
    for (auto& p : parts[n]) {
      if (p.o >= (int)G.cap0.size()) continue;
      for (int g = 0; g < GOODN; g++) {
        cap[g] += G.cap0[p.o][g] * (g == CRUDE || g == GAS ? p.r : p.m);
        F[g] += G.use0[p.o][g] * p.m;
      }
    }
    // how open the world is to them
    float a = 1 - .7f * c.block;
    for (int j = 0; j < N; j++)
      if (j != n && gdp[j] > 0 && all > 0 && (atWar(n, j) || c.sanction[j] || G.nat[j].sanction[n])) a -= gdp[j] / all * 1.5f;
    e.access += (clampv(a, .08f, 1.f) - e.access) * .15f;
    bool war = inWar(n);
    float soot = std::min(.88f, G.soot * 1.15f);
    float hands = std::pow(e.hours / 40, .5f) * (1 + (e.retire - 65) * .008f) * (year() < 1955 ? .87f : 1.f);
    float buy =
        clampv(.45f + .55f * e.idx - (e.cpi / e.level - 1) * .35f - (bandRate(e, e.drift) - bandRate(plain())) * .9f -
                   ((e.vat[1] - .2f) * .5f + (e.vat[0] - .05f) * .35f + (e.vat[2] - .25f) * .1f) + (e.wage - e.idx) * .15f,
               .2f, 1.6f);
    float hope = clampv(1 + (e.conf - 65) * .004f - (e.rate - c.infl - 1.5f) * .035f + (e.bank < 6 ? (e.bank - 6) * .05f : 0) -
                            (war ? .08f : 0) - e.windfall * .15f - (c.tax[1] - .2f) * .5f,
                        .25f, 1.4f);
    // power stations and what they burn
    float ele = 0, fire[3] = {};
    float base = cap[POWER] * 1.12f * e.mul[POWER];
    int burn[3] = {COAL, GAS, FUEL};
    for (int p = 0; p < PLANTN; p++) {
      float k = base * e.mix[p] + e.plant[p];
      if (p == PW_SOLAR || p == PW_WIND) k *= p == PW_SOLAR ? 1 - soot : 1.f;
      if (p < 3) fire[p] = k, k *= .15f + .85f * std::min(1.f, e.met[burn[p]] * 1.03f);
      ele += k;
    }
    for (int g = 0; g < GOODN; g++) {
      float k = (cap[g] * 1.12f * e.mul[g] + e.add[g]);
      if (g == POWER) k = ele;
      if (g == CRUDE) k *= e.quota;
      if (g == CROPS || g == LIVESTOCK || g == FISH || g == COTTON) k *= 1 - (g == FISH ? .6f : 1.f) * soot;
      if (g == TOURISM) k *= (war ? .35f : 1) * (1 - .6f * soot);
      if (e.own[g] == 1) k *= .94f;
      if (e.strikeTill > day && e.strike == g) k *= .12f;
      e.cap[g] = k * (g == POWER ? 1 : clampv(hands, .5f, 1.25f));
    }
    e.idle = 0;
    float va = 0, va0 = 0, jobs = 0, jobs0 = 0;
    for (int g = 0; g < GOODN; g++) {
      if (!on(g)) {
        e.out[g] = e.need[g] = 0, e.met[g] = 1;
        continue;
      }
      float lim = 1, in = 0;
      for (auto& q : IN[g])
        if (on(q.g)) lim *= 1 - std::min(1.f, q.k * 5) * (1 - e.met[q.g]), in += q.k;
      if (g == POWER) in += FUELUSE * (fire[0] + fire[1] + fire[2]) / std::max(1e-6f, ele);
      float q = std::min(e.order[g], e.cap[g]) * lim;
      e.out[g] += (std::max(0.f, q) - e.out[g]) * .25f;
      va += e.out[g] * (1 - std::min(.9f, in));
      va0 += cap[g] * (1 - std::min(.9f, in));
      jobs += e.out[g] * GOOD[g].work, jobs0 += cap[g] * GOOD[g].work;
      if (e.cap[g] > 0) e.idle += std::max(0.f, 1 - e.out[g] / e.cap[g]) / GOODN;
    }
    if (va0 > 1e-6f) e.idx += (clampv(va / va0, .12f, 3.5f) - e.idx) * .12f;
    // what everybody wants to buy
    for (int g = 0; g < GOODN; g++) {
      e.need[g] = 0;
      if (!on(g)) continue;
      bool gov = g == SERVICES || g == WEAPONS, inv = g == BUILDING || g == MACHINERY;
      float dear = e.price[g] / std::max(.2f, e.level) * (1 + (g == FUEL ? .0f : 0)),
            el = g == FOOD || g == MEDICINE || g == POWER || g == HOUSING || g == SERVICES || g == CROPS ? .25f
                 : g == FUEL || g == GAS                                                                 ? .35f
                                                                                                         : .75f;
      float k = gov   ? .55f + .3f * (c.spend[1] + c.spend[2]) + .15f * e.idx
                : inv ? hope * (.4f + .6f * e.idx)
                      : (el < .3f ? .55f + .45f * buy : buy);
      if (gov) k = std::max(.2f, k);
      if (g == TOURISM && war) k *= .6f;
      e.need[g] = F[g] * k * std::pow(clampv(dear, .2f, 8.f), -el);
    }
    for (int h = 0; h < GOODN; h++) {
      float q = std::min(e.order[h], e.cap[h]);
      for (auto& i : IN[h])
        if (on(i.g)) e.need[i.g] += i.k * q;
    }
    for (int p = 0; p < 3; p++)
      if (on(POWER) && on(burn[p])) e.need[burn[p]] += fire[p] * FUELUSE * std::min(1.f, e.need[POWER] / std::max(1e-6f, ele));
    if (war) e.need[FUEL] *= 1.1f, e.need[WEAPONS] *= 1.4f;
    for (int g = 0; g < GOODN; g++) {
      if (!on(g)) continue;
      float store = e.need[g] * e.keep[g],
            fill = GOOD[g].group < 4 && g != POWER ? clampv((store - e.stock[g]) * .02f, 0.f, e.need[g] * .5f) : 0;
      float gap = e.need[g] + fill - e.out[g];
      if (!GOOD[g].trade) continue;
      if (gap > 0)
        want[n][g] = gap * e.access;
      else
        spare[n][g] = 0;
      // factories could make more than they do: that is what they offer abroad
      float push = .893f + .107f * clampv((G.world[g] - 1) * 3, 0.f, 1.f);  // extra shifts only when it pays
      spare[n][g] = std::max(0.f, e.cap[g] * push - e.need[g] - fill) * e.access;
      if (gap > 0 && e.cap[g] * .893f > e.need[g]) want[n][g] = std::max(0.f, gap) * e.access * .5f;
      bid[g] += want[n][g], offer[g] += spare[n][g];
    }
  }
  bool first = G.ratio0[CROPS] <= 0;
  for (int g = 0; g < GOODN; g++) {
    float r = bid[g] > 1e-6f ? bid[g] / std::max(1e-6f, offer[g]) : 1;
    if (first || G.ratio0[g] <= 0) G.ratio0[g] = clampv(r, .02f, 50.f);
    float t = clampv(std::pow(r / G.ratio0[g], .9f), .3f, 7.f);
    G.world[g] += (t - G.world[g]) * .03f;
    G.wanted[g] = bid[g], G.offered[g] = offer[g];
  }
  {  // the market as a whole stays put, so prices say what is scarce rather than what year it is
    float m = 0, k = 0;
    for (int g = 0; g < GOODN; g++)
      if (GOOD[g].trade && on(g)) m += std::log(std::max(.01f, G.world[g])), k++;
    m = std::exp(-m / std::max(1.f, k) * .02f);
    for (int g = 0; g < GOODN; g++)
      if (GOOD[g].trade) G.world[g] *= m;
  }
  if (all > 0) {  // three things a central bank can gamble on
    G.asset[0] = clampv(G.asset[0] * (1 + .00016f + (rnd() - .5f) * .014f - G.tension * .000004f), .1f, 60.f);
    G.asset[1] = clampv(G.asset[1] * (1 + .00008f + (rnd() - .5f) * .010f + G.tension * .000006f), .2f, 40.f);
    G.asset[2] = year() < 2009 ? 1 : clampv(G.asset[2] * (1 + .0002f + (rnd() - .5f) * .062f), .02f, 400.f);
  }
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    auto& e = G.eco[n];
    if (!c.alive) continue;
    bool war = inWar(n);
    e.imports = e.exports = e.subCost = e.stateGain = 0;
    float duty = 0, cpi = 0, cw = 0, soldK, extra = 0;
    for (int g = 0; g < GOODN; g++) {
      if (!on(g)) continue;
      float fillIn = GOOD[g].trade ? std::min(1.f, offer[g] / std::max(1e-6f, bid[g])) : 0;
      soldK = GOOD[g].trade ? std::min(1.f, bid[g] / std::max(1e-6f, offer[g])) : 0;
      e.imp[g] = want[n][g] * fillIn;
      e.exp[g] = spare[n][g] * soldK;
      float have = e.out[g] + e.imp[g] - std::min(e.exp[g], e.out[g]), gap = e.need[g] - have;
      if (gap > 0) {
        float s = g == POWER || GOOD[g].group == 4 ? 0 : std::min(gap, e.stock[g] * .12f);
        e.stock[g] -= s;
        e.met[g] += (clampv((have + s) / std::max(1e-6f, e.need[g]), 0.f, 1.f) - e.met[g]) * .3f;
      } else {
        if (GOOD[g].group < 4 && g != POWER)
          e.stock[g] = std::min(e.stock[g] - gap, e.need[g] * std::max(25.f, e.keep[g] * 1.3f));
        e.met[g] += (1 - e.met[g]) * .3f;
      }
      float tar = clampv(c.tax[2] + e.tar[g], 0.f, 3.f);
      e.imports += e.imp[g] * G.world[g], e.exports += e.exp[g] * G.world[g];
      duty += e.imp[g] * G.world[g] * tar;
      e.order[g] +=
          ((e.need[g] + e.exp[g] +
            clampv((e.need[g] * e.keep[g] - e.stock[g]) * .02f, 0.f, e.need[g] * .5f) * (GOOD[g].group < 4 && g != POWER)) -
           e.order[g]) *
          .2f;
      // prices: what it costs to make, what it costs abroad, and whether there is enough
      float cost = 0, in = 0;
      for (auto& q : IN[g])
        if (on(q.g)) cost += q.k * e.price[q.g], in += q.k;
      if (g == POWER) {
        float k = FUELUSE * e.mix[0] + 0, l = FUELUSE * e.mix[1], m = FUELUSE * e.mix[2];
        cost = k * e.price[COAL] + l * e.price[GAS] + m * e.price[FUEL], in = k + l + m;
      }
      cost += (1 - in) * e.level * (.6f + .4f * e.wage);
      float abroad = G.world[g] * e.level / std::max(.05f, 1.f) * (e.imp[g] > e.out[g] * .02f ? 1 + tar - .1f : 1);
      float t = GOOD[g].trade ? cost * .45f + abroad * .55f : cost;
      t *= 1 + 2.4f * (1 - e.met[g]);
      t *= 1 - clampv(e.sub[g], 0.f, .9f) * .6f;
      if (e.own[g] == 1) t *= .97f;
      e.price[g] += (clampv(t, .1f, 5000.f) - e.price[g]) * .05f;
      e.subCost += e.sub[g] * e.out[g];
      float gain = e.out[g] * (1 - in) * .16f * clampv(e.price[g] / std::max(.01f, cost), .3f, 3.f);
      if (e.own[g] == 1) e.stateGain += gain * .8f;
      if (e.windfall > 0 && G.world[g] > 1.15f && e.own[g] != 1) extra += e.windfall * e.out[g] * (G.world[g] - 1.15f) * .5f;
      float wt = GOOD[g].rich + GOOD[g].poor;
      cpi += e.price[g] * wt *
             (1 + (g == FOOD || g == MEDICINE || g == DRINKS       ? e.vat[0]
                   : g == CARS || g == TOURISM || g == ELECTRONICS ? e.vat[2]
                   : g == HOUSING || g == SERVICES                 ? 0
                                                                   : e.vat[1])),
          cw += wt;
      // business grows where there is money to be made
      float use = e.cap[g] > 1e-6f ? e.out[g] / e.cap[g] : .9f, m = e.price[g] / std::max(.01f, cost);
      float grow = (use - .893f) * .0022f + (m - 1) * .0010f - std::max(0.f, e.rate - c.infl - 3) * .00005f +
                   (e.conf - 60) * .000004f + e.sub[g] * .0010f - e.windfall * (G.world[g] > 1.15f) * .0008f -
                   (e.bank < 6) * .0004f + .00001f;
      if (G.soot > .05f && (g == CROPS || g == LIVESTOCK || g == FISH || g == COTTON))
        grow = std::min(grow, .0001f);  // nobody can plough their way out of a missing sun
      if (e.own[g] == 1) grow *= .5f;
      if (use < .75f && e.idx > 1.03f) grow -= .0003f;
      e.mul[g] = clampv(e.mul[g] * (1 + clampv(grow, -.0016f, .0020f)), .1f, 12.f);
    }
    e.cpi = cpi / std::max(.01f, cw) / 1.14f;
    // tax drifts upward when wages rise and the bands don't
    if (e.index == 2) e.drift = std::min(.8f, e.drift + std::max(0.f, c.infl) / 36500 * .9f);
    if (e.index == 1) e.drift = clampv(e.wage - 1, 0.f, .8f) * .5f;
    if (e.index == 0) e.drift *= .97f;
    e.tax = n == G.player ? .3f * bandRate(e, e.drift) / bandRate(plain()) + (e.capGain - .2f) * .12f : c.tax[0];
    if (n == G.player) c.tax[0] = clampv(e.tax, 0.f, .9f);
    // work and wages
    e.slow += (e.idx - e.slow) * .002f;
    float wantJ = .06f - (e.idx - e.slow) * .55f + (e.minWage - .45f) * .12f + (e.dole - .4f) * .05f +
                  (e.hours - 40) * .0012f * (year() > 1955) + (war ? -.02f : 0) - c.draft * .006f;
    e.jobless += (clampv(wantJ, .012f, .55f) - e.jobless) * .02f;
    e.wage += ((clampv(e.idx * (1 + (.06f - e.jobless) * 1.2f + (e.minWage - .45f) * .12f), .2f, 3.f)) - e.wage) * .01f;
    float day1 = gdp[n];
    e.doleCost = day1 * (e.jobless * e.dole * .30f - .06f * .4f * .30f) + day1 * (65 - e.retire) * .0022f;
    // how fast prices rise
    float jump = (e.cpi / e.level - 1), ds = debtShare(n);
    float soft = std::max(0.f, .8f - c.wage) * 3.4f;  // weaker states live with faster rising prices
    float pull = 1.6f + soft + .35f * (std::min(c.infl, 300.f) - 1.8f - soft) + clampv(jump * 26, -4.f, 60.f) +
                 (.06f - e.jobless) * 18 - (e.rate - 3 - (c.infl > 3 ? (c.infl - 3) * .6f : 0)) * .55f + (war ? 1.6f : 0) +
                 e.push + std::max(0.f, ds - 1.8f) * 4 + std::max(0.f, 40 - e.conf) * .12f;
    e.push *= .994f;
    c.infl += (clampv(pull, -4.f, 4000.f) - c.infl) * .012f;
    c.infl = clampv(c.infl, -5.f, 5000.f);
    // the general price level follows, so a lasting jump stops counting as inflation
    e.level *= 1 + clampv(c.infl, -5.f, 900.f) / 36500;
    if (e.level > 20) {
      for (int g = 0; g < GOODN; g++) e.price[g] /= 10;
      e.level /= 10, e.cpi /= 10;
    }
    e.level += (e.cpi - e.level) * .0035f;
    // the central bank
    if (n != G.player || e.freeBank)
      e.rateAim = clampv(1.2f + soft * .4f + 1.45f * (c.infl - .8f - soft * .6f) - (e.jobless - .06f) * 22, .0f, 90.f);
    if (e.peg) e.rateAim = std::max(e.rateAim, 2.5f);
    e.rate += clampv(e.rateAim - e.rate, -.16f, .10f);
    float risk = std::max(0.f, ds - .5f) * std::max(.8f, 4.5f - e.conf * .045f) + std::max(0.f, 62 - e.conf) * .11f +
                 (e.imf ? -1.5f : 0) + (e.defaults ? 1.5f : 0) + (war ? .8f : 0) + (e.shut > day ? 14 : 0);
    e.bond += (std::max(.1f, e.rate + .9f + std::max(0.f, risk)) - e.bond) * .03f;
    // trade, currency and reserves
    float tb = (e.exports - e.imports) / std::max(.001f, day1);
    e.bal += (tb - e.bal) * .03f;
    float aim = clampv((1 + e.bal * 1.1f + clampv((e.rate - c.infl - 1.2f) * .018f, -.25f, .15f) + (e.conf - 65) * .006f) /
                           std::max(.05f, e.level),
                       .0005f, 3.f);
    if (e.peg) {
      float press_ = c.fx - aim;
      e.reserves -= press_ * day1 * .10f;
      if (e.reserves <= 0) {
        e.peg = 0, e.reserves = 0;
        c.fx = c.fx * .7f + aim * .1f;
        e.push += 6, e.conf = std::max(0.f, e.conf - 14);
        if (n == G.player) say("The peg has broken. The reserves are gone and the currency is falling", 2, W.node[c.cap], {n});
      }
    } else {
      c.fx += (aim - c.fx) * (e.controls ? .004f : .015f);
      e.reserves = std::max(0.f, e.reserves + day1 * e.bal * .06f);
    }
    // banks
    float hurt = std::max(0.f, e.jobless - .09f) * .10f + std::max(0.f, e.rate - c.infl - 5) * .003f + (e.idx < .8f ? .006f : 0) +
                 (e.crisis > day ? .01f : 0);
    e.bank = clampv(e.bank + (11.5f - e.bank) * .0011f - hurt, 0.f, 25.f);
    if (e.bank < 4 && e.crisis < day && c.kind == STATE) {
      e.crisis = day + 240;
      e.conf = std::max(0.f, e.conf - 16);
      e.shares *= .7f;
      if (n == G.player || day1 > all * .02f)
        say("Banks in " + c.name + " are failing. Queues outside every branch", 2, W.node[c.cap], {n});
      press(P_BUST, n, -1, c.cap, 1);
    }
    if (!e.closed)
      e.shares = clampv(e.shares * (1 + (rnd() - .5f) * .012f +
                                    (e.idx * (.55f + .0075f * e.conf) * (1 - (e.rate - 4) * .015f) - e.shares) * .008f),
                        .02f, 30.f);
    float cAim = 62 + 19 * std::min(1.f, c.wage * 1.15f) - std::max(0.f, c.infl - 4) * .9f - std::max(0.f, ds - .8f) * 12 -
                 std::max(0.f, e.jobless - .08f) * 120 - (e.shut > day ? 34 : 0) - (war ? 6 : 0) - (100 - c.stab) * .14f -
                 (e.controls ? 7 : 0) - (e.closed ? 9 : 0) + (e.imf ? 9 : 0) + (e.freeBank ? 4 : 0) - e.windfall * 8 -
                 (e.crisis > day ? 8 : 0);
    e.conf += (clampv(cAim, 3.f, 98.f) - e.conf) * .012f;
    // the state's share of all this, read by economy()
    e.stateGain += extra;
    float vat = .2f * day1 * ((e.vat[0] / .05f) * .12f + (e.vat[1] / .2f) * .68f + (e.vat[2] / .25f) * .2f - 1) * .9f;
    c.parts[6] = vat + e.stateGain - e.subCost - e.doleCost;
    e.fund[0] = std::max(0.f, e.fund[0]);
    (void)duty;
    if (e.imf > 0) {  // money in slices, as long as they behave
      e.imf--;
      bool good = c.spend[0] + c.spend[1] + c.spend[2] + c.spend[3] < 2.05f && !e.push;
      e.imfNext--;
      if (e.imfNext <= 0) {
        e.imfNext = 60;
        good = c.spend[0] + c.spend[1] + c.spend[2] + c.spend[3] < 2.05f && e.push < 1.5f;
        if (good && e.imfLeft > 0) {
          float s = std::min(e.imfLeft, day1 * 9);
          c.money += s, c.debt += s, e.imfLeft -= s;
          if (n == G.player) say("The IMF has paid the next slice, " + money(s), 1, W.node[c.cap], {n});
        } else if (e.imfLeft > 0) {
          if (n == G.player) say("The IMF is holding back its money. Public spending is still too high", 2, W.node[c.cap], {n});
          e.conf = std::max(0.f, e.conf - 5);
        }
      }
    }
  }
  if (G.player >= 0 && G.nat[G.player].alive) {
    auto& e = G.eco[G.player];
    for (int g = 0; g < GOODN; g++) {
      priceLog[g].push_back(e.price[g] / std::max(.05f, e.level));
      worldLog[g].push_back(G.world[g]);
      if (priceLog[g].size() > 365) priceLog[g].erase(priceLog[g].begin()), worldLog[g].erase(worldLog[g].begin());
    }
    static int dark = -99;
    if (dark > day) dark = -99;
    if (e.met[POWER] < .88f && day - dark > 60) {
      dark = day;
      say("Blackouts. There isn't enough electricity for everyone, and factories are standing still", 2,
          W.node[G.nat[G.player].cap], {G.player});
    }
  }
}

/* ---------- what a government can do about it ---------- */
float investCost(int n, int g) {
  auto& e = G.eco[n];
  return std::max(.4f, std::max(e.need[g] * .12f, ecoDay(n) * .004f)) * 26 * (GOOD[g].group == 3 ? 1.35f : 1);
}
int investDays(int g) { return GOOD[g].group == 3 ? 240 : GOOD[g].group == 1 ? 200 : GOOD[g].group == 0 ? 170 : 130; }
float plantCost(int n, int p) {
  static const float k[PLANTN] = {30, 22, 20, 62, 44, 34, 28};
  return std::max(.3f, G.eco[n].need[POWER] * .08f) * k[p];
}
int plantDays(int p) {
  static const int d[PLANTN] = {300, 180, 150, 720, 540, 160, 110};
  return d[p];
}
string invest(int n, int g) {
  if (!on(g)) return "Nobody knows how to make that yet";
  int k = 0;
  for (auto& j : G.jobs) k += j.nat == n;
  if (k >= 12) return "Twelve projects at once is all your builders can handle";
  float add = std::max(G.eco[n].need[g] * .12f, ecoDay(n) * .004f);
  if (!pays(n, investCost(n, g))) return "Not enough money";
  int d = G.instant && n == G.player ? 1 : investDays(g);
  G.jobs.push_back({n, 0, (uint8_t)g, add, d, d});
  return "";
}
string buildPlant(int n, int p) {
  if (!plantOK(p)) return "Not invented yet";
  int k = 0;
  for (auto& j : G.jobs) k += j.nat == n;
  if (k >= 12) return "Twelve projects at once is all your builders can handle";
  float add = std::max(.01f, G.eco[n].need[POWER] * .08f);
  if (!pays(n, plantCost(n, p))) return "Not enough money";
  int d = G.instant && n == G.player ? 1 : plantDays(p);
  G.jobs.push_back({n, 1, (uint8_t)p, add, d, d});
  return "";
}
float ownerCost(int n, int g, int own) {  // negative means money comes in
  auto& e = G.eco[n];
  float worth = e.out[g] * 70 * clampv(e.shares, .2f, 3.f);
  if (own == 1 && e.own[g] != 1) return worth;
  if (own != 1 && e.own[g] == 1) return -worth * .75f;
  return own == 2 ? worth * .15f : 0;
}
string setOwner(int n, int g, int own) {
  auto& e = G.eco[n];
  if (e.own[g] == own) return "";
  float c = ownerCost(n, g, own);
  if (c > 0 && !pays(n, c)) return "Buying them out costs " + money(c);
  if (c < 0) G.nat[n].money -= c;
  auto& h = G.nat[n].happy;
  if (own == 1)
    h[BUSINESS] = std::max(0.f, h[BUSINESS] - .05f), h[WORKERS] = std::min(1.f, h[WORKERS] + .02f),
    e.conf = std::max(0.f, e.conf - 2);
  if (own == 0) h[BUSINESS] = std::min(1.f, h[BUSINESS] + .04f), h[WORKERS] = std::max(0.f, h[WORKERS] - .03f);
  if (own == 2) h[WORKERS] = std::min(1.f, h[WORKERS] + .04f), h[BUSINESS] = std::max(0.f, h[BUSINESS] - .03f);
  e.own[g] = (uint8_t)own;
  return "";
}
string borrow(int n, double a) {
  auto& e = G.eco[n];
  if (e.shut > G.day()) return "Nobody will lend to you for another " + std::to_string(e.shut - G.day()) + " days";
  if (!strcmp(rating(n), "CCC") && !e.imf) return "Lenders have stopped answering the phone. Try the IMF";
  G.nat[n].debt += a;
  G.nat[n].money += a;
  e.conf = std::max(0.f, e.conf - float(a / yearOf(n)) * 40);
  return "";
}
string printMoney(int n, double a) {
  auto& e = G.eco[n];
  if (e.freeBank) return "The central bank refuses. Take away its independence first";
  if (e.imf) return "The IMF forbids it";
  float k = float(a / yearOf(n));
  G.nat[n].money += a * .92;
  e.cbDebt += float(a);
  e.push += k * 210;
  e.conf = std::max(0.f, e.conf - k * 160);
  G.nat[n].fx *= 1 - std::min(.4f, k * 1.4f);
  return "";
}
string repayBank(int n, double a) {
  auto& e = G.eco[n];
  a = std::min<double>(a, e.cbDebt);
  if (a <= 0) return "You owe the central bank nothing";
  if (!pays(n, a)) return "Not enough money";
  e.cbDebt -= float(a);
  float k = float(a / yearOf(n));
  e.push = std::max(-3.f, e.push - k * 90);
  e.conf = std::min(98.f, e.conf + k * 50);
  return "";
}
string stopPaying(int n) {
  auto& c = G.nat[n];
  auto& e = G.eco[n];
  if (c.debt < 1) return "There is no debt to walk away from";
  float ds = debtShare(n);
  c.debt *= .45;
  e.shut = G.day() + 720;
  e.defaults++;
  e.imf = 0;
  e.conf *= .4f;
  e.bank = std::max(0.f, e.bank - 3.5f - ds * 6);
  e.push += 4;
  e.shares *= .75f;
  c.fx *= .75f;
  c.happy[BUSINESS] = std::max(0.f, c.happy[BUSINESS] - .15f);
  if (n == G.player || c.gdp > 80 || ds > 1) {
    say(c.name + " has stopped paying its debts", 2, W.node[c.cap], {n});
    press(P_BUST, n, -1, c.cap, 2);
  }
  return "";
}
string callImf(int n) {
  auto& e = G.eco[n];
  if (year() < 1945) return "There is no IMF yet";
  if (e.imf) return "They are already here";
  if (e.conf > 48 && debtShare(n) < 1.4f && G.nat[n].infl < 15) return "You aren't in enough trouble for them";
  e.imf = 540;
  e.imfNext = 1;
  e.imfLeft = ecoDay(n) * 60;
  e.shut = std::min(e.shut, G.day() + 120);
  if (n == G.player)
    say("The IMF has agreed a loan. It pays in slices while public spending stays under half", 5, W.node[G.nat[n].cap], {n});
  return "";
}
string rescueBanks(int n, int how) {
  auto& e = G.eco[n];
  float d = ecoDay(n);
  if (how == 0) {  // new capital
    if (!pays(n, d * 7)) return "That costs " + money(d * 7);
    e.bank = std::min(25.f, e.bank + 4);
    e.crisis = std::min(e.crisis, G.day() + 20);
  } else if (how == 1) {  // cheap loans from the central bank
    if (e.freeBank && e.bank > 8) return "The central bank says it isn't needed";
    e.bank = std::min(25.f, e.bank + 1.2f);
    e.push += .8f;
    e.cbDebt += d * 2;
  } else {  // close the weak ones
    e.bank = std::min(25.f, e.bank + 2.2f);
    e.conf = std::max(0.f, e.conf - 6);
    G.nat[n].happy[MIDDLE] = std::max(0.f, G.nat[n].happy[MIDDLE] - .10f);
  }
  return "";
}
string setPeg(int n, bool on_) {
  auto& e = G.eco[n];
  if (on_ && e.reserves < ecoDay(n) * 3) return "Not enough foreign reserves to defend it";
  e.peg = on_;
  e.pegAt = G.nat[n].fx;
  return "";
}
string setFreeBank(int n, bool on_) {
  auto& e = G.eco[n];
  if ((bool)e.freeBank == on_) return "";
  e.freeBank = on_;
  e.conf = clampv(e.conf + (on_ ? 4.f : -9.f), 0.f, 98.f);
  G.nat[n].happy[BUSINESS] = clampv(G.nat[n].happy[BUSINESS] + (on_ ? .03f : -.05f), 0.f, 1.f);
  return "";
}
string tradeAsset(int n, int a, double m) {
  auto& e = G.eco[n];
  if (a == 2 && year() < 2009) return "Nobody has thought of it yet";
  float p = G.asset[a];
  if (m > 0) {
    if (!pays(n, m)) return "Not enough money";
    e.fund[a] += float(m) / p;
  } else {
    if (e.fund[a] * p < -m * .999) return "You don't have that much";
    e.fund[a] = std::max(0.f, e.fund[a] + float(m) / p);
    G.nat[n].money += -m * .99;
  }
  return "";
}

/* ---------- trouble at home, and everybody else's money ---------- */
static const char* FIRM[5][4] = {{"Greenfield Farms", "Northern Mining", "Old Harbour Fisheries", "Ridgeline Resources"},
                                 {"Union Steelworks", "Delta Chemicals", "Crown Refineries", "Ironbridge Metals"},
                                 {"Sunrise Foods", "Weaver and Sons", "Hearth Home Goods", "Lindon Mills"},
                                 {"Meridian Motors", "Apex Machines", "Falcon Aerospace", "Vector Electronics"},
                                 {"Metro Construction", "Cityline Transport", "Harbour Bank", "Blue Coast Resorts"}};
void aiMoney(int n) {  // once a week for each country
  auto& c = G.nat[n];
  auto& e = G.eco[n];
  int day = G.day();
  if (!c.alive || c.kind == MILITANT) return;
  bool me = n == G.player;
  if (me) {
    // a company in trouble
    if (rnd() < .035f && day > 20) {
      int g = -1;
      float worst = .82f;
      for (int k = 0; k < GOODN; k++)
        if (on(k) && !e.own[k] && e.cap[k] > ecoDay(n) * .004f && k != HOUSING && k != SERVICES) {
          float u = e.out[k] / e.cap[k] + rnd() * .12f;
          if (u < worst) worst = u, g = k;
        }
      if (g >= 0) {
        string nm = FIRM[GOOD[g].group][rint_(4)];
        askPlayer(
            9, n, g, nm + " is going under",
            nm + " is one of the biggest names in " + string(GOOD[g].name) +
                ", with thousands of workers. It has run out of money. What do we do?",
            {"Lend it money (" + money(e.out[g] * 9) + ")", "The state buys it (" + money(e.out[g] * 14) + ")", "Let it fail"});
      }
    }
    // a strike
    float anger = .42f - c.happy[WORKERS] + std::max(0.f, c.infl - 6) * .01f + (e.hours - 42) * .008f;
    if (day > 30 && e.strikeTill < day && rnd() < clampv(anger * .25f, 0.f, .12f)) {
      static const int s[] = {COAL, STEEL, HAULAGE, CARS, POWER, SERVICES, CRUDE, BUILDING, CLOTHING};
      int g = s[rint_(9)];
      if (on(g) && e.out[g] > ecoDay(n) * .002f) {
        e.strike = (uint8_t)g, e.strikeTill = day + 40;
        askPlayer(
            10, n, g, "A strike: " + string(GOOD[g].name),
            "The workers have walked out and want higher pay and shorter days. Almost nothing is being made until this ends.",
            {"Give them the raise", "Meet them halfway", "Wait it out", "Send in the police"});
      }
    }
    return;
  }
  for (int g = 0; g < GOODN; g++)  // countries talk tariffs back down, or up
    e.tar[g] *= .97f;
  if (c.kind == STATE && c.money > ecoDay(n) * 22 && rnd() < .30f) {
    int g = -1;
    float w = .985f;
    for (int k = 0; k < GOODN; k++)
      if (on(k) && k != POWER && e.met[k] * (GOOD[k].trade ? 1.f : .99f) < w) w = e.met[k], g = k;
    if (on(POWER) && e.met[POWER] < .98f)
      buildPlant(n, year() > 2000 ? (rnd() < .4f ? PW_SOLAR : rnd() < .5f ? PW_WIND : PW_GAS) : year() > 1955 ? PW_GAS : PW_COAL);
    else if (g >= 0)
      invest(n, g);
  }
  if (e.bank < 6 && c.money > ecoDay(n) * 10) rescueBanks(n, 0);
  float ds = debtShare(n);
  if (e.shut < day && ds > .9f && c.lastNet < 0 && e.conf < 50) {
    if (!e.imf && callImf(n).empty()) {
      if (c.gdp > 60) say(c.name + " has gone to the IMF for help", 5, W.node[c.cap], {n});
    } else if (ds > 1.5f && e.conf < 36 && rnd() < .08f)
      stopPaying(n);
  }
  if (e.imf || ds > 1.5f) c.spend[0] = std::max(.3f, c.spend[0] - .01f), c.spend[3] = std::max(.35f, c.spend[3] - .01f);
}
void ecoAnswer(int n, int kind, int g, int opt) {
  auto& c = G.nat[n];
  auto& e = G.eco[n];
  g = clampv(g, 0, GOODN - 1);
  if (kind == 9) {
    float k = e.out[g];
    if (opt == 0) {
      if (!pays(n, k * 9)) c.debt += k * 9;
      if (rnd() < .3f) e.mul[g] *= .97f, say("The bailout didn't work. The company closed anyway", 2, W.node[c.cap], {n});
    } else if (opt == 1) {
      if (!pays(n, k * 14)) c.debt += k * 14;
      c.happy[WORKERS] = std::min(1.f, c.happy[WORKERS] + .02f);
      e.add[g] += k * .03f;
    } else {
      e.mul[g] *= .92f;
      e.conf = std::max(0.f, e.conf - 2);
      c.happy[WORKERS] = std::max(0.f, c.happy[WORKERS] - .03f);
    }
    return;
  }
  int day = G.day();
  if (opt == 0)
    e.strikeTill = day, e.wage *= 1.02f, e.push += .7f, c.happy[WORKERS] = std::min(1.f, c.happy[WORKERS] + .07f),
    c.happy[BUSINESS] = std::max(0.f, c.happy[BUSINESS] - .04f);
  else if (opt == 1) {
    if (rnd() < .6f)
      e.strikeTill = day + 3, e.push += .3f, say("Both sides have signed. Work starts again this week", 1, W.node[c.cap], {n});
    else
      e.strikeTill = day + 25, say("The union turned the offer down", 2, W.node[c.cap], {n});
  } else if (opt == 2)
    e.strikeTill = day + 20 + rint_(40), c.happy[WORKERS] = std::max(0.f, c.happy[WORKERS] - .03f);
  else {
    bool ok = c.happy[MILITARY] > .35f;
    e.strikeTill = day + (ok ? 4 : 50);
    c.stab = std::max(0.f, c.stab - (ok ? 6 : 11));
    c.happy[WORKERS] = std::max(0.f, c.happy[WORKERS] - .16f);
    say(ok ? "Police broke up the pickets. Work has started, but nobody will forget it"
           : "The police refused to move against the strikers",
        2, W.node[c.cap], {n});
  }
}
