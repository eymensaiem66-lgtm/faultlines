// Windows, menus and mouse control. Overlay style: one key hides everything, every panel can be dragged anywhere.
#include "fx.h"
#include <GLFW/glfw3.h>
#include <sys/stat.h>
#include <filesystem>
#ifdef _WIN32
#include <direct.h>
#endif
namespace ui {
using namespace ImGui;
Cam cam;
MapStyle style;
bool paused = true, menu = true, quit = false, replaying = false;
int speed = 2;
float S = 1;
ImFont *fBody, *fHead, *fBold;
static int ecoTab = -1, underTab = -1, roleTab = -1, boxTab = -1;
static ImFont *fMast, *fNews, *fPrint;
static void loadPrefs();
static void savePrefs();
unsigned flagTex, emblemTex, glowTex;
float flagH = 540;
const ImVec4 cGood(.47f, .78f, .49f, 1), cBad(.93f, .42f, .37f, 1), cGold(.95f, .76f, .36f, 1), cDim(.56f, .60f, .66f, 1),
    cBlue(.45f, .72f, .96f, 1);
int chipHover = -1, battleHover = -1, battleSel = -1, airShow = -1, overlay = 0;
std::set<int> sel;
bool showAll = false, showOrders = true, showUnits = true, boxing = false;
static string saveDir, assetDir;
static bool hidden = false, helpOpen = false, newsLook = false;
ImFont *fNewsB, *fNewsS;
enum Tool {
  T_NONE,
  T_BUILD,
  T_HOME,
  T_PAINT,
  T_GIVE,
  T_SPAWN,
  T_KILL,
  T_AIR,
  T_TRAIN,
  T_BASE,
  T_STRIKE,
  T_LAND,
  T_FLEET,
  T_SITE,
  T_UNSITE,
  T_OFFICE
};
static Tool tool = T_NONE;
static int toolArg = 0, selTown = -1, dip = -1, brushNat = 0;
static float brushR = 1.2f, siteStep = 5;
static int boxN = -1, boxP = 0, boxC = 0;  // what the sandbox is looking at
static string msg;
static float msgT = 0;
static bool paperPause = false, steps = true;
static bool msgBad = false;
static int layer = -1, likeWho = -1;
static bool layerDirty = true;
static V2 boxA;
static bool handsOff = false;  // new games start with every minister hired
static bool dragging = false;
static V2 dragAt;
static float tzoom = 1;
static V2 flyTo;
static float fly = 0;
static ImVec2 hoverP;
struct Win {
  const char* id;
  bool on = false;
};
static std::map<string, bool> W_;
static bool& on(const char* n) { return W_[n]; }
void open(const string& full) {
  string n = full.substr(0, full.find(':'));
  if (full.size() > n.size())
    (n == "Underworld"                ? underTab
     : n == "Sandbox"                 ? boxTab
     : n == "Party" || n == "Company" ? roleTab
                                      : ecoTab) = atoi(full.c_str() + n.size() + 1);
  W_[n] = true;
}
static void tell(const string& s, bool bad = true) {
  msg = s;
  msgT = 4.5f;
  msgBad = bad;
}
static void replayGo();
static void res(const string& e, const string& ok = "") {
  if (!e.empty())
    tell(e);
  else if (!ok.empty())
    tell(ok, false);
}
string num(double v) {
  char b[40];
  double a = std::fabs(v);
  if (a >= 1e9)
    snprintf(b, 40, "%.1fB", v / 1e9);
  else if (a >= 1e6)
    snprintf(b, 40, "%.1fM", v / 1e6);
  else if (a >= 1e4)
    snprintf(b, 40, "%.0fk", v / 1e3);
  else if (a >= 1e3)
    snprintf(b, 40, "%.1fk", v / 1e3);
  else if (a >= 20 || a < .05)
    snprintf(b, 40, "%.0f", v);
  else
    snprintf(b, 40, "%.1f", v);
  return b;
}
static string cash(double v) {
  char b[40];
  double a = std::fabs(v);
  if (a >= 1000)
    snprintf(b, 40, "%s$%.2fT", v < 0 ? "-" : "", a / 1000);
  else if (a >= 10)
    snprintf(b, 40, "%s$%.0fB", v < 0 ? "-" : "", a);
  else if (a >= .1)
    snprintf(b, 40, "%s$%.2fB", v < 0 ? "-" : "", a);
  else
    snprintf(b, 40, "%s$%.1fM", v < 0 ? "-" : "", a * 1000);
  return b;
}
Cam shaken() {
  Cam c = cam;
  float k = fx::shake * fx::shake * 9 * S / cam.z, t = style.time;
  c.x += std::sin(t * 71) * k + std::sin(t * 113) * k * .5f;
  c.y += std::cos(t * 83) * k;
  return c;
}
void focus(V2 p, float z) {
  flyTo = p;
  fly = 1;
  if (z > 0) tzoom = z;
}
static void jump(V2 p, float z) {
  cam.x = p.x;
  cam.y = p.y;
  if (z > 0) cam.z = tzoom = z;
  fly = 0;
}
static Nation& me() { return G.nat[G.player]; }
static void become(int n) {  // leave whatever you were behind
  G.role = Role();
  for (auto& c : G.corps) c.mine = false;
  playAs(n);
}
static bool playing() { return G.player >= 0 && G.player < (int)G.nat.size() && G.nat[G.player].alive; }
static bool mkdirs(const string& d) {
#ifdef _WIN32
  return _mkdir(d.c_str()) == 0;
#else
  return mkdir(d.c_str(), 0755) == 0;
#endif
}

/* ---------- look ---------- */
void init(float sc, const string& assets, const string& saves) {
  S = sc;
  saveDir = saves;
  assetDir = assets;
  mkdirs(saves);
  auto& io = GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigWindowsMoveFromTitleBarOnly = true;
  fBody = io.Fonts->AddFontFromFileTTF((assets + "/body.ttf").c_str(), 16 * S);
  fHead = io.Fonts->AddFontFromFileTTF((assets + "/head.ttf").c_str(), 17 * S);
  fBold = io.Fonts->AddFontFromFileTTF((assets + "/bold.ttf").c_str(), 20 * S);
  fMast = io.Fonts->AddFontFromFileTTF((assets + "/mast.ttf").c_str(), 40 * S);
  fNews = io.Fonts->AddFontFromFileTTF((assets + "/headline.ttf").c_str(), 40 * S);
  fPrint = io.Fonts->AddFontFromFileTTF((assets + "/print.ttf").c_str(), 16 * S);
  for (auto [f, n] : {std::pair<ImFont**, const char*>{&fNewsS, "/news.ttf"}, {&fNewsB, "/newsbold.ttf"}}) {
    *f = io.Fonts->AddFontFromFileTTF((assets + n).c_str(), 16 * S);
    ImFontConfig q;
    q.MergeMode = true;
    io.Fonts->AddFontFromFileTTF((assets + "/body.ttf").c_str(), 16 * S, &q);  // letters the first one doesn't have
  }
  loadPrefs();
  io.FontDefault = fBody;
  int w, h;
  flagTex = view::loadTexture(assets + "/flags.png", &w, &h);
  if (h) flagH = (float)h;
  emblemTex = view::loadTexture(assets + "/emblems.webp");
  glowTex = view::spriteTexture(0);
  StyleColorsDark();
  auto& s = GetStyle();
  s.WindowRounding = 2;
  s.ChildRounding = 0;
  s.FrameRounding = 1;
  s.PopupRounding = 2;
  s.GrabRounding = 1;
  s.TabRounding = 0;
  s.ScrollbarRounding = 0;
  s.WindowBorderSize = 1;
  s.FrameBorderSize = 0;
  s.WindowPadding = {10, 9};
  s.FramePadding = {7, 3};
  s.ItemSpacing = {7, 5};
  s.CellPadding = {6, 3};
  s.ScrollbarSize = 11;
  s.GrabMinSize = 9;
  s.WindowTitleAlign = {0, .5f};
  s.SeparatorTextBorderSize = 1;
  s.SeparatorTextPadding = {0, 5};
  s.DisabledAlpha = .42f;
  auto* c = s.Colors;
  auto C = [&](int i, float r, float g, float b, float a) { c[i] = ImVec4(r, g, b, a); };
  C(ImGuiCol_Text, .87f, .89f, .91f, 1);
  C(ImGuiCol_TextDisabled, .56f, .60f, .66f, 1);
  C(ImGuiCol_WindowBg, .045f, .052f, .062f, .93f);
  C(ImGuiCol_PopupBg, .05f, .057f, .068f, .97f);
  C(ImGuiCol_ChildBg, 0, 0, 0, 0);
  C(ImGuiCol_Border, .25f, .29f, .34f, .75f);
  C(ImGuiCol_FrameBg, .12f, .14f, .165f, 1);
  C(ImGuiCol_FrameBgHovered, .18f, .21f, .25f, 1);
  C(ImGuiCol_FrameBgActive, .22f, .26f, .31f, 1);
  C(ImGuiCol_TitleBg, .075f, .088f, .105f, 1);
  C(ImGuiCol_TitleBgActive, .12f, .16f, .20f, 1);
  C(ImGuiCol_TitleBgCollapsed, .06f, .07f, .08f, .8f);
  C(ImGuiCol_MenuBarBg, .045f, .052f, .062f, .95f);
  C(ImGuiCol_Button, .15f, .18f, .215f, 1);
  C(ImGuiCol_ButtonHovered, .22f, .30f, .37f, 1);
  C(ImGuiCol_ButtonActive, .27f, .40f, .50f, 1);
  C(ImGuiCol_Header, .16f, .23f, .29f, 1);
  C(ImGuiCol_HeaderHovered, .19f, .28f, .35f, 1);
  C(ImGuiCol_HeaderActive, .24f, .36f, .45f, 1);
  C(ImGuiCol_CheckMark, .95f, .76f, .36f, 1);
  C(ImGuiCol_SliderGrab, .60f, .66f, .73f, 1);
  C(ImGuiCol_SliderGrabActive, .95f, .76f, .36f, 1);
  C(ImGuiCol_Tab, .08f, .095f, .115f, 1);
  C(ImGuiCol_TabHovered, .22f, .30f, .37f, 1);
  C(ImGuiCol_TabSelected, .17f, .24f, .30f, 1);
  C(ImGuiCol_TabSelectedOverline, .95f, .76f, .36f, 1);
  C(ImGuiCol_PlotLines, .45f, .72f, .96f, 1);
  C(ImGuiCol_PlotHistogram, .45f, .72f, .96f, 1);
  C(ImGuiCol_TableHeaderBg, .09f, .105f, .125f, 1);
  C(ImGuiCol_TableRowBgAlt, 1, 1, 1, .022f);
  C(ImGuiCol_TableBorderLight, .2f, .23f, .27f, .6f);
  C(ImGuiCol_Separator, .22f, .26f, .31f, .8f);
  C(ImGuiCol_ResizeGrip, .3f, .35f, .4f, .4f);
  s.ScaleAllSizes(S);
}
// New windows open in free space: right edge first, then to the left of whatever is already there.
static std::map<string, ImVec4> rects;
static bool begin(const char* n, float w, float h) {
  bool& o = on(n);
  if (!o) {
    rects.erase(n);
    return false;
  }
  auto d = GetIO().DisplaySize;
  h = std::min(h * S, d.y - 150 * S);
  w *= S;
  if (!rects.count(n)) {
    ImVec2 best(-1, 0);
    for (float y = 72 * S; y + h < d.y && best.x < 0; y += 40 * S)
      for (float x = d.x - w - 12 * S; x > 10 * S; x -= 20 * S) {
        bool hit = false;
        for (auto& [k, r] : rects) hit |= x < r.z + 6 && x + w > r.x - 6 && y < r.w + 6 && y + h > r.y - 6;
        if (!hit) {
          best = {x, y};
          break;
        }
      }
    if (best.x < 0) {
      float k = (float)(rects.size() % 7);
      best = {d.x - w - (12 + k * 34) * S, (72 + k * 30) * S};
    }
    SetNextWindowPos(best);
    SetNextWindowSize({w, h});
    rects[n] = {best.x, best.y, best.x + w, best.y + h};
  }
  SetNextWindowSizeConstraints({200 * S, 60 * S}, {d.x, d.y - 70 * S});
  PushFont(fHead, 0);
  bool v = Begin(n, &o, ImGuiWindowFlags_NoCollapse);
  PopFont();
  auto p = GetWindowPos(), z = GetWindowSize();
  rects[n] = {p.x, p.y, p.x + z.x, p.y + z.y};
  if (!v) End();
  return v;
}
static void head(const char* t) {
  PushFont(fHead, 17 * S);
  SeparatorText(t);
  PopFont();
}
static void tip(const char* t) {
  if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayShort)) {
    BeginTooltip();
    PushTextWrapPos(300 * S);
    TextUnformatted(t);
    PopTextWrapPos();
    EndTooltip();
  }
}
static void bar(float v, ImVec4 c, const char* t = "", float w = -1, float h = 0) {
  PushStyleColor(ImGuiCol_PlotHistogram, c);
  ProgressBar(clampv(v, 0.f, 1.f), {w, h ? h * S : GetFontSize() + 3 * S}, t);
  PopStyleColor();
}
static ImVec4 heat(float v) { return v > .55f ? cGood : v > .32f ? cGold : cBad; }
static void flagName(int n, float w = 22) {
  auto p = GetCursorScreenPos();
  drawFlag(GetWindowDrawList(), {p.x, p.y + 1.5f * S}, w * S, n);
  Dummy({w * S, w * .68f * S});
  SameLine();
  TextUnformatted(G.nat[n].name.c_str());
}
static bool natCombo(const char* id, int& n, bool dead = false, const char* none = nullptr) {
  bool ch = false;
  static char f[48];
  string cur = n >= 0 && n < (int)G.nat.size() ? G.nat[n].name : none ? none : "Choose";
  if (BeginCombo(id, cur.c_str(), ImGuiComboFlags_HeightLarge)) {
    if (IsWindowAppearing()) f[0] = 0, SetKeyboardFocusHere();
    SetNextItemWidth(-1);
    InputTextWithHint("##f", "Search", f, 48);
    if (none && Selectable(none, n < 0)) n = -1, ch = true;
    vector<std::pair<string, int>> l;
    for (size_t i = 0; i < G.nat.size(); i++)
      if (G.nat[i].alive || dead) l.push_back({G.nat[i].name, (int)i});
    std::sort(l.begin(), l.end());
    for (auto& [nm, i] : l) {
      if (*f && !ImStristr(nm.c_str(), nullptr, f, nullptr)) continue;
      PushID(i);
      auto p = GetCursorScreenPos();
      if (Selectable("##s", i == n, 0, {0, 17 * S})) n = i, ch = true;
      drawFlag(GetWindowDrawList(), {p.x, p.y + 1}, 21 * S, i);
      SameLine(29 * S);
      TextUnformatted(nm.c_str());
      PopID();
    }
    EndCombo();
  }
  return ch;
}
static void row(const char* a, const string& b, ImVec4 c = ImVec4(.87f, .89f, .91f, 1)) {
  TableNextRow();
  TableNextColumn();
  TextDisabled("%s", a);
  TableNextColumn();
  float w = CalcTextSize(b.c_str()).x;
  SetCursorPosX(GetCursorPosX() + std::max(0.f, GetContentRegionAvail().x - w));
  TextColored(c, "%s", b.c_str());
}
static void graph(const char* t, const vector<float>& v, float h = 64) {
  if (v.size() < 2) {
    TextDisabled("%s: not enough days yet", t);
    return;
  }
  float lo = *std::min_element(v.begin(), v.end()), hi = *std::max_element(v.begin(), v.end());
  if (hi - lo < std::fabs(hi) * .02f + 1e-4f) hi += std::fabs(hi) * .05f + .01f, lo -= std::fabs(lo) * .05f + .01f;
  string o = string(t) + "  " + num(v.back());
  PlotLines((string("##") + t).c_str(), v.data(), (int)v.size(), 0, o.c_str(), lo, hi, {-1, h * S});
}

/* ---------- top bar ---------- */
static void layerMenu();
static void replayGo() {
  if (!openReplay()) tell("Nothing to watch yet. Let a week go by first");
}
static void roleBar(float dw);
static void menuParty(float ag);
static void menuCorp(float ag);
static void roleMarks();
static void topBar() {
  float dw = GetIO().DisplaySize.x;
  PushStyleVar(ImGuiStyleVar_FramePadding, {8 * S, 6 * S});
  PushFont(fHead, 17 * S);
  if (BeginMainMenuBar()) {
    static const char* names[] = {"Army",      "Air",       "Navy",       "Strikes",   "Logistics",    "Production",
                                  "Resources", "Economy",   "Politics",   "Diplomacy", "Construction", "Formations",
                                  "Research",  "Ministers", "Statistics", "Factions",  "Sandbox"};
    bool pl = playing();
    // on a narrow window the less used ones move into "More"
    float gap = GetStyle().ItemSpacing.x * 2,
          room = dw - CalcTextSize("00 Mmm 0000  00:00").x - 6 * (CalcTextSize("5").x + gap) - 40 * S;
    for (auto* n : names)
      if (pl) room -= CalcTextSize(n).x + gap;
    for (auto* n : {"World (0)", "Layers", "Map", "Game"}) room -= CalcTextSize(n).x + gap;
    static const char* spare[] = {"Formations", "Statistics", "Resources",    "Research", "Factions",
                                  "Logistics",  "Economy",    "Construction", "Navy",     "Ministers"};
    int fold = 0;
    if (room < 0) room -= CalcTextSize("More").x + gap;
    while (room < 0 && fold < 10) room += CalcTextSize(spare[fold++]).x + gap;
    auto away = [&](const char* n) {
      for (int i = 0; i < fold; i++)
        if (!strcmp(spare[i], n)) return true;
      return false;
    };
    for (auto* n : names) {
      if (away(n)) continue;
      bool f = !strcmp(n, "Factions") || !strcmp(n, "Sandbox") || !strcmp(n, "Statistics") || !strcmp(n, "Diplomacy");
      if (!pl && !f) continue;
      bool& o = on(n);
      if (o) PushStyleColor(ImGuiCol_Text, cGold);
      string u = n;
      if (MenuItem(u.c_str())) {
        o = !o;
      }
      if (o && GetStyle().Colors[ImGuiCol_Text].x == cGold.x)
        PopStyleColor();
      else if (GetStyle().Colors[ImGuiCol_Text].x == cGold.x)
        PopStyleColor();
    }
    for (auto* q : {"Party", "Company"}) {
      if (G.role.kind != (*q == 'P' ? 1 : 2)) continue;
      bool& o = on(q);
      if (o) PushStyleColor(ImGuiCol_Text, cGold);
      bool was = o;
      if (MenuItem(q)) o = !o;
      if (was) PopStyleColor();
    }
    if (fold && BeginMenu("More")) {
      for (int i = 0; i < fold; i++) MenuItem(spare[i], nullptr, &on(spare[i]));
      EndMenu();
    }
    {
      int nw = 0;
      for (auto& m : G.msgs) nw += !m.done && m.opts.size() > 1;
      string wl = nw ? "World (" + std::to_string(nw) + ")###world" : "World###world";
      if (nw) PushStyleColor(ImGuiCol_Text, cGold);
      bool op = BeginMenu(wl.c_str());
      if (nw) PopStyleColor();
      if (op) {
        if (playing() && MenuItem("Messages")) open("Messages");
        if (playing() && MenuItem("Formable nations")) open("Formable nations");
        if (playing() && MenuItem("Nuclear war room")) open("Nuclear war room");
        if (MenuItem("Parliaments")) open("Parliaments");
        if (MenuItem("Underworld")) open("Underworld");
        if (MenuItem("Newspapers")) open("Newspapers");
        if (MenuItem("Watch your war back", "R")) replayGo();
        if (MenuItem("Share this world")) open("Share this world");
        EndMenu();
      }
    }
    if (BeginMenu("Layers")) {
      layerMenu();
      EndMenu();
    }
    if (BeginMenu("Map")) {
      static const char* md[] = {"War view", "Countries", "Flat colours", "Satellite only"};
      for (int i = 0; i < 4; i++)
        if (MenuItem(md[i], i < 1 ? "M" : nullptr, style.mode == i)) style.mode = i;
      Separator();
      static const char* ov[] = {"No overlay", "Oil", "Steel", "Industry", "Unrest", "People"};
      for (int i = 0; i < 6; i++)
        if (MenuItem(ov[i], nullptr, overlay == i)) overlay = i;
      Separator();
      MenuItem("News video look", nullptr, &newsLook);
      tip("Grey ground and black sea. Works with every layer and view.");
      MenuItem("Supply lines", "L", &style.supply);
      MenuItem("Roads and rail", nullptr, &style.roads);
      MenuItem("Borders", nullptr, &style.borders);
      MenuItem("Units", nullptr, &showUnits);
      MenuItem("Every army on Earth", nullptr, &showAll);
      MenuItem("Order arrows", nullptr, &showOrders);
      EndMenu();
    }
    if (BeginMenu("Game")) {
      if (MenuItem("Save", "F5")) tell(saveGame(saveDir + "/quick.sav") ? "Saved" : "Couldn't write the save file", false);
      if (MenuItem("Load", "F9")) {
        string e;
        if (loadGame(saveDir + "/quick.sav", e))
          sel.clear(), started();
        else
          tell(e);
      }
      if (MenuItem("Controls")) helpOpen = true;
      Separator();
      bool ch = false;
      SetNextItemWidth(130 * S);
      ch |= SliderFloat("Music", &snd::music, 0, 1, "");
      SetNextItemWidth(130 * S);
      ch |= SliderFloat("Sounds", &snd::effects, 0, 1, "");
      ch |= Checkbox("Mute everything", &snd::mute);
      ch |= Checkbox("Pause for front pages", &paperPause);
      ch |= Checkbox("Show first steps", &steps);
      if (ch) savePrefs();
      Separator();
      if (MenuItem("Hide interface", "F1")) hidden = true;
      Separator();
      if (MenuItem("Main menu")) menu = true, paused = true;
      if (MenuItem("Quit")) quit = true;
      EndMenu();
    }
    string d = dateStr(G.tick, true);
    float w = CalcTextSize("00 Mmm 0000  00:00").x + 6 * (CalcTextSize("5").x + gap) + 24 * S;
    if (GetCursorPosX() < dw - w) SetCursorPosX(dw - w);
    TextUnformatted(d.c_str());
    static const char* sp[] = {"II", "1", "2", "3", "4", "5"};
    for (int i = 0; i < 6; i++) {
      bool a = i ? !paused && speed == i : paused;
      if (a) PushStyleColor(ImGuiCol_Text, cGold);
      if (MenuItem(sp[i])) {
        if (i)
          speed = i, paused = false;
        else
          paused = !paused;
      }
      if (a) PopStyleColor();
    }
    EndMainMenuBar();
  }
  PopFont();
  PopStyleVar();
  roleBar(dw);
  if (!playing()) return;
  auto& n = me();
  SetNextWindowPos({0, 32 * S});
  SetNextWindowSize({dw, 29 * S});
  PushStyleVar(ImGuiStyleVar_WindowPadding, {10 * S, 4 * S});
  PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
  PushStyleVar(ImGuiStyleVar_WindowMinSize, {10, 10});
  SetNextWindowBgAlpha(.80f);
  Begin("##res", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing);
  flagName(G.player, 25);
  auto it = [&](const char* k, const string& v, const char* t, ImVec4 c = ImVec4(.92f, .94f, .96f, 1)) {
    SameLine(0, 20 * S);
    if (GetCursorPosX() > dw - 90 * S) return;
    TextDisabled("%s", k);
    tip(t);
    SameLine(0, 5 * S);
    TextColored(c, "%s", v.c_str());
    tip(t);
  };
  it("Money", cash(n.money) + (n.lastNet >= 0 ? "  +" : "  ") + cash(n.lastNet) + "/day",
     "Cash in the treasury and what comes in each day after costs. Running out adds debt and prices rise.",
     n.lastNet < 0 ? cBad : cGood);
  it("Men", num(n.men * 1000), "People ready to join up.");
  it("Rifles", num(n.stock[RIFLE]), "Small arms in store.");
  it("Shells", num(n.stock[SHELL]), "Shells at the factories, waiting to be moved to depots and brigades.",
     n.stock[SHELL] < n.want[SHELL] * .2f ? cBad : ImVec4(.92f, .94f, .96f, 1));
  it("Oil", num(n.oil), "Fuel. At zero, vehicles and aircraft crawl.", n.oil < 5 ? cBad : ImVec4(.92f, .94f, .96f, 1));
  it("Steel", num(n.steel), "Needed by factories and building sites.");
  it("Stability", std::to_string((int)n.stab) + "%",
     "How firmly you hold the country together. Below about 40% towns begin to rise up.", heat(n.stab / 100));
  int b = brigades(G.player), cp = brigadeCap(G.player);
  it("Brigades", std::to_string(b) + "/" + std::to_string(cp), "Formations you have and how many you can keep.");
  if (inWar(G.player)) {
    SameLine(0, 20 * S);
    TextColored(cBad, "AT WAR");
  }
  if (G.staff.on && GetCursorPosX() < dw) {
    SameLine(0, 20 * S);
    int k = 0;
    for (int i = 0; i < STAFFN; i++) k += staffed(i);
    if (GetCursorPosX() < dw - 110 * S) {
      TextColored(cGold, k == STAFFN ? "Ministers on" : "%d of %d ministers", k, STAFFN);
      tip("They run the economy and supply the army for you. Click to give them orders.");
      if (IsItemClicked()) open("Ministers");
    }
  }
  End();
  PopStyleVar(3);
}

