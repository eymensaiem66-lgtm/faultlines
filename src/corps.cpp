// Companies: factories in real towns, sales on the world market, big projects, governments to lean on. Every company is invented.
#include "game.h"
const FieldDef FIELD[FIELDN] = {
    {"tech",
     "Technology",
     "Software, chips and gadgets. Good people matter more than cheap ones.",
     "Campus",
     {SOFTWARE, ELECTRONICS},
     .40f,
     {"A phone people queue for", "Office software for everyone", "A thinking machine", "A chip twice as fast"},
     {.40f, .72f, .92f}},
    {"arms",
     "Arms",
     "Sells to armies. Wars are good for business, and governments give big orders.",
     "Arms plant",
     {WEAPONS, MACHINERY},
     .34f,
     {"A cheaper attack drone", "Armour that lives longer", "Air defence in a truck", "A quiet fighter"},
     {.84f, .40f, .34f}},
    {"medicine",
     "Medicine",
     "Slow, costly research, then years of good money.",
     "Laboratory",
     {MEDICINE, CHEMICALS},
     .42f,
     {"A better painkiller", "A pill for blood pressure", "A vaccine platform", "A cancer drug"},
     {.52f, .82f, .70f}},
    {"energy",
     "Energy",
     "Fuel and power. Lives and dies with the oil price.",
     "Plant",
     {FUEL, POWER},
     .30f,
     {"Deeper wells", "Giant batteries", "A small reactor", "Fuel from air"},
     {.95f, .74f, .30f}},
    {"mining",
     "Mining",
     "Metals from the ground. Go where the ground is good, even if the country isn't.",
     "Mine",
     {METALS, ORE},
     .32f,
     {"Trucks without drivers", "Cleaner smelting", "Rare earths at home", "Mining the sea floor"},
     {.66f, .54f, .42f}},
    {"food",
     "Food and drink",
     "Steady money in good times and bad.",
     "Factory",
     {FOOD, DRINKS},
     .24f,
     {"A drink everyone knows", "Meals that keep for years", "Meat without animals", "Crops that need no rain"},
     {.58f, .78f, .36f}},
    {"cars",
     "Cars and machines",
     "Big factories, thin margins, famous names.",
     "Car plant",
     {CARS, MACHINERY},
     .24f,
     {"A small electric car", "Lorries that drive themselves", "Robots for every factory", "A plane for short hops"},
     {.56f, .62f, .74f}},
    {"building",
     "Construction",
     "Homes, roads and ports. Wars leave plenty to rebuild.",
     "Depot",
     {BUILDING, CEMENT},
     .26f,
     {"Houses in a week", "Concrete that heals", "A tunnel nobody believed in", "A tower a mile high"},
     {.80f, .66f, .46f}},
    {"media",
     "Media",
     "Small profits, and politicians always pick up the phone.",
     "Studio",
     {SERVICES, SOFTWARE},
     .30f,
     {"A show the world watches", "A news app", "A social network", "A streaming giant"},
     {.84f, .48f, .74f}},
    {"soldiers",
     "Private military",
     "Rent out brigades to whoever pays. Your own men die in other people's wars.",
     "Camp",
     {WEAPONS, HAULAGE},
     .30f,
     {"Better training", "Drones for every company", "An air wing", "A private navy"},
     {.62f, .62f, .44f}}};
static const float UNIT = .012f;  // what one site can sell in a day, in billions
static bool live(int n) { return n >= 0 && n < (int)G.nat.size() && G.nat[n].alive; }
Corp* myCorp() { return G.role.kind == 2 && G.role.id >= 0 && G.role.id < (int)G.corps.size() ? &G.corps[G.role.id] : nullptr; }
static float payLevel(int n) { return clampv(.35f + .65f * G.nat[n].gdp / std::max(.05f, G.nat[n].pop) / 50, .35f, 1.25f); }
static float suits(int f, int t) {  // how well a town fits the trade
  auto& w = W.town[t];
  int n = hold(t);
  float rich = payLevel(n), v = 1;
  if (f == F_TECH || f == F_MEDS || f == F_MEDIA) v = .55f + rich * .5f;
  if (f == F_MINING) v = .75f + std::min(.7f, w.steel * .08f);
  if (f == F_ENERGY) v = .75f + std::min(.7f, w.oil * .06f);
  return v * (.65f + G.nat[n].stab / 200) * (G.ts[t].unrest > .5f ? .8f : 1);
}
float marketOf(int f) {
  float s = 0;
  for (int n = 0; n < (int)G.nat.size(); n++)
    if (G.nat[n].alive)
      for (int g : FIELD[f].good) s += std::max(0.f, G.eco[n].need[g]);
  return s * (f == F_MEDIA ? .12f : .3f) * G.boom;
}
float siteCap(const Corp& c) {
  float s = 0;
  for (auto& p : c.site) s += p.size * p.hp * suits(c.field, p.town);
  return s * UNIT;
}
static float workCost(const Corp& c) {
  float s = 0, w = 0;
  for (auto& p : c.site) s += payLevel(hold(p.town)) * p.size, w += p.size;
  return w > 0 ? s / w : 1;
}
float siteCost(const Corp& c, int t) {
  float have = 0;
  for (auto& p : c.site)
    if (p.town == t) have = p.size;
  static const float k[FIELDN] = {1.3f, 1.5f, 1.5f, 1.8f, 1.4f, 1, 1.5f, .9f, 1, 1.1f};
  return k[c.field] * (.55f + .5f * payLevel(hold(t))) * (1 + have * .06f) * 1.2f;
}
static float worth(const Corp& c) {
  float s = 0;
  for (auto& p : c.site) s += p.size * p.hp;
  return std::max(.2f,
                  float(c.cash - c.debt) + s * 1.3f + 9 * std::max(-s * .05f, c.year * 365) + c.royal * 365 * 5 + c.men * .5f);
}
static int bigTown(int n, int skip = 0) {
  vector<std::pair<float, int>> l;
  for (int t = 0; t < W.NT; t++)
    if (hold(t) == n) l.push_back({W.town[t].pop, t});
  std::sort(l.rbegin(), l.rend());
  return l.empty() ? G.nat[n].cap : l[std::min(skip, (int)l.size() - 1)].second;
}
static const char* NAMES[FIELDN][6] = {
    {"Lumenar", "Quillstack", "Oruvia", "Bitharbour", "Tessaline", "Nodeworks"},
    {"Halvorsen Arms", "Ironvale Defence", "Castrum Systems", "Dzhanov Works", "Seolhan Heavy", "Marrow and Pike"},
    {"Veridane", "Solmira Labs", "Kestria Health", "Apotheon", "Nairomed", "Brightwell"},
    {"Northmere Energy", "Petravia", "Khalij Power", "Voltrane", "Sibarco", "Pampas Fuel"},
    {"Deepseam", "Oroverde", "Katangor", "Blackreef Mining", "Uralis Metals", "Copperline"},
    {"Harvest Table", "Molinara", "Goldenleaf", "Sunbowl", "Farrow's", "Zesti"},
    {"Strada Motors", "Kitamori", "Vulkan Auto", "Hanrim Motor", "Prairie Truck", "Elettra"},
    {"Stonegate", "Al-Bunyan", "Greatspan", "Domovik", "Concreta", "Liangyuan"},
    {"Beacon Media", "Novavision", "Lantern Group", "Channel Nine Hundred", "Telaluna", "Papyrus"},
    {"Greyhound Group", "Aegir Security", "Longwatch", "Sable Company", "Outrider", "Redoubt"}};
