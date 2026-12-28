// Watching the war back, and turning it into a video.
#include <filesystem>
#include <set>
#include "fx.h"
#include "video.h"
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
namespace ui {
using namespace ImGui;
static Game* kept = nullptr;
static bool keptMenu = false, keptPause = true;
static Cam keptCam;
static MapStyle keptStyle;
static int atDay = -1, format = 0, look = 0, lens = 0, secs = 1;
static float play = 0;
static bool rolling = true, made = false;
static string outFile, trouble, title;
static char titleBuf[64] = "";
static vector<std::pair<int, int>> townCell;
struct Focus {
  float x, y, r;
};
static vector<Focus> path;
static Focus whole;
struct Film {
  bool on = false;
  int w = 0, h = 0, frame = 0, frames = 0;
};
static Film film;
static const int LEN[] = {15, 30, 60};
static const char* FMT[] = {"Vertical, 1080 x 1920", "Wide, 1920 x 1080", "Square, 1080 x 1080"};
static const int FW[] = {1080, 1920, 1080}, FH[] = {1920, 1080, 1080};
bool filming(int& w, int& h) {
  if (!film.on) return false;
  w = film.w, h = film.h;
  return true;
}
float filmProgress() { return film.frames ? float(film.frame) / film.frames : 0; }
static void wars(const ReplayDay& d) {
  static vector<uint32_t> was;
  if (was == d.wars && !G.wars.empty() == !d.wars.empty()) return;
  was = d.wars;
  G.wars.clear();
  int N = (int)G.nat.size();
  for (uint32_t v : d.wars) {
    War w;
    w.id = (int)G.wars.size() + 1;
    w.since = d.day;
    w.A = {int(v >> 16)};
    w.B = {int(v & 65535)};
    if (w.A[0] < N && w.B[0] < N) G.wars.push_back(w);
  }
  rebuildIndex();
  view::refreshColours();
}
static void rewindAll() {
  size_t k = 0;
  for (auto& n : G.nat) n.cells = 0;
  for (uint32_t v : rec.base) {
    uint16_t o = uint16_t(v >> 16);
    int c = v & 65535;
    std::fill_n(G.own.begin() + k, c, o);
    if (o != SEA && o < G.nat.size()) G.nat[o].cells += c;
    k += c;
  }
  allDirty = true;
  atDay = -1;
}
static void holds() {
  for (auto& [c, t] : townCell)
    if (G.own[c] != SEA && G.own[c] < G.nat.size()) G.ts[t].hold = G.own[c];
  for (auto& n : G.nat) n.alive = n.cells > 0;
}
static void seek(int day, bool bang) {
  int n = (int)rec.days.size();
  day = clampv(day, -1, n - 1);
  if (day < atDay) rewindAll();
  if (day == atDay) return;
  while (atDay < day) {
    auto& d = rec.days[++atDay];
    for (size_t i = 0; i + 1 < d.runs.size(); i += 2) {
      uint16_t o = uint16_t(d.runs[i + 1] >> 16);
      if (o != SEA && o >= G.nat.size()) continue;
      int a = (int)d.runs[i], l = d.runs[i + 1] & 65535;
      for (int c = a; c < a + l; c++) setCell(c, o);
    }
    if (bang)
      for (auto& h : d.hits) G.booms.push_back({{h[0], h[1]}, 1.4f, 0, 0});
  }
  holds();
  if (atDay >= 0) wars(rec.days[atDay]);
}
static void plan() {  // where the camera looks on each day: wherever the ground is changing
  int n = (int)rec.days.size(), me = kept ? kept->player : -1;
  struct Sum {
    double w = 0, x = 0, y = 0, xx = 0, yy = 0;
  };
  vector<Sum> s(n);
  Sum all;
  auto put = [](Sum& q, float x, float y, float w) {
    q.w += w, q.x += w * x, q.y += w * y, q.xx += w * x * x, q.yy += w * y * y;
  };
  for (int i = 0; i < n; i++) {
    auto& d = rec.days[i];
    for (size_t k = 0; k + 1 < d.runs.size(); k += 2) {
      int o = d.runs[k + 1] >> 16;
      if (o >= (int)G.nat.size()) continue;
      float w = std::min(40.f, float(d.runs[k + 1] & 65535));
      if (lens == 0 && me >= 0) {
        bool mine = o == me;
        for (uint32_t v : d.wars)
          mine |= (int(v >> 16) == me && (int(v & 65535)) == o) || ((int(v & 65535)) == me && int(v >> 16) == o);
        if (!mine) continue;
      }
      V2 p = W.cellPos((int)d.runs[k]);
      put(s[i], p.x, p.y, w);
      put(all, p.x, p.y, w);
    }
  }
  auto focusOf = [&](const Sum& q, Focus f) {
    if (q.w < 3) return f;
    float x = float(q.x / q.w), y = float(q.y / q.w);
    float r = (float)std::sqrt(std::max(0., q.xx / q.w - x * x) + std::max(0., q.yy / q.w - y * y));
    return Focus{x, y, clampv(r * 1.9f + 5, 9.f, 700.f)};
  };
  V2 c = me >= 0 ? W.node[G.nat[me].cap] : V2{1900, W.y0 + 620};
  whole = focusOf(all, {c.x, c.y, me >= 0 ? clampv(std::sqrt(G.nat[me].cells) * .35f, 14.f, 300.f) : 500.f});
  if (lens == 2) whole = {keptCam.x, keptCam.y, 400 / keptCam.z};
  path.assign(n, whole);
  if (lens == 2) return;
  int R = clampv(n / 9, 6, 60);
  Focus last = whole;
  for (int i = 0; i < n; i++) {
    Sum q;
    for (int k = std::max(0, i - R); k <= std::min(n - 1, i + R); k++) {
      double g = 1 - std::abs(k - i) / double(R + 1);
      q.w += s[k].w * g, q.x += s[k].x * g, q.y += s[k].y * g, q.xx += s[k].xx * g, q.yy += s[k].yy * g;
    }
    Focus f = focusOf(q, last);
    f.x = f.x * .7f + whole.x * .3f, f.y = f.y * .7f + whole.y * .3f, f.r = std::max(f.r, whole.r * .35f);
    path[i] = last = f;
  }
  for (int pass = 0; pass < 3; pass++)  // no jerks
    for (int i = 1; i + 1 < n; i++)
      path[i] = {(path[i - 1].x + path[i].x * 2 + path[i + 1].x) / 4, (path[i - 1].y + path[i].y * 2 + path[i + 1].y) / 4,
                 (path[i - 1].r + path[i].r * 2 + path[i + 1].r) / 4};
}
bool openReplay() {
  if (replaying || rec.days.size() < 8) return false;
  kept = new Game(G);
  keptMenu = menu, keptPause = paused, keptCam = cam, keptStyle = style;
  recPause(true);
  townCell.clear();
  for (int t = 0; t < W.NT; t++)
    if (int c = W.cell(W.node[t]); c >= 0) townCell.push_back({c, t});
  G.units.clear(), G.convoys.clear(), G.flights.clear(), G.battles.clear(), G.fleets.clear(), G.landings.clear(), G.asks.clear(),
      G.clashes.clear();
  for (auto& s : G.ts) s.hit = 0;
  supplyLines.clear();
  replaying = true;
  paused = true, menu = false;
  sel.clear(), selFleet.clear();
  style.mode = look && kept->player >= 0 ? 0 : 1, style.news = look == 2;
  style.supply = false;
  play = 0, rolling = true, made = false, trouble.clear();
  if (!titleBuf[0] || title.empty())
    snprintf(titleBuf, 64, "%s",
             kept->player >= 0     ? kept->nat[kept->player].name.c_str()
             : kept->scene.empty() ? "The world"
                                   : kept->scene.c_str());
  title = titleBuf;
  fx::reset();
  rewindAll();
  plan();
  seek(0, false);
  view::refreshColours();
  return true;
}
void closeReplay() {
  if (!replaying) return;
  if (film.on) videoClose(), film.on = false;
  G = std::move(*kept);
  delete kept;
  kept = nullptr;
  replaying = false;
  menu = keptMenu, paused = true, cam = keptCam, style = keptStyle;
  focus({cam.x, cam.y}, cam.z);
  fx::reset();
  rebuildIndex();
  allDirty = true;
  view::refreshColours();
  recPause(false);
  if (G.player >= 0) supplyNet(G.player);
}
void replaySeek(float day) {
  play = clampv(day, 0.f, rec.days.size() - 1.f);
  seek((int)play, true);
}
static void aim(float w, float h, float t) {  // t in days
  int n = (int)path.size();
  float k = clampv(t, 0.f, n - 1.f);
  int i = (int)k, j = std::min(n - 1, i + 1);
  float a = k - i;
  Focus f = {path[i].x + (path[j].x - path[i].x) * a, path[i].y + (path[j].y - path[i].y) * a,
             path[i].r + (path[j].r - path[i].r) * a};
  float over = clampv((t - (n - 1)) / std::max(1.f, n * .10f), 0.f, 1.f);  // the last breath pulls back to show it all
  over = over * over * (3 - 2 * over);
  f = {f.x + (whole.x - f.x) * over, f.y + (whole.y - f.y) * over, f.r + (whole.r * 1.12f - f.r) * over};
  cam.x = f.x, cam.y = f.y;
  cam.z = clampv(std::min(w, h * .62f) / (2 * f.r), .55f, 20.f);
  cam.tilt = 0;
}
static void words(ImDrawList* d, ImFont* f, float sz, ImVec2 p, ImU32 c, const string& t, float align = 0) {
  ImVec2 z = f->CalcTextSizeA(sz, 1e9f, 0, t.c_str());
  p.x -= z.x * align;
  int a = (c >> 24);
  for (int i = 1; i <= 3; i++) d->AddText(f, sz, {p.x, p.y + i * sz * .035f}, IM_COL32(0, 0, 0, a * 90 / 255), t.c_str());
  d->AddText(f, sz, p, c, t.c_str());
}
static void overlay_(ImVec2 o, ImVec2 z, float t) {
  auto* d = GetBackgroundDrawList();
  float u = std::min(z.x, z.y) / 1080.f;
  int n = (int)rec.days.size(), i = clampv((int)t, 0, n - 1);
  bool tall = z.y > z.x * 1.2f;
  // darken the edges so words stay readable
  float low = (tall ? 700 : 340) * u;
  float full = o.y + z.y - (tall ? 430 : 120) * u;
  if (bare)
    full = o.y + z.y + 99;
  else {
    d->AddRectFilledMultiColor(o, {o.x + z.x, o.y + 330 * u}, IM_COL32(4, 6, 9, 205), IM_COL32(4, 6, 9, 205),
                               IM_COL32(4, 6, 9, 0), IM_COL32(4, 6, 9, 0));
    d->AddRectFilledMultiColor({o.x, o.y + z.y - low}, {o.x + z.x, full}, IM_COL32(4, 6, 9, 0), IM_COL32(4, 6, 9, 0),
                               IM_COL32(4, 6, 9, 238), IM_COL32(4, 6, 9, 238));
    d->AddRectFilled({o.x, full}, {o.x + z.x, o.y + z.y}, IM_COL32(4, 6, 9, 238));
  }
  // armies
  static vector<ReplayDot> A, Bq;
  int ia = i;
  while (ia > 0 && rec.days[ia].dots.empty()) ia--;
  int ib = std::min(n - 1, ia + 1);
  while (ib < n - 1 && rec.days[ib].dots.empty()) ib++;
  std::unordered_map<int, V2> nx;
  for (auto& q : rec.days[ib].dots) nx[q.id] = {q.x / 16.f, q.y / 16.f + W.y0};
  float k = ib > ia ? clampv((t - ia) / (ib - ia), 0.f, 1.f) : 0;
  d->PushClipRect(o, {o.x + z.x, o.y + z.y}, true);
  float w = clampv(cam.z * (tall ? 4.2f : 3.f), 17.f, 46.f) * u;
  std::unordered_set<int64_t> taken;
  for (auto& q : rec.days[ia].dots) {
    if (q.nat >= G.nat.size()) continue;
    V2 p = {q.x / 16.f, q.y / 16.f + W.y0};
    auto it = nx.find(q.id);
    if (it != nx.end() && len(it->second - p) < 30) p = p + (it->second - p) * k;
    V2 s = view::project(p);
    if (s.x < o.x || s.y < o.y || s.x > o.x + z.x || s.y > full - 40 * u) continue;
    if (!taken.insert(int64_t(s.x / w) << 36 | int64_t(s.y / w * 1.4f) << 12 | q.nat).second) continue;
    ImVec2 a = {s.x - w / 2, s.y - w * .33f}, b = {s.x + w / 2, s.y + w * .33f};
    auto& c = G.nat[q.nat];
    ImU32 col = look && kept->player >= 0
                    ? sideCol(q.nat, 1)
                    : ColorConvertFloat4ToU32({.35f + c.col[0] * .65f, .35f + c.col[1] * .65f, .35f + c.col[2] * .65f, 1});
    d->AddRectFilled({a.x + 1.5f, a.y + 2}, {b.x + 1.5f, b.y + 2}, IM_COL32(0, 0, 0, 90));
    d->AddRectFilled(a, b, col);
    if (w > 9 * u) natoIcon(d, a, b, q.icon, IM_COL32(12, 14, 18, 240), std::max(1.f, w / 22));
    d->AddRect(a, b, IM_COL32(12, 14, 18, 240));
  }
  d->PopClipRect();
  if (bare) return;
  bool nw = style.news;
  ImFont *big = nw ? fNewsB : fBold, *mid_ = nw ? fNewsB : fHead;
  ImU32 gold = nw ? IM_COL32(255, 235, 40, 255) : IM_COL32(255, 206, 96, 255);
  float cx = o.x + z.x / 2;
  string T = titleBuf;
  for (char& c : T)
    if (c >= 'a' && c <= 'z') c -= 32;
  float ts = (nw ? 82 : 104) * u, tw = big->CalcTextSizeA(ts, 1e9f, 0, T.c_str()).x;
  if (tw > z.x * .9f) ts *= z.x * .9f / tw;
  words(d, big, ts, {cx, o.y + (tall ? 96 : 34) * u}, IM_COL32(255, 252, 242, 255), T, .5f);
  words(d, mid_, (nw ? 44 : 58) * u, {cx, o.y + ((tall ? 96 : 34) * u + ts * (nw ? 1.25f : 1.04f))}, gold,
        dateStr(rec.days[i].day * TICKS), .5f);
  // the last big thing that happened
  float span = n / float(LEN[secs]);  // days in a second of film
  const ReplayNews* best = nullptr;
  int bi = -1;
  for (int j = i; j >= 0 && j > i - span * 2.6f - 1; j--) {
    for (auto& q : rec.days[j].news) {
      if (!q.mine && kept->player >= 0) {  // somebody else's news only counts if it's in the picture
        V2 s = view::project(q.p);
        if (s.x < o.x || s.y < o.y + 200 * u || s.x > o.x + z.x || s.y > full) continue;
      }
      if (!best || (q.mine && !best->mine && i - bi > span * 1.1f)) best = &q, bi = j;
    }
    if (best && best->mine) break;
  }
  float by = o.y + z.y - (tall ? 470 : 214) * u;
  if (best) {
    float a = clampv((span * 2.6f + 1 - (t - bi)) / (span * .5f), 0.f, 1.f);
    if (nw) {
      float W_ = z.x * (tall ? .84f : .56f), h = newsWords(nullptr, 46 * u, {0, 0}, W_, best->t, a, true);
      d->AddRectFilled({cx - W_ / 2 - 30 * u, by - h - 26 * u}, {cx + W_ / 2 + 30 * u, by + 14 * u},
                       IM_COL32(12, 12, 12, int(236 * a)));
      d->AddRectFilled({cx - W_ / 2 - 30 * u, by - h - 26 * u}, {cx + W_ / 2 + 30 * u, by - h - 20 * u},
                       IM_COL32(255, 235, 40, int(255 * a)));
      newsWords(d, 46 * u, {cx - W_ / 2, by - h - 6 * u}, W_, best->t, a, true);
    } else {
      ImVec2 q = fHead->CalcTextSizeA(50 * u, 1e9f, z.x * .86f, best->t.c_str());
      d->AddRectFilled({cx - q.x / 2 - 26 * u, by - q.y - 14 * u}, {cx + q.x / 2 + 26 * u, by + 14 * u},
                       IM_COL32(150, 32, 24, int(225 * a)), 5 * u);
      d->AddText(fHead, 50 * u, {cx - q.x / 2, by - q.y}, IM_COL32(255, 250, 240, int(255 * a)), best->t.c_str(), nullptr,
                 z.x * .86f);
    }
    if (a > .3f) {
      V2 s = view::project(best->p);
      float r = 30 * u * (1 + .5f * std::fmod(t / std::max(.1f, span) * 1.6f, 1.f));
      if (s.x > o.x && s.x < o.x + z.x && s.y > o.y && s.y < o.y + z.y)
        d->AddCircle({s.x, s.y}, r, IM_COL32(255, 235, 200, int(200 * a)), 0, 4 * u);
    }
  }
  // who has gained and lost
  int me = kept->player;
  static std::set<int> mine;  // me, and everyone who ever fought me in this film
  static const uint32_t* mineOf = nullptr;
  if (mineOf != rec.base.data()) {
    mineOf = rec.base.data();
    mine = {me};
    for (auto& q : rec.days)
      for (uint32_t v : q.wars) {
        if (int(v >> 16) == me) mine.insert(int(v & 65535));
        if ((int(v & 65535)) == me) mine.insert(int(v >> 16));
      }
  }
  vector<std::pair<float, int>> l;
  static vector<float> first;
  static const uint32_t* firstOf = nullptr;
  if (firstOf != rec.base.data() || first.size() != G.nat.size()) {
    firstOf = rec.base.data();
    first.assign(G.nat.size(), 0);
    for (uint32_t v : rec.base)
      if ((v >> 16) < G.nat.size()) first[v >> 16] += v & 65535;
  }
  for (int q = 0; q < (int)G.nat.size(); q++) {
    float now = G.nat[q].cells, ch = std::fabs(now - first[q]);
    if (q == me) ch += 1e9f;
    if (me >= 0 && mine.size() > 1 && !mine.count(q)) continue;
    if (now + first[q] > 30 && ch > 60) l.push_back({ch, q});
  }
  std::sort(l.rbegin(), l.rend());
  int show = std::min((int)l.size(), 3);
  float rowH = 82 * u, y = o.y + z.y - (tall ? 410 : 96) * u, half = z.x / std::max(1, show);
  for (int q = 0; q < show; q++) {
    int c = l[q].second;
    float now = G.nat[c].cells, was = first[c];
    char b[48];
    if (was < 60 || now > was * 6)
      snprintf(b, 48, "%s sq km", num(now * 13.7).c_str());
    else
      snprintf(b, 48, std::fabs(now / was - 1) < .01f ? "%+.1f%% land" : "%+.0f%% land", (now / was - 1) * 100);
    if (now < 1) snprintf(b, 48, "gone");
    ImU32 col = now >= was ? IM_COL32(140, 222, 146, 255) : IM_COL32(248, 128, 112, 255);
    if (tall) {
      float x = o.x + 90 * u, yy = y + q * rowH;
      drawFlag(d, {x, yy + 4 * u}, 76 * u, G.nat[c]);
      words(d, fHead, 48 * u, {x + 98 * u, yy}, IM_COL32(245, 245, 240, 255), G.nat[c].name);
      words(d, fHead, 48 * u, {o.x + z.x - 90 * u, yy}, col, b, 1);
    } else {
      float x = o.x + half * q + 60 * u;
      drawFlag(d, {x, y + 8 * u}, 66 * u, G.nat[c]);
      words(d, fHead, 38 * u, {x + 84 * u, y - 4 * u}, IM_COL32(245, 245, 240, 255), G.nat[c].name);
      words(d, fHead, 34 * u, {x + 84 * u, y + 36 * u}, col, b);
    }
  }
  words(d, fBold, 40 * u, {cx, o.y + z.y - (tall ? 128 : 46) * u * (tall ? 1 : 0) - (tall ? 0 : 0) + (tall ? 0 : -1e5f)},
        IM_COL32(255, 255, 255, 170), "FAULT LINES", .5f);
  float pr = clampv(t / std::max(1, n - 1), 0.f, 1.f);
  d->AddRectFilled({o.x, o.y + z.y - 8 * u}, {o.x + z.x * pr, o.y + z.y}, IM_COL32(255, 206, 96, 255));
}
void openFolder(const string& d) {
  std::error_code ec;
  std::filesystem::create_directories(d, ec);
#ifdef _WIN32
  string w = std::filesystem::absolute(d, ec).string();
  ShellExecuteA(nullptr, "open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}
static void showFolder(const string& f) {
#ifdef _WIN32
  string w = f;
  for (char& c : w)
    if (c == '/') c = '\\';
  ShellExecuteA(nullptr, "open", "explorer.exe", ("/select,\"" + w + "\"").c_str(), nullptr, SW_SHOWNORMAL);
#else
  (void)f;
#endif
}
bool startFilm(const string& dir) {
  static int k = 0;
  char n[64];
  string base = titleBuf;
  for (char& c : base)
    if (!isalnum((unsigned char)c)) c = ' ';
#ifdef _WIN32
  CreateDirectoryA(dir.c_str(), nullptr);
#else
  mkdir(dir.c_str(), 0755);
#endif
  struct stat st;
  do {
    snprintf(n, 64, " %d.mp4", ++k);
    outFile = dir + "/" + base + n;
  } while (!stat(outFile.c_str(), &st));
  film.w = FW[format], film.h = FH[format];
  film.frames = (LEN[secs] + 2) * 30;
  film.frame = 0;
  if (!videoOpen(outFile.c_str(), film.w, film.h, 30, format == 2 ? 9000 : 12000)) {
    videoClose();
    trouble = "Couldn't write " + outFile;
    return false;
  }
  trouble.clear();
  film.on = true;
  made = false;
  rewindAll();
  fx::reset();
  seek(0, false);
  return true;
}
void filmed(const uint8_t* px) {  // one finished frame, bottom row first
  if (!film.on) return;
  bool ok = videoFrame(px);
  film.frame++;
  if (!ok || film.frame >= film.frames) {
    videoClose();
    film.on = false;
    made = ok;
    if (!ok) trouble = "The video could not be finished";
    play = 0;
    seek(0, false);
  }
}
void replaySetup(int f, int s, int lk) { format = f, secs = s, look = lk; }
string replayFile() { return made ? outFile : ""; }
// before the map is drawn: put the world and the camera where they should be
void replayFrame(float dt, float w, float h) {
  int n = (int)rec.days.size();
  if (film.on) {
    float t = float(film.frame) / (LEN[secs] * 30) * n;
    seek(std::min(n - 1, (int)t), true);
    aim((float)film.w, (float)film.h, t);
    play = t;
    return;
  }
  if (rolling) play += dt * n / LEN[secs];
  if (play > n * 1.12f) play = 0;
  seek(std::min(n - 1, (int)play), rolling);
  float a = float(FW[format]) / FH[format], fh = h, fw = h * a;
  if (fw > w) fw = w, fh = w / a;
  aim(fw, fh, play);
}
void replayDraw(const string& dir) {
  auto z = GetIO().DisplaySize;
  int n = (int)rec.days.size();
  if (film.on || bare) {
    overlay_({0, 0}, z, play);
    return;
  }
  float a = float(FW[format]) / FH[format], fh = z.y, fw = z.y * a;
  if (fw > z.x) fw = z.x, fh = z.x / a;
  ImVec2 o = {(z.x - fw) / 2, (z.y - fh) / 2};
  auto* d = GetBackgroundDrawList();
  if (o.x > 1)
    d->AddRectFilled({0, 0}, {o.x, z.y}, IM_COL32(6, 8, 11, 225)), d->AddRectFilled({o.x + fw, 0}, z, IM_COL32(6, 8, 11, 225));
  if (o.y > 1)
    d->AddRectFilled({0, 0}, {z.x, o.y}, IM_COL32(6, 8, 11, 225)), d->AddRectFilled({0, o.y + fh}, z, IM_COL32(6, 8, 11, 225));
  overlay_(o, {fw, fh}, play);
  SetNextWindowPos({16 * S, z.y / 2}, ImGuiCond_Always, {0, .5f});
  SetNextWindowSize({310 * S, 0});
  Begin("##replay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
  PushFont(fHead, 22 * S);
  TextUnformatted("Your war, played back");
  PopFont();
  if (Button(rolling ? "Pause" : "Play", {90 * S, 0})) rolling = !rolling;
  SameLine();
  SetNextItemWidth(-1);
  float p = std::min(play, n - 1.f);
  if (SliderFloat("##t", &p, 0, n - 1.f, "")) play = p, rolling = false;
  Spacing();
  TextDisabled("Title");
  SetNextItemWidth(-1);
  InputText("##title", titleBuf, 64);
  SetNextItemWidth(-1);
  Combo("##f", &format, FMT, 3);
  static const char* ln[] = {"15 seconds", "30 seconds", "60 seconds"};
  SetNextItemWidth(-1);
  if (Combo("##l", &secs, ln, 3)) play = 0;
  static const char* lk[] = {"Every country in its own colour", "Friend and enemy colours", "News video"};
  SetNextItemWidth(-1);
  if (Combo("##k", &look, lk, 3))
    style.mode = look && kept->player >= 0 ? 0 : 1, style.news = look == 2, G.player = kept->player, view::refreshColours();
  static const char* le[] = {"Follow my fighting", "Follow the biggest changes", "Stay where I was looking"};
  SetNextItemWidth(-1);
  if (Combo("##e", &lens, le, 3)) plan();
  Spacing();
  PushStyleColor(ImGuiCol_Button, {.13f, .36f, .50f, 1});
  if (Button("Make the video", {-1, 38 * S})) startFilm(dir);
  PopStyleColor();
  if (!trouble.empty()) TextColored(cBad, "%s", trouble.c_str());
  if (made) {
    PushTextWrapPos();
    TextColored(cGood, "Saved in the videos folder next to the game. There's no sound in it, so add a track when you post it.");
    PopTextWrapPos();
    if (Button("Show me the file", {-1, 0})) showFolder(outFile);
  }
  if (Button("Back to the game", {-1, 0}) || IsKeyPressed(ImGuiKey_Escape, false)) {
    End();
    closeReplay();
    return;
  }
  End();
}
}  // namespace ui
