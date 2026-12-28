// Playing as a party, a movement or a company. Part of ui.cpp.
static ImVec4 pcol(const Party& p, float a = 1) { return {p.col[0], p.col[1], p.col[2], a}; }
static string mil(double v) {  // money of a party, in millions
  char b[32];
  double a = std::fabs(v);
  snprintf(b, 32, a >= 1000 ? "$%.2fB" : a >= 10 ? "$%.0fM" : a >= .1 ? "$%.1fM" : "$%.2fM", a >= 1000 ? v / 1000 : v);
  return b;
}
static string count(double v) { return v < 1000 ? fmt("%.0f", v) : num(v); }
static bool inParty() { return G.role.kind == 1 && myParty(); }
static bool inCorp() { return G.role.kind == 2 && myCorp(); }
static string dayText(int d) {  // "12 Mar 2028"
  string s = dateStr(d * TICKS);
  return s;
}
static void chamber(const Realm& r, float w, int me_ = -1) {  // the seats, left to right
  auto* L = GetWindowDrawList();
  auto p0 = GetCursorScreenPos();
  float h = w * .5f + 6 * S;
  vector<int> o;
  for (int i = 0; i < (int)r.p.size(); i++)
    if (r.p[i].seats > .002f) o.push_back(i);
  std::sort(o.begin(), o.end(), [&](int a, int b) {
    float x = LEAN[r.p[a].lean].at, y = LEAN[r.p[b].lean].at;
    return x == y ? r.p[a].seats > r.p[b].seats : x < y;
  });
  const int R = 6;
  struct Dot {
    float a, x, y;
  };
  vector<Dot> d;
  float rad = w * .5f - 4 * S, gap = rad * .115f;
  for (int k = 0; k < R; k++) {
    float q = rad - k * gap;
    int n = int(3.14159f * q / (gap * .92f));
    for (int i = 0; i <= n; i++) {
      float a = 3.14159f * i / n;
      d.push_back({a, -std::cos(a) * q, -std::sin(a) * q});
    }
  }
  std::sort(d.begin(), d.end(), [](const Dot& a, const Dot& b) { return a.a < b.a; });
  float cum = 0;
  size_t j = 0;
  ImVec2 c = {p0.x + w * .5f, p0.y + w * .5f};
  for (size_t i = 0; i < d.size(); i++) {
    while (j + 1 < o.size() && (i + .5f) / d.size() > cum + r.p[o[j]].seats) cum += r.p[o[j]].seats, j++;
    if (o.empty()) break;
    auto& p = r.p[o[j]];
    ImVec2 q = {c.x + d[i].x, c.y + d[i].y};
    L->AddCircleFilled(q, gap * .37f, ColorConvertFloat4ToU32(pcol(p, p.gov || me_ < 0 ? 1 : .95f)), 14);
    if (o[j] == me_) L->AddCircle(q, gap * .42f, IM_COL32(255, 235, 170, 255), 14, 1.4f * S);
  }
  float g = 0;
  for (auto& p : r.p)
    if (p.gov) g += p.seats;
  string t = fmt("%.0f%%", g * 100);
  auto z = fBold->CalcTextSizeA(24 * S, 1e9f, 0, t.c_str());
  L->AddText(fBold, 24 * S, {c.x - z.x / 2, c.y - 38 * S}, IM_COL32(245, 243, 236, 255), t.c_str());
  const char* u = "with the government";
  z = fBody->CalcTextSizeA(13 * S, 1e9f, 0, u);
  L->AddText(fBody, 13 * S, {c.x - z.x / 2, c.y - 13 * S}, IM_COL32(158, 167, 178, 255), u);
  Dummy({w, h});
}
static void leaderCard(int n) {
  auto& r = G.realm[n];
  flagName(n, 40);
  PushFont(fHead, 19 * S);
  TextUnformatted(r.leader.empty() ? "Nobody" : r.leader.c_str());
  PopFont();
  SameLine();
  TextDisabled("%s", r.title.c_str());
  if (r.real) tip("Holds this office in December 2026. If the office changes hands in your game, whoever follows is invented.");
  string g;
  for (auto& p : r.p)
    if (p.gov) g += (g.empty() ? "" : ", ") + p.name;
  PushTextWrapPos();
  TextDisabled("%s. %s", g.c_str(),
               r.next < 0 ? "No elections are held here" : ("Next vote " + dayText(r.next)).c_str());
  TextDisabled("%s", r.fair >= 8   ? "Votes are counted fairly."
                     : r.fair >= 5 ? "Votes are mostly fair."
                     : r.fair >= 3 ? "The government leans on the scales."
                                   : "The result is decided before anyone votes.");
  PopTextWrapPos();
}
static bool partyRows(int n, int& pick, bool sel_, float h) {  // true on a double click
  auto& r = G.realm[n];
  auto v = polls(n);
  vector<int> o;
  for (int i = 0; i < (int)r.p.size(); i++) o.push_back(i);
  std::sort(o.begin(), o.end(), [&](int a, int b) { return v[a] > v[b]; });
  bool dbl = false;
  if (BeginTable("pp", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, h})) {
    TableSetupColumn("Party", 0, 2.6f);
    TableSetupColumn("Leaning", 0, 1.2f);
    TableSetupColumn("Seats", 0, .6f);
    TableSetupColumn("Support", 0, 1.1f);
    TableSetupScrollFreeze(0, 1);
    TableHeadersRow();
    float top = o.empty() ? 1 : std::max(.05f, v[o[0]]);
    for (int i : o) {
      auto& p = r.p[i];
      TableNextRow();
      TableNextColumn();
      PushID(i);
      if (sel_) {
        auto q = GetCursorPos();
        if (Selectable("##s", pick == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) pick = i, dbl = IsMouseDoubleClicked(0);
        SetCursorPos(q);
      }
      blob(pcol(p));
      if (i == G.role.id && G.role.kind == 1 && G.role.nat == n)
        TextColored(cGold, "%s", p.name.c_str());
      else
        TextUnformatted(p.name.c_str());
      if (p.gov) {
        SameLine();
        TextDisabled("in power");
      }
      if (p.banned) {
        SameLine();
        TextColored(cBad, "banned");
      }
      TableNextColumn();
      TextDisabled("%s", p.sort ? SORT[p.sort].name : LEAN[p.lean].name);
      TableNextColumn();
      Text("%.0f%%", p.seats * 100);
      TableNextColumn();
      bar(v[i] / top, {p.col[0] * .75f, p.col[1] * .75f, p.col[2] * .75f, 1}, fmt("%.1f%%", v[i] * 100).c_str());
      PopID();
    }
    EndTable();
  }
  return dbl;
}
static bool doButton(const char* l, int d, int arg = 0, const char* good = "Done") {
  auto k = deedCost(d, arg);
  auto* p = myParty();
  int wait = G.role.cd[d] - G.day();
  string t = l;
  bool no = !G.freeAll && (wait > 0 || G.role.cap < k.cap || p->cash < k.cash);
  BeginDisabled(no);
  bool hit = Button((t + "##" + std::to_string(d * 100 + arg)).c_str());
  EndDisabled();
  if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
    BeginTooltip();
    TextColored(G.role.cap < k.cap ? cBad : cGold, "Influence %.0f", k.cap);
    if (k.cash > 0) TextColored(p->cash < k.cash ? cBad : cGood, "Costs %s", mil(k.cash).c_str());
    if (wait > 0) TextColored(cBad, "Ready in %d days", wait);
    EndTooltip();
  }
  if (hit) {
    string e = deed(d, arg);
    res(e, good);
    layerDirty = true;
    view::refreshColours();
  }
  return hit;
}
static void partyFacts() {
  auto& r = *myRealm();
  auto& p = *myParty();
  auto v = polls(G.role.nat);
  if (BeginTable("f", 4)) {
    TableNextRow();
    fact("Influence", fmt("%.0f", G.role.cap), cGold, "Favours, contacts and attention. Nearly everything you do uses some. More support and more seats bring more.");
    fact("Money", mil(p.cash) + "  +" + mil(partyPay(G.role.nat, p)), cGood, "Members, donors and state money, a day.");
    fact("Members", num(p.men * 1000), cBlue);
    fact("Support", fmt("%.1f%%", v[G.role.id] * 100), cBlue, "How many would vote for you today.");
    TableNextRow();
    fact("Seats", fmt("%.0f%%", p.seats * 100), cBlue);
    fact("Next vote", r.next < 0 ? "None" : std::to_string(std::max(0, r.next - G.day())) + " days", r.next < 0 ? cBad : cGold);
    fact("In the street", r.street < 15 ? "Quiet" : r.street < 45 ? "Marches" : r.street < 75 ? "Big crowds" : "Close to breaking", r.street < 15 ? cBlue : r.street < 45 ? cGold : cBad, "At 100 the government can't go on.");
    fact("Police interest", p.heat < 15 ? "Low" : p.heat < 40 ? "Watched" : p.heat < 60 ? "Followed" : "About to act", p.heat < 15 ? cGood : p.heat < 40 ? cGold : cBad, "Falls by itself. Too high, and there will be fines, arrests or a ban.");
    EndTable();
  }
  if (p.banned) TextColored(cBad, "You are banned. The street and the shadows are still open to you.");
}
static int townPick() { return selTown >= 0 && selTown < W.NT && hold(selTown) == G.role.nat ? selTown : -1; }
static void partyCampaign() {
  auto& R = G.role;
  auto& c = G.nat[R.nat];
  int t = townPick();
  head("On the ground");
  if (t < 0) {
    TextDisabled("Click a town in %s on the map, or pick one below.", c.name.c_str());
  } else {
    auto& v = townVote(t);
    int b = R.branch.count(t) ? R.branch[t] : 0;
    Text("%s", W.town[t].name.c_str());
    SameLine();
    TextDisabled("%.1f million people. You have %.0f%% here, and %s.", W.town[t].pop, v.size() > (size_t)R.id ? v[R.id] * 100 : 0.f,
                 b ? (std::to_string(b) + (b == 1 ? " local office" : " local offices")).c_str() : "no office yet");
    doButton(b ? "Open another office" : "Open an office", D_BRANCH, t, "The lights are on and the kettle is boiling");
    tip("Raises your share in this town for good. Up to five each.");
    SameLine();
    doButton("Hold a rally", D_RALLY, t, "The square was full");
  }
  static vector<int> best;
  static int bd = -1, bn = -1;
  if (bd / 5 != G.day() / 5 || bn != R.nat) {
    bd = G.day(), bn = R.nat;
    best = townsOf(R.nat);
    std::sort(best.begin(), best.end(), [](int a, int b) { return W.town[a].pop > W.town[b].pop; });
    if (best.size() > 8) best.resize(8);
  }
  if (BeginTable("bt", 4, ImGuiTableFlags_RowBg)) {
    for (int x : best) {
      TableNextRow();
      TableNextColumn();
      PushID(x);
      if (Selectable(W.town[x].name.c_str(), x == t, ImGuiSelectableFlags_SpanAllColumns)) selTown = x, focus(W.node[x], 9);
      TableNextColumn();
      TextDisabled("%.1f million", W.town[x].pop);
      TableNextColumn();
      auto& v = townVote(x);
      Text("%.0f%% yours", (size_t)R.id < v.size() ? v[R.id] * 100 : 0.f);
      TableNextColumn();
      int b = R.branch.count(x) ? R.branch[x] : 0;
      if (b)
        TextColored(cGood, "%d %s", b, b == 1 ? "office" : "offices");
      else
        TextDisabled("no office");
      PopID();
    }
    EndTable();
  }
  head("Win people over");
  for (int i = 0; i < CLSN; i++) {
    if (i % 3) SameLine(0, 10 * S);
    BeginGroup();
    doButton(CLS[i], D_WOO, i, "They liked what they heard");
    bar(R.woo[i], {.32f, .48f, .58f, 1}, "", 120 * S, 5);
    EndGroup();
  }
  TextDisabled("The bars show how far each group is on your side. Unhappy people listen best.");
  doButton("Advertise", D_ADS, 0, "Your face is on every bus");
  tip("Works better with friends in the media.");
  SameLine();
  doButton("Blame them for the economy", D_ATTACK, 0, "That one hurt them");
  tip("Attacks only stick when they are true.");
  SameLine();
  doButton("For the war", D_ATTACK, 1, "That one hurt them");
  SameLine();
  doButton("For corruption", D_ATTACK, 2, "That one hurt them");
  SameLine();
  doButton("Raise money", D_FUND, 0, "A good evening");
}
static void promises() {
  auto& R = G.role;
  int k = 0;
  for (int i = 0; i < PROMISEN; i++) k += R.vow >> i & 1;
  bool pow = G.player >= 0;
  head(pow ? "What you promised" : "Promises");
  PushTextWrapPos();
  TextDisabled("%s", pow ? "You have eight months after taking office. After that, every broken promise costs you support."
                         : "Up to three. They win votes now, and you will be judged on them in office.");
  PopTextWrapPos();
  for (int i = 0; i < PROMISEN; i++) {
    bool on_ = R.vow >> i & 1;
    if (pow) {
      if (!on_) continue;
      bool ok = kept(G.role.nat, i);
      TextColored(ok ? cGood : cBad, "%s", ok ? "Kept" : "Not yet");
      SameLine(70 * S);
      TextUnformatted(PROMISE[i].name);
      SameLine();
      TextDisabled("%s", PROMISE[i].test);
      continue;
    }
    if (i & 1) SameLine(260 * S);
    BeginDisabled(!on_ && k >= 3);
    if (Checkbox(PROMISE[i].name, &on_)) R.vow = on_ ? R.vow | 1 << i : R.vow & ~(1 << i);
    EndDisabled();
    tip(PROMISE[i].test);
  }
}
static void partyHouse() {
  auto& r = *myRealm();
  auto& R = G.role;
  if (r.fair < 3) TextColored(cBad, "Parliament does what it's told here. The way in is somewhere else.");
  vector<int> yes;
  float s = confidence(&yes);
  head("Bring down the government");
  bar(s, s > .5f ? ImVec4(.26f, .48f, .32f, 1) : ImVec4(.45f, .24f, .22f, 1), (fmt("%.0f%%", s * 100) + " would vote against them").c_str(), 330 * S);
  tip("The opposition, partners who have had enough, and a few of their own people when the country is unhappy. You need more than half.");
  SameLine();
  doButton("Call the vote", D_CONFID, 0, "The government has fallen");
  head("Other parties out of power");
  for (int i = 0; i < (int)r.p.size(); i++) {
    auto& p = r.p[i];
    if (i == R.id || p.gov || p.banned || p.votes < .006f) continue;
    PushID(i);
    blob(pcol(p));
    TextUnformatted(p.name.c_str());
    SameLine(300 * S);
    float gap = std::fabs(LEAN[p.lean].at - LEAN[myParty()->lean].at);
    TextDisabled("%.0f%%, %s", p.votes * 100, gap < .3f ? "close to you" : gap < .7f ? "some way off" : "far from you");
    SameLine(GetWindowWidth() - 130 * S);
    doButton("Join forces", D_PACT, i, "They'll stand behind you");
    tip("They bring about half their voters over to you. Easier with parties that think like you and are smaller.");
    PopID();
  }
  head("Propose a law");
  static int pl = 0, op = 0;
  SetNextItemWidth(170 * S);
  if (BeginCombo("##pl", POL[pl].name)) {
    for (int i = 0; i < POLN; i++)
      if (Selectable(POL[i].name, i == pl)) pl = i, op = 0;
    EndCombo();
  }
  SameLine();
  SetNextItemWidth(190 * S);
  Combo("##op", &op, POL[pl].opt.data(), 3);
  SameLine();
  doButton("Put it to a vote", D_LAW, pl * 3 + op, "It passed");
  TextDisabled("The law now: %s", POL[pl].opt[G.nat[R.nat].pol[pl]]);
}
static void partyStreet() {
  auto& r = *myRealm();
  auto& c = G.nat[G.role.nat];
  bar(r.street / 100, r.street > 60 ? ImVec4(.62f, .30f, .22f, 1) : ImVec4(.52f, .42f, .22f, 1), fmt("Pressure %.0f of 100", r.street).c_str());
  PushTextWrapPos();
  TextDisabled("%s", r.fair >= 5 ? "At 100 the government has to call an early election."
                                 : "At 100 the army must choose. If enough officers stay loyal, the squares are cleared. If not, the government runs.");
  PopTextWrapPos();
  float a = clampv((62 - c.stab) / 45 + (55 - c.support) / 120, 0.f, 1.f);
  Text("People are");
  SameLine();
  TextColored(a > .55f ? cGood : a > .25f ? cGold : cBad, "%s", a > .55f ? "furious" : a > .25f ? "unhappy" : "mostly content");
  SameLine();
  TextDisabled("Stability %.0f%%, army behind the government %.0f%%", c.stab, armyLoyal(G.role.nat) * 100);
  Spacing();
  doButton("Call a march", D_MARCH, 0, "They came");
  tip("Grows with your members and with anger. Police may break it up, and sometimes that brings out twice as many.");
  SameLine();
  doButton("General strike", D_STRIKE, 0, "The trains have stopped");
  tip("Hurts the country's money and stability. Needs workers on your side.");
  SameLine();
  doButton("Raise money", D_FUND, 0, "A good evening");
}
static void partyShadow() {
  auto& p = *myParty();
  auto& R = G.role;
  head("Your people on the inside");
  static const char* w[] = {"Officers who will look away, or march. Needed for a coup.", "Warnings before raids, and fewer arrests.",
                            "Cases against you get lost.", "Kinder headlines and cheaper advertising."};
  for (int i = 0; i < HOLDN; i++) {
    PushID(i);
    TextUnformatted(HOLDS[i]);
    SameLine(80 * S);
    bar(p.reach[i], {.38f, .40f, .56f, 1}, fmt("%.0f%%", p.reach[i] * 100).c_str(), 230 * S);
    tip(w[i]);
    SameLine();
    doButton("Recruit", D_REACH, i, "One more friend in the right place");
    PopID();
  }
  head("Weapons");
  Text("%.1f thousand armed followers", p.arms);
  SameLine(0, 16 * S);
  doButton("Arm and train", D_ARM, 0, "The boxes are in the barn");
  head("Money from abroad");
  if (R.backer >= 0) {
    flagName(R.backer);
    SameLine();
    TextDisabled("pays you %s a day. If it ever comes out, it will hurt.", mil(partyScale(R.backer) * .9f).c_str());
  } else {
    static int who = -1;
    SetNextItemWidth(230 * S);
    natCombo("##bk", who, false, "A country that dislikes them");
    SameLine();
    BeginDisabled(who < 0);
    doButton("Ask in secret", D_BACK, std::max(0, who), "An envelope arrives every week now");
    EndDisabled();
    if (who >= 0 && who != R.nat) {
      SameLine();
      float o = opinion(who, R.nat);
      TextDisabled("%s", o > 15 ? "likes the government" : o > -20 ? "might listen" : "would love to help");
    }
  }
}
static int coupSet[5] = {};
static void partyPower() {
  auto& r = *myRealm();
  auto& R = G.role;
  auto& c = G.nat[R.nat];
  head("By the ballot");
  if (r.next < 0)
    TextDisabled("There are no elections in %s. Enough pressure from the street can change that.", c.name.c_str());
  else
    TextDisabled("%s votes in %d days, on %s.", c.name.c_str(), std::max(0, r.next - G.day()), dayText(r.next).c_str());
  head("By the army");
  int men = coupMen();
  Text("%d units would follow you", men);
  tip("From your friends in the army and the police, and your armed followers.");
  if (R.plan < 0) {
    SameLine(0, 16 * S);
    if (Button("Start planning  15 influence")) res(planCoup(true), "From now on, trust nobody"), std::fill(coupSet, coupSet + 5, 0);
    tip("You need ten days to prepare. Every day there is a chance somebody talks.");
  } else {
    auto g = coupGoals();
    int used = 0;
    for (int x : coupSet) used += x;
    for (int i = 0; i < 5; i++) {
      PushID(i);
      TextUnformatted(g[i].name);
      tip(g[i].what);
      SameLine(170 * S);
      SetNextItemWidth(170 * S);
      int left = men - used + coupSet[i];
      if (SliderInt("##c", &coupSet[i], 0, std::max(1, men), "%d units")) coupSet[i] = clampv(coupSet[i], 0, std::max(0, left));
      SameLine();
      float o = coupOdds((float)coupSet[i], g[i].guard);
      TextColored(o > .6f ? cGood : o > .35f ? cGold : cBad, "%.0f%%", o * 100);
      PopID();
    }
    TextDisabled("%d units held back. You need the seat of government and two more.", std::max(0, men - used));
    int w = R.plan + 10 - G.day();
    BeginDisabled(w > 0);
    PushStyleColor(ImGuiCol_Button, {.46f, .20f, .18f, 1});
    if (Button(w > 0 ? ("Ready in " + std::to_string(w) + " days").c_str() : "Go tonight", {150 * S, 0})) {
      res(runCoup(coupSet));
      std::fill(coupSet, coupSet + 5, 0);
      view::refreshColours();
    }
    PopStyleColor();
    EndDisabled();
    SameLine();
    if (Button("Call it off")) planCoup(false);
    if (!inParty() || G.player >= 0) return;
  }
  head("By the gun");
  int t = townPick();
  PushTextWrapPos();
  TextDisabled("Start an uprising where you are strong. You leave politics behind and lead an army. It takes at least 4 thousand armed followers.");
  PopTextWrapPos();
  Text("%.1f thousand armed followers", myParty()->arms);
  SameLine(0, 16 * S);
  static bool sure = false;
  BeginDisabled(t < 0);
  if (Button(t < 0 ? "Pick a town on the map" : sure ? "Really go to war?" : ("Rise up in " + W.town[t].name).c_str())) {
    if (sure) {
      string e = startRising(t);
      res(e, "It has begun");
      sure = false;
      if (e.empty()) {
        view::refreshColours();
        EndDisabled();
        started();
        paused = true;
        return;
      }
    } else
      sure = true;
  } else if (sure && IsMouseClicked(0) && !IsItemHovered())
    sure = false;
  EndDisabled();
}
static void partyWin() {
  if (!inParty()) {
    on("Party") = false;
    return;
  }
  if (!begin("Party", 640, 650)) return;
  auto& r = *myRealm();
  auto& p = *myParty();
  PushFont(fBold, 21 * S);
  blob(pcol(p));
  TextUnformatted(p.name.c_str());
  PopFont();
  SameLine();
  TextDisabled("%s, led by %s", p.sort ? SORT[p.sort].name : LEAN[p.lean].name, p.boss.c_str());
  if (p.boss.size()) tip("Your own leader. Invented, like everyone you deal with by name.");
  partyFacts();
  if (G.role.report.size()) {
    head("How the night went");
    PushTextWrapPos();
    for (auto& s : G.role.report) TextColored(s[0] == '+' ? cGood : cBad, "%s", s.c_str() + 1);
    PopTextWrapPos();
    if (SmallButton("Close")) G.role.report.clear();
  }
  if (BeginTabBar("t")) {
    auto tab = [&](const char* l, int i) {
      bool o = BeginTabItem(l, nullptr, roleTab == i ? ImGuiTabItemFlags_SetSelected : 0);
      if (roleTab == i) roleTab = -1;
      return o;
    };
    bool pow = G.player >= 0;
    if (tab("Country", 0)) {
      if (BeginTable("cc", 2)) {
        TableNextRow();
        TableNextColumn();
        chamber(r, GetContentRegionAvail().x, G.role.id);
        TableNextColumn();
        leaderCard(G.role.nat);
        EndTable();
      }
      int x = -1;
      partyRows(G.role.nat, x, false, -2 * S);
      EndTabItem();
    }
    if (!pow && tab("Campaign", 1)) partyCampaign(), promises(), EndTabItem();
    if (!pow && tab("Parliament", 2)) partyHouse(), EndTabItem();
    if (!pow && tab("Street", 3)) partyStreet(), EndTabItem();
    if (!pow && tab("Shadows", 4)) partyShadow(), EndTabItem();
    if (!pow && tab("Take power", 5)) {
      partyPower();
      EndTabItem();
      if (!inParty()) {
        EndTabBar();
        End();
        return;
      }
    }
    if (pow && tab("Staying in power", 6)) {
      promises();
      head("The voters");
      if (r.next >= 0)
        Text("Next vote in %d days", std::max(0, r.next - G.day()));
      else
        TextDisabled("No vote is planned.");
      if (Button("Call an election in 60 days")) res(callVote(60), "The posters are going up");
      tip("Lose it and you are back in opposition, with everything you built.");
      SameLine();
      if (Button("Cancel elections")) res(delayVote(), "No more elections. Crowds are gathering");
      tip("Turns the country into a dictatorship. People will be in the street, and democracies will turn away.");
      EndTabItem();
    }
    if (TabItemButton("Sandbox", ImGuiTabItemFlags_Trailing)) boxN = G.role.nat, boxP = G.role.id, open("Sandbox:1");
    if (TabItemButton(layer == L_PARTY ? "Hide on map" : "Show on map", ImGuiTabItemFlags_Trailing)) setLayer(layer == L_PARTY ? -1 : L_PARTY);
    EndTabBar();
  }
  End();
}
/* ---------- looking at any country's politics, and joining in ---------- */
static float newCol[3] = {.85f, .55f, .25f};
static char newName[42] = "New Movement";
static int newLean = LN_CEN, newSort = 0;
static bool foundForm(int n, bool wide = true) {
  bool go = false;
  SetNextItemWidth(230 * S);
  InputText("##nm", newName, 41);
  SameLine();
  ColorEdit3("##nc", newCol, ImGuiColorEditFlags_NoInputs);
  if (wide) SameLine();
  SetNextItemWidth(170 * S);
  if (BeginCombo("##ns", SORT[newSort].name)) {
    for (int i = 0; i < SORTN; i++) {
      if (Selectable(SORT[i].name, i == newSort)) newSort = i;
      tip(SORT[i].what);
    }
    EndCombo();
  }
  tip(SORT[newSort].what);
  SameLine();
  SetNextItemWidth(150 * S);
  if (BeginCombo("##nl", LEAN[newLean].name)) {
    for (int i = 0; i < LEANN; i++)
      if (i != LN_BIG && Selectable(LEAN[i].name, i == newLean)) newLean = i;
    EndCombo();
  }
  go = Button(("Start it in " + G.nat[n].name).c_str(), {260 * S, 30 * S});
  if (wide) SameLine();
  TextDisabled("%s", SORT[newSort].what);
  return go && newName[0];
}
static void goParty(int n, int id) {
  beParty(n, id);
  sel.clear();
  started();
  jump(W.node[G.nat[n].cap], clampv(900 / std::sqrt(G.nat[n].cells + 200), 2.f, 16.f));
  setLayer(L_PARTY);
  open("Party");
}
static void politicsWin() {
  if (!begin("Parliaments", 560, 620)) return;
  static int n = -1, pick = -1;
  if (n < 0 || n >= (int)G.nat.size() || !G.nat[n].alive || G.realm[n].p.empty()) n = playing() ? G.player : inParty() ? G.role.nat : std::max(0, typeIdx("IRL"));
  SetNextItemWidth(260 * S);
  if (natCombo("##n", n)) pick = -1;
  if (G.nat[n].kind || G.realm[n].p.empty()) {
    TextDisabled("They have fighters, not parties.");
    End();
    return;
  }
  if (BeginTable("cc", 2)) {
    TableNextRow();
    TableNextColumn();
    chamber(G.realm[n], GetContentRegionAvail().x);
    TableNextColumn();
    leaderCard(n);
    EndTable();
  }
  partyRows(n, pick, true, -112 * S);
  BeginDisabled(pick < 0);
  if (Button(pick >= 0 && pick < (int)G.realm[n].p.size() ? ("Play as " + G.realm[n].p[pick].name).c_str() : "Pick a party", {300 * S, 30 * S})) goParty(n, pick);
  EndDisabled();
  tip("Leaves whoever you are playing now to the computer.");
  Text("Or start something new here:");
  if (foundForm(n)) {
    int i = foundParty(n, newName, (uint8_t)newLean, (uint8_t)newSort, newCol);
    if (i >= 0) goParty(n, i);
  }
  End();
}