static const char* HOMES[FIELDN][6] = {{"USA", "USA", "KOR", "CHN", "DEU", "IND"}, {"USA", "GBR", "FRA", "RUS", "KOR", "ISR"},
                                       {"CHE", "USA", "GBR", "DEU", "IND", "IRL"}, {"NOR", "USA", "SAU", "FRA", "RUS", "BRA"},
                                       {"AUS", "BRA", "ZAF", "CAN", "RUS", "CHL"}, {"USA", "ITA", "CHN", "MEX", "GBR", "TUR"},
                                       {"ITA", "JPN", "DEU", "KOR", "USA", "FRA"}, {"SWE", "ARE", "USA", "RUS", "ESP", "CHN"},
                                       {"USA", "FRA", "GBR", "JPN", "MEX", "EGY"}, {"USA", "GBR", "ZAF", "RUS", "ARE", "FRA"}};
static Corp rival(int f, int k, float size) {
  Corp c;
  c.name = NAMES[f][k % 6];
  c.field = (uint8_t)f;
  int n = typeIdx(HOMES[f][k % 6]);
  if (!live(n)) n = 0;
  for (int i = 0; !live(n) && i < (int)G.nat.size(); i++) n = i;
  c.nat = n;
  c.hq = bigTown(n, k % 2);
  uint32_t h = f * 977 + k * 131 + 7;
  for (int q = 0; q < 3; q++)
    c.col[q] = clampv(FIELD[f].col[q] + ((h * (q + 3) * 2654435761u >> 24) / 255.f - .5f) * .5f, .1f, .95f);
  c.quality = 34 + rnd() * 26, c.brand = 20 + rnd() * 40;
  c.cash = size * .4f, c.stake = 0;
  for (int i = 0; i < 4; i++) {
    int t = i ? bigTown(rnd() < .55f ? n : rint_((int)G.nat.size()), rint_(6)) : c.hq;
    if (!live(hold(t))) t = c.hq;
    bool hit = false;
    for (auto& p : c.site)
      if (p.town == t) p.size += size * .25f, hit = true;
    if (!hit) c.site.push_back({t, size * .25f, 1});
  }
  if (f == F_SOLDIERS) c.men = 4 + rint_(8);
  c.value = worth(c);
  return c;
}
void startCorps() {
  G.corps.clear();
  G.offers.clear();
  if (year() < 1950) return;
  for (int f = 0; f < FIELDN; f++) {
    float M = marketOf(f);
    for (int k = 0; k < 6; k++) G.corps.push_back(rival(f, k, clampv(M * (.05f + rnd() * .07f) / UNIT, 3.f, 90.f)));
  }
}
int foundCorp(const string& name, uint8_t f, int t, const float* col, double cash) {
  if (name.empty() || t < 0 || f >= FIELDN || G.corps.size() > 380) return -1;
  Corp c;
  c.name = name.substr(0, 40);
  c.field = f;
  c.mine = true;
  c.nat = hold(t), c.hq = t;
  std::copy(col, col + 3, c.col);
  c.cash = cash;
  c.site.push_back({t, 1, 1});
  c.quality = 28, c.brand = 6;
  if (f == F_SOLDIERS) c.men = 3;
  c.pull[c.nat] = .1f;
  c.value = worth(c);
  G.corps.push_back(c);
  return (int)G.corps.size() - 1;
}
void beCorp(int id) {
  if (id < 0 || id >= (int)G.corps.size()) return;
  G.role = Role();
  G.role.kind = 2, G.role.id = id;
  for (auto& c : G.corps) c.mine = false;
  auto& c = G.corps[id];
  c.mine = true;
  if (c.stake <= 0) c.stake = .55f;
  playAs(-1);
}

