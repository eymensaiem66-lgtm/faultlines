// Loads the fixed map: towns, roads, railways, sea lanes and which town each piece of ground belongs to.
#include "game.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
World W;
Game G;
const EqDef EQ[EQN] = {{"Rifles", .02f, .004f, .004f, 0, "Every battalion"},
                       {"Shells", .008f, .006f, .004f, 0, "All fighting"},
                       {"Trucks", .10f, .02f, .02f, .002f, "Motor infantry and supply"},
                       {"Fighting vehicles", .5f, .10f, .10f, .01f, "Mechanised and recon"},
                       {"Tanks", 1.1f, .24f, .24f, .02f, "Armour"},
                       {"Artillery", .6f, .14f, .10f, 0, "Artillery battalions"},
                       {"Air defence", .8f, .12f, .16f, 0, "Shoots down aircraft"},
                       {"Drones", .12f, .01f, .03f, 0, "Recon and special forces"},
                       {"Aircraft", 9, .9f, 2.2f, .1f, "Squadrons"},
                       {"Guided bombs", .22f, .03f, .06f, 0, "Air strikes"},
                       {"Cruise missiles", 1.4f, .10f, .5f, 0, "Long range strikes"},
                       {"Warships", 60, 9, 12, .5f, "Sea control"},
                       {"Rockets", .10f, .02f, .02f, 0, "Rocket salvos you aim yourself"},
                       {"Attack drones", .35f, .03f, .08f, 0, "Cheap long range strikes"},
                       {"Ballistic missiles", 2.6f, .25f, 1.0f, .02f, "Long range strikes that are hard to stop"},
                       {"Nuclear warheads", 70, 4, 9, 0, "Ends wars. Sometimes ends more than that"}};
//                                      atk  def  km/h width men   rifles shells trucks afv tanks guns aa drones
const BnDef BN[BNN] = {{"Infantry", "Inf", 5, 9, 4.2f, 1, 700, {600, 6, 6, 0, 0, 0, 0, 2}},
                       {"Motor infantry", "Mot", 6, 8, 9, 1, 700, {600, 7, 60, 0, 0, 0, 0, 3}},
                       {"Mechanised", "Mech", 9, 10, 9, 1, 650, {550, 10, 20, 40, 0, 0, 0, 3}},
                       {"Tanks", "Tank", 15, 8, 10, 1, 450, {200, 14, 25, 4, 31, 0, 0, 1}},
                       {"Artillery", "Arty", 11, 4, 7, 0, 500, {200, 30, 40, 0, 0, 18, 0, 3}},
                       {"Air defence", "AD", 1, 4, 8, 0, 350, {150, 3, 20, 0, 0, 0, 12, 0}},
                       {"Recon", "Rec", 5, 5, 12, .5f, 400, {300, 4, 20, 14, 0, 0, 0, 12}},
                       {"Engineers", "Eng", 3, 6, 7, .5f, 450, {300, 4, 30, 4, 0, 0, 0, 0}},
                       {"Special forces", "SF", 10, 9, 9, .5f, 350, {350, 6, 25, 0, 0, 0, 0, 16}},
                       {"Militia", "Mil", 3, 6, 4.2f, 1, 500, {420, 3, 4, 0, 0, 0, 0, 1}}};
