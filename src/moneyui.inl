// The Economy window. Part of ui.cpp.
static int goodSel = CARS;
static ImVec4 metCol(float m) { return m > .97f ? cGood : m > .85f ? cGold : cBad; }
static bool slide(const char* l, float* v, float lo, float hi, const char* f, const char* t, float k = 100, float w = 210) {
  float x = *v * k;
  SetNextItemWidth(w * S);
  bool c = SliderFloat(l, &x, lo, hi, f, ImGuiSliderFlags_AlwaysClamp);
  if (c) *v = x / k;
  tip(t);
  return c;
}
static void fact(const char* k, const string& v, ImVec4 c, const char* t = nullptr) {
  TableNextColumn();
  TextDisabled("%s", k);
  if (t) tip(t);
  PushFont(fHead, 20 * S);
  TextColored(c, "%s", v.c_str());
  PopFont();
}
static string fmt(const char* f, double v) {
  char b[64];
  snprintf(b, 64, f, v);
  return b;
}
static void moneyRow(const char* k, float v, const char* t = nullptr) {
  TableNextRow();
  TableNextColumn();
  TextUnformatted(k);
  if (t) tip(t);
  TableNextColumn();
  TextColored(v >= 0 ? cGood : cBad, "%s%s", v >= 0 ? "+" : "", cash(v).c_str());
}
static void ecoOverview(Nation& n, Eco& e) {
  float ds = debtShare(G.player);
  if (BeginTable("f", 4)) {
    TableNextRow();
    fact("Economy a year", cash(n.gdp), cBlue, "Everything the country makes in a year.");
    fact("Compared with the start", fmt("%+.1f%%", (e.idx - 1) * 100), e.idx >= .98f ? cGood : cBad, "How much each part of the country makes now against the first day.");
    fact("Out of work", fmt("%.1f%%", e.jobless * 100), e.jobless < .07f ? cGood : e.jobless < .12f ? cGold : cBad);
    fact("Prices rising", fmt("%.1f%%", n.infl), n.infl < 4 && n.infl > -1 ? cGood : n.infl < 12 ? cGold : cBad, "A year. Around 2% is healthy.");
    TableNextRow();
    fact("Credit rating", rating(G.player), ds < 1 && e.conf > 55 ? cGood : e.conf > 40 ? cGold : cBad, "What lenders think of you. It sets what borrowing costs.");
    fact("Trust in the economy", fmt("%.0f of 100", e.conf), heat(e.conf / 100), "Businesses invest when it's high and hide their money when it's low.");
    fact("Share prices", fmt("%.0f", e.shares * 1000), e.shares >= .98f ? cGood : cBad, "The stock exchange started at 1000.");
    fact("Currency", fmt("%.2f", n.fx), n.fx > .95f ? cGood : n.fx > .7f ? cGold : cBad, "Against its value on the first day.");
    TableNextRow();
    fact("Sold abroad a day", cash(e.exports), cBlue);
    fact("Bought abroad a day", cash(e.imports), cBlue);
    fact("Banks", e.crisis > G.day() ? "In crisis" : e.bank < 6 ? "Shaky" : "Sound", e.crisis > G.day() ? cBad : e.bank < 6 ? cGold : cGood);
    fact("Wages", fmt("%.2f", e.wage), e.wage >= .98f ? cGood : cBad, "After prices, against the first day.");
    EndTable();
  }
  head("What needs your attention");
  int k = 0;
  auto say_ = [&](ImVec4 c, const string& t, int tab) {
    if (k++ > 6) return;
    PushID(k);
    TextColored(c, "%s", c.x == cBad.x ? "!" : "-");
    SameLine();
    PushTextWrapPos(GetContentRegionAvail().x - 60 * S);
    TextUnformatted(t.c_str());
    PopTextWrapPos();
    SameLine(GetWindowWidth() - 74 * S);
    if (SmallButton("Look")) ecoTab = tab;
    PopID();
  };
  if (e.strikeTill > G.day()) say_(cBad, string("Workers are on strike: ") + GOOD[e.strike].name + ". About " + std::to_string(e.strikeTill - G.day()) + " more days", 7);
  if (e.shut > G.day()) say_(cBad, "Nobody will lend to us for " + std::to_string(e.shut - G.day()) + " days", 6);
  vector<std::pair<float, int>> low;
  for (int g = 0; g < GOODN; g++)
    if (e.met[g] < .95f && e.need[g] > ecoDay(G.player) * .0005f) low.push_back({e.met[g], g});
  std::sort(low.begin(), low.end());
  for (size_t i = 0; i < low.size() && i < 3; i++) {
    int g = low[i].second;
    string who;
    for (int h = 0; h < GOODN; h++)
      for (auto& q : madeFrom(h))
        if (q.g == g && e.out[h] > 0 && q.k > .04f && who.size() < 50) who += (who.empty() ? "" : ", ") + string(GOOD[h].name);
    say_(low[i].first < .8f ? cBad : cGold, "Not enough " + string(GOOD[g].name) + ". Buyers get " + fmt("%.0f%%", low[i].first * 100) + (who.size() ? ". It also holds up: " + who : ""), 3);
  }
  if (n.lastNet < 0) say_(cGold, "The budget loses " + cash(-n.lastNet) + " a day", 1);
  if (n.infl > 8) say_(n.infl > 20 ? cBad : cGold, "Prices are rising fast", 5);
  if (e.jobless > .11f) say_(cGold, "Too many people are out of work", 7);
  if (e.bank < 6) say_(cBad, "The banks are running out of money of their own", 5);
  if (e.access < .8f) say_(cGold, "War, sanctions or a blockade keep us out of " + fmt("%.0f%%", (1 - e.access) * 100) + " of world trade", 8);
  if (G.soot > .05f) say_(cBad, "Smoke in the sky is cutting harvests by " + fmt("%.0f%%", std::min(.88f, G.soot * 1.15f) * 100), 3);
  if (!k) TextColored(cGood, "Nothing. Things are going well.");
  if (n.hist.gdp.size() > 3) graph("Size of the economy", {n.hist.gdp.begin() + 2, n.hist.gdp.end()}, 90);
}
static void ecoBudget(Nation& n, Eco& e) {
  Text("Balance");
  SameLine();
  TextColored(n.lastNet >= 0 ? cGood : cBad, "%s a day", cash(n.lastNet).c_str());
  SameLine(0, 24 * S);
  TextDisabled("Treasury");
  SameLine();
  Text("%s", cash(n.money).c_str());
  Columns(2, "bc", false);
  head("Money in, each day");
  float day = ecoDay(G.player);
  float vat = .2f * day * ((e.vat[0] / .05f) * .12f + (e.vat[1] / .2f) * .68f + (e.vat[2] / .25f) * .2f) * .9f;
  float base = .2f * day * .1f;
  if (BeginTable("in", 2)) {
    moneyRow("Income tax", n.parts[0]);
    moneyRow("Company tax", n.parts[1]);
    moneyRow("Sales tax", vat + base);
    moneyRow("Tariffs and trade", n.parts[2] - .2f * day - n.parts[6]);
    moneyRow("State companies", e.stateGain);
    if (std::fabs(n.parts[7]) > .0005f) moneyRow(n.kind == STATE ? "Drug taxes, less policing" : "The underworld and backers", n.parts[7]);
    EndTable();
  }
  NextColumn();
  head("Money out, each day");
  if (BeginTable("out", 2)) {
    moneyRow("Public services", -n.parts[3]);
    moneyRow("Pensions and benefits", -e.doleCost, "On top of what a normal year costs, so it can go below zero when you cut them.");
    moneyRow("Army upkeep", -n.upkeep);
    moneyRow("Arms factories", -n.parts[4]);
    moneyRow("Interest on debt", -n.parts[5]);
    moneyRow("Subsidies", -e.subCost);
    EndTable();
  }
  Columns(1);
  head("Public spending");
  static const char* sn[] = {"Welfare", "Health", "Schools", "Roads and power", "Armed forces"};
  static const char* st[] = {"Keeps workers calm.", "Steady support from everyone.", "Speeds up research and pleases the middle class.",
                             "Grows the economy and helps farmers.", "Pay and upkeep. The officers notice."};
  for (int i = 0; i < 5; i++) slide(sn[i], &n.spend[i], 0, 100, "%.0f%%", st[i], 100, 260);
  head("Rainy day money");
  static const char* an[] = {"Foreign shares", "Gold", "Bitcoin"};
  static float amt = 20;
  SetNextItemWidth(120 * S);
  InputFloat("Billions to move", &amt, 0, 0, "%.1f");
  amt = std::max(.1f, amt);
  if (BeginTable("fund", 5, ImGuiTableFlags_RowBg)) {
    for (int i = 0; i < 3; i++) {
      if (i == 2 && year() < 2009) continue;
      PushID(i);
      TableNextRow();
      TableNextColumn();
      TextUnformatted(an[i]);
      TableNextColumn();
      Text("%s", cash(e.fund[i] * G.asset[i]).c_str());
      TableNextColumn();
      TextColored(G.asset[i] >= 1 ? cGood : cBad, "price %.2f", G.asset[i]);
      TableNextColumn();
      if (SmallButton("Buy")) res(tradeAsset(G.player, i, amt), "Bought");
      TableNextColumn();
      if (SmallButton("Sell")) res(tradeAsset(G.player, i, -std::min<double>(amt, e.fund[i] * G.asset[i])), "Sold");
      PopID();
    }
    EndTable();
  }
}
static void ecoTaxes(Nation& n, Eco& e) {
  head("Income tax");
  TextDisabled("Each rate is only paid on the part of the wage inside its band.");
  static const char* bn[] = {"Low wages", "Average wages", "High wages", "Top earners"};
  for (int i = 0; i < 4; i++) slide(bn[i], &e.band[i], 0, 90, "%.0f%%", i == 0 ? "On the first slice everyone earns above the free amount." : i == 3 ? "Only on what is earned above about three times the average wage." : "On the next slice up.");
  slide("Tax free amount", &e.allowance, 0, 80, "%.0f%% of an average wage", "Nobody pays income tax on this part.");
  int ix = e.index;
  SetNextItemWidth(210 * S);
  if (Combo("Bands move with", &ix, "Prices\0Wages\0Nothing, they are frozen\0")) e.index = (uint8_t)ix;
  tip("If bands are frozen, rising wages push people into higher ones. The state earns more every year without ever announcing a tax rise.");
  Text("On average people pay");
  SameLine();
  TextColored(cGold, "%.1f%%", bandRate(e, e.drift) * 100);
  if (e.drift > .02f) {
    SameLine();
    TextDisabled("(%.0f%% creep)", e.drift * 100);
  }
  static float test = 1;
  SetNextItemWidth(210 * S);
  SliderFloat("Test a household", &test, .2f, 8, "%.1f times average pay");
  {
    float left = std::max(0.f, test - e.allowance), a = std::min(left, .6f), b = clampv(left - .6f, 0.f, .7f), c = clampv(left - 1.3f, 0.f, 1.3f), d = std::max(0.f, left - 2.6f),
          t = a * e.band[0] + b * e.band[1] + c * e.band[2] + d * e.band[3];
    TextDisabled("They pay %.0f%% and keep %.2f of an average wage.", t / test * 100, test - t);
  }
  head("Sales tax");
  slide("Food and medicine", &e.vat[0], 0, 40, "%.0f%%", "Poor families feel this one first.");
  slide("Most things", &e.vat[1], 0, 50, "%.0f%%", "The biggest earner. Prices jump when it goes up.");
  slide("Cars, travel and gadgets", &e.vat[2], 0, 80, "%.0f%%", "Annoys people who can afford to be annoyed.");
  head("Business");
  slide("Company tax", &n.tax[1], 0, 60, "%.0f%%", "Too high and companies stop investing.");
  slide("Profits on shares and property", &e.capGain, 0, 70, "%.0f%%", "Paid by the rich. They complain loudly.");
  slide("Windfall tax", &e.windfall, 0, 90, "%.0f%%", "Extra tax on companies whose goods are suddenly worth a fortune on the world market. They invest less afterwards.");
  head("Tariffs");
  slide("On everything", &n.tax[2], 0, 60, "%.0f%%", "Paid on goods coming in. Protects factories at home and makes everything dearer.");
  TextDisabled("Tariffs on single goods are under Goods.");
}
static void chain(int g, Eco& e) {  // ingredients on the left, buyers on the right
  auto o = GetCursorScreenPos();
  auto* d = GetWindowDrawList();
  float w = GetContentRegionAvail().x, bw = 158 * S, bh = 26 * S;
  vector<int> L, R;
  for (auto& q : madeFrom(g))
    if (year() >= GOOD[q.g].from) L.push_back(q.g);
  if (g == POWER) L = {COAL, GAS, FUEL};
  for (int h = 0; h < GOODN; h++) {
    if (year() < GOOD[h].from) continue;
    for (auto& q : madeFrom(h))
      if (q.g == g) R.push_back(h);
    if (h == POWER && (g == COAL || g == GAS || g == FUEL)) R.push_back(h);
  }
  if (R.size() > 8) R.resize(8);
  float H = std::max({(size_t)2, L.size(), (R.size() + 1) / (R.size() > 5 ? 2 : 1)}) * (bh + 5 * S) + 4 * S;
  auto box = [&](int q, float x, float y, float ww, bool main) {
    ImVec2 a = {o.x + x, o.y + y};
    SetCursorScreenPos(a);
    PushID(q * 3 + (x > w / 2) + 500);
    if (InvisibleButton("##b", {ww, bh}) && !main) goodSel = q;
    bool hv = IsItemHovered() && !main;
    if (hv) SetMouseCursor(ImGuiMouseCursor_Hand);
    PopID();
    d->AddRectFilled(a, {a.x + ww, a.y + bh}, main ? IM_COL32(44, 66, 86, 255) : hv ? IM_COL32(48, 58, 70, 255) : IM_COL32(29, 35, 43, 255), 3 * S);
    d->AddRectFilled(a, {a.x + 4 * S, a.y + bh}, ColorConvertFloat4ToU32(metCol(e.met[q])));
    d->PushClipRect(a, {a.x + ww - 34 * S, a.y + bh}, true);
    d->AddText(fBody, 14.5f * S, {a.x + 9 * S, a.y + 5 * S}, IM_COL32(222, 226, 231, 255), GOOD[q].name);
    d->PopClipRect();
    string m = fmt("%.0f%%", e.met[q] * 100);
    d->AddText(fBody, 13.5f * S, {a.x + ww - 33 * S, a.y + 6 * S}, ColorConvertFloat4ToU32(metCol(e.met[q])), m.c_str());
    return ImVec2(a.x, a.y + bh / 2);
  };
  float cx = (w - bw) / 2, cy = (H - bh) / 2;
  ImVec2 c = {o.x + cx, o.y + cy + bh / 2};
  auto line = [&](ImVec2 a, ImVec2 b, float m) { d->AddBezierCubic(a, {a.x + 26 * S, a.y}, {b.x - 26 * S, b.y}, b, ColorConvertFloat4ToU32({metCol(m).x, metCol(m).y, metCol(m).z, .6f}), 2 * S); };
  for (size_t i = 0; i < L.size(); i++) {
    float y = H / 2 - L.size() * (bh + 5 * S) / 2 + i * (bh + 5 * S);
    line({o.x + bw, o.y + y + bh / 2}, c, e.met[L[i]]);
    box(L[i], 0, y, bw, false);
  }
  bool two = R.size() > 5;
  int rows = two ? int(R.size() + 1) / 2 : (int)R.size();
  float rw = two ? (w - cx - bw - 34 * S) / 2 - 4 * S : bw;
  for (size_t i = 0; i < R.size(); i++) {
    int col = two ? int(i) / rows : 0, row = two ? int(i) % rows : (int)i;
    float y = H / 2 - rows * (bh + 5 * S) / 2 + row * (bh + 5 * S), x = two ? cx + bw + 34 * S + col * (rw + 6 * S) : w - bw;
    if (!col) line({c.x + bw, c.y}, {o.x + x, o.y + y + bh / 2}, e.met[g]);
    box(R[i], x, y, rw, false);
  }
  box(g, cx, cy, bw, true);
  SetCursorScreenPos({o.x, o.y + H + 2 * S});
  Dummy({1, 1});
}
static void ecoGoods(Nation& n, Eco& e) {
  static int sort = 0, grp = 0;
  SetNextItemWidth(170 * S);
  Combo("##grp", &grp, "All goods\0From the land\0Materials\0Things people buy\0Heavy goods\0Services\0");
  SameLine();
  SetNextItemWidth(190 * S);
  Combo("##sort", &sort, "In order\0Scarcest first\0Dearest first\0Biggest exports first\0Biggest imports first\0");
  vector<int> l;
  for (int g = 0; g < GOODN; g++)
    if (year() >= GOOD[g].from && (!grp || GOOD[g].group == grp - 1)) l.push_back(g);
  float lv = std::max(.05f, e.level);
  if (sort) std::stable_sort(l.begin(), l.end(), [&](int a, int b) {
      return sort == 1 ? e.met[a] < e.met[b] : sort == 2 ? e.price[a] > e.price[b] : sort == 3 ? e.exp[a] * G.world[a] > e.exp[b] * G.world[b] : e.imp[a] * G.world[a] > e.imp[b] * G.world[b];
    });
  if (BeginTable("g", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV, {0, 215 * S})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Good", ImGuiTableColumnFlags_WidthStretch, 2.f);
    for (auto* h : {"Made", "Needed", "Buyers get", "Bought in", "Sold abroad", "Price"}) TableSetupColumn(h, ImGuiTableColumnFlags_WidthStretch, 1.f);
    TableHeadersRow();
    for (int g : l) {
      TableNextRow();
      TableNextColumn();
      if (Selectable(GOOD[g].name, goodSel == g, ImGuiSelectableFlags_SpanAllColumns)) goodSel = g;
      TableNextColumn();
      TextUnformatted(cash(e.out[g]).c_str());
      TableNextColumn();
      TextUnformatted(cash(e.need[g]).c_str());
      TableNextColumn();
      TextColored(metCol(e.met[g]), "%.0f%%", e.met[g] * 100);
      TableNextColumn();
      if (e.imp[g] > .0001f)
        TextUnformatted(cash(e.imp[g]).c_str());
      else
        TextDisabled("-");
      TableNextColumn();
      if (e.exp[g] > .0001f)
        TextUnformatted(cash(e.exp[g]).c_str());
      else
        TextDisabled("-");
      TableNextColumn();
      float p = e.price[g] / lv;
      TextColored(p < 1.12f ? cGood : p < 1.5f ? cGold : cBad, "%.2f", p);
    }
    EndTable();
  }
  int g = goodSel;
  if (year() < GOOD[g].from) g = goodSel = CROPS;
  head(GOOD[g].name);
  TextDisabled("%s", GOOD[g].what);
  SameLine(0, 16 * S);
  TextDisabled(GOOD[g].trade ? "" : "Can't be bought abroad.");
  chain(g, e);
  if (BeginTable("gx", 2)) {
    TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.15f);
    TableNextRow();
    TableNextColumn();
    if (GOOD[g].trade) {
      slide("Extra tariff", &e.tar[g], 0, 200, "%.0f%%", "On top of the general tariff. Home factories get busier, buyers pay more.", 100, 150);
      Text("World price");
      SameLine();
      TextColored(G.world[g] < 1.12f ? cGood : G.world[g] < 1.6f ? cGold : cBad, "%.2f", G.world[g]);
      SameLine();
      TextDisabled("  %s offered, %s wanted", cash(G.offered[g]).c_str(), cash(G.wanted[g]).c_str());
    }
    slide("Subsidy", &e.sub[g], 0, 60, "%.0f%% of costs", "The state pays part of the bill. Cheaper for buyers, and companies grow faster.", 100, 150);
    if (GOOD[g].group < 4 && g != POWER) slide("Keep in store", &e.keep[g], 0, 180, "%.0f days", "A reserve for bad times. Filling it pushes prices up for a while.", 1, 150);
    if (g == CRUDE) slide("Pump", &e.quota, 30, 115, "%.0f%% of normal", "Big producers can push the world price up by pumping less, or start a price war by pumping more.", 100, 150);
    if (Button(("Build capacity (" + cash(investCost(G.player, g)) + ", " + std::to_string(investDays(g)) + " days)").c_str())) res(invest(G.player, g), "Work has begun");
    tip("Adds about an eighth of what the country needs.");
    TableNextColumn();
    if (priceLog[g].size() > 2) {
      graph("Price here", priceLog[g], 46);
      if (GOOD[g].trade) graph("World price", worldLog[g], 46);
    } else
      TextDisabled("Prices are drawn here after a few days.");
    EndTable();
  }
}
static void ecoIndustry(Nation& n, Eco& e) {
  TextDisabled("Who owns what. State companies pay the treasury but waste more. Workers' companies keep people happy and grow slowly.");
  if (BeginTable("i", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV, {0, 330 * S})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Industry", 0, 1.7f);
    TableSetupColumn("Makes a day");
    TableSetupColumn("Busy");
    TableSetupColumn("Since the start");
    TableSetupColumn("Share of it is");
    TableSetupColumn("Owner", 0, 1.5f);
    TableHeadersRow();
    for (int g = 0; g < GOODN; g++) {
      if (year() < GOOD[g].from) continue;
      PushID(g);
      TableNextRow();
      TableNextColumn();
      TextUnformatted(GOOD[g].name);
      TableNextColumn();
      TextUnformatted(cash(e.out[g]).c_str());
      TableNextColumn();
      float u = e.cap[g] > 1e-6f ? std::min(1.f, e.out[g] / e.cap[g]) : 0;
      TextColored(u > .8f ? cGood : u > .6f ? cGold : cBad, "%.0f%%", u * 100);
      TableNextColumn();
      TextColored(e.mul[g] >= .99f ? cGood : cBad, "%+.0f%%", (e.mul[g] - 1) * 100);
      TableNextColumn();
      TextDisabled("%.1f%%", e.out[g] / ecoDay(G.player) * 100);
      TableNextColumn();
      int o = e.own[g];
      SetNextItemWidth(-1);
      if (BeginCombo("##o", o == 0 ? "Private" : o == 1 ? "The state" : "Its workers")) {
        static const char* on[] = {"Private", "The state", "Its workers"};
        for (int k = 0; k < 3; k++) {
          float c = ownerCost(G.player, g, k);
          string t = string(on[k]) + (k == o ? "" : c > 0 ? "  costs " + cash(c) : c < 0 ? "  brings in " + cash(-c) : "");
          if (Selectable(t.c_str(), k == o)) res(setOwner(G.player, g, k), "Done");
        }
        EndCombo();
      }
      PopID();
    }
    EndTable();
  }
  head("Being built");
  bool any = false;
  for (auto& j : G.jobs)
    if (j.nat == G.player) {
      any = true;
      PushID(&j);
      Text("%s", j.kind ? (string(PLANTNAME[j.what]) + " power station").c_str() : GOOD[j.what].name);
      SameLine(230 * S);
      char b[32];
      snprintf(b, 32, "%d days", j.left);
      bar(1 - float(j.left) / std::max(1, j.all), {.24f, .42f, .54f, 1}, b);
      PopID();
    }
  if (!any) TextDisabled("Nothing. Start a project from Goods or Energy.");
}
static void ecoEnergy(Nation& n, Eco& e) {
  if (year() < GOOD[POWER].from) {
    TextDisabled("There is no electricity yet.");
    return;
  }
  Text("Buyers get");
  SameLine();
  TextColored(metCol(e.met[POWER]), "%.0f%%", e.met[POWER] * 100);
  SameLine();
  TextDisabled("of the electricity they need. Price %.2f", e.price[POWER] / std::max(.05f, e.level));
  static const ImU32 pc[] = {IM_COL32(92, 88, 84, 255), IM_COL32(212, 140, 72, 255), IM_COL32(146, 84, 62, 255), IM_COL32(150, 206, 92, 255), IM_COL32(72, 136, 206, 255), IM_COL32(150, 212, 214, 255), IM_COL32(240, 206, 90, 255)};
  static const char* pw[] = {"Cheap to run and dirty. Needs coal every day.", "Quick to build. If the gas stops, so does the power.", "Burns fuel that cars also want.",
                             "Slow and dear to build, then runs for decades on almost nothing.", "No fuel at all. Takes years.", "No fuel. Quick.", "No fuel, and the first thing to go when smoke covers the sun."};
  float base = 0, v[PLANTN], tot = 0;
  for (int i = 0; i < PLANTN; i++) base += e.plant[i];
  float old = std::max(0.f, e.cap[POWER] - base);
  for (int i = 0; i < PLANTN; i++) tot += v[i] = old * e.mix[i] + e.plant[i];
  auto o = GetCursorScreenPos();
  float w = GetContentRegionAvail().x, x = o.x;
  for (int i = 0; i < PLANTN; i++) {
    float k = v[i] / std::max(1e-6f, tot) * w;
    GetWindowDrawList()->AddRectFilled({x, o.y}, {x + k, o.y + 22 * S}, pc[i]);
    x += k;
  }
  Dummy({w, 26 * S});
  if (BeginTable("p", 5, ImGuiTableFlags_RowBg)) {
    TableSetupColumn("Source", 0, 1.2f);
    TableSetupColumn("Share");
    TableSetupColumn("Fuel");
    TableSetupColumn("One more station", 0, 1.6f);
    TableSetupColumn("", 0, .8f);
    TableHeadersRow();
    int fu[3] = {COAL, GAS, FUEL};
    for (int i = 0; i < PLANTN; i++) {
      if (!plantOK(i)) continue;
      PushID(i);
      TableNextRow();
      TableNextColumn();
      auto q = GetCursorScreenPos();
      GetWindowDrawList()->AddRectFilled({q.x, q.y + 4 * S}, {q.x + 10 * S, q.y + 14 * S}, pc[i]);
      SetCursorPosX(GetCursorPosX() + 16 * S);
      TextUnformatted(PLANTNAME[i]);
      tip(pw[i]);
      TableNextColumn();
      Text("%.0f%%", v[i] / std::max(1e-6f, tot) * 100);
      TableNextColumn();
      if (i < 3)
        TextColored(metCol(e.met[fu[i]]), "%.0f%% there", e.met[fu[i]] * 100);
      else
        TextDisabled("none");
      TableNextColumn();
      TextDisabled("%s, %d days", cash(plantCost(G.player, i)).c_str(), plantDays(i));
      TableNextColumn();
      if (SmallButton("Build")) res(buildPlant(G.player, i), "Work has begun");
      PopID();
    }
    EndTable();
  }
  TextDisabled("Each station adds about 8%% of what the country uses.");
  head("Fuel in store");
  for (int g : {(int)COAL, (int)GAS, (int)FUEL, (int)CRUDE}) {
    if (year() < GOOD[g].from) continue;
    PushID(g);
    Text("%s", GOOD[g].name);
    SameLine(130 * S);
    float d = e.stock[g] / std::max(1e-6f, e.need[g]);
    char b[40];
    snprintf(b, 40, "%.0f days", std::min(999.f, d));
    bar(std::min(1.f, d / 60), d > 10 ? ImVec4(.24f, .45f, .33f, 1) : ImVec4(.55f, .22f, .16f, 1), b);
    PopID();
  }
}
static void ecoBank(Nation& n, Eco& e) {
  int P = G.player;
  if (BeginTable("m", 4)) {
    TableNextRow();
    fact("Interest rate", fmt("%.2f%%", e.rate), cBlue, "What the central bank charges. High rates cool prices and slow everything else.");
    fact("Prices rising", fmt("%.1f%%", n.infl), n.infl < 4 ? cGood : n.infl < 12 ? cGold : cBad);
    fact("Foreign reserves", cash(e.reserves), cBlue, "Used to defend the currency.");
    fact("Printed so far", cash(e.cbDebt), e.cbDebt > 0 ? cGold : cDim);
    EndTable();
  }
  head("The central bank");
  bool fr = e.freeBank;
  if (Checkbox("It decides on its own", &fr)) res(setFreeBank(P, fr), "Done");
  tip("An independent bank raises rates when prices run away and refuses to print money for you. Investors trust it.");
  BeginDisabled(e.freeBank);
  SetNextItemWidth(260 * S);
  SliderFloat("Aim for this rate", &e.rateAim, 0, 60, "%.2f%%", ImGuiSliderFlags_Logarithmic);
  EndDisabled();
  static float pct = 2;
  SetNextItemWidth(160 * S);
  SliderFloat("##pct", &pct, .2f, 25, "%.1f%% of the economy", ImGuiSliderFlags_Logarithmic);
  double amt = pct / 100 * yearOf(P);
  SameLine();
  if (Button(("Print " + cash(amt)).c_str())) res(printMoney(P, amt), "Printed");
  tip(("Free money today. Expect about " + fmt("%.0f", pct * 2.1f) + " points more inflation, and less trust.").c_str());
  SameLine();
  if (Button("Pay it back")) res(repayBank(P, amt), "Money taken out of circulation");
  head("The currency");
  bool pg = e.peg;
  if (Checkbox("Hold it at today's value", &pg)) res(setPeg(P, pg), pg ? "Pegged" : "Floating again");
  tip("Good for trade and calm. It burns reserves if markets think it's worth less, and breaks badly if they run out.");
  SameLine(0, 24 * S);
  bool cc = e.controls;
  if (Checkbox("Stop money leaving", &cc)) e.controls = cc;
  tip("Slows a run on the currency. Investors hate it.");
  SameLine(0, 24 * S);
  bool cl = e.closed;
  if (Checkbox("Close the stock exchange", &cl)) e.closed = cl;
  tip("Prices can't fall if nobody can sell. Trust falls instead.");
  head("The banks");
  char b[40];
  snprintf(b, 40, "%.1f%% of their own money", e.bank);
  bar(e.bank / 16, e.bank > 8 ? ImVec4(.24f, .45f, .33f, 1) : e.bank > 5 ? ImVec4(.56f, .42f, .16f, 1) : ImVec4(.60f, .20f, .15f, 1), b);
  tip("Below 4% they start failing and take businesses with them.");
  if (Button(("Give them capital (" + cash(ecoDay(P) * 7) + ")").c_str())) res(rescueBanks(P, 0), "The banks have been rescued");
  SameLine();
  if (Button("Cheap loans")) res(rescueBanks(P, 1), "Done");
  tip("Printed money. A small push on prices.");
  SameLine();
  if (Button("Close the weak ones")) res(rescueBanks(P, 2), "Done");
  tip("Costs nothing except the savings of everyone who banked there.");
}
static void ecoDebt(Nation& n, Eco& e) {
  int P = G.player;
  float ds = debtShare(P);
  if (BeginTable("d", 4)) {
    TableNextRow();
    fact("We owe", cash(n.debt), ds > 1.4f ? cBad : ds > .8f ? cGold : cGood);
    fact("Share of a year's economy", fmt("%.0f%%", ds * 100), ds > 1.4f ? cBad : ds > .8f ? cGold : cGood);
    fact("Rating", rating(P), cBlue);
    fact("Lenders ask for", fmt("%.2f%%", e.bond), e.bond < 6 ? cGood : e.bond < 11 ? cGold : cBad, "A year. The central bank's rate, plus what they think of you.");
    EndTable();
  }
  static float pct = 5;
  head("Borrow and repay");
  SetNextItemWidth(240 * S);
  SliderFloat("##p", &pct, .5f, 60, "%.1f%% of the economy", ImGuiSliderFlags_Logarithmic);
  double a = pct / 100 * yearOf(P);
  SameLine();
  if (Button(("Borrow " + cash(a)).c_str())) res(borrow(P, a), "Borrowed");
  tip(("Costs " + cash(a * e.bond / 36500) + " a day in interest.").c_str());
  SameLine();
  BeginDisabled(n.debt <= 0 || n.money <= 0);
  if (Button("Repay")) {
    double p = std::min({n.debt, a, n.money});
    n.debt -= p, n.money -= p;
    tell("Repaid " + cash(p), false);
  }
  EndDisabled();
  head("When it all goes wrong");
  if (e.imf) {
    TextColored(cGold, "The IMF is here for another %d days. %s still to come.", e.imf, cash(e.imfLeft).c_str());
    float sp = (n.spend[0] + n.spend[1] + n.spend[2] + n.spend[3]) / 4;
    TextColored(sp < .5125f ? cGood : cBad, "Average public spending %.0f%%. They want it under 51%%.", sp * 100);
  } else {
    if (Button("Call the IMF")) res(callImf(P), "They are on the plane");
    tip("A big loan paid in slices, if you keep public spending down. It calms lenders and annoys voters.");
    SameLine();
  }
  PushStyleColor(ImGuiCol_Button, {.42f, .14f, .12f, 1});
  if (Button("Stop paying")) OpenPopup("dflt");
  PopStyleColor();
  if (BeginPopup("dflt")) {
    Text("%s of debt disappears, %s stays.", cash(n.debt * .55).c_str(), cash(n.debt * .45).c_str());
    Text("Nobody lends to you for two years. Your banks lose money and the currency drops.");
    if (Button("Do it")) res(stopPaying(P)), CloseCurrentPopup();
    SameLine();
    if (Button("Don't")) CloseCurrentPopup();
    EndPopup();
  }
  if (e.shut > G.day()) TextColored(cBad, "Locked out of borrowing for %d days. Any shortfall is paid with printed money.", e.shut - G.day());
}
static void ecoWork(Nation& n, Eco& e) {
  if (BeginTable("w", 4)) {
    TableNextRow();
    fact("Out of work", fmt("%.1f%%", e.jobless * 100), e.jobless < .07f ? cGood : e.jobless < .12f ? cGold : cBad);
    fact("Wages after prices", fmt("%.2f", e.wage), e.wage >= .98f ? cGood : cBad);
    fact("Workers", fmt("%.0f%% happy", n.happy[WORKERS] * 100), heat(n.happy[WORKERS]));
    fact("Business", fmt("%.0f%% happy", n.happy[BUSINESS] * 100), heat(n.happy[BUSINESS]));
    EndTable();
  }
  head("The rules");
  slide("Minimum wage", &e.minWage, 0, 90, "%.0f%% of average pay", "Workers like it. Too high and small firms stop hiring.", 100, 260);
  slide("Working week", &e.hours, 28, 72, "%.0f hours", "Longer weeks make more and wear people out.", 1, 260);
  slide("Retirement age", &e.retire, 55, 75, "%.0f", "Every year later saves on pensions and adds workers. Nobody has ever marched in favour of it.", 1, 260);
  slide("Unemployment pay", &e.dole, 0, 95, "%.0f%% of old wage", "Softens hard times. Costs most when you can least afford it.", 100, 260);
  if (e.strikeTill > G.day()) {
    head("On strike");
    TextColored(cBad, "%s: almost nothing made for about %d more days.", GOOD[e.strike].name, e.strikeTill - G.day());
    if (Button("Give them the raise")) ecoAnswer(G.player, 10, e.strike, 0);
    SameLine();
    if (Button("Meet them halfway")) ecoAnswer(G.player, 10, e.strike, 1);
    SameLine();
    if (Button("Send in the police")) ecoAnswer(G.player, 10, e.strike, 3);
  } else
    TextDisabled("No strikes. Unhappy workers, long weeks and rising prices bring them on.");
}
static void ecoWorld() {
  static int g = CRUDE;
  SetNextItemWidth(240 * S);
  if (BeginCombo("##g", GOOD[g].name)) {
    for (int i = 0; i < GOODN; i++)
      if (GOOD[i].trade && year() >= GOOD[i].from && Selectable(GOOD[i].name, g == i)) g = i;
    EndCombo();
  }
  SameLine();
  Text("World price %.2f", G.world[g]);
  static vector<std::pair<float, int>> ex, im, ec;
  static int dd = -1, gg = -1;
  if (dd != G.day() || gg != g) {
    dd = G.day(), gg = g;
    ex.clear(), im.clear(), ec.clear();
    for (int i = 0; i < (int)G.nat.size(); i++)
      if (G.nat[i].alive) ex.push_back({G.eco[i].exp[g], i}), im.push_back({G.eco[i].imp[g], i}), ec.push_back({G.nat[i].gdp, i});
    for (auto* v : {&ex, &im, &ec}) std::sort(v->rbegin(), v->rend());
  }
  if (BeginTable("x", 2)) {
    TableSetupColumn("Biggest sellers");
    TableSetupColumn("Biggest buyers");
    TableHeadersRow();
    for (int i = 0; i < 8; i++) {
      TableNextRow();
      for (auto* v : {&ex, &im}) {
        TableNextColumn();
        if (i >= (int)v->size() || (*v)[i].first < 1e-4f) continue;
        flagName((*v)[i].second, 24);
        SameLine(190 * S);
        TextDisabled("%s", cash((*v)[i].first * G.world[g]).c_str());
      }
    }
    EndTable();
  }
  head("Economies");
  if (BeginTable("e", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, 0})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Country", 0, 2.2f);
    for (auto* h : {"Size", "Growth", "Prices", "No work", "Debt", "Rating"}) TableSetupColumn(h);
    TableHeadersRow();
    for (auto& q : ec) {
      int i = q.second;
      auto& e = G.eco[i];
      if (G.nat[i].kind == MILITANT) continue;
      TableNextRow();
      TableNextColumn();
      flagName(i, 24);
      TableNextColumn();
      TextUnformatted(cash(q.first).c_str());
      TableNextColumn();
      TextColored(e.idx >= .99f ? cGood : cBad, "%+.1f%%", (e.idx - 1) * 100);
      TableNextColumn();
      TextColored(G.nat[i].infl < 6 ? cGood : G.nat[i].infl < 15 ? cGold : cBad, "%.1f%%", G.nat[i].infl);
      TableNextColumn();
      Text("%.1f%%", e.jobless * 100);
      TableNextColumn();
      Text("%.0f%%", debtShare(i) * 100);
      TableNextColumn();
      TextUnformatted(rating(i));
    }
    EndTable();
  }
}
static void ecoWin() {
  if (!begin("Economy", 760, 710)) return;
  staffLine(SF_MONEY);
  auto& n = me();
  auto& e = G.eco[G.player];
  static const char* t[] = {"Overview", "Budget", "Taxes", "Goods", "Industry", "Money and banks", "Debt", "Work", "World"};
  if (BeginTabBar("et")) {
    for (int i = 0; i < 9; i++) {
      if (BeginTabItem(t[i], nullptr, ecoTab == i ? ImGuiTabItemFlags_SetSelected : 0)) {
        if (ecoTab == i) ecoTab = -1;
        BeginChild("c");
        switch (i) {
          case 0: ecoOverview(n, e); break;
          case 1: ecoBudget(n, e); break;
          case 2: ecoTaxes(n, e); break;
          case 3: ecoGoods(n, e); break;
          case 4: ecoIndustry(n, e); break;
          case 5: ecoBank(n, e); break;
          case 6: ecoDebt(n, e); break;
          case 7: ecoWork(n, e); break;
          case 8: ecoWorld(); break;
        }
        EndChild();
        EndTabItem();
      }
      if (i == 4 && BeginTabItem("Energy")) {
        BeginChild("c");
        ecoEnergy(n, e);
        EndChild();
        EndTabItem();
      }
    }
    EndTabBar();
  }
  End();
}
