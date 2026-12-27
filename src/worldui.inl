// Nations you can form, and the bomb. Part of ui.cpp.
static vector<Formable> myForms;
static vector<float> myShare;
static int formDay = -1, formSel = 0, formWho = -1;
static void findForms() {
  if (formDay == G.day() && formWho == G.player) return;
  formDay = G.day(), formWho = G.player;
  string keep = formSel < (int)myForms.size() ? myForms[formSel].name : "";
  myForms = formsOf(G.player);
  vector<std::pair<float, int>> o;
  for (int i = 0; i < (int)myForms.size(); i++) o.push_back({formShare(G.player, myForms[i]) * 100 / myForms[i].at, i});
  std::sort(o.rbegin(), o.rend());
  vector<Formable> f;
  myShare.clear();
  for (auto& q : o) f.push_back(myForms[q.second]), myShare.push_back(q.first * f.back().at / 100);
  myForms.swap(f);
  formSel = 0;
  for (int i = 0; i < (int)myForms.size(); i++)
    if (myForms[i].name == keep) formSel = i;
}
static void pickForm() {
  if (!playing()) return;
  findForms();
  if (myForms.size()) shownForm = myForms[0];
}
static void formNotice() {  // tell the player the day one comes within reach
  static std::set<string> told;
  static uint32_t sd = 0;
  static int d = -1;
  if (!playing() || d == G.day()) return;
  d = G.day();
  if (sd != G.seed) sd = G.seed, told.clear();
  findForms();
  for (size_t i = 0; i < myForms.size(); i++)
    if (myShare[i] * 100 >= myForms[i].at && told.insert(myForms[i].name).second) {
      if (G.day() < 2) continue;
      tell("You can now proclaim " + myForms[i].name + ". Open World, then Formable nations", false);
      snd::ui(snd::HORN, .5f);
    }
}
bool flagSheet = false;  // for checking every flag at once
static void sheet() {
  auto* d = GetForegroundDrawList();
  auto z = GetIO().DisplaySize;
  d->AddRectFilled({0, 0}, z, IM_COL32(30, 34, 40, 255));
  int c = 17;
  float w = z.x / c;
  for (int i = 0; i < (int)formables.size(); i++) {
    auto& f = formables[i];
    float x = i % c * w + 4, y = i / c * (w * .60f) + 4;
    drawFlag(d, {x, y}, w - 26, (w - 26) * .64f, f.flag);
    d->AddRectFilled({x + w - 24, y}, {x + w - 12, y + 30}, ColorConvertFloat4ToU32({f.col[0], f.col[1], f.col[2], 1}));
    d->PushClipRect({x, y}, {x + w - 6, y + w});
    d->AddText(fBody, 9.5f, {x, y + (w - 26) * .64f}, IM_COL32(230, 230, 230, 255), f.name.c_str());
    d->PopClipRect();
  }
}
static void nationsWin() {
  if (!begin("Formable nations", 640, 560)) return;
  findForms();
  auto& n = me();
  static bool keepGov = false;
  if (myForms.empty()) {
    TextDisabled("Nothing left to become.");
    End();
    return;
  }
  BeginChild("l", {250 * S, 0}, ImGuiChildFlags_Borders);
  auto* d = GetWindowDrawList();
  for (int i = 0; i < (int)myForms.size(); i++) {
    auto& f = myForms[i];
    PushID(i);
    auto p = GetCursorPos();
    if (Selectable("##f", formSel == i, 0, {0, 40 * S})) {
      formSel = i;
      shownForm = f;
      setLayer(L_FORM);
    }
    SetCursorPos({p.x + 4 * S, p.y + 6 * S});
    auto q = GetCursorScreenPos();
    drawFlag(d, q, 40 * S, 27 * S, f.flag);
    d->AddRect(q, {q.x + 40 * S, q.y + 27 * S}, IM_COL32(0, 0, 0, 150));
    SetCursorPos({p.x + 51 * S, p.y + 2 * S});
    d->PushClipRect(GetWindowPos(), {GetWindowPos().x + GetWindowWidth() - 8 * S, GetWindowPos().y + GetWindowHeight()}, true);
    TextUnformatted(f.name.c_str());
    d->PopClipRect();
    float k = std::min(1.f, myShare[i] * 100 / f.at);
    auto b = GetCursorScreenPos();
    b = {q.x + 47 * S, q.y + 19 * S};
    float w = 160 * S;
    d->AddRectFilled(b, {b.x + w, b.y + 6 * S}, IM_COL32(40, 46, 54, 255), 2 * S);
    d->AddRectFilled(b, {b.x + w * k, b.y + 6 * S}, k >= 1 ? IM_COL32(110, 196, 120, 255) : IM_COL32(206, 160, 78, 255), 2 * S);
    SetCursorPos({p.x, p.y + 45 * S});
    PopID();
  }
  Dummy({1, 1});
  EndChild();
  SameLine();
  BeginChild("r");
  auto& f = myForms[std::min(formSel, (int)myForms.size() - 1)];
  float sh = myShare[std::min(formSel, (int)myForms.size() - 1)];
  auto q = GetCursorScreenPos();
  drawFlag(GetWindowDrawList(), q, 150 * S, 100 * S, f.flag);
  GetWindowDrawList()->AddRect(q, {q.x + 150 * S, q.y + 100 * S}, IM_COL32(0, 0, 0, 180));
  GetWindowDrawList()->AddRectFilled({q.x + 162 * S, q.y + 72 * S}, {q.x + 222 * S, q.y + 100 * S}, ColorConvertFloat4ToU32({f.col[0], f.col[1], f.col[2], 1}), 3 * S);
  Dummy({150 * S, 100 * S});
  SameLine(0, 12 * S);
  BeginGroup();
  PushFont(fHead, 22 * S);
  PushTextWrapPos();
  TextUnformatted(f.name.c_str());
  PopTextWrapPos();
  PopFont();
  TextDisabled("%s", f.old ? "From history" : "Never existed");
  EndGroup();
  PushTextWrapPos();
  TextUnformatted(f.about.c_str());
  PopTextWrapPos();
  Spacing();
  char b[64];
  snprintf(b, 64, "You hold %.0f%%, need %d%%", std::floor(sh * 100), f.at);
  bar(std::min(1.f, sh * 100 / f.at), sh * 100 >= f.at ? ImVec4(.25f, .48f, .32f, 1) : ImVec4(.50f, .38f, .16f, 1), b);
  tip("Measured by how many people live there. Land held by your puppets counts, and they join you when you proclaim it.");
  if (Button("Show on the map")) {
    shownForm = f;
    setLayer(L_FORM);
    V2 c;
    float w = 0;
    for (int t : f.towns) c = c + W.node[t] * W.town[t].pop, w += W.town[t].pop;
    if (w > 0) focus(c * (1 / w), 4);
  }
  std::map<int, float> miss;
  formShare(G.player, f, &miss);
  vector<std::pair<float, int>> o;
  for (auto& x : miss) o.push_back({x.second, x.first});
  std::sort(o.rbegin(), o.rend());
  if (o.size()) head("Who has the rest");
  for (size_t i = 0; i < o.size() && i < 9; i++) {
    int k = o[i].second;
    PushID(k);
    flagName(k, 24);
    SameLine(170 * S);
    TextDisabled("%.0f%%", std::max(1.f, o[i].first * 100));
    SameLine(212 * S);
    if (atWar(G.player, k))
      TextColored(cBad, "at war");
    else {
      if (landPart(k, f) < .55f) {  // only a corner of their country
        float pr = landPrice(k, f);
        if (SmallButton(("Buy it, " + cash(pr)).c_str())) {
          res(buyLand(G.player, k, f), "The land is yours");
          view::refreshColours();
          formDay = -1;
          PopID();
          break;
        }
        tip("They sell to friends, and more easily when they are broke or falling apart. The bigger the piece, the better friends you have to be.");
        PopID();
        continue;
      }
      if (SmallButton("Invite")) {
        string nm = G.nat[k].name;
        res(unionInvite(G.player, k, f), nm + " has joined you");
        view::refreshColours();
        formDay = -1;
        PopID();
        break;
      }
      tip("Ask them to join peacefully. Friends and allies much weaker than you may say yes. If they do, you get their land and army.");
    }
    PopID();
  }
  Spacing();
  if (f.gov >= 0 && f.gov != n.ideo) {
    Checkbox("Keep our own government", &keepGov);
    tip((string("Otherwise you become: ") + IDEO[f.gov]).c_str());
  }
  bool free = G.freeAll, ok = sh * 100 >= f.at - .01f || free;
  BeginDisabled(!ok);
  PushFont(fHead, 19 * S);
  if (Button(("Proclaim " + f.name).c_str(), {-1, 36 * S})) {
    Formable k = f;
    string e = formNation(G.player, k, free, keepGov);
    if (e.empty()) {
      tell("You are now " + k.name, false);
      snd::ui(snd::HORN);
      setLayer(-1);
      view::refreshColours();
      focus(W.node[n.cap], 5);
    } else
      tell(e);
    formDay = -1;
  }
  PopFont();
  EndDisabled();
  if (free && sh * 100 < f.at) TextDisabled("Everything is free in the sandbox, so you can do this now.");
  EndChild();
  End();
}