/* ---------- orders ---------- */
#define ME                                          \
  auto* c = myCorp();                               \
  if (!c || !c->alive) return "You run no company"; \
  bool fr = G.freeAll;                              \
  (void)fr
string corpBuild(int t) {
  ME;
  if (t < 0 || t >= W.NT) return "Pick a town on the map";
  int n = hold(t);
  float k = siteCost(*c, t);
  if (atWar(n, c->nat) || G.nat[n].sanction[c->nat] || G.nat[c->nat].sanction[n])
    return G.nat[n].name + " is closed to companies from " + G.nat[c->nat].name;
  if (G.nat[n].kind == MILITANT) return "Nobody can sign the papers there";
  if (c->cash < k && !fr) return "You can't afford it";
  if (!fr) c->cash -= k;
  c->pull[n] = std::min(1.f, c->pull[n] + .01f);
  for (auto& p : c->site)
    if (p.town == t) {
      p.size += 1, p.hp = (p.hp * (p.size - 1) + 1) / p.size;
      return "";
    }
  c->site.push_back({t, 1, 1});
  return "";
}
string corpSell(int i) {
  ME;
  if (i < 0 || i >= (int)c->site.size()) return "Not possible";
  if (c->site.size() < 2) return "It's all you have";
  c->cash += c->site[i].size * c->site[i].hp * .8f;
  c->site.erase(c->site.begin() + i);
  return "";
}
float ideaCost(const Corp& c, int k) { return (1.2f + 2.2f * k) * (1 + c.done * .25f); }
float ideaOdds(const Corp& c, int k) {
  if (c.mine && boxed(BX_LUCK)) return 1;
  return clampv(.72f - .13f * k + (c.quality - 40) * .004f + c.lab * 1.6f, .1f, .95f);
}
string corpIdea(int k) {
  ME;
  if (c->idea >= 0) return "Your people are busy with another project";
  if (c->cash < ideaCost(*c, k) && !fr) return "You can't afford it";
  if (!fr) c->cash -= ideaCost(*c, k);
  c->idea = k;
  c->ideaLeft = c->ideaAll = int((110 + 90 * k) * clampv(1.25f - c->lab * 4, .5f, 1.25f));
  return "";
}
static float govSize(int n) { return clampv(yearOf(n) * .0004f, .05f, 4.f); }
string corpLobby(int n, int what) {
  ME;
  if (!live(n)) return "Not possible";
  auto& N = G.nat[n];
  float& p = c->pull[n];
  auto need = [&](float v) { return p < v && !fr; };
  if (what == 0) {  // dinners and donations
    float k = govSize(n);
    if (c->cash < k && !fr) return "You can't afford it";
    if (!fr) c->cash -= k;
    p = std::min(1.f, p + (.06f + G.crime[n].corrupt * .12f) * (1.1f - p) * (c->field == F_MEDIA ? 1.8f : 1));
    c->heat += G.crime[n].corrupt < .25f ? 3 : 1;
    return "";
  }
  if (what == 1) {
    if (need(.4f)) return "They won't do that for a stranger. Get closer to them first";
    if (N.tax[1] < .06f) return "There is hardly any tax left to cut";
    N.tax[1] = std::max(.05f, N.tax[1] - .03f), p -= .12f;
    N.happy[BUSINESS] = std::min(1.f, N.happy[BUSINESS] + .04f), N.happy[WORKERS] = std::max(0.f, N.happy[WORKERS] - .03f);
    say(N.name + " has cut business tax", 1, W.node[N.cap], {n, c->nat});
    return "";
  }
  if (what == 2) {
    if (need(.3f)) return "They won't do that for a stranger. Get closer to them first";
    float v = (float)std::min(N.money * .03, double(siteCap(*c)) * 60 + .4);
    if (v < .02f) return "The treasury is empty";
    N.money -= v, c->cash += v, p -= .10f, c->heat += 4;
    return "";
  }
  if (what == 3) {
    if (need(.6f)) return "They won't do that for a stranger. Get closer to them first";
    if (N.pol[2] == 2) return "The unions are weak there already";
    N.pol[2]++, p -= .18f;
    say(N.name + " has loosened its work rules", 5, W.node[N.cap], {n, c->nat});
    return "";
  }
  if (what == 4) {  // pay the other side
    auto& r = G.realm[n];
    float k = govSize(n) * 2;
    int b = -1;
    for (int i = 0; i < (int)r.p.size(); i++)
      if (!r.p[i].gov && (b < 0 || r.p[i].votes > r.p[b].votes)) b = i;
    if (b < 0) return "There is no other side";
    if (c->cash < k && !fr) return "You can't afford it";
    if (!fr) c->cash -= k;
    r.p[b].cash += k * 1000, r.p[b].votes = std::min(.8f, r.p[b].votes * 1.12f), r.p[b].base = r.p[b].votes;
    r.street += 4;
    c->heat += 6;
    if (rnd() < .2f)
      p = std::max(0.f, p - .3f),
      say("The government of " + N.name + " knows who is paying its opponents", 2, W.node[c->hq], {n, c->nat});
    return "";
  }
  return "Not possible";
}
string corpShares(int what) {
  ME;
  if (!what) {
    if (c->stake < .15f) return "You have hardly any left to sell";
    c->stake -= .1f, c->cash += c->value * .1f;
    return "";
  }
  float k = c->value * .11f;
  if (c->stake > .99f) return "It's all yours already";
  if (c->cash < k) return "You can't afford it";
  c->cash -= k, c->stake = std::min(1.f, c->stake + .1f);
  return "";
}
string corpBuy(int i) {
  ME;
  if (i < 0 || i >= (int)G.corps.size() || i == G.role.id || !G.corps[i].alive) return "Not possible";
  float k = G.corps[i].value * 1.35f;
  if (c->cash < k && !fr) return "You need " + std::to_string((int)std::ceil(k)) + " billion";
  if (!fr) c->cash -= k;
  return boxMerge(G.role.id, i);
}
static void callHome(Corp& c) {  // its soldiers leave wherever they are
  for (auto& d : c.deal)
    for (int u : d.units)
      if (auto* x = unitById(u)) x->dead = true, c.men += 1;
  c.deal.clear();
}
string boxMerge(int by, int i) {
  int N = (int)G.corps.size();
  if (by < 0 || i < 0 || by >= N || i >= N || by == i || !G.corps[i].alive || !G.corps[by].alive) return "Pick two companies";
  if (G.corps[i].mine) return "That's you";
  auto* c = &G.corps[by];
  auto& o = G.corps[i];
  callHome(o);
  c->cash += o.cash, c->debt += o.debt;
  float a = siteCap(*c), b = siteCap(o), s = std::max(1e-5f, a + b);
  bool same = o.field == c->field;
  if (same)
    c->quality = std::max(c->quality, (c->quality * a + o.quality * b) / s),
    c->brand = std::max(c->brand, (c->brand * a + o.brand * b) / s);
  for (auto& p : o.site) {
    bool hit = false;
    for (auto& q : c->site)
      if (q.town == p.town) q.size += p.size * (same ? 1 : .6f), hit = true;
    if (!hit) c->site.push_back({p.town, p.size * (same ? 1 : .6f), p.hp});
  }
  c->royal += o.royal, c->men += o.men;
  o.alive = false;
  o.site.clear();
  say(c->name + " has bought " + o.name, 1, W.node[o.hq], {c->nat, o.nat});
  return "";
}
string corpLoan(double v) {
  ME;
  if (v > 0) {
    if (c->debt + v > c->value * .7 + 1) return "No bank will lend you that much";
    c->debt += v, c->cash += v;
    return "";
  }
  v = std::min({-v, c->debt, std::max(0., c->cash)});
  if (v <= 0) return "Nothing to pay back";
  c->debt -= v, c->cash -= v;
  return "";
}
static void sendMen(Corp& c, Contract& d) {
  c.men = std::max(0.f, c.men - d.qty);
  int t = G.nat[d.nat].cap;
  if (hold(t) != d.nat) t = bigTown(d.nat);
  Template tp{"Hired Brigade", {MOTOR, INF, INF, RECON}};
  for (int k = 0; k < (int)d.qty; k++) {
    auto& u = addUnit(d.nat, tp, t);
    u.name = c.name + ", " + std::to_string(++c.done) + ". company";
    u.org = .9f;
    u.mode = d.nat == G.player ? DEFEND : ATTACK;
    d.units.push_back(u.id);
  }
  G.nat[d.nat].stock[RIFLE] += 900 * d.qty;
  c.pull[d.nat] = std::min(1.f, c.pull[d.nat] + .08f);
}
string takeOffer(int i) {
  ME;
  if (i < 0 || i >= (int)G.offers.size()) return "Too late, it's gone";
  Contract d = G.offers[i];
  if (c->field != F_ARMS && c->field != F_SOLDIERS) return "That isn't your trade";
  if (c->deal.size() >= 6) return "You have enough promises to keep";
  if (!live(d.nat)) return "They're gone";
  if (c->field == F_SOLDIERS) {
    if (c->men < d.qty) return "You don't have enough men free";
    sendMen(*c, d);
  } else if (G.nat[d.nat].kind == MILITANT || atWar(d.nat, c->nat) || G.nat[c->nat].sanction[d.nat] ||
             opinion(c->nat, d.nat) < -45) {
    c->heat += 18;
    c->pull[c->nat] = std::max(0.f, c->pull[c->nat] - .15f);
  }
  d.till = G.day() + d.days;
  d.left = d.qty;
  c->deal.push_back(d);
  G.offers.erase(G.offers.begin() + i);
  return "";
}
string corpCoup(int n) {  // hired guns, or enough friends, and the country is yours
  ME;
  if (!live(n) || G.nat[n].kind) return "Not possible";
  auto& N = G.nat[n];
  bool guns = c->field == F_SOLDIERS && c->men >= brigades(n) * .7f + 2 && N.stab < 50,
       friends = c->pull[n] > .85f && c->value > yearOf(n) * .25f;
  if (!guns && !friends && !fr)
    return "You need far more men than their army can stop, or a small country whose government is already in your pocket";
  if (guns && !friends && !boxed(BX_LUCK) && rnd() < .35f) {
    c->men *= .4f, c->heat += 40, c->pull[n] = 0;
    say("Hired soldiers tried to take over " + N.name + " and failed", 2, W.node[N.cap], {n, c->nat});
    return "It failed. The men who came back aren't talking";
  }
  double cash = c->cash * .7;
  string name = c->name;
  c->mine = false;
  G.role = Role();
  newGov(n, -2, {}, 2);
  auto& r = G.realm[n];
  if (r.lead >= 0) r.p[r.lead].name = name + " council", r.title = "Chairman";
  N.money += cash;
  N.ideo = JUNTA;
  say(name + " now runs " + N.name, 5, W.node[N.cap], {n});
  playAs(n);
  return "";
}

