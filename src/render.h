// The map picture: satellite ground, flowing control, roads and supply. Knows nothing about windows or buttons.
#pragma once
#include "game.h"
struct ImDrawList;
struct Cam {
  float x = 1950, y = 0, z = 1, tilt = 0;
};  // z is pixels per map unit
struct MapStyle {
  int mode = 0;
  bool supply = true, roads = true, borders = true, relief = true;
  float dim = 1, time = 0, night = 0;
  bool news = false;  // grey ground, black sea, colour only where something is happening
};
namespace view {
bool init(const string& assets, string& err);
void resize(int w, int h);  // window size in pixels
void draw(const Cam& c, const MapStyle& s);
V2 project(V2 p, float lift = 0);
V2 unproject(V2 s);
std::array<float, 4> bounds();
float height(V2 p);
unsigned loadTexture(const string& file, int* w = nullptr, int* h = nullptr);
void setLayer(bool town, const vector<std::array<float, 3>>& col);  // colours for map modes 4 (countries) and 5 (towns)
void refreshColours();                                              // call when wars, allies or the player change
int loading();
unsigned newsPhoto(V2 at, float zoom, const MapStyle& s, int w, int h);  // a grainy picture of the map, as a texture
void freeTexture(unsigned t);
void canvas(int w, int h);  // draw to a hidden picture of this size; 0 goes back to the window
void takeCanvas(vector<uint8_t>& rgb);
void showCanvas(int winW, int winH);
void saveArea(const string& file, int x, int y, int w, int h);
unsigned spriteTexture(int kind);  // 0 soft glow, 1 smoke puff, 2 ring
void blendAdd(ImDrawList* d, bool on);
void screenshot(const string& file);
}  // namespace view
