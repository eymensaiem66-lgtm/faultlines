// Window, main loop and start-up. Run with --help to see the options used for testing.
#include "ui.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cstdlib>
#include <ctime>
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "stb_image.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
static void fail(const string& s) {
#ifdef _WIN32
  MessageBoxA(nullptr, s.c_str(), "Fault Lines", MB_ICONERROR);
#endif
  fprintf(stderr, "%s\n", s.c_str());
}
static string home(const char* a0) {
#ifdef _WIN32
  char b[MAX_PATH];
  GetModuleFileNameA(nullptr, b, MAX_PATH);
  string p = b;
#else
  string p = a0;
#endif
  size_t i = p.find_last_of("/\\");
  return i == string::npos ? "." : p.substr(0, i);
}
int main(int argc, char** argv) {
  std::map<string, string> o;
  for (int i = 1; i < argc; i++)
    if (!strncmp(argv[i], "--", 2)) {
      string k = argv[i] + 2;
      o[k] = i + 1 < argc && strncmp(argv[i + 1], "--", 2) ? argv[++i] : "1";
    }
  if (o.count("help")) {
    puts(
        "--play CODE  --war CODE  --attack  --days N  --at TOWN  --z ZOOM  --win A,B  --mode 0-3  --size WxH  --scenario FILE  "
        "--as CODE  "
        "--shot FILE.png");
    return 0;
  }
  string dir = home(argv[0]), err;
  if (FILE* f = fopen((dir + "/assets/world.bin").c_str(), "rb"))
    fclose(f);
  else
    dir = ".";
  if (!loadWorld(dir + "/assets", err)) {
    fail("Can't load the map. " + err + "\nKeep the assets folder next to the game.");
    return 1;
  }
  loadLayers(dir + "/assets");
  loadScenarios(dir + "/assets/scenarios");
  glfwSetErrorCallback([](int, const char* e) { fprintf(stderr, "%s\n", e); });
  if (!glfwInit()) {
    fail("Can't open a window on this computer.");
    return 1;
  }
  bool shot = o.count("shot");
  int w = 1600, h = 900;
  if (o.count("size")) sscanf(o["size"].c_str(), "%dx%d", &w, &h);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1);
  glfwWindowHint(GLFW_SAMPLES, shot ? 0 : 4);
  if (!shot) glfwWindowHint(GLFW_MAXIMIZED, 1);
  GLFWwindow* win = glfwCreateWindow(w, h, "Fault Lines", nullptr, nullptr);
  if (!win) {
    fail("This game needs a graphics card with OpenGL 3.3. Updating the graphics driver usually fixes this.");
    return 1;
  }
  glfwMakeContextCurrent(win);
  if (!gladLoadGL(glfwGetProcAddress)) {
    fail("Can't start OpenGL.");
    return 1;
  }
  glfwSwapInterval(shot ? 0 : 1);
  if (!view::init(dir + "/assets", err)) {
    fail(err);
    return 1;
  }
  ImGui::CreateContext();
  float sx = 1, sy = 1;
  glfwGetWindowContentScale(win, &sx, &sy);
  ui::init(o.count("ui") ? (float)atof(o["ui"].c_str()) : clampv(sx, 1.f, 3.f), dir + "/assets", dir + "/saves");
  glfwSetScrollCallback(win, [](GLFWwindow*, double, double y) { ui::wheel((float)y); });
  ImGui_ImplGlfw_InitForOpenGL(win, true);
  ImGui_ImplOpenGL3_Init("#version 330");
  G.seed = shot ? 7u : (uint32_t)(glfwGetTime() * 1e6) + (uint32_t)time(nullptr);
  newGame(-1, 1);
  view::refreshColours();
  ui::cam.x = 2020;
  ui::cam.y = W.y0 + 560;
  ui::focus({2020, W.y0 + 560}, 2.6f);
  ui::cam.z = 2.6f;
  if (shot || o.count("play") || o.count("scenario")) {
    if (o.count("play")) {
      newGame(typeIdx(o["play"]), 1);
      ui::started();
    }
    if (o.count("scenario")) {
      for (auto& s : scenarios)
        if (s.file == o["scenario"] + ".txt") {
          newGame(-1, 1, &s);
          if (o.count("as")) playAs(typeIdx(o["as"]));
          if (o.count("others")) G.aiWars = 1;
          V2 c = lonlat((float)s.lon, (float)s.lat);
          ui::started();
          ui::cam.x = c.x, ui::cam.y = c.y, ui::cam.z = (float)s.zoom;
        }
    }
    if (o.count("war")) printf("war: %s\n", declareWar(G.player, typeIdx(o["war"])).c_str());
    if (o.count("attack"))
      for (auto& u : G.units)
        if (u.nat == G.player) u.mode = ATTACK;
    int d = o.count("days") ? atoi(o["days"].c_str()) : 0;
    for (int i = 0; i < d * TICKS; i++) {
      step();
      while (G.asks.size() > (o.count("ask") ? 1 : 0)) answer(G.asks[0].id, 0);
    }
    if (o.count("at")) {
      for (int t = 0; t < W.NT; t++)
        if (W.town[t].name == o["at"]) {
          ui::cam.x = W.node[t].x;
          ui::cam.y = W.node[t].y;
          break;
        }
    }
    if (o.count("front") && G.battles.size()) {
      auto& b = G.battles[0];
      for (auto& x : G.battles)
        if (atWar(G.player, x.D.nat)) {
          b = x;
          break;
        }
      ui::cam.x = b.p.x;
      ui::cam.y = b.p.y;
    }
    if (o.count("battle") && G.battles.size())
      for (auto& x : G.battles)
        if (x.A.nat == G.player || x.D.nat == G.player) {
          ui::battleSel = x.id;
          ui::cam.x = x.p.x;
          ui::cam.y = x.p.y;
          break;
        }
    if (o.count("z")) ui::cam.z = (float)atof(o["z"].c_str());
    ui::focus({ui::cam.x, ui::cam.y}, ui::cam.z);
    if (o.count("mode")) ui::style.mode = atoi(o["mode"].c_str());
    if (o.count("layer")) ui::showLayer(atoi(o["layer"].c_str()));
    string l = o["win"];
    for (size_t i = 0; i < l.size();) {
      size_t j = l.find(',', i);
      if (j == string::npos) j = l.size();
      ui::open(l.substr(i, j - i));
      i = j + 1;
    }
  }
  double last = glfwGetTime(), acc = 0;
  int fr = 0;
  double t0 = last;
  static const float sp[] = {0, 1.5f, 5, 12, 30, 70};
  while (!glfwWindowShouldClose(win) && !ui::quit) {
    glfwPollEvents();
    double now = glfwGetTime();
    float dt = (float)std::min(.1, now - last);
    last = now;
    if (shot) dt = .05f;
    int W_, H_;
    glfwGetFramebufferSize(win, &W_, &H_);
    if (W_ < 8 || H_ < 8) {
      glfwWaitEventsTimeout(.1);
      continue;
    }
    if (!ui::paused && !ui::menu && !G.over) {
      acc = std::min(acc + dt * sp[ui::speed], 40.);
      double b = glfwGetTime();
      while (acc >= 1) {
        step();
        acc -= 1;
        if (glfwGetTime() - b > .014) {
          acc = std::min(acc, 2.);
          break;
        }
      }
      ui::afterTicks();
    }
    view::resize(W_, H_);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ui::input(dt);
    view::draw(ui::cam, ui::style);
    ui::frame(dt);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (shot) {
      fr++;
      if (fr > 12 && !view::loading()) {
        static int hold_ = 0;
        if (++hold_ > 4) {
          view::screenshot(o["shot"]);
          printf("%d frames, %.0f ms each\n", fr, (glfwGetTime() - t0) * 1000 / fr);
          break;
        }
      }
    }
    glfwSwapBuffers(win);
  }
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwTerminate();
  fflush(nullptr);
  std::_Exit(0);  // tile threads are still waiting for work, so leave without tearing them down
}
