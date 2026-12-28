// Sandbox tabs for politics and companies. Part of ui.cpp.
static bool ruleBox(const char* l, Box b, const char* h) {
  bool o = boxed(b), c = Checkbox(l, &o);
  if (c) G.box = o ? G.box | b : G.box & ~uint32_t(b);
  tip(h);
  return c;
}
static bool sld(const char* l, float* v, float a, float b, const char* f, const char* h = nullptr, bool curve = false) {
  SetNextItemWidth(200 * S);
  PushStyleColor(ImGuiCol_SliderGrab, {.50f, .62f, .74f, .45f});
  bool c = SliderFloat(l, v, a, b, f, ImGuiSliderFlags_AlwaysClamp | (curve ? ImGuiSliderFlags_Logarithmic : 0));
  PopStyleColor();
  if (h) tip(h);
  return c;
}
static bool sldD(const char* l, double* v, float a, float b, const char* f, const char* h = nullptr) {
  float x = (float)*v;
  if (!sld(l, &x, a, b, f, h, true)) return false;
  *v = x;
  return true;
}
static bool toolBtn(const char* l, Tool t, const char* h) {
  bool a = tool == t;
  if (a) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
  bool c = Button(l);
  if (c) tool = a ? T_NONE : t;
  if (a) PopStyleColor();
  tip(h);
  return c;
}
static void nameBox(const char* id, string& s, float w) {
  char b[42];
  snprintf(b, 42, "%s", s.c_str());
  SetNextItemWidth(w * S);
  if (InputText(id, b, 41) && b[0]) s = b;
}
static void afterGov() {
  view::refreshColours();
  layerDirty = true;
  sel.clear();
}
static void boxParties() {
  if (boxN < 0 || boxN >= (int)G.nat.size() || !G.nat[boxN].alive || G.nat[boxN].kind || G.realm[boxN].p.empty())
    boxP = inParty() ? G.role.id : 0, boxN = inParty() ? G.role.nat : playing() && !me().kind ? G.player : std::max(0, typeIdx("IRL"));
  head("The country");
  SetNextItemWidth(230 * S);
  if (natCombo("##bn", boxN)) boxP = 0, jump(W.node[G.nat[boxN].cap], clampv(900 / std::sqrt(G.nat[boxN].cells + 200), 2.f, 16.f));
  if (G.nat[boxN].kind || G.realm[boxN].p.empty()) {
    TextDisabled("They have fighters, not parties.");
    return;
  }
  int n = boxN;
  auto& r = G.realm[n];
  if (inParty() && G.role.nat != n) {
    SameLine();
    if (Button("My country")) boxN = G.role.nat, boxP = G.role.id;
  }
  boxP = clampv(boxP, 0, (int)r.p.size() - 1);
  bool ask = false;
  for (auto& a : G.asks) ask |= a.kind >= 20 && a.kind <= 24 && a.from == n;

  TextUnformatted(r.leader.c_str());
  SameLine();
  TextDisabled("%s, %s", r.title.c_str(), r.lead >= 0 ? r.p[r.lead].name.c_str() : "no party");
  sld("Fair elections", &r.fair, 0, 9, "%.0f", "9 is an honest count. Below 5 the government cheats. Below 3 the result is decided first.");
  sld("Pressure in the street", &r.street, 0, 100, "%.0f", "At 100 the government falls, or sends in the army.");
  bool votes = r.next >= 0;
  if (Checkbox("Holds elections", &votes)) r.next = votes ? G.day() + 180 : -1;
  if (r.next >= 0) {
    SameLine();
    int d = std::max(0, r.next - G.day());
    SetNextItemWidth(130 * S);
    if (SliderInt("days to go", &d, 1, 2000, "%d", ImGuiSliderFlags_AlwaysClamp)) r.next = G.day() + d;
    sld("Years between votes", &r.every, 1, 10, "%.0f");
  }
  BeginDisabled(ask);
  if (Button("Vote today")) voteNow(n), afterGov();
  tip("Everyone goes to the polls right now.");
  SameLine();
  if (Button("Army takes over")) newGov(n, -2, {}, 2), afterGov();
  SameLine();
  if (Button("Fill the squares")) r.street = 99.5f, G.nat[n].stab = std::min(G.nat[n].stab, 30.f), tell("Give it a few days", false);
  tip("The country boils over within days.");
  EndDisabled();
  if (ask) TextColored(cGold, "There is a question waiting for you.");

  head("Its parties");
  int was = (int)r.p.size();
  partyRows(n, boxP, true, 150 * S);
  if (boxP >= was) boxP = 0;
  auto& p = r.p[boxP];
  bool own = G.role.kind == 1 && G.role.nat == n && G.role.id == boxP;
  PushID(boxP);
  nameBox("##pn", p.name, 230);
  SameLine();
  if (ColorEdit3("##pc", p.col, ImGuiColorEditFlags_NoInputs)) layerDirty = true;
  SameLine();
  SetNextItemWidth(150 * S);
  if (BeginCombo("##pl", LEAN[p.lean].name)) {
    for (int i = 0; i < LEANN; i++)
      if (Selectable(LEAN[i].name, i == p.lean)) p.lean = (uint8_t)i, layerDirty = true;
    EndCombo();
  }
  float v = p.votes * 100, s = p.seats * 100;
  if (sld("Support", &v, .2f, 95, "%.1f%%", "How many would vote for them. The others share the rest.")) setShare(n, boxP, v / 100, false), layerDirty = true;
  if (sld("Seats", &s, 0, 98, "%.0f%%")) setShare(n, boxP, s / 100, true);
  sld("Money", &p.cash, 0, 20000, "%.0f million", nullptr, true);
  sld("Members", &p.men, .1f, 20000, "%.1f thousand", nullptr, true);
  sld("Armed followers", &p.arms, 0, 40, "%.1f thousand");
  if (TreeNode("Friends on the inside")) {
    for (int i = 0; i < HOLDN; i++) {
      float q = p.reach[i] * 100;
      if (sld(HOLDS[i], &q, 0, 100, "%.0f%%")) p.reach[i] = q / 100;
    }
    TreePop();
  }
  bool lead = r.lead == boxP;
  BeginDisabled(lead);
  if (Checkbox("Partner in government", &p.gov)) layerDirty = true;
  EndDisabled();
  SameLine();
  if (Checkbox("Banned", &p.banned)) p.heat = 0;
  BeginDisabled(ask || lead);
  if (Button("Put in power")) newGov(n, boxP, {}, 1), afterGov();
  tip("Takes over quietly, with nobody hurt and the same laws.");
  SameLine();
  if (Button("Give them a coup")) newGov(n, boxP, {}, 2), afterGov();
  tip("Seizes the country by force and tears up the rules.");
  SameLine();
  if (Button("Give them a revolution")) crowdWins(n, boxP), afterGov();
  tip("The crowds carry them in.");
  EndDisabled();
  if (Button(own ? "You are playing them" : "Play as them") && !own) {
    goParty(n, boxP);
    PopID();
    return;
  }
  SameLine();
  static int into = -1;
  if (Button("Join with")) OpenPopup("join");
  tip("Folds this party into another one.");
  bool gone = false;
  if (BeginPopup("join")) {
    for (int i = 0; i < (int)r.p.size() && !gone; i++)
      if (i != boxP && Selectable((r.p[i].name + "##" + std::to_string(i)).c_str())) into = i, gone = true;
    EndPopup();
  }
  if (gone) {
    res(mergeParty(n, boxP, into), "They are one party now");
    boxP = 0, layerDirty = true;
  } else {
    SameLine();
    if (Button("Delete")) res(dropParty(n, boxP), "Gone"), boxP = 0, layerDirty = true;
  }
  PopID();
  if (TreeNode("Add a new party")) {
    if (foundForm(n, false)) {
      int i = foundParty(n, newName, (uint8_t)newLean, (uint8_t)newSort, newCol);
      if (i >= 0)
        boxP = i, tell(string(newName) + " has been founded", false);
      else
        tell("There is no room for another party");
    }
    TreePop();
  }
}
static void boxPolitics() {
  if (inParty()) {
    head("You");
    auto& p = *myParty();
    if (Button("Influence")) G.role.cap = 120;
    SameLine();
    if (Button("Money")) p.cash += 200 * partyScale(G.role.nat);
    SameLine();
    if (Button("Supporters")) setShare(G.role.nat, G.role.id, std::min(.95f, p.votes + .1f), false), layerDirty = true;
    tip("Ten per cent of the country comes over to you.");
    SameLine();
    if (Button("Weapons")) p.arms = std::min(40.f, p.arms + 8);
    SameLine();
    if (Button("No more waiting")) std::fill(G.role.cd, G.role.cd + DEEDN, 0);
    if (G.player < 0) {
      toolBtn("Place offices", T_OFFICE, "Click towns to open an office there.");
      SameLine();
      if (Button("One in every big town")) {
        int k = 0;
        for (int t : townsOf(G.role.nat))
          if (W.town[t].pop > .1f && G.role.branch[t] < 5) G.role.branch[t]++, k++;
        tell(std::to_string(k) + " offices opened", false);
        layerDirty = true;
      }
      SameLine();
      if (Button("Win everyone over"))
        for (float& w : G.role.woo) w = 1;
    }
  }
  head("Rules");
  Checkbox("Everything is free for me", &G.freeAll);
  tip("No influence, money or waiting. It counts for parties, companies and countries.");
  SameLine(255 * S);
  ruleBox("Whatever I try works", BX_LUCK, "Coups, laws, votes of no confidence, deals and company projects never fail.");
  ruleBox("The police leave me alone", BX_SAFE, "No arrests, bans, raids or leaks.");
  SameLine(255 * S);
  ruleBox("Every vote is counted honestly", BX_FAIR, "In every country that holds one.");
  ruleBox("No elections anywhere", BX_NOVOTE, "Governments stay until something else removes them.");
  SameLine(255 * S);
  ruleBox("Crowds never topple anyone", BX_CALM, "The street stops one step short.");
  boxParties();
}
static void boxCompanies() {
  if (G.corps.empty()) TextDisabled("There are no companies in this year yet. You can add some below.");
  if (inCorp()) {
    head("You");
    auto& c = *myCorp();
    if (Button("Cash")) c.cash += 50;
    tip("50 billion.");
    SameLine();
    if (Button("Quality")) c.quality = 100;
    SameLine();
    if (Button("Fame")) c.brand = 100;
    SameLine();
    if (Button("Soldiers")) c.men += 20;
    SameLine();
    if (Button("No debt")) c.debt = 0;
    SameLine();
    if (Button("Finish the project") && c.idea >= 0) c.ideaLeft = 1, tell("Ready tomorrow", false);
    if (Button("Every government listens"))
      for (int n = 0; n < (int)G.nat.size(); n++)
        if (G.nat[n].alive) c.pull[n] = 1;
  }
  head("Rules");
  Checkbox("Everything is free for me", &G.freeAll);
  SameLine(255 * S);
  ruleBox("Whatever I try works", BX_LUCK, "Projects and takeovers never fail.");
  Checkbox("Projects finish overnight", &G.instant);
  tip("Also builds and trains instantly when you run a country.");
  SameLine(255 * S);
  ruleBox("My company can't be ruined", BX_SOLID, "No bankruptcy, fines, seized sites or buyouts.");
  ruleBox("No surprises", BX_NOASK, "No strikes, scandals or other questions.");
  SameLine(255 * S);
  ruleBox("Rivals stand still", BX_RIVALS, "Other companies stop growing and changing.");
  sld("How much the world buys", &G.boom, .2f, 5, "%.1f x", "For every trade.");

  head("The market");
  static int f = -1;
  SetNextItemWidth(200 * S);
  if (BeginCombo("Trade", f < 0 ? "All of them" : FIELD[f].name)) {
    if (Selectable("All of them", f < 0)) f = -1;
    for (int i = 0; i < FIELDN; i++)
      if (Selectable(FIELD[i].name, f == i)) f = i;
    EndCombo();
  }
  auto shock = [&](float k) {
    for (int i = 0; i < FIELDN; i++)
      if (f < 0 || f == i)
        for (int g : FIELD[i].good) G.world[g] = clampv(G.world[g] * k, .3f, 4.f);
  };
  if (Button("Boom")) shock(1.6f), tell("Prices are through the roof", false);
  tip("Prices jump. They drift back over the months.");
  SameLine();
  if (Button("Crash")) shock(.6f), tell("Prices have collapsed", false);

  head("Companies");
  vector<int> l;
  for (int i = 0; i < (int)G.corps.size(); i++)
    if (G.corps[i].alive && (f < 0 || G.corps[i].field == f)) l.push_back(i);
  std::sort(l.begin(), l.end(), [](int a, int b) { return G.corps[a].value > G.corps[b].value; });
  static int wasMe = -1;
  if (int m = inCorp() ? G.role.id : -1; m != wasMe) wasMe = m, boxC = m >= 0 ? m : boxC;
  if (l.size() && !std::count(l.begin(), l.end(), boxC)) boxC = inCorp() && std::count(l.begin(), l.end(), G.role.id) ? G.role.id : l[0];
  if (l.size() && BeginTable("cl", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, 150 * S})) {
    TableSetupColumn("Company", 0, 1.7f);
    TableSetupColumn("From", 0, 1.3f);
    TableSetupColumn("Trade", 0, 1.3f);
    TableSetupColumn("Worth", 0, .7f);
    TableSetupScrollFreeze(0, 1);
    TableHeadersRow();
    for (int i : l) {
      auto& o = G.corps[i];
      TableNextRow();
      TableNextColumn();
      PushID(i);
      auto q = GetCursorPos();
      if (Selectable("##s", boxC == i, ImGuiSelectableFlags_SpanAllColumns)) boxC = i;
      SetCursorPos(q);
      blob({o.col[0], o.col[1], o.col[2], 1});
      if (o.mine)
        TextColored(cGold, "%s", o.name.c_str());
      else
        TextUnformatted(o.name.c_str());
      TableNextColumn();
      flagName(o.nat, 20);
      TableNextColumn();
      TextDisabled("%s", FIELD[o.field].name);
      TableNextColumn();
      Text("%s", cash(o.value).c_str());
      PopID();
    }
    EndTable();
  }
  if (l.size()) {
    auto& c = G.corps[boxC];
    PushID(boxC);
    nameBox("##cn", c.name, 230);
    SameLine();
    ColorEdit3("##cc", c.col, ImGuiColorEditFlags_NoInputs);
    SameLine();
    SetNextItemWidth(150 * S);
    if (BeginCombo("##cf", FIELD[c.field].name)) {
      for (int i = 0; i < FIELDN; i++)
        if (Selectable(FIELD[i].name, i == c.field) && i != c.field) {
          if (c.deal.size())
            tell("It has contracts to finish first");
          else
            c.field = (uint8_t)i, c.idea = -1, f = f < 0 ? f : i;
        }
      EndCombo();
    }
    bool ch = sldD("Cash", &c.cash, 0, 5000, "%.1f billion");
    ch |= sldD("Debt", &c.debt, 0, 5000, "%.1f billion");
    ch |= sld("Quality", &c.quality, 1, 100, "%.0f");
    ch |= sld("Fame", &c.brand, 0, 100, "%.0f");
    ch |= sld("Soldiers free", &c.men, 0, 200, "%.0f brigades", "Counts for private armies.");
    if (c.mine) {
      float st = c.stake * 100;
      if (sld("Your share", &st, 5, 100, "%.0f%%")) c.stake = st / 100;
    }
    if (ch) boxWorth(boxC);
    toolBtn("Place sites", T_SITE, "Click towns to build there. Click again to make it bigger.");
    SameLine();
    toolBtn("Remove sites", T_UNSITE, "Click towns to take a site away.");
    SameLine();
    SetNextItemWidth(110 * S);
    SliderFloat("Size", &siteStep, 1, 50, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    int t = selTown >= 0 && selTown < W.NT ? selTown : -1;
    if (Button(t < 0 ? "Click a town to move its home" : ("Move its home to " + W.town[t].name).c_str()) && t >= 0) c.hq = t, c.nat = hold(t);
    static int gov = -1;
    if (gov < 0 || gov >= (int)G.nat.size() || !G.nat[gov].alive) gov = c.nat;
    SetNextItemWidth(200 * S);
    natCombo("##cg", gov);
    SameLine();
    float pl = c.pull.count(gov) ? c.pull[gov] * 100 : 0;
    SetNextItemWidth(130 * S);
    if (SliderFloat("listens", &pl, 0, 100, "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) c.pull[gov] = pl / 100;
    if (c.field == F_SOLDIERS) {
      static int q = 5;
      SetNextItemWidth(200 * S);
      SliderInt("##q", &q, 1, 40, "%d brigades", ImGuiSliderFlags_AlwaysClamp);
      SameLine();
      if (Button(("Send to " + G.nat[gov].name).c_str())) res(boxHire(boxC, gov, q, 365), "On their way");
      tip("They fight under that country's flag for a year.");
    }
    if (c.field == F_ARMS) {
      static int e = TANK;
      static float q = 100;
      SetNextItemWidth(120 * S);
      if (BeginCombo("##e", eqName(e))) {
        for (int i = 0; i < EQN; i++)
          if (i != NUKE && i != SHIP && Selectable(eqName(i), i == e)) e = i;
        EndCombo();
      }
      SameLine();
      SetNextItemWidth(110 * S);
      SliderFloat("##eq", &q, 1, 100000, "%.0f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
      SameLine();
      if (Button(("Order for " + G.nat[gov].name).c_str())) res(boxOrder(boxC, gov, e, q), "The order is in the books");
      tip("They pay as it's delivered, within a year.");
    }
    if (Button(c.mine ? "This is you" : "Play as them") && !c.mine) {
      beCorp(boxC);
      afterGov();
      started();
      jump(W.node[c.hq], 6);
      open("Company");
    }
    SameLine();
    if (Button("Buy up")) OpenPopup("buy");
    tip("It swallows another company, for free.");
    int b = -1;
    if (BeginPopup("buy")) {
      for (int i : l)
        if (i != boxC && !G.corps[i].mine && Selectable((G.corps[i].name + "##" + std::to_string(i)).c_str())) b = i;
      EndPopup();
    }
    if (b >= 0) res(boxMerge(boxC, b), "Theirs now"), boxWorth(boxC);
    SameLine();
    if (Button("Take over the country") && c.nat >= 0) OpenPopup("rule");
    if (BeginPopup("rule")) {
      Text("%s runs %s from now on?", c.name.c_str(), G.nat[gov].name.c_str());
      if (Button("Yes")) {
        string e;
        if (G.nat[gov].kind || G.realm[gov].p.empty())
          e = "There is no government there to replace";
        else if (c.mine) {
          bool fr = G.freeAll;
          uint32_t bx = G.box;
          G.freeAll = true, G.box |= BX_LUCK;
          e = corpCoup(gov);
          G.freeAll = fr, G.box = bx;
        } else {
          newGov(gov, -2, {}, 2);
          auto& r = G.realm[gov];
          if (r.lead >= 0) r.p[r.lead].name = c.name + " council", r.title = "Chairman";
          c.pull[gov] = 1;
        }
        res(e, "The board now meets in the palace");
        afterGov();
        CloseCurrentPopup();
      }
      EndPopup();
    }
    SameLine();
    if (Button("Close it down")) res(boxClose(boxC), "Gone");
    PopID();
  }
  if (TreeNode("Add a new company")) {
    static char nm[42] = "New Company";
    static float col[3] = {.55f, .75f, .4f};
    static int nf = 0;
    static float money = 20;
    SetNextItemWidth(230 * S);
    InputText("##nn", nm, 41);
    SameLine();
    ColorEdit3("##nc", col, ImGuiColorEditFlags_NoInputs);
    SetNextItemWidth(230 * S);
    if (BeginCombo("##nf", FIELD[nf].name)) {
      for (int i = 0; i < FIELDN; i++)
        if (Selectable(FIELD[i].name, i == nf)) nf = i;
      EndCombo();
    }
    sld("Starts with", &money, 1, 1000, "%.0f billion", nullptr, true);
    int t = selTown >= 0 && selTown < W.NT ? selTown : -1;
    BeginDisabled(t < 0);
    if (Button(t < 0 ? "Click a town for its home" : ("Open it in " + W.town[t].name).c_str())) {
      int i = foundCorp(nm, (uint8_t)nf, t, col, money);
      if (i < 0)
        tell("There is no room for another company");
      else {
        G.corps[i].mine = false, G.corps[i].stake = 0;
        boxC = i, f = f < 0 ? f : nf;
        tell(string(nm) + " is open for business", false);
      }
    }
    EndDisabled();
    TextDisabled("The computer runs it until you play as them.");
    TreePop();
  }
}
