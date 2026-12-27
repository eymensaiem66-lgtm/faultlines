// The Underworld window. Part of ui.cpp.
static bool crook(int n) { return n >= 0 && n < (int)G.nat.size() && G.nat[n].alive && G.nat[n].kind != STATE && G.crime[n].home >= 0; }
static int policeOf(int g) {
  auto& c = G.crime[g];
  int h = hold(c.home);
  if (h == g || G.nat[h].kind) h = G.nat[g].host >= 0 && G.nat[G.nat[g].host].alive ? G.nat[g].host : homeland(c.home);
  return h;
}
static const char* stateOf(int g) { return hiding(g) ? "in hiding" : inWar(g) ? "at war" : "holds ground"; }
static int mainTrade(const Crime& c) { return int(std::max_element(c.earn, c.earn + RACKETN) - c.earn); }
static ImVec4 tint(int r) { return {RACKET[r].col[0], RACKET[r].col[1], RACKET[r].col[2], 1}; }
static void blob(ImVec4 c) {
  auto p = GetCursorScreenPos();
  float h = GetTextLineHeight();
  GetWindowDrawList()->AddCircleFilled({p.x + 6 * S, p.y + h * .55f}, 4.5f * S, ColorConvertFloat4ToU32(c), 14);
  Dummy({13 * S, h});
  SameLine(0, 4 * S);
}
static void turfFacts(int g, int& towns, float& ppl) {
  towns = 0, ppl = 0;
  for (int t = 0; t < W.NT; t++) {
    int w;
    if (gripOn(t, &w) > .12f && w == g) towns++, ppl += W.town[t].pop;
  }
}
static void underBoss() {
  int P = G.player;
  auto& n = me();
  auto& c = G.crime[P];
  if (c.home < 0) {
    TextDisabled("You run a country now. Leave the corners to somebody else.");
    return;
  }
  int h = policeOf(P), towns;
  float ppl;
  turfFacts(P, towns, ppl);
  if (BeginTable("f", 4)) {
    TableNextRow();
    fact("Dirty money a day", cash(crimeIncome(P)), cGood, "Before bribes.");
    fact("Bribes a day", cash(crimeBribes(P)), cGold);
    fact("Hidden members", fmt("%.0f", c.cells), c.cells > 20 ? cGood : c.cells > 8 ? cGold : cBad, "People you can call on. More income draws more of them. Arrests cost you some.");
    fact("Heat", c.heat < 15 ? "Low" : c.heat < 40 ? "Noticed" : c.heat < 70 ? "Hunted" : "Most wanted", c.heat < 15 ? cGood : c.heat < 40 ? cGold : cBad,
         "How hard the police look for you. War, threats and big profits raise it. It fades by itself, and faster with bribes.");
    TableNextRow();
    fact("Streets you run", std::to_string(towns) + (towns == 1 ? " town" : " towns"), cBlue, "Where people pay you and stay quiet.");
    fact("People living there", fmt("%.1f million", ppl), cBlue);
    fact(h >= 0 ? (G.nat[h].name + "'s police").c_str() : "Police", h < 0 ? "None" : G.crime[h].police < .35f ? "Weak" : G.crime[h].police < .6f ? "Decent" : "Strong",
         h < 0 || G.crime[h].police < .35f ? cGood : G.crime[h].police < .6f ? cGold : cBad);
    fact("Can they be bought?", h < 0 ? "-" : G.crime[h].corrupt > .5f ? "Easily" : G.crime[h].corrupt > .25f ? "Some of them" : "Hardly", h >= 0 && G.crime[h].corrupt > .5f ? cGood : cGold);
    EndTable();
  }
  if (c.hidden) {
    head("You are in hiding");
    PushTextWrapPos();
    TextUnformatted("You hold no land and no army can find you. The money keeps coming, a little less of it. When you are ready, pick a town and step back out.");
    PopTextWrapPos();
    static vector<int> way;
    static int wd = -1, wp = -1;
    if (wd != G.day() || wp != P) wd = G.day(), wp = P, way = wayBack(P);
    if (way.empty()) TextDisabled("No town within reach is right for it.");
    for (int t : way) {
      if (t >= W.NT || hold(t) == P) continue;
      PushID(t);
      if (SmallButton("Show")) focus(W.node[t], 14);
      SameLine();
      Text("%s", W.town[t].name.c_str());
      SameLine();
      TextDisabled("%s, %s", G.nat[hold(t)].name.c_str(), G.ts[t].unrest > .4f ? "angry at the government" : G.ts[t].unrest > .2f ? "restless" : "calm");
      SameLine(GetWindowWidth() - 232 * S);
      if (SmallButton("Take over quietly")) res(surface(P, t, true), "The streets are yours. Nobody has fired a shot yet"), wd = -1, view::refreshColours();
      tip("The government leaves you alone for a few months.");
      SameLine();
      if (SmallButton("Seize it")) res(surface(P, t, false), "You are back, and at war"), wd = -1, view::refreshColours();
      tip("A bigger area, and war from the first hour.");
      PopID();
    }
  }
  head("What you sell");
  if (BeginTable("r", 5, ImGuiTableFlags_RowBg)) {
    TableSetupColumn("Trade", 0, 1.7f);
    TableSetupColumn("Your size", 0, 1.3f);
    TableSetupColumn("Brings in a day", 0, 1.1f);
    TableSetupColumn("Street price", 0, 1);
    TableSetupColumn("##g", 0, 1.2f);
    TableHeadersRow();
    for (int r = 0; r < RACKETN; r++) {
      if (r < 4 && year() < 1960) continue;
      TableNextRow();
      TableNextColumn();
      PushID(r);
      blob(tint(r));
      TextUnformatted(RACKET[r].name);
      tip(RACKET[r].what);
      TableNextColumn();
      bar(c.make[r] / 6, {.32f, .48f, .58f, 1}, fmt("%.1f", c.make[r]).c_str());
      TableNextColumn();
      if (c.earn[r] > .0005f)
        TextColored(cGood, "%s", cash(c.earn[r]).c_str());
      else
        TextDisabled("-");
      TableNextColumn();
      float p = G.black[r];
      if (r == K_PROTECT)
        TextDisabled("-");
      else
        TextColored(p > 1.1f ? cGood : p < .8f ? cBad : cGold, "%.0f%%", p * 100);
      TableNextColumn();
      if (SmallButton(("Grow  " + cash(racketCost(P, r))).c_str())) res(growRacket(P, r), string("More ") + RACKET[r].name + " from today");
      PopID();
    }
    EndTable();
  }
  head("Staying out of jail");
  slide("Share paid in bribes", &c.bribe, 0, 100, "%.0f%%", "Fewer raids, fewer losses, less heat. At full it costs about a third of what you earn.", 100, 240);
  bar(c.front, {.30f, .44f, .30f, 1}, ("Front businesses " + fmt("%.0f%%", c.front * 100)).c_str(), 240 * S);
  tip("Car washes, bars and building firms that hide the money. Raids find less.");
  SameLine();
  if (Button(("Open more  " + cash(2 + c.front * 7)).c_str())) res(openFront(P), "A new car wash opens on Monday");
  if (Button("Frighten the police  $800M")) res(scarePolice(P), "Several stations will not open tomorrow");
  tip("Weakens the police and makes them easier to buy. Raises your heat, and the government won't forget it.");
  if (!c.hidden) {
    SameLine();
    if (Button("Hire gunmen  $1.6B")) res(hireGunmen(P), "A new brigade is gathering");
    tip("A brigade straight away, no training. Uses up hidden members.");
    static bool sure = false;
    SameLine();
    if (Button(sure ? "Really give up all your ground?" : "Go into hiding")) {
      if (sure)
        res(goHide(P) ? "" : "You have nowhere to hide"), view::refreshColours(), sure = false;
      else
        sure = true;
    }
    if (sure && !IsItemHovered() && IsMouseClicked(0)) sure = false;
    tip("Your fighters melt into the crowd and every war ends. You lose your land but not your business.");
  }
  if (inWar(P)) {
    head("Buy some peace");
    static float pay = 5;
    SetNextItemWidth(180 * S);
    SliderFloat("billion", &pay, 1, std::max(5.f, std::min(200.f, (float)n.money)), "%.0f");
    for (int o : enemiesOf(P)) {
      if (G.nat[o].kind) continue;
      PushID(o);
      if (Button(("Offer it to " + G.nat[o].name).c_str())) res(truceOffer(P, o, pay), "They took it. The shooting stops tonight"), view::refreshColours();
      tip("Poor and corrupt governments ask for less. Everyone keeps the ground they stand on.");
      PopID();
    }
  }
}
static void underPolice() {
  int P = G.player;
  auto& n = me();
  auto& c = G.crime[P];
  if (BeginTable("f", 4)) {
    TableNextRow();
    fact("Earned by criminals here", cash(c.lost) + " a day", c.lost > ecoDay(P) * .1f ? cBad : c.lost > ecoDay(P) * .03f ? cGold : cGood, "Untaxed. Some of it comes straight out of your budget.");
    fact("Corruption", c.corrupt < .2f ? "Rare" : c.corrupt < .45f ? "Common" : "Everywhere", c.corrupt < .2f ? cGood : c.corrupt < .45f ? cGold : cBad, "How easily your police and judges are bought.");
    fact("Tax on legal drugs", c.tax > .0005f ? cash(c.tax) + " a day" : "None", cBlue);
    fact("Seized lately", c.seized > .0005f ? cash(c.seized) : "Nothing", cBlue);
    EndTable();
  }
  head("Law and order");
  slide("Police", &c.police, 5, 100, "%.0f%%", "Smaller profits for the gangs and more raids that work. Above what the country is used to it costs extra, and above 70% people feel watched.", 100, 240);
  slide("Hunt for corrupt officials", &c.clean, 0, 100, "%.0f%%", "Slow, and costs money every day, but bribes stop working.", 100, 240);
  if (year() >= 1960) {
    head("Sell it in shops instead");
    for (int k : {(int)K_CANNABIS, (int)K_COCAINE, (int)K_SYNTH, (int)K_HEROIN}) {
      bool on = c.legal >> k & 1;
      if (k != K_CANNABIS) SameLine(0, 16 * S);
      if (Checkbox(RACKET[k].name, &on)) legalise(P, k, on);
      tip("Legal shops pay tax and take the gangs' customers. The clergy and many parents will be furious.");
    }
  }
  head("Groups on your soil");
  bool any = false;
  for (int g = 0; g < (int)G.nat.size(); g++) {
    if (!crook(g) || policeOf(g) != P) continue;
    any = true;
    auto& q = G.crime[g];
    PushID(g);
    flagName(g, 26);
    SameLine();
    TextDisabled("%s, %s a day", hiding(g) ? "hidden" : inWar(g) ? "at war" : RACKET[mainTrade(q)].name, cash(crimeIncome(g)).c_str());
    SameLine(GetWindowWidth() - 180 * S);
    if (SmallButton("Show")) focus(W.node[q.home], 9);
    SameLine();
    if (SmallButton(("Raid  " + cash(.4f + ecoDay(P) * .05f)).c_str())) res(raidGang(P, g));
    tip("Takes some of their money and people if it works. Strong, clean police succeed more often.");
    PopID();
  }
  if (!any) TextColored(cGood, "None that you know of.");
  (void)n;
}
static void underPrices() {
  int P = G.player;
  if (BeginTable("p", playing() ? 4 : 3, ImGuiTableFlags_RowBg)) {
    TableSetupColumn("On the street", 0, 1.3f);
    TableSetupColumn("Price", 0, .9f);
    TableSetupColumn("Biggest seller", 0, 1.8f);
    if (playing()) TableSetupColumn("In your country", 0, 1);
    TableHeadersRow();
    for (int r = 0; r < RACKETN; r++) {
      if (r == K_PROTECT || (r < 4 && year() < 1960)) continue;
      int b = -1;
      for (int g = 0; g < (int)G.nat.size(); g++)
        if (crook(g) && G.crime[g].earn[r] > .001f && (b < 0 || G.crime[g].earn[r] > G.crime[b].earn[r])) b = g;
      TableNextRow();
      TableNextColumn();
      blob(tint(r));
      TextUnformatted(RACKET[r].name);
      tip(RACKET[r].what);
      TableNextColumn();
      float p = G.black[r];
      TextColored(p > 1.1f ? cBad : p < .85f ? cGood : cGold, "%.0f%%", p * 100);
      tip("Against the first day. Prices rise when police break up sellers and fall when everybody sells the same thing.");
      TableNextColumn();
      if (b >= 0)
        flagName(b, 20);
      else
        TextDisabled("small gangs");
      if (playing()) {
        TableNextColumn();
        TextDisabled("%s", r < 4 && G.nat[P].kind == STATE ? (G.crime[P].legal >> r & 1 ? "sold in shops" : "banned") : "banned");
      }
    }
    EndTable();
  }
}
static void underGuns() {
  int P = G.player;
  auto& n = me();
  static const int L[] = {RIFLE, SHELL, TRUCK, DRONE, ROCKET, OWDRONE, AA, AFV, GUN};
  static const int Q[] = {2000, 3000, 200, 100, 200, 40, 6, 12, 8};
  PushTextWrapPos();
  TextDisabled("%s", n.kind == STATE ? "No questions, no sanctions, no steel needed. Costs far more than building it yourself, and if word gets out, democracies will think less of you."
                                      : "No questions, no steel needed, and it arrives tonight. You pay for that.");
  PopTextWrapPos();
  Text("Cash %s", cash(n.money).c_str());
  SameLine(0, 20 * S);
  TextDisabled("Gun prices at %.0f%% of normal", G.black[K_GUNS] * 100);
  if (BeginTable("g", 4, ImGuiTableFlags_RowBg)) {
    TableSetupColumn("Goods", 0, 1.4f);
    TableSetupColumn("You have", 0, .8f);
    TableSetupColumn("One crate", 0, .8f);
    TableSetupColumn("##b", 0, 1.8f);
    TableHeadersRow();
    for (int i = 0; i < 9; i++) {
      int e = L[i];
      if (!eqOK(e)) continue;
      TableNextRow();
      TableNextColumn();
      PushID(i);
      TextUnformatted(eqName(e));
      TableNextColumn();
      TextUnformatted(num(n.stock[e]).c_str());
      TableNextColumn();
      TextUnformatted(num(Q[i]).c_str());
      TableNextColumn();
      for (int k : {1, 5}) {
        if (k > 1) SameLine();
        if (SmallButton((std::to_string(k) + "x  " + cash(gunCost(e) * Q[i] * k)).c_str())) res(buyGuns(P, e, Q[i] * k), "The truck is on its way");
      }
      PopID();
    }
    EndTable();
  }
}
static void underGroups() {
  int P = G.player;
  static char f[40] = "";
  SetNextItemWidth(-1);
  InputTextWithHint("##f", "Search groups and countries", f, 40);
  vector<std::pair<float, int>> l;
  for (int g = 0; g < (int)G.nat.size(); g++)
    if (crook(g)) l.push_back({crimeIncome(g), g});
  std::sort(l.rbegin(), l.rend());
  if (BeginTable("a", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, -2 * S})) {
    TableSetupColumn("Group", 0, 1.9f);
    TableSetupColumn("Where", 0, 1.2f);
    TableSetupColumn("Lives off", 0, 1.55f);
    TableSetupColumn("A day", 0, .7f);
    TableSetupColumn("##d", 0, 1.6f);
    TableSetupScrollFreeze(0, 1);
    TableHeadersRow();
    for (auto& [v, g] : l) {
      auto& c = G.crime[g];
      int h = policeOf(g);
      string where = h >= 0 ? G.nat[h].name : "";
      if (*f && !ImStristr(G.nat[g].name.c_str(), nullptr, f, nullptr) && !ImStristr(where.c_str(), nullptr, f, nullptr)) continue;
      TableNextRow();
      TableNextColumn();
      PushID(g);
      flagName(g, 22);
      tip(stateOf(g));
      TableNextColumn();
      TextDisabled("%s", where.c_str());
      TableNextColumn();
      int r = mainTrade(c);
      blob(tint(r));
      TextUnformatted(RACKET[r].name);
      TableNextColumn();
      Text("%s", cash(v).c_str());
      TableNextColumn();
      if (SmallButton("Show")) focus(W.node[c.home], 9);
      if (g != P) {
        SameLine();
        if (crook(P)) {
          if (SmallButton("Muscle in")) res(muscleIn(P, g), "Their corner is ours");
          tip("Costs $1B. Win and you take a piece of their best trade. Lose and you lose people.");
        } else if (SmallButton("Play as"))
          playAs(g), sel.clear(), view::refreshColours();
      }
      PopID();
    }
    EndTable();
  }
}
static void underWin() {
  if (!begin("Underworld", 640, 640)) return;
  if (BeginTabBar("t")) {
    auto tab = [&](const char* l, int i) {
      bool o = BeginTabItem(l, nullptr, underTab == i ? ImGuiTabItemFlags_SetSelected : 0);
      if (underTab == i) underTab = -1;
      return o;
    };
    if (playing() && G.nat[G.player].kind != STATE && tab("Your business", 0)) underBoss(), EndTabItem();
    if (playing() && G.nat[G.player].kind == STATE && tab("Police", 0)) underPolice(), EndTabItem();
    if (tab("Groups", 1)) underGroups(), EndTabItem();
    if (tab("Prices", 2)) underPrices(), EndTabItem();
    if (playing() && tab("Buy weapons", 3)) underGuns(), EndTabItem();
    if (TabItemButton(layer == L_CRIME ? "Hide on map" : "Show on map", ImGuiTabItemFlags_Trailing)) setLayer(layer == L_CRIME ? -1 : L_CRIME);
    EndTabBar();
  }
  End();
}
