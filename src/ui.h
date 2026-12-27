// The interface: map symbols and every window.
#pragma once
#include "render.h"
#include "imgui.h"
namespace ui {
extern int battleSel;
extern Cam cam;
extern MapStyle style;
extern bool paused, menu, quit;
extern int speed;
void init(float scale, const string& assets, const string& saves);
void frame(float dt);
void input(float dt);
void wheel(float y);
void focus(V2 p, float z);
void open(const string& window);
void started();
void afterTicks();
void showLayer(int l);
}  // namespace ui