/* ---------- the war room ---------- */
static int nukeFoe = -1;
static void nukeWin() {
  if (!begin("Nuclear war room", 500, 600)) return;
  int P = G.player;
  auto& n = me();
  if (year() < 1939) {
    TextDisabled("Nobody has split an atom yet.");
    End();
    return;
  }
  bool has = n.nuke >= 1 || G.freeAll;
  if (!has) {
    head("Build the bomb");
    PushTextWrapPos();
    TextUnformatted("It takes a few years and a lot of money. Do it openly and the neighbours will object from the first day. Do it in secret and you may be left alone, "
                    "or you may be found out, sanctioned and bombed.");
    PopTextWrapPos();
    char b[32];
    snprintf(b, 32, "%.0f%%", n.nuke * 100);
    bar(n.nuke, {.50f, .44f, .14f, 1}, b);
    TextDisabled("Costs about %s a day while it runs.", cash(ecoDay(P) * .035f).c_str());
    if (n.nukeOn) {
      TextColored(cGold, n.nukeOn == 2 ? "Running in secret" : "Running, and everybody knows");
      SameLine();
      if (Button("Shut it down")) res(nukeProgramme(P, 0), "Stopped");
    } else {
      if (Button("Start openly")) res(nukeProgramme(P, 1), "Announced");
      SameLine();
      if (Button("Start in secret")) res(nukeProgramme(P, 2), "Nobody outside this room knows");
    }
  } else {
    PushFont(fHead, 24 * S);
    TextColored(cGold, "%.0f warheads", std::floor(n.stock[NUKE]));
    PopFont();
    SameLine(0, 18 * S);
    TextDisabled("reach %.0f km", nukeRange(P));
    TextDisabled("More are built under Production.");
    head("Plan a strike");
    if (nukeFoe < 0 || nukeFoe >= (int)G.nat.size() || !G.nat[nukeFoe].alive || nukeFoe == P) {
      nukeFoe = -1;
      float w = 1e9f;
      for (int i = 0; i < (int)G.nat.size(); i++)
        if (i != P && G.nat[i].alive && G.nat[i].kind == STATE) {
          float v = opinion(i, P) - (canHit(P, i) ? 200 : 0) - std::min(60.f, power(i) * .04f) - (G.nat[i].stock[NUKE] > 0 ? 25 : 0);
          if (v < w) w = v, nukeFoe = i;
        }
    }
    SetNextItemWidth(250 * S);
    natCombo("Target", nukeFoe);
    static int what = 0, cnt = 10, arm = 0;
    static float armT = 0;
    for (int i = 0; i < 4; i++) {
      if (i) SameLine();
      if (RadioButton(NUKEAIM[i], what == i)) what = i, arm = 0;
    }
    int mx = std::max(1, G.freeAll ? 1500 : (int)n.stock[NUKE]);
    cnt = clampv(cnt, 1, mx);
    SetNextItemWidth(250 * S);
    if (SliderInt("Warheads", &cnt, 1, mx, "%d", ImGuiSliderFlags_Logarithmic)) arm = 0;
    static NukeGuess g;
    static int key = -1;
    int k = nukeFoe * 100000 + what * 20000 + cnt * 3 + G.day() * 7;
    if (key != k && nukeFoe >= 0) key = k, g = nukeGuess(P, nukeFoe, what, cnt);
    head("What happens next");
    if (BeginTable("g", 2)) {
      TableNextRow();
      fact("Dead in the first hour", g.deaths > 1 ? fmt("%.0f million", g.deaths) : fmt("%.0f thousand", g.deaths * 1000), cBad, "A rough guess, before hunger.");
      fact("Warheads that come back", g.back >= 1 ? fmt("%.0f", g.back) : "None", g.back >= 1 ? cBad : cGood, "What they and their allies would have left to fire.");
      TableNextRow();
      fact("Sunlight lost, everywhere", fmt("%.0f%%", std::min(.88f, g.soot * 1.15f) * 100), g.soot > .05f ? cBad : cGold, "Smoke from burning cities. Harvests fall in every country, yours included.");
      fact("Places it reaches", fmt("%.0f", g.hits), cBlue);
      EndTable();
    }
    TextDisabled(g.hits < cnt ? "They only have that many targets in reach." : "Every country will turn on whoever fires first.");
    armT -= GetIO().DeltaTime;
    if (armT < 0) arm = 0;
    if (!arm) {
      PushStyleColor(ImGuiCol_Button, {.42f, .14f, .12f, 1});
      if (Button("Prepare the launch", {-1, 34 * S})) arm = 1, armT = 12, snd::ui(snd::ALERT);
      PopStyleColor();
    } else {
      float pu = .5f + .5f * std::sin(GetTime() * 8);
      PushStyleColor(ImGuiCol_Button, {.55f + .3f * pu, .08f, .06f, 1});
      PushStyleColor(ImGuiCol_ButtonHovered, {.95f, .14f, .10f, 1});
      if (Button(("FIRE ON " + G.nat[nukeFoe].name + ". This can't be recalled").c_str(), {-1, 34 * S})) {
        string e = nukeLaunch(P, nukeFoe, what, cnt);
        if (e.empty()) snd::ui(snd::SIREN);
        res(e, "They are in the air");
        view::refreshColours();
        arm = 0;
      }
      PopStyleColor(2);
      if (Button("Stand down", {-1, 0})) arm = 0;
    }
  }
  head("When may we use them");
  int r = n.nukeRule;
  SetNextItemWidth(320 * S);
  if (Combo("##rule", &r, "Only if someone nukes us first\0As a last resort\0Whenever it helps\0")) {
    if (r == 0) n.stab = std::min(100.f, n.stab + 1);
    for (int o = 0; o < (int)G.nat.size(); o++)
      if (o != P && G.nat[o].alive && has) G.hist[K(P, o)] = (int8_t)clampv(G.hist[K(P, o)] + (n.nukeRule - r) * 3, -100, 100);
    n.nukeRule = (uint8_t)r;
  }
  tip("Your public promise. A careless one scares everybody.");
  head("Who has them");
  for (int i = 0; i < (int)G.nat.size(); i++) {
    auto& o = G.nat[i];
    if (!o.alive || (o.stock[NUKE] < 1 && !(o.nukeOn == 1))) continue;
    flagName(i, 24);
    SameLine(200 * S);
    if (o.stock[NUKE] >= 1)
      Text("%.0f", std::floor(o.stock[NUKE]));
    else
      TextColored(cGold, "building one, %.0f%%", o.nuke * 100);
    if (o.stock[NUKE] >= 1) {
      SameLine(260 * S);
      TextDisabled("%s", o.nukeRule == 0 ? "never first" : o.nukeRule == 1 ? "last resort" : "whenever it helps");
    }
  }
  if (G.nukeDead > .001) TextColored(cBad, "Killed by nuclear weapons so far: %.1f million", G.nukeDead);
  End();
}
