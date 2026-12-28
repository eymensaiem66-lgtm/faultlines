// Parties, elections, protests, coups. Who runs each country comes from assets/parties.txt.
// Real leaders are only ever facts: who holds the office. They can lose it, but nobody is killed here and no words are made up
// for them.
#include "game.h"
#include <fstream>
#include <sstream>
const LeanDef LEAN[LEANN] = {// workers, middle, business, military, farmers, clergy
                             {'c', "Communist", SOCIALIST, -1, {.9f, .1f, -.9f, 0, .4f, -.7f}, {.72f, .12f, .14f}},
                             {'l', "Left wing", SOCIALIST, -.7f, {.8f, .35f, -.6f, -.3f, .2f, -.4f}, {.80f, .22f, .30f}},
                             {'s', "Social democrat", DEMOCRACY, -.35f, {.7f, .4f, -.2f, 0, .1f, 0}, {.90f, .38f, .36f}},
                             {'g', "Green", DEMOCRACY, -.4f, {.2f, .6f, -.2f, -.3f, 0, -.1f}, {.36f, .70f, .34f}},
                             {'m', "Centrist", DEMOCRACY, 0, {.2f, .5f, .3f, .2f, .2f, .1f}, {.86f, .74f, .36f}},
                             {'i', "Liberal", DEMOCRACY, .2f, {-.1f, .6f, .8f, .1f, 0, -.2f}, {.95f, .66f, .26f}},
                             {'r', "Conservative", DEMOCRACY, .5f, {0, .4f, .6f, .4f, .5f, .5f}, {.26f, .48f, .80f}},
                             {'n', "Nationalist", NATIONALIST, .8f, {.5f, .2f, .1f, .7f, .5f, .3f}, {.22f, .30f, .52f}},
                             {'f', "Religious", RELIGIOUS, .65f, {.3f, .1f, 0, .1f, .5f, 1}, {.20f, .56f, .46f}},
                             {'x', "Regional", DEMOCRACY, 0, {.4f, .4f, .1f, -.2f, .4f, .2f}, {.66f, .48f, .76f}},
                             {'b', "Ruling establishment", NATIONALIST, .2f, {.1f, .2f, .5f, .6f, .3f, .3f}, {.55f, .60f, .66f}},
                             {'k', "Royalist", MONARCHY, .6f, {0, .2f, .3f, .6f, .4f, .6f}, {.60f, .42f, .66f}},
                             {'j', "Military", JUNTA, .5f, {0, -.1f, .2f, 1, .1f, .1f}, {.46f, .48f, .30f}}};
const SortDef SORT[SORTN] = {{"Party", "Stands in elections. Better at campaigns and parliament."},
                             {"Trade union", "Strikes hit twice as hard, and workers already listen."},
                             {"Officers' circle", "Starts with friends in the army. Hopeless at elections."},
                             {"Religious movement", "The clergy and farmers listen, and it costs little to spread."},
                             {"Student movement", "Marches grow fast. No money at all."},
                             {"Business club", "Rich from the first day, with friends in the media and the courts."},
                             {"Secret society", "Hard to find. Gets its people into places cheaply."}};
const char* HOLDS[HOLDN] = {"Army", "Police", "Courts", "Media"};
const PromiseDef PROMISE[PROMISEN] = {
    {"Lower income tax", "Income tax below 28%", {.25f, .45f, .1f, 0, .1f, 0}},
    {"More for the poor", "Welfare above 60%", {.5f, .1f, -.2f, 0, .2f, .1f}},
    {"Better hospitals", "Health spending above 60%", {.35f, .4f, -.05f, 0, .2f, 0}},
    {"Bring the troops home", "Not at war", {.35f, .35f, .1f, -.3f, .3f, .15f}},
    {"A stronger army", "Defence spending above 60%", {.05f, .05f, .05f, .7f, .1f, 0}},
    {"Clean up corruption", "Corruption lower than the day you took over", {.3f, .5f, .2f, 0, .2f, .1f}},
    {"Jobs for everyone", "Fewer than 6% out of work", {.6f, .25f, .1f, 0, .1f, 0}},
    {"Cut business tax", "Business tax below 18%", {-.15f, .1f, .8f, 0, .05f, 0}}};
static float corruptAt = .3f;  // only used for one promise, rebuilt after loading

struct Row {
  string leader, title, tag;
  int y = 0, m = 0;
  float every = 0, fair = 5;
  bool last = false;
  vector<Party> p;
};
static std::map<string, Row> rows;
static string trim(string s) {
  while (s.size() && isspace((unsigned char)s.front())) s.erase(s.begin());
  while (s.size() && isspace((unsigned char)s.back())) s.pop_back();
  return s;
}
static vector<string> cut(const string& s, char c) {
  vector<string> r;
  std::stringstream f(s);
  for (string x; std::getline(f, x, c);) r.push_back(trim(x));
  return r;
}
static uint32_t mix(uint32_t h) {
  h ^= h >> 16, h *= 0x7feb352dU, h ^= h >> 15, h *= 0x846ca68bU;
  return h ^ h >> 16;
}
static uint32_t nameHash(const string& s) {
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
  return mix(h);
}
static void tint(Party& p) {  // the colour of its lean, shifted a little so two parties never look the same
  uint32_t h = nameHash(p.name);
  for (int k = 0; k < 3; k++) p.col[k] = clampv(LEAN[p.lean].col[k] + ((h >> k * 8 & 255) / 255.f - .5f) * .22f, .08f, .95f);
}
void loadParties(const string& dir) {
  std::ifstream f(dir + "/parties.txt");
  rows.clear();
  for (string l; std::getline(f, l);) {
    if (l.empty() || l[0] == '#') continue;
    auto w = cut(l, '|');
    if (w.size() < 8) {
      printf("parties.txt: line not understood: %s\n", l.c_str());
      continue;
    }
    Row r;
    r.leader = w[1], r.title = w[2], r.tag = w[3];
    if (r.title.size() && r.title.back() == '!') r.title.pop_back(), r.last = true;
    sscanf(w[4].c_str(), "%d-%d", &r.y, &r.m);
    r.every = (float)atof(w[5].c_str());
    r.fair = clampv((float)atof(w[6].c_str()), 0.f, 9.f);
    float all = 0;
    for (auto& x : cut(w[7], ';')) {
      auto q = cut(x, ':');
      if (q.size() < 4) continue;
      Party p;
      p.tag = q[0], p.name = q[1];
      for (int k = 0; k < LEANN; k++)
        if (q[2].size() && LEAN[k].key == q[2][0]) p.lean = (uint8_t)k;
      p.seats = std::max(0.f, (float)atof(q[3].c_str()));
      p.gov = q[3].find('*') != string::npos;
      if (q.size() > 4) p.votes = clampv((float)atof(q[4].c_str()) / 100, 0.f, 1.f);  // what the polls say, if known
      all += p.seats;
      tint(p);
      r.p.push_back(p);
    }
    if (r.p.size() > 30) r.p.resize(30);
    for (auto& p : r.p) p.seats /= std::max(1.f, all);
    if (r.p.size()) rows[w[0]] = r;
  }
}

/* ---------- small things ---------- */
Realm* myRealm() {
  return G.role.kind == 1 && G.role.nat >= 0 && G.role.nat < (int)G.realm.size() ? &G.realm[G.role.nat] : nullptr;
}
Party* myParty() {
  auto* r = myRealm();
  return r && G.role.id >= 0 && G.role.id < (int)r->p.size() ? &r->p[G.role.id] : nullptr;
}
float partyScale(int n) { return clampv(std::pow(std::max(.5f, G.nat[n].gdp) / 400, .45f), .1f, 6.f); }
static float govSeats(const Realm& r) {
  float s = 0;
  for (auto& p : r.p)
    if (p.gov) s += p.seats;
  return s;
}
static void hist_(int a, int b, float v) {
  if (a != b) G.hist[K(a, b)] = (int8_t)clampv(G.hist[K(a, b)] + v, -100.f, 100.f);
}
float armyLoyal(int n) {  // how many officers would defend the government, 0 to 1
  auto& c = G.nat[n];
  float in = 0;
  for (auto& p : G.realm[n].p)
    if (!p.gov) in += p.reach[H_ARMY];
  return clampv(.25f + c.happy[MILITARY] * .55f + c.stab * .003f - in * .7f, .05f, 1.f);
}
static float police(int n) { return n < (int)G.crime.size() ? G.crime[n].police : .4f; }
static void newLeader(int n) {
  auto& r = G.realm[n];
  string was = r.leader;
  uint32_t k = rint_(1 << 20);
  do r.leader = madeName(n, ++k);
  while (r.leader == was);
  r.real = false;
}
static string titleFor(int n) {
  auto& r = G.realm[n];
  if (r.title.find("cting") != string::npos || r.title.find("aretaker") != string::npos || r.title.empty())
    r.title = r.title.find("resident") != string::npos ? "President" : "Prime minister";
  return r.title;
}

