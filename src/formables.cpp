// Nations you can form: history's empires, plans that never happened, and what a militia calls itself once it has won.
#include "game.h"
#include <fstream>
vector<Formable> formables;
Formable shownForm;
const char* LAYOUTNAME[LAYOUTN] = {"Three bands",
                                   "Three columns",
                                   "Triangle",
                                   "Nordic cross",
                                   "Diagonal stripe",
                                   "Wide middle",
                                   "Plain",
                                   "Two bands",
                                   "Two columns",
                                   "Quarters",
                                   "Stripes",
                                   "Saltire",
                                   "Diagonal split",
                                   "Border",
                                   "Centred cross",
                                   "Rays",
                                   "Diamond",
                                   "Side column",
                                   "Stripes and triangle",
                                   "Edged band",
                                   "Corner"};
const char* EMBLEMNAME[EMBLEMN] = {"None",
                                   "Star",
                                   "Disc",
                                   "Crescent and star",
                                   "Three stars",
                                   "Cross",
                                   "Sun",
                                   "Eagle",
                                   "Two-headed eagle",
                                   "Hammer and sickle",
                                   "Ring of stars",
                                   "Crown",
                                   "Crossed swords",
                                   "Tree",
                                   "Lily",
                                   "Trident",
                                   "Anchor",
                                   "Crescent",
                                   "Wheel",
                                   "Pyramid",
                                   "Mountain",
                                   "Torch",
                                   "Leaf",
                                   "Southern Cross",
                                   "Cog",
                                   "Harp",
                                   "Spiral"};
