// The map picture: satellite ground, flowing control, roads and supply. Knows nothing about windows or buttons.
#pragma once
#include "game.h"
struct Cam {
  float x = 1950, y = 0, z = 1, tilt = 0;
};  // z is pixels per map unit
struct MapStyle {
  int mode = 0;
  bool supply = true, roads = true, borders = true, relief = true;
  float dim = 1, time = 0, night = 0;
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
void screenshot(const string& file);
}  // namespace view