/* ---------- starting out ---------- */
static void settle(Realm& r, int n) {  // what people really think, which in some places isn't what the seats say
  float free = r.fair / 9, all = 0;
  bool polled = false;
  for (auto& p : r.p) polled |= p.votes > 0;
  for (auto& p : r.p) {
    float s = p.seats + .012f;
    if (polled)
      s = p.votes > 0 ? p.votes : p.seats * .3f + .004f;
    else if (r.fair < 5)
      s = p.gov ? std::sqrt(p.seats + .02f) * .9f : std::sqrt(p.seats + .03f) * (1.25f - free * .5f) + .06f;
    p.votes = s;
    all += s;
  }
  float sc = partyScale(n);
  for (auto& p : r.p) {
    p.votes /= all;
    p.base = p.votes;
    p.men = std::max(.3f, p.votes * std::sqrt(std::max(.05f, G.nat[n].pop)) * 24);
    p.cash = (8 + 90 * p.votes) * sc;
    p.reach[H_ARMY] = p.gov ? 0 : p.lean == LN_NAT || p.lean == LN_ARMY ? .06f : .01f;
    p.reach[H_POLICE] = p.gov ? 0 : .02f;
    p.reach[H_COURTS] = p.gov ? .3f : .05f + .12f * free;
    p.reach[H_MEDIA] = clampv(p.votes * (p.gov ? 1.2f : free * 1.1f), .02f, .7f);
  }
}
void freshRealm(int n) {
  auto& r = G.realm[n];
  auto& c = G.nat[n];
  r = Realm();
  auto it = rows.find(c.code);
  if (it != rows.end() && G.scene.empty() && year() >= 2026 && year() < 2028) {
    auto& w = it->second;
    r.leader = w.leader, r.title = w.title, r.real = true, r.last = w.last;
    r.p = w.p, r.every = w.every, r.fair = w.fair;
    for (size_t i = 0; i < r.p.size(); i++)
      if (r.p[i].tag == w.tag) r.lead = (int)i;
    if (r.lead < 0)
      for (size_t i = 0; i < r.p.size(); i++)
        if (r.p[i].gov && (r.lead < 0 || r.p[i].seats > r.p[r.lead].seats)) r.lead = (int)i;
    if (w.y) r.next = std::max(14, dayNo(w.y, w.m, 8 + int(nameHash(c.code) % 18)) - dayNo(G.y0, G.m0, G.d0));
    settle(r, n);
    return;
  }
  bool free = c.ideo == DEMOCRACY;
  r.title = c.ideo == MONARCHY   ? "Monarch"
            : c.ideo == JUNTA    ? "General"
            : c.kind == MILITANT ? "Commander"
            : c.kind == UPRISING ? "Leader"
                                 : "President";
  r.fair = free ? 7 : 1;
  r.every = 4;
  static const std::pair<Lean, const char*> G3[] = {{LN_CON, "National Party"},
                                                    {LN_SOC, "Labour Party"},
                                                    {LN_CEN, "Democratic Union"},
                                                    {LN_NAT, "Homeland Front"},
                                                    {LN_LEFT, "People's Movement"}};
  Lean lead = c.ideo == SOCIALIST     ? LN_COM
              : c.ideo == MONARCHY    ? LN_KING
              : c.ideo == JUNTA       ? LN_ARMY
              : c.ideo == RELIGIOUS   ? LN_REL
              : c.ideo == NATIONALIST ? LN_BIG
                                      : LN_CEN;
  auto put = [&](Lean l, const string& name, const string& tag, float s, bool gov) {
    Party p;
    p.lean = l, p.name = name, p.tag = tag, p.seats = s, p.gov = gov;
    tint(p);
    r.p.push_back(p);
  };
  if (!free)
    put(lead,
        c.ideo == MONARCHY ? "The royal council"
        : c.ideo == JUNTA  ? "The generals"
                           : c.name.substr(0, 28) + " leadership",
        "GOV", .85f, true);
  int k = 0;
  for (auto& [l, t] : G3) {
    string tag;
    for (const char* q = t; *q; q++)
      if (*q >= 'A' && *q <= 'Z') tag += *q;
    put(l, t, tag + (k ? "" : ""), free ? .34f - .06f * k : .03f, free && !k);
    k++;
  }
  r.lead = 0;
  r.next = free ? 200 + rint_(900) : -1;
  settle(r, n);
}
void startParties() {
  G.realm.assign(MAXN, Realm());
  G.role = Role();
  for (int n = 0; n < (int)G.nat.size(); n++) freshRealm(n);
}

/* ---------- how a town votes ---------- */
// Every party has its own pattern across the land, then the numbers are pulled back so the whole country still adds up to the
// polls.
struct Home {  // parties that only stand in one part of the country: west, south, east, north
  const char *code, *tag;
  float x0, y0, x1, y1;
};
static const Home HOME[] = {{"GBR", "SNP", -9, 55.1f, 0, 61},           {"GBR", "PC", -5.4f, 51.3f, -3, 53.5f},
                            {"GBR", "SF", -8.3f, 54, -5.4f, 55.4f},     {"GBR", "DUP", -8.3f, 54, -5.4f, 55.4f},
                            {"CAN", "BQ", -80, 44.9f, -57, 63},         {"ESP", "ERC", .2f, 40.5f, 3.4f, 42.9f},
                            {"ESP", "JUN", .2f, 40.5f, 3.4f, 42.9f},    {"ESP", "BIL", -3.5f, 42, -1, 43.5f},
                            {"ESP", "PNV", -3.5f, 42.4f, -1.7f, 43.5f}, {"BEL", "NVA", 2.5f, 50.78f, 6, 51.6f},
                            {"BEL", "VB", 2.5f, 50.78f, 6, 51.6f},      {"BEL", "VOO", 2.5f, 50.78f, 6, 51.6f},
                            {"BEL", "CDV", 2.5f, 50.78f, 6, 51.6f},     {"BEL", "OVLD", 2.5f, 50.78f, 6, 51.6f},
                            {"BEL", "MR", 2.5f, 49.4f, 6.5f, 50.9f},    {"BEL", "PS", 2.5f, 49.4f, 6.5f, 50.9f},
                            {"BEL", "LE", 2.5f, 49.4f, 6.5f, 50.9f},    {"IND", "SP", 77, 23.8f, 84.6f, 30.4f},
                            {"IND", "TMC", 85.8f, 21.5f, 89.9f, 27},    {"IND", "DMK", 76.2f, 8, 80.4f, 13.6f},
                            {"IND", "TDP", 76.7f, 12.6f, 84.8f, 19.2f}, {"IND", "JDU", 83.3f, 24.3f, 88.3f, 27.5f},
                            {"IND", "SHS", 72.6f, 15.6f, 80.9f, 22},    {"IND", "AAP", 73.8f, 28.3f, 77.4f, 32.5f},
                            {"IND", "CPM", 74.8f, 8.2f, 77.4f, 12.8f}};