/* ---------- events ---------- */
static void events_(Corp& c) {
  if (boxed(BX_NOASK) || G.asks.size() || rnd() > .014f) return;
  float v = G.role.due = (float)std::max(.05, std::min({c.value * .016, 20., c.cash * .5}));
  char b[32];
  snprintf(b, 32, "$%.1fB", v);
  int k = rint_(10), n = c.nat;
  if (k == G.role.lastAsk) return;
  int abroad = -1;
  for (auto& p : c.site)
    if (hold(p.town) != c.nat && rnd() < .5f) abroad = p.town;
  if (k == 0)
    askPlayer(40, n, 0, "Something went wrong",
              "A batch from " + W.town[c.hq].name + " is faulty and people have been hurt. A recall costs " + b +
                  ". Or you could wait and see whether anyone notices.",
              {"Recall everything", "Say nothing"});
  else if (k == 1)
    askPlayer(40, n, 1, "The workers want more",
              "People at your sites have stopped work. They want " + string(b) + " in back pay and better hours.",
              {"Pay them", "Lock the gates"});
  else if (k == 2 && abroad >= 0)
    askPlayer(
        40, hold(abroad), 2, "A quiet word",
        "An official in " + W.town[abroad].name + " says your permits have a problem. The problem would go away for " + b + ".",
        {"Pay him", "Refuse", "Go to the papers"});
  else if (k == 3)
    askPlayer(40, n, 3, "Someone left the door open", "Hackers have your plans and want " + string(b) + " by Friday.",
              {"Pay", "Call the police"});
  else if (k == 4 && c.field == F_MEDS)
    askPlayer(40, n, 4, "A new virus",
              "Hospitals in several countries are filling up. For " + string(b) +
                  " your best people could drop everything and try for a vaccine.",
              {"Go for it", "Let others try"});
  else if (k == 5)
    askPlayer(40, n, 5, "A star wants to join",
              "The best mind in the business would leave a rival for you. It costs " + string(b) + ".",
              {"Hire her", "Too expensive"});
  else if (k == 6)
    askPlayer(40, n, 6, "See you in court",
              "A rival says you copied their work. You could settle for " + string(b) + ", or fight it and maybe win.",
              {"Settle", "Fight it"});
  else if (k == 7)
    askPlayer(40, n, 7, "A minister's nephew",
              "A minister would be grateful if you found his nephew a well paid job. He has no experience in anything.",
              {"Hire the boy", "Politely refuse"});
  else if (k == 8)
    askPlayer(40, n, 8, "Smoke over the roof",
              "Fire has broken out in " + W.town[c.hq].name + ". Rebuilding properly costs " + string(b) +
                  ". Patching it up costs nothing.",
              {"Rebuild it properly", "Patch it up"});
  else if (k == 9)
    askPlayer(40, n, 9, "They want your name on it",
              "The biggest sports final of the year needs a sponsor. " + string(b) + " puts you on every shirt.",
              {"Sponsor it", "Not for us"});
  else
    return;
  G.role.lastAsk = k;
}
void corpAnswer(int kind, int from, int data, int opt) {
  auto* c = myCorp();
  if (!c) return;
  float v = G.role.due;
  if (kind == 41) {  // somebody wants to buy the whole company
    if (!opt) {
      G.over = true, c->mine = false;
      say(c->name + " has been sold", 2, W.node[c->hq], {c->nat});
    } else
      c->cash -= v * 1.5f, c->stake = std::min(1.f, c->stake + .06f);
    return;
  }
  switch (data) {
    case 0:
      if (!opt)
        c->cash -= v, c->brand = std::min(100.f, c->brand + 3);
      else if (rnd() < .6f)
        c->brand *= .55f, c->heat += 25, say("A scandal over faulty goods has hit " + c->name, 2, W.node[c->hq], {c->nat});
      break;
    case 1:
      if (!opt)
        c->cash -= v, c->wage = std::min(2.f, c->wage + .06f);
      else {
        for (auto& p : c->site) p.hp *= .8f;
        c->brand *= .93f;
      }
      break;
    case 2:
      if (!opt)
        c->cash -= v, c->pull[from] = std::min(1.f, c->pull[from] + .12f), c->heat += 5;
      else {
        if (opt == 2) c->brand += 6, c->heat *= .7f;
        for (auto& p : c->site)
          if (hold(p.town) == from) p.hp *= opt == 2 ? .6f : .78f;
        c->pull[from] *= .6f;
      }
      break;
    case 3:
      if (!opt)
        c->cash -= v;
      else if (rnd() < .5f)
        c->quality *= .92f, c->brand *= .95f;
      break;
    case 4:
      if (opt) break;
      c->cash -= v;
      if (rnd() < .35f + c->quality * .004f) {
        c->cash += v * 8, c->brand = std::min(100.f, c->brand + 25), c->royal += .004f;
        say(c->name + " has a working vaccine", 1, W.node[c->hq], {c->nat});
      } else
        say("The vaccine from " + c->name + " didn't work", 2, W.node[c->hq], {c->nat});
      break;
    case 6:
      if (!opt)
        c->cash -= v;
      else if (rnd() < .5f)
        c->brand = std::min(100.f, c->brand + 5), say(c->name + " has won in court", 1, W.node[c->hq], {c->nat});
      else
        c->cash -= v * 2.5f, c->quality *= .95f, say(c->name + " has lost in court", 2, W.node[c->hq], {c->nat});
      break;
    case 7:
      if (!opt)
        c->pull[from] = std::min(1.f, c->pull[from] + .1f), c->quality *= .985f, c->heat += 3;
      else
        c->pull[from] = std::max(0.f, c->pull[from] - .05f);
      break;
    case 8:
      if (!opt)
        c->cash -= v;
      else
        for (auto& p : c->site)
          if (p.town == c->hq) p.hp *= .55f;
      break;
    case 9:
      if (!opt) c->cash -= v, c->brand = std::min(100.f, c->brand + 7);
      break;
    default:
      if (!opt) c->cash -= v, c->quality = std::min(100.f, c->quality + 6);
  }
}

