// The ministers window, and the switch that shows up in the windows they can take over.
static bool preset(uint8_t on, uint8_t aim, uint8_t stance, float size) {
  auto& s = G.staff;
  return s.on == on && s.aim == aim && s.stance == stance && std::fabs(s.size - size) < .01f;
}
static void hire(uint8_t on, uint8_t aim, uint8_t stance, float size) {
  if (on) G.staff.keep = aim == 2 ? 6 : 20;
  G.staff.on = on, G.staff.aim = aim, G.staff.stance = stance, G.staff.size = size;
}
static void handOver() {  // a new game, for someone who ticked the box on the front page
  if (handsOff && G.tick == 0 && G.player >= 0 && !G.staff.on) hire((1 << STAFFN) - 1, 2, ATTACK, 1);
}
// one line at the top of Economy, Production, Construction, Formations and Research
static void staffLine(int job) {
  bool o = staffed(job);
  if (Checkbox("Let a minister run this", &o)) G.staff.on ^= 1 << job;
  tip(STAFFWHAT[job]);
  if (o) {
    SameLine();
    TextColored(cGold, "They will change what you set here.");
  }
  SameLine();
  if (SmallButton("All ministers")) open("Ministers");
}
static void staffWin() {
  if (!begin("Ministers", 520, 640)) return;
  auto& s = G.staff;
  TextWrapped("Hand over the parts you don't want to think about. Ministers pay the same prices as you and never start wars.");
  Dummy({0, 4 * S});
  constexpr uint8_t ALL = (1 << STAFFN) - 1;
  struct P {
    const char *n, *w;
    uint8_t on, aim, st;
    float size;
  };
  static const P ps[] = {
      {"Just let me expand",
       "Everything is run for you, the army is kept full and new brigades head for the front by themselves.", ALL, 2, ATTACK, 1},
      {"Steady growth",
       "Everything is run for you, with the money going into the economy and a smaller army that holds its ground.", ALL, 0,
       DEFEND, .6f},
      {"I'll do it myself", "Sends every minister home.", 0, 1, DEFEND, .85f}};
  float bw = (GetContentRegionAvail().x - GetStyle().ItemSpacing.x * 2) / 3;
  for (int i = 0; i < 3; i++) {
    auto& p = ps[i];
    if (i) SameLine();
    bool a = i == 2 ? !s.on : preset(p.on, p.aim, p.st, p.size);
    if (a) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
    if (Button(p.n, {bw, 34 * S})) hire(p.on, p.aim, p.st, p.size);
    if (a) PopStyleColor();
    tip(p.w);
  }
  head("Who is in charge");
  static const char* win[] = {"Economy", "Production", "Construction", "Formations", "Research"};
  for (int i = 0; i < STAFFN; i++) {
    PushID(i);
    bool o = staffed(i);
    if (Checkbox(STAFFNAME[i], &o)) s.on ^= 1 << i;
    tip(STAFFWHAT[i]);
    SameLine(170 * S);
    if (o)
      TextColored(cGood, "Minister");
    else
      TextDisabled("You");
    SameLine(GetWindowWidth() - 90 * S);
    if (SmallButton("Open")) open(win[i]);
    PopID();
  }
  head("Orders");
  BeginDisabled(!s.on);
  static const char* am[] = {"Growth", "Balanced", "War"};
  TextUnformatted("What matters most");
  for (int i = 0; i < 3; i++) {
    SameLine(i ? 0 : 200 * S, i ? 8 * S : -1);
    if (RadioButton(am[i], s.aim == i)) s.aim = (uint8_t)i;
  }
  static const char* st[] = {"Wait for me", "Defend", "Attack"};
  TextUnformatted("New brigades should");
  tip("Attack and Defend brigades find their own place on the front. The ones that wait only move when you tell them.");
  for (int i = 0; i < 3; i++) {
    SameLine(i ? 0 : 200 * S, i ? 8 * S : -1);
    if (RadioButton(st[i], s.stance == i)) s.stance = (uint8_t)i;
  }
  float z = s.size * 100;
  TextUnformatted("Size of the army");
  SameLine(200 * S);
  SetNextItemWidth(-1);
  if (SliderFloat("##z", &z, 0, 100, "%.0f%% of what you can keep")) s.size = z / 100;
  TextUnformatted("Money to leave alone");
  SameLine(200 * S);
  SetNextItemWidth(-1);
  SliderFloat("##k", &s.keep, 0, 120, "%.0f days of spending");
  tip("Halved in a war. Oil, steel and shells for a war are the one thing they will dip into it for.");
  TextDisabled("They stop spending at %s. You have %s.", cash(staffKeep()).c_str(), cash(me().money).c_str());
  EndDisabled();
  if (s.on & 1 << SF_ARMS) TextDisabled("Factories on warships and warheads stay where you put them.");
  head("What they have been doing");
  if (s.did.empty()) TextDisabled(s.on ? "Give them a few days." : "Nobody has been hired yet.");
  BeginChild("did");
  for (auto& l : s.did) {
    size_t k = l.find('|');
    if (k == string::npos) continue;
    TextDisabled("%s", l.substr(0, k).c_str());
    SameLine(110 * S);
    TextWrapped("%s", l.c_str() + k + 1);
  }
  EndChild();
  End();
}