struct Pat {
  int day = -99;
  vector<V2> lo, hi;  // where each party stands, if not everywhere
  vector<float> cal;
  vector<V2> f;
  vector<float> ph;
};
static vector<Pat> pats;
static uint32_t patSeed = 0;
static void rawVote(int n, int t, const vector<float>* cal, vector<float>& o) {
  auto& r = G.realm[n];
  auto& P = pats[n];
  o.assign(r.p.size(), 0);
  float city = clampv(std::log(1 + W.town[t].pop * 6) / 3, 0.f, 1.f), sum = 0;
  V2 q = W.node[t] - W.node[G.nat[n].cap];
  bool here = G.role.kind == 1 && G.role.nat == n;
  auto in = [&](size_t i) {
    return W.node[t].x > P.lo[i].x && W.node[t].x < P.hi[i].x && W.node[t].y > P.lo[i].y && W.node[t].y < P.hi[i].y;
  };
  bool ulster = false;  // Northern Ireland has its own parties
  for (size_t i = 0; i < r.p.size(); i++) ulster |= r.p[i].tag == "DUP" && P.hi[i].x > P.lo[i].x && in(i);
  for (size_t i = 0; i < r.p.size(); i++) {
    auto& p = r.p[i];
    float w = std::sin(q.x * P.f[i].x + q.y * P.f[i].y + P.ph[i]);
    bool only = P.hi[i].x > P.lo[i].x;
    float k = p.lean == LN_REG && !only ? 1.9f * w - .8f : .55f * w;
    if (only && !in(i)) k -= 9;
    if (ulster && !only && p.tag != "IND") k -= 2.6f;
    static const float town[LEANN] = {.2f, .5f, .3f, .9f, 0, .7f, -.4f, -.5f, -.5f, -.1f, -.1f, -.6f, 0};
    k += town[p.lean] * (city - .5f) * 1.2f;
    if (!p.gov) k += (G.ts[t].unrest - .15f) * .7f;
    o[i] = std::max(1e-5f, p.votes) * std::exp(clampv(k, -9.f, 3.f)) * (cal && i < cal->size() ? (*cal)[i] : 1);
    if (cal && here && (int)i == G.role.id) {
      auto b = G.role.branch.find(t);
      if (b != G.role.branch.end()) o[i] *= 1 + .38f * b->second, o[i] += .008f * b->second;
    }
    sum += o[i];
  }
  for (float& v : o) v /= std::max(1e-9f, sum);
}
static void pattern(int n) {
  if (patSeed != G.seed || pats.size() != MAXN) pats.assign(MAXN, Pat()), patSeed = G.seed;
  auto& P = pats[n];
  auto& r = G.realm[n];
  if (P.cal.size() == r.p.size() && std::abs(G.day() - P.day) < 5) return;
  P.day = G.day();
  P.f.clear(), P.ph.clear(), P.lo.clear(), P.hi.clear();
  float size = std::max(12.f, std::sqrt(std::max(50.f, G.nat[n].cells)) * .55f);
  for (auto& p : r.p) {
    uint32_t h = nameHash(p.name + p.tag);
    float a = (h & 1023) * .00614f;
    P.f.push_back({std::cos(a) * 3.2f / size, std::sin(a) * 3.2f / size});
    P.ph.push_back((h >> 10 & 1023) * .00614f);
    V2 lo{0, 0}, hi{0, 0};
    for (auto& q : HOME)
      if (G.nat[n].code == q.code && p.tag == q.tag) {
        V2 u = lonlat(q.x0, q.y0), v = lonlat(q.x1, q.y1);
        lo = {std::min(u.x, v.x), std::min(u.y, v.y)}, hi = {std::max(u.x, v.x), std::max(u.y, v.y)};
      }
    P.lo.push_back(lo), P.hi.push_back(hi);
  }
  P.cal.assign(r.p.size(), 1);
  vector<int> l;
  for (int t = 0; t < W.NT; t++)
    if (hold(t) == n) l.push_back(t);
  if (l.empty()) return;
  vector<float> o;
  bool was = G.role.kind == 1;
  (void)was;
  for (int k = 0; k < 4; k++) {
    vector<float> s(r.p.size(), 0);
    float all = 0;
    for (int t : l) {
      uint8_t kd = G.role.kind;
      G.role.kind = 0;  // without the player's own branches
      rawVote(n, t, &P.cal, o);
      G.role.kind = kd;
      float w = W.town[t].pop + .002f;
      all += w;
      for (size_t i = 0; i < o.size(); i++) s[i] += o[i] * w;
    }
    for (size_t i = 0; i < s.size(); i++)
      P.cal[i] = clampv(P.cal[i] * std::max(1e-5f, r.p[i].votes) / std::max(1e-5f, s[i] / all), .02f, 50.f);
  }
}
const vector<float>& townVote(int t) {
  static vector<float> o;
  int n = hold(t);
  if (n >= (int)G.realm.size() || G.realm[n].p.empty()) {
    o.clear();
    return o;
  }
  pattern(n);
  rawVote(n, t, &pats[n].cal, o);
  return o;
}
int topParty(int t) {
  auto& v = townVote(t);
  return v.empty() ? -1 : int(std::max_element(v.begin(), v.end()) - v.begin());
}
vector<float> polls(int n) {
  auto& r = G.realm[n];
  vector<float> s(r.p.size(), 0);
  if (r.p.empty()) return s;
  if (G.role.kind != 1 || G.role.nat != n || G.role.branch.empty()) {
    for (size_t i = 0; i < s.size(); i++) s[i] = r.p[i].votes;
    return s;
  }
  float all = 0;
  for (int t = 0; t < W.NT; t++) {
    if (hold(t) != n) continue;
    auto& v = townVote(t);
    float w = W.town[t].pop + .002f;
    all += w;
    for (size_t i = 0; i < v.size(); i++) s[i] += v[i] * w;
  }
  for (float& v : s) v /= std::max(1e-6f, all);
  return s;
}

