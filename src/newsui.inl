// The headline card and the ticker that go with the news look. Part of ui.cpp.
bool newsTour = true;
static int newsPick = -1;  // tick of the story on show
static vector<string> named(const string& t) {  // countries mentioned in a headline, longest names first
  vector<string> o;
  for (auto& n : G.nat)
    if (n.name.size() > 3 && t.find(n.name) != string::npos) o.push_back(n.name);
  std::sort(o.begin(), o.end(), [](const string& a, const string& b) { return a.size() > b.size(); });
  return o;
}
struct Bit {
  string w;
  bool hot;
};
static vector<Bit> bits(const string& t) {  // cut into words, with country names marked
  vector<uint8_t> h(t.size());
  for (auto& n : named(t))
    for (size_t p = t.find(n); p != string::npos; p = t.find(n, p + 1)) std::fill(h.begin() + p, h.begin() + p + n.size(), 1);
  vector<Bit> o;
  size_t a = 0;
  while (a < t.size()) {
    size_t b = t.find(' ', a);
    if (b == string::npos) b = t.size();
    if (b > a) o.push_back({t.substr(a, b - a), h[a] != 0});
    a = b + 1;
  }
  return o;
}
float newsWords(ImDrawList* d, float sz, ImVec2 p, float w, const string& t, float a, bool mid) {  // returns the height
  auto B = bits(t);
  float sp = fNewsB->CalcTextSizeA(sz, 1e9f, 0, " ").x, y = 0;
  size_t i = 0;
  while (i < B.size()) {
    float x = 0;
    size_t j = i;
    while (j < B.size()) {
      float q = fNewsB->CalcTextSizeA(sz, 1e9f, 0, B[j].w.c_str()).x;
      if (j > i && x + q > w) break;
      x += q + sp, j++;
    }
    float px = p.x + (mid ? (w - x + sp) / 2 : 0);
    for (; i < j; i++) {
      if (d)
        d->AddText(fNewsB, sz, {px, p.y + y}, B[i].hot ? IM_COL32(255, 235, 40, int(255 * a)) : IM_COL32(248, 248, 248, int(255 * a)),
                   B[i].w.c_str());
      px += fNewsB->CalcTextSizeA(sz, 1e9f, 0, B[i].w.c_str()).x + sp;
    }
    y += sz * 1.22f;
  }
  return y;
}
static const char* storyTag(int k, ImU32& c) {
  c = k == 4 ? IM_COL32(40, 170, 90, 255) : k == 3 ? IM_COL32(240, 20, 45, 255) : IM_COL32(200, 150, 0, 255);
  return k == 4 ? "DE-ESCALATION" : k == 3 ? "ESCALATION" : "DEVELOPMENT";
}
static void newsFrame(float dt) {
  newsMap = layer == L_NEWS;
  style.news = newsMap || newsLook;
  static float hold = 0;
  if (!newsMap) {
    newsAt.x = -1e9f, newsPick = -1;
    return;
  }
  if (bare) {  // filming: the script decides who is in the picture
    newsAt.x = -1e9f, newsFocus = -1;
    newsCast.clear();
    for (auto& [n, t] : cast) newsCast[n] = (castTime - t) / .35f;
    if (cast.size() || castTime > 0) layerDirty = true;
    return;
  }
  auto& io = GetIO();
  if (newsTour && !io.WantCaptureMouse && (io.MouseWheel != 0 || (io.MouseDown[1] || io.MouseDown[2]))) newsTour = false;
  vector<int> l;  // recent stories, one per place. Wars and peace first, politics when there's little else
  for (int pass = 0; pass < 2; pass++)
    for (int i = (int)G.log.size() - 1; i >= 0 && l.size() < (pass ? 5 : 8); i--) {
      auto& e = G.log[i];
      if ((pass ? e.kind != 5 : e.kind != 3 && e.kind != 4) || G.tick - e.tick > (pass ? 20 : 40) * TICKS) continue;
      bool near = false;
      for (int q : l) near |= len(G.log[q].p - e.p) < 8;
      if (!near) l.push_back(i);
    }
  std::sort(l.rbegin(), l.rend());
  int at = -1;
  for (int k = 0; k < (int)l.size(); k++)
    if (G.log[l[k]].tick == newsPick && G.log[l[k]].t == newsLine) at = k;
  static string newest;
  bool fresh = l.size() && G.log[l[0]].t != newest;
  hold -= dt;
  auto show = [&](int k) {
    auto& e = G.log[l[k]];
    newsPick = e.tick, newsLine = e.t, newsAt = e.p, hold = 7;
    if (!newsTour) return;
    V2 to = e.p, lo = to, hi = to;
    float z = clampv(cam.z, 3.f, 4.5f), W_ = io.DisplaySize.x - 390 * S, H = io.DisplaySize.y - 110 * S;
    int sides = 0;
    for (auto& w : e.kind == 5 ? vector<string>() : named(e.t))  // two sides: step back until both are in the picture
      for (int i = 0; i < (int)G.nat.size(); i++)
        if (G.nat[i].alive && G.nat[i].name == w && G.nat[i].kind == STATE)
          if (V2 c = nationMid(i); len(c - e.p) < 1500)
            lo = {std::min(lo.x, c.x), std::min(lo.y, c.y)}, hi = {std::max(hi.x, c.x), std::max(hi.y, c.y)}, sides++;
    if (sides > 1) to = (lo + hi) * .5f, z = clampv(std::min(W_ * .66f / (hi.x - lo.x + 1), H * .60f / (hi.y - lo.y + 1)), .9f, 4.5f);
    to.x -= 185 * S / z;  // room for the card
    focus(to, z);
  };
  if (l.empty())
    newsPick = -1, newsAt.x = -1e9f;
  else if (at < 0 || (fresh && hold < 4))
    show(0);
  else if (newsTour && hold < 0)
    show((at + 1) % (int)l.size());
  if (l.size()) newest = G.log[l[0]].t;
  int c = newsPick >= 0 ? W.cell(newsAt) : -1, n = c >= 0 && G.own[c] != SEA ? G.own[c] : -1;
  if (n < 0 && newsPick >= 0)  // out at sea: whoever is named first
    for (int i = 0; i < (int)G.nat.size(); i++)
      if (G.nat[i].alive && G.nat[i].name.size() > 3 && newsLine.rfind(G.nat[i].name, 0) == 0) n = i;
  if (n != newsFocus) newsFocus = n, layerDirty = true;
}
static void newsCard() {
  if (!newsMap) return;
  auto d = GetIO().DisplaySize;
  const LogLine* e = nullptr;
  for (auto& q : G.log)
    if (q.tick == newsPick && q.t == newsLine) e = &q;
  auto* L = GetBackgroundDrawList();
  float x = 14 * S, y = (hidden ? 16 : 72) * S, w = 350 * S, in = 16 * S;
  // the story
  float h = 0;
  if (e) h = newsWords(nullptr, 25 * S, {0, 0}, w - in * 2, e->t, 1, false);
  float H = 46 * S + h + 28 * S + (hidden ? 56 : 88) * S;
  L->AddRectFilled({x, y}, {x + w, y + H}, IM_COL32(13, 13, 13, 236));
  L->AddRect({x, y}, {x + w, y + H}, IM_COL32(255, 235, 40, 90));
  L->AddRectFilled({x, y}, {x + w, y + 3 * S}, IM_COL32(255, 235, 40, 255));
  auto word = [&](ImFont* f, float sz, ImVec2 p, ImU32 c, const string& t, float al = 0) {
    float q = f->CalcTextSizeA(sz, 1e9f, 0, t.c_str()).x;
    L->AddText(f, sz, {p.x - q * al, p.y}, c, t.c_str());
    return q;
  };
  ImU32 tc = IM_COL32(120, 120, 120, 255);
  const char* tag = e ? storyTag(e->kind, tc) : "QUIET";
  float tw = fNewsB->CalcTextSizeA(12.5f * S, 1e9f, 0, tag).x + 27 * S, ty = y + 14 * S;
  L->AddRectFilled({x + in, ty}, {x + in + tw, ty + 20 * S}, tc);
  float bl = .55f + .45f * std::sin((float)GetTime() * 4);
  L->AddCircleFilled({x + in + 10 * S, ty + 10 * S}, 3.2f * S, IM_COL32(255, 255, 255, int(255 * bl)), 14);
  word(fNewsB, 12.5f * S, {x + in + 19 * S, ty + 1.5f * S}, IM_COL32(255, 255, 255, 255), tag);
  float yy = ty + 29 * S;
  if (e) {
    int c = W.cell(e->p), n = c >= 0 && G.own[c] != SEA ? G.own[c] : -1;
    if (n >= 0) {
      word(fNewsB, 12.5f * S, {x + w - in - 25 * S, ty + 1.5f * S}, IM_COL32(255, 235, 40, 255), G.nat[n].name, 1);
      roundFlag(L, {x + w - in - 9 * S, ty + 10 * S}, 9 * S, G.nat[n]);
    }
    newsWords(L, 25 * S, {x + in, yy}, w - in * 2, e->t, 1, false);
    yy += h + 4 * S;
    int ago = (G.tick - e->tick) / TICKS;
    word(fNewsS, 12.5f * S, {x + in, yy}, IM_COL32(160, 160, 160, 255),
         dateStr(e->tick) + (ago < 1 ? ", today" : ago == 1 ? ", yesterday" : ", " + std::to_string(ago) + " days ago"));
    yy += 24 * S;
  } else {
    word(fNewsB, 19 * S, {x + in, yy}, IM_COL32(248, 248, 248, 255), "Nothing to report. Let time run.");
    yy += 28 * S;
  }
  L->AddLine({x + in, yy}, {x + w - in, yy}, IM_COL32(255, 255, 255, 40));
  yy += 7 * S;
  int k = 0;
  for (auto& q : layKey) {
    float X = x + in + (k % 2) * (w - in * 2) / 2, Y = yy + (k / 2) * 19 * S;
    L->AddCircleFilled({X + 5 * S, Y + 9.5f * S}, 4.4f * S, ColorConvertFloat4ToU32({q.c[0], q.c[1], q.c[2], 1}), 16);
    word(fNewsS, 12.5f * S, {X + 17 * S, Y}, IM_COL32(205, 205, 205, 255), q.name);
    k++;
  }
  if (!hidden) {
    SetNextWindowPos({x + in - 2 * S, y + H - 35 * S});
    SetNextWindowSize({w - in * 2 + 4 * S, 30 * S});
    SetNextWindowBgAlpha(0);
    PushStyleVar(ImGuiStyleVar_WindowPadding, {2 * S, 2 * S});
    PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    PushStyleVar(ImGuiStyleVar_WindowMinSize, {10, 10});
    Begin("##newscard", nullptr,
          ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
    if (ArrowButton("##b", ImGuiDir_Left)) stepLayer(-1);
    SameLine();
    if (ArrowButton("##f", ImGuiDir_Right)) stepLayer(1);
    SameLine();
    bool was = newsTour;
    if (was) PushStyleColor(ImGuiCol_Text, {1, .92f, .16f, 1});
    if (Button(newsTour ? "Following the news" : "Follow the news")) newsTour = !newsTour, newsPick = -1;
    if (was) PopStyleColor();
    tip("Flies from story to story. Moving the map yourself stops it.");
    SameLine();
    if (Button("Close")) setLayer(-1);
    End();
    PopStyleVar(3);
  }
  // the ticker
  float th = 27 * S, by = d.y - th;
  L->AddRectFilled({0, by}, {d.x, d.y}, IM_COL32(10, 10, 10, 244));
  L->AddLine({0, by}, {d.x, by}, IM_COL32(255, 255, 255, 45));
  static vector<std::pair<string, int>> tick;
  static float off = 0, all = 0;
  static size_t seen = 0;
  size_t key = G.log.size() + size_t(G.log.empty() ? 0 : G.log.back().tick) * 131;
  float gap = 46 * S, sz = 14 * S;
  if (key != seen || all <= 0) {
    seen = key;
    tick.clear();
    for (int i = (int)G.log.size() - 1; i >= 0 && tick.size() < 14; i--) tick.push_back({G.log[i].t, G.log[i].kind});
    if (tick.empty()) tick.push_back({"No news yet", 0});
    all = 0;
    for (auto& q : tick) all += fNewsS->CalcTextSizeA(sz, 1e9f, 0, q.first.c_str()).x + gap;
  }
  off = std::fmod(off + GetIO().DeltaTime * 62 * S, all);
  L->PushClipRect({62 * S, by}, {d.x, d.y}, true);
  for (float X = 72 * S - off; X < d.x; X += all) {
    float q = X;
    for (auto& t : tick) {
      ImU32 c;
      storyTag(t.second, c);
      if (t.second < 3) c = IM_COL32(110, 110, 110, 255);
      L->AddRectFilled({q, by + 10 * S}, {q + 7 * S, by + 17 * S}, c);
      q += 14 * S;
      q += word(fNewsS, sz, {q, by + 5 * S}, IM_COL32(222, 222, 222, 255), t.first) + gap - 14 * S;
    }
  }
  L->PopClipRect();
  L->AddRectFilled({0, by}, {62 * S, d.y}, IM_COL32(255, 235, 40, 255));
  word(fNewsB, 14 * S, {31 * S, by + 5 * S}, IM_COL32(14, 14, 14, 255), "NEWS", .5f);
}
