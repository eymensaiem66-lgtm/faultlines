// Remembers how the map changed, day by day, so a whole war can be played back.
#include "game.h"
Replay rec;
static bool on_ = false;
static vector<int> touched;
void recCell(int c) {
  if (on_) touched.push_back(c);
}
void recPause(bool p) { on_ = !p; }
void recStart() {
  rec = Replay();
  touched.clear();
  for (size_t i = 0; i < G.own.size();) {
    size_t j = i;
    while (j < G.own.size() && G.own[j] == G.own[i] && j - i < 65535) j++;
    rec.base.push_back(uint32_t(G.own[i]) << 16 | uint32_t(j - i));
    i = j;
  }
  rec.first = G.day();
  on_ = true;
}
void recHit(V2 p, int kind) {
  if (on_ && rec.now.hits.size() < 60) rec.now.hits.push_back({p.x, p.y, (float)kind});
}
void recNews(const string& t, V2 p, bool mine) {
  if (on_) rec.now.news.push_back({t, p, mine});
}
void recDay() {
  if (!on_) return;
  auto& d = rec.now;
  d.day = G.day();
  std::sort(touched.begin(), touched.end());
  touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
  for (size_t i = 0; i < touched.size();) {
    size_t j = i + 1;
    uint16_t v = G.own[touched[i]];
    while (j < touched.size() && touched[j] == touched[j - 1] + 1 && G.own[touched[j]] == v && j - i < 65535) j++;
    d.runs.push_back((uint32_t)touched[i]);
    d.runs.push_back(uint32_t(v) << 16 | uint32_t(j - i));
    i = j;
  }
  touched.clear();
  for (auto& w : G.wars)
    for (int a : w.A)
      for (int b : w.B) d.wars.push_back(uint32_t(a) << 16 | uint32_t(b));
  if (d.day % 2 == 0)
    for (auto& u : G.units)
      if (!u.dead && (u.nat == G.player || inWar(u.nat)) && d.dots.size() < 2600)
        d.dots.push_back({u.id, uint16_t(u.p.x * 16), uint16_t((u.p.y - W.y0) * 16), (uint16_t)u.nat, (uint8_t)unitIcon(u.bns)});
  rec.days.push_back(std::move(d));
  rec.now = ReplayDay();
  if (rec.days.size() > 6000) {  // sixteen years is plenty: fold the oldest month into the start
    vector<uint16_t> g;
    g.reserve(G.own.size());
    for (uint32_t v : rec.base) g.insert(g.end(), v & 65535, uint16_t(v >> 16));
    for (int k = 0; k < 30; k++)
      for (size_t i = 0; i + 1 < rec.days[k].runs.size(); i += 2)
        std::fill_n(g.begin() + rec.days[k].runs[i], rec.days[k].runs[i + 1] & 65535, uint16_t(rec.days[k].runs[i + 1] >> 16));
    rec.base.clear();
    for (size_t i = 0; i < g.size();) {
      size_t j = i;
      while (j < g.size() && g[j] == g[i] && j - i < 65535) j++;
      rec.base.push_back(uint32_t(g[i]) << 16 | uint32_t(j - i));
      i = j;
    }
    rec.days.erase(rec.days.begin(), rec.days.begin() + 30);
    rec.first += 30;
  }
}