/* ---------- governments ---------- */
static void takeOffice(int n) {  // the player's party now runs the country
  auto& R = G.role;
  auto* p = myParty();
  auto& r = G.realm[n];
  if (p->boss.size()) r.leader = p->boss, r.real = false;
  R.power = G.day();
  R.plan = -1;
  corruptAt = G.crime[n].corrupt;
  playAs(n);
}
void newGov(int n, int lead, vector<int> with, int how) {
  auto& r = G.realm[n];
  auto& c = G.nat[n];
  if (r.p.empty()) return;
  bool quiet = lead == -2;
  if (lead == -2) {  // officers nobody has heard of
    lead = -1;
    for (size_t i = 0; i < r.p.size(); i++)
      if (r.p[i].lean == LN_ARMY) lead = (int)i;
    if (lead < 0 && r.p.size() < 38) {
      Party p;
      p.lean = LN_ARMY, p.sort = S_OFFICERS, p.name = "National Salvation Council", p.tag = "NSC", p.votes = p.base = .06f;
      tint(p);
      r.p.push_back(p);
      lead = (int)r.p.size() - 1;
    }
    if (lead < 0) return;
  }
  if (lead < 0 || lead >= (int)r.p.size()) return;
  bool same = lead == r.lead && how < 2;
  bool mine = G.role.kind == 1 && G.role.nat == n && G.role.id == lead;
  bool was = G.role.kind == 1 && G.role.nat == n && G.player == n;
  for (auto& p : r.p) p.gov = false;
  r.p[lead].gov = true;
  for (int i : with) r.p[i].gov = true;
  r.lead = lead;
  r.since = G.day();
  r.street = std::max(0.f, r.street - (how >= 2 ? 100 : 40));
  auto& L = r.p[lead];
  L.banned = false, L.heat = 0;
  if (r.last && how == 0) same = false;  // the term is up, so somebody new follows even if the party wins again
  if (!same) {
    r.last = false;
    titleFor(n);
    newLeader(n);
    if (how == 2)
      r.title = L.lean == LN_ARMY ? "General" : "President";
    else if (r.title == "General")
      r.title = "President";
  }
  Ideo to = c.ideo;
  if (how == 2) {
    to = LEAN[L.lean].rule;
    if (to == DEMOCRACY) to = L.sort == S_OFFICERS ? JUNTA : r.fair >= 5 ? DEMOCRACY : NATIONALIST;
    r.fair = to == DEMOCRACY ? 6 : 1;
    r.next = to == DEMOCRACY ? G.day() + 180 : -1;
    for (auto& p : r.p) p.seats = p.gov ? .9f : .1f / std::max<size_t>(1, r.p.size() - 1);
  } else if (how == 3) {
    to = LEAN[L.lean].rule == DEMOCRACY ? DEMOCRACY : LEAN[L.lean].rule;
    r.fair = to == DEMOCRACY ? 7 : 2;
    r.every = 4;
    r.next = to == DEMOCRACY ? G.day() + 200 : -1;
    for (auto& p : r.p) p.seats = clampv(p.votes + (p.gov ? .25f : 0), 0.f, 1.f), p.banned = false;
  }
  float all = 0;
  for (auto& p : r.p) all += p.seats;
  for (auto& p : r.p) p.seats /= std::max(.001f, all);
  if (to != c.ideo) c.ideo = to;
  if (how >= 2)
    c.stab = clampv(c.stab * .7f + 12, 18.f, 70.f);
  else
    c.stab = std::min(100.f, c.stab + (same ? 1.f : 3.f));
  // the new people bring their own ideas about the law. The player writes his own
  if (!mine && n != G.player && !same) {
    float a = LEAN[L.lean].at;
    if (r.fair >= 5) {
      c.pol[2] = a < -.3f ? 0 : a > .4f ? 2 : 1;
      c.tax[1] = clampv(c.tax[1] + (a < -.3f ? .03f : a > .3f ? -.03f : 0), .08f, .4f);
      c.spend[0] = clampv(c.spend[0] + (a < -.3f ? .08f : a > .3f ? -.06f : 0), .2f, .9f);
      if (c.pol[0] == 2) c.pol[0] = 1;
      if (c.pol[1] == 2) c.pol[1] = 1;
    }
    if (L.lean == LN_REL) c.pol[4] = 2;
    if (L.lean == LN_COM) c.pol[4] = 0, c.pol[6] = 2;
    if (L.lean == LN_NAT) c.pol[3] = 0;
  }
  const char* by[] = {" won the election in ", " took over the government of ", " seized power in ",
                      " was carried into power by crowds in "};
  if (!quiet && (!same || how == 0))
    say(L.name + by[clampv(how, 0, 3)] + c.name +
            (same || mine ? "" : ". " + r.leader + " is the new " + char(tolower(r.title[0])) + r.title.substr(1)),
        mine  ? 1
        : was ? 2
              : 5,
        W.node[c.cap], {n});
  if (how == 2) press(P_COUP, n, -1, c.cap);
  if (mine && !was)
    takeOffice(n);
  else if (was && !mine) {
    playAs(-1);
    G.role.power = -1;
  }
}
vector<int> coalition(int n, int lead) {  // the partners it would pick, empty if it needs none
  auto& r = G.realm[n];
  float s = r.p[lead].seats;
  vector<int> w;
  while (s <= .5f) {
    int b = -1;
    float bs = .75f;
    for (int i = 0; i < (int)r.p.size(); i++) {
      auto& p = r.p[i];
      if (i == lead || p.banned || p.seats < .008f || std::count(w.begin(), w.end(), i)) continue;
      float d = std::fabs(LEAN[p.lean].at - LEAN[r.p[lead].lean].at) + (p.lean == LN_COM || p.lean == LN_NAT ? .22f : 0) -
                std::min(.3f, p.seats) * .7f;
      if (d < bs) bs = d, b = i;
    }
    if (b < 0) return {};
    w.push_back(b);
    s += r.p[b].seats;
  }
  return w;
}
void holdVote(int n, bool snap) {
  auto& r = G.realm[n];
  auto& c = G.nat[n];
  if (r.p.size() < 2) return;
  auto v = polls(n);
  if (boxed(BX_FAIR)) r.fair = 9;
  float free = r.fair / 9, s = 0;
  bool mineHere = G.role.kind == 1 && G.role.nat == n;
  vector<float> got(v.size());
  for (size_t i = 0; i < v.size(); i++) {
    auto& p = r.p[i];
    float k = v[i] * (1 + (rnd() - .5f) * .26f);
    if (p.gov) k *= 1 + std::max(0.f, .62f - free) * 5.5f;  // some votes are counted twice
    if (p.banned || p.sort == S_OFFICERS || p.sort == S_CELL) k = 0;
    if (p.sort != S_PARTY && p.sort != S_OFFICERS && p.sort != S_CELL) k *= .6f;
    got[i] = k, s += k;
  }
  if (s <= 0) return;
  float q = 0;
  for (float& x : got) {
    x /= s;
    x = x < (r.fair >= 5 ? .012f : .006f) ? 0 : std::pow(x, 1.12f);
    q += x;
  }
  for (size_t i = 0; i < got.size(); i++) r.p[i].seats = got[i] / q;
  // if a poll was off, people adjust to the result
  for (size_t i = 0; i < got.size(); i++)
    if (r.fair >= 5) r.p[i].base = r.p[i].votes = r.p[i].votes * .7f + r.p[i].seats * .3f;
  r.next = G.day() + std::max(300, int(r.every * 365));
  r.street *= .5f;
  c.stab = std::min(100.f, c.stab + (r.fair >= 6 ? 3 : -2));
  auto loose = [&](int i) {
    return !r.p[i].gov && (r.p[i].tag == "IND" || r.p[i].tag == "OTR" || r.p[i].tag == "MIN" || r.p[i].tag == "PL");
  };
  int win = -1;  // a crowd of independents can't lead anything
  for (int i = 0; i < (int)got.size(); i++)
    if (!loose(i) && (win < 0 || got[i] > got[win])) win = i;
  if (win < 0) return;
  bool power = mineHere && G.player == n;
  if (r.fair < 5 && r.p[win].gov) {  // nobody is surprised, but some are angry
    float real = 0;
    for (size_t i = 0; i < v.size(); i++)
      if (r.p[i].gov) real += v[i];
    if (real < .45f) r.street += 25 * (.5f - real) * 2;
    newGov(
        n, r.lead,
        [&] {
          vector<int> w;
          for (int i = 0; i < (int)r.p.size(); i++)
            if (r.p[i].gov && i != r.lead) w.push_back(i);
          return w;
        }(),
        0);
    return;
  }
  // the biggest tries first, then the next
  vector<int> o(got.size());
  for (size_t i = 0; i < o.size(); i++) o[i] = (int)i;
  o.erase(std::remove_if(o.begin(), o.end(), loose), o.end());
  std::sort(o.begin(), o.end(), [&](int a, int b) { return got[a] > got[b]; });
  int lead = win;
  vector<int> with;
  for (int k = 0; k < std::min(3, (int)o.size()); k++) {
    with = coalition(n, o[k]);
    lead = o[k];
    if (with.size() || r.p[lead].seats > .5f) break;
    lead = win;
  }
  if (r.fair < 5 && lead != r.lead && armyLoyal(n) > .7f && rnd() < .5f && !power) {  // it lost, and stays anyway
    say("The government of " + c.name + " lost the vote and refuses to leave", 5, W.node[c.cap], {n});
    r.street += 45;
    return;
  }
  if (power && lead != G.role.id) {
    askPlayer(20, n, lead, "You lost the election",
              r.p[lead].name +
                  " can form a government without you. The removal vans are outside. Leave now and you can win it back in " +
                  std::to_string((int)r.every) + " years. Or you could refuse to go.",
              {"Hand over power", "Refuse to leave"});
    return;
  }
  if (mineHere && !power && lead == G.role.id && with.size()) {
    string l;
    for (int i : with) l += (l.empty() ? "" : ", ") + r.p[i].name;
    askPlayer(21, n, lead, "They want you to form a government",
              "You don't have a majority alone. These parties would join you: " + l + ".", {"Take office", "Stay in opposition"});
    return;
  }
  if (mineHere && !power && std::count(with.begin(), with.end(), G.role.id)) {
    askPlayer(22, n, lead, "An offer to join the government",
              r.p[lead].name + " needs your seats. You'd get ministries, state money and a say, but not the top job.",
              {"Join them", "Stay in opposition"});
    r.p[G.role.id].gov = false;
    return;
  }
  newGov(n, lead, with, snap ? 1 : 0);
}

/* ---------- becoming one ---------- */
void beParty(int n, int id) {
  auto& r = G.realm[n];
  if (id < 0 || id >= (int)r.p.size()) return;
  G.role = Role();
  G.role.kind = 1, G.role.nat = n, G.role.id = id;
  auto& p = r.p[id];
  if (p.boss.empty()) p.boss = madeName(n, nameHash(p.name));
  playAs(-1);
  if (r.lead == id) {
    G.role.power = G.day();
    corruptAt = G.crime[n].corrupt;
    if (!r.real) r.leader = p.boss;
    playAs(n);
  }
}
int foundParty(int n, const string& name, uint8_t lean, uint8_t sort, const float* col) {
  auto& r = G.realm[n];
  if (name.empty() || r.p.size() >= 38) return -1;
  Party p;
  p.name = name.substr(0, 40);
  for (size_t i = 0; i < p.name.size() && p.tag.size() < 5; i++)
    if ((!i || p.name[i - 1] == ' ') && isalpha((unsigned char)p.name[i])) p.tag += (char)toupper(p.name[i]);
  if (p.tag.size() < 2) p.tag = p.name.substr(0, 3);
  for (char& c : p.tag) c = (char)toupper(c);
  p.lean = lean, p.sort = sort, p.made = true;
  std::copy(col, col + 3, p.col);
  float sc = partyScale(n);
  p.votes = p.base = .02f;
  p.men = 1 + std::sqrt(G.nat[n].pop) * .4f;
  p.cash = 22 * sc;
  p.reach[H_MEDIA] = .03f;
  if (sort == S_UNION) p.men *= 5, p.votes = p.base = .04f;
  if (sort == S_OFFICERS) p.reach[H_ARMY] = .18f, p.reach[H_POLICE] = .05f, p.votes = p.base = .008f;
  if (sort == S_CLERGY) p.men *= 4, p.votes = p.base = .04f;
  if (sort == S_STUDENTS) p.men *= 3, p.cash *= .3f, p.votes = p.base = .025f;
  if (sort == S_TYCOONS) p.cash *= 9, p.reach[H_MEDIA] = .18f, p.reach[H_COURTS] = .14f, p.men *= .3f;
  if (sort == S_CELL) p.men *= .5f, p.reach[H_ARMY] = p.reach[H_POLICE] = p.reach[H_COURTS] = .06f, p.votes = p.base = .005f;
  p.boss = madeName(n, nameHash(name) + G.seed);
  r.p.push_back(p);
  if (pats.size() > (size_t)n) pats[n].day = -99;
  return (int)r.p.size() - 1;
}