/* ---------- windows ---------- */
static void setMode(Mode m) {
  for (int i : sel)
    if (auto* u = unitById(i))
      if (u->nat == G.player) {
        u->mode = m;
        if (m == MANUAL) u->path.clear();
      }
}
static void armyWin() {
  if (!begin("Army", 470, 520)) return;
  auto& n = me();
  static const char* dr[] = {"Volunteers only", "Limited draft", "Full draft", "Everyone who can fight"};
  int d = n.draft;
  SetNextItemWidth(200 * S);
  if (Combo("Conscription", &d, dr, 4)) n.draft = (uint8_t)d;
  tip("More conscription means more recruits and a higher brigade limit, but fewer workers and unhappier people.");
  SameLine();
  TextDisabled("+%s men a day", num(n.menDay * 1000).c_str());
  if (Button("Select all")) {
    sel.clear();
    for (auto& u : G.units)
      if (u.nat == G.player && !u.dead) sel.insert(u.id);
  }
  SameLine();
  if (Button("Whole army: attack")) {
    for (auto& u : G.units)
      if (u.nat == G.player) u.mode = ATTACK;
    tell("Your generals now run the offensive", false);
  }
  tip("Your generals pick targets, push where they are stronger and hold elsewhere.");
  SameLine();
  if (Button("Whole army: defend")) {
    for (auto& u : G.units)
      if (u.nat == G.player) u.mode = DEFEND;
    tell("Your generals now hold the front", false);
  }
  SameLine();
  if (Button("Form new")) open("Formations");
  if (BeginTable("u", 6,
                 ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable,
                 {0, GetContentRegionAvail().y - 4 * S})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Formation", ImGuiTableColumnFlags_WidthStretch, 2.4f);
    TableSetupColumn("Orders");
    TableSetupColumn("Ready");
    TableSetupColumn("Strength");
    TableSetupColumn("Supply");
    TableSetupColumn("Near", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    TableHeadersRow();
    vector<Unit*> l;
    for (auto& u : G.units)
      if (u.nat == G.player && !u.dead) l.push_back(&u);
    ImGuiListClipper c;
    c.Begin((int)l.size());
    while (c.Step())
      for (int i = c.DisplayStart; i < c.DisplayEnd; i++) {
        auto& u = *l[i];
        TableNextRow();
        TableNextColumn();
        PushID(u.id);
        if (Selectable(u.name.c_str(), sel.count(u.id) > 0, ImGuiSelectableFlags_SpanAllColumns)) {
          if (!GetIO().KeyShift) sel.clear();
          sel.insert(u.id);
          focus(u.p, std::max(cam.z, 14.f));
        }
        PopID();
        TableNextColumn();
        static const char* mo[] = {"Your orders", "Defend", "Attack"};
        if (u.fight)
          TextColored(cBad, u.fight == 1 ? "Attacking" : "Defending");
        else
          TextDisabled("%s", mo[u.mode]);
        for (float v : {u.org, u.hp, u.sup}) {
          TableNextColumn();
          TextColored(heat(v), "%.0f%%", v * 100);
        }
        TableNextColumn();
        TextDisabled("%s", u.a < W.NT ? W.town[u.a].name.c_str() : "At sea");
      }
    EndTable();
  }
  End();
}
static void armStrike();
static void armLanding();
static void selPanel() {
  for (auto it = sel.begin(); it != sel.end();)
    if (!unitById(*it))
      it = sel.erase(it);
    else
      ++it;
  if (sel.empty() || hidden) return;
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, d.y - 12 * S}, ImGuiCond_Always, {.5f, 1});
  SetNextWindowSize({560 * S, 0});
  Begin("##sel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
  auto& u = *unitById(*sel.begin());
  float a = 0, df = 0, m = 0, org = 0, hp = 0, sp = 1;
  for (int i : sel) {
    auto& x = *unitById(i);
    a += unitAtk(x);
    df += unitDef(x);
    m += unitMen(x);
    org += x.org;
    hp += x.hp;
    sp = std::min(sp, x.sup);
  }
  float k = (float)sel.size();
  auto p = GetCursorScreenPos();
  auto* L = GetWindowDrawList();
  ImVec2 q = {p.x + 58 * S, p.y + 38 * S};
  L->AddRectFilled(p, q, sideCol(u.nat, 1));
  natoIcon(L, p, q, unitIcon(u.bns), IM_COL32(12, 14, 18, 255), 2 * S);
  L->AddRect(p, q, IM_COL32(12, 14, 18, 255), 0, 0, 2);
  Dummy({58 * S, 38 * S});
  SameLine(0, 12 * S);
  BeginGroup();
  PushFont(fHead, 20 * S);
  if (sel.size() == 1)
    TextUnformatted(u.name.c_str());
  else
    Text("%d brigades selected", (int)k);
  PopFont();
  TextDisabled("%s men   attack %.0f   defence %.0f%s", num(m).c_str(), a, df, sel.size() == 1 && u.dug ? "   dug in" : "");
  EndGroup();
  float w = (GetContentRegionAvail().x - 14 * S) / 3;
  char b[64];
  snprintf(b, 64, "Readiness %.0f%%", org / k * 100);
  bar(org / k, {.30f, .55f, .34f, 1}, b, w);
  tip("How organised they are. Drops in battle, returns with rest and supplies. At zero they fall back.");
  SameLine();
  snprintf(b, 64, "Strength %.0f%%", hp / k * 100);
  bar(hp / k, {.62f, .46f, .20f, 1}, b, w);
  tip("Men and equipment. Replaced from your stocks while they rest in supply.");
  SameLine();
  snprintf(b, 64, "Supplies %.0f%%", sp * 100);
  bar(sp, sp < .3f ? ImVec4(.65f, .22f, .18f, 1) : ImVec4(.22f, .43f, .62f, 1), b, w);
  tip("Shells and fuel carried. Trucks and trains bring more from the nearest depot along roads you hold.");
  if (sel.size() == 1) {
    if (u.cutoff)
      TextColored(cBad, "Cut off. No open road leads back to a depot.");
    else if (u.homeDepot >= 0 && u.homeDepot < W.NT)
      TextDisabled("Supplied from %s, %.0f km by road", W.town[u.homeDepot].name.c_str(), std::min(9999.f, u.supKm));
    std::map<int, int> c;
    for (uint8_t x : u.bns) c[x]++;
    string s;
    for (auto& [x, y] : c) s += (s.empty() ? "" : ",  ") + std::to_string(y) + " " + bnName(x);
    TextDisabled("%s", s.c_str());
  }
  if (playing() && canHit(G.player, u.nat) && Button("Strike them")) armStrike();
  if (u.nat == G.player && inWar(G.player) && seaLift(G.player) > 0) {
    if (Button("Land them on an enemy coast")) armLanding();
    tip("They march to a port, load, and storm the beach you pick. Your ships cover them.");
    SameLine();
  }
  if (u.nat == G.player) {
    static const char* o[] = {"Take my orders", "Defend the front", "Attack"};
    static const char* ot[] = {"They only do what you tell them. Right-click the map to send them.",
                               "They spread along the nearest front and dig in.", "They look for weak spots and push."};
    for (int i = 0; i < 3; i++) {
      if (i) SameLine();
      bool all = true;
      for (int x : sel) all &= unitById(x)->mode == i;
      if (all) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
      if (Button(o[i])) setMode((Mode)i);
      if (all) PopStyleColor();
      tip(ot[i]);
    }
    SameLine();
    if (Button("Stop"))
      for (int x : sel) unitById(x)->path.clear();
    SameLine();
    if (Button("Disband")) OpenPopup("dis");
    if (BeginPopup("dis")) {
      Text("Send %d brigade%s home for good?", (int)k, k > 1 ? "s" : "");
      if (Button("Disband")) {
        for (int x : sel) {
          auto* v = unitById(x);
          me().men += unitMen(*v) / 1000;
          me().stock[RIFLE] += unitMen(*v) * .8f;
          v->dead = true;
        }
        removeDead();
        sel.clear();
        CloseCurrentPopup();
      }
      SameLine();
      if (Button("Keep them")) CloseCurrentPopup();
      EndPopup();
    }
  }
  End();
}
static void airWin() {
  if (!begin("Air", 560, 460)) {
    if (!on("Air")) airShow = -1;
    return;
  }
  auto& n = me();
  int k = 0;
  float pl = 0;
  for (auto& s : G.squads)
    if (s.nat == G.player) k++, pl += s.planes;
  Text("%d squadrons, %.0f aircraft", k, pl);
  SameLine();
  TextDisabled("  guided bombs %s   spare jets %.0f   fuel %s", num(n.stock[BOMB]).c_str(), n.stock[JET], num(n.oil).c_str());
  if (Button("New squadron")) {
    if (n.stock[JET] < 12 && !G.freeAll)
      tell("You need 12 spare jets. Build them in Production.");
    else {
      int b = -1;
      for (int t = 0; t < W.NT; t++)
        if (hold(t) == G.player && G.ts[t].b[B_AIRBASE]) b = t;
      if (b < 0)
        tell("Build an air base first");
      else {
        if (!G.freeAll) n.stock[JET] -= 12;
        Squadron s;
        s.id = G.uid++;
        s.nat = G.player;
        s.kind = 1;
        s.base = b;
        s.name = std::to_string(k + 1) + " " + sqName(1);
        s.mission = M_CAS;
        G.squads.push_back(s);
      }
    }
  }
  SameLine();
  if (Button("All support ground troops"))
    for (auto& s : G.squads)
      if (s.nat == G.player && s.kind) s.mission = M_CAS;
  tip("Every squadron except fighters bombs whoever your brigades are fighting.");
  if (BeginTable("a", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV,
                 {0, GetContentRegionAvail().y - 26 * S})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Squadron", ImGuiTableColumnFlags_WidthStretch, 1.5f);
    TableSetupColumn("Planes", ImGuiTableColumnFlags_WidthFixed, 48 * S);
    TableSetupColumn("Ready", ImGuiTableColumnFlags_WidthFixed, 60 * S);
    TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    TableSetupColumn("Mission", ImGuiTableColumnFlags_WidthFixed, 135 * S);
    TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    TableHeadersRow();
    for (auto& s : G.squads) {
      if (s.nat != G.player) continue;
      PushID(s.id);
      TableNextRow();
      TableNextColumn();
      if (Selectable(s.name.c_str(), airShow == s.id)) {
        airShow = s.id;
        if (s.base >= 0) focus(W.node[s.base], 4);
      }
      TableNextColumn();
      Text("%.0f", s.planes);
      TableNextColumn();
      bar(s.ready, {.3f, .5f, .66f, 1}, "", 50 * S, 12);
      TableNextColumn();
      if (SmallButton(s.base >= 0 ? W.town[s.base].name.c_str() : "None"))
        tool = T_BASE, toolArg = s.id, tell("Click one of your towns with an air base", false);
      tip("Click to move to another base");
      TableNextColumn();
      SetNextItemWidth(-1);
      static const char* ms[] = {"Stay on the ground", "Patrol the sky", "Support troops", "Strike a target", "Hunt convoys"};
      int m = s.mission;
      if (Combo("##m", &m, ms, 5)) {
        s.mission = (Mission)m;
        if (m == M_STRIKE) tool = T_AIR, toolArg = s.id, airShow = s.id, tell("Click an enemy town to strike", false);
      }
      TableNextColumn();
      if (s.mission == M_STRIKE) {
        if (SmallButton(s.target >= 0 ? W.town[s.target].name.c_str() : "Pick target"))
          tool = T_AIR, toolArg = s.id, airShow = s.id, tell("Click an enemy town to strike", false);
      }
      PopID();
    }
    EndTable();
  }
  TextDisabled("Select a squadron to see its reach on the map.");
  End();
}
static int stW = 0, stN = 4, stAim = 0;
static const int AIMS[] = {-1, 100, B_AIRBASE, B_FACTORY, B_DEPOT, B_RAIL, B_FORT};
static V2 askAt;
static int askFoe = -1;
static void doStrike(V2 p) {
  if (strikeFoe(G.player, p) < 0) {
    int c = W.cell(p), o = c >= 0 && G.own[c] != SEA ? G.own[c] : -1;
    if (o >= 0 && o != G.player && !canHit(G.player, o)) {
      if (allied(G.player, o))
        tell(G.nat[o].name + " is your ally");
      else if (pacted(G.player, o))
        tell("A truce or pact with " + G.nat[o].name + " still holds");
      else
        askAt = p, askFoe = o;
      return;
    }
  }
  string e = strike(G.player, stW, stW == 0 ? std::min(stN, 20) : stN, p, AIMS[stAim]);
  if (e.empty())
    tell(stW == 0 ? "Aircraft are on their way" : string(strikeName(stW)) + " launched", false);
  else
    tell(e);
}
static void armStrike() {
  open("Strikes");
  tool = T_STRIKE;
}
static void strikeWin() {
  if (!begin("Strikes", 430, 510)) {
    if (!on("Strikes") && tool == T_STRIKE) tool = T_NONE;
    return;
  }
  auto& n = me();
  bool any = false;
  head("Choose a weapon");
  for (int w = 0; w < STRIKES; w++) {
    if (!strikeOK(w) || (w == 5 && n.nuke < 1 && !G.freeAll)) continue;
    any = true;
    PushID(w);
    auto p = GetCursorPos();
    if (Selectable("##w", stW == w, 0, {0, 40 * S})) stW = w;
    SetCursorPos({p.x + 6 * S, p.y + 1 * S});
    PushFont(fHead, 17 * S);
    TextUnformatted(strikeName(w));
    PopFont();
    int rd = 0;
    if (w == 0)
      for (auto& q : G.squads) rd += q.nat == G.player && q.kind && q.ready >= .5f && q.planes >= 2;
    float have = w ? n.stock[strikeDef(w).eq] : (float)rd;
    SetCursorPos({p.x + 180 * S, p.y + 1 * S});
    TextColored(have >= 1 ? cGood : cBad, w ? "%.0f ready" : "%.0f squadrons ready", std::floor(have));
    SetCursorPos({p.x + 6 * S, p.y + 20 * S});
    if (w == 0)
      TextDisabled("reach depends on the aircraft");
    else {
      int fac = 0;
      for (auto& l : n.lines)
        if (l.eq == strikeDef(w).eq) fac = l.fac;
      TextDisabled("%.0f km   %d %s building them", strikeRange(w), fac, fac == 1 ? "factory" : "factories");
    }
    SetCursorPos({p.x, p.y + 45 * S});
    PopID();
  }
  if (!any) {
    TextDisabled("Nobody has bombers or rockets yet.");
    End();
    return;
  }
  if (!strikeOK(stW)) stW = 0;
  PushTextWrapPos();
  TextDisabled("%s", strikeDef(stW).what);
  PopTextWrapPos();
  if (stW == 5 && Button("Open the war room")) open("Nuclear war room");
  if (stW) {
    auto e = strikeDef(stW).eq;
    int used = 0;
    Line* l = nullptr;
    for (auto& x : n.lines) {
      used += x.fac;
      if (x.eq == e) l = &x;
    }
    Text("Factories");
    SameLine();
    if (SmallButton(" - ") && l) l->fac = std::max(0, l->fac - 1);
    SameLine();
    Text("%d", l ? l->fac : 0);
    SameLine();
    if (SmallButton(" + ")) {
      if (used >= n.facs)
        tell("Every factory is busy. Take some off another line in Production.");
      else {
        if (!l) {
          Line x;
          x.eq = (uint8_t)e;
          x.fac = 0;
          n.lines.push_back(x);
          l = &n.lines.back();
        }
        l->fac++;
      }
    }
    SameLine();
    TextDisabled("%d free, one makes one every %.1f days", std::max(0, n.facs - used), EQ[e].days);
  }
  head("Send");
  SetNextItemWidth(220 * S);
  int cap = stW == 0 ? 20 : stW == 1 ? 60 : 40;
  stN = clampv(stN, 1, cap);
  SliderInt(stW == 0 ? "Squadrons" : "How many", &stN, 1, cap);
  static const char* an[] = {"Whatever is there", "Troops", "Air base and planes", "Factories", "Supply depot",
                             "Air defence",       "Forts"};
  SetNextItemWidth(220 * S);
  Combo("Aim for", &stAim, an, 7);
  bool a = tool == T_STRIKE;
  PushStyleColor(ImGuiCol_Button, a ? ImVec4(.62f, .22f, .17f, 1) : ImVec4(.42f, .14f, .12f, 1));
  PushStyleColor(ImGuiCol_ButtonHovered, {.62f, .22f, .17f, 1});
  if (Button(a ? "Click a target on the map (right-click to stop)###go" : "Pick a target###go", {-1, 32 * S}))
    tool = a ? T_NONE : T_STRIKE;
  PopStyleColor(2);
  TextDisabled("You can hit countries you aren't at war with. They will probably hit back.");
  TextDisabled("Air defence near the target shoots some of them down.");
  End();
}
static void strikeAsk() {
  if (askFoe < 0) return;
  int o = askFoe;
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, d.y * .32f}, ImGuiCond_Always, {.5f, 0});
  SetNextWindowSize({430 * S, 0});
  PushFont(fHead, 0);
  Begin("This is not a war yet", nullptr,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
  PopFont();
  flagName(o, 34);
  PushTextWrapPos();
  TextUnformatted(
      "You aren't fighting them. Hit them now and the two of you start trading strikes: missiles and air raids both ways, with "
      "no "
      "armies crossing the border. It can burn out in a few weeks, or it can become a war.");
  TextDisabled(canReach(o, G.player) ? "They have the weapons to reach you."
                                     : "They don't seem to have anything that can reach you.");
  PopTextWrapPos();
  if (Button("Hit them")) {
    string e = startClash(G.player, o);
    res(e);
    view::refreshColours();
    askFoe = -1;
    if (e.empty()) doStrike(askAt);
  }
  SameLine();
  if (Button("Not now")) askFoe = -1;
  End();
}
static void drawAim() {
  if (tool != T_STRIKE || !playing() || GetIO().WantCaptureMouse) return;
  auto* d = GetForegroundDrawList();
  ImVec2 m = GetIO().MousePos;
  V2 w = view::unproject({m.x, m.y}), from;
  bool foe = strikeFoe(G.player, w) >= 0, ok = false, cold = false;
  if (int c = W.cell(w); !foe && c >= 0 && G.own[c] != SEA && G.own[c] != G.player && !friendly(G.player, G.own[c]))
    foe = cold = true;
  vector<int> ids;
  if (stW == 0) {
    ok = raidReady(G.player, w, &ids) > 0;
    for (auto& q : G.squads)
      if (ok && q.id == ids[0]) from = W.node[q.base];
  } else
    ok = strikeFrom(G.player, stW, w, from);
  ImU32 c = foe && ok ? IM_COL32(255, 120, 90, 255) : IM_COL32(175, 180, 186, 230);
  if (ok) {
    V2 a = view::project(from);
    d->AddLine({a.x, a.y}, m, (c & 0x00ffffff) | 0x90000000, 1.5f * S);
    d->AddCircle({a.x, a.y}, 6 * S, c, 0, 1.5f * S);
  }
  float r = std::max(10 * S, (stW == 0 ? 1.1f : .6f) * cam.z);
  d->AddCircle(m, r, c, 40, 2 * S);
  for (int i = 0; i < 4; i++) {
    float x = std::cos(i * 1.5708f), y = std::sin(i * 1.5708f);
    d->AddLine({m.x + x * r * .7f, m.y + y * r * .7f}, {m.x + x * r * 1.35f, m.y + y * r * 1.35f}, c, 2 * S);
  }
  string t = !foe       ? "Not at war here"
             : !ok      ? "Out of range"
             : cold     ? "Not at war. This would start trading strikes"
             : stW == 0 ? std::to_string(std::min((int)ids.size(), stN)) + " squadrons can fly"
                        : std::to_string(stN) + " " + strikeName(stW);
  ImVec2 at = {m.x + r + 12 * S, m.y - 8 * S}, sz = fHead->CalcTextSizeA(15 * S, 1e9f, 0, t.c_str());
  d->AddRectFilled({at.x - 6 * S, at.y - 3 * S}, {at.x + sz.x + 6 * S, at.y + sz.y + 3 * S}, IM_COL32(10, 12, 16, 215));
  outText(d, fHead, 15 * S, {m.x + r + 10 * S, m.y - 8 * S}, c, t.c_str());
}
/* ---------- the sea ---------- */
static bool landEscort = true;
static void armLanding() {
  open("Navy");
  tool = T_LAND;
  tell("Click a town on an enemy coast", false);
}
static void landAt(int t) {
  vector<int> ids;
  for (int i : sel)
    if (auto* u = unitById(i); u && u->nat == G.player) ids.push_back(i);
  if (ids.empty()) {  // nobody picked: the freshest brigades with a way to a port, closest first
    vector<std::pair<float, int>> l;
    for (auto& u : G.units)
      if (u.nat == G.player && !u.dead && !u.fight && u.e < 0 && u.a < W.NT && u.org > .6f && !embarked(u.id))
        l.push_back({len(u.p - W.node[t]) * (2 - u.org), u.id});
    std::sort(l.begin(), l.end());
    int k = std::min(6, seaLift(G.player) - liftUsed(G.player));
    for (int i = 0; i < k && i < (int)l.size(); i++) ids.push_back(l[i].second);
  }
  size_t had = G.landings.size();
  string e = planLanding(G.player, ids, t, landEscort);
  if (!e.empty() || G.landings.size() == had) {
    tell(e.empty() ? "Nobody can go" : e);
    return;
  }
  auto& L = G.landings.back();
  tell(std::to_string(L.units.size()) + " brigades will load at " + W.town[L.port].name + " and land at " + W.town[t].name +
           (L.units.size() < ids.size() ? ". No room for the rest" : ""),
       false);
  tool = T_NONE;
  open("Navy");
}
static void sendFleets(V2 w, int t) {
  int ok = 0;
  string e;
  if (t >= 0 && atWar(G.player, hold(t)) && W.link[t].size()) {
    for (int i : selFleet)
      if (auto* f = fleetById(i))
        if (f->nat == G.player) f->job = J_SHELL, f->target = t, f->rest = false, f->escort = 0, ok++;
    if (ok) tell("Sailing to shell " + W.town[t].name, false);
    return;
  }
  if (t >= 0 && W.link[t].size() && friendly(G.player, hold(t))) w = offshore(t);
  int k = 0;
  for (int i : selFleet)
    if (auto* f = fleetById(i))
      if (f->nat == G.player) {
        V2 p = w + V2{(k % 3) * .7f, (k / 3) * .6f};
        k++;
        string x = orderFleet(*f, p);
        if (!x.empty()) x = orderFleet(*f, w);
        if (x.empty())
          f->job = J_MANUAL, f->target = -1, f->rest = false, f->escort = 0, ok++;
        else
          e = x;
      }
  if (ok)
    G.booms.push_back({w, .5f, 3});
  else if (!e.empty())
    tell(e);
}
static const char* JOBS[] = {"Admirals decide",  "Your orders",     "Guard home waters",
                             "Hunt enemy ships", "Blockade a port", "Shell a coast"};
