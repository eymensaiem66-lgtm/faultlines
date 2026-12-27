// Things that burn, fly and explode, and the noise they make.
#pragma once
#include "ui_int.h"
namespace fx {
void draw(ImDrawList* d, float dt, const std::array<float, 4>& bounds);
void reset();
extern float shake;  // how hard the ground is trembling, 0 to 1
void glow(V2 screen, float r, ImU32 c);
void flash(ImDrawList* d, V2 screen, float r, float k);
extern float speedK;  // seconds a missile takes on screen, by game speed
}  // namespace fx
namespace snd {
enum Id {
  ARTY,
  BOOM,
  BIGBOOM,
  LAUNCH,
  ROCKETS,
  JETPASS,
  FLAK,
  SPLASH,
  CLICK,
  ALERT,
  PAPER,
  MSG,
  RADIO,
  HORN,
  NUKEBOOM,
  SIREN,
  SNDN
};
bool init();
void play(Id s, V2 at, float gain = 1);  // heard by how close the camera is
void ui(Id s, float gain = 1);
void frame(float dt, float war, bool menu);  // war: 0 calm to 1 everything on fire
extern float music, effects;
extern bool mute;
void render(const char* dir);  // writes every sound to disk, for checking
}  // namespace snd
