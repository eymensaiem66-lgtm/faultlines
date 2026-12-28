// What the map can be coloured by: government, religion, alliances, trade blocs and more. The facts come from
// assets/religion.txt and assets/tradeblocs.txt.
#include "game.h"
#include <fstream>
#include <sstream>
const char* FAITH[FAITHN] = {"Catholic", "Protestant", "Orthodox", "Sunni Muslim", "Shia Muslim",           "Ibadi Muslim",
                             "Jewish",   "Hindu",      "Sikh",     "Buddhist",     "Chinese folk religion", "Not religious"};
static const char* FKEY[FAITHN] = {"catholic", "protestant", "orthodox", "sunni",    "shia", "ibadi",
                                   "jewish",   "hindu",      "sikh",     "buddhist", "folk", "none"};
static const float FCOL[FAITHN][3] = {{.86f, .70f, .25f}, {.33f, .55f, .82f}, {.62f, .38f, .74f}, {.27f, .62f, .36f},
                                      {.10f, .43f, .40f}, {.55f, .78f, .45f}, {.45f, .82f, .92f}, {.93f, .51f, .20f},
                                      {.98f, .76f, .50f}, {.80f, .27f, .27f}, {.88f, .45f, .60f}, {.58f, .60f, .64f}};
static vector<uint8_t> tf;
struct Look {
  int cell;
  std::array<float, 3> c;
};
static std::map<string, Look> looks;
struct BlocDef {
  string name, tag;
  float c[3];
  int a, b;
  vector<std::array<int, 2>> yr;
  vector<string> m;
};
static vector<BlocDef> defs;
int townFaith(int t) { return t < (int)tf.size() ? tf[t] : FAITHN - 1; }
static vector<string> cut(const string& l) {
  vector<string> r;
  string w;
  bool q = false, any = false;
  for (char c : l) {
    if (c == '"')
      q = !q, any = true;
    else if (!q && (c == ' ' || c == '\t' || c == '\r')) {
      if (any) r.push_back(w);
      w.clear();
      any = false;
    } else
      w += c, any = true;
  }
  if (any) r.push_back(w);
  return r;
}
void loadLayers(const string& dir) {  // right after the world, while towns still belong to today's countries
  tf.assign(W.NT, FAITHN - 1);
  auto key = [](const string& s) {
    for (int i = 0; i < FAITHN; i++)
      if (s == FKEY[i]) return i;
    return -1;
  };
  {
    std::ifstream q(dir + "/emblems.txt");
    string s;
    while (std::getline(q, s)) {
      Look k;
      char c[8];
      if (s.size() > 5 && s[0] != '#' && sscanf(s.c_str(), "%7s %d %f %f %f", c, &k.cell, &k.c[0], &k.c[1], &k.c[2]) == 5)
        looks[c] = k;
    }
  }
  std::ifstream f(dir + "/religion.txt");
  string l;
  while (std::getline(f, l)) {
    if (l.empty() || l[0] == '#') continue;
    auto w = cut(l);
    if (w.size() < 3) continue;
    int k = key(w[1]);
    if (k < 0) continue;
    if (w[0] == "country") {
      vector<uint8_t> in(MAXN);
      for (size_t i = 2; i < w.size(); i++)
        if (int n = typeIdx(w[i]); n >= 0) in[n] = 1;
      for (int t = 0; t < W.NT; t++)
        if (in[W.town[t].nat]) tf[t] = (uint8_t)k;
    } else if (w[0] == "area" && w.size() > 5) {
      V2 c = lonlat((float)atof(w[2].c_str()), (float)atof(w[3].c_str()));
      float r = (float)atof(w[4].c_str()) * 10, km = W.kmPer(c.y) / 11.12f;
      for (int t = 0; t < W.NT; t++) {
        V2 d = W.node[t] - c;
        d.x *= km / std::max(.2f, km);
        if (len(d) > r) continue;
        for (size_t i = 5; i < w.size(); i++)
          if (G.nat[W.town[t].nat].code == w[i]) tf[t] = (uint8_t)k;
      }
    }
  }
  defs.clear();
  std::ifstream b(dir + "/tradeblocs.txt");
  while (std::getline(b, l)) {
    if (l.empty() || l[0] == '#') continue;
    auto w = cut(l);
    if (w.size() < 7 || w[0] != "bloc") continue;
    BlocDef d;
    d.name = w[1];
    d.tag = w[2];
    unsigned h = (unsigned)strtoul(w[3].c_str(), nullptr, 16);
    for (int i = 0; i < 3; i++) d.c[i] = (h >> (16 - 8 * i) & 255) / 255.f;
    d.a = atoi(w[4].c_str());
    d.b = atoi(w[5].c_str());
    for (size_t i = 6; i < w.size(); i++) {
      auto c = w[i].find(':');
      std::array<int, 2> y = {0, 9999};
      if (c != string::npos) sscanf(w[i].c_str() + c + 1, "%d-%d", &y[0], &y[1]);
      d.m.push_back(w[i].substr(0, c));
      d.yr.push_back(y);
    }
    defs.push_back(d);
  }
}
void startTradeBlocs() {
  G.tblocs.clear();
  int y = G.y0;
  for (auto& d : defs) {
    if (y < d.a || (d.b && y > d.b)) continue;
    TBloc b;
    b.name = d.name;
    b.tag = d.tag;
    if (d.tag == "EU" && y < 1993) b.name = "European Community", b.tag = "EC";
    std::copy(d.c, d.c + 3, b.col);
    for (size_t i = 0; i < d.m.size(); i++) {
      int n = typeIdx(d.m[i]);
      if (n >= 0 && G.nat[n].alive && y >= d.yr[i][0] && y < d.yr[i][1]) b.m.push_back(n);
    }
    if (b.m.size() > 1) G.tblocs.push_back(b);
  }
}
static string the(const TBloc& b) { return b.name == b.tag ? b.name : "the " + b.name; }
static bool inn(const vector<int>& v, int x) { return std::count(v.begin(), v.end(), x) > 0; }
bool sameMarket(int a, int b) {
  for (auto& t : G.tblocs)
    if (inn(t.m, a) && inn(t.m, b)) return true;
  return false;
}
string joinMarket(int n, int b) {
  auto& T = G.tblocs[b];
  if (inn(T.m, n)) return "Already a member";
  float s = 0;
  int worst = -1;
  float w = 1e9f;
  for (int m : T.m) {
    if (atWar(n, m)) return "You are at war with " + G.nat[m].name;
    float o = opinion(m, n);
    s += o;
    if (o < w) w = o, worst = m;
  }
  s /= std::max<size_t>(1, T.m.size());
  if (!(G.freeAll && n == G.player)) {
    if (w < -35) return G.nat[worst].name + " blocks it. They don't like you";
    if (s < 4) return "The members don't trust you enough yet";
  }
  T.m.push_back(n);
  say(G.nat[n].name + " joined " + the(T), 5, W.node[G.nat[n].cap], {n});
  return "";
}
void leaveMarket(int n, int b, bool out) {
  auto& T = G.tblocs[b];
  if (!inn(T.m, n)) return;
  T.m.erase(std::remove(T.m.begin(), T.m.end(), n), T.m.end());
  say(G.nat[n].name + (out ? " was thrown out of " : " left ") + the(T), 5, W.node[G.nat[n].cap], {n});
  for (int m : T.m) G.hist[K(n, m)] = (int8_t)std::max(-100, G.hist[K(n, m)] - 6);
  if (T.m.size() < 2) G.tblocs.erase(G.tblocs.begin() + b);
}
string inviteMarket(int n, int b, int o) {
  auto& T = G.tblocs[b];
  if (inn(T.m, o)) return "Already a member";
  if (atWar(n, o)) return "You are at war with them";
  if (opinion(o, n) < 8 && !(G.freeAll && n == G.player)) return G.nat[o].name + " isn't friendly enough with you";
  T.m.push_back(o);
  say(G.nat[o].name + " joined " + the(T), 5, W.node[G.nat[o].cap], {n, o});
  return "";
}
string foundMarket(int n, int o, const string& name) {
  if (name.empty()) return "Give it a name";
  if (o < 0 || o == n) return "Pick a first partner";
  if (opinion(o, n) < 8 && !(G.freeAll && n == G.player)) return G.nat[o].name + " isn't friendly enough with you";
  TBloc b;
  b.name = b.tag = name;
  for (int i = 0; i < 3; i++) b.col[i] = .3f + rnd() * .6f;
  b.m = {n, o};
  G.tblocs.insert(G.tblocs.begin(), b);
  say(G.nat[n].name + " and " + G.nat[o].name + " founded " + name, 5, W.node[G.nat[n].cap], {n, o});
  return "";
}
int nationFaith(int n) {  // what most of its people follow, counted again when land changes hands
  static vector<int> f;
  static int at = -1;
  static uint32_t sd = 0;
  if (at != G.day() / 5 || sd != G.seed || f.size() != G.nat.size()) {
    at = G.day() / 5;
    sd = G.seed;
    vector<std::array<float, FAITHN>> v(G.nat.size());
    for (auto& a : v) a.fill(0);
    for (int t = 0; t < W.NT; t++) v[hold(t)][townFaith(t)] += W.town[t].pop + .001f;
    f.assign(G.nat.size(), FAITHN - 1);
    for (size_t i = 0; i < v.size(); i++) f[i] = int(std::max_element(v[i].begin(), v[i].end()) - v[i].begin());
  }
  return f[n];
}