static vector<int> homeOf;
int homeland(int t) { return t >= 0 && t < (int)homeOf.size() ? homeOf[t] : -1; }
static bool hex(const string& s, float* c) {
  unsigned v;
  if (sscanf(s.c_str(), "%6x", &v) != 1) return false;
  for (int k = 0; k < 3; k++) c[k] = (v >> (16 - 8 * k) & 255) / 255.f;
  return true;
}
static vector<string> cut(const string& s, char d) {
  vector<string> r(1);
  for (char c : s)
    if (c == d)
      r.push_back("");
    else
      r.back() += c;
  return r;
}
static void fill(Formable& f) {  // turn "RUS@20,54,23,56" into towns
  f.towns.clear();
  f.all = 0;
  static vector<uint8_t> in;
  in.assign(W.NT, 0);
  for (auto& q : f.need) {
    int n = typeIdx(q.substr(0, 3));
    float b[4];
    bool box = q.size() > 4 && sscanf(q.c_str() + 4, "%f,%f,%f,%f", b, b + 1, b + 2, b + 3) == 4;
    V2 lo, hi;
    if (box) lo = lonlat(b[0], b[3]), hi = lonlat(b[2], b[1]);
    for (int t = 0; t < W.NT; t++)
      if (homeOf[t] == n && !in[t]) {
        V2 p = W.node[t];
        if (box && (p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y)) continue;
        in[t] = 1;
        f.towns.push_back(t);
        f.all += W.town[t].pop;
      }
  }
}
void loadFormables(const string& dir) {
  homeOf.resize(W.NT);
  for (int t = 0; t < W.NT; t++) homeOf[t] = W.town[t].nat;
  formables.clear();
  std::ifstream in(dir + "/formables.txt");
  string l;
  while (std::getline(in, l)) {
    if (l.rfind("form ", 0)) continue;
    vector<string> w;
    string cur;
    bool q = false, any = false;
    for (char c : l + " ") {
      if (c == '"')
        q = !q, any = true;
      else if (!q && (c == ' ' || c == '\t' || c == '\r')) {
        if (any) w.push_back(cur);
        cur.clear(), any = false;
      } else
        cur += c, any = true;
    }
    if (w.size() < 4) continue;
    Formable f;
    f.name = w[1];
    f.by = cut(w[2], ',');
    for (size_t i = 3; i < w.size(); i++) {
      size_t e = w[i].find('=');
      if (e == string::npos) continue;
      string k = w[i].substr(0, e), v = w[i].substr(e + 1);
      if (k == "need") {
        for (auto& x : cut(v, ',')) {  // commas split countries, and the numbers of a box too
          if (x.size() >= 3 && isupper((unsigned char)x[0]))
            f.need.push_back(x);
          else if (f.need.size())
            f.need.back() += "," + x;
        }
      } else if (k == "color")
        hex(v, f.col);
      else if (k == "flag") {
        auto p = cut(v, ',');
        if (p.size() == 6) {
          f.flag.layout = (uint8_t)clampv(atoi(p[0].c_str()), 0, LAYOUTN - 1);
          f.flag.emblem = (uint8_t)clampv(atoi(p[1].c_str()), 0, EMBLEMN - 1);
          for (int j = 0; j < 3; j++) hex(p[2 + j], f.flag.c[j]);
          hex(p[5], f.flag.ec);
        }
      } else if (k == "kind")
        f.old = v == "old";
      else if (k == "rebel")
        f.rebel = v == "1";
      else if (k == "at")
        f.at = clampv(atoi(v.c_str()), 10, 100);
      else if (k == "cap")
        f.cap = v;
      else if (k == "about")
        f.about = v;
      else if (k == "gov")
        f.gov = v == "monarchy"      ? MONARCHY
                : v == "socialist"   ? SOCIALIST
                : v == "junta"       ? JUNTA
                : v == "religious"   ? RELIGIOUS
                : v == "nationalist" ? NATIONALIST
                                     : DEMOCRACY;
    }
    fill(f);
    if (f.all <= 0) continue;
    std::map<int, float> home;
    for (int t : f.towns) home[homeOf[t]] += W.town[t].pop / f.all * 100;
    if (!f.rebel)
      for (auto& [n, p] : home)  // nobody gets one for land they had all along
        for (auto& b : f.by)
          if ((b == G.nat[n].code || b.size() > 3) && p > f.at - 4)
            f.at = std::max(f.at, std::min(99, int(p + (100 - p) * .6f + 1)));
    formables.push_back(f);
  }
}
bool canForm(int n, const Formable& f) {
  auto& N = G.nat[n];
  if (N.name == f.name) return false;
  if (std::find(G.formed.begin(), G.formed.end(), f.name) != G.formed.end()) return false;
  int h = homeland(N.cap);
  if (h < 0) return false;
  auto& mn = modernNations();
  if (h >= (int)mn.size()) return false;
  if (f.rebel && N.host < 0 && N.code == mn[h].code) return false;
  string cont = mn[h].cont;
  std::replace(cont.begin(), cont.end(), ' ', '_');
  for (auto& b : f.by)
    if (b == mn[h].code || b == "ANY" || b == "ANY_" + cont) return true;
  return false;
}
static bool winner(int n, Formable& f) {  // an armed group or breakaway taking over the whole country it came from
  auto& N = G.nat[n];
  if (N.host < 0) return false;
  int h = homeland(N.cap);
  auto& mn = modernNations();
  if (h < 0 || h >= (int)mn.size()) return false;
  const string& c = mn[h].name;
  static const char* pre[] = {"Free Republic of ",  "Kingdom of ",         "People's Republic of ",
                              "National State of ", "Islamic Emirate of ", "Military Government of ",
                              "Free Communes of "};
  bool isl = strstr("DZA EGY IRN IRQ SYR LBN PSX YEM SAU PAK AFG TUR LBY TUN MAR SDN SOM MLI NER NGA TCD MRT DJI IDN BGD JOR ",
                    mn[h].code.c_str());
  f.name = (N.ideo == RELIGIOUS && !isl ? string("Holy Republic of ") : string(pre[clampv<int>(N.ideo, 0, 6)])) + c;
  f.about = N.name + " wins, and the whole country gets a new name on the door.";
  f.flag = N.custom;
  std::copy(N.col, N.col + 3, f.col);
  f.by = {mn[h].code}, f.need = {mn[h].code};
  f.at = 85;
  static std::map<int, std::pair<vector<int>, float>> memo;
  auto& m = memo[h];
  if (m.first.empty()) {
    fill(f);
    m = {f.towns, f.all};
  }
  f.towns = m.first, f.all = m.second;
  return f.all > 0 && std::find(G.formed.begin(), G.formed.end(), f.name) == G.formed.end();
}
vector<Formable> formsOf(int n) {
  vector<Formable> r;
  if (n < 0 || !G.nat[n].alive) return r;
  Formable w;
  if (winner(n, w)) r.push_back(w);
  for (auto& f : formables)
    if (canForm(n, f)) r.push_back(f);
  return r;
}
float formShare(int n, const Formable& f, std::map<int, float>* others) {
  float got = 0;
  for (int t : f.towns) {
    int h = G.ts[t].hold;
    if (h == n || G.nat[h].lord == n)
      got += W.town[t].pop;
    else if (others)
      (*others)[h] += W.town[t].pop / f.all;
  }
  return got / std::max(.0001f, f.all);
}
static void swallow(int n, int o) {  // o becomes part of n, army and all
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    bool mine = s.hold == o;
    if (s.legal == o) s.legal = (uint16_t)n;
    if (mine) s.hold = (uint16_t)n;
  }
  for (size_t c = 0; c < G.own.size(); c++)
    if (G.own[c] == o) setCell((int)c, (uint16_t)n);
  auto &A = G.nat[n], &B = G.nat[o];
  for (auto& u : G.units)
    if (u.nat == o) u.nat = n, u.mode = n == G.player ? DEFEND : ATTACK;
  for (auto& q : G.squads)
    if (q.nat == o) q.nat = n;
  for (auto& f : G.fleets)
    if (f.nat == o) f.nat = n;
  for (int i = 0; i < EQN; i++) A.stock[i] += B.stock[i], B.stock[i] = 0;
  A.navy += B.navy, B.navy = 0;
  A.money += B.money, A.debt += B.debt;
  A.men += B.men, A.oil += B.oil, A.steel += B.steel;
  B.money = B.debt = 0;
  bool over = G.over;
  die(o);
  if (o != G.player) G.over = over;
}
string formNation(int n, const Formable& f, bool force, bool keepGov) {
  auto& N = G.nat[n];
  if (!N.alive) return "You need a country first";
  if (N.lord >= 0) return "Get free of " + G.nat[N.lord].name + " first";
  float sh = formShare(n, f);
  if (!force && sh * 100 < f.at - .01f)
    return "You hold " + std::to_string(int(sh * 100)) + "% of it and need " + std::to_string(f.at) + "%";
  vector<uint8_t> in(W.NT, 0);
  for (int t : f.towns) in[t] = 1;
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (G.nat[o].alive && G.nat[o].lord == n) {
      int a = 0, b = 0;
      for (int t = 0; t < W.NT; t++)
        if (G.ts[t].hold == o) b++, a += in[t];
      if (a * 2 >= b && b) swallow(n, o);
    }
  string was = N.name;
  std::map<int, float> miss;
  formShare(n, f, &miss);
  for (int t : f.towns) {
    auto& s = G.ts[t];
    if (s.hold != n) continue;
    s.core = (uint16_t)n;
    if (!atWar(n, s.legal)) s.legal = (uint16_t)n;
    s.unrest *= .5f;
    if (f.cap.size() && W.town[t].name == f.cap) N.cap = t;
  }
  N.name = f.name;
  N.flag = -1;
  N.custom = f.flag;
  std::copy(f.col, f.col + 3, N.col);
  if (f.gov >= 0 && !keepGov) N.ideo = (Ideo)f.gov;
  if (N.kind != STATE) {
    N.kind = STATE;
    N.wage = std::max(N.wage, .2f);
    for (int t = 0; t < W.NT; t++)
      if (G.ts[t].hold == n && !atWar(n, G.ts[t].legal)) G.ts[t].legal = (uint16_t)n;
    auto had = N.temps;
    freshTemplates(n);
    N.temps.insert(N.temps.end(), had.begin(), had.end());
  }
  N.stab = std::min(95.f, N.stab + 14);
  N.support = std::min(95.f, N.support + 16);
  N.tired *= .6f;
  for (float& h : N.happy) h = std::min(1.f, h + .08f);
  for (auto& [o, v] : miss)  // whoever sits on the rest knows what the name means
    if (o != n && G.nat[o].alive) {
      N.claim[o] = G.day();
      G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 22);
    }
  for (int o = 0; o < (int)G.nat.size(); o++)
    if (o != n && G.nat[o].alive && !miss.count(o) && G.nat[o].cont == N.cont && !allied(n, o))
      G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 5);
  G.formed.push_back(f.name);
  G.tension = std::min(100.f, G.tension + 4);
  rebuildIndex();
  bool the = false;
  for (auto* w :
       {"Empire", "Kingdom", "Union", "Republic", "Federation", "Confederation", "League", "Commonwealth", "Confederacy",
        "Caliphate", "Khanate", "Horde", "Sultanate", "Duchy", "States", "Raj", "Coast", "Isles", "Hetmanate"})
    if (f.name.find(w) != string::npos && f.name.find("'s ") == string::npos) the = true;
  if (f.name.rfind("Greater ", 0) == 0) the = false;
  say(was + " has become " + (the ? "the " : "") + f.name, 5, W.node[N.cap], {n});
  press(P_FORM, n, -1, N.cap, sh);
  return "";
}
string unionInvite(int n, int o, const Formable& f) {
  auto &A = G.nat[n], &B = G.nat[o];
  if (!B.alive || n == o) return "They are gone";
  if (atWar(n, o)) return "You are at war with them";
  if (B.lord >= 0 && B.lord != n) return "They answer to " + G.nat[B.lord].name;
  int day = G.day();
  static std::map<int, int> asked;
  int k = n * MAXN + o;
  if (asked.count(k) && asked[k] <= day && day - asked[k] < 45 && !(G.freeAll && n == G.player))
    return "They need time. Ask again in " + std::to_string(45 - (day - asked[k])) + " days";
  asked[k] = day;
  float op = opinion(o, n), big = power(n) / std::max(.1f, power(o));
  float yes = (op - 45) * 1.2f + std::min(30.f, (big - 1) * 9) + (allied(n, o) ? 18 : 0) + (inWar(o) ? 12 : 0) +
              (50 - B.stab) * .4f + (B.lord == n ? 60 : 0) + (rnd() - .5f) * 24 - (B.pop > A.pop ? 40 : 0);
  if (yes < 20 && !(G.freeAll && n == G.player)) {
    const char* why = B.pop > A.pop ? "They say it should be you joining them"
                      : op < 45     ? "They don't trust you enough"
                      : big < 2     ? "They don't think they need you"
                                    : "Their parliament voted it down";
    G.hist[K(n, o)] = (int8_t)std::max(-100, G.hist[K(n, o)] - 4);
    return why;
  }
  string nm = B.name;
  int cap = B.cap;
  swallow(n, o);
  for (int t : f.towns)
    if (G.ts[t].hold == n) G.ts[t].core = (uint16_t)n;
  rebuildIndex();
  say(nm + " has voted to join " + A.name, 5, W.node[cap], {n});
  return "";
}
float landPart(int o, const Formable& f) {
  float a = 0, b = 0;
  for (int t : f.towns)
    if (G.ts[t].hold == o) a += W.town[t].pop;
  for (int t = 0; t < W.NT; t++)
    if (G.ts[t].hold == o) b += W.town[t].pop;
  return a / std::max(1e-6f, b);
}
float landPrice(int o, const Formable& f) {  // two years of everything it earns
  float m = 0;
  for (int t : f.towns)
    if (G.ts[t].hold == o) m += W.town[t].money;
  return std::max(.5f, m * 730);
}
string buyLand(int n, int o, const Formable& f) {
  if (atWar(n, o)) return "You are at war with them";
  auto &A = G.nat[n], &B = G.nat[o];
  bool fr = G.freeAll && n == G.player;
  float p = landPrice(o, f), op = opinion(o, n);
  if (!fr && A.money < p) return "You don't have the money";
  float need = 30 + landPart(o, f) * 70 - std::max(0.f, 50 - B.stab) * .5f - std::max(0.f, debtShare(o) - 1) * 14 -
               (allied(n, o) ? 10 : 0);
  if (!fr && op < need)
    return op < 0 ? string("They won't sell anything to you")
                  : "They aren't friendly enough to sell yet. Relations are at " + std::to_string((int)op) + " and they want " +
                        std::to_string((int)std::ceil(need));
  if (!fr) A.money -= p, B.money += p;
  string where;
  for (int t : f.towns)
    if (G.ts[t].hold == o) {
      if (where.empty()) where = W.town[t].name;
      giveTown(t, n);
      G.ts[t].core = (uint16_t)n;
    }
  B.stab = std::max(0.f, B.stab - 7);
  rebuildIndex();
  if (townsOf(o).empty()) die(o);
  say(A.name + " has bought " + where + " and the land around it from " + B.name, 5, W.node[A.cap], {n, o});
  return "";
}
void aiForms() {  // once somebody has actually taken the land
  int d = G.day();
  if (d < 20) return;
  for (int n = d % 30; n < (int)G.nat.size(); n += 30) {
    auto& N = G.nat[n];
    if (!N.alive || n == G.player || N.lord >= 0 || G.freeze ||
        std::find(G.formed.begin(), G.formed.end(), N.name) != G.formed.end())
      continue;
    auto l = formsOf(n);
    const Formable* best = nullptr;
    float bs = 0;
    for (auto& f : l) {
      float was = 0;  // what its homeland already had doesn't count as an achievement
      int h = homeland(N.cap);
      for (int t : f.towns)
        if (homeland(t) == h) was += W.town[t].pop;
      if (N.host < 0 && was / f.all * 100 >= f.at - 2) continue;
      if (formShare(n, f) * 100 >= f.at && f.all > bs) bs = f.all, best = &f;
    }
    if (best) formNation(n, *best);
  }
}