const char* SQK[4] = {"Fighters", "Strike jets", "Helicopters", "Bombers"};
const float SQRANGE[4] = {900, 1100, 350, 3500};
const char* IDEO[IDEON] = {"Democracy", "Monarchy", "Socialist", "Authoritarian", "Religious", "Military rule", "Anarchist"};
const char* KIND[3] = {"State", "Uprising", "Militant group"};
const char* CLS[CLSN] = {"Workers", "Middle class", "Business", "Military", "Farmers", "Clergy"};
const char* ROLE[6] = {"Prime minister", "Chief of staff", "Finance minister", "Spy chief", "Party boss", "Media tycoon"};
const PolicyDef POL[POLN] = {
    {"Press",
     {"Free press", "Watched", "State run"},
     {{.1f, 0, -.15f}, {.2f, -.05f, -.3f}, {.05f, 0, -.05f}, {-.1f, .05f, .15f}, {0, 0, 0}, {0, 0, .05f}},
     {0, 0, -.004f},
     {0, 2, 5}},
    {"Police",
     {"Community", "Strict", "Secret police"},
     {{.1f, -.05f, -.25f}, {.05f, .05f, -.25f}, {0, .1f, 0}, {0, .1f, .15f}, {.05f, 0, -.1f}, {0, .05f, -.05f}},
     {0, -.004f, -.01f},
     {-2, 3, 8}},
    {"Work rules",
     {"Strong unions", "Balanced", "Employers first"},
     {{.3f, 0, -.35f}, {.05f, 0, -.05f}, {-.3f, 0, .3f}, {0, 0, 0}, {.05f, 0, -.05f}, {.05f, 0, 0}},
     {-.02f, 0, .025f},
     {1, 0, -2}},
    {"Trade",
     {"Protected", "Mixed", "Open borders"},
     {{.15f, 0, -.1f}, {-.1f, 0, .15f}, {-.2f, 0, .25f}, {.05f, 0, -.05f}, {.25f, 0, -.25f}, {0, 0, 0}},
     {-.015f, 0, .02f},
     {0, 0, 0}},
    {"Faith",
     {"Secular", "Neutral", "State religion"},
     {{.05f, 0, 0}, {.15f, 0, -.2f}, {.05f, 0, -.05f}, {0, 0, .05f}, {-.05f, 0, .15f}, {-.4f, 0, .4f}},
     {0, 0, 0},
     {0, 0, 1}},
    {"Military service",
     {"Volunteers only", "Reserve training", "Mandatory service"},
     {{.05f, 0, -.15f}, {.1f, 0, -.2f}, {.05f, 0, -.1f}, {-.2f, .05f, .3f}, {.05f, 0, -.15f}, {0, 0, 0}},
     {0, -.006f, -.015f},
     {0, 0, -1}},
    {"Land",
     {"Big estates", "Family farms", "Collective farms"},
     {{-.1f, 0, .1f}, {0, .05f, -.15f}, {.2f, 0, -.3f}, {0, 0, 0}, {-.3f, .25f, -.1f}, {.1f, 0, -.1f}},
     {.006f, 0, -.01f},
     {-1, 1, 0}},
    {"Minorities",
     {"Equal rights", "Unequal", "Forced assimilation"},
     {{.05f, 0, 0}, {.1f, 0, -.1f}, {0, 0, 0}, {-.05f, 0, .1f}, {0, 0, .05f}, {-.05f, 0, .05f}},
     {0, 0, -.004f},
     {2, 0, -4}}};
const BuildDef BLD[BUILDN] = {{"Civilian industry", 10, 4, 60, 8, "Bigger economy"},
                              {"Arms factory", 14, 8, 70, 8, "One more factory for production lines"},
                              {"Supply depot", 4, 3, 14, 1, "Feeds brigades around it"},
                              {"Air base", 9, 5, 40, 3, "Room for four squadrons a level"},
                              {"Fortifications", 3, 6, 25, 5, "+15% defence a level"},
                              {"Oil wells", 10, 6, 60, 5, "More oil, where there is some"},
                              {"Steelworks", 9, 3, 50, 5, "More steel"},
                              {"Flak battery", 5, 4, 20, 3, "Protects the town from the air"}};
const char* TECH[6] = {"Industry", "Infantry gear", "Armour and guns", "Air war", "Logistics", "Drones and electronics"};
const char* TECHWHAT[6] = {"+6% economy, +5% factory speed", "+7% infantry strength",
                           "+8% armour and artillery",       "+10% air power",
                           "+10% supply reach and speed",    "+4% all attacks, fewer aircraft lost"};

/* ---------- what exists in which year ---------- */
int year() {
  static int kt = -1, ky = 0, k0 = 0;
  if (kt == G.day() && k0 == G.y0 * 400 + G.m0 * 31 + G.d0) return ky;
  kt = G.day();
  k0 = G.y0 * 400 + G.m0 * 31 + G.d0;
  int a = dayNo(G.y0, G.m0, G.d0) + kt, y = G.y0;
  while (dayNo(y + 1, 1, 1) <= a) y++;
  return ky = y;
}
bool eqOK(int e) {
  static const int from[EQN] = {0, 0, 0, 1914, 1917, 0, 1928, 2006, 1910, 1915, 1980, 0, 1941, 2014, 1944, 1945};
  return year() >= from[e];
}
bool bnOK(int b) {
  static const int from[BNN] = {0, 1928, 1938, 1917, 0, 1928, 0, 0, 1916, 0};
  return year() >= from[b];
}
bool sqOK(int k) { return year() >= (k == 2 ? 1960 : k ? 1915 : 0); }
const char* eqName(int e) {
  int y = year();
  if (e == TRUCK && y < 1928) return "Horses and wagons";
  if (e == AFV && y < 1950) return "Armoured cars";
  if (e == BOMB && y < 1972) return "Bombs";
  if (e == BALLISTIC && y < 1950) return "Long range rockets";
  if (e == JET && y < 1946) return "Aircraft";
  return EQ[e].name;
}
const char* bnName(int b) {
  int y = year();
  if (b == RECON && y < 1930) return "Cavalry";
  if (b == SOF) return y < 1939 ? "Assault troops" : y < 1955 ? "Commandos" : BN[b].name;
  if (b == ARMOR && y < 1930) return "Early tanks";
  return BN[b].name;
}
const char* sqName(int k) {
  int y = year();
  if (k == 0 && y < 1916) return "Scouts";
  if (k == 1 && y < 1948) return y < 1930 ? "Ground attack" : "Dive bombers";
  return SQK[k];
}
float sqRange(int k) {
  int y = year();
  if (y < 1920) return k == 3 ? 380.f : 200.f;
  if (y < 1946) return k == 0 ? 750.f : k == 1 ? 650.f : 2200.f;
  return SQRANGE[k];
}