/* ---------- colouring the map ---------- */
const LayerDef LAYER[LAYERN] = {
    {"State type", "States, puppets, uprisings and militant groups", false},
    {"Government", "Who runs each country", false},
    {"Religion", "The largest faith in each area", true},
    {"Factions", "Alliances and who is tied to them", false},
    {"Trade blocs", "Members trade more with each other", false},
    {"Relations", "What everyone thinks of one country. Click a country to change it", false},
    {"Stability", "How firmly each government holds on", false},
    {"Unrest", "Where people are close to rising up", true},
    {"Wealth", "Output per person", true},
    {"Military strength", "Army, air force and navy together", false},
    {"Formable nation", "What you hold of the nation you picked under World, Formable nations", true},
    {"Underworld", "Who runs the streets, and where the drugs go", true},
    {"Parties", "The strongest party in every town", true},
    {"News video", "The map as a news clip would show it, with the latest stories", false},
};
using C3 = std::array<float, 3>;
static C3 ramp(float x, C3 a, C3 b, C3 c) {
  x = clampv(x, 0.f, 1.f);
  C3 r;
  for (int i = 0; i < 3; i++) r[i] = x < .5f ? a[i] + (b[i] - a[i]) * x * 2 : b[i] + (c[i] - b[i]) * (x * 2 - 1);
  return r;
}
static const C3 RED = {.80f, .22f, .18f}, SAND = {.80f, .70f, .42f}, GRN = {.25f, .62f, .35f}, GREY = {.42f, .44f, .47f},
                DARK = {.16f, .20f, .28f}, BLUE = {.30f, .55f, .82f}, PALE = {.93f, .90f, .72f};