/* ---------- what a movement can do ---------- */
DeedCost deedCost(int d, int a) {
  auto* p = myParty();
  if (!p) return {0, 0, 0};
  float s = partyScale(G.role.nat), out = 1;
  bool shadow = p->sort == S_CELL, church = p->sort == S_CLERGY;
  switch (d) {
    case D_BRANCH: {
      auto b = G.role.branch.find(a);
      return {4, (church ? 2.f : 4.f) * s * (1 + (b == G.role.branch.end() ? 0 : b->second) * .7f), 0};
    }
    case D_RALLY:
      return {7, 5 * s, 6};
    case D_ADS:
      return {8, 16 * s, 12};
    case D_WOO:
      return {7, 7 * s, 5};
    case D_ATTACK:
      return {9, 4 * s, 15};
    case D_CONFID:
      return {25, 0, 60};
    case D_PACT:
      return {15, 6 * s, 20};
    case D_MARCH:
      return {p->sort == S_STUDENTS ? 7.f : 12.f, 5 * s, 9};
    case D_STRIKE:
      return {p->sort == S_UNION ? 11.f : 18.f, 9 * s, 20};
    case D_REACH:
      return {(shadow ? 6.f : 9.f) * out, (7 + 26 * p->reach[a & 3]) * s * (shadow ? .6f : 1), 6};
    case D_ARM:
      return {12, 14 * s, 12};
    case D_BACK:
      return {15, 0, 40};
    case D_FUND:
      return {6, 0, 18};
    case D_LAW:
      return {18, 0, 30};
  }
  return {0, 0, 0};
}
static float anger(int n) {  // how ready people are to go out into the street, 0 to about 1.3
  auto& c = G.nat[n];
  return clampv((62 - c.stab) / 45 + (55 - c.support) / 120 + std::max(0.f, c.infl - 6) * .012f + c.tired * .006f, .06f, 1.3f);
}
static void nudge(int n, int id, float k) {  // win or lose support, taken from everyone else
  auto& r = G.realm[n];
  auto& p = r.p[id];
  if (k > 0) k *= .75f * clampv(1.1f - p.votes / .5f, .05f, 1.f);  // the last voters are the hardest
  float v = clampv(p.votes * (1 + k) + (k > 0 ? k * .012f : 0), .002f, .85f), rest = std::max(1e-4f, 1 - p.votes);
  for (size_t i = 0; i < r.p.size(); i++)
    if ((int)i != id) r.p[i].votes *= (1 - v) / rest, r.p[i].base *= (1 - v) / rest;
  p.base *= 1 + (v / std::max(1e-4f, p.votes) - 1) * .5f;
  p.votes = v;
}
static bool caught(float k) {
  if (boxed(BX_SAFE)) return false;
  auto* p = myParty();
  int n = G.role.nat;
  float c = k * (.4f + police(n)) * (1 - .7f * p->reach[H_POLICE]) * (p->sort == S_CELL ? .55f : 1);
  return rnd() < c;
}
static void arrests(float k, const string& why) {
  if (boxed(BX_SAFE)) return;
  auto* p = myParty();
  int n = G.role.nat;
  p->heat = std::min(100.f, p->heat + 22 * k);
  p->men *= 1 - .12f * k;
  for (float& r : p->reach) r *= 1 - .16f * k;
  p->cash *= 1 - .12f * k;
  say(why, 2, W.node[G.nat[n].cap], {n});
}
float confidence(vector<int>* yes) {
  auto* r = myRealm();
  if (!r) return 0;
  auto& c = G.nat[G.role.nat];
  float s = 0, bad = clampv((52 - c.support) / 40, 0.f, 1.f);
  for (int i = 0; i < (int)r->p.size(); i++) {
    auto& p = r->p[i];
    bool y = i == G.role.id || !p.gov;
    if (p.gov && i != r->lead && i != G.role.id && std::fabs(LEAN[p.lean].at - LEAN[r->p[r->lead].lean].at) > .75f - bad)
      y = true;
    if (y) {
      s += p.seats;
      if (yes) yes->push_back(i);
    } else if (i == r->lead)
      s += p.seats * bad * .12f;  // a few of their own
  }
  if (boxed(BX_LUCK)) s = std::max(s, .51f);
  return s;
}
string deed(int d, int a) {
  auto* p = myParty();
  auto* r = myRealm();
  if (!p || G.player >= 0) return "Only for a party out of power";
  int n = G.role.nat;
  auto& c = G.nat[n];
  auto& R = G.role;
  if (!c.alive) return "The country is gone";
  auto k = deedCost(d, a);
  bool open = d == D_BRANCH || d == D_RALLY || d == D_ADS || d == D_CONFID || d == D_PACT || d == D_LAW;
  if (p->banned && open) return "You are banned. Work in the street and in the shadows until that changes";
  bool fr = G.freeAll;
  if (R.cd[d] > G.day() && !fr)
    return "Not again so soon. Wait " + std::to_string(R.cd[d] - G.day()) + (R.cd[d] - G.day() == 1 ? " more day" : " more days");
  if (R.cap < k.cap && !fr) return "You need " + std::to_string((int)k.cap) + " influence for that. It builds up every day";
  if (p->cash < k.cash && !fr) return "The party can't afford it";
  bool shy = r->fair < 4;
  // checks that cost nothing when they fail
  if (d == D_BRANCH) {
    if (a < 0 || a >= W.NT || hold(a) != n) return "Pick a town in " + c.name;
    if (R.branch.count(a) && R.branch[a] >= 5) return "You are everywhere in " + W.town[a].name + " already";
  }
  if (d == D_RALLY && (a < 0 || a >= W.NT || hold(a) != n)) return "Pick a town in " + c.name;
  if (d == D_CONFID) {
    if (p->seats < .004f) return "You have no seats in parliament";
    if (r->fair < 4) return "Parliament does what it's told here";
  }
  if (d == D_PACT && (a < 0 || a >= (int)r->p.size() || a == R.id || r->p[a].gov || r->p[a].banned))
    return "They won't talk to you";
  if (d == D_LAW && !p->gov && p->seats < .03f) return "Nobody in parliament would listen to you";
  if (d == D_BACK && (a < 0 || a >= (int)G.nat.size() || !G.nat[a].alive || a == n || G.nat[a].kind)) return "Choose a country";
  if (d == D_BACK && R.backer >= 0) return "Somebody is paying you already";
  if (!fr) R.cap -= k.cap, p->cash -= k.cash;
  R.cd[d] = G.day() + k.days;
  switch (d) {
    case D_BRANCH:
      R.branch[a]++;
      p->men *= 1.02f;
      nudge(n, R.id, .012f);
      break;
    case D_RALLY: {
      float big = clampv(W.town[a].pop / std::max(.05f, c.pop) * 8, .3f, 1.6f);
      nudge(n, R.id, .05f * big + .02f);
      r->street += 2 * anger(n);
      G.ts[a].unrest = std::min(1.f, G.ts[a].unrest + .02f);
      if (shy && caught(.45f)) {
        arrests(.6f, "Police broke up a rally by " + p->name + " in " + W.town[a].name);
        r->street += 4;
        return "The police broke it up and took names";
      }
      break;
    }
    case D_ADS:
      nudge(n, R.id, .10f * (.35f + p->reach[H_MEDIA] * 1.6f) * (shy ? .5f : 1));
      break;
    case D_WOO: {
      a = clampv(a, 0, CLSN - 1);
      float want = clampv(.35f + LEAN[p->lean].like[a] * .5f + (1 - c.happy[a]) * .6f, .05f, 1.2f);
      R.woo[a] = std::min(1.f, R.woo[a] + .28f * want);
      if (want < .3f) return "They listened politely and went home";
      break;
    }
    case D_ATTACK: {  // works when it's true
      float hit = a == 0   ? clampv((G.eco[n].jobless - .05f) * 6 + (c.infl - 4) * .05f, 0.f, 1.f)
                  : a == 1 ? clampv((inWar(n) ? .35f : 0) + c.tired * .03f, 0.f, 1.f)
                           : clampv(G.crime[n].corrupt * 1.4f - .15f, 0.f, 1.f);
      hit *= .4f + p->reach[H_MEDIA];
      if (boxed(BX_LUCK)) hit = std::max(hit, .8f);
      if (hit < .12f) {
        nudge(n, R.id, -.02f);
        return "It didn't stick. People don't see it that way";
      }
      if (r->lead >= 0 && r->lead != R.id) nudge(n, r->lead, -.12f * hit);
      nudge(n, R.id, .08f * hit);
      c.stab -= 1.5f * hit;
      r->street += 5 * hit;
      break;
    }
    case D_CONFID: {
      if (confidence() <= .5f) {
        nudge(n, R.id, -.03f);
        say("The government of " + c.name + " survived a vote of no confidence", 5, W.node[c.cap], {n});
        return "The government survived the vote";
      }
      say("Parliament has brought down the government of " + c.name, 1, W.node[c.cap], {n});
      auto w = coalition(n, R.id);
      float my = p->seats;
      for (int i : w) my += r->p[i].seats;
      if (my > .5f)
        askPlayer(
            21, n, R.id, "Your turn",
            "The government is gone. With your partners you have enough seats to take over right now, or you can ask the voters.",
            {"Take office", "Call an election"});
      else
        r->next = G.day() + 45;
      break;
    }
    case D_PACT: {
      auto& o = r->p[a];
      float gap = std::fabs(LEAN[o.lean].at - LEAN[p->lean].at);
      if (!boxed(BX_LUCK) && rnd() < gap * .9f + (o.votes > p->votes * 1.5f ? .5f : 0)) return o.name + " said no";
      float v = o.votes * .55f;
      o.votes -= v, p->votes += v, o.base = o.votes, p->base = p->votes;
      p->men += o.men * .3f;
      say(o.name + " will stand behind " + p->name + " at the next vote", 1, W.node[c.cap], {n});
      break;
    }
    case D_MARCH: {
      float add = (7 + std::sqrt(p->men) * .9f) * (.6f + p->votes * 2.2f) * anger(n) * (p->sort == S_STUDENTS ? 1.5f : 1);
      r->street += add;
      c.stab -= add * .12f;
      nudge(n, R.id, .02f);
      if (!boxed(BX_SAFE) && rnd() < police(n) * (shy ? .75f : .22f)) {  // the police charge
        if (rnd() < (shy ? .35f : .7f)) {
          r->street += add * .6f;
          nudge(n, R.id, .05f);
          p->heat += 6;
          say("Police charged a march in " + W.town[c.cap].name + ". Twice as many people came back the next day", 1,
              W.node[c.cap], {n});
          return "";
        }
        arrests(.8f, "A march in " + W.town[c.cap].name + " ended in tear gas and arrests");
        r->street *= .75f;
        return "The march was broken up";
      }
      break;
    }
    case D_STRIKE: {
      float w = (p->sort == S_UNION ? 1.f : .5f) * (.4f + R.woo[WORKERS] + (1 - c.happy[WORKERS]) * .6f);
      if (boxed(BX_LUCK)) w = std::max(w, .9f);
      r->street += 16 * w * (.5f + anger(n));
      c.stab -= 4 * w;
      c.money = std::max(0., c.money - c.income * 5 * w);
      c.happy[BUSINESS] = std::max(0.f, c.happy[BUSINESS] - .05f * w);
      if (w < .5f) return "Few people stayed at home";
      say("A general strike has shut down " + c.name, 5, W.node[c.cap], {n});
      break;
    }
    case D_REACH: {
      a &= 3;
      float easy = a == H_ARMY    ? 1.1f - c.happy[MILITARY] * .7f +
                                        (p->lean == LN_NAT || p->lean == LN_ARMY || p->sort == S_OFFICERS ? .3f : 0)
                   : a == H_MEDIA ? .5f + r->fair * .05f
                                  : .45f + G.crime[n].corrupt * .5f;
      if (caught(a == H_ARMY ? .42f : .28f)) {
        arrests(.7f, "People close to " + p->name + " were caught recruiting inside the " +
                         string(a == H_ARMY     ? "army"
                                : a == H_POLICE ? "police"
                                : a == H_COURTS ? "courts"
                                                : "press"));
        return "Somebody talked";
      }
      p->reach[a] = std::min(1.f, p->reach[a] + .085f * clampv(easy, .3f, 1.3f) * (1.15f - p->reach[a] * .7f));
      p->heat += 2;
      break;
    }
    case D_ARM: {
      p->arms = std::min(40.f, p->arms + 1.4f + std::sqrt(p->men) * .12f);
      p->heat += 6;
      if (caught(.38f)) {
        p->arms *= .7f;
        arrests(.8f, "Police found weapons belonging to " + p->name);
        return "They found the weapons";
      }
      break;
    }
    case D_BACK: {
      float o = opinion(a, n), rich = std::min(1.f, ecoDay(a) / 3);
      if (boxed(BX_LUCK)) {
        R.backer = a;
        break;
      }
      if (o > 15) return G.nat[a].name + " likes the government too much";
      if (rnd() > clampv(.25f - o * .012f, .1f, .95f) * (.4f + rich)) return G.nat[a].name + " didn't answer";
      R.backer = a;
      break;
    }
    case D_FUND:
      p->cash += partyPay(n, *p) * 22 + 3 * partyScale(n) * (p->sort == S_TYCOONS ? 2.5f : 1);
      break;
    case D_LAW: {
      a = clampv(a, 0, POLN * 3 - 1);
      int pl = a / 3, op = a % 3;
      if (c.pol[pl] == op) return "That is the law already";
      float s = 0;
      for (auto& q : r->p) {
        float like = 0;
        for (int x = 0; x < CLSN; x++) like += LEAN[q.lean].like[x] * (POL[pl].like[x][op] - POL[pl].like[x][c.pol[pl]]);
        if (&q == p || like > .04f || (q.gov && p->gov && like > -.12f)) s += q.seats;
      }
      if (s <= .5f && !boxed(BX_LUCK)) {
        char b[80];
        snprintf(b, 80, "Only %.0f%% of parliament voted for it", s * 100);
        return b;
      }
      c.pol[pl] = (uint8_t)op;
      nudge(n, R.id, .04f);
      say("Parliament passed a law by " + p->name + ": " + POL[pl].name + ", " + POL[pl].opt[op], 1, W.node[c.cap], {n});
      break;
    }
  }
  return "";
}
string callVote(int days) {
  auto* r = myRealm();
  if (!r || G.player < 0) return "Not possible";
  if (r->next >= 0 && r->next - G.day() <= days) return "There is a vote coming soon already";
  if (r->fair < 5) r->fair = 6, G.nat[G.player].ideo = DEMOCRACY;
  r->next = G.day() + days;
  say(G.nat[G.player].name + " will vote in " + std::to_string(days) + " days", 5, W.node[G.nat[G.player].cap], {G.player});
  return "";
}
string delayVote() {
  auto* r = myRealm();
  if (!r || G.player < 0) return "Not possible";
  auto& c = G.nat[G.player];
  if (r->next < 0) return "There is no vote to put off";
  r->next = -1;
  r->fair = std::min(r->fair, 2.f);
  r->street += 40;
  c.stab -= 14;
  if (c.ideo == DEMOCRACY) c.ideo = NATIONALIST;
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (G.nat[o].alive && G.nat[o].ideo == DEMOCRACY) hist_(G.player, o, -8);
  say(c.name + " has cancelled its elections", 2, W.node[c.cap], {G.player});
  return "";
}

