#pragma once
#include "ui.h"
#include "imgui_internal.h"
#include <set>
namespace ui {
struct Chip {
  vector<int> ids;
  int nat = 0, icon = 0;
  V2 w, s;
  float size = 0, org = 0, hp = 0, sup = 1;
  bool sel = false, fight = false;
};
struct FleetChip {
  vector<int> ids;
  int nat = 0;
  V2 w, s;
  float size = 0, ships = 0, org = 0;
  bool sel = false, fight = false;
};
extern vector<FleetChip> fleetChips;
extern int fleetHover;
extern std::set<int> selFleet;
extern vector<Chip> chips;
extern int chipHover, battleHover, battleSel, airShow, overlay;
extern std::set<int> sel;
extern bool showAll, showOrders, showUnits, boxing;
extern float S;
extern ImFont *fBody, *fHead, *fBold, *fNewsB, *fNewsS;  // the last two are for the news look
extern string newsLine;                                  // and what it says
V2 nationMid(int n);                                     // where its name goes
extern bool bare;                                        // no words over the map
extern std::map<int, float> cast;                        // who is in the picture and since when, when filming to a script
extern bool newsMap;                                     // the news layer is on
extern V2 newsAt;                                        // where the story is
void roundFlag(ImDrawList* d, ImVec2 c, float r, const Nation& N);
void newsEdges(ImVec2 o, ImVec2 z);
float newsWords(ImDrawList* d, float sz, ImVec2 p, float w, const string& t, float a, bool mid);
extern unsigned flagTex, emblemTex, glowTex;
extern float flagH;
extern const ImVec4 cGood, cBad, cGold, cDim, cBlue;
void drawMap(float dt);
void drawFlag(ImDrawList* d, ImVec2 p, float w, int n);
void drawFlag(ImDrawList* d, ImVec2 p, float w, const Nation& N);
void drawFlag(ImDrawList* d, ImVec2 p, float w, float h, const Flag& f);
void natoIcon(ImDrawList* d, ImVec2 a, ImVec2 b, int k, ImU32 c, float t);
ImU32 sideCol(int n, float a);
void outText(ImDrawList* d, ImFont* f, float sz, ImVec2 p, ImU32 c, const char* t, int a = 170);
string num(double v);
}  // namespace ui