static const C3 GOVC[IDEON] = {{.30f, .55f, .85f}, {.62f, .40f, .75f}, {.82f, .25f, .24f}, {.80f, .55f, .25f},
                               {.25f, .60f, .42f}, {.47f, .47f, .34f}, {.20f, .20f, .22f}};
static const C3 SIDEC[10] = {{.28f, .50f, .82f}, {.80f, .28f, .26f}, {.85f, .65f, .25f}, {.35f, .65f, .42f}, {.62f, .42f, .76f},
                             {.25f, .66f, .68f}, {.86f, .48f, .62f}, {.60f, .50f, .36f}, {.52f, .66f, .26f}, {.90f, .50f, .24f}};
static C3 mixc(C3 a, C3 b, float k) { return {a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k}; }
struct SideOf {
  int b = -1;
  int how = 0;
};  // how: 0 member, 1 answers to a member, 2 allied to one, 3 alliance of its own
static SideOf sideOf(int n) {
  for (int k = 0; k < (int)G.blocs.size(); k++)
    if (inn(G.blocs[k].m, n)) return {k, 0};
  int l = G.nat[n].lord >= 0 ? G.nat[n].lord : G.nat[n].sponsor;
  if (l >= 0)
    for (int k = 0; k < (int)G.blocs.size(); k++)
      if (inn(G.blocs[k].m, l)) return {k, 1};
  for (int k = 0; k < (int)G.blocs.size(); k++)
    for (int m : G.blocs[k].m)
      if (allied(n, m)) return {k, 2};
  for (int m = 0; m < (int)G.nat.size(); m++)
    if (m != n && G.nat[m].alive && allied(n, m)) return {std::min(n, m), 3};
  return {};
}
static float wealth(int t) {
  return clampv((std::log(W.town[t].money / std::max(.0005f, W.town[t].pop) + .02f) + 2.6f) / 4.4f, 0.f, 1.f);
}
static float muscle(int n) { return clampv(std::log10(power(n) + 1) / 4.2f, 0.f, 1.f); }
int newsFocus = -1;
std::map<int, float> newsCast;
int newsState(int n) {
  static vector<uint8_t> st;
  static int tick = -1;
  static size_t key = 0;
  size_t k = G.wars.size() * 977 + G.clashes.size() * 31 + G.log.size() + G.nat.size() * 7919;
  if (tick != G.tick || k != key || st.size() != G.nat.size()) {
    tick = G.tick, key = k;
    st.assign(G.nat.size(), 0);
    auto up = [&](int a, int s) {
      if (a >= 0 && a < (int)st.size() && G.nat[a].alive && (!st[a] || s < st[a])) st[a] = (uint8_t)s;
    };
    for (auto& e : G.log)
      if (e.kind == 4 && G.tick - e.tick < 45 * TICKS)
        for (int a = 0; a < (int)G.nat.size(); a++)
          if (G.nat[a].alive && G.nat[a].name.size() > 3 && e.t.find(G.nat[a].name) != string::npos) up(a, 4);
    for (auto& w : G.wars) {
      auto states = [&](const vector<int>& v) {
        for (int a : v)
          if (a >= 0 && a < (int)G.nat.size() && G.nat[a].kind == STATE) return true;
        return false;
      };
      int s = states(w.A) && states(w.B) ? 1 : 3;
      for (int a : w.A) up(a, s);
      for (int b : w.B) up(b, s);
    }
    for (auto& c : G.clashes) up(c.a, 2), up(c.b, 2);
  }
  if (newsCast.size()) return newsCast.count(n) ? 1 : 0;
  return n >= 0 && n < (int)st.size() ? st[n] : 0;
}
static const Look* lookOf(int n) {
  auto& N = G.nat[n];
  if (N.flag < 0 || N.kind != STATE) return nullptr;  // it flies its own flag now
  auto it = looks.find(N.code);
  return it == looks.end() ? nullptr : &it->second;
}
int newsEmblem(int n) {
  auto* l = lookOf(n);
  return l ? l->cell : -1;
}
C3 newsColour(int n) {
  if (auto* l = lookOf(n)) return l->c;
  auto& N = G.nat[n];
  C3 best = {N.col[0], N.col[1], N.col[2]};
  float top = .35f;
  if (N.flag < 0)
    for (auto& c : N.custom.c) {
      float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
      if (hi - lo > top) top = hi - lo + .12f, best = {c[0], c[1], c[2]};  // the first stripe counts most
    }
  return best;
}
static const C3 NEWSC[5] = {{0, 0, 0}, {.94f, .13f, .13f}, {.98f, .82f, .10f}, {.93f, .50f, .13f}, {.20f, .78f, .36f}};
static const char* NEWST[5] = {"", "At war", "Trading strikes", "Fighting rebels", "Peace this month"};
int layerColours(int L, int who, vector<C3>& col, vector<LayerKey>& key) {
  int N = (int)G.nat.size();
  key.clear();
  auto add = [&](const string& n, C3 c) {
    for (auto& k : key)
      if (k.name == n) {
        k.n++;
        return;
      }
    key.push_back({n, {c[0], c[1], c[2]}, 1});
  };
  auto scale = [&](const char* a, const char* b, const char* c, C3 x, C3 y, C3 z) {
    key.push_back({a, {x[0], x[1], x[2]}, 0});
    key.push_back({b, {y[0], y[1], y[2]}, 0});
    key.push_back({c, {z[0], z[1], z[2]}, 0});
  };
  if (LAYER[L].town) {
    col.assign(W.NT, GREY);
    static const float* F = &FCOL[0][0];
    vector<float> ppl(FAITHN, 0);
    for (int t = 0; t < W.NT; t++) {
      if (L == L_FAITH) {
        const float* c = F + 3 * townFaith(t);
        col[t] = {c[0], c[1], c[2]};
        ppl[townFaith(t)] += W.town[t].pop;
      } else if (L == L_FORM)
        break;
      else if (L == L_PARTY) {
        int n = hold(t), b = topParty(t);
        if (b < 0)
          col[t] = GREY;
        else {
          auto& p = G.realm[n].p[b];
          float k = clampv(.35f + townVote(t)[b] * .95f, .35f, 1.f);
          col[t] = mixc({.16f, .18f, .21f}, {p.col[0], p.col[1], p.col[2]}, k);
        }
      } else if (L == L_CRIME) {
        int g;
        float k = gripOn(t, &g);
        C3 dark = {.15f, .17f, .20f};
        if (g >= 0) {
          auto& n = G.nat[g];
          col[t] = mixc(dark, {n.col[0] * .85f + .12f, n.col[1] * .85f + .12f, n.col[2] * .85f + .12f},
                        clampv(.30f + k * 1.1f, 0.f, 1.f));
        } else
          col[t] = dark;
      } else if (L == L_UNREST)
        col[t] = ramp(G.ts[t].unrest * 1.7f, GRN, SAND, RED);
      else
        col[t] = ramp(wealth(t), DARK, BLUE, PALE);
    }
    if (L == L_FORM) {
      C3 dark = {.16f, .18f, .21f}, mine = {.30f, .66f, .36f}, pup = {.26f, .56f, .66f}, rest = {.80f, .52f, .24f};
      std::fill(col.begin(), col.end(), dark);
      for (int t : shownForm.towns) {
        int h = G.ts[t].hold;
        col[t] = G.player >= 0 && h == G.player ? mine : G.player >= 0 && G.nat[h].lord == G.player ? pup : rest;
      }
      key.push_back({"Yours", {mine[0], mine[1], mine[2]}, 0});
      key.push_back({"Your puppets", {pup[0], pup[1], pup[2]}, 0});
      key.push_back({"Still missing", {rest[0], rest[1], rest[2]}, 0});
      return 1;
    }
    if (L == L_PARTY) {
      int n = G.role.kind == 1 ? G.role.nat : who;
      if (n >= 0 && n < (int)G.realm.size()) {
        vector<int> o;
        for (int i = 0; i < (int)G.realm[n].p.size(); i++) o.push_back(i);
        std::sort(o.begin(), o.end(), [&](int a, int b) { return G.realm[n].p[a].votes > G.realm[n].p[b].votes; });
        for (int i : o)
          if (key.size() < 9) {
            auto& p = G.realm[n].p[i];
            key.push_back({p.name, {p.col[0], p.col[1], p.col[2]}, 0});
          }
      }
      return 1;
    }
    if (L == L_CRIME) {
      for (int k = 0; k < 4; k++) key.push_back({RACKET[k].name, {RACKET[k].col[0], RACKET[k].col[1], RACKET[k].col[2]}, 0});
      key.push_back({"Nobody", {.15f, .17f, .20f}, 0});
      return 1;
    }
    if (L == L_FAITH) {
      vector<int> o;
      for (int i = 0; i < FAITHN; i++)
        if (ppl[i] > 0) o.push_back(i);
      std::sort(o.begin(), o.end(), [&](int a, int b) { return ppl[a] > ppl[b]; });
      for (int i : o) key.push_back({FAITH[i], {FCOL[i][0], FCOL[i][1], FCOL[i][2]}, 0});
    } else if (L == L_UNREST)
      scale("Calm", "Grumbling", "Ready to rise", GRN, SAND, RED);
    else
      scale("Poorest", "Middle", "Richest", DARK, BLUE, PALE);
    return 1;
  }
  col.assign(N, GREY);
  std::map<int, C3> own;
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    if (!c.alive) continue;
    switch (L) {
      case L_NEWS:
        if (newsState(n) || (n == newsFocus && newsCast.empty()))
          col[n] = newsColour(n);  // black means no colour
        else
          col[n] = {0, 0, 0};
        if (auto q = newsCast.find(n); q != newsCast.end())
          col[n] = mixc({1, 1, 1}, col[n], clampv(q->second, 0.f, 1.f));  // a flash as it joins
        break;
      case L_KIND: {
        C3 k = c.kind == MILITANT   ? RED
               : c.kind == UPRISING ? C3{.90f, .60f, .22f}
               : c.lord >= 0        ? C3{.60f, .45f, .74f}
                                    : C3{.32f, .52f, .72f};
        add(c.kind == MILITANT   ? "Militant group"
            : c.kind == UPRISING ? "Uprising"
            : c.lord >= 0        ? "Puppet or dominion"
                                 : "Independent state",
            k);
        col[n] = k;
        break;
      }
      case L_GOV:
        col[n] = GOVC[c.ideo];
        add(IDEO[c.ideo], GOVC[c.ideo]);
        break;
      case L_SIDES: {
        auto s = sideOf(n);
        if (s.b < 0) {
          add("No alliance", GREY);
          break;
        }
        if (s.how == 3) {
          if (!own.count(s.b)) own[s.b] = SIDEC[(own.size() + G.blocs.size()) % 10];
          col[n] = own[s.b];
          add("Smaller alliances", own.begin()->second);
          break;
        }
        C3 b = SIDEC[s.b % 10];
        col[n] = s.how ? mixc(b, {.86f, .86f, .86f}, .45f) : b;
        add((s.how == 0 ? "" : s.how == 1 ? "Answers to " : "Allied to ") + G.blocs[s.b].name, col[n]);
        break;
      }
      case L_TRADE: {
        bool hit = false;
        for (auto& b : G.tblocs)
          if (inn(b.m, n)) {
            col[n] = {b.col[0], b.col[1], b.col[2]};
            add(b.name.size() > 26 ? b.tag : b.name, col[n]);
            hit = true;
            break;
          }
        if (!hit) add("On their own", GREY);
        break;
      }
      case L_LIKES:
        if (n == who)
          col[n] = {.95f, .95f, .92f};
        else if (who >= 0)
          col[n] = atWar(n, who) ? C3{.45f, .06f, .06f} : ramp(.5f + opinion(n, who) / 110, RED, SAND, GRN);
        break;
      case L_STAB:
        col[n] = ramp((c.stab - 25) / 60, RED, SAND, GRN);
        break;
      case L_ARMY:
        col[n] = ramp(muscle(n), DARK, BLUE, PALE);
        break;
    }
  }
  std::stable_sort(key.begin(), key.end(), [](const LayerKey& a, const LayerKey& b) { return a.n > b.n; });
  if (L == L_LIKES) scale("Dislike", "Neutral", "Like", RED, SAND, GRN), key.push_back({"At war", {.45f, .06f, .06f}, 0});
  if (L == L_NEWS)
    for (int i = 1; i < 5; i++) key.push_back({NEWST[i], {NEWSC[i][0], NEWSC[i][1], NEWSC[i][2]}, 0});
  if (L == L_STAB) scale("Falling apart", "Shaky", "Solid", RED, SAND, GRN);
  if (L == L_ARMY) scale("Weak", "Middling", "Strongest", DARK, BLUE, PALE);
  return 0;
}
string layerText(int L, int n, int t, int who) {
  auto& c = G.nat[n];
  char b[96];
  switch (L) {
    case L_KIND:
      return c.lord >= 0      ? "Answers to " + G.nat[c.lord].name
             : c.sponsor >= 0 ? string(KIND[c.kind]) + ", backed by " + G.nat[c.sponsor].name
                              : KIND[c.kind];
    case L_NEWS: {
      string r;
      for (int m = 0; m < (int)G.nat.size() && r.size() < 70; m++)
        if (m != n && G.nat[m].alive && atWar(n, m)) r += (r.empty() ? "" : ", ") + G.nat[m].name;
      return r.empty() ? NEWST[newsState(n)] : "Fighting " + r;
    }
    case L_GOV:
      return IDEO[c.ideo];
    case L_FAITH:
      return FAITH[townFaith(t)];
    case L_SIDES: {
      auto s = sideOf(n);
      if (s.b < 0) return "No alliance";
      if (s.how == 0) return G.blocs[s.b].name;
      string r;
      for (int m = 0; m < (int)G.nat.size(); m++)
        if (m != n && G.nat[m].alive && allied(n, m) && r.size() < 60) r += (r.empty() ? "" : ", ") + G.nat[m].name;
      return r.empty() ? "Answers to " + G.blocs[s.b].name : "Allied with " + r;
    }
    case L_TRADE: {
      string r;
      for (auto& x : G.tblocs)
        if (inn(x.m, n)) r += (r.empty() ? "" : ", ") + x.tag;
      return r.empty() ? "In no trade bloc" : r;
    }
    case L_LIKES: {
      if (n == who || who < 0) return "";
      float o = opinion(n, who);
      snprintf(b, 96, "%s (%+.0f)",
               atWar(n, who) ? "At war"
               : o > 55      ? "Close friends"
               : o > 20      ? "Friendly"
               : o > -12     ? "Neutral"
               : o > -40     ? "Unfriendly"
                             : "Hostile",
               o);
      return b;
    }
    case L_STAB:
      snprintf(b, 96, "%.0f%% stable", c.stab);
      return b;
    case L_PARTY: {
      auto& v = townVote(t);
      vector<int> o(v.size());
      for (size_t i = 0; i < o.size(); i++) o[i] = (int)i;
      std::sort(o.begin(), o.end(), [&](int a, int b) { return v[a] > v[b]; });
      string r;
      for (size_t i = 0; i < o.size() && i < 4; i++) {
        snprintf(b, 96, "%s%s %.0f%%", i ? ", " : "", G.realm[n].p[o[i]].tag.c_str(), v[o[i]] * 100);
        r += b;
      }
      return r;
    }
    case L_CRIME: {
      int g;
      float k = gripOn(t, &g);
      if (g < 0) return "Nobody runs these streets";
      return G.nat[g].name + (hiding(g) ? ", in hiding" : "") +
             (k > .7f    ? ", total control"
              : k > .35f ? ", strong"
                         : ", a few corners");
    }
    case L_UNREST:
      snprintf(b, 96, "%.0f%% unrest", G.ts[t].unrest * 100);
      return b;
    case L_WEALTH:
      snprintf(b, 96, wealth(t) > .75f ? "Rich" : wealth(t) > .5f ? "Well off" : wealth(t) > .28f ? "Getting by" : "Poor");
      return b;
    case L_ARMY:
      snprintf(b, 96, "%d brigades, %.0f warships", brigades(n), c.navy);
      return b;
  }
  return "";
}