/* ---------- a day of business ---------- */
static void newOffers() {
  G.offers.erase(
      std::remove_if(G.offers.begin(), G.offers.end(), [](const Contract& d) { return !live(d.nat) || d.till < G.day(); }),
      G.offers.end());
  auto* c = myCorp();
  if (!c || (c->field != F_ARMS && c->field != F_SOLDIERS) || G.offers.size() >= 9) return;
  for (int k = 0; k < 14; k++) {
    int n = rint_((int)G.nat.size());
    if (!live(n) || hiding(n)) continue;
    auto& N = G.nat[n];
    bool w = inWar(n) || N.stab < 38;
    bool twice = false;
    for (auto& o : G.offers) twice |= o.nat == n;
    if (twice || (!w && rnd() > .12f)) continue;
    Contract d;
    d.id = G.uid++, d.nat = n, d.till = G.day() + 25;
    if (c->field == F_SOLDIERS) {
      if (!w) continue;
      d.qty = (float)(1 + rint_(4) + rint_(1 + brigades(n) / 5));
      if (rnd() < .65f) d.qty = clampv(d.qty, 1.f, std::max(1.f, std::floor(c->men)));
      d.pay = .0015f * d.qty * (1 + rnd() * .7f);
      d.days = 90 + rint_(200);
      if (N.money < d.pay * 60) continue;
    } else {
      static const int E[] = {RIFLE, SHELL, TRUCK, DRONE, AFV, TANK, GUN, AA, ROCKET, OWDRONE};
      static const float Q[] = {2500, 5000, 250, 160, 16, 8, 14, 7, 260, 60};
      int i = rint_(10);
      if (!eqOK(E[i])) continue;
      d.eq = (uint8_t)E[i];
      d.qty = std::floor(Q[i] * (.6f + rnd() * 2.6f));
      d.pay = d.qty * EQ[d.eq].money * .16f * (1.15f + rnd() * .6f);
      d.days = 60 + rint_(160);
      if (N.money < d.pay * 1.3) continue;
    }
    G.offers.push_back(d);
    if (G.offers.size() >= 9) break;
  }
}
static float deals(Corp& c, float cap) {  // orders come before the open market. Returns what's left of the day
  for (size_t i = 0; i < c.deal.size();) {
    auto& d = c.deal[i];
    bool gone = !live(d.nat);
    if (c.field == F_SOLDIERS) {
      vector<int> on;
      for (int u : d.units)
        if (unitById(u)) on.push_back(u);
      d.units = on, d.left = (float)on.size();
      if (!gone) {
        double p = std::min(std::max(0., G.nat[d.nat].money), double(d.pay) * d.left / std::max(1.f, d.qty));
        G.nat[d.nat].money -= p, c.cash += p, c.sales += (float)p;
      }
      if (gone || G.day() >= d.till || on.empty()) {
        for (int u : on)
          if (auto* x = unitById(u)) x->dead = true;
        c.men += on.size();
        c.brand = std::min(100.f, c.brand + (on.empty() ? -4 : 3));
        if (c.mine)
          say(on.empty() ? "Nobody came back from " + G.nat[d.nat].name
                         : "Your men are home from " + G.nat[d.nat].name + ", " + std::to_string(on.size()) + " of " +
                               std::to_string((int)d.qty) + " brigades",
              on.empty() ? 2 : 1, W.node[c.hq], {c.nat});
        c.deal.erase(c.deal.begin() + i);
        continue;
      }
    } else {
      float each = d.pay / std::max(1.f, d.qty), n = std::min(d.left, cap * .85f / std::max(1e-7f, each));
      if (!gone && n > 0) {
        double pay = n * each;
        if (G.nat[d.nat].money < pay)
          n = 0;
        else {
          G.nat[d.nat].money -= pay, c.cash += pay * (1 - .62f * workCost(c)), c.sales += (float)pay;
          G.nat[d.nat].stock[d.eq] += n;
          d.left -= n, cap -= (float)pay;
        }
      }
      if (gone || d.left < .5f || G.day() >= d.till) {
        bool ok = d.left < .5f;
        c.brand = clampv(c.brand + (ok ? 4.f : gone ? 0.f : -7.f), 0.f, 100.f);
        c.pull[d.nat] = clampv(c.pull[d.nat] + (ok ? .08f : -.1f), 0.f, 1.f);
        if (c.mine)
          say(ok ? "The order for " + G.nat[d.nat].name + " is complete"
                 : "You didn't finish the order for " + G.nat[d.nat].name + " in time",
              ok ? 1 : 2, W.node[c.hq], {c.nat});
        c.deal.erase(c.deal.begin() + i);
        continue;
      }
    }
    i++;
  }
  return std::max(0.f, cap);
}
void corpsDay() {
  if (G.corps.empty()) return;
  int d = G.day();
  for (int f = 0; f < FIELDN; f++) {
    float M = marketOf(f), all = 0;
    float ref = 0;
    int k = 0;
    auto pull = [&](const Corp& c) {
      return std::pow(std::max(1.f, c.quality) / 45, 1.3f) * (.5f + c.brand / 60) * std::pow(clampv(c.price, .4f, 3.f), -2.4f) *
             std::pow(std::max(1e-5f, siteCap(c)), .8f);
    };
    for (auto& c : G.corps)
      if (c.alive && c.field == f) {
        float p = pull(c);
        all += p;
        if (!c.mine) ref += p, k++;
      }
    all += ref * .9f + 1e-6f;  // everyone too small to have a name
    float level = 0;
    for (int g : FIELD[f].good) level += clampv(G.world[g], .4f, 2.5f) * .5f;
    for (auto& c : G.corps) {
      if (!c.alive || c.field != f) continue;
      float cap = siteCap(c), full = cap, last = c.sales;
      c.sales = 0;
      double was = c.cash;
      if (c.deal.size()) cap = deals(c, cap);
      float want = M * pull(c) / all, vol = std::min(cap, want);
      if (f == F_SOLDIERS && c.mine) vol *= .35f;
      float rev = vol * c.price * level;
      float cost = vol * (1 - FIELD[f].margin) * (.45f + .55f * workCost(c) * c.wage) + full * .07f + c.men * .0002f;
      c.sales += rev;
      cost += c.sales * (c.lab + c.ads);
      float pre = rev - cost;
      c.cash += pre + c.royal - c.debt * .08 / 365;
      float prof = float(c.cash - was);
      if (prof > 0) {
        float t = prof * clampv(G.nat[c.nat].tax[1], 0.f, .6f);
        c.cash -= t, prof -= t;
        G.nat[c.nat].money += t;
      }
      c.profit = prof;
      c.year += (prof - c.year) * .03f;
      c.share = c.sales / std::max(1e-5f, M);
      (void)last;
      // people and ideas
      float aim =
          clampv(18 + 150 * std::sqrt(std::max(0.f, c.lab)) * (c.sales > .02f ? 1.f : .75f) + (c.wage - 1) * 30, 5.f, 96.f);
      c.quality += (aim - c.quality) * .004f;
      float fame = clampv(4 + 260 * std::sqrt(std::max(0.f, c.ads)) * .8f + c.share * 90 - c.heat * .2f, 0.f, 95.f);
      c.brand += (fame - c.brand) * .005f;
      c.heat = std::max(0.f, c.heat * .99f - .03f);
      if (c.mine && G.instant) c.ideaLeft = std::min(c.ideaLeft, 1);
      if (c.idea >= 0 && --c.ideaLeft <= 0) {
        bool ok = rnd() < ideaOdds(c, c.idea);
        if (ok) {
          c.quality = std::min(100.f, c.quality + 7 + 4 * c.idea);
          c.brand = std::min(100.f, c.brand + 5 + 3 * c.idea);
          c.royal += (.0012f + .0022f * c.idea) * (1 + c.share * 4);
          if (f == F_SOLDIERS) c.men += 1 + c.idea;
          c.done++;
        }
        if (c.mine)
          say(string(FIELD[f].idea[c.idea]) + (ok ? ": it works, and people want it" : ": a lot of work, and nothing to show"),
              ok ? 1 : 2, W.node[c.hq], {c.nat});
        c.idea = -1;
      }
      c.royal *= .9993f;
      if (f == F_SOLDIERS) {
        float room = 0;
        for (auto& p : c.site) room += p.size * p.hp;
        if (c.men < room * 2.5f + 1) c.men += .012f + room * .004f;
      }
      // what the world does to its sites
      if ((d + int(&c - &G.corps[0])) % 7 == 0)
        for (size_t i = 0; i < c.site.size();) {
          auto& p = c.site[i];
          int n = hold(p.town);
          p.hp = std::min(1.f, p.hp + .03f);
          float bad = G.ts[p.town].hit * .5f + std::max(0.f, G.ts[p.town].unrest - .5f) * .1f;
          p.hp = clampv(p.hp - bad * .2f, .1f, 1.f);
          bool take = atWar(n, c.nat) || (G.nat[n].ideo == SOCIALIST && n != c.nat && G.nat[c.nat].ideo != SOCIALIST &&
                                          G.nat[n].stab < 60 && rnd() < .004f * (1 - (c.pull.count(n) ? c.pull[n] : 0)));
          if (c.mine && boxed(BX_SOLID)) take = false, p.hp = 1;
          if (take && c.site.size() > 1) {
            if (c.mine)
              say(G.nat[n].name + " has seized your " + string(FIELD[f].site) + " in " + W.town[p.town].name, 2, W.node[p.town],
                  {c.nat, n});
            c.site.erase(c.site.begin() + i);
            continue;
          }
          i++;
        }
      for (auto& [n, v] : c.pull) v *= .9985f;
      c.value += (worth(c) - c.value) * .08f;
      c.log.push_back(c.profit * 365);
      if (c.log.size() > 720) c.log.erase(c.log.begin(), c.log.begin() + 120);
      if (c.mine) {
        if (c.cash < 0) c.debt -= c.cash, c.cash = 0;
        if (boxed(BX_SOLID)) c.heat = 0;
        if (c.debt > c.value * 1.4 + 3 && !boxed(BX_SOLID)) {
          say(c.name + " is bankrupt", 2, W.node[c.hq], {c.nat});
          c.alive = false, c.mine = false, G.over = true;
        }
        if (c.heat > 55 && rnd() < .012f) {
          float v = c.value * .06f;
          c.cash -= v, c.heat *= .45f, c.brand *= .88f;
          say("A court has fined " + c.name + " for how it does business", 2, W.node[c.hq], {c.nat});
        }
        continue;
      }
      if (boxed(BX_RIVALS)) continue;
      // the others think once a week
      if ((d + int(&c - &G.corps[0])) % 7) continue;
      c.lab = clampv(c.lab + (rnd() - .5f) * .01f, .01f, .12f);
      c.ads = clampv(c.ads + (rnd() - .5f) * .006f, .005f, .06f);
      c.price = clampv(c.price + (want > cap ? .015f : -.012f), .8f, 1.35f);
      if (c.cash > 6 && want > cap * .95f && rnd() < .5f) {
        int t = c.site[rint_((int)c.site.size())].town;
        c.cash -= siteCost(c, t);
        for (auto& p : c.site)
          if (p.town == t) p.size += 1;
      }
      if (want < cap * .8f && c.year < 0)
        for (auto& p : c.site) p.size = std::max(.5f, p.size * .95f);
      if (c.idea < 0 && c.cash > 8 && rnd() < .06f) {
        int i = rint_(3);
        c.cash -= ideaCost(c, i), c.idea = i, c.ideaLeft = c.ideaAll = 110 + 90 * i;
      }
      if (c.cash > c.value * .4f + 10) c.cash *= .8;  // paid out to its owners
      if (c.cash < -c.value * .5f - 5)
        c.cash = 1, c.site.resize(std::max<size_t>(1, c.site.size() / 2)), c.site[0].size = std::max(1.f, c.site[0].size * .7f);
    }
  }
  if (d % 6 == 0) newOffers();
  if (auto* c = myCorp())
    if (c->alive) {
      events_(*c);
      if (c->stake < .5f && !boxed(BX_SOLID) && G.asks.empty() && rnd() < .0025f * (.6f - c->stake) * 4)
        askPlayer(41, c->nat, 0, "Somebody wants the whole company",
                  "A group of investors has been buying your shares and offers the others a good price. You own less than half, "
                  "so you could lose it all.",
                  {"Sell and walk away", "Fight them off"});
      if (!live(c->nat)) c->nat = hold(c->hq);
    }
}

