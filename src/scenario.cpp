// Historical starts. Each file in assets/scenarios is plain text: who existed, where the borders ran, who had what, and what
// happened when. See docs/scenarios.md for the words it understands.
#include "game.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif
vector<Scenario> scenarios;
Scenario today;  // armed groups on the modern map
static vector<Town> modern;
static string trouble;
static void oops(const string& s) { trouble += s + "\n"; }
string scenarioTrouble() { return trouble; }

/* ---------- reading ---------- */
static vector<string> words(const string& l) {
  vector<string> r;
  string w;
  bool q = false, any = false;
  for (char c : l) {
    if (c == '"') {
      q = !q;
      any = true;
    } else if (!q && (c == ' ' || c == '\t' || c == '\r')) {
      if (any) r.push_back(w);
      w.clear();
      any = false;
    } else
      w += c, any = true;
  }
  if (any) r.push_back(w);
  return r;
}
static bool readInto(Scenario& s, const string& dir, const string& file, int depth) {
  std::ifstream f(dir + "/" + file);
  if (!f || depth > 4) return false;
  string l;
  while (std::getline(f, l)) {
    if (l.empty() || l[0] == '#') continue;
    auto w = words(l);
    if (w.empty()) continue;
    if (w[0] == "include") {
      if (!readInto(s, dir, w[1], depth + 1)) oops(file + ": can't include " + w[1]);
    } else if (w[0] == "title")
      s.title = w[1];
    else if (w[0] == "about")
      s.about += (s.about.empty() ? "" : " ") + w[1];
    else if (w[0] == "date")
      sscanf(w[1].c_str(), "%d-%d-%d", &s.y, &s.m, &s.d);
    else if (w[0] == "play")
      s.play.insert(s.play.end(), w.begin() + 1, w.end());
    else if (w[0] == "view" && w.size() > 3)
      s.lon = atof(w[1].c_str()), s.lat = atof(w[2].c_str()), s.zoom = atof(w[3].c_str());
    else
      s.cmd.push_back(w);
  }
  return true;
}
void loadScenarios(const string& dir) {
  vector<string> files;
#ifdef _WIN32
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA((dir + "\\*.txt").c_str(), &fd);
  if (h != INVALID_HANDLE_VALUE) {
    do files.push_back(fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
  }
#else
  if (DIR* d = opendir(dir.c_str())) {
    while (dirent* e = readdir(d)) {
      string n = e->d_name;
      if (n.size() > 4 && n.substr(n.size() - 4) == ".txt") files.push_back(n);
    }
    closedir(d);
  }
#endif
  scenarios.clear();
  today = Scenario();
  readInto(today, dir, "today.inc", 0);
  for (auto& f : files) {
    Scenario s;
    s.file = f;
    if (readInto(s, dir, f, 0) && !s.title.empty()) scenarios.push_back(s);
  }
  std::sort(scenarios.begin(), scenarios.end(), [](const Scenario& a, const Scenario& b) {
    return a.y != b.y ? a.y < b.y : a.m != b.m ? a.m < b.m : a.d < b.d;
  });
}

/* ---------- helpers ---------- */
V2 lonlat(float lon, float lat) {
  const float R = 3600 / 2 / 3.14159265f;
  return {(lon + 169) * 10, -R * 1.25f * std::log(std::tan(3.14159265f / 4 + .4f * lat * 3.14159265f / 180))};
}
static int code(const string& c, const string& where) {
  int i = typeIdx(c);
  if (i < 0) oops("unknown country " + c + " in " + where);
  return i;
}
static vector<string> split(const string& s, char d) {
  vector<string> r;
  std::stringstream ss(s);
  string t;
  while (std::getline(ss, t, d)) r.push_back(t);
  return r;
}
static void hexCol(const string& h, float* c) {
  unsigned v = (unsigned)strtoul(h.c_str(), nullptr, 16);
  c[0] = (v >> 16 & 255) / 255.f;
  c[1] = (v >> 8 & 255) / 255.f;
  c[2] = (v & 255) / 255.f;
}
static bool inside(const vector<V2>& p, V2 q) {
  bool in = false;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
    if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
  return in;
}
int dayNo(int y, int m, int d) {
  static const int b[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  int l = y - (m < 3);
  return y * 365 + l / 4 - l / 100 + l / 400 + b[clampv(m, 1, 12) - 1] + d;
}
static int whichIdeo(const string& s) {
  static const char* n[] = {"democracy", "monarchy", "socialist", "nationalist", "religious", "junta", "anarchist"};
  for (int i = 0; i < IDEON; i++)
    if (s == n[i]) return i;
  oops("unknown government " + s);
  return 0;
}
void modernTowns() {
  if (modern.empty())
    modern = W.town;
  else
    W.town = modern;
}

/* ---------- borders, people and money, before armies are placed ---------- */
void scenarioWorld(const Scenario& s) {
  trouble.clear();
  G.y0 = s.y;
  G.m0 = s.m;
  G.d0 = s.d;
  int N0 = (int)G.nat.size();
  vector<float> gm(N0), pm(N0), tg(N0), tp(N0);
  vector<uint16_t> was(W.NT);
  for (int t = 0; t < W.NT; t++) {
    was[t] = (uint16_t)W.town[t].nat;
    gm[was[t]] += W.town[t].money;
    pm[was[t]] += W.town[t].pop;
  }
  for (int i = 0; i < N0; i++) tg[i] = G.nat[i].gdp0, tp[i] = G.nat[i].pop;
  std::map<int, std::pair<float, float>> want;
  std::map<int, int> ships;
  std::map<int, string> caps;
  float dg = 1, dp = 1, scale = 1, small = .5f;
  G.brig.assign(MAXN, -1);
  for (auto& w : s.cmd) {
    if (w[0] == "scale") {
      for (size_t i = 1; i < w.size(); i++) {
        auto k = split(w[i], '=');
        float v = (float)atof(k[1].c_str());
        if (k[0] == "gdp") scale = v;
        if (k[0] == "othergdp") dg = v;
        if (k[0] == "otherpeople") dp = v;
        if (k[0] == "total") G.total = v;
        if (k[0] == "otherarmy") small = v;
      }
    } else if (w[0] == "nation") {
      int n = typeIdx(w[1]);
      if (n < 0) {
        n = (int)G.nat.size();
        Nation x;
        x.code = w[1];
        x.cont = "Europe";
        x.q = .9f;
        x.seq[0] = 4;
        for (float& c : x.col) c = rnd();
        G.nat.push_back(x);
      }
      auto& c = G.nat[n];
      if (w[2] != "-") c.name = w[2];
      for (size_t i = 3; i < w.size(); i++) {
        auto e = w[i].find('=');
        if (e == string::npos) {
          oops("odd word " + w[i] + " for " + w[1]);
          continue;
        }
        string k = w[i].substr(0, e), v = w[i].substr(e + 1);
        float f = (float)atof(v.c_str());
        if (k == "cap")
          caps[n] = v;
        else if (k == "gov")
          c.ideo = (Ideo)whichIdeo(v), c.fixedIdeo = true;
        else if (k == "army")
          G.brig[n] = (int)f;
        else if (k == "air")
          c.seq[1] = (int)f;
        else if (k == "navy")
          c.navy = f, ships[n] = 1;
        else if (k == "q")
          c.q = f;
        else if (k == "gdp")
          want[n].first = f;
        else if (k == "people")
          want[n].second = f;
        else if (k == "color")
          hexCol(v, c.col);
        else if (k == "area")
          c.cont = v;
        else if (k == "flag") {
          auto p = split(v, ',');
          c.flag = -1;
          if (p.size() > 5) {
            c.custom.layout = (uint8_t)atoi(p[0].c_str());
            c.custom.emblem = (uint8_t)atoi(p[1].c_str());
            for (int j = 0; j < 3; j++) hexCol(p[2 + j], c.custom.c[j]);
            hexCol(p[5], c.custom.ec);
          } else
            oops("short flag for " + w[1]);
        } else
          oops("unknown word " + k + " for " + w[1]);
      }
    } else if (w[0] == "own") {
      int n = code(w[1], "own");
      if (n < 0) continue;
      vector<uint8_t> pick(MAXN);
      for (size_t i = 2; i < w.size(); i++) {
        int k = code(w[i], "own " + w[1]);
        if (k >= 0) pick[k] = 1;
      }
      for (int t = 0; t < W.NT; t++)
        if (pick[was[t]]) W.town[t].nat = n;
      for (size_t c = 0; c < G.own.size(); c++)
        if (W.area[c] != SEA && pick[was[W.area[c]]]) G.own[c] = (uint16_t)n;
    } else if (w[0] == "poly") {
      int n = code(w[1], "poly");
      if (n < 0) continue;
      vector<uint8_t> pick(MAXN);
      for (auto& k : split(w[2], ',')) {
        if (k == "*") {
          std::fill(pick.begin(), pick.end(), 1);
          continue;
        }
        int i = code(k, "poly " + w[1]);
        if (i >= 0) pick[i] = 1;
      }
      vector<V2> p;
      for (size_t i = 3; i + 1 < w.size(); i += 2) p.push_back(lonlat((float)atof(w[i].c_str()), (float)atof(w[i + 1].c_str())));
      if (p.size() < 3) {
        oops("short outline for " + w[1]);
        continue;
      }
      V2 lo = p[0], hi = p[0];
      for (auto& q : p) lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
      int got = 0;
      for (int t = 0; t < W.NT; t++)
        if (pick[was[t]] && inside(p, W.town[t].p)) W.town[t].nat = n, got++;
      int x0 = std::max(0, int(lo.x * W.G)), x1 = std::min(W.W - 1, int(hi.x * W.G) + 1);
      int y0 = std::max(0, int((lo.y - W.y0) * W.G)), y1 = std::min(W.H - 1, int((hi.y - W.y0) * W.G) + 1);
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
          int c = y * W.W + x;
          if (W.area[c] != SEA && pick[was[W.area[c]]] && inside(p, W.cellPos(c))) G.own[c] = (uint16_t)n, got++;
        }
      if (!got) oops(s.file + ": an outline for " + w[1] + " from " + w[2] + " covers nothing");
    } else if (w[0] == "town") {
      bool hit = false;
      for (int t : W.byPop)
        if (modern[t].name == w[1]) {
          W.town[t].name = w[2];
          hit = true;
          break;
        }
      if (!hit) oops(s.file + ": no town called " + w[1]);
    }
  }
  // people and money of the time, spread the way towns share them today
  int N = (int)G.nat.size();
  vector<float> hg(N), hp(N);
  for (int t = 0; t < W.NT; t++) {
    int a = was[t], n = W.town[t].nat;
    hg[n] += tg[a] * modern[t].money / std::max(1e-6f, gm[a]);
    hp[n] += tp[a] * modern[t].pop / std::max(1e-6f, pm[a]);
  }
  vector<float> kg(N, dg), kp(N, dp);
  for (auto& [n, v] : want) {
    if (v.first > 0 && hg[n] > 0) kg[n] = v.first * scale / hg[n];
    if (v.second > 0 && hp[n] > 0) kp[n] = v.second / hp[n];
  }
  bool gulf = s.y > 1945;
  for (int t = 0; t < W.NT; t++) {
    auto& x = W.town[t];
    int n = x.nat;
    // a poor region keeps its share of its old owner's wealth
    x.money *= kg[n];
    x.pop *= kp[n];
    x.men *= kp[n];
    x.steel *= std::min(3.f, std::sqrt(kg[n] * 4));
    const string& o = G.nat[was[t]].code;
    if (!gulf && strstr("SAU KWT QAT ARE BHR OMN LBY DZA NGA AGO NOR GBR KAZ CHN BRA ", (o + " ").c_str())) x.oil *= .04f;
  }
  for (auto& w : s.cmd)
    if (w[0] == "sit") {  // sit DATE CODE CODE: no attacks before then
      int y, m, d;
      if (sscanf(w[1].c_str(), "%d-%d-%d", &y, &m, &d) == 3)
        for (size_t i = 2; i < w.size(); i++)
          if (int n = code(w[i], "sit"); n >= 0) G.nat[n].sit = dayNo(y, m, d) - dayNo(s.y, s.m, s.d);
    }
  for (int n = 0; n < N; n++) {
    auto& c = G.nat[n];
    c.gdp0 = std::max(.05f, hg[n] * kg[n]);
    c.pop = std::max(.02f, hp[n] * kp[n]);
    int big = -1;
    bool ok = c.flag >= 0 && c.cap < W.NT && W.town[c.cap].nat == n;
    if (!ok && n < N0 && c.cap < W.NT && W.town[c.cap].nat == n) ok = true;
    auto it = caps.find(n);
    if (it != caps.end()) {
      ok = false;
      for (int t : W.byPop)
        if (W.town[t].nat == n && (modern[t].name == it->second || W.town[t].name == it->second)) {
          c.cap = t;
          ok = true;
          break;
        }
      if (!ok && hp[n] > 0) oops(s.file + ": " + c.name + " has no town called " + it->second);
    }
    if (!ok)
      for (int t : W.byPop)
        if (W.town[t].nat == n && (big < 0 || W.town[t].pop > W.town[big].pop)) big = t;
    if (!ok && big >= 0) c.cap = big;
    if (G.brig[n] < 0) G.brig[n] = clampv(int(c.seq[0] * 2.2f * small), 2, 14);
    c.seq[0] = std::max(1, int(G.brig[n] / 2.2f));
    if (!ships.count(n))
      c.navy = s.y < 1950   ? std::min(3.f, c.navy * .2f)
               : s.y < 1995 ? c.navy * .4f
                            : c.navy;  // today's fleets are no guide to old ones
    if (!want.count(n)) c.seq[1] = int(c.seq[1] * (s.y < 1920 ? 0 : s.y < 1946 ? .25f : .5f));
  }
}

/* ---------- where the armies stand ---------- */
int scenarioPost(const Scenario& s, int n, const vector<int>& towns) {  // a town for one brigade, or -1 for the usual spread
  float r = rnd(), sum = 0;
  for (auto& w : s.cmd)
    if (w[0] == "mass" && w.size() > 5 && w[1] == G.nat[n].code) {
      sum += (float)atof(w[5].c_str()) / 100;
      if (r > sum) continue;
      V2 c = lonlat((float)atof(w[2].c_str()), (float)atof(w[3].c_str()));
      float R = (float)atof(w[4].c_str()) * 10, bd = 1e9f;
      int b = -1, k = 0, closest = -1;
      for (int t : towns) {
        float d = len(W.node[t] - c);
        if (d < R && rint_(++k) == 0) b = t;
        if (d < bd) bd = d, closest = t;
      }
      return b >= 0 ? b : closest;
    }
  return -1;
}

/* ---------- alliances, wars and dates ---------- */
static void side(const vector<int>& a, float h) {
  for (size_t i = 0; i < a.size(); i++)
    for (size_t j = 0; j < i; j++) G.hist[K(a[i], a[j])] = (int8_t)h;
}
void scenarioPolitics(const Scenario& s) {
  auto set = [](int a, int b, bool v) { G.ally[a * MAXN + b] = G.ally[b * MAXN + a] = v; };
  for (auto& w : s.cmd)
    if (w[0] == "lord") {
      int l = code(w[1], "lord");
      for (size_t i = 2; i < w.size() && l >= 0; i++) {
        int n = code(w[i], "lord");
        if (n >= 0) setLord(n, l), set(n, l, true), G.hist[K(n, l)] = 60;
      }
    }
  for (auto& w : s.cmd) {
    if (w[0] == "bloc" || w[0] == "ally") {
      vector<int> m;
      for (size_t i = w[0] == "bloc" ? 2 : 1; i < w.size(); i++) {
        int n = code(w[i], w[0]);
        if (n >= 0 && G.nat[n].alive) m.push_back(n);
      }
      for (int a : m)
        for (int b : m)
          if (a < b) set(a, b, true), G.hist[K(a, b)] = 60;
      if (w[0] == "bloc") G.blocs.push_back({w[1], m});
    } else if (w[0] == "pact" || w[0] == "hate") {
      int a = code(w[1], w[0]), b = code(w[2], w[0]);
      if (a < 0 || b < 0) continue;
      if (w[0] == "pact")
        G.pact[K(a, b)] = atoi(w[3].c_str());
      else
        G.hist[K(a, b)] = (int8_t)atoi(w[3].c_str());
    }
  }
}
// hand a patch of ground over; occupied land still belongs to whoever lost it
static void patch(int n, int from, const vector<string>& w, size_t at, bool legal) {
  vector<V2> p;
  for (size_t i = at; i + 1 < w.size(); i += 2) p.push_back(lonlat((float)atof(w[i].c_str()), (float)atof(w[i + 1].c_str())));
  if (p.size() < 3) return oops("short outline for " + w[1]);
  V2 lo = p[0], hi = p[0];
  for (auto& q : p) lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
  int got = 0;
  for (int t = 0; t < W.NT; t++)
    if (W.town[t].nat == from && inside(p, W.town[t].p)) {
      auto& s = G.ts[t];
      s.hold = (uint16_t)n;
      if (legal) s.legal = s.core = (uint16_t)n;
      s.unrest = legal ? .05f : .2f;
    }
  for (int y = std::max(0, int((lo.y - W.y0) * W.G)); y <= std::min(W.H - 1, int((hi.y - W.y0) * W.G) + 1); y++)
    for (int x = std::max(0, int(lo.x * W.G)); x <= std::min(W.W - 1, int(hi.x * W.G) + 1); x++) {
      int c = y * W.W + x;
      if (W.area[c] != SEA && W.town[W.area[c]].nat == from && inside(p, W.cellPos(c))) setCell(c, (uint16_t)n), got++;
    }
  if (!got) oops("an outline for " + w[1] + " covers nothing");
}
static void tidyArmies() {  // nobody starts the game standing in someone else's town
  for (auto& u : G.units) {
    if (u.dead || u.e >= 0 || u.a >= W.NT || friendly(u.nat, hold(u.a))) continue;
    int b = -1;
    float bd = 1e9f;
    for (int t = 0; t < W.NT; t++)
      if (hold(t) == u.nat) {
        float d = len(W.node[t] - u.p) * (.7f + .6f * rnd());
        if (d < bd) bd = d, b = t;
      }
    if (b >= 0) u.a = b, u.p = W.node[b], u.path.clear();
  }
}
void scenarioWars(const Scenario& s) {
  for (auto& w : s.cmd)
    if (w[0] == "capital") {
      int n = code(w[1], "capital");
      for (int t = 0; t < W.NT && n >= 0; t++)
        if (hold(t) == n && W.town[t].name == w[2]) G.nat[n].cap = t;
    }
  for (auto& w : s.cmd)
    if (w[0] == "rebels" && w.size() > 9) {  // rebels CODE "Name" kind gov lon lat radius army sponsor flag
      FactionSpec f;
      f.name = w[2];
      f.kind = w[3] == "state" ? STATE : w[3] == "uprising" ? UPRISING : MILITANT;
      f.ideo = (Ideo)whichIdeo(w[4]);
      V2 p = lonlat((float)atof(w[5].c_str()), (float)atof(w[6].c_str()));
      float bd = 1e9f;
      f.town = -1;
      for (int t = 0; t < W.NT; t++) {
        bool cap = G.nat[hold(t)].cap == t;
        float d = len(W.node[t] - p) + (cap ? 50 : 0);
        if (d < bd) bd = d, f.town = t;
      }
      f.radius = (float)atof(w[7].c_str());
      f.force = atoi(w[8].c_str());
      f.sponsor = w[9] == "-" ? -1 : code(w[9], "rebels");
      int calm = 0;
      float q0 = 0;
      bool own = false;
      for (size_t i = 11; i < w.size(); i++) {
        if (w[i] == "hide") f.hidden = true;
        if (w[i].substr(0, 2) == "q=") q0 = (float)atof(w[i].c_str() + 2);
        if (w[i].substr(0, 5) == "calm=") calm = atoi(w[i].c_str() + 5);
        if (w[i].substr(0, 6) == "color=") hexCol(w[i].substr(6), f.col), own = true;
      }
      f.war = calm == 0;
      f.play = false;
      auto q = split(w.size() > 10 ? w[10] : "0,1,3a6b46,eeeeee,222222,cc3333", ',');
      f.flag.layout = (uint8_t)atoi(q[0].c_str());
      f.flag.emblem = (uint8_t)atoi(q[1].c_str());
      for (int j = 0; j < 3; j++) hexCol(q[2 + j], f.flag.c[j]);
      hexCol(q[5], f.flag.ec);
      for (int k = 0; k < 3 && !own; k++) f.col[k] = f.flag.c[0][k];
      int h = hold(f.town);
      float st = G.nat[h].stab;
      string e;
      int n = createFaction(f, e);
      if (n < 0) {
        oops(s.file + ": " + w[2] + ": " + e);
        continue;
      }
      G.nat[n].code = w[1];
      if (q0 > 0) G.nat[n].q = q0;
      if (calm) G.pact[K(n, h)] = calm;
      G.nat[h].stab = st;
      for (auto& u : G.units)
        if (u.nat == h) u.org = .85f, u.rest = false;
    }
  for (auto& w : s.cmd) {
    if ((w[0] == "hold" || w[0] == "occupy") && w.size() > 8) {
      int n = code(w[1], w[0]), f = code(w[2], w[0]);
      if (n >= 0 && f >= 0) patch(n, f, w, 3, w[0] == "hold");
      if (n >= 0 && w[0] == "hold") {  // spread the fighters over everything they hold
        auto l = townsOf(n);
        for (auto& u : G.units)
          if (u.nat == n && !u.dead && l.size()) u.a = l[rint_((int)l.size())], u.p = W.node[u.a];
      }
    } else if (w[0] == "rackets") {  // rackets CODE cocaine=3 protection=2 ...
      int n = code(w[1], "rackets");
      vector<std::pair<int, float>> l;
      for (size_t i = 2; i < w.size(); i++) {
        auto e = w[i].find('=');
        int r = -1;
        for (int k = 0; k < RACKETN; k++)
          if (e != string::npos && w[i].substr(0, e) == RACKET[k].key) r = k;
        if (r < 0)
          oops(s.file + ": unknown racket " + w[i]);
        else
          l.push_back({r, clampv((float)atof(w[i].c_str() + e + 1), 0.f, 6.f)});
      }
      if (n >= 0 && G.nat[n].kind) rootCrime(n, G.crime[n].home >= 0 ? G.crime[n].home : G.nat[n].cap, G.crime[n].mob, l);
    } else if (w[0] == "home") {  // home CODE Town
      int n = code(w[1], "home");
      for (int t = 0; t < W.NT && n >= 0; t++)
        if (hold(t) == n && W.town[t].name == w[2]) G.nat[n].cap = t;
    } else if (w[0] == "sit" && &s == &today) {
      int y, m, d;
      if (sscanf(w[1].c_str(), "%d-%d-%d", &y, &m, &d) == 3)
        for (size_t i = 2; i < w.size(); i++)
          if (int n = code(w[i], "sit"); n >= 0) G.nat[n].sit = dayNo(y, m, d) - dayNo(G.y0, G.m0, G.d0);
    } else if (w[0] == "feel" && w.size() > 3) {
      int a = code(w[1], "feel"), b = code(w[2], "feel");
      if (a >= 0 && b >= 0) G.hist[K(a, b)] = (int8_t)atoi(w[3].c_str());
    } else if (w[0] == "pals") {
      int a = code(w[1], "pals"), b = code(w[2], "pals");
      if (a >= 0 && b >= 0) G.ally[a * MAXN + b] = G.ally[b * MAXN + a] = 1, G.hist[K(a, b)] = 70;
    }
  }
  for (auto& w : s.cmd)
    if (w[0] == "war") {  // war "Name" A B / C D
      War x;
      x.name = w[1];
      bool b = false;
      for (size_t i = 2; i < w.size(); i++) {
        if (w[i] == "/") {
          b = true;
          continue;
        }
        int n = code(w[i], "war");
        if (n >= 0 && G.nat[n].alive) (b ? x.B : x.A).push_back(n);
      }
      if (x.A.empty() || x.B.empty()) {
        oops(s.file + ": nobody to fight in " + w[1]);
        continue;
      }
      x.id = G.uid++;
      x.since = 0;
      x.grand = &s != &today;
      side(x.A, 60);
      side(x.B, 60);
      for (int a : x.A)
        for (int c : x.B) {
          G.hist[K(a, c)] = -80;
          G.ally[a * MAXN + c] = G.ally[c * MAXN + a] = 0;
          G.pact[K(a, c)] = 0;
        }
      G.wars.push_back(x);
      rebuildIndex();
    } else if (w[0] == "on" && w.size() > 3) {
      Dated d;
      int y, m, k;
      if (sscanf(w[1].c_str(), "%d-%d-%d", &y, &m, &k) != 3) continue;
      d.day = dayNo(y, m, k) - dayNo(s.y, s.m, s.d);
      d.what = w[2];
      auto num = [&](size_t i) { return i < w.size() ? code(w[i], "on " + w[1]) : -1; };
      if (d.what == "war" || d.what == "truce")
        d.a = num(3), d.b = num(4);
      else if (d.what == "join")  // join WHO with FRIEND against ENEMY
        d.a = num(3), d.b = num(5), d.c = num(7);
      else if (d.what == "land")  // land WHO brigades lon lat
        d.a = num(3), d.n = atoi(w[4].c_str()), d.p = lonlat((float)atof(w[5].c_str()), (float)atof(w[6].c_str()));
      else if (d.what == "say")
        d.text = w[3], d.a = num(4);  // say "What" CODE puts it at that country's capital
      else {
        oops("unknown event " + d.what);
        continue;
      }
      G.dated.push_back(d);
    }
  rebuildIndex();
  tidyArmies();
  std::stable_sort(G.dated.begin(), G.dated.end(), [](const Dated& a, const Dated& b) { return a.day < b.day; });
}

/* ---------- history as it comes ---------- */
static bool doable(const Dated& d) {
  if (d.what == "say") return true;
  if (d.a < 0 || !G.nat[d.a].alive) return false;
  if (d.what == "land") return true;
  if (d.b < 0 || !G.nat[d.b].alive) return false;
  if (d.what == "war") return !atWar(d.a, d.b) && !friendly(d.a, d.b);
  if (d.what == "truce") return atWar(d.a, d.b);
  return d.c >= 0 && G.nat[d.c].alive && !atWar(d.a, d.b) && atWar(d.b, d.c) && !atWar(d.a, d.c);
}
static void landAt(const Dated& d) {
  int b = -1;
  float bd = 1e9f;
  for (int t = 0; t < W.NT; t++)
    if (friendly(d.a, hold(t))) {
      float q = len(W.node[t] - d.p);
      if (q < bd) bd = q, b = t;
    }
  if (b < 0 || bd > 60) return;
  auto& N = G.nat[d.a];
  N.seq[0] += d.n / 2;
  for (int i = 0; i < d.n; i++) {
    auto& u = addUnit(d.a, N.temps[i % 4 == 1 && (int)N.temps.size() > 2 ? 2 : 0], b);
    u.org = .9f;
    u.mode = d.a == G.player ? DEFEND : ATTACK;
  }
  say(N.name + " has landed " + std::to_string(d.n) + " brigades at " + W.town[b].name, 3, W.node[b], {d.a});
}
void runDated(int i) {
  Dated d = G.dated[i];
  if (!doable(d)) return;
  if (d.what == "say")
    return say(d.text, 3,
               d.a >= 0        ? W.node[G.nat[d.a].cap]
               : G.player >= 0 ? W.node[G.nat[G.player].cap]
                               : V2{1950, 0},
               {G.player});
  if (d.what == "land") return landAt(d);
  if (d.what == "truce") {  // everyone keeps what they hold
    for (auto& w : G.wars) {
      auto in = [](const vector<int>& v, int x) { return std::count(v.begin(), v.end(), x) > 0; };
      if (!((in(w.A, d.a) && in(w.B, d.b)) || (in(w.B, d.a) && in(w.A, d.b)))) continue;
      for (auto& t : G.ts)
        if ((in(w.A, t.hold) && in(w.B, t.legal)) || (in(w.B, t.hold) && in(w.A, t.legal))) t.legal = t.hold;
      G.keepNote = true;
      makePeace(w.id, WHITE, w.A[0]);
      G.keepNote = false;
      return;
    }
    return;
  }
  if (d.what == "war") {
    G.pact[K(d.a, d.b)] = 0;
    declareWar(d.a, d.b, true);
    for (auto& w : G.wars)
      if (std::count(w.A.begin(), w.A.end(), d.a) && std::count(w.B.begin(), w.B.end(), d.b)) w.grand = true;
    return;
  }
  for (auto& w : G.wars)
    for (int k = 0; k < 2; k++) {
      auto& f = k ? w.B : w.A;
      auto& e = k ? w.A : w.B;
      if (std::count(f.begin(), f.end(), d.b) && std::count(e.begin(), e.end(), d.c)) return joinWar(w, d.a, k == 0);
    }
}
void datedEvents() {
  if (!G.follow) return;
  for (size_t i = 0; i < G.dated.size(); i++) {
    auto& d = G.dated[i];
    if (d.done || d.day > G.day()) continue;
    d.done = true;
    if (!doable(d)) continue;
    if (d.what == "truce" && G.player >= 0 && d.day > 0 && inWar(G.player) && (atWar(G.player, d.a) || atWar(G.player, d.b))) {
      Ask a;
      a.id = G.uid++;
      a.kind = 7;
      a.data = (int)i;
      a.from = atWar(G.player, d.a) ? d.a : d.b;
      a.title = "Ceasefire";
      a.text = "This is the day the real war stopped. Everyone would keep the ground they hold.";
      a.opts = {"Stop the war", "Fight on"};
      G.asks.push_back(a);
    } else if (d.a == G.player && G.player >= 0 && d.what != "say" && d.what != "land" && d.what != "truce") {
      Ask a;
      a.id = G.uid++;
      a.kind = 7;
      a.data = (int)i;
      a.from = d.what == "war" ? d.b : d.c;
      a.title = "History is watching";
      a.text = d.what == "war"
                   ? "This is the day your country went to war with " + G.nat[d.b].name + ". Do you?"
                   : "This is the day your country joined " + G.nat[d.b].name + " against " + G.nat[d.c].name + ". Do you?";
      a.opts = {"Go to war", "Stay out"};
      G.asks.push_back(a);
    } else
      runDated((int)i);
  }
}