static void setJob(int id, int j) {
  auto* f = fleetById(id);
  if (!f) return;
  if (j == J_BLOCKADE || j == J_SHELL) {
    selFleet = {id};
    tool = T_FLEET;
    toolArg = j;
    tell("Click an enemy port", false);
    return;
  }
  f->job = (FleetJob)j;
  f->target = -1;
}
static void navyWin() {
  if (!begin("Navy", 560, 520)) {
    if (!on("Navy") && (tool == T_LAND || tool == T_FLEET)) tool = T_NONE;
    return;
  }
  auto& n = me();
  int fl = 0;
  for (auto& f : G.fleets) fl += f.nat == G.player;
  Text("%.0f warships in %d fleets", n.navy, fl);
  SameLine();
  TextDisabled("   can carry %d brigades, %d in use", seaLift(G.player), liftUsed(G.player));
  int used = 0;
  Line* l = nullptr;
  for (auto& x : n.lines) {
    used += x.fac;
    if (x.eq == SHIP) l = &x;
  }
  AlignTextToFramePadding();
  Text("Shipyards");
  SameLine();
  if (SmallButton(" - ") && l) l->fac = std::max(0, l->fac - 1);
  SameLine();
  Text("%d", l ? l->fac : 0);
  SameLine();
  if (SmallButton(" + ")) {
    if (used >= n.facs)
      tell("Every factory is busy. Take some off another line in Production.");
    else {
      if (!l) {
        Line x;
        x.eq = SHIP;
        x.fac = 0;
        n.lines.push_back(x);
        l = &n.lines.back();
      }
      l->fac++;
    }
  }
  SameLine();
  float rate = l && l->fac ? EQ[SHIP].days / (l->fac * std::max(.2f, l->eff)) : 0;
  if (rate > 0)
    TextDisabled("%d factories free, a new ship every %.0f days", std::max(0, n.facs - used), rate);
  else
    TextDisabled("%d factories free, no ships being built", std::max(0, n.facs - used));
  if (n.block > .05f) TextColored(cBad, "Enemy fleets have closed %.0f%% of your ports. Trade is suffering.", n.block * 100);
  if (BeginTable("f", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV, {0, 210 * S})) {
    TableSetupScrollFreeze(0, 1);
    TableSetupColumn("Fleet", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    TableSetupColumn("Ships", ImGuiTableColumnFlags_WidthFixed, 42 * S);
    TableSetupColumn("Ready", ImGuiTableColumnFlags_WidthFixed, 58 * S);
    TableSetupColumn("Orders", ImGuiTableColumnFlags_WidthFixed, 150 * S);
    TableSetupColumn("Doing", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    TableHeadersRow();
    for (auto& f : G.fleets) {
      if (f.nat != G.player) continue;
      PushID(f.id);
      TableNextRow();
      TableNextColumn();
      if (Selectable(f.name.c_str(), selFleet.count(f.id) > 0)) {
        if (!GetIO().KeyShift) selFleet.clear();
        sel.clear();
        selFleet.insert(f.id);
        focus(f.p, std::max(cam.z, 5.f));
      }
      TableNextColumn();
      Text("%.0f", std::max(1.f, f.ships));
      TableNextColumn();
      TextColored(heat(f.org), "%.0f%%", f.org * 100);
      TableNextColumn();
      SetNextItemWidth(-1);
      int j = f.job;
      if (Combo("##j", &j, JOBS, 6)) setJob(f.id, j);
      TableNextColumn();
      string d = f.fight         ? "In battle"
                 : f.rest        ? "Refitting"
                 : f.escort      ? "Covering a landing"
                 : f.target >= 0 ? (f.moving           ? "Sailing to "
                                    : f.job == J_SHELL ? "Shelling "
                                                       : "Blockading ") +
                                       W.town[f.target].name
                 : f.moving      ? "At sea"
                                 : "Waiting";
      if (f.fight)
        TextColored(cBad, "%s", d.c_str());
      else
        TextDisabled("%s", d.c_str());
      PopID();
    }
    EndTable();
  }
  head("Landings");
  bool a = tool == T_LAND;
  PushStyleColor(ImGuiCol_Button, a ? ImVec4(.16f, .42f, .56f, 1) : ImVec4(.13f, .30f, .41f, 1));
  PushStyleColor(ImGuiCol_ButtonHovered, {.18f, .46f, .60f, 1});
  int own = 0;
  for (int i : sel)
    if (auto* u = unitById(i)) own += u->nat == G.player;
  string lb = a          ? "Click a town on an enemy coast (right-click to stop)"
              : !own     ? "Plan a landing"
              : own == 1 ? "Plan a landing with the brigade you selected"
                         : "Plan a landing with the " + std::to_string(own) + " brigades you selected";
  if (Button((lb + "###land").c_str(), {-1, 32 * S})) tool = a ? T_NONE : T_LAND;
  PopStyleColor(2);
  tip("Select brigades first, or let your staff pick the closest fresh ones.");
  Checkbox("Send fleets to cover it", &landEscort);
  tip("The nearest fleets sail ahead, sink what they can, and shell the beach.");
  int k = 0;
  for (auto& L : G.landings) {
    if (L.nat != G.player) continue;
    k++;
    PushID(L.id);
    AlignTextToFramePadding();
    Text("%d brigades: %s to %s", (int)L.units.size(), W.town[L.port].name.c_str(), W.town[L.town].name.c_str());
    SameLine();
    if (SmallButton("Show")) focus(W.node[L.town], 9);
    SameLine();
    if (SmallButton("Call off")) {
      endLanding(L.id, true);
      PopID();
      break;
    }
    int cov = 0;
    for (auto& f : G.fleets) cov += f.escort == L.id;
    TextDisabled("%s%s",
                 L.phase == 0   ? "Marching to the port"
                 : L.phase == 1 ? (L.done < 1 ? "Loading" : "Loaded, waiting for the fleet to clear the way")
                                : "At sea or on the beach",
                 cov ? (", " + std::to_string(cov) + (cov == 1 ? " fleet covering" : " fleets covering")).c_str() : "");
    PopID();
  }
  if (!k) {
    PushTextWrapPos();
    TextDisabled(inWar(G.player) ? "None under way. Beaches are hard to take: bring engineers or special forces, shell the town "
                                   "first, and pick somewhere lightly held."
                                 : "You can only land on the coast of someone you are at war with.");
    PopTextWrapPos();
  }
  End();
}
static void fleetPanel() {
  for (auto it = selFleet.begin(); it != selFleet.end();)
    if (!fleetById(*it))
      it = selFleet.erase(it);
    else
      ++it;
  if (selFleet.empty() || !sel.empty() || hidden) return;
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, d.y - 12 * S}, ImGuiCond_Always, {.5f, 1});
  SetNextWindowSize({560 * S, 0});
  Begin("##fleet", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
  auto& f = *fleetById(*selFleet.begin());
  float ships = 0, org = 0;
  for (int i : selFleet) ships += fleetById(i)->ships, org += fleetById(i)->org * fleetById(i)->ships;
  auto p = GetCursorScreenPos();
  auto* L = GetWindowDrawList();
  ImVec2 q = {p.x + 58 * S, p.y + 38 * S};
  L->AddRectFilled(p, q, sideCol(f.nat, 1));
  natoIcon(L, p, q, 99, IM_COL32(12, 14, 18, 255), 2 * S);
  L->AddRect(p, q, IM_COL32(12, 14, 18, 255), 0, 0, 2);
  Dummy({58 * S, 38 * S});
  SameLine(0, 12 * S);
  BeginGroup();
  PushFont(fHead, 20 * S);
  if (selFleet.size() == 1)
    TextUnformatted(f.name.c_str());
  else
    Text("%d fleets selected", (int)selFleet.size());
  PopFont();
  TextDisabled("%s, %.0f warships", G.nat[f.nat].name.c_str(), std::max(1.f, ships));
  EndGroup();
  char b[64];
  snprintf(b, 64, "Readiness %.0f%%", org / std::max(.1f, ships) * 100);
  bar(org / std::max(.1f, ships), {.30f, .55f, .34f, 1}, b);
  tip("Drops in battle and comes back while the ships lie at one of your ports.");
  if (f.nat == G.player) {
    TextDisabled("Right-click the sea to sail there, or an enemy port to shell it.");
    for (int j = 0; j < 6; j++) {
      if (j == 1) continue;
      if (j && j != 4) SameLine();
      bool all = true;
      for (int i : selFleet) all &= fleetById(i)->job == j;
      if (all) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
      if (Button(JOBS[j])) {
        if (j == J_BLOCKADE || j == J_SHELL)
          tool = T_FLEET, toolArg = j, tell("Click an enemy port", false);
        else
          for (int i : selFleet) setJob(i, j);
      }
      if (all) PopStyleColor();
    }
    SameLine();
    if (Button("Split"))
      for (int i : vector<int>(selFleet.begin(), selFleet.end())) splitFleet(i);
    if (selFleet.size() > 1) {
      SameLine();
      if (Button("Merge")) mergeFleets(vector<int>(selFleet.begin(), selFleet.end()));
      tip("They need to be close together.");
    }
  } else if (playing() && canHit(G.player, f.nat) && Button("Strike them"))
    armStrike();
  End();
}

/* ---------- map layers ---------- */
static vector<LayerKey> layKey;
static void setLayer(int l) {
  layer = l;
  layerDirty = true;
  if (l < 0)
    style.mode = 0;
  else
    overlay = 0;
}
static void stepLayer(int d) {
  int l = layer + d;
  setLayer(l >= LAYERN ? -1 : l < -1 ? LAYERN - 1 : l);
}
void showLayer(int l) { setLayer(l); }
void newsStyle(bool on_) { newsLook = on_; }
bool bare = false;
extern bool newsTour;
void clean() { bare = hidden = true, newsTour = false; }
static int layerFor() {
  return likeWho >= 0 && likeWho < (int)G.nat.size() && G.nat[likeWho].alive ? likeWho : G.player >= 0 ? G.player : 0;
}
static void pickForm();
static void refreshLayer(float dt) {
  crimeMap = layer == L_CRIME;
  if (layer == L_FORM && shownForm.towns.empty()) pickForm();
  static float t = 0;
  static int tick = -1;
  t -= dt;
  if (layer < 0) return;
  if (style.mode < 4 && !layerDirty) {  // someone picked an ordinary view
    layer = -1;
    return;
  }
  if (!layerDirty && (t > 0 || tick == G.tick)) return;
  t = 1.5f;
  tick = G.tick;
  layerDirty = false;
  vector<std::array<float, 3>> c;
  bool town = layerColours(layer, layerFor(), c, layKey);
  view::setLayer(town, c);
  style.mode = town ? 5 : 4;
}
static void layerMenu() {
  if (MenuItem("None", nullptr, layer < 0)) setLayer(-1);
  Separator();
  for (int i = 0; i < LAYERN; i++) {
    if (MenuItem(LAYER[i].name, nullptr, layer == i)) setLayer(i);
    tip(LAYER[i].what);
  }
  Separator();
  TextDisabled("N steps through them");
}
static void layerPanel() {
  if (layer < 0) return;
  auto d = GetIO().DisplaySize;
  if (layer != L_NEWS) {
    SetNextWindowPos({12 * S, 70 * S}, ImGuiCond_Always);
    SetNextWindowBgAlpha(.86f);
    SetNextWindowSizeConstraints({225 * S, 0}, {300 * S, d.y - 330 * S});
    Begin("##layer", nullptr,
          ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
              ImGuiWindowFlags_AlwaysAutoResize);
    if (ArrowButton("##b", ImGuiDir_Left)) stepLayer(-1);
    SameLine();
    if (ArrowButton("##f", ImGuiDir_Right)) stepLayer(1);
    if (layer >= 0) {
      SameLine();
      PushFont(fHead, 18 * S);
      TextUnformatted(LAYER[layer].name);
      PopFont();
      SameLine(std::max(GetWindowWidth() - 30 * S, GetItemRectSize().x + 80 * S));
      if (SmallButton("x")) setLayer(-1);
    }
    if (layer >= 0) {
      PushTextWrapPos(285 * S);
      if (layer == L_LIKES) {
        int w = layerFor();
        flagName(w, 22);
      }
      TextDisabled("%s", LAYER[layer].what);
      PopTextWrapPos();
      auto* L = GetWindowDrawList();
      size_t k = 0;
      for (auto& e : layKey) {
        if (k++ > 21) {
          TextDisabled("and %d more", (int)(layKey.size() - 22));
          break;
        }
        auto p = GetCursorScreenPos();
        float h = GetTextLineHeight();
        L->AddRectFilled({p.x, p.y + 2 * S}, {p.x + 20 * S, p.y + h - 1 * S},
                         ColorConvertFloat4ToU32({e.c[0], e.c[1], e.c[2], 1}), 2 * S);
        Dummy({22 * S, h});
        SameLine();
        TextUnformatted(e.name.c_str());
        if (e.n > 0) {
          SameLine();
          TextDisabled("%d", e.n);
        }
      }
    }
    End();
  }
  if (layer < 0 || GetIO().WantCaptureMouse || chipHover >= 0 || fleetHover >= 0 || battleHover >= 0) return;
  ImVec2 m = GetIO().MousePos;
  int c = W.cell(view::unproject({m.x, m.y}));
  if (c < 0 || G.own[c] == SEA || W.area[c] == SEA) return;
  int n = G.own[c], t = W.area[c];
  if (BeginTooltip()) {
    flagName(n, 22);
    string s = layerText(layer, n, t, layerFor());
    if (LAYER[layer].town) TextDisabled("%s", W.town[t].name.c_str());
    if (!s.empty()) TextUnformatted(s.c_str());
    EndTooltip();
  }
}
static void logWin() {
  if (!begin("Logistics", 440, 460)) return;
  auto& n = me();
  int dep = 0, conv = 0, low = 0, cut = 0;
  for (auto& s : G.ts) dep += s.hold == G.player && s.b[B_DEPOT];
  for (auto& c : G.convoys) conv += c.nat == G.player;
  for (auto& u : G.units)
    if (u.nat == G.player) low += u.sup < .35f, cut += u.cutoff;
  if (BeginTable("s", 2)) {
    row("Shells in store", num(n.stock[SHELL]), n.stock[SHELL] < n.want[SHELL] * .2f ? cBad : cGood);
    row("Trucks in store", num(n.stock[TRUCK]));
    row("Depots", std::to_string(dep));
    row("Convoys on the road", std::to_string(conv));
    row("Brigades low on supplies", std::to_string(low), low ? cBad : cGood);
    row("Brigades cut off", std::to_string(cut), cut ? cBad : cGood);
    EndTable();
  }
  Checkbox("Show supply lines on the map", &style.supply);
  PushTextWrapPos();
  TextDisabled(
      "Shells leave the factories, travel by rail and road to a depot, and go on by truck to each brigade. Take or bomb a town "
      "on the way and everything behind it goes hungry.");
  PopTextWrapPos();
  if (Button("Build a depot")) {
    open("Construction");
    tool = T_BUILD;
    toolArg = B_DEPOT;
  }
  head("Needs attention");
  BeginChild("l");
  vector<Unit*> l;
  for (auto& u : G.units)
    if (u.nat == G.player && !u.dead && (u.sup < .5f || u.cutoff)) l.push_back(&u);
  std::sort(l.begin(), l.end(), [](Unit* a, Unit* b) { return a->sup < b->sup; });
  if (l.empty()) TextDisabled("Every brigade is supplied.");
  for (size_t i = 0; i < l.size() && i < 60; i++) {
    auto& u = *l[i];
    PushID(u.id);
    if (Selectable(u.name.c_str())) sel = {u.id}, focus(u.p, 16);
    SameLine(250 * S);
    TextColored(heat(u.sup), "%.0f%%", u.sup * 100);
    SameLine(300 * S);
    if (u.cutoff)
      TextColored(cBad, "Cut off");
    else
      TextDisabled("%.0f km", u.supKm);
    PopID();
  }
  EndChild();
  End();
}
#include "staffui.inl"
static void prodWin() {
  if (!begin("Production", 600, 500)) return;
  staffLine(SF_ARMS);
  auto& n = me();
  int used = 0;
  for (auto& l : n.lines) used += l.fac;
  Text("Factories");
  SameLine();
  TextColored(used < n.facs ? cGold : cGood, "%d of %d busy", used, n.facs);
  SameLine();
  TextDisabled("   steel use %.1f a day, store %s", n.steelUse, num(n.steel).c_str());
  SameLine();
  if (SmallButton("Build more")) open("Construction"), tool = T_BUILD, toolArg = B_FACTORY;
  if (BeginTable("p", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
    TableSetupColumn("Item", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    TableSetupColumn("Factories", ImGuiTableColumnFlags_WidthFixed, 110 * S);
    TableSetupColumn("Made a day");
    TableSetupColumn("Used a day");
    TableSetupColumn("In store");
    TableSetupColumn("Want in store");
    TableHeadersRow();
    for (int i = 0; i < EQN; i++) {
      if (!eqOK(i) || (i == NUKE && n.nuke < 1)) continue;
      Line* l = nullptr;
      for (auto& x : n.lines)
        if (x.eq == i) l = &x;
      PushID(i);
      TableNextRow();
      TableNextColumn();
      TextUnformatted(eqName(i));
      char tt[200];
      snprintf(tt, 200, "%s\nOne factory makes one in %.2f days for %.1f steel.", EQ[i].use, EQ[i].days, EQ[i].steel);
      tip(tt);
      TableNextColumn();
      int st = GetIO().KeyShift ? 5 : 1;
      if (SmallButton(" - ") && l) l->fac = std::max(0, l->fac - st);
      SameLine();
      Text("%2d", l ? l->fac : 0);
      SameLine();
      if (SmallButton(" + ")) {
        int fr = n.facs - used;
        if (fr <= 0)
          tell("Every factory is busy. Take some off another line.");
        else {
          if (!l) {
            Line x;
            x.eq = (uint8_t)i;
            x.fac = 0;
            n.lines.push_back(x);
            l = &n.lines.back();
          }
          int a = std::min(st, fr);
          l->fac += a;
          used += a;
        }
      }
      if (l && l->fac) {
        SameLine();
        TextDisabled("%.0f%%", l->eff * 100);
        tip("Workers get faster the longer a line runs.");
      }
      TableNextColumn();
      if (n.made[i] > .004f)
        Text("%s", n.made[i] < 1 ? (std::to_string(int(n.made[i] * 100) / 100.f)).substr(0, 4).c_str() : num(n.made[i]).c_str());
      else
        TextDisabled("0");
      TableNextColumn();
      TextDisabled("%s", num(n.used[i] * .1f).c_str());
      TableNextColumn();
      float v = i == SHIP ? n.navy : n.stock[i], w = n.want[i];
      TextColored(w > 0 ? heat(v / w) : cDim, "%s", num(v).c_str());
      TableNextColumn();
      TextDisabled("%s", w > 0 ? num(w).c_str() : "");
      PopID();
    }
    EndTable();
  }
  TextDisabled("Hold Shift to move five factories at once.");
  End();
}
static void resWin() {
  if (!begin("Resources", 420, 430)) return;
  auto& n = me();
  static float q[3] = {20, 20, 2000};
  static const char* nm[] = {"Oil", "Steel", "Shells"};
  float st[3] = {n.oil, n.steel, n.stock[SHELL]}, in[3] = {n.oilDay, n.steelDay, n.made[SHELL]},
        ut[3] = {n.oilUse, n.steelUse, n.used[SHELL] * .1f};
  for (int i = 0; i < 3; i++) {
    PushID(i);
    head(nm[i]);
    Text("In store %s", num(st[i]).c_str());
    SameLine(170 * S);
    float net = in[i] - ut[i];
    TextColored(net >= 0 ? cGood : cBad, "%s%s a day", net >= 0 ? "+" : "", num(net).c_str());
    SameLine(290 * S);
    TextDisabled("price %.2f", G.price[i]);
    SetNextItemWidth(140 * S);
    InputFloat("##q", &q[i], 0, 0, "%.0f");
    q[i] = std::max(0.f, q[i]);
    SameLine();
    if (Button("Buy")) res(trade(G.player, i, q[i]), "Bought");
    SameLine();
    if (Button("Sell")) res(trade(G.player, i, -q[i]), "Sold");
    SameLine();
    if (i < 2 && Button("Show on map")) overlay = overlay == i + 1 ? 0 : i + 1;
    PopID();
  }
  head("Biggest producers");
  static vector<std::pair<float, int>> oil, steel;
  static int dd = -1;
  if (dd != G.day()) {
    dd = G.day();
    oil.clear();
    steel.clear();
    for (size_t i = 0; i < G.nat.size(); i++)
      if (G.nat[i].alive) oil.push_back({G.nat[i].oilDay, (int)i}), steel.push_back({G.nat[i].steelDay, (int)i});
    std::sort(oil.rbegin(), oil.rend());
    std::sort(steel.rbegin(), steel.rend());
  }
  if (BeginTable("t", 2)) {
    TableSetupColumn("Oil");
    TableSetupColumn("Steel");
    TableHeadersRow();
    for (int i = 0; i < 5 && i < (int)oil.size(); i++) {
      TableNextRow();
      TableNextColumn();
      Text("%s", G.nat[oil[i].second].name.c_str());
      SameLine();
      TextDisabled("%s", num(oil[i].first).c_str());
      TableNextColumn();
      Text("%s", G.nat[steel[i].second].name.c_str());
      SameLine();
      TextDisabled("%s", num(steel[i].first).c_str());
    }
    EndTable();
  }
  End();
}
#include "moneyui.inl"
static void polWin() {
  if (!begin("Politics", 560, 610)) return;
  auto& n = me();
  Text("%s", IDEO[n.ideo]);
  SameLine(0, 24 * S);
  TextDisabled("Stability");
  SameLine();
  TextColored(heat(n.stab / 100), "%.0f%%", n.stab);
  SameLine(0, 24 * S);
  TextDisabled("Support");
  SameLine();
  TextColored(heat(n.support / 100), "%.0f%%", n.support);
  SameLine(0, 24 * S);
  TextDisabled("War weariness");
  SameLine();
  TextColored(heat(1 - n.tired / 60), "%.0f", n.tired);
  if (BeginTabBar("t")) {
    if (BeginTabItem("People")) {
      for (int i = 0; i < CLSN; i++) {
        Text("%s", CLS[i]);
        SameLine(130 * S);
        char b[16];
        snprintf(b, 16, "%.0f%%", n.happy[i] * 100);
        ImVec4 c = heat(n.happy[i]);
        c.x *= .6f;
        c.y *= .6f;
        c.z *= .6f;
        bar(n.happy[i], c, b);
      }
      head("Powerful figures");
      if (BeginTable("f", 4, ImGuiTableFlags_RowBg)) {
        TableSetupColumn("Name", 0, 1.5f);
        TableSetupColumn("Speaks for");
        TableSetupColumn("Loyalty");
        TableSetupColumn("Wants", 0, 1.7f);
        TableHeadersRow();
        for (auto& f : n.figs) {
          TableNextRow();
          TableNextColumn();
          TextUnformatted(f.name.c_str());
          TextDisabled("%s", ROLE[f.role]);
          TableNextColumn();
          TextUnformatted(CLS[f.cls]);
          TableNextColumn();
          TextColored(heat(f.loyalty), "%.0f%%", f.loyalty * 100);
          TextDisabled("power %.0f%%", f.power * 100);
          TableNextColumn();
          bool ok = n.pol[f.wantPol] == f.wantOpt;
          TextColored(ok ? cGood : cGold, "%s", POL[f.wantPol].opt[f.wantOpt]);
          TextDisabled("%s", POL[f.wantPol].name);
        }
        EndTable();
      }
      EndTabItem();
    }
    if (BeginTabItem("Laws")) {
      if (n.polCd > 0) TextDisabled("Parliament can take up another law in %d days", n.polCd);
      for (int p = 0; p < POLN; p++) {
        PushID(p);
        TextUnformatted(POL[p].name);
        for (int o = 0; o < 3; o++) {
          SameLine(o ? 0 : 150 * S, 10 * S);
          if (!o) SetCursorPosX(150 * S);
          bool a = n.pol[p] == o;
          BeginDisabled(!a && n.polCd > 0 && !G.freeAll);
          if (RadioButton(POL[p].opt[o], a) && !a) setPolicy(G.player, p, o);
          EndDisabled();
          if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            BeginTooltip();
            for (int k = 0; k < CLSN; k++)
              if (std::fabs(POL[p].like[k][o]) > .01f)
                TextColored(POL[p].like[k][o] > 0 ? cGood : cBad, "%s %s", CLS[k],
                            POL[p].like[k][o] > .12f    ? "love it"
                            : POL[p].like[k][o] > 0     ? "like it"
                            : POL[p].like[k][o] < -.12f ? "hate it"
                                                        : "dislike it");
            if (POL[p].money[o] != 0) TextColored(POL[p].money[o] > 0 ? cGood : cBad, "Economy %+.0f%%", POL[p].money[o] * 100);
            if (POL[p].stab[o] != 0) TextColored(POL[p].stab[o] > 0 ? cGood : cBad, "Stability %+.0f", POL[p].stab[o]);
            EndTooltip();
          }
        }
        PopID();
      }
      EndTabItem();
    }
    if (BeginTabItem("Unrest")) {
      vector<std::pair<float, int>> l;
      for (int t = 0; t < W.NT; t++)
        if (hold(t) == G.player) l.push_back({G.ts[t].unrest, t});
      std::sort(l.rbegin(), l.rend());
      if (Button("Show on map")) overlay = overlay == 4 ? 0 : 4;
      SameLine();
      TextDisabled("Towns above 30%% can rise up. Brigades nearby usually stop it.");
      for (size_t i = 0; i < l.size() && i < 16; i++) {
        PushID((int)i);
        if (Selectable(W.town[l[i].second].name.c_str())) focus(W.node[l[i].second], 12), selTown = l[i].second;
        SameLine(200 * S);
        TextColored(heat(1 - l[i].first * 1.8f), "%.0f%%", l[i].first * 100);
        auto& s = G.ts[l[i].second];
        if (s.core != G.player && s.core < G.nat.size()) {
          SameLine(260 * S);
          TextDisabled("sees itself as %s", G.nat[s.core].name.c_str());
        }
        PopID();
      }
      EndTabItem();
    }
    EndTabBar();
  }
  End();
}
static void armStrike();
static void clashCard(Clash& c) {
  int P = G.player, s = c.a == P ? 0 : 1, o = s ? c.a : c.b;
  bool mine = c.a == P || c.b == P;
  PushID(&c);
  if (!mine) {
    flagName(c.a, 20);
    SameLine();
    TextDisabled(" and ");
    SameLine();
    flagName(c.b, 20);
  } else
    TextColored(cGold, "Trading strikes with %s, day %d", G.nat[o].name.c_str(), G.day() - c.since + 1);
  bar(c.heat / 100,
      c.heat > 77   ? ImVec4(.66f, .20f, .15f, 1)
      : c.heat > 49 ? ImVec4(.62f, .36f, .14f, 1)
                    : ImVec4(.45f, .40f, .18f, 1),
      clashStep(c));
  tip("How close this is to a full war. Every hit pushes it up and quiet days bring it down.");
  if (mine) {
    TextDisabled("We have hit them %d times, they have hit us %d times", c.hits[s], c.hits[1 - s]);
    if (Button("Strike now")) armStrike();
    SameLine();
    if (Button("Offer to stop")) res(offerCalm(P, o), "Both sides have stopped"), view::refreshColours();
    tip("They will only agree if they feel things are roughly even, and they like to have the last word.");
    SameLine();
    Checkbox("Always hit back", &c.autoHit);
    tip("Your staff answer every strike in proportion without asking you.");
  } else
    TextDisabled("%d hits and %d hits", c.hits[0], c.hits[1]);
  PopID();
}
static void dipWin() {
  if (!begin("Diplomacy", 540, 620)) return;
  int P = G.player;
  if (dip < 0 || dip >= (int)G.nat.size() || !G.nat[dip].alive) dip = P == 0 ? 1 : 0;
  if (BeginTabBar("d")) {
    if (BeginTabItem("Countries")) {
      SetNextItemWidth(260 * S);
      natCombo("##n", dip);
      SameLine();
      if (Button("Show")) focus(W.node[G.nat[dip].cap], 5);
      auto& o = G.nat[dip];
      flagName(dip, 40);
      SameLine();
      TextDisabled(" %s, %s, mostly %s", KIND[o.kind], IDEO[o.ideo], FAITH[nationFaith(dip)]);
      if (o.lord >= 0) TextColored(cGold, "Puppet of %s", G.nat[o.lord].name.c_str());
      if (o.sponsor >= 0) TextColored(cGold, "Armed and paid by %s", G.nat[o.sponsor].name.c_str());
      if (BeginTable("i", 4)) {
        auto c = [&](const char* k, const string& v) {
          TableNextColumn();
          TextDisabled("%s", k);
          TableNextColumn();
          TextUnformatted(v.c_str());
        };
        TableNextRow();
        c("Army", std::to_string(brigades(dip)) + " brigades");
        c("Strength", num(power(dip)));
        TableNextRow();
        c("Economy", cash(o.gdp));
        c("Air", num(airPower(dip)));
        TableNextRow();
        c("Capital", W.town[o.cap].name);
        c("Stability", num(o.stab) + "%");
        EndTable();
      }
      string al, en;
      for (int j = 0; j < (int)G.nat.size(); j++)
        if (j != dip && G.nat[j].alive) {
          if (allied(dip, j)) al += (al.empty() ? "" : ", ") + G.nat[j].name;
          if (atWar(dip, j)) en += (en.empty() ? "" : ", ") + G.nat[j].name;
        }
      PushTextWrapPos();
      if (!al.empty()) {
        TextDisabled("Allies");
        SameLine();
        TextUnformatted(al.c_str());
      }
      if (!en.empty()) {
        TextColored(cBad, "Fighting");
        SameLine();
        TextUnformatted(en.c_str());
      }
      PopTextWrapPos();
      if (P >= 0 && dip != P) {
        head("How they see you");
        vector<Reason> w;
        float v = opinion(dip, P, &w);
        TextColored(v > 20    ? cGood
                    : v < -20 ? cBad
                              : cGold,
                    "%s",
                    v > 55    ? "Close friends"
                    : v > 20  ? "Friendly"
                    : v > -12 ? "Neutral"
                    : v > -40 ? "Unfriendly"
                              : "Hostile");
        std::sort(w.begin(), w.end(), [](const Reason& a, const Reason& b) { return std::fabs(a.v) > std::fabs(b.v); });
        for (auto& r : w) {
          TextColored(r.v > 0 ? cGood : cBad, r.v > 0 ? "  +" : "  -");
          SameLine();
          TextUnformatted(r.t.c_str());
        }
        if (w.empty()) TextDisabled("They barely think about you.");
        head("What you can do");
        auto act = [&](const char* l, int a, const char* t, const char* ok) {
          if (Button(l)) {
            res(makeDeal(P, dip, a), ok);
            view::refreshColours();
          }
          tip(t);
        };
        bool war = atWar(P, dip);
        if (!war) {
          act(G.trade[P * MAXN + dip] ? "Stop trade" : "Offer trade", 0, "Both sides earn more each day.", "Done");
          SameLine();
          act("Non-aggression", 1, "Neither side may attack for two years.", "Signed");
          SameLine();
          if (!allied(P, dip))
            act("Offer alliance", 2, "You must defend each other.", "You are now allies");
          else
            act(G.nat[dip].lord == P ? "Set free" : "Break alliance", 7,
                "Ends the alliance. If you share a bloc you leave the whole bloc.", "Done");
          {
            bool sn = me().sanction[dip];
            if (Button(sn ? "Lift sanctions" : "Sanctions")) {
              me().sanction[dip] = !sn;
              G.hist[K(P, dip)] = (int8_t)clampv(G.hist[K(P, dip)] + (sn ? 8 : -18), -100, 100);
              if (!sn) G.trade[P * MAXN + dip] = G.trade[dip * MAXN + P] = 0;
              tell(sn ? "Trade is open again" : "All trade with them has stopped", false);
            }
            tip("Stop all trade with them. It hurts them by as much as your economy matters to the world, and it hurts you a "
                "little too.");
            SameLine();
          }
          act("Send envoys", 3, "Costs a day of income. Slowly warms relations.", "Envoys sent");
          SameLine();
          act("Send money", 4, "A fifth of your treasury.", "Money sent");
          SameLine();
          act("Send weapons", 9, "A fifth of your rifles and shells. A militant group you arm becomes yours to sponsor.",
              "Weapons sent");
          act("Build a case for war", 6, "Takes 30 days. The world objects less when you attack.", "Your people have begun");
          SameLine();
          if (auto it = me().claim.find(dip); it != me().claim.end() && it->second <= G.day()) TextColored(cGood, "Case ready");
          if (auto* c = clashOf(P, dip)) {
            NewLine();
            clashCard(*c);
          } else {
            PushStyleColor(ImGuiCol_Button, {.44f, .27f, .10f, 1});
            PushStyleColor(ImGuiCol_ButtonHovered, {.60f, .37f, .14f, 1});
            if (Button("Trade strikes")) {
              string e = startClash(P, dip);
              res(e, "Pick a target");
              view::refreshColours();
              if (e.empty()) armStrike();
            }
            PopStyleColor(2);
            tip("Less than a war. You and they can hit each other with missiles and aircraft, but no army crosses the border and "
                "allies "
                "aren't dragged in. Hit too hard and it turns into the real thing.");
            SameLine();
          }
          PushStyleColor(ImGuiCol_Button, {.42f, .14f, .12f, 1});
          PushStyleColor(ImGuiCol_ButtonHovered, {.58f, .19f, .16f, 1});
          if (Button("Declare war")) OpenPopup("war");
          PopStyleColor(2);
          if (BeginPopup("war")) {
            Text("Go to war with %s?", G.nat[dip].name.c_str());
            auto j = wouldJoin(P, dip);
            float s = power(dip);
            for (int x : j) s += power(x);
            if (j.size()) {
              TextColored(cBad, "%d allies may join them:", (int)j.size());
              string t;
              for (int x : j) t += (t.empty() ? "" : ", ") + G.nat[x].name;
              PushTextWrapPos(320 * S);
              TextUnformatted(t.c_str());
              PopTextWrapPos();
            }
            Text("Your strength %s, theirs up to %s", num(power(P)).c_str(), num(s).c_str());
            if (Button("Declare war")) {
              string e = declareWar(P, dip);
              res(e);
              view::refreshColours();
              CloseCurrentPopup();
            }
            SameLine();
            if (Button("Not now")) CloseCurrentPopup();
            EndPopup();
          }
        } else
          TextColored(cBad, "You are at war. See the Wars tab.");
      }
      EndTabItem();
    }
    if (BeginTabItem("Wars", nullptr, 0)) {
      if (G.wars.empty() && G.clashes.empty()) TextDisabled("The world is at peace.");
      if (G.clashes.size()) {
        head("Trading strikes, short of war");
        for (size_t i = 0; i < G.clashes.size(); i++) {
          clashCard(G.clashes[i]);
          Spacing();
        }
      }
      static int terms = 0;
      for (size_t i = 0; i < G.wars.size(); i++) {
        War w = G.wars[i];
        PushID(w.id);
        bool A = std::count(w.A.begin(), w.A.end(), P) > 0, Bs = std::count(w.B.begin(), w.B.end(), P) > 0;
        head(w.name.c_str());
        auto side = [&](const vector<int>& s, bool en) {
          float dead = 0;
          for (int n : s) {
            auto it = w.dead.find(n);
            if (it != w.dead.end()) dead += it->second;
          }
          int k = 0;
          for (int n : s) {
            if (k++ && k <= 5) SameLine();
            if (k <= 5) flagName(n, 18);
          }
          if (k > 5) {
            SameLine();
            TextDisabled("+%d more", k - 5);
          }
          SameLine();
          TextColored(en ? cBad : cDim, "  %s lost", num(dead).c_str());
        };
        side(w.A, Bs);
        side(w.B, A);
        float sc = warScore(w, !Bs);
        char b[64];
        snprintf(b, 64, "%s %+.0f", A || Bs ? "Going for you" : "Attacker ahead by", sc);
        bar(.5f + sc / 200, sc > 0 ? ImVec4(.26f, .47f, .30f, 1) : ImVec4(.52f, .22f, .19f, 1), b);
        if (A || Bs) {
          bool lead = (A ? w.A[0] : w.B[0]) == P;
          static const char* tn[] = {"Go back to the old borders", "Keep what you hold", "Make them a puppet",
                                     "Let them keep what they took"};
          SetNextItemWidth(240 * S);
          Combo("##t", &terms, tn, 4);
          SameLine();
          string why;
          bool yes = wouldAccept(w, P, (Terms)terms, &why);
          BeginDisabled(!lead);
          if (Button("Offer peace")) {
            res(offerPeace(P, w.id, (Terms)terms), "Peace signed");
            view::refreshColours();
          }
          EndDisabled();
          if (!lead) {
            SameLine();
            TextDisabled("%s leads your side", G.nat[A ? w.A[0] : w.B[0]].name.c_str());
          } else
            TextColored(yes ? cGood : cDim, "%s", yes ? "They would accept" : why.c_str());
          static int ally = -1;
          SetNextItemWidth(200 * S);
          if (ally >= 0 && !allied(P, ally)) ally = -1;
          if (BeginCombo("##a", ally >= 0 ? G.nat[ally].name.c_str() : "Pick an ally")) {
            for (int j = 0; j < (int)G.nat.size(); j++)
              if (j != P && G.nat[j].alive && allied(P, j) && !std::count(w.A.begin(), w.A.end(), j) &&
                  !std::count(w.B.begin(), w.B.end(), j))
                if (Selectable(G.nat[j].name.c_str())) ally = j;
            EndCombo();
          }
          SameLine();
          if (Button("Call to war") && ally >= 0) {
            res(callAlly(P, ally, w.id), "They are in");
            view::refreshColours();
          }
        }
        PopID();
      }
      EndTabItem();
    }
    if (BeginTabItem("Trade blocs")) {
      static char nm[40] = "";
      static int who = -1;
      if (Button("Show them on the map")) setLayer(L_TRADE);
      for (int i = 0; i < (int)G.tblocs.size(); i++) {
        auto& b = G.tblocs[i];
        PushID(i);
        head(b.name.c_str());
        PushTextWrapPos();
        string t;
        for (int m : b.m) t += (t.empty() ? "" : ", ") + G.nat[m].name;
        TextUnformatted(t.c_str());
        PopTextWrapPos();
        if (P >= 0) {
          if (std::count(b.m.begin(), b.m.end(), P)) {
            if (Button("Leave")) {
              leaveMarket(P, i);
              layerDirty = true;
              PopID();
              break;
            }
            SameLine();
            if (dip >= 0 && dip != P && Button(("Invite " + G.nat[dip].name).c_str()))
              res(inviteMarket(P, i, dip), "They joined"), layerDirty = true;
            tip("Invites the country picked in the Countries tab.");
          } else if (Button("Ask to join"))
            res(joinMarket(P, i), "You are in"), layerDirty = true;
        }
        PopID();
      }
      if (P >= 0) {
        head("Start your own");
        SetNextItemWidth(200 * S);
        InputTextWithHint("##nm", "Name", nm, 40);
        SameLine();
        SetNextItemWidth(200 * S);
        natCombo("##wh", who, false, "First partner");
        if (Button("Found it")) {
          string e = foundMarket(P, who, nm);
          res(e, "Your bloc is open for business");
          if (e.empty()) nm[0] = 0, layerDirty = true;
        }
      }
      EndTabItem();
    }
    if (BeginTabItem("Blocs")) {
      for (auto& b : G.blocs)
        if (b.m.size()) {
          head(b.name.c_str());
          PushTextWrapPos();
          string t;
          for (int m : b.m) t += (t.empty() ? "" : ", ") + G.nat[m].name;
          TextUnformatted(t.c_str());
          PopTextWrapPos();
        }
      EndTabItem();
    }
    EndTabBar();
  }
  End();
}
static void conWin() {
  if (!begin("Construction", 480, 500)) {
    if (!on("Construction") && tool == T_BUILD) tool = T_NONE;
    return;
  }
  auto& n = me();
  staffLine(SF_BUILD);
  TextDisabled("Pick a project, then click your towns on the map.");
  for (int i = 0; i < BUILDN; i++) {
    auto& b = BLD[i];
    PushID(i);
    bool a = tool == T_BUILD && toolArg == i;
    if (a) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
    if (Button(b.name, {170 * S, 0})) {
      tool = a ? T_NONE : T_BUILD;
      toolArg = i;
    }
    if (a) PopStyleColor();
    tip(b.what);
    SameLine();
    TextDisabled("%s   %.0f steel   %d days", cash(b.money * (.4f + .6f * n.wage)).c_str(), b.steel, b.days);
    PopID();
  }
  head("Under way");
  if (n.sites.empty()) TextDisabled("Nothing is being built.");
  BeginChild("s");
  for (size_t i = 0; i < n.sites.size(); i++) {
    auto& s = n.sites[i];
    PushID((int)i);
    char t[160];
    snprintf(t, 160, "%s in %s, %d days", BLD[s.kind].name, W.town[s.town].name.c_str(), std::max(0, s.left));
    bar(1 - float(s.left) / BLD[s.kind].days, {.24f, .38f, .50f, 1}, t);
    if (IsItemClicked()) focus(W.node[s.town], 10);
    PopID();
  }
  EndChild();
  End();
}
static void formWin() {
  if (!begin("Formations", 560, 590)) return;
  staffLine(SF_TROOPS);
  auto& n = me();
  static int ti = 0;
  if (ti >= (int)n.temps.size()) ti = 0;
  BeginChild("l", {180 * S, 0}, ImGuiChildFlags_Borders);
  for (size_t i = 0; i < n.temps.size(); i++) {
    PushID((int)i);
    if (Selectable(n.temps[i].name.c_str(), ti == (int)i)) ti = (int)i;
    PopID();
  }
  Separator();
  if (Button("New", {-1, 0})) {
    Template t;
    t.name = "New brigade";
    t.bns = {INF, INF};
    n.temps.push_back(t);
    ti = (int)n.temps.size() - 1;
  }
  BeginDisabled(n.temps.size() < 2);
  if (Button("Delete", {-1, 0})) {
    n.temps.erase(n.temps.begin() + ti);
    ti = 0;
  }
  EndDisabled();
  EndChild();
  SameLine();
  BeginGroup();
  auto& t = n.temps[ti];
  char b[48];
  snprintf(b, 48, "%s", t.name.c_str());
  SetNextItemWidth(-1);
  if (InputText("##n", b, 48)) t.name = b;
  auto p = GetCursorScreenPos();
  auto* L = GetWindowDrawList();
  float w = 46 * S;
  int rm = -1;
  for (size_t i = 0; i < t.bns.size(); i++) {
    ImVec2 a = {p.x + (i % 7) * (w + 6 * S), p.y + (i / 7) * (w * .66f + 8 * S)}, c = {a.x + w, a.y + w * .66f};
    SetCursorScreenPos(a);
    PushID((int)i);
    if (InvisibleButton("x", {w, w * .66f})) rm = (int)i;
    bool h = IsItemHovered();
    tip((string(bnName(t.bns[i])) + ". Click to remove.").c_str());
    PopID();
    L->AddRectFilled(a, c, h ? IM_COL32(240, 150, 140, 255) : IM_COL32(133, 204, 250, 255));
    natoIcon(L, a, c, t.bns[i], IM_COL32(12, 14, 18, 255), 1.6f * S);
    L->AddRect(a, c, IM_COL32(12, 14, 18, 255));
  }
  if (rm >= 0) t.bns.erase(t.bns.begin() + rm);
  SetCursorScreenPos({p.x, p.y + ((std::max<size_t>(1, t.bns.size()) - 1) / 7 + 1) * (w * .66f + 8 * S)});
  head("Add a battalion");
  for (int i = 0, k = 0; i < BNN; i++) {
    if (!bnOK(i)) continue;
    int col = k++ % 3;
    if (col) SameLine(col * 118 * S + 188 * S - 180 * S);
    PushID(i);
    BeginDisabled(t.bns.size() >= 14);
    if (Button(bnName(i), {112 * S, 0})) t.bns.push_back((uint8_t)i);
    EndDisabled();
    char q[160];
    snprintf(q, 160, "Attack %.1f   defence %.1f   speed %.0f km/h   %.0f men", BN[i].atk, BN[i].def, BN[i].speed, BN[i].men);
    tip(q);
    PopID();
  }
  float at = 0, df = 0, men = 0, sp = 99, need[8] = {};
  for (uint8_t x : t.bns) {
    at += BN[x].atk;
    df += BN[x].def;
    men += BN[x].men;
    sp = std::min(sp, BN[x].speed);
    for (int k = 0; k < 8; k++) need[k] += BN[x].need[k];
  }
  head("Totals");
  Text("Attack %.0f   Defence %.0f   %.0f km/h   %s men", at, df, sp > 90 ? 0 : sp, num(men).c_str());
  static const Eq e8[] = {RIFLE, SHELL, TRUCK, AFV, TANK, GUN, AA, DRONE};
  string s;
  for (int k = 0; k < 7; k++)
    if (need[k] > 0 && k != 1) {
      bool ok = n.stock[e8[k]] >= need[k];
      TextColored(ok ? cDim : cBad, "%s %.0f of %s", eqName(e8[k]), need[k], num(n.stock[e8[k]]).c_str());
    }
  static int cnt = 1;
  SetNextItemWidth(90 * S);
  InputInt("##c", &cnt);
  cnt = clampv(cnt, 1, 20);
  SameLine();
  if (Button("Train at the capital")) {
    string er;
    int k = 0;
    for (; k < cnt; k++) {
      er = recruit(G.player, t, n.cap);
      if (!er.empty()) break;
    }
    if (k)
      tell(std::to_string(k) + " in training" + (er.empty() ? "" : ". " + er), !er.empty());
    else
      tell(er);
  }
  SameLine();
  if (Button("Pick a town")) tool = T_TRAIN, toolArg = ti, tell("Click one of your towns", false);
  head("In training");
  BeginChild("q");
  if (n.train.empty()) TextDisabled("Nobody.");
  for (auto& x : n.train) {
    char q[128];
    snprintf(q, 128, "%s, %d days", x.t.name.c_str(), std::max(0, x.left));
    bar(1 - float(x.left) / x.all, {.24f, .38f, .50f, 1}, q);
  }
  EndChild();
  EndGroup();
  End();
}
static void techWin() {
  if (!begin("Research", 480, 370)) return;
  staffLine(SF_LAB);
  auto& n = me();
  if (n.res >= 0) {
    char b[96];
    snprintf(b, 96, "%s, %.0f days", TECH[n.res], n.resLeft);
    bar(1 - n.resLeft / n.resAll, {.24f, .38f, .50f, 1}, b);
  } else
    TextColored(cGold, "Your scientists are waiting for a project.");
  for (int i = 0; i < 6; i++) {
    PushID(i);
    head(TECH[i]);
    Text("Level %.0f", n.tech[i]);
    SameLine(70 * S);
    TextDisabled("%s", TECHWHAT[i]);
    SameLine(GetWindowWidth() - 130 * S);
    BeginDisabled(n.res >= 0);
    if (Button((cash(techCost(G.player, i)) + ", " + std::to_string(techDays(G.player, i)) + "d").c_str()))
      res(research(G.player, i));
    EndDisabled();
    PopID();
  }
  End();
}
static void statWin() {
  if (!begin("Statistics", 600, 560)) return;
  if (BeginTabBar("t")) {
    if (BeginTabItem("World ranking")) {
      static vector<int> l;
      static int key = -1;
      int k = G.day() * 300 + (int)G.nat.size();
      static int sortBy = 1;
      if (k != key) {
        key = k;
        l.clear();
        for (size_t i = 0; i < G.nat.size(); i++)
          if (G.nat[i].alive) l.push_back((int)i);
      }
      auto val = [](int n, int c) -> float {
        auto& x = G.nat[n];
        return c == 1 ? power(n) : c == 2 ? x.gdp : c == 3 ? x.cells * .0137f : c == 4 ? x.lost : x.stab;
      };
      std::sort(l.begin(), l.end(), [&](int a, int b) { return val(a, sortBy) > val(b, sortBy); });
      if (BeginTable("r", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
        static const char* h[] = {"Country", "Strength", "Economy", "Land (k km2)", "Losses", "Stability"};
        TableSetupScrollFreeze(0, 1);
        for (int i = 0; i < 6; i++) TableSetupColumn(h[i], ImGuiTableColumnFlags_WidthStretch, i ? 1 : 2.3f);
        TableNextRow(ImGuiTableRowFlags_Headers);
        for (int i = 0; i < 6; i++) {
          TableSetColumnIndex(i);
          PushID(i);
          if (i && Selectable(h[i], sortBy == i)) sortBy = i;
          if (!i) TextUnformatted(h[i]);
          PopID();
        }
        int r = 1;
        for (int n : l) {
          TableNextRow();
          TableNextColumn();
          PushID(n);
          auto p = GetCursorPos();
          if (Selectable("##", n == G.player, ImGuiSelectableFlags_SpanAllColumns))
            dip = n, open("Diplomacy"), focus(W.node[G.nat[n].cap], 4);
          SetCursorPos(p);
          TextDisabled("%d", r++);
          SameLine(28 * S);
          flagName(n, 18);
          PopID();
          for (int i = 1; i < 6; i++) {
            TableNextColumn();
            TextUnformatted(i == 2 ? cash(val(n, i)).c_str() : num(val(n, i)).c_str());
          }
        }
        EndTable();
      }
      EndTabItem();
    }
    if (playing() && BeginTabItem("Your country")) {
      auto& h = me().hist;
      graph("Economy, billions", h.gdp);
      graph("Men available, thousands", h.men);
      graph("Land, thousand km2", h.land);
      graph("Men lost", h.dead);
      graph("Stability", h.stab);
      graph("Shells in store", h.ammo);
      EndTabItem();
    }
    EndTabBar();
  }
  End();
}

/* ---------- making your own side ---------- */
static FactionSpec spec;
static bool specInit = false;
static char specName[48] = "Free Republic";
static bool ownCol = false;
static void specDefaults() {
  if (specInit) return;
  specInit = true;
  spec.kind = STATE;
  spec.ideo = DEMOCRACY;
  spec.town = -1;
  spec.radius = 8;
  spec.force = 14;
  spec.sponsor = -1;
  spec.war = true;
  spec.play = true;
  spec.flag.layout = 0;
  spec.flag.emblem = 1;
  float c[3][3] = {{.10f, .35f, .30f}, {.93f, .91f, .85f}, {.72f, .20f, .16f}};
  memcpy(spec.flag.c, c, sizeof c);
  float e[3] = {.72f, .20f, .16f};
  memcpy(spec.flag.ec, e, sizeof e);
}
static bool facForm() {  // true when something was created
  specDefaults();
  bool made = false;
  auto p = GetCursorScreenPos();
  drawFlag(GetWindowDrawList(), p, 132 * S, 88 * S, spec.flag);
  GetWindowDrawList()->AddRect(p, {p.x + 132 * S, p.y + 88 * S}, IM_COL32(255, 255, 255, 70));
  Dummy({132 * S, 88 * S});
  SameLine(0, 14 * S);
  BeginGroup();
  SetNextItemWidth(260 * S);
  InputText("Name", specName, 48);
  static const char* kt[] = {"A new country with its own borders, army and factories.",
                             "Part of an army and its people turn on their government.",
                             "A small armed group. Cheap fighters, raids, outside sponsors."};
  for (int i = 0; i < 3; i++) {
    if (i) SameLine();
    if (RadioButton(KIND[i], spec.kind == i)) spec.kind = (Kind)i;
    tip(kt[i]);
  }
  int id = spec.ideo;
  SetNextItemWidth(260 * S);
  if (Combo("Government", &id, IDEO, IDEON)) spec.ideo = (Ideo)id;
  EndGroup();
  head("Flag");
  int a = spec.flag.layout, b = spec.flag.emblem;
  SetNextItemWidth(180 * S);
  if (Combo("##la", &a, LAYOUTNAME, LAYOUTN)) spec.flag.layout = (uint8_t)a;
  SameLine();
  SetNextItemWidth(140 * S);
  if (Combo("##em", &b, EMBLEMNAME, EMBLEMN)) spec.flag.emblem = (uint8_t)b;
  auto cl = [&](const char* n, float* c) {
    ColorEdit3(n, c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
    tip(n + 2);
    SameLine();
  };
  SameLine();
  cl("##First colour", spec.flag.c[0]);
  cl("##Second colour", spec.flag.c[1]);
  cl("##Third colour", spec.flag.c[2]);
  cl("##Emblem colour", spec.flag.ec);
  if (Button("Shuffle")) {
    spec.flag.layout = (uint8_t)rint_(LAYOUTN);
    spec.flag.emblem = (uint8_t)rint_(EMBLEMN);
    for (auto& c : spec.flag.c) {
      float r, g, bb;
      ColorConvertHSVtoRGB(rnd(), .35f + rnd() * .5f, .25f + rnd() * .7f, r, g, bb);
      if (rnd() < .3f) r = g = bb = .93f;
      c[0] = r, c[1] = g, c[2] = bb;
    }
    for (float& c : spec.flag.ec) c = rnd() < .5f ? .95f : rnd();
  }
  Checkbox("Pick a map colour", &ownCol);
  SameLine();
  if (ownCol)
    ColorEdit3("##mc", spec.col, ImGuiColorEditFlags_NoInputs);
  else {
    TextDisabled("Uses the first flag colour");
    for (int i = 0; i < 3; i++) spec.col[i] = spec.flag.c[0][i];
  }
  head("Where and how strong");
  if (Button(spec.town >= 0 ? (W.town[spec.town].name + " (change)").c_str() : "Pick a home town on the map"))
    tool = T_HOME, tell("Click any town on the map", false);
  if (spec.town >= 0) {
    SameLine();
    TextDisabled("taken from");
    SameLine();
    flagName(hold(spec.town), 20);
  }
  SetNextItemWidth(260 * S);
  SliderFloat("Land", &spec.radius, 1, 60, "%.0f0 km around", ImGuiSliderFlags_Logarithmic);
  tip("The circle on the map shows how far your land reaches.");
  SetNextItemWidth(260 * S);
  SliderInt("Army", &spec.force, 1, 60, "%d brigades");
  SetNextItemWidth(260 * S);
  natCombo("Sponsor", spec.sponsor, false, "Nobody");
  tip("Sends money every day and likes you from the start.");
  Checkbox("Start at war", &spec.war);
  tip("Off gives you 180 days of peace with the country you left.");
  SameLine();
  Checkbox("Play as them", &spec.play);
  Spacing();
  PushStyleColor(ImGuiCol_Button, {.20f, .38f, .28f, 1});
  PushStyleColor(ImGuiCol_ButtonHovered, {.26f, .50f, .36f, 1});
  if (Button(spec.kind == STATE      ? "Found the country"
             : spec.kind == UPRISING ? "Start the uprising"
                                     : "Form the group",
             {200 * S, 32 * S})) {
    spec.name = specName;
    string e;
    int i = createFaction(spec, e);
    if (i < 0)
      tell(e);
    else {
      made = true;
      focus(W.node[spec.town], clampv(300 / spec.radius, 6.f, 26.f));
      view::refreshColours();
      sel.clear();
      if (spec.play) G.role = Role();
      tell(spec.name + (spec.play ? " is yours. Good luck." : " has appeared."), false);
      spec.town = -1;
    }
  }
  PopStyleColor(2);
  return made;
}
static void facWin() {
  if (!begin("Factions", 560, 500)) return;
  if (BeginTabBar("t")) {
    if (BeginTabItem("Create")) {
      facForm();
      EndTabItem();
    }
    if (BeginTabItem("Active")) {
      bool any = false;
      for (size_t i = 0; i < G.nat.size(); i++) {
        auto& n = G.nat[i];
        if (!n.alive || n.host < 0) continue;
        any = true;
        PushID((int)i);
        flagName((int)i, 30);
        SameLine();
        TextDisabled("%s, %d brigades", KIND[n.kind], brigades((int)i));
        if (n.sponsor >= 0) {
          SameLine();
          TextDisabled("backed by %s", G.nat[n.sponsor].name.c_str());
        }
        if (SmallButton("Show")) focus(W.node[n.cap], 9);
        SameLine();
        if (G.player != (int)i && SmallButton("Play as")) become((int)i), view::refreshColours(), sel.clear();
        SameLine();
        if (G.player >= 0 && G.player != (int)i && SmallButton("Diplomacy")) dip = (int)i, open("Diplomacy");
        SameLine();
        if (SmallButton("Remove")) {
          int h = n.host >= 0 && G.nat[n.host].alive ? n.host : -1;
          if (h >= 0) {
            for (int t = 0; t < W.NT; t++)
              if (hold(t) == (int)i || G.ts[t].legal == (int)i) giveTown(t, h);
            for (size_t c = 0; c < G.own.size(); c++)
              if (G.own[c] == i) setCell((int)c, (uint16_t)h);
            die((int)i);
          }
          view::refreshColours();
        }
        Separator();
        PopID();
      }
      if (!any) TextDisabled("No factions yet. Make one, or wait for an angry town.");
      EndTabItem();
    }
    EndTabBar();
  }
  End();
}
static void boxPolitics();
static void boxCompanies();
static void sandWorld();
static void sandWin() {
  if (!begin("Sandbox", 520, 680)) {
    if (!on("Sandbox") && (tool == T_PAINT || tool == T_GIVE || tool == T_SPAWN || tool == T_KILL || tool >= T_SITE))
      tool = T_NONE;
    return;
  }
  if (BeginTabBar("t")) {
    int want = boxTab;
    auto tab = [&](const char* l, int i, void (*f)()) {
      if (!BeginTabItem(l, nullptr, want == i ? ImGuiTabItemFlags_SetSelected : 0)) return;
      if (want == i || want < 0) boxTab = -1;
      if (BeginChild("c")) f();
      EndChild();
      EndTabItem();
    };
    tab("World", 0, sandWorld);
    tab("Politics", 1, boxPolitics);
    tab("Companies", 2, boxCompanies);
    EndTabBar();
  }
  End();
}
static void sandWorld() {
  auto tb = [&](const char* l, Tool t, const char* h) {
    bool a = tool == t;
    if (a) PushStyleColor(ImGuiCol_Button, {.23f, .36f, .46f, 1});
    if (Button(l)) tool = a ? T_NONE : t;
    if (a) PopStyleColor();
    tip(h);
  };
  if (brushNat >= (int)G.nat.size()) brushNat = 0;
  head("Draw on the map");
  SetNextItemWidth(230 * S);
  natCombo("Country", brushNat, true);
  tb("Paint land", T_PAINT, "Drag to hand over ground, cell by cell. Towns under the brush change too.");
  SameLine();
  tb("Give a town", T_GIVE, "Click a town to hand it and the land around it over.");
  SameLine();
  tb("Place a brigade", T_SPAWN, "Click to drop a brigade there.");
  SameLine();
  tb("Remove units", T_KILL, "Click units to delete them.");
  SetNextItemWidth(230 * S);
  SliderFloat("Brush", &brushR, .4f, 12, "%.1f");
  static int st = 0;
  auto& bt = G.nat[brushNat].temps;
  if (st >= (int)bt.size()) st = 0;
  if (bt.size()) {
    SetNextItemWidth(230 * S);
    if (BeginCombo("Brigade type", bt[st].name.c_str())) {
      for (size_t i = 0; i < bt.size(); i++)
        if (Selectable(bt[i].name.c_str(), st == (int)i)) st = (int)i;
      EndCombo();
    }
  }
  toolArg = tool == T_SPAWN ? st : toolArg;
  head("Rules");
  bool aw = G.aiWars;
  if (Checkbox("Countries start wars themselves", &aw)) G.aiWars = aw;
  Checkbox("Others may use nuclear weapons first", &G.nukeFirst);
  Checkbox("Freeze everyone else", &G.freeze);
  Checkbox("Everything is free for me", &G.freeAll);
  Checkbox("Build and train instantly", &G.instant);
  SetNextItemWidth(230 * S);
  SliderFloat("How aggressive the world is", &G.aiAggr, .2f, 5, "%.1f");
  head("Make things happen");
  static int a = 0, b = 1;
  if (a >= (int)G.nat.size()) a = 0;
  if (b >= (int)G.nat.size()) b = 0;
  SetNextItemWidth(180 * S);
  natCombo("##a", a);
  SameLine();
  TextDisabled("and");
  SameLine();
  SetNextItemWidth(180 * S);
  natCombo("##b", b);
  auto go = [&] {
    rebuildIndex();
    view::refreshColours();
  };
  if (Button("War")) {
    G.pact[K(a, b)] = 0;
    res(declareWar(a, b, true));
    go();
  }
  SameLine();
  if (Button("Peace")) {
    bool f = false;
    for (auto& w : G.wars)
      if ((std::count(w.A.begin(), w.A.end(), a) && std::count(w.B.begin(), w.B.end(), b)) ||
          (std::count(w.B.begin(), w.B.end(), a) && std::count(w.A.begin(), w.A.end(), b))) {
        makePeace(w.id, KEEP, a);
        f = true;
        break;
      }
    if (!f) tell("They are not at war");
    go();
  }
  SameLine();
  if (Button("Alliance") && a != b && !atWar(a, b)) {
    G.ally[a * MAXN + b] = G.ally[b * MAXN + a] = 1;
    G.hist[K(a, b)] = 70;
    go();
  }
  SameLine();
  if (Button("First takes second") && a != b) {
    annex(b, a, 0);
    go();
  }
  SameLine();
  if (Button("Puppet") && a != b) {
    setLord(b, a);
    go();
  }
  head("You");
  static int pa = -1;
  if (pa < 0) pa = std::max(0, G.player);
  SetNextItemWidth(180 * S);
  natCombo("##p", pa);
  SameLine();
  if (Button("Play as")) become(pa), sel.clear(), go();
  SameLine();
  if (Button("Just watch")) become(-1), sel.clear(), go();
  if (playing()) {
    if (Button("Money")) me().money += 100;
    SameLine();
    if (Button("Men")) me().men += 200;
    SameLine();
    if (Button("Weapons"))
      for (int i = 0; i < EQN; i++)
        if (i != SHIP) me().stock[i] += std::max(20.f, me().want[i] * .3f);
    SameLine();
    if (Button("Oil and steel")) me().oil += 200, me().steel += 200;
    SameLine();
    if (Button("Calm")) {
      me().stab = 90;
      for (auto& s : G.ts)
        if (s.hold == G.player) s.unrest = 0;
    }
  }
}
static void landAt(int t);
static void townWin() {
  if (selTown < 0) return;
  auto& w = W.town[selTown];
  auto& s = G.ts[selTown];
  SetNextWindowSize({300 * S, 0});
  SetNextWindowPos({14 * S, 78 * S}, ImGuiCond_FirstUseEver);
  bool o = true;
  PushFont(fHead, 0);
  bool v = Begin((w.name + "###town").c_str(), &o, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
  PopFont();
  if (v) {
    flagName(s.hold, 26);
    if (s.legal != s.hold) {
      TextColored(cGold, "Occupied. Belongs to %s.", G.nat[s.legal].name.c_str());
    }
    if (s.core != s.hold && s.core < G.nat.size()) TextDisabled("People here see themselves as %s", G.nat[s.core].name.c_str());
    if (BeginTable("t", 2)) {
      row("People", num(w.pop * 1e6));
      row("Output a day", cash(w.money));
      if (w.oil > .002f) row("Oil a day", num(w.oil));
      if (w.steel > .002f) row("Steel a day", num(w.steel));
      row("Ground", w.rough > .6f ? "Mountains" : w.rough > .3f ? "Hills" : "Flat");
      row("Unrest", num(s.unrest * 100) + "%", heat(1 - s.unrest * 1.8f));
      if (s.siege > 2) row("Falling", num(std::min(99.f, s.siege / siegeTicks(selTown) * 100)) + "%", cBad);
      if (s.hit > .05f) row("Damage", num(s.hit * 33) + "%", cBad);
      EndTable();
    }
    for (int i = 0; i < BUILDN; i++)
      if (s.b[i]) Text("%s  %d", BLD[i].name, s.b[i]);
    if (w.factory) TextDisabled("Has old heavy industry");
    if (playing() && s.hold == G.player) {
      SetNextItemWidth(-1);
      if (BeginCombo("##b", "Build here")) {
        for (int i = 0; i < BUILDN; i++)
          if (Selectable(BLD[i].name)) res(build(G.player, selTown, (Build)i), "Work has started");
        EndCombo();
      }
    }
    if (playing() && s.hold != G.player && Button("Diplomacy")) dip = s.hold, open("Diplomacy");
    if (playing() && s.hold != G.player) SameLine();
    if (playing() && atWar(G.player, s.hold)) {
      if (W.link[selTown].size() && seaLift(G.player) > 0) {
        if (Button("Land here")) {
          open("Navy");
          landAt(selTown);
        }
        tip("Sends the brigades you have selected, or the best ones nearby, to storm this town from the sea.");
        SameLine();
      }
      if (Button("Strike it")) armStrike();
      tip("Opens Strikes. Pick a weapon, then click the town.");
      SameLine();
    }
    if (Button("Start a faction here")) {
      specDefaults();
      spec.town = selTown;
      open("Factions");
    }
  }
  End();
  if (!o) selTown = -1;
}
static void battleWin() {
  if (battleSel < 0) return;
  Battle* b = nullptr;
  for (auto& x : G.battles)
    if (x.id == battleSel) b = &x;
  if (!b) {
    battleSel = -1;
    return;
  }
  SetNextWindowSize({380 * S, 0});
  SetNextWindowPos({14 * S, 330 * S}, ImGuiCond_FirstUseEver);
  bool o = true;
  PushFont(fHead, 0);
  bool v = Begin((string("Battle") + (b->town >= 0 ? " for " + W.town[b->town].name : "") + "###battle").c_str(), &o,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
  PopFont();
  if (v) {
    if (BeginTable("s", 3)) {
      TableNextRow();
      TableNextColumn();
      TableNextColumn();
      flagName(b->A.nat, 20);
      TableNextColumn();
      flagName(b->D.nat, 20);
      auto r = [&](const char* k, const string& x, const string& y) {
        TableNextRow();
        TableNextColumn();
        TextDisabled("%s", k);
        TableNextColumn();
        TextUnformatted(x.c_str());
        TableNextColumn();
        TextUnformatted(y.c_str());
      };
      r("", "Attacking", "Defending");
      r("Brigades", std::to_string(b->A.n) + (b->A.wait ? " (+" + std::to_string(b->A.wait) + " waiting)" : ""),
        std::to_string(b->D.n));
      r("Strength", num(b->A.str), num(b->D.str));
      r("Readiness", num(b->A.org * 100) + "%", num(b->D.org * 100) + "%");
      r("Supplies", num(b->A.sup * 100) + "%", num(b->D.sup * 100) + "%");
      r("Men lost", num(b->lossA), num(b->lossD));
      EndTable();
    }
    char t[64];
    snprintf(t, 64, b->r > .52f ? "Attackers winning" : b->r < .48f ? "Defenders holding" : "Even");
    bar(b->r, b->r > .5f ? ImVec4(.55f, .40f, .18f, 1) : ImVec4(.25f, .38f, .55f, 1), t);
    head("Why");
    auto f = [&](const char* k, float x, bool att) {
      if (std::fabs(x - 1) < .02f) return;
      TextColored(att == (x > 1) ? cGold : cBlue, "%s", att ? "Attackers" : "Defenders");
      SameLine(95 * S);
      Text("x%.2f", x);
      SameLine(150 * S);
      TextDisabled("%s", k);
    };
    f("the ground favours them", b->terrain, false);
    f("fortifications", b->fort, false);
    f("fighting street to street", b->city, false);
    f("storming a beach", 1 / b->beach, false);
    if (b->sea > .01f) f("warships firing from the sea", 1 + b->sea, true);
    if (b->sea < -.01f) f("warships firing from the sea", 1 - b->sea, false);
    f(year() < 1919 ? "trenches" : "dug in", b->dug, false);
    f("coming from several sides", b->flank, true);
    f("engineers", b->eng, true);
    if (b->air > .01f) f("aircraft overhead", 1 + b->air, true);
    if (b->air < -.01f) f("aircraft overhead", 1 - b->air, false);
    if (b->art > .01f) f("more artillery", 1 + b->art, true);
    if (b->art < -.01f) f("more artillery", 1 - b->art, false);
    if (b->A.sup < .35f) TextColored(cBad, "Attackers are running out of shells");
    if (b->D.sup < .35f) TextColored(cBad, "Defenders are running out of shells");
    PushTextWrapPos();
    TextDisabled("Nothing here is a dice roll. Change the numbers and the result changes.");
    PopTextWrapPos();
  }
  End();
  if (!o) battleSel = -1;
}
#include "newsui.inl"
static void newsWin() {
  if (newsMap) return;  // the ticker has it
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({12 * S, d.y - 12 * S}, ImGuiCond_Always, {0, 1});
  SetNextWindowSize({std::min(400 * S, d.x * .28f), 0});
  PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
  SetNextWindowBgAlpha(.62f);
  Begin("##news", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoBringToFrontOnFocus);
  static bool all = true;
  PushFont(fHead, 15 * S);
  TextDisabled("NEWS");
  SameLine();
  if (SmallButton(all ? "Whole world" : "Only about me")) all = !all;
  PopFont();
  vector<int> l;
  for (int i = (int)G.log.size() - 1; i >= 0 && l.size() < 7; i--)
    if (all || G.log[i].mine) l.push_back(i);
  if (l.empty()) TextDisabled("Quiet so far.");
  static const ImVec4 k[] = {ImVec4(.8f, .82f, .85f, 1), cGood, cBad, ImVec4(1, .60f, .42f, 1), cBlue, cGold};
  for (int j = (int)l.size() - 1; j >= 0; j--) {
    auto& e = G.log[l[j]];
    PushID(l[j]);
    PushTextWrapPos();
    float a = 1 - j * .09f;
    TextDisabled("%s", dateStr(e.tick).substr(0, 6).c_str());
    SameLine();
    ImVec4 c = k[std::min<int>(e.kind, 5)];
    c.w = a;
    TextColored(c, "%s", e.t.c_str());
    if (IsItemClicked()) focus(e.p, std::max(cam.z, 7.f));
    if (IsItemHovered()) SetMouseCursor(ImGuiMouseCursor_Hand);
    PopTextWrapPos();
    PopID();
  }
  End();
  PopStyleVar();
}
static void askWin() {
  if (G.asks.empty()) return;
  Ask a = G.asks[0];
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, 100 * S}, ImGuiCond_Appearing, {.5f, 0});
  SetNextWindowSize({400 * S, 0});
  PushFont(fHead, 0);
  Begin((a.title + "###ask").c_str(), nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
  PopFont();
  if (a.from >= 0) flagName(a.from, 34);
  PushTextWrapPos();
  TextUnformatted(a.text.c_str());
  PopTextWrapPos();
  Spacing();
  for (size_t i = 0; i < a.opts.size(); i++) {
    if (i) SameLine();
    PushID((int)i);
    if (Button(a.opts[i].c_str())) {
      answer(a.id, (int)i);
      view::refreshColours();
    }
    if (a.kind == 5 && i < a.fx.size() && IsItemHovered()) {
      static const char* f[] = {"Money", "Stability", "Men", "Steel", "Workers", "Officers"};
      BeginTooltip();
      for (int k = 0; k < 6; k++)
        if (a.fx[i][k] != 0) TextColored(a.fx[i][k] > 0 ? cGood : cBad, "%s %s", f[k], a.fx[i][k] > 0 ? "up" : "down");
      EndTooltip();
    }
    PopID();
  }
  End();
}

#include "worldui.inl"
#include "underui.inl"
#include "roleui.inl"
#include "boxui.inl"
/* ---------- the press ---------- */
static std::map<int, unsigned> photo;
static int paperOpen = -1, saveIn = 0;
static ImVec4 paperBox;
static const MapStyle& plainStyle() {
  static MapStyle m;
  m = style;
  m.mode = 1;
  m.roads = true;
  return m;
}
void prepare() {
  if (paperOpen < 0 || photo.count(paperOpen) || replaying) return;
  for (auto& p : G.papers)
    if (p.id == paperOpen) {
      if (photo.size() > 6) {
        for (auto& q : photo) view::freeTexture(q.second);
        photo.clear();
      }
      photo[p.id] =
          view::newsPhoto(p.at, p.kind == P_WAR || p.kind == P_PEACE || p.kind == P_CLASH || p.kind == P_FALL ? 9.f : 22.f,
                          plainStyle(), 800, 420);
    }
}
static void paperWin() {
  static int seen = -1;
  static float tease = 0;
  static int teaseId = -1;
  if (!G.papers.empty() && G.papers.back().id != seen) {
    auto& p = G.papers.back();
    bool fresh = seen >= 0 || G.tick - p.tick < TICKS * 2;
    seen = p.id;
    if (fresh && !p.seen && G.tick - p.tick < TICKS * 6) {
      bool big = p.mine && p.kind != P_STRIKE && p.kind != P_LAND;
      snd::ui(p.kind == P_WAR && p.mine ? snd::HORN : snd::PAPER);
      teaseId = p.id, tease = 16;
      if (big && paperPause) paperOpen = p.id, paused = true, tease = 0;
    }
  }
  Paper* P = nullptr;
  for (auto& p : G.papers) {
    if (p.id == paperOpen) P = &p;
  }
  auto d = GetIO().DisplaySize;
  if (tease > 0 && !P) {
    tease -= GetIO().DeltaTime;
    for (auto& p : G.papers)
      if (p.id == teaseId) {
        float in = clampv((16 - tease) * 3.5f, 0.f, 1.f) * clampv(tease * 2, 0.f, 1.f);
        in = 1 - (1 - in) * (1 - in);
        float w = 330 * S;
        ImVec2 z = fNews->CalcTextSizeA(25 * S, 1e9f, w - 28 * S, p.head.c_str());
        SetNextWindowPos({(newsMap ? 376 : 12) * S - (1 - in) * (newsMap ? 0 : w + 20), (newsMap ? 72 : 78) * S});
        SetNextWindowSize({w, z.y + 58 * S});
        PushStyleColor(ImGuiCol_WindowBg, {.915f, .885f, .815f, 1});
        PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * S, 8 * S});
        Begin("##tease", nullptr,
              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                  ImGuiWindowFlags_NoMove);
        auto* L = GetWindowDrawList();
        ImVec2 o = GetCursorScreenPos();
        ImU32 ink = IM_COL32(28, 25, 22, 255);
        L->AddText(fMast, 18 * S, o, ink, p.paper.c_str());
        L->AddLine({o.x, o.y + 23 * S}, {o.x + w - 28 * S, o.y + 23 * S}, ink, 1.5f * S);
        L->AddText(fNews, 25 * S, {o.x, o.y + 26 * S}, ink, p.head.c_str(), nullptr, w - 28 * S);
        L->AddText(fPrint, 14 * S, {o.x, o.y + 29 * S + z.y}, IM_COL32(110, 40, 30, 255), "Read it");
        SetCursorScreenPos(o);
        if (InvisibleButton("##r", {w - 28 * S, z.y + 44 * S})) paperOpen = p.id, tease = 0, snd::ui(snd::PAPER);
        if (IsItemHovered()) SetMouseCursor(ImGuiMouseCursor_Hand);
        End();
        PopStyleVar();
        PopStyleColor();
      }
  }
  if (!P) return;  // one just clicked opens on the next frame, once its photo is ready
  P->seen = true;
  float w = std::min(560 * S, d.x - 40), pad = 26 * S, in = w - 2 * pad;
  ImU32 ink = IM_COL32(27, 24, 21, 255), soft = IM_COL32(74, 68, 60, 255);
  ImVec2 hz = fNews->CalcTextSizeA(100, 1e9f, 0, P->head.c_str());
  float hs = clampv(100 * in / std::max(1.f, hz.x), 34 * S, 74 * S);
  ImVec2 h = fNews->CalcTextSizeA(hs, 1e9f, in, P->head.c_str()), sb = fPrint->CalcTextSizeA(19 * S, 1e9f, in, P->sub.c_str());
  size_t cut = P->body.find('\n');
  string a = P->body.substr(0, cut), b = cut == string::npos ? "" : P->body.substr(cut + 1);
  float col = (in - 20 * S) / 2, ph = in * .50f;
  float ta = fPrint->CalcTextSizeA(16 * S, 1e9f, col, a.c_str()).y, tb = fPrint->CalcTextSizeA(16 * S, 1e9f, col, b.c_str()).y;
  float H = 84 * S + h.y + sb.y + ph + std::max(ta, tb) + 104 * S;
  SetNextWindowPos({d.x / 2, d.y / 2}, ImGuiCond_Always, {.5f, .5f});
  SetNextWindowSize({w, H});
  PushStyleColor(ImGuiCol_WindowBg, {.915f, .885f, .815f, 1});
  PushStyleColor(ImGuiCol_Border, {.55f, .50f, .42f, 1});
  PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, 14 * S});
  Begin("##paper", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  auto* L = GetWindowDrawList();
  ImVec2 o = GetCursorScreenPos(), wp = GetWindowPos();
  paperBox = {wp.x, wp.y, w, H - 44 * S};
  auto mid = [&](ImFont* f, float z, float y, const string& t, ImU32 c) {
    float x = f->CalcTextSizeA(z, 1e9f, 0, t.c_str()).x;
    L->AddText(f, z, {o.x + (in - x) / 2, y}, c, t.c_str());
  };
  auto centred = [&](ImFont* f, float z, float yy, const string& t, ImU32 c) {  // each line on its own
    const char *a = t.c_str(), *e = a + t.size();
    while (a < e) {
      const char* q = f->CalcWordWrapPosition(z, a, e, in);
      if (q == a) q = e;
      string l(a, q);
      while (!l.empty() && l.back() == ' ') l.pop_back();
      mid(f, z, yy, l, c);
      yy += z;
      a = q;
      while (a < e && *a == ' ') a++;
    }
  };
  float y = o.y;
  float ms = std::min(44 * S, 44 * S * in / std::max(1.f, fMast->CalcTextSizeA(44 * S, 1e9f, 0, P->paper.c_str()).x));
  mid(fMast, ms, y, P->paper, ink);
  y += 50 * S;
  L->AddLine({o.x, y}, {o.x + in, y}, ink, 2.5f * S);
  L->AddLine({o.x, y + 4 * S}, {o.x + in, y + 4 * S}, ink, 1);
  L->AddText(fPrint, 14 * S, {o.x, y + 7 * S}, soft, ("No. " + std::to_string(4000 + P->tick / TICKS)).c_str());
  mid(fPrint, 14 * S, y + 7 * S, dateStr(P->tick), soft);
  const char* ed = P->mine ? "SPECIAL EDITION" : "WORLD NEWS";
  L->AddText(fPrint, 14 * S, {o.x + in - fPrint->CalcTextSizeA(14 * S, 1e9f, 0, ed).x, y + 7 * S}, soft, ed);
  y += 26 * S;
  L->AddLine({o.x, y}, {o.x + in, y}, ink, 1);
  y += 6 * S;
  centred(fNews, hs, y, P->head, ink);
  y += h.y + 2 * S;
  centred(fPrint, 19 * S, y, P->sub, soft);
  y += sb.y + 10 * S;
  if (photo.count(P->id))
    L->AddImage((ImTextureID)(intptr_t)photo[P->id], {o.x, y}, {o.x + in, y + ph});
  else
    L->AddRectFilled({o.x, y}, {o.x + in, y + ph}, IM_COL32(150, 143, 128, 255));
  L->AddRect({o.x, y}, {o.x + in, y + ph}, ink, 0, 0, 1);
  if (P->a >= 0) drawFlag(L, {o.x + 10 * S, y + ph - 44 * S}, 50 * S, P->a);
  if (P->b >= 0) drawFlag(L, {o.x + in - 60 * S, y + ph - 44 * S}, 50 * S, P->b);
  y += ph + 10 * S;
  L->AddText(fPrint, 16 * S, {o.x, y}, ink, a.c_str(), nullptr, col);
  L->AddText(fPrint, 16 * S, {o.x + col + 20 * S, y}, ink, b.c_str(), nullptr, col);
  L->AddLine({o.x + col + 10 * S, y}, {o.x + col + 10 * S, y + std::max(ta, tb)}, IM_COL32(120, 112, 100, 255), 1);
  SetCursorScreenPos({o.x, wp.y + H - 42 * S});
  if (Button("Put it down", {120 * S, 28 * S})) paperOpen = -1;
  SameLine();
  if (Button("Show me where", {130 * S, 28 * S})) focus(P->at, 14), paperOpen = -1;
  SameLine();
  if (Button("Save as picture", {130 * S, 28 * S})) saveIn = 2;
  End();
  PopStyleVar();
  PopStyleColor(2);
}
void afterDraw() {  // the finished frame is on screen: a good moment to cut the front page out of it
  if (saveIn > 0 && --saveIn == 0 && paperBox.z > 10) {
    mkdirs(saveDir + "/../pictures");
    static int k = 0;
    string f;
    struct stat st;
    do f = saveDir + "/../pictures/front page " + std::to_string(++k) + ".png";
    while (!stat(f.c_str(), &st));
    view::saveArea(f, (int)paperBox.x, (int)paperBox.y, (int)paperBox.z, (int)paperBox.w);
    tell("Saved in the pictures folder next to the game", false);
  }
}
static void papersWin() {
  if (!begin("Newspapers", 420, 420)) return;
  if (G.papers.empty()) TextDisabled("Nothing has made the front page yet.");
  for (int i = (int)G.papers.size() - 1; i >= 0; i--) {
    auto& p = G.papers[i];
    PushID(p.id);
    auto c = GetCursorPos();
    if (Selectable("##p", false, 0, {0, 40 * S})) paperOpen = p.id, snd::ui(snd::PAPER);
    SetCursorPos({c.x + 4 * S, c.y});
    PushFont(fHead, 18 * S);
    TextColored(p.mine ? cGold : ImVec4(.87f, .89f, .91f, 1), "%s", p.head.c_str());
    PopFont();
    SetCursorPos({c.x + 4 * S, c.y + 21 * S});
    TextDisabled("%s, %s", dateStr(p.tick).c_str(), p.sub.c_str());
    SetCursorPos({c.x, c.y + 45 * S});
    PopID();
  }
  Dummy({1, 1});
  End();
}

/* ---------- leaders on the line ---------- */
static void face(ImDrawList* L, ImVec2 p, float w, int n) {  // a plain figure in front of the flag
  uint32_t h = 2166136261u;
  for (char c : leaderName(n)) h = (h ^ (uint8_t)c) * 16777619u;
  static const ImU32 skin[] = {IM_COL32(236, 200, 170, 255), IM_COL32(214, 170, 130, 255), IM_COL32(180, 130, 92, 255),
                               IM_COL32(134, 92, 62, 255), IM_COL32(96, 64, 44, 255)};
  static const ImU32 hair[] = {IM_COL32(34, 30, 28, 255), IM_COL32(88, 62, 42, 255), IM_COL32(150, 146, 140, 255),
                               IM_COL32(206, 202, 196, 255), IM_COL32(58, 44, 36, 255)};
  const string& ct = G.nat[n].cont;
  int base = ct == "Africa" ? 3 : ct == "Europe" ? 0 : ct == "North America" ? 1 : 1;
  ImU32 s = skin[std::min(4, base + int(h >> 3) % 2)], hr = hair[(h >> 6) % 5],
        suit = G.nat[n].ideo == JUNTA || G.nat[n].kind ? IM_COL32(70, 78, 52, 255)
               : (h >> 9) % 3                          ? IM_COL32(36, 42, 54, 255)
                                                       : IM_COL32(74, 40, 44, 255);
  float x = p.x + w / 2, k = w / 60;
  static const std::set<string> women = {"Elena", "Ingrid",  "Claire", "Helena", "Layan",   "Samira", "Nadira",
                                         "Rania", "Min-seo", "Linh",   "Meera",  "Suda",    "Amara",  "Zola",
                                         "Nia",   "Halima",  "Lucia",  "Camila", "Paloma",  "Ines",   "Marian",
                                         "Joan",  "Evelyn",  "Ruth",   "Moana",  "Leilani", "Kiri",   "Mere"};
  string who = leaderName(n);
  bool woman = women.count(who.substr(0, who.find(' ')));
  L->PushClipRect(p, {p.x + w, p.y + w}, true);
  drawFlag(L, {p.x - w * .25f, p.y}, w * 1.5f, G.nat[n]);
  L->AddRectFilled(p, {p.x + w, p.y + w}, IM_COL32(8, 10, 14, 120));
  L->AddEllipseFilled({x, p.y + 62 * k}, {27 * k, 22 * k}, suit);
  L->AddTriangleFilled({x - 7 * k, p.y + 41 * k}, {x + 7 * k, p.y + 41 * k}, {x, p.y + 56 * k}, IM_COL32(236, 236, 232, 255));
  L->AddTriangleFilled({x - 2.5f * k, p.y + 43 * k}, {x + 2.5f * k, p.y + 43 * k}, {x, p.y + 58 * k}, IM_COL32(130, 34, 34, 255));
  L->AddRectFilled({x - 5 * k, p.y + 34 * k}, {x + 5 * k, p.y + 43 * k}, s);
  if (woman) L->AddEllipseFilled({x, p.y + 27 * k}, {14 * k, ((h >> 12) % 3 ? 15 : 19) * k}, hr);
  L->AddEllipseFilled({x, p.y + 20 * k}, {12.5f * k, 11 * k}, hr);
  L->AddEllipseFilled({x, p.y + 26 * k}, {10.5f * k, 13 * k}, s);
  L->AddEllipseFilled({x, p.y + 15 * k}, {11.5f * k, 5 * k}, hr);
  if (!woman && (h >> 15) % 3 == 0) L->AddEllipseFilled({x, p.y + 36 * k}, {7 * k, 4.5f * k}, hr);
  for (int e : {-1, 1}) L->AddCircleFilled({x + e * 4.2f * k, p.y + 26 * k}, 1.4f * k, IM_COL32(26, 24, 24, 255));
  if ((h >> 18) % 3 == 0)
    for (int e : {-1, 1}) L->AddCircle({x + e * 4.2f * k, p.y + 26 * k}, 3.6f * k, IM_COL32(30, 30, 32, 255), 0, k);
  L->AddLine({x - 3 * k, p.y + 33 * k}, {x + 3 * k, p.y + 33 * k}, IM_COL32(120, 66, 60, 255), 1.2f * k);
  L->PopClipRect();
  L->AddRect(p, {p.x + w, p.y + w}, IM_COL32(10, 12, 15, 255));
}
static void msgBody(Msg& m) {
  auto p = GetCursorScreenPos();
  face(GetWindowDrawList(), p, 56 * S, m.from);
  Dummy({56 * S, 56 * S});
  SameLine(0, 10 * S);
  BeginGroup();
  PushFont(fHead, 18 * S);
  TextUnformatted(leaderName(m.from).c_str());
  PopFont();
  TextDisabled("%s, %s", leaderRole(m.from).c_str(), G.nat[m.from].name.c_str());
  EndGroup();
  PushTextWrapPos();
  TextUnformatted(m.text.c_str());
  PopTextWrapPos();
  if (!m.done)
    for (size_t i = 0; i < m.opts.size(); i++) {
      if (i && GetItemRectMax().x + CalcTextSize(m.opts[i].c_str()).x + 26 * S < GetWindowPos().x + GetWindowWidth()) SameLine();
      if (Button(m.opts[i].c_str())) {
        string e = answerMsg(m.id, (int)i);
        if (!e.empty()) tell(e, false);
        view::refreshColours();
        break;
      }
    }
  else
    TextDisabled("%s", m.said >= 0 ? ("You said: " + m.opts[m.said]).c_str() : "You never answered");
}
static void msgToast() {
  static int last = -1;
  static float t = 0;
  if (!playing() || on("Messages")) return;
  Msg* m = nullptr;
  for (auto& x : G.msgs)
    if (!x.done && !m) m = &x;
  if (!m) return;
  if (m->id != last) last = m->id, t = 0, snd::ui(snd::MSG), snd::ui(snd::RADIO, .6f);
  t += GetIO().DeltaTime;
  if (!paused && m->opts.size() == 1 && t > 16) {  // nothing to decide, so it goes away by itself
    m->done = true;
    return;
  }
  auto d = GetIO().DisplaySize;
  float in = 1 - std::pow(1 - clampv(t * 3, 0.f, 1.f), 3.f), w = 370 * S;
  SetNextWindowPos({d.x - 12 * S + (1 - in) * (w + 20), d.y - (newsMap ? 38 : 12) * S}, ImGuiCond_Always, {1, 1});
  SetNextWindowSize({w, 0});
  Begin("##msg", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoMove);
  int id = m->id;
  msgBody(*m);
  (void)id;
  End();
}
static void msgsWin() {
  if (!playing() || !begin("Messages", 420, 520)) return;
  if (G.msgs.empty()) TextDisabled("Nobody has called yet.");
  for (int i = (int)G.msgs.size() - 1; i >= 0; i--) {
    PushID(G.msgs[i].id);
    TextDisabled("%s", dateStr(G.msgs[i].day * TICKS).c_str());
    msgBody(G.msgs[i]);
    Separator();
    PopID();
  }
  End();
}

/* ---------- sharing worlds ---------- */
static vector<WorldCard> cards;
static bool cardsOld = true;
static string shareDir() { return saveDir + "/../shared"; }
static void findCards() {
  cardsOld = false;
  cards.clear();
  std::error_code ec;
  for (auto& e : std::filesystem::directory_iterator(shareDir(), ec)) {
    WorldCard c;
    if (e.path().extension() == ".flworld" && readCard(e.path().string(), c)) cards.push_back(c);
  }
  std::sort(cards.begin(), cards.end(), [](auto& a, auto& b) { return a.title < b.title; });
}
void dropped(const char* f) {
  std::filesystem::path p(f);
  std::error_code ec;
  if (p.extension() == ".flworld") {
    WorldCard c;
    if (!readCard(f, c)) {
      tell("That file isn't a Fault Lines world, or it is damaged");
      return;
    }
    mkdirs(shareDir());
    auto to = std::filesystem::path(shareDir()) / p.filename();
    if (std::filesystem::exists(to, ec) && !std::filesystem::equivalent(p, to, ec))
      to = std::filesystem::path(shareDir()) / (p.stem().string() + " new.flworld");
    std::filesystem::copy_file(p, to, std::filesystem::copy_options::overwrite_existing, ec);
    cardsOld = true;
    tell(ec ? "Couldn't copy the file" : "Added \"" + c.title + "\". You'll find it under Scenarios", (bool)ec);
  } else if (p.extension() == ".txt") {
    std::filesystem::copy_file(p, std::filesystem::path(assetDir) / "scenarios" / p.filename(),
                               std::filesystem::copy_options::skip_existing, ec);
    loadParties(assetDir);
    loadScenarios(assetDir + "/scenarios");
    tell(ec ? "Couldn't copy the file" : "Added to Scenarios", (bool)ec);
  } else
    tell("Drop a .flworld file or a scenario .txt here");
}
static void shareWin() {
  if (!begin("Share this world", 420, 430)) return;
  static char t[80] = "", by[40] = "", ab[600] = "";
  PushTextWrapPos();
  TextDisabled(
      "Saves the map exactly as it is now, with every country, army and war, as one file you can send to anyone. They drop it on "
      "their game and pick a side.");
  PopTextWrapPos();
  SetNextItemWidth(-1);
  InputTextWithHint("##t", "Name, like \"The Second Civil War\"", t, 80);
  SetNextItemWidth(-1);
  InputTextWithHint("##b", "Your name", by, 40);
  InputTextMultiline("##a", ab, 600, {-1, 110 * S});
  TextDisabled("What is going on, and what should players know?");
  if (Button("Save the file", {-1, 34 * S})) {
    WorldCard c;
    c.title = t, c.by = by, c.about = ab, c.date = dateStr(G.tick);
    if (c.title.empty())
      tell("Give it a name first");
    else {
      std::set<int> in;
      if (G.player >= 0) in.insert(G.player);
      for (auto& w : G.wars)
        for (auto* s : {&w.A, &w.B})
          for (int n : *s) in.insert(n);
      vector<int> o(in.begin(), in.end());
      auto key = [](int q) { return q == G.player ? 1e9f : (G.player >= 0 && atWar(q, G.player) ? 1e7f : 0) + power(q); };
      std::sort(o.begin(), o.end(), [&](int a, int b) { return key(a) > key(b); });
      for (int n : o)
        if (c.sides.size() < 10) c.sides.push_back(G.nat[n].name);
      string f = c.title;
      for (char& ch : f)
        if (!isalnum((unsigned char)ch) && ch != ' ' && ch != '-') ch = ' ';
      mkdirs(shareDir());
      bool ok = shareWorld(shareDir() + "/" + f + ".flworld", c);
      tell(ok ? "Saved in the shared folder next to the game" : "Couldn't write the file", !ok);
      cardsOld = true;
    }
  }
  if (Button("Open the folder", {-1, 0})) openFolder(shareDir());
  End();
}

/* ---------- first steps ---------- */
static void stepsWin() {
  if (!steps || !playing()) return;
  static std::array<bool, 5> ok{};
  static uint32_t sd = 0;
  static float all = 0;
  if (sd != G.seed) sd = G.seed, ok.fill(false), all = 0;
  ok[0] = ok[0] || cam.z > 14 || G.tick > 200;
  for (int i : sel)
    if (auto* u = unitById(i)) {
      ok[1] = ok[1] || u->nat == G.player;
      ok[2] = ok[2] || (u->nat == G.player && u->mode == MANUAL && !u->path.empty());
    }
  ok[3] = ok[3] || !paused;
  for (auto* n : {"Production", "Strikes", "Diplomacy", "Navy", "Army"}) ok[4] = ok[4] || on(n);
  bool done = true;
  for (bool b : ok) done &= b;
  if (done && (all += GetIO().DeltaTime) > 2.5f) {
    steps = false;
    savePrefs();
    tell("You know enough to be dangerous", false);
    return;
  }
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({12 * S, d.y * .30f});
  SetNextWindowBgAlpha(.88f);
  Begin("##steps", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_AlwaysAutoResize);
  PushFont(fHead, 19 * S);
  TextUnformatted("First steps");
  PopFont();
  static const char* t[] = {"Scroll to zoom in on your country", "Click one of your blue squares",
                            "Right-click the map to send it somewhere", "Press Space to start the clock",
                            "Open Strikes, Production or Diplomacy up top"};
  for (int i = 0; i < 5; i++) {
    TextColored(ok[i] ? cGood : cGold, ok[i] ? "+" : "%d", i + 1);
    SameLine(24 * S);
    if (ok[i])
      TextDisabled("%s", t[i]);
    else
      TextUnformatted(t[i]);
  }
  if (SmallButton("I know what I'm doing")) steps = false, savePrefs();
  End();
}
static void savePrefs() {
  FILE* f = fopen((saveDir + "/settings.txt").c_str(), "w");
  if (!f) return;
  fprintf(f, "music %.2f\nsounds %.2f\nmute %d\npages %d\nsteps %d\nexpand %d\n", snd::music, snd::effects, snd::mute, paperPause,
          steps, handsOff);
  fclose(f);
}
static void loadPrefs() {
  FILE* f = fopen((saveDir + "/settings.txt").c_str(), "r");
  if (!f) return;
  char k[32];
  float v;
  while (fscanf(f, "%31s %f", k, &v) == 2) {
    string n = k;
    if (n == "expand") handsOff = v > 0;
    if (n == "music") snd::music = clampv(v, 0.f, 1.f);
    if (n == "sounds") snd::effects = clampv(v, 0.f, 1.f);
    if (n == "mute") snd::mute = v > 0;
    if (n == "pages") paperPause = v > 0;
    if (n == "steps") steps = v > 0;
  }
  fclose(f);
}

/* ---------- one click and you're in it ---------- */
struct Quick {
  const char *name, *line, *flag;
  int hard;  // 1 to 3
  V2 at;     // where to look, longitude and latitude
  float zoom;
  std::function<bool()> go;
};
static bool fight(const char* a, const char* b) {  // a attacks b
  int x = typeIdx(a), y = typeIdx(b);
  if (x < 0 || y < 0) return false;
  G.pact[K(x, y)] = 0;
  if (!atWar(x, y)) declareWar(x, y, true);
  return true;
}
static bool rise(const char* name, V2 ll, Kind k, Ideo i, float rad, int force, const char* sponsor, std::array<float, 9> f,
                 int lay, int emb) {
  newGame(-1, 1);
  FactionSpec s;
  s.name = name;
  s.flag.layout = (uint8_t)lay, s.flag.emblem = (uint8_t)emb;
  for (int c = 0; c < 9; c++) s.flag.c[c / 3][c % 3] = f[c];
  s.col[0] = f[0], s.col[1] = f[1], s.col[2] = f[2];
  s.kind = k, s.ideo = i;
  V2 p = lonlat(ll.x, ll.y);
  float bd = 1e9f;
  s.town = 0;
  for (int t = 0; t < W.NT; t++)
    if (float q = len(W.node[t] - p); q < bd) bd = q, s.town = t;
  s.radius = rad, s.force = force;
  s.sponsor = sponsor ? typeIdx(sponsor) : -1;
  s.war = true, s.play = true;
  string e;
  if (createFaction(s, e) < 0) {
    tell(e);
    return false;
  }
  return true;
}
static bool story(const char* file, const char* as) {
  for (auto& x : scenarios)
    if (x.file == string(file) + ".txt") {
      newGame(-1, 1, &x);
      become(typeIdx(as));
      return true;
    }
  return false;
}
static bool partyStart(const char* code, const char* tag) {
  int n = typeIdx(code), id = -1;
  if (n < 0) return false;
  float col[3] = {.95f, .80f, .32f};
  if (!tag)
    id = foundParty(n, "The New Voice", LN_LIB, 0, col);
  else
    for (int i = 0; i < (int)G.realm[n].p.size(); i++)
      if (G.realm[n].p[i].tag == tag) id = i;
  if (id < 0) return false;
  beParty(n, id);
  setLayer(L_PARTY);
  open("Party");
  return true;
}
static bool corpStart(const char* name, int f, const char* code) {
  int n = typeIdx(code);
  if (n < 0) return false;
  float col[3] = {.35f, .65f, .9f};
  beCorp(foundCorp(name, (uint8_t)f, G.nat[n].cap, col, 8));
  open("Company");
  return true;
}
static const vector<Quick>& quicks() {
  static vector<Quick> q = {
      {"Rise up in Ireland",
       "You hold Cork and an angry crowd. Take the island.",
       "IRL",
       2,
       {-8.2f, 52.6f},
       24,
       [] {
         return rise("Free State of Cork", {-8.47f, 51.9f}, UPRISING, DEMOCRACY, 5, 5, nullptr,
                     {.10f, .42f, .28f, .95f, .93f, .86f, .80f, .30f, .16f}, 0, 1);
       }},
      {"Texas walks out",
       "A new republic, the biggest army on Earth next door.",
       "USA",
       3,
       {-98.5f, 31.5f},
       8,
       [] {
         return rise("Republic of Texas", {-97.7f, 30.3f}, STATE, DEMOCRACY, 42, 22, nullptr,
                     {.72f, .14f, .16f, .95f, .94f, .92f, .12f, .20f, .42f}, 2, 1);
       }},
      {"Hold Taiwan",
       "The invasion fleet has sailed. Keep them off the beaches.",
       "TWN",
       3,
       {120.9f, 23.8f},
       15,
       [] { return newGame(typeIdx("TWN"), 1), fight("CHN", "TWN"); }},
      {"Missiles over the Middle East",
       "Israel and Iran trade strikes. Stop it, win it, or lose control of it.",
       "ISR",
       2,
       {42.f, 32.5f},
       7,
       [] {
         newGame(typeIdx("ISR"), 1);
         int a = typeIdx("IRN"), b = typeIdx("ISR");
         G.pact[K(a, b)] = 0;
         startClash(a, b);
         return true;
       }},
      {"Run a cartel",
       "Jalisco is yours. Mexico has noticed.",
       "CJN",
       2,
       {-103.5f, 20.6f},
       12,
       [] {
         newGame(typeIdx("CJN"), 1);
         open("Underworld");
         return fight("CJN", "MEX");
       }},
      {"Run the docks",
       "A Dublin crew with no land, no army and a container port full of friends.",
       "DUB",
       1,
       {-6.8f, 53.2f},
       26,
       [] {
         newGame(typeIdx("DUB"), 1);
         open("Underworld");
         setLayer(L_CRIME);
         return true;
       }},
      {"Hold Ukraine",
       "A long front and an enemy with more of everything.",
       "UKR",
       2,
       {33.f, 48.8f},
       8,
       [] { return newGame(typeIdx("UKR"), 1), fight("RUS", "UKR"); }},
      {"Poland, 1939",
       "You command the German tanks on the first morning.",
       "DEU",
       1,
       {18.5f, 52.f},
       9,
       [] { return story("ww2", "DEU"); }},
      {"The trenches, 1914",
       "France must hold. Everything after that is up to you.",
       "FRA",
       2,
       {5.2f, 49.3f},
       10,
       [] { return story("ww1", "FRA"); }},
      {"Backs to the sea in Korea",
       "The North is coming fast and help is weeks away.",
       "KOR",
       3,
       {127.8f, 37.f},
       15,
       [] { return story("korea", "KOR"); }},
      {"The other side of the house",
       "Lead Ireland's Social Democrats from eleven seats to government.",
       "IRL",
       2,
       {-8.f, 53.3f},
       7,
       [] { return newGame(-1, 1), partyStart("IRL", "SD"); }},
      {"A new voice in Belarus",
       "Found a movement where elections don't count. Fill the squares.",
       "BLR",
       3,
       {28.f, 53.5f},
       8,
       [] { return newGame(-1, 1), partyStart("BLR", nullptr); }},
      {"A garage in Dublin",
       "Eight billion, one small campus and a big idea.",
       "IRL",
       1,
       {-6.3f, 53.3f},
       7,
       [] { return newGame(-1, 1), corpStart("Harbour Systems", F_TECH, "IRL"); }},
      {"Dogs for hire",
       "Three brigades and no flag. Somebody is always losing a war.",
       "ZAF",
       2,
       {25.f, 5.f},
       2.4f,
       [] { return newGame(-1, 1), corpStart("Sundowner Group", F_SOLDIERS, "ZAF"); }},
      {"World on fire",
       "Everyone is angry and nobody is patient. You are Turkey.",
       "TUR",
       2,
       {35.f, 39.f},
       7,
       [] {
         newGame(typeIdx("TUR"), 4);
         G.tension = 70;
         return true;
       }},
  };
  return q;
}
static void goQuick(const Quick& q) {
  if (!q.go()) {
    tell("That start didn't load");
    return;
  }
  started();
  jump(lonlat(q.at.x, q.at.y), q.zoom);
  snd::ui(snd::HORN, .8f);
}
bool quickStart(int i) {
  if (i < 0 || i >= (int)quicks().size()) return false;
  goQuick(quicks()[i]);
  return true;
}
static void quickTab() {
  auto& q = quicks();
  auto& mn = modernNations();
  static std::map<string, Nation> extra;  // armed groups have drawn flags
  if (G.scene.empty() && G.tick == 0)
    for (auto& n : G.nat)
      if (n.host >= 0 && !extra.count(n.code)) extra[n.code] = n;
  float w = (GetContentRegionAvail().x - 8 * S) / 2,
        h = std::max(58 * S, (GetContentRegionAvail().y - 42 * S) / ((quicks().size() + 1) / 2) - 7 * S);
  BeginChild("q", {0, -42 * S});
  auto* L = GetWindowDrawList();
  for (size_t i = 0; i < q.size(); i++) {
    if (i & 1) SameLine(0, 8 * S);
    PushID((int)i);
    auto p = GetCursorScreenPos();
    bool go = InvisibleButton("##q", {w, h}), hv = IsItemHovered();
    L->AddRectFilled(p, {p.x + w, p.y + h}, hv ? IM_COL32(42, 58, 74, 255) : IM_COL32(26, 32, 40, 255), 4 * S);
    if (hv) SetMouseCursor(ImGuiMouseCursor_Hand);
    const Nation* n = nullptr;
    for (auto& x : mn)
      if (x.code == q[i].flag) n = &x;
    if (extra.count(q[i].flag)) n = &extra[q[i].flag];
    if (n) drawFlag(L, {p.x + 9 * S, p.y + 11 * S}, 40 * S, *n);
    for (int k = 0; k < 3; k++)
      L->AddRectFilled({p.x + (9 + k * 14) * S, p.y + 48 * S}, {p.x + (20 + k * 14) * S, p.y + 52 * S},
                       k < q[i].hard ? IM_COL32(236, 178, 84, 255) : IM_COL32(70, 78, 88, 255));
    L->AddText(fHead, 19 * S, {p.x + 60 * S, p.y + 7 * S}, IM_COL32(245, 243, 236, 255), q[i].name);
    L->AddText(fBody, 14.5f * S, {p.x + 60 * S, p.y + 29 * S}, IM_COL32(158, 167, 178, 255), q[i].line, nullptr, w - 68 * S);
    PopID();
    if (go) {
      goQuick(q[i]);
      break;
    }
  }
  EndChild();
  if (Button("Surprise me", {150 * S, 32 * S})) goQuick(q[size_t(GetTime() * 1000) % q.size()]);
  SameLine();
  TextDisabled("The bars show how hard each one is.");
}
static void sharedList(int& pick) {
  if (cardsOld) findCards();
  if (cards.empty()) return;
  head("Shared with you");
  for (int i = 0; i < (int)cards.size(); i++) {
    PushID(1000 + i);
    if (Selectable(cards[i].title.c_str(), pick == -2 - i)) {
      pick = -2 - i;
      string e;
      if (!loadWorldFile(cards[i].file, e)) tell(e), pick = -1;
      view::refreshColours();
      if (pick < -1 && cards[i].sides.size())
        for (auto& n : G.nat)
          if (n.alive && n.name == cards[i].sides[0]) jump(W.node[n.cap], clampv(700 / std::sqrt(n.cells + 200.f), 2.f, 16.f));
    }
    PopID();
  }
}

/* ---------- main menu ---------- */
void started() {
  menu = false;
  handOver();
  view::refreshColours();
  if (G.player >= 0) {
    auto& n = me();
    jump(W.node[n.cap], clampv(900 / std::sqrt(n.cells + 200), 2.f, 16.f));
    dip = G.player ? 0 : 1;
    float big = -1;  // open on whoever we have trouble with
    for (int i = 0; i < (int)G.nat.size(); i++)
      if (G.nat[i].alive && i != G.player && canHit(G.player, i) && power(i) > big) big = power(i), dip = i;
  }
  paused = true;
  tool = T_NONE;
  selTown = battleSel = -1;
  sel.clear();
  selFleet.clear();
  likeWho = -1;
  layerDirty = true;
}
static float aggr = 1;
static void menuWin() {
  auto d = GetIO().DisplaySize;
  GetBackgroundDrawList()->AddRectFilled({0, 0}, d, IM_COL32(4, 6, 9, 95));
  auto* L = GetBackgroundDrawList();
  outText(L, fBold, 74 * S, {d.x * .5f - fBold->CalcTextSizeA(74 * S, 1e9f, 0, "FAULT LINES").x / 2, 26 * S},
          IM_COL32(250, 247, 238, 255), "FAULT LINES");
  SetNextWindowPos({d.x / 2, 116 * S}, ImGuiCond_Always, {.5f, 0});
  SetNextWindowSize({std::min(680 * S, d.x - 20), std::min(640 * S, d.y - 130 * S)});
  Begin("##menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  if (Checkbox("I just want to expand. Let ministers run the economy, factories, building and recruiting", &handsOff))
    savePrefs();
  tip("You can hire or dismiss each one under Ministers at any time.");
  PushFont(fHead, 18 * S);
  if (BeginTabBar("m")) {
    if (BeginTabItem("Quick start")) {
      PopFont();
      quickTab();
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (BeginTabItem("Create your own")) {
      PopFont();
      PushTextWrapPos();
      TextDisabled("A new country, an uprising, or a militant group, anywhere on Earth. You can also do this later in any game.");
      PopTextWrapPos();
      if (!G.scene.empty() && Button("Use today's world instead")) newGame(-1, aggr), view::refreshColours();
      if (facForm()) menu = false, paused = true, handOver();
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (BeginTabItem("Play a country")) {
      PopFont();
      static char f[48] = "";
      static int pick = -1;
      SetNextItemWidth(-1);
      InputTextWithHint("##s", "Search countries and armed groups", f, 48);
      BeginChild("l", {0, -74 * S}, ImGuiChildFlags_Borders);
      static vector<std::pair<float, int>> l;
      static vector<Nation> mn;  // countries and armed groups of today, kept while a scenario is on screen
      if (l.empty() && G.scene.empty() && G.tick == 0) {
        mn = G.nat;
        for (size_t i = 0; i < mn.size(); i++)
          if (mn[i].alive) l.push_back({power((int)i), (int)i});
        std::sort(l.rbegin(), l.rend());
      }
      if (BeginTable("c", 3, ImGuiTableFlags_RowBg)) {
        TableSetupColumn("a", 0, 2);
        TableSetupColumn("b", 0, 1);
        TableSetupColumn("c", 0, 1.2f);
        int r = 0;
        for (auto& [pw, i] : l) {
          r++;
          auto& n = mn[i];
          if (*f && !ImStristr(n.name.c_str(), nullptr, f, nullptr)) continue;
          TableNextRow();
          TableNextColumn();
          PushID(i);
          auto p = GetCursorPos();
          if (Selectable("##x", pick == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick,
                         {0, 20 * S})) {
            pick = i;
            jump(W.node[n.cap], 5);
            if (IsMouseDoubleClicked(0)) newGame(i, aggr), started();
          }
          SetCursorPos(p);
          auto fp = GetCursorScreenPos();
          drawFlag(GetWindowDrawList(), {fp.x, fp.y + 1.5f * S}, 27 * S, n);
          Dummy({27 * S, 18 * S});
          SameLine();
          TextUnformatted(n.name.c_str());
          TableNextColumn();
          TextDisabled("rank %d", r);
          TableNextColumn();
          if (n.host >= 0)
            TextColored(cGold, "%s", KIND[n.kind]);
          else
            TextDisabled("%s", n.cont.c_str());
          PopID();
        }
        EndTable();
      }
      EndChild();
      SetNextItemWidth(220 * S);
      SliderFloat("How aggressive the world is", &aggr, .2f, 4, "%.1f");
      BeginDisabled(pick < 0);
      if (Button(pick >= 0 ? ("Play as " + mn[pick].name).c_str() : "Pick a country", {260 * S, 32 * S}))
        newGame(pick, aggr), started();
      EndDisabled();
      SameLine();
      if (Button("Just watch the world", {190 * S, 32 * S})) newGame(-1, aggr), started(), jump({1950, W.y0 + 640}, 2);
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (BeginTabItem("Take power")) {
      PopFont();
      menuParty(aggr);
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (BeginTabItem("Run a company")) {
      PopFont();
      menuCorp(aggr);
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    bool sc = BeginTabItem("Scenarios");
    if (sc) {
      PopFont();
      static int pick = -1, side = -1;
      static bool happen = true, others = false;
      if (pick < -1 && G.tick == 0 && cards.empty()) pick = -1;
      if (pick >= (int)scenarios.size() || (pick >= 0 && G.scene != scenarios[pick].title)) pick = -1;
      BeginChild("sl", {190 * S, 0}, ImGuiChildFlags_Borders);
      sharedList(pick);
      if (cards.size()) head("Wars from history");
      for (int i = 0; i < (int)scenarios.size(); i++) {
        auto& x = scenarios[i];
        PushID(i);
        auto p = GetCursorPos();
        if (Selectable("##s", pick == i, 0, {0, 40 * S})) {
          pick = i;
          newGame(-1, aggr, &x);
          view::refreshColours();
          V2 c = lonlat((float)x.lon, (float)x.lat);
          jump(c, (float)x.zoom);
          side = x.play.empty() ? -1 : typeIdx(x.play[0]);
        }
        SetCursorPos({p.x + 4 * S, p.y});
        PushFont(fHead, 17 * S);
        TextUnformatted(x.title.c_str());
        PopFont();
        SetCursorPos({p.x + 4 * S, p.y + 20 * S});
        TextDisabled("%d", x.y);
        SetCursorPos({p.x, p.y + 45 * S});
        PopID();
      }
      Dummy({1, 1});
      EndChild();
      SameLine();
      BeginGroup();
      if (pick < -1 && -2 - pick < (int)cards.size()) {
        auto& c = cards[-2 - pick];
        PushFont(fHead, 22 * S);
        TextUnformatted(c.title.c_str());
        PopFont();
        TextDisabled("%s%s", c.date.c_str(), c.by.empty() ? "" : (", by " + c.by).c_str());
        PushTextWrapPos();
        TextUnformatted(c.about.c_str());
        PopTextWrapPos();
        head("Your side");
        static int as = -1;
        if (as >= (int)G.nat.size()) as = -1;
        BeginChild("sd", {0, -44 * S});
        auto line = [&](int i) {
          PushID(i);
          auto p = GetCursorPos();
          if (Selectable("##n", as == i, 0, {0, 21 * S})) as = i, focus(W.node[G.nat[i].cap], 6);
          SetCursorPos(p);
          flagName(i, 27);
          SameLine(230 * S);
          TextDisabled("%d brigades", brigades(i));
          PopID();
        };
        std::set<int> dn;
        for (auto& n : c.sides)
          for (size_t i = 0; i < G.nat.size(); i++)
            if (G.nat[i].alive && G.nat[i].name == n && dn.insert((int)i).second) line((int)i);
        if (TreeNode("Everyone else")) {
          for (size_t i = 0; i < G.nat.size(); i++)
            if (G.nat[i].alive && !dn.count((int)i)) line((int)i);
          TreePop();
        }
        EndChild();
        BeginDisabled(as < 0 || !G.nat[as].alive);
        if (Button(as >= 0 ? ("Play as " + G.nat[as].name).c_str() : "Pick a side", {250 * S, 32 * S})) become(as), started();
        EndDisabled();
      } else if (pick < 0) {
        PushTextWrapPos();
        TextDisabled(
            "Pick a war. The map behind this window changes to show the borders of the time.\n\nGot a world file from a friend? "
            "Drop it anywhere on this window.");
        PopTextWrapPos();
      } else {
        auto& x = scenarios[pick];
        PushFont(fHead, 22 * S);
        TextUnformatted(x.title.c_str());
        PopFont();
        TextDisabled("%s", dateStr(0).c_str());
        PushTextWrapPos();
        TextUnformatted(x.about.c_str());
        PopTextWrapPos();
        head("Your side");
        BeginChild("pl", {0, -112 * S});
        auto line = [&](int i) {
          PushID(i);
          auto p = GetCursorPos();
          if (Selectable("##n", side == i, 0, {0, 21 * S})) side = i, focus(W.node[G.nat[i].cap], (float)x.zoom);
          SetCursorPos(p);
          flagName(i, 27);
          SameLine(230 * S);
          TextDisabled("%d brigades", brigades(i));
          PopID();
        };
        std::set<int> done;
        for (auto& c : x.play) {
          int i = typeIdx(c);
          if (i >= 0 && G.nat[i].alive) line(i), done.insert(i);
        }
        if (TreeNode("Every other country")) {
          vector<std::pair<string, int>> l;
          for (size_t i = 0; i < G.nat.size(); i++)
            if (G.nat[i].alive && !done.count((int)i)) l.push_back({G.nat[i].name, (int)i});
          std::sort(l.begin(), l.end());
          for (auto& q : l) line(q.second);
          TreePop();
        }
        EndChild();
        Checkbox("Countries join when they really did", &happen);
        tip("Real dates, as long as the countries involved still exist and aren't already friends. When it's your country, "
            "you're asked first.");
        Checkbox("Others may start wars of their own", &others);
        BeginDisabled(side < 0 || !G.nat[side].alive);
        if (Button(side >= 0 ? ("Play as " + G.nat[side].name).c_str() : "Pick a side", {250 * S, 32 * S})) {
          G.follow = happen;
          G.aiWars = others;
          become(side);
          started();
          if (done.count(side))
            jump(lonlat((float)x.lon, (float)x.lat), (float)x.zoom);  // one of the main sides: open on the war
          else
            cam.z = tzoom = (float)x.zoom;
        }
        EndDisabled();
        SameLine();
        if (Button("Just watch", {110 * S, 32 * S})) {
          G.follow = happen;
          G.aiWars = others;
          become(-1);
          started();
          jump(lonlat((float)x.lon, (float)x.lat), (float)x.zoom);
        }
      }
      EndGroup();
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (BeginTabItem("Load")) {
      PopFont();
      auto L1 = [&](const char* n, const char* f) {
        string p = saveDir + "/" + f;
        struct stat st;
        bool ok = !stat(p.c_str(), &st);
        BeginDisabled(!ok);
        if (Button(n, {240 * S, 32 * S})) {
          string e;
          if (loadGame(p, e))
            started();
          else
            tell(e);
        }
        EndDisabled();
        if (!ok) {
          SameLine();
          TextDisabled("empty");
        }
      };
      L1("Your last save", "quick.sav");
      L1("Autosave", "auto.sav");
      PushFont(fHead, 18 * S);
      EndTabItem();
    }
    if (G.tick > 0 && BeginTabItem("Back to the game")) {
      menu = false;
      EndTabItem();
    }
    if (TabItemButton("Quit")) quit = true;
    EndTabBar();
  }
  PopFont();
  End();
}
static void helpWin() {
  if (!helpOpen) return;
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, d.y / 2}, ImGuiCond_Appearing, {.5f, .5f});
  PushFont(fHead, 0);
  bool v = Begin("Controls", &helpOpen, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
  PopFont();
  if (v && BeginTable("k", 2)) {
    static const char* k[][2] = {{"Drag / WASD", "Move the map"},
                                 {"Scroll", "Zoom"},
                                 {"Click", "Select units, towns and battles"},
                                 {"Shift and drag", "Box select"},
                                 {"Right-click", "Send selected units or ships"},
                                 {"Shift and click", "Add to selection"},
                                 {"Space", "Pause"},
                                 {"1 to 5", "Speed"},
                                 {"M", "Change map view"},
                                 {"N", "Next map layer (Shift goes back)"},
                                 {"L", "Supply lines"},
                                 {"R", "Watch your war back"},
                                 {"Home", "Go to your capital"},
                                 {"Esc", "Cancel, then main menu"},
                                 {"F1", "Hide every window"},
                                 {"F5 / F9", "Save and load"}};
    for (auto& x : k) {
      TableNextRow();
      TableNextColumn();
      TextColored(cGold, "%s", x[0]);
      TableNextColumn();
      TextUnformatted(x[1]);
    }
    EndTable();
  }
  End();
}
static void lostWin() {
  if (!G.over) return;
  auto d = GetIO().DisplaySize;
  SetNextWindowPos({d.x / 2, d.y / 2}, ImGuiCond_Always, {.5f, .5f});
  PushFont(fHead, 0);
  Begin("Your side is gone", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
  PopFont();
  TextUnformatted(G.role.kind == 2   ? "The company is gone, and the phones have stopped ringing."
                  : G.role.kind == 1 ? "The country you wanted to run no longer exists."
                                     : "You hold no land and have no army left.");
  if (Button("Watch how it happened", {-1, 0})) G.over = false, replayGo();
  if (Button("Keep watching")) become(-1), view::refreshColours();
  SameLine();
  if (Button("Play someone else")) become(-1), open("Sandbox"), view::refreshColours();
  SameLine();
  if (Button("Main menu")) G.over = false, menu = true;
  End();
}

/* ---------- mouse and keys ---------- */
static int townAt(ImVec2 m, float r) {
  int b = -1;
  float bd = r * S;
  V2 w = view::unproject({m.x, m.y});
  for (int t = 0; t < W.NT; t++) {
    V2 d = W.node[t] - w;
    if (std::fabs(d.x) > 40 / cam.z + 1 || std::fabs(d.y) > 60 / cam.z + 1) continue;
    V2 p = view::project(W.node[t]);
    float q = std::hypot(p.x - m.x, p.y - m.y);
    if (q < bd) bd = q, b = t;
  }
  if (b < 0 && r > 100) {
    int c = W.cell(w);
    if (c >= 0 && W.area[c] != SEA) b = W.area[c];
  }
  return b;
}
void wheel(float y) {
  if (GetIO().WantCaptureMouse) return;
  tzoom = clampv(tzoom * std::pow(1.22f, y), .42f, 110.f);
  hoverP = GetIO().MousePos;
  fly = 0;
}
static void landAt(int t);
static void click(ImVec2 m) {
  bool sh = GetIO().KeyShift;
  V2 w = view::unproject({m.x, m.y});
  auto near = [&] { return townAt(m, 200); };
  switch (tool) {
    case T_BUILD: {
      int t = near();
      if (t >= 0) {
        res(build(G.player, t, (Build)toolArg), string(BLD[toolArg].name) + " started in " + W.town[t].name);
      }
      return;
    }
    case T_HOME: {
      int t = near();
      if (t >= 0) spec.town = t, tool = T_NONE, msgT = 0;
      return;
    }
    case T_GIVE: {
      int t = near();
      if (t >= 0) giveTown(t, brushNat);
      view::refreshColours();
      return;
    }
    case T_SPAWN: {
      int t = near();
      auto& n = G.nat[brushNat];
      if (t >= 0) {
        if (!n.alive) giveTown(t, brushNat);
        if (n.temps.size()) {
          auto& u = addUnit(brushNat, n.temps[std::min<int>(toolArg, (int)n.temps.size() - 1)], t);
          u.org = 1;
          if (brushNat != G.player) u.mode = ATTACK;
        }
      }
      return;
    }
    case T_SITE:
    case T_UNSITE: {
      int t = near();
      if (t >= 0) boxSite(boxC, t, tool == T_SITE ? siteStep : -siteStep), selTown = t;
      return;
    }
    case T_OFFICE: {
      int t = near();
      if (t < 0 || G.role.kind != 1) return;
      if (hold(t) != G.role.nat)
        tell("That town is in another country");
      else if (G.role.branch[t] >= 5)
        tell("Five is the most a town can have");
      else
        G.role.branch[t]++, layerDirty = true;
      return;
    }
    case T_KILL:
      if (chipHover >= 0) {
        for (int i : chips[chipHover].ids)
          if (auto* u = unitById(i)) u->dead = true;
        removeDead();
      }
      return;
    case T_LAND: {
      int t = near();
      if (t >= 0) landAt(t);
      return;
    }
    case T_FLEET: {
      int t = near();
      if (t < 0) return;
      if (!atWar(G.player, hold(t)) || W.link[t].empty()) {
        tell("Pick a port of someone you are at war with");
        return;
      }
      for (int i : selFleet)
        if (auto* f = fleetById(i)) f->job = (FleetJob)toolArg, f->target = t, f->rest = false;
      tell(toolArg == J_SHELL ? "Heading for " + W.town[t].name + " to shell it"
                              : "Heading for " + W.town[t].name + " to close the port",
           false);
      tool = T_NONE;
      return;
    }
    case T_STRIKE:
      if (fleetHover >= 0 && canHit(G.player, fleetChips[fleetHover].nat)) {
        doStrike(fleetChips[fleetHover].w);
        return;
      }
      doStrike(chipHover >= 0 && canHit(G.player, chips[chipHover].nat) ? chips[chipHover].w : w);
      return;
    case T_AIR:
    case T_BASE: {
      int t = near();
      for (auto& s : G.squads)
        if (s.id == toolArg && t >= 0) {
          if (tool == T_BASE) {
            if (hold(t) != G.player || !G.ts[t].b[B_AIRBASE]) {
              tell("You need an air base there");
              return;
            }
            s.base = t;
            s.ready = 0;
          } else {
            if (!atWar(G.player, hold(t))) {
              tell("You are not at war with them");
              return;
            }
            if (len(W.node[t] - W.node[s.base]) * W.kmPer(W.node[t].y) > sqRange(s.kind)) {
              tell("Too far for this squadron");
              return;
            }
            s.target = t;
          }
          tool = T_NONE;
          msgT = 0;
        }
      return;
    }
    case T_TRAIN: {
      int t = near();
      if (t >= 0)
        res(hold(t) != G.player ? "Not your town"
                                : recruit(G.player, me().temps[std::min<int>(toolArg, (int)me().temps.size() - 1)], t),
            "Training has begun in " + W.town[t].name);
      tool = T_NONE;
      return;
    }
    default:
      break;
  }
  if (battleHover >= 0) {
    battleSel = battleHover;
    return;
  }
  if (fleetHover >= 0) {
    auto& c = fleetChips[fleetHover];
    if (!sh) selFleet.clear(), sel.clear();
    for (int i : c.ids) selFleet.insert(i);
    return;
  }
  if (chipHover >= 0) {
    auto& c = chips[chipHover];
    selFleet.clear();
    if (!sh) sel.clear();
    bool all = true;
    for (int i : c.ids) all &= sel.count(i) > 0;
    for (int i : c.ids)
      if (all && sh)
        sel.erase(i);
      else
        sel.insert(i);
    return;
  }
  int t = townAt(m, 26);
  if (t < 0 && (!sel.empty() || !selFleet.empty()) && !sh) {
    sel.clear();
    selFleet.clear();
    return;
  }
  if (t >= 0)
    selTown = t;
  else {
    int c = W.cell(w);
    if (c >= 0 && G.own[c] != SEA && layer == L_LIKES) {
      likeWho = G.own[c];
      return;
    }
    if (c >= 0 && G.own[c] != SEA && cam.z < 6) dip = G.own[c], selTown = -1;
    if (c >= 0 && G.own[c] != SEA && cam.z < 6 && G.player != dip) open("Diplomacy");
  }
}
void input(float dt) {
  auto& io = GetIO();
  if (!io.WantTextInput) {
    float k = 900 * S / cam.z * dt;
    auto dn = [&](ImGuiKey q) { return IsKeyDown(q); };
    if (!io.KeyCtrl) {
      if (dn(ImGuiKey_W) || dn(ImGuiKey_UpArrow)) cam.y -= k, fly = 0;
      if (dn(ImGuiKey_S) || dn(ImGuiKey_DownArrow)) cam.y += k, fly = 0;
      if (dn(ImGuiKey_A) || dn(ImGuiKey_LeftArrow)) cam.x -= k, fly = 0;
      if (dn(ImGuiKey_D) || dn(ImGuiKey_RightArrow)) cam.x += k, fly = 0;
    }
    auto hit = [&](ImGuiKey q) { return IsKeyPressed(q, false); };
    if (hit(ImGuiKey_F1)) hidden = !hidden;
    if (!menu) {
      if (hit(ImGuiKey_Space)) paused = !paused;
      for (int i = 0; i < 5; i++)
        if (hit((ImGuiKey)(ImGuiKey_1 + i))) speed = i + 1, paused = false;
      if (hit(ImGuiKey_M)) style.mode = style.mode > 3 ? 0 : (style.mode + 1) % 4;
      if (hit(ImGuiKey_N)) stepLayer(io.KeyShift ? -1 : 1);
      if (hit(ImGuiKey_L)) style.supply = !style.supply;
      if (hit(ImGuiKey_R)) replayGo();
      if (hit(ImGuiKey_Home) && playing()) focus(W.node[me().cap], 8);
      if (hit(ImGuiKey_F5)) tell(saveGame(saveDir + "/quick.sav") ? "Saved" : "Couldn't write the save file", false);
      if (hit(ImGuiKey_F9)) {
        string e;
        Cam was = cam;
        if (loadGame(saveDir + "/quick.sav", e)) {
          started();
          jump({was.x, was.y}, was.z);
          tell("Loaded", false);
        } else
          tell(e);
      }
    }
    if (hit(ImGuiKey_Escape) && paperOpen >= 0)
      paperOpen = -1;
    else if (hit(ImGuiKey_Escape)) {
      if (tool != T_NONE)
        tool = T_NONE, msgT = 0;
      else if (!sel.empty() || !selFleet.empty())
        sel.clear(), selFleet.clear();
      else if (menu) {
        if (G.tick > 0) menu = false;
      } else
        menu = true, paused = true;
    }
  }
  static bool down = false, moved = false;
  static ImVec2 p0;
  ImVec2 m = io.MousePos;
  if (!io.WantCaptureMouse && IsMouseClicked(0)) {
    down = true;
    moved = false;
    p0 = m;
    boxing = io.KeyShift && tool == T_NONE;
    dragAt = view::unproject({m.x, m.y});
    fly = 0;
  }
  if (down) {
    if (std::hypot(m.x - p0.x, m.y - p0.y) > 5 * S) moved = true;
    if (tool == T_PAINT) {
      paint(view::unproject({m.x, m.y}), brushR, brushNat);
      static float rt = 0;
      rt -= dt;
      if (rt < 0) rt = .3f, view::refreshColours();
    } else if (moved && !boxing) {
      V2 a = view::unproject({m.x, m.y});
      cam.x += dragAt.x - a.x;
      cam.y += dragAt.y - a.y;
      view::project({0, 0});
    }
    if (boxing && moved) {
      auto* d = GetForegroundDrawList();
      d->AddRectFilled(p0, m, IM_COL32(120, 190, 255, 36));
      d->AddRect(p0, m, IM_COL32(170, 215, 255, 230));
    }
    if (!IsMouseDown(0)) {
      down = false;
      if (!moved && tool != T_PAINT)
        click(m);
      else if (boxing && moved) {
        float x0 = std::min(p0.x, m.x), x1 = std::max(p0.x, m.x), y0 = std::min(p0.y, m.y), y1 = std::max(p0.y, m.y);
        if (!io.KeyCtrl) sel.clear();
        for (auto& c : chips)
          if (c.s.x > x0 && c.s.x < x1 && c.s.y > y0 && c.s.y < y1 && (c.nat == G.player || G.player < 0))
            for (int i : c.ids) sel.insert(i);
        selFleet.clear();
        if (sel.empty())
          for (auto& c : fleetChips)
            if (c.s.x > x0 && c.s.x < x1 && c.s.y > y0 && c.s.y < y1 && (c.nat == G.player || G.player < 0))
              for (int i : c.ids) selFleet.insert(i);
      }
      boxing = false;
    }
  }
  if (!io.WantCaptureMouse && IsMouseClicked(1)) {
    if (tool != T_NONE)
      tool = T_NONE, msgT = 0;
    else if (!selFleet.empty() && G.player >= 0)
      sendFleets(view::unproject({m.x, m.y}), townAt(m, 26));
    else if (!sel.empty() && G.player >= 0) {
      V2 w = view::unproject({m.x, m.y});
      int ok = 0;
      string e;
      vector<int> stuck;
      for (int i : sel)
        if (auto* u = unitById(i))
          if (u->nat == G.player) {
            string x = orderTo(*u, w);
            if (x.empty())
              ok++, u->mode = MANUAL;
            else
              e = x, stuck.push_back(i);
          }
      int c = W.cell(w), at = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
      if (!ok && at >= 0 && atWar(G.player, hold(at)) && W.link[at].size() && seaLift(G.player) > 0) {  // the only way is by sea
        landAt(at);
        return;
      }
      if (!ok && !e.empty())
        tell(e);
      else if (ok)
        G.booms.push_back({w, .5f, 3});
    }
  }
  if (cam.z != tzoom) {
    float z = cam.z * std::pow(tzoom / cam.z, std::min(1.f, dt * 11));
    if (std::fabs(z / tzoom - 1) < .002f) z = tzoom;
    if (fly <= 0 && hoverP.x > 0) {
      V2 a = view::unproject({hoverP.x, hoverP.y});
      float r = cam.z / z;
      cam.x = a.x + (cam.x - a.x) * r;
      cam.y = a.y + (cam.y - a.y) * r;
    }
    cam.z = z;
  }
  if (fly > 0) {
    float q = std::min(1.f, dt * 6);
    cam.x += (flyTo.x - cam.x) * q;
    cam.y += (flyTo.y - cam.y) * q;
    if (std::hypot(flyTo.x - cam.x, flyTo.y - cam.y) * cam.z < 1) fly = 0;
  }
  float s = clampv((cam.z - 9) / 34, 0.f, 1.f);
  cam.tilt = .74f * s * s * (3 - 2 * s);
  cam.x = clampv(cam.x, 0.f, 3600.f);
  cam.y = clampv(cam.y, W.y0 + 40, W.y0 + W.ny * W.U - 40);
  if (menu && cam.z < 6) cam.x += dt * 1.6f / cam.z * 3;
}
void afterTicks() {
  static int d = -1;
  if (G.day() / 30 != d) {
    if (d >= 0 && G.day() > 0) saveGame(saveDir + "/auto.sav");
    d = G.day() / 30;
  }
}
void frame(float dt) {
  style.time += dt;
  if (replaying) {
    float keep = S;
    int w, h;
    bool f = filming(w, h);
    if (f) S = std::min(w, h) / 1080.f * 1.75f;
    drawMap(dt);
    S = keep;
    replayDraw(saveDir + "/../videos");
    if (!f) snd::frame(dt, .5f, false);
    return;
  }
  {
    static float heat = 0;
    float w = 0;
    for (auto& b : G.battles)
      if (G.player >= 0 && (b.A.nat == G.player || b.D.nat == G.player)) w += .16f;
    if (playing() && inWar(G.player)) w += .30f;
    for (auto& c : G.clashes)
      if (c.a == G.player || c.b == G.player) w += .12f + c.heat * .004f;
    heat += (std::min(1.f, w) - heat) * std::min(1.f, dt * .25f);
    snd::frame(dt, heat, menu);
    static size_t asks = 0;
    if (G.asks.size() > asks) snd::ui(G.asks.back().kind == 0 || G.asks.back().kind == 8 ? snd::ALERT : snd::MSG, .8f);
    asks = G.asks.size();
    if (GetIO().MouseClicked[0] && GetIO().WantCaptureMouse) snd::ui(snd::CLICK);
  }
  static size_t wk = 0;
  size_t k = G.wars.size() * 131 + G.nat.size();
  for (auto& w : G.wars) k = k * 31 + w.A.size() * 7 + w.B.size() + w.id;
  for (auto& c : G.clashes) k = k * 31 + c.a * 257 + c.b;
  if (k != wk) wk = k, view::refreshColours();
  refreshLayer(dt);
  newsFrame(dt);
  drawMap(dt);
  if (!menu && !bare) newsCard();
  auto* fd = GetBackgroundDrawList();
  if ((on("Factions") || menu) && specInit && spec.town >= 0) {
    V2 c = W.node[spec.town];
    vector<ImVec2> v;
    for (int i = 0; i < 64; i++) {
      V2 p = view::project({c.x + std::cos(i * .0982f) * spec.radius, c.y + std::sin(i * .0982f) * spec.radius});
      v.push_back({p.x, p.y});
    }
    fd->AddPolyline(v.data(), 64, IM_COL32(255, 214, 100, 230), ImDrawFlags_Closed, 2 * S);
  }
  if (tool == T_PAINT) {
    V2 w = view::unproject({GetIO().MousePos.x, GetIO().MousePos.y});
    vector<ImVec2> v;
    for (int i = 0; i < 40; i++) {
      V2 p = view::project({w.x + std::cos(i * .157f) * brushR, w.y + std::sin(i * .157f) * brushR});
      v.push_back({p.x, p.y});
    }
    fd->AddPolyline(v.data(), 40, IM_COL32(255, 255, 255, 220), ImDrawFlags_Closed, 1.5f * S);
  }
  if (menu) {
    if (tool != T_HOME) menuWin();
  } else if (!hidden) {
    roleMarks();
    topBar();
    if (playing()) {
      armyWin();
      airWin();
      navyWin();
      strikeWin();
      logWin();
      prodWin();
      resWin();
      ecoWin();
      polWin();
      conWin();
      formWin();
      techWin();
      staffWin();
    }
    dipWin();
    statWin();
    facWin();
    sandWin();
    townWin();
    battleWin();
    newsWin();
    if (flagSheet) sheet();
    if (playing()) nationsWin(), nukeWin(), formNotice();
    underWin();
    partyWin();
    corpWin();
    politicsWin();
    papersWin();
    msgsWin();
    shareWin();
    if (!newsMap) stepsWin();
    selPanel();
    fleetPanel();
    msgToast();
    layerPanel();
    lostWin();
  }
  if (!menu && !bare) askWin(), strikeAsk(), paperWin();
  drawAim();
  helpWin();
  if (msgT > 0) {
    if (tool == T_NONE) msgT -= dt;
    auto d = GetIO().DisplaySize;
    ImVec2 z = fHead->CalcTextSizeA(19 * S, 1e9f, 0, msg.c_str());
    ImVec2 p = {d.x / 2 - z.x / 2, 74 * S};
    auto* f = GetForegroundDrawList();
    f->AddRectFilled({p.x - 14 * S, p.y - 5 * S}, {p.x + z.x + 14 * S, p.y + z.y + 6 * S}, IM_COL32(9, 11, 14, 235));
    f->AddRectFilled({p.x - 14 * S, p.y - 5 * S}, {p.x - 10 * S, p.y + z.y + 6 * S},
                     msgBad ? IM_COL32(235, 105, 92, 255) : IM_COL32(120, 200, 125, 255));
    f->AddText(fHead, 19 * S, p, IM_COL32(245, 245, 240, 255), msg.c_str());
  }
}
}  // namespace ui