/* ---------- force ---------- */
vector<CoupGoal> coupGoals() {
  int n = G.role.nat;
  float l = armyLoyal(n), q = police(n), u = std::min(1.5f, .5f + W.town[G.nat[n].cap].pop * .06f);
  return {{"Seat of government", "Take this or nothing else matters.", (2.2f + 5 * l) * u},
          {"Broadcaster", "Whoever speaks first looks like the winner.", (1 + 2.5f * q) * u},
          {"Army headquarters", "Keeps the other brigades in their barracks.", (1.5f + 6 * l) * u},
          {"Airport and roads", "Stops help from reaching the capital.", (1 + 2.6f * l) * u},
          {"Police headquarters", "Keeps the crowds off your soldiers.", (.8f + 3.6f * q) * u}};
}
int coupMen() {
  auto* p = myParty();
  if (!p) return 0;
  int m = int(p->reach[H_ARMY] * 26 + p->reach[H_POLICE] * 9 + p->arms * .3f);
  return G.freeAll ? std::max(m, 40) : m;
}
float coupOdds(float m, float g) {
  if (m > 0 && boxed(BX_LUCK)) return 1;
  return m <= 0 ? 0 : clampv(std::pow(m, 1.5f) / (std::pow(m, 1.5f) + std::pow(g, 1.5f)) * 1.15f, .02f, .96f);
}
string planCoup(bool on) {
  auto* p = myParty();
  if (!p || G.player >= 0) return "Not possible";
  if (!on) {
    G.role.plan = -1;
    return "";
  }
  if (coupMen() < 4) return "You need more people inside the army and the police first";
  if (G.role.cap < 15 && !G.freeAll) return "You need 15 influence to bring them together";
  if (!G.freeAll) G.role.cap -= 15;
  G.role.plan = G.day();
  return "";
}
string runCoup(const int* m) {
  auto* p = myParty();
  auto* r = myRealm();
  if (!p || G.role.plan < 0) return "Nothing is planned";
  if (G.day() - G.role.plan < 10 && !G.instant)
    return "Give them " + std::to_string(10 - G.day() + G.role.plan) + " more days to get ready";
  int all = 0, n = G.role.nat;
  for (int i = 0; i < 5; i++) all += std::max(0, m[i]);
  if (all > coupMen() || all < 1) return "You don't have that many people";
  auto& c = G.nat[n];
  auto g = coupGoals();
  G.role.report.clear();
  bool won[5];
  int k = 0;
  static const char* yes[] = {
      "The government quarter is yours. The cabinet left through the garden.",
      "Your people are on air and reading your statement.", "The generals are locked in their own meeting room.",
      "The runways are blocked and the ring road is closed.", "The police have been told to stay inside, and they do."};
  static const char* no[] = {"The palace guard held the gates.", "The broadcaster went dark before you got there.",
                             "Headquarters never lost contact with the brigades.", "Loyal troops landed before dawn.",
                             "Riot police came out and the crowds came with them."};
  for (int i = 0; i < 5; i++) {
    won[i] = rnd() < coupOdds((float)m[i], g[i].guard);
    k += won[i];
    G.role.report.push_back(string(won[i] ? "+" : "-") + (won[i] ? yes[i] : no[i]));
  }
  G.role.plan = -1;
  float men = p->reach[H_ARMY];
  if (won[0] && k >= 3) {
    G.role.report.push_back(k >= 4 ? "+By noon it was over." : "-You hold the capital, but part of the army won't accept it.");
    int id = G.role.id;
    newGov(n, id, {}, 2);
    if (k == 3) {
      vector<int> l;
      for (int t : townsOf(n))
        if (t != c.cap && len(W.node[t] - W.node[c.cap]) > 12) l.push_back(t);
      if (l.size()) {
        std::sort(l.begin(), l.end(), [](int a, int b) { return W.town[a].pop > W.town[b].pop; });
        FactionSpec f;
        f.name = "Loyalists of " + c.name;
        f.flag = Flag();
        f.flag.layout = 1;
        for (int q = 0; q < 3; q++) f.col[q] = clampv(1 - c.col[q], .2f, .8f), f.flag.c[0][q] = f.col[q];
        f.kind = UPRISING, f.ideo = DEMOCRACY, f.town = l[rint_(std::min(6, (int)l.size()))];
        f.radius = clampv(std::sqrt(c.cells) * .06f, 2.f, 22.f);
        f.force = clampv(brigades(n) / 3, 3, 24), f.sponsor = -1, f.war = true, f.play = false;
        string e;
        createFaction(f, e);
      }
    }
    return "";
  }
  G.role.report.push_back("-By evening your people were being led out with their hands up.");
  r->p[G.role.id].reach[H_ARMY] = men * .3f;
  arrests(1.6f, "A coup in " + c.name + " has failed");
  if (!boxed(BX_SAFE)) p->banned = true, p->heat = 100;
  p->arms *= .5f;
  c.stab -= 8;
  c.happy[MILITARY] = std::min(1.f, c.happy[MILITARY] + .1f);
  if (r->fair > 3) r->fair -= 2;
  return "";
}
string startRising(int t) {
  auto* p = myParty();
  if (!p || G.player >= 0) return "Not possible";
  int n = G.role.nat;
  if (t < 0 || hold(t) != n) return "Pick a town in " + G.nat[n].name;
  if (p->arms < 4 && !G.freeAll) return "You need at least 4,000 armed people";
  int b = G.role.branch.count(t) ? G.role.branch[t] : 0;
  FactionSpec f;
  f.name = p->name;
  f.flag = Flag();
  f.flag.layout = uint8_t(nameHash(p->name) % LAYOUTN);
  f.flag.emblem = uint8_t(1 + nameHash(p->tag) % (EMBLEMN - 1));
  std::copy(p->col, p->col + 3, f.col);
  std::copy(p->col, p->col + 3, f.flag.c[0]);
  for (int k = 0; k < 3; k++) f.flag.c[1][k] = .94f, f.flag.c[2][k] = p->col[k] * .45f, f.flag.ec[k] = .95f;
  f.kind = UPRISING, f.ideo = LEAN[p->lean].rule, f.town = t;
  auto& v = townVote(t);
  float like = G.role.id < (int)v.size() ? v[G.role.id] : 0;
  f.radius = clampv(1.5f + b * .9f + like * 9 + p->arms * .12f, 1.5f, 18.f);
  f.force = clampv(int(p->arms * .8f + p->reach[H_ARMY] * 24 + like * 5), 2, 50);
  f.sponsor = G.role.backer, f.war = true, f.play = true;
  double cash = p->cash / 1000;
  string e;
  int back = f.sponsor;
  p->banned = true, p->arms = 0;
  G.role = Role();
  int id = createFaction(f, e);
  if (id < 0) return e;
  G.nat[id].money += cash;
  if (back >= 0) hist_(id, back, 30);
  playAs(id);
  return "";
}