float World::kmPer(float y) const {
  const float R = 3600 / 2 / 3.14159265f;
  return std::cos(2.5f * (std::atan(std::exp(-y / R / 1.25f)) - 3.14159265f / 4)) * 11.12f;
}
static void smooth(vector<V2>& p) {
  if (p.size() < 3) return;
  vector<V2> r{p[0]};
  for (size_t i = 0; i + 1 < p.size(); i++) {
    if (i) r.push_back(p[i] * .75f + p[i + 1] * .25f);
    if (i + 2 < p.size()) r.push_back(p[i] * .25f + p[i + 1] * .75f);
  }
  r.push_back(p.back());
  p.swap(r);
}
static void measure(const vector<V2>& p, vector<float>& c) {
  c.assign(p.size(), 0);
  for (size_t i = 1; i < p.size(); i++) c[i] = c[i - 1] + len(p[i] - p[i - 1]);
}
V2 along(const Edge& e, bool rail, float t, float* ang) {
  const auto& p = rail ? e.rpts : e.pts;
  const auto& c = rail ? e.rcum : e.cum;
  float d = clampv(t, 0.f, 1.f) * c.back();
  size_t i = std::upper_bound(c.begin(), c.end(), d) - c.begin();
  i = clampv<size_t>(i, 1, p.size() - 1);
  float s = c[i] - c[i - 1], k = s > 0 ? (d - c[i - 1]) / s : 0;
  V2 v = p[i] - p[i - 1];
  if (ang) *ang = std::atan2(v.y, v.x);
  return p[i - 1] + v * k;
}
bool loadWorld(const string& dir, string& err) {
  FILE* f = fopen((dir + "/world.bin").c_str(), "rb");
  if (!f) {
    err = "Missing " + dir + "/world.bin";
    return false;
  }
  auto rd = [&](void* p, size_t n) {
    if (fread(p, 1, n, f) != n) err = "world.bin is damaged";
  };
  auto i32 = [&] {
    int v = 0;
    rd(&v, 4);
    return v;
  };
  auto f32 = [&] {
    float v = 0;
    rd(&v, 4);
    return v;
  };
  auto u16 = [&] {
    uint16_t v = 0;
    rd(&v, 2);
    return v;
  };
  auto str = [&] {
    string s(u16(), 0);
    if (s.size()) rd(&s[0], s.size());
    for (size_t k; (k = s.find("  ")) != string::npos;) s.erase(k, 1);
    return s;
  };
  char mg[4];
  rd(mg, 4);
  W.G = i32();
  W.U = f32();
  W.y0 = f32();
  W.nx = i32();
  W.ny = i32();
  int N = i32();
  G.nat.clear();
  G.nat.reserve(MAXN);
  for (int i = 0; i < N; i++) {
    Nation n;
    n.code = str();
    n.name = str();
    n.cont = str();
    n.cap = i32();
    n.seq[0] = i32();
    n.seq[1] = i32();
    n.navy = (float)i32();
    n.q = f32();
    n.pop = f32();
    n.gdp0 = f32();
    n.flag = i;
    G.nat.push_back(n);
  }
  W.NT = i32();
  W.town.resize(W.NT);
  for (auto& t : W.town) {
    t.nat = i32();
    t.p.x = f32();
    t.p.y = f32();
    t.money = f32();
    t.men = f32();
    t.oil = f32();
    t.steel = f32();
    t.rough = f32();
    t.pop = f32();
    t.name = str();
    if (t.name == "Derry" && std::fabs(t.p.x - 1599) < 6)
      t.name = "Skibbereen";  // the map data picked a townland of the same name
    W.node.push_back(t.p);
  }
  int E = i32();
  W.edge.resize(E);
  for (auto& e : W.edge) {
    e.a = i32();
    e.b = i32();
    uint8_t l;
    rd(&l, 1);
    e.lvl = l;
    e.sea = false;
    for (int k = 0; k < 2; k++) {
      int n = u16();
      auto& p = k ? e.rpts : e.pts;
      p.push_back(W.node[e.a]);
      for (int j = 0; j < n; j++) {
        int16_t v[2];
        rd(v, 4);
        p.push_back(W.node[e.a] + V2{v[0] / 20.f, v[1] / 20.f});
      }
      p.push_back(W.node[e.b]);
      smooth(p);
      if (k) e.rail = n > 0;
    }
  }
  int S = i32();
  for (int i = 0; i < S; i++) {
    V2 p;
    p.x = f32();
    p.y = f32();
    W.node.push_back(p);
  }
  W.NN = (int)W.node.size();
  W.adj.resize(W.NN);
  auto lane = [&](int a, int b) {
    Edge e;
    e.a = a;
    e.b = b;
    e.lvl = 1;
    e.rail = false;
    e.sea = true;
    e.pts = {W.node[a], W.node[b]};
    e.rpts = e.pts;
    W.edge.push_back(e);
  };
  for (int i = 0; i < S; i++) {
    int n = u16();
    while (n--) lane(W.NT + i, W.NT + i32());
  }
  W.link.resize(W.NT);
  for (int i = 0; i < W.NT; i++) {
    int n = u16();
    while (n--) {
      int s = i32();
      W.link[i].push_back(W.NT + s);
      lane(i, W.NT + s);
    }
  }
  for (auto* v : {&W.base, &W.hd}) {
    int n = i32();
    while (n--) {
      std::array<int16_t, 2> a;
      rd(a.data(), 4);
      v->push_back(a);
    }
  }
  fclose(f);
  if (err.size()) return false;
  for (size_t i = 0; i < W.edge.size(); i++) {
    auto& e = W.edge[i];
    measure(e.pts, e.cum);
    measure(e.rpts, e.rcum);
    e.km = std::max(5.f, e.cum.back() * (W.kmPer(W.node[e.a].y) + W.kmPer(W.node[e.b].y)) / 2);
    W.adj[e.a].push_back({e.b, (int)i});
    W.adj[e.b].push_back({e.a, (int)i});
  }
  int w, h, c;
  uint16_t* px = stbi_load_16((dir + "/areas.png").c_str(), &w, &h, &c, 1);
  if (!px) {
    err = "Missing " + dir + "/areas.png";
    return false;
  }
  W.W = w;
  W.H = h;
  W.area.assign(px, px + size_t(w) * h);
  stbi_image_free(px);
  W.areaBox.assign(W.NT, {1 << 30, 1 << 30, -1, -1, 0});
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      int a = W.area[size_t(y) * w + x];
      if (a == SEA) continue;
      auto& b = W.areaBox[a];
      b[0] = std::min(b[0], x);
      b[1] = std::min(b[1], y);
      b[2] = std::max(b[2], x);
      b[3] = std::max(b[3], y);
      b[4]++;
    }
  W.isCap.assign(W.NT, 0);
  for (auto& n : G.nat) W.isCap[n.cap] = 1;
  W.byPop.resize(W.NT);
  for (int i = 0; i < W.NT; i++) W.byPop[i] = i;
  std::sort(W.byPop.begin(), W.byPop.end(),
            [](int a, int b) { return W.isCap[a] != W.isCap[b] ? W.isCap[a] > W.isCap[b] : W.town[a].pop > W.town[b].pop; });
  vector<vector<int>> tops(N);
  for (int i = 0; i < W.NT; i++) tops[W.town[i].nat].push_back(i);
  for (auto& l : tops) {
    std::sort(l.begin(), l.end(), [](int a, int b) { return W.town[a].money > W.town[b].money; });
    int k = std::min<int>(14, (int)(l.size() + 13) / 14);
    for (int i = 0; i < k; i++) W.town[l[i]].factory = true;
  }
  static const float pal[12][3] = {{.75f, .30f, .24f}, {.80f, .56f, .27f}, {.78f, .70f, .30f}, {.32f, .58f, .72f},
                                   {.50f, .42f, .74f}, {.72f, .36f, .55f}, {.52f, .66f, .32f}, {.27f, .62f, .56f},
                                   {.70f, .45f, .34f}, {.60f, .34f, .66f}, {.38f, .47f, .74f}, {.76f, .40f, .44f}};
  vector<std::unordered_set<int>> nb(N);
  for (auto& e : W.edge)
    if (!e.sea) {
      int a = W.town[e.a].nat, b = W.town[e.b].nat;
      if (a != b) nb[a].insert(b), nb[b].insert(a);
    }
  vector<int> use(N, -1);
  for (int i = 0; i < N; i++) {
    int o = i * 7 % 24;
    for (int k = 0; k < 24; k++) {
      bool bad = false;
      for (int j : nb[i])
        if (use[j] >= 0 && use[j] % 12 == o % 12) bad = true;
      if (!bad) break;
      o = (o + 5) % 24;
    }
    use[i] = o;
    for (int k = 0; k < 3; k++) G.nat[i].col[k] = pal[o % 12][k] * (o >= 12 ? .74f : 1.f);
  }
  return true;
}
