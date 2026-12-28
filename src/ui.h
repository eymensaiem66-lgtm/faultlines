// The interface: map symbols and every window.
#pragma once
#include "render.h"
#include "imgui.h"
namespace ui {
extern int battleSel;
extern Cam cam;
extern MapStyle style;
extern bool paused, menu, quit, replaying;
Cam shaken();  // the camera, plus whatever the explosions are doing to it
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
void castOn(int n, float t), castOff(int n);  // pick which countries are in the picture, for filming
void castBeam(int a, int b, float t0, float t1, bool blue);
void castShip(V2 a, V2 b, float t0, float t1);
extern float castTime;
void replaySeek(float day);
void clean();             // nothing but the map, for filming
void newsStyle(bool on);  // grey ground and black sea under any layer
extern bool crimeMap;     // draw where the drugs go
void prepare();           // before the map is drawn
void dropped(const char* file);
void afterDraw();
extern bool flagSheet;
void openFolder(const string& d);
bool quickStart(int i);
// playing the war back
bool openReplay();
void closeReplay();
void replayFrame(float dt, float w, float h);
void replayDraw(const string& videoDir);
bool startFilm(const string& dir);
bool filming(int& w, int& h);
float filmProgress();
void filmed(const uint8_t* rgb);
void replaySetup(int format, int length, int look);
string replayFile();
}  // namespace ui