/* ---------- a company ---------- */
static void corpFacts(Corp& c) {
  if (BeginTable("f", 4)) {
    TableNextRow();
    fact("Cash", cash(c.cash), c.cash < .3 ? cBad : cGood);
    fact("Profit a year", (c.year < 0 ? "-" : "") + cash(std::fabs(c.year * 365)), c.year < 0 ? cBad : cGood, "At today's pace, after tax and interest.");
    fact("The company is worth", cash(c.value), cGold);
    fact("Your share of it", fmt("%.0f%%", c.stake * 100), c.stake < .5f ? cBad : cBlue, "Below half, somebody could buy it from under you.");
    TableNextRow();
    fact("Quality", fmt("%.0f", c.quality), heat(c.quality / 90), "How good your products are. Research and good pay raise it.");
    fact("Fame", fmt("%.0f", c.brand), heat(c.brand / 80), "How many people know the name.");
    fact("World market", fmt("%.1f%%", c.share * 100), cBlue);
    fact("Debt", c.debt < .001 ? "None" : cash(c.debt), c.debt > c.value * .5 ? cBad : cBlue);
    EndTable();
  }
}
static bool corpBtn(const char* l, const string& e, const char* good) {
  (void)l;
  res(e, good);
  return true;
}
static void corpRun(Corp& c) {
  head("How you run it");
  slide("Price", &c.price, 60, 180, "%.0f%%", "Against the usual price. Cheaper sells more, dearer earns more on each.", 100, 240);
  slide("Wages", &c.wage, 70, 180, "%.0f%%", "Against the usual pay where your sites are. Better pay brings better people.", 100, 240);
  slide("Research", &c.lab, 0, 25, "%.0f%% of sales", "Raises quality over months and helps big projects.", 100, 240);
  slide("Advertising", &c.ads, 0, 15, "%.0f%% of sales", "Raises fame.", 100, 240);
  float cap = siteCap(c);
  TextDisabled("You sell %s a day and could make %s.", cash(c.sales).c_str(), cash(cap).c_str());
  if (c.sales > cap * .93f)
    TextColored(cGold, "Everything you make is sold. Build more, or raise the price.");
  else if (c.sales < cap * .6f)
    TextColored(cBad, "Your sites stand half empty. Lower the price, or work on quality and fame.");
  graph("Profit, a year", c.log, 60);
  head("Money");
  float x = clampv((float)c.value * .15f, .2f, 500.f);
  if (Button(("Borrow " + cash(x)).c_str())) corpBtn("", corpLoan(x), "The bank said yes");
  SameLine();
  if (Button("Pay back")) corpBtn("", corpLoan(-1e9), "Paid");
  SameLine();
  if (Button(("Sell a tenth for " + cash(c.value * .1f)).c_str())) corpBtn("", corpShares(0), "Sold");
  SameLine();
  if (Button(("Buy a tenth for " + cash(c.value * .11f)).c_str())) corpBtn("", corpShares(1), "Yours again");
}
static void corpSites(Corp& c) {
  int t = selTown >= 0 && selTown < W.NT ? selTown : -1;
  if (t < 0)
    TextDisabled("Click any town on Earth to build there. Rich places have good people, poor ones have cheap ones.");
  else {
    int n = hold(t);
    flagName(n);
    SameLine();
    Text("%s", W.town[t].name.c_str());
    SameLine();
    TextDisabled("stability %.0f%%, business tax %.0f%%", G.nat[n].stab, G.nat[n].tax[1] * 100);
    if (Button((string("Build a ") + FIELD[c.field].site + "  " + cash(siteCost(c, t))).c_str())) corpBtn("", corpBuild(t), "It opens today");
  }
  if (BeginTable("s", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, -2 * S})) {
    TableSetupColumn("Town", 0, 1.4f);
    TableSetupColumn("Country", 0, 1.4f);
    TableSetupColumn("Size", 0, .5f);
    TableSetupColumn("Condition", 0, 1);
    TableSetupColumn("##b", 0, 1.1f);
    TableHeadersRow();
    for (int i = 0; i < (int)c.site.size(); i++) {
      auto& p = c.site[i];
      TableNextRow();
      TableNextColumn();
      PushID(i);
      TextUnformatted(W.town[p.town].name.c_str());
      TableNextColumn();
      flagName(hold(p.town), 20);
      TableNextColumn();
      Text("%.0f", p.size);
      TableNextColumn();
      bar(p.hp, p.hp > .7f ? ImVec4(.28f, .46f, .32f, 1) : ImVec4(.52f, .30f, .24f, 1), fmt("%.0f%%", p.hp * 100).c_str());
      TableNextColumn();
      if (SmallButton("Show")) focus(W.node[p.town], 12), selTown = p.town;
      SameLine();
      if (SmallButton("Sell")) {
        corpBtn("", corpSell(i), "Sold");
        PopID();
        break;
      }
      PopID();
    }
    EndTable();
  }
}
static void corpIdeas(Corp& c) {
  if (c.idea >= 0) {
    Text("Working on: %s", FIELD[c.field].idea[c.idea]);
    bar(1 - c.ideaLeft / (float)std::max(1, c.ideaAll), {.32f, .48f, .58f, 1}, (std::to_string(c.ideaLeft) + " days left").c_str());
  }
  PushTextWrapPos();
  TextDisabled("A big project that works makes everything you sell better, and pays you licence money for years. One that fails pays nothing.");
  PopTextWrapPos();
  for (int k = 0; k < 4; k++) {
    PushID(k);
    head(FIELD[c.field].idea[k]);
    float o = ideaOdds(c, k);
    TextDisabled("%s, about %d days", cash(ideaCost(c, k)).c_str(), int((110 + 90 * k) * clampv(1.25f - c.lab * 4, .5f, 1.25f)));
    SameLine(260 * S);
    TextColored(o > .6f ? cGood : o > .4f ? cGold : cBad, "%.0f%% chance", o * 100);
    SameLine(GetWindowWidth() - 90 * S);
    BeginDisabled(c.idea >= 0);
    if (SmallButton("Start")) corpBtn("", corpIdea(k), "Your best people are on it");
    EndDisabled();
    PopID();
  }
  if (c.royal > 1e-5f) Text("Licence money: %s a day", cash(c.royal).c_str());
}
static void corpOrders(Corp& c) {
  bool men = c.field == F_SOLDIERS;
  if (men) {
    Text("%.0f brigades ready to go", std::floor(c.men));
    tip("More camps train more. They fight on the map under your client's flag, and come home when the contract ends.");
  }
  head("Contracts you have");
  if (c.deal.empty()) TextDisabled("None.");
  for (auto& d : c.deal) {
    PushID(d.id);
    flagName(d.nat);
    SameLine();
    if (men)
      TextDisabled("%.0f of %.0f brigades left, %s a day, %d days to go", d.left, d.qty, cash(d.pay).c_str(), std::max(0, d.till - G.day()));
    else
      TextDisabled("%s of %s %s still to make, %d days", count(d.left).c_str(), count(d.qty).c_str(), eqName(d.eq), std::max(0, d.till - G.day()));
    if (men) {
      SameLine();
      if (SmallButton("Show") && d.units.size())
        if (auto* u = unitById(d.units[0])) focus(u->p, 12);
    }
    PopID();
  }
  head(men ? "Who needs soldiers" : "Who wants to buy");
  if (G.offers.empty()) TextDisabled("Nobody right now. New ones come every week.");
  for (int i = 0; i < (int)G.offers.size(); i++) {
    auto& d = G.offers[i];
    if (!G.nat[d.nat].alive) continue;
    PushID(d.id);
    flagName(d.nat);
    bool dirty = !men && (G.nat[d.nat].kind == MILITANT || atWar(d.nat, c.nat) || G.nat[c.nat].sanction[d.nat] || opinion(c.nat, d.nat) < -45);
    SameLine();
    if (men)
      TextDisabled(d.qty < 2 ? "%.0f brigade for %d days, %s a day" : "%.0f brigades for %d days, %s a day", d.qty, d.days, cash(d.pay).c_str());
    else
      TextDisabled("%s %s in %d days, %s", count(d.qty).c_str(), eqName(d.eq), d.days, cash(d.pay).c_str());
    if (dirty) {
      SameLine();
      TextColored(cBad, "against the law");
      tip("Your own country won't like this. It draws attention, and maybe a court case.");
    }
    SameLine(GetWindowWidth() - 90 * S);
    bool hit = SmallButton("Accept");
    PopID();
    if (hit) {
      corpBtn("", takeOffer(i), "Signed");
      break;
    }
  }
}
static void corpGovs(Corp& c) {
  static int n = -1;
  if (n < 0 || !G.nat[n].alive) n = c.nat;
  SetNextItemWidth(240 * S);
  natCombo("##g", n);
  float p = c.pull.count(n) ? c.pull[n] : 0;
  auto& N = G.nat[n];
  bar(p, {.48f, .42f, .26f, 1}, (string("They listen to you ") + fmt("%.0f%%", p * 100)).c_str());
  TextDisabled("Business tax %.0f%%. Work rules: %s. Corruption is %s.", N.tax[1] * 100, POL[2].opt[N.pol[2]], G.crime[n].corrupt < .2f ? "rare" : G.crime[n].corrupt < .45f ? "common" : "everywhere");
  float d = clampv(yearOf(n) * .0004f, .05f, 4.f);
  if (Button(("Dinners and donations  " + cash(d)).c_str())) corpBtn("", corpLobby(n, 0), "They remember your name now");
  SameLine();
  if (Button("Ask for lower tax")) corpBtn("", corpLobby(n, 1), "Three points lower from tomorrow");
  tip("Needs 40%.");
  SameLine();
  if (Button("Ask for state money")) corpBtn("", corpLobby(n, 2), "The cheque is in the post");
  tip("Needs 30%.");
  if (Button("Loosen the work rules")) corpBtn("", corpLobby(n, 3), "Parliament hardly read it");
  tip("Needs 60%.");
  SameLine();
  if (Button(("Pay the opposition  " + cash(d * 2)).c_str())) corpBtn("", corpLobby(n, 4), "Their campaign has never looked better");
  tip("Helps the biggest party out of power. The government may find out.");
  head("Take over the country");
  PushTextWrapPos();
  TextDisabled("%s", c.field == F_SOLDIERS ? "With more men than its army can stop, in a country that is already shaky, your soldiers can walk into the palace."
                                           : "In a small country where they listen to you more than 85%, and your company is a quarter the size of its economy, you can simply move in.");
  PopTextWrapPos();
  static bool sure = false;
  if (Button(sure ? "Really?" : ("Take over " + N.name).c_str())) {
    if (sure) {
      string e = corpCoup(n);
      res(e, "The board now meets in the palace");
      sure = false;
      if (e.empty() && playing()) started(), view::refreshColours();
    } else
      sure = true;
  } else if (sure && IsMouseClicked(0) && !IsItemHovered())
    sure = false;
}
static void corpRivals(Corp& c) {
  static bool all = false;
  Checkbox("Every trade", &all);
  vector<int> l;
  for (int i = 0; i < (int)G.corps.size(); i++)
    if (G.corps[i].alive && (all || G.corps[i].field == c.field)) l.push_back(i);
  std::sort(l.begin(), l.end(), [](int a, int b) { return G.corps[a].value > G.corps[b].value; });
  if (BeginTable("r", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, -2 * S})) {
    TableSetupColumn("Company", 0, 1.7f);
    TableSetupColumn("From", 0, 1.3f);
    TableSetupColumn("Worth", 0, .7f);
    TableSetupColumn("Market", 0, .6f);
    TableSetupColumn("Quality", 0, .6f);
    TableSetupColumn("##b", 0, 1.1f);
    TableSetupScrollFreeze(0, 1);
    TableHeadersRow();
    for (int i : l) {
      auto& o = G.corps[i];
      TableNextRow();
      TableNextColumn();
      PushID(i);
      blob({o.col[0], o.col[1], o.col[2], 1});
      if (o.mine)
        TextColored(cGold, "%s", o.name.c_str());
      else
        TextUnformatted(o.name.c_str());
      tip(FIELD[o.field].name);
      TableNextColumn();
      flagName(o.nat, 20);
      TableNextColumn();
      Text("%s", cash(o.value).c_str());
      TableNextColumn();
      Text("%.1f%%", o.share * 100);
      TableNextColumn();
      Text("%.0f", o.quality);
      TableNextColumn();
      if (!o.mine && SmallButton(("Buy  " + cash(o.value * 1.35f)).c_str())) corpBtn("", corpBuy(i), "It's yours");
      PopID();
    }
    EndTable();
  }
}
static void corpWin() {
  if (!inCorp()) {
    on("Company") = false;
    return;
  }
  if (!begin("Company", 640, 640)) return;
  auto& c = *myCorp();
  PushFont(fBold, 21 * S);
  blob({c.col[0], c.col[1], c.col[2], 1});
  TextUnformatted(c.name.c_str());
  PopFont();
  SameLine();
  TextDisabled("%s, from %s, %s", FIELD[c.field].name, W.town[c.hq].name.c_str(), G.nat[c.nat].name.c_str());
  corpFacts(c);
  if (c.heat > 30) TextColored(cBad, "Lawyers are taking an interest in you.");
  if (BeginTabBar("t")) {
    auto tab = [&](const char* l, int i) {
      bool o = BeginTabItem(l, nullptr, roleTab == i ? ImGuiTabItemFlags_SetSelected : 0);
      if (roleTab == i) roleTab = -1;
      return o;
    };
    if (tab("Business", 0)) corpRun(c), EndTabItem();
    if (tab("Sites", 1)) corpSites(c), EndTabItem();
    if (tab("Projects", 2)) corpIdeas(c), EndTabItem();
    if ((c.field == F_ARMS || c.field == F_SOLDIERS) && tab("Contracts", 3)) corpOrders(c), EndTabItem();
    if (tab("Governments", 4)) corpGovs(c), EndTabItem();
    if (inCorp() && tab("Rivals", 5)) corpRivals(c), EndTabItem();
    if (TabItemButton("Sandbox", ImGuiTabItemFlags_Trailing)) boxC = G.role.id, open("Sandbox:2");
    EndTabBar();
  }
  End();
}
/* ---------- the strip on top ---------- */
static void roleBar(float dw) {
  if (playing() || (!inParty() && !inCorp())) return;
  SetNextWindowPos({0, 32 * S});
  SetNextWindowSize({dw, 29 * S});
  PushStyleVar(ImGuiStyleVar_WindowPadding, {10 * S, 4 * S});
  PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
  PushStyleVar(ImGuiStyleVar_WindowMinSize, {10, 10});
  SetNextWindowBgAlpha(.80f);
  Begin("##role", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing);
  auto it = [&](const char* k, const string& v, ImVec4 c = ImVec4(.92f, .94f, .96f, 1)) {
    SameLine(0, 20 * S);
    TextDisabled("%s", k);
    SameLine(0, 5 * S);
    TextColored(c, "%s", v.c_str());
  };
  if (inParty()) {
    auto& p = *myParty();
    auto& r = *myRealm();
    flagName(G.role.nat, 25);
    SameLine(0, 14 * S);
    blob(pcol(p));
    TextUnformatted(p.name.c_str());
    it("Influence", fmt("%.0f", G.role.cap), cGold);
    it("Money", mil(p.cash), cGood);
    static int d = -1;
    static float v = 0;
    if (d != G.day()) d = G.day(), v = polls(G.role.nat)[G.role.id];
    it("Support", fmt("%.1f%%", v * 100));
    it("Next vote", r.next < 0 ? "none" : std::to_string(std::max(0, r.next - G.day())) + " days");
    it("Street", fmt("%.0f", r.street), r.street > 60 ? cBad : ImVec4(.92f, .94f, .96f, 1));
  } else {
    auto& c = *myCorp();
    flagName(c.nat, 25);
    SameLine(0, 14 * S);
    blob({c.col[0], c.col[1], c.col[2], 1});
    TextUnformatted(c.name.c_str());
    it("Cash", cash(c.cash), c.cash < .2 ? cBad : cGood);
    it("Profit", (c.year < 0 ? "-" : "") + cash(std::fabs(c.year * 365)) + "/year", c.year < 0 ? cBad : cGood);
    it("Worth", cash(c.value), cGold);
    it("Market", fmt("%.1f%%", c.share * 100));
  }
  End();
  PopStyleVar(3);
}
static void roleMarks() {  // offices and sites on the map
  auto* L = GetBackgroundDrawList();
  auto mark = [&](int t, const float* c, int n, bool sq) {
    V2 p = view::project(W.node[t]);
    auto d = GetIO().DisplaySize;
    if (p.x < 0 || p.y < 0 || p.x > d.x || p.y > d.y) return;
    float r = (sq ? 7 : 6.5f) * S;
    ImU32 f = ColorConvertFloat4ToU32({c[0], c[1], c[2], 1}), o = IM_COL32(8, 11, 15, 255);
    ImVec2 q = {p.x, p.y - 15 * S};
    L->AddLine({p.x, p.y - 3 * S}, q, o, 2 * S);
    if (sq)
      L->AddRectFilled({q.x - r, q.y - r}, {q.x + r, q.y + r}, f, 2 * S), L->AddRect({q.x - r, q.y - r}, {q.x + r, q.y + r}, o, 2 * S, 0, 1.5f * S);
    else
      L->AddCircleFilled(q, r, f, 20), L->AddCircle(q, r, o, 20, 1.5f * S);
    if (n > 1) {
      string s = std::to_string(n);
      auto z = fBold->CalcTextSizeA(12 * S, 1e9f, 0, s.c_str());
      bool dark = c[0] * .3f + c[1] * .6f + c[2] * .1f > .5f;
      L->AddText(fBold, 12 * S, {q.x - z.x / 2, q.y - z.y / 2}, dark ? IM_COL32(10, 14, 18, 255) : IM_COL32(255, 255, 255, 255), s.c_str());
    }
  };
  if (inParty())
    for (auto& [t, n] : G.role.branch) mark(t, myParty()->col, n, false);
  auto* c = G.corps.size() && (tool == T_SITE || tool == T_UNSITE) ? &G.corps[clampv(boxC, 0, (int)G.corps.size() - 1)] : inCorp() ? myCorp() : nullptr;
  if (c)
    for (auto& p : c->site) mark(p.town, c->col, (int)std::lround(p.size), true);
}
/* ---------- start menu ---------- */
static void todayFirst(float ag) {
  if (!G.scene.empty() || G.tick) newGame(-1, ag), view::refreshColours();
}
static void menuParty(float ag) {
  static int n = -1, pick = -1;
  todayFirst(ag);
  if (n < 0 || n >= (int)G.nat.size() || !G.nat[n].alive || G.realm[n].p.empty()) n = std::max(0, typeIdx("IRL")), pick = -1;
  SetNextItemWidth(260 * S);
  if (natCombo("##n", n)) pick = -1, jump(W.node[G.nat[n].cap], 5);
  SameLine();
  TextDisabled("Win votes, fill the squares, or work in the dark.");
  if (G.nat[n].kind || G.realm[n].p.empty()) {
    TextDisabled("They have fighters, not parties. You can play them under Play a country.");
    return;
  }
  if (BeginTable("cc", 2)) {
    TableSetupColumn("a", 0, .8f);
    TableSetupColumn("b", 0, 1.2f);
    TableNextRow();
    TableNextColumn();
    chamber(G.realm[n], GetContentRegionAvail().x);
    TableNextColumn();
    leaderCard(n);
    TextDisabled("Leaders and parties as of late December 2026. Seats are rough.");
    EndTable();
  }
  bool go = partyRows(n, pick, true, -118 * S);
  BeginDisabled(pick < 0);
  go |= Button(pick >= 0 && pick < (int)G.realm[n].p.size() ? ("Play as " + G.realm[n].p[pick].name).c_str() : "Pick a party", {340 * S, 32 * S});
  EndDisabled();
  if (go && pick >= 0) {
    goParty(n, pick);
    return;
  }
  TextDisabled("Or start your own:");
  if (foundForm(n)) {
    int i = foundParty(n, newName, (uint8_t)newLean, (uint8_t)newSort, newCol);
    if (i >= 0) goParty(n, i);
  }
}
static void menuCorp(float ag) {
  static int f = 0, n = -1;
  static char nm[42] = "My Company";
  static float col[3] = {.35f, .65f, .9f};
  static int rich = 1;
  todayFirst(ag);
  if (n < 0 || !G.nat[n].alive) n = std::max(0, typeIdx("IRL"));
  float w = (GetContentRegionAvail().x - 8 * S) / 2, h = 60 * S;
  auto* L = GetWindowDrawList();
  for (int i = 0; i < FIELDN; i++) {
    if (i & 1) SameLine(0, 8 * S);
    PushID(i);
    auto p = GetCursorScreenPos();
    if (InvisibleButton("##f", {w, h})) f = i;
    bool hv = IsItemHovered();
    L->AddRectFilled(p, {p.x + w, p.y + h}, f == i ? IM_COL32(44, 66, 86, 255) : hv ? IM_COL32(36, 46, 58, 255) : IM_COL32(24, 30, 38, 255), 4 * S);
    auto& d = FIELD[i];
    L->AddRectFilled(p, {p.x + 4 * S, p.y + h}, ColorConvertFloat4ToU32({d.col[0], d.col[1], d.col[2], 1}), 2 * S);
    L->AddText(fHead, 17 * S, {p.x + 13 * S, p.y + 4 * S}, IM_COL32(245, 243, 236, 255), d.name);
    L->AddText(fBody, 13 * S, {p.x + 13 * S, p.y + 23 * S}, IM_COL32(158, 167, 178, 255), d.what, nullptr, w - 20 * S);
    PopID();
  }
  Spacing();
  SetNextItemWidth(260 * S);
  InputText("Name", nm, 41);
  SameLine();
  ColorEdit3("##c", col, ImGuiColorEditFlags_NoInputs);
  SetNextItemWidth(260 * S);
  if (natCombo("Home", n)) jump(W.node[G.nat[n].cap], 5);
  static const char* rt[] = {"A garage and a dream", "A rich uncle", "Old money"};
  static const double rv[] = {3, 8, 40};
  SetNextItemWidth(260 * S);
  Combo("Start with", &rich, rt, 3);
  SameLine();
  TextDisabled("%s", cash(rv[rich]).c_str());
  if (Button("Open for business", {260 * S, 32 * S})) {
    int id = foundCorp(nm, (uint8_t)f, G.nat[n].cap, col, rv[rich]);
    if (id < 0)
      tell("Give it a name");
    else {
      beCorp(id);
      started();
      jump(W.node[G.corps[id].hq], 7);
      open("Company");
    }
  }
  SameLine();
  TextDisabled("Every company in the game is invented.");
}