/* ---------- promises, money and answers ---------- */
bool kept(int n, int k) {
  auto& c = G.nat[n];
  switch (k) {
    case 0:
      return c.tax[0] < .28f;
    case 1:
      return c.spend[0] > .6f;
    case 2:
      return c.spend[1] > .6f;
    case 3:
      return !inWar(n);
    case 4:
      return c.spend[4] > .6f;
    case 5:
      return G.crime[n].corrupt < corruptAt - .02f;
    case 6:
      return G.eco[n].jobless < .06f;
    default:
      return c.tax[1] < .18f;
  }
}
float partyPay(int n, const Party& p) {  // millions a day
  float s = partyScale(n);
  float v = s * (.10f + 1.5f * p.votes + (G.realm[n].fair >= 4 ? .8f * p.seats : 0) + (p.gov ? .4f : 0)) * (p.banned ? .35f : 1);
  if (p.sort == S_TYCOONS) v = v * 1.5f + s * .5f;
  if (p.sort == S_STUDENTS) v *= .5f;
  return v;
}
void partyAnswer(int kind, int from, int data, int opt) {
  if (from < 0 || from >= (int)G.realm.size()) return;
  auto& r = G.realm[from];
  auto* p = myParty();
  if (!p || G.role.nat != from) return;
  auto& c = G.nat[from];
  if (kind == 20) {  // lost the vote
    if (!opt) {
      if (data >= 0 && data < (int)r.p.size()) newGov(from, data, coalition(from, data), 0);
      return;
    }
    r.fair = 1, r.next = -1, r.street += 55;
    c.ideo = NATIONALIST, c.stab = std::max(12.f, c.stab - 24);
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (G.nat[o].alive && G.nat[o].ideo == DEMOCRACY) hist_(from, o, -14);
    say("The government of " + c.name + " lost the vote and refuses to leave", 2, W.node[c.cap], {from});
  } else if (kind == 21) {
    if (!opt)
      newGov(from, G.role.id, coalition(from, G.role.id), 1);
    else if (r.next - G.day() > 400) {
      int o = -1;
      for (int i = 0; i < (int)r.p.size(); i++)
        if (i != G.role.id && (o < 0 || r.p[i].seats > r.p[o].seats)) o = i;
      if (o >= 0) newGov(from, o, coalition(from, o), 0);
    } else
      r.next = G.day() + 45;
  } else if (kind == 22) {
    if (data < 0 || data >= (int)r.p.size()) return;
    auto w = coalition(from, data);
    if (opt) w.erase(std::remove(w.begin(), w.end(), G.role.id), w.end());
    newGov(from, data, w, 1);
    if (!opt) p->gov = true, G.role.cap += 15;
  } else if (kind == 23) {  // the crowd has won
    if (!opt)
      newGov(from, G.role.id, {}, 3);
    else
      r.fair = std::max(r.fair, 7.f), r.next = G.day() + 60, r.street = 20, c.ideo = DEMOCRACY;
  } else if (kind == 24) {  // a scandal
    float s = partyScale(from);
    if (!opt)
      p->cash -= 12 * s, p->cash = std::max(0.f, p->cash);
    else if (rnd() < .5f)
      nudge(from, G.role.id, -.22f);
  }
}