/* ---------- sandbox ---------- */
static bool ok_(int i) { return i >= 0 && i < (int)G.corps.size() && G.corps[i].alive; }
void boxWorth(int i) {
  if (ok_(i)) G.corps[i].value = worth(G.corps[i]);
}
void boxSite(int i, int t, float add) {
  if (!ok_(i) || t < 0 || t >= W.NT) return;
  auto& c = G.corps[i];
  bool hit = false;
  for (size_t k = 0; k < c.site.size(); k++)
    if (c.site[k].town == t) {
      hit = true;
      c.site[k].size = std::min(500.f, c.site[k].size + add), c.site[k].hp = 1;
      if (c.site[k].size < .5f) {
        if (c.site.size() > 1)
          c.site.erase(c.site.begin() + k);
        else
          c.site[k].size = 1;
      }
      break;
    }
  if (!hit && add > 0 && c.site.size() < 1500) c.site.push_back({t, add, 1});
  boxWorth(i);
}
string boxClose(int i) {
  if (!ok_(i)) return "Pick a company";
  auto& c = G.corps[i];
  if (c.mine) return "That's you";
  callHome(c);
  c.alive = false;
  c.site.clear();
  say(c.name + " has closed its doors", 5, W.node[c.hq], {c.nat});
  return "";
}
string boxHire(int i, int n, int q, int days) {
  if (!ok_(i) || !live(n)) return "Pick a company and a country";
  auto& c = G.corps[i];
  if (c.field != F_SOLDIERS) return "Only private armies have soldiers to send";
  if (c.deal.size() >= 40) return "It's fighting in enough places already";
  if (townsOf(n).empty()) return G.nat[n].name + " holds no towns";
  Contract d;
  q = clampv(q, 1, 60);
  d.id = G.uid++, d.nat = n, d.qty = d.left = (float)q, d.days = clampv(days, 1, 3650), d.till = G.day() + d.days;
  d.pay = .0015f * q;
  c.men = std::max(c.men, (float)q);
  sendMen(c, d);
  c.deal.push_back(d);
  say(c.name + " is now fighting for " + G.nat[n].name, 5, W.node[G.nat[n].cap], {n, c.nat});
  return "";
}
string boxOrder(int i, int n, int eq, float q) {
  if (!ok_(i) || !live(n) || eq < 0 || eq >= EQN) return "Pick a company and a country";
  auto& c = G.corps[i];
  if (c.field != F_ARMS) return "Only arms makers take orders like that";
  if (c.deal.size() >= 40) return "Its books are full";
  Contract d;
  d.id = G.uid++, d.nat = n, d.eq = (uint8_t)eq, d.qty = d.left = clampv(std::floor(q), 1.f, 1e6f);
  d.pay = d.qty * EQ[eq].money * .22f, d.days = 365, d.till = G.day() + 365;
  c.deal.push_back(d);
  return "";
}