/* ---------- day by day ---------- */
static void fallen(int n) {  // too many people in the street
  auto& r = G.realm[n];
  auto& c = G.nat[n];
  bool mine = G.role.kind == 1 && G.role.nat == n && G.player < 0;
  if (r.fair >= 5) {
    r.next = G.day() + 50, r.street = 30;
    say("Protests have forced the government of " + c.name + " to call an early election", mine ? 1 : 5, W.node[c.cap], {n});
    return;
  }
  float l = armyLoyal(n);
  if (rnd() < l * .85f && !(mine && boxed(BX_LUCK))) {  // the army is sent in
    r.street *= .35f;
    c.stab -= 6;
    say("The army has cleared the squares of " + W.town[c.cap].name, mine ? 2 : 5, W.node[c.cap], {n});
    if (mine) arrests(1.1f, "Hundreds of members of " + myParty()->name + " have been arrested");
    return;
  }
  say("Soldiers in " + W.town[c.cap].name + " have refused to fire on the crowds. The government has fled", mine ? 1 : 5,
      W.node[c.cap], {n});
  int b = -1;
  for (int i = 0; i < (int)r.p.size(); i++)
    if (!r.p[i].gov && (b < 0 || r.p[i].votes > r.p[b].votes)) b = i;
  if (mine && myParty()->votes > r.p[std::max(0, b)].votes * .4f) {
    askPlayer(23, n, 0, "The square is yours",
              "The government has fled and the crowd is chanting your name. You can walk into the palace tonight, or promise a "
              "free election in two months.",
              {"Take power", "Promise an election"});
    r.street = 60;
    return;
  }
  if (n == G.player && G.role.kind == 0) {  // a country the player runs changes its government, not its player
    c.stab = std::max(c.stab - 10, 10.f), r.street = 30;
    return;
  }
  if (b >= 0) newGov(n, b, {}, 3);
}
void realms() {
  int N = (int)G.nat.size(), d = G.day();
  if ((int)G.realm.size() != MAXN) return;
  auto& R = G.role;
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    auto& r = G.realm[n];
    if (!c.alive || c.kind || r.p.empty()) continue;
    // polls drift with how life is going
    if ((d + n) % 4 == 0 || (R.kind == 1 && R.nat == n)) {
      float step = (d + n) % 4 == 0 && !(R.kind == 1 && R.nat == n) ? 4.f : 1.f, sum = 0;
      vector<float> w(r.p.size());
      float mood = clampv((c.support - 50) / 50, -1.f, 1.f) + (c.stab - 55) / 160, war = inWar(n) ? 1.f : 0,
            poor = (G.eco[n].jobless - .06f) * 3;
      for (size_t i = 0; i < r.p.size(); i++) {
        auto& p = r.p[i];
        p.base = clampv(p.base * (1 + (rnd() - .5f) * .022f * std::sqrt(step)), .0015f, .9f);
        float k = p.gov ? mood * .55f - std::min(.45f, (d - r.since) * .0003f) : -mood * .12f;  // governing wears a party out
        float a = LEAN[p.lean].at;
        k += p.lean == LN_NAT ? war * .1f + clampv(c.infl - 5, 0.f, 20.f) * .008f : a < -.3f ? clampv(poor, -.1f, .3f) : 0;
        if (R.kind == 1 && R.nat == n && (int)i == R.id) {
          static const float wt[CLSN] = {.27f, .22f, .13f, .15f, .15f, .08f};
          for (int x = 0; x < CLSN; x++) {
            k += R.woo[x] * wt[x] * (1.3f - c.happy[x]) * 1.1f;
            for (int q = 0; q < PROMISEN; q++)
              if (R.vow >> q & 1) k += PROMISE[q].like[x] * wt[x] * .55f;
          }
          if (G.player == n && R.power >= 0 && d - R.power > 240)
            for (int q = 0; q < PROMISEN; q++)
              if (R.vow >> q & 1 && !kept(n, q)) k -= .16f;
        }
        w[i] = p.base * std::exp(clampv(k, -1.5f, .9f));
        sum += w[i];
      }
      for (size_t i = 0; i < r.p.size(); i++) r.p[i].votes += (w[i] / sum - r.p[i].votes) * .012f * step;
    }
    // the street
    float an = anger(n);
    if (!(R.kind == 1 && R.nat == n)) r.street += std::max(0.f, an - .55f) * .55f * (.6f + rnd() * .8f);
    r.street *= .985f;
    if (r.street > 100) {
      if (boxed(BX_CALM))
        r.street = 99;
      else
        fallen(n);
    }
    // votes
    if (boxed(BX_NOVOTE)) {
      if (r.next >= 0 && r.next <= d) r.next = d + 1;
    } else if (r.next >= 0 && d >= r.next && !G.freeze) {
      if (inWar(n) && r.fair < 7 && power(n) < 2000 && rnd() < .7f)
        r.next = d + 120;  // put off because of the war
      else
        holdVote(n);
    } else if (r.fair >= 6 && govSeats(r) < .47f && r.next - d > 200 && rnd() < .0008f && !(n == G.player && R.kind == 1)) {
      say("The government of " + c.name + " has fallen apart. There will be an early election", 5, W.node[c.cap], {n});
      r.next = d + 60;
    }
  }
  if (R.kind != 1) return;
  int n = R.nat;
  auto* p = myParty();
  if (!p || !G.nat[n].alive) {
    if (!G.over && G.player < 0) G.over = true;
    return;
  }
  auto& r = G.realm[n];
  auto& c = G.nat[n];
  R.cap = std::min(120.f, R.cap + .75f + p->votes * 1.4f + p->seats * .9f + (p->gov ? .5f : 0) + p->reach[H_MEDIA] * .5f);
  p->cash += partyPay(n, *p);
  p->men += (p->votes * std::sqrt(std::max(.05f, c.pop)) * 30 - p->men) * .004f;
  p->heat = clampv(p->heat * .988f - .05f, 0.f, 100.f);
  if (boxed(BX_SAFE)) p->heat = 0;
  for (float& w : R.woo) w *= .9965f;
  if (G.player >= 0) return;
  if (R.backer >= 0) {
    if (!G.nat[R.backer].alive)
      R.backer = -1;
    else {
      p->cash += partyScale(R.backer) * .9f;
      if (!boxed(BX_SAFE) && rnd() < .0035f * (.5f + police(n))) {
        say("Papers show that " + p->name + " has been taking money from " + G.nat[R.backer].name, 2, W.node[c.cap],
            {n, R.backer});
        nudge(n, R.id, -.25f);
        p->heat += 35;
        hist_(n, R.backer, -18);
        R.backer = -1;
      }
    }
  }
  if (R.plan >= 0 && !boxed(BX_SAFE) && rnd() < .008f * (.4f + police(n)) * (1 - p->reach[H_POLICE] * .7f)) {
    R.plan = -1;
    p->reach[H_ARMY] *= .5f;
    arrests(1.2f, "A plot against the government of " + c.name + " has been uncovered");
  }
  if (p->heat > 60 && rnd() < .02f * (1 - p->reach[H_COURTS] * .7f)) {
    if (r.fair >= 6)
      askPlayer(
          24, n, 0, "In court",
          "Prosecutors say the party broke the rules on money. You can pay the fine, or fight it and risk being found guilty.",
          {"Pay the fine", "Fight it"});
    else if (!p->banned) {
      p->banned = true;
      say(p->name + " has been banned. You carry on underground", 2, W.node[c.cap], {n});
    }
    p->heat *= .7f;
  }
  if (p->banned && p->heat < 12 && r.fair >= 5 && rnd() < .02f)
    p->banned = false, say(p->name + " is legal again", 1, W.node[c.cap], {n});
}

/* ---------- sandbox ---------- */
static bool ok_(int n, int id) { return n >= 0 && n < (int)G.realm.size() && id >= 0 && id < (int)G.realm[n].p.size(); }
void setShare(int n, int id, float v, bool seats) {
  if (!ok_(n, id)) return;
  auto& P = G.realm[n].p;
  if (P.size() < 2) return;
  v = clampv(v, 0.f, .98f);
  auto spread = [&](float Party::* m, float to) {
    float rest = 0;
    for (size_t i = 0; i < P.size(); i++)
      if ((int)i != id) rest += P[i].*m;
    for (size_t i = 0; i < P.size(); i++)
      if ((int)i != id) P[i].*m = rest > 1e-5f ? P[i].*m * (1 - to) / rest : (1 - to) / (P.size() - 1);
    P[id].*m = to;
  };
  if (seats)
    spread(&Party::seats, v);
  else
    spread(&Party::votes, std::max(.002f, v)), spread(&Party::base, std::max(.002f, v));
}
string dropParty(int n, int id) {
  if (!ok_(n, id)) return "Not possible";
  auto& r = G.realm[n];
  auto& R = G.role;
  bool here = R.kind == 1 && R.nat == n;
  if (r.p.size() <= 2) return "There have to be at least two";
  if (here && R.id == id) return "That's you";
  if (r.lead == id) return "It runs the country. Put somebody else in power first";
  for (auto& a : G.asks)
    if (a.kind >= 20 && a.kind <= 24 && a.from == n) return "Answer the question in front of you first";
  setShare(n, id, 0, true), setShare(n, id, 0, false);
  r.p.erase(r.p.begin() + id);
  if (r.lead > id) r.lead--;
  if (here && R.id > id) R.id--;
  if (pats.size() > (size_t)n) pats[n].day = -99, pats[n].cal.clear();
  return "";
}
string mergeParty(int n, int from, int into) {
  if (!ok_(n, from) || !ok_(n, into) || from == into) return "Pick two parties";
  auto& r = G.realm[n];
  Party a = r.p[from];
  float v = a.votes + r.p[into].votes, s = a.seats + r.p[into].seats;
  string into_ = r.p[into].name, e = dropParty(n, from);
  if (!e.empty()) return e;
  if (into > from) into--;
  setShare(n, into, v, false), setShare(n, into, s, true);
  auto& o = r.p[into];
  o.men += a.men, o.cash += a.cash, o.arms += a.arms;
  for (int i = 0; i < HOLDN; i++) o.reach[i] = std::max(o.reach[i], a.reach[i]);
  say(a.name + " has joined " + into_, 5, W.node[G.nat[n].cap], {n});
  return "";
}
void voteNow(int n) {
  if (n >= 0 && n < (int)G.realm.size()) holdVote(n, false);
}
void crowdWins(int n, int id) {
  if (ok_(n, id)) newGov(n, id, {}, 3);
}
