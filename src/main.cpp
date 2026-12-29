// Window, main loop and start-up. Run with --help to see the options used for testing.
#include "fx.h"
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
#include "reel.inl"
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
  if (o.count("sounds")) {
    snd::render(o["sounds"].c_str());
    return 0;
  }
  loadLayers(dir + "/assets");
  loadFormables(dir + "/assets");
  loadEconomy(dir + "/assets");
  loadParties(dir + "/assets");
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
  glfwSetDropCallback(win, [](GLFWwindow*, int n, const char** f) {
    for (int i = 0; i < n; i++) ui::dropped(f[i]);
  });
  if (!shot && !o.count("quiet")) snd::init();
  glfwSetScrollCallback(win, [](GLFWwindow*, double, double y) { ui::wheel((float)y); });
  ImGui_ImplGlfw_InitForOpenGL(win, true);
  ImGui_ImplOpenGL3_Init("#version 330");
  G.seed = shot ? (o.count("seed") ? (uint32_t)atoi(o["seed"].c_str()) : 7u)
                : (uint32_t)(glfwGetTime() * 1e6) + (uint32_t)time(nullptr);
  newGame(-1, 1);
  view::refreshColours();
  ui::cam.x = 2020;
  ui::cam.y = W.y0 + 560;
  ui::focus({2020, W.y0 + 560}, 2.6f);
  ui::cam.z = 2.6f;
  if (o.count("quick")) ui::quickStart(atoi(o["quick"].c_str()));
  if (shot || o.count("play") || o.count("scenario") || o.count("party") || o.count("corp")) {
    if (o.count("play")) {
      newGame(typeIdx(o["play"]), 1);
      ui::started();
    }
    if (o.count("scenario")) {
      for (auto& s : scenarios)
        if (s.file == o["scenario"] + ".txt") {
          if (o.count("seed")) G.seed = (uint32_t)atoi(o["seed"].c_str());
          newGame(-1, 1, &s);
          if (o.count("as") && !o.count("auto")) playAs(typeIdx(o["as"]));
          if (o.count("others")) G.aiWars = 1;
          V2 c = lonlat((float)s.lon, (float)s.lat);
          ui::started();
          ui::cam.x = c.x, ui::cam.y = c.y, ui::cam.z = (float)s.zoom;
        }
    }
    if (o.count("party")) {  // IRL:SD
      string c = o["party"], t = c.size() > 4 ? c.substr(4) : "";
      int n = typeIdx(c.substr(0, 3));
      if (n >= 0)
        for (int i = 0; i < (int)G.realm[n].p.size(); i++)
          if (G.realm[n].p[i].tag == t) beParty(n, i);
      ui::started();
      if (n >= 0) ui::cam.x = W.node[G.nat[n].cap].x, ui::cam.y = W.node[G.nat[n].cap].y, ui::cam.z = 7;
    }
    if (o.count("corp")) {  // 0:IRL
      int n = typeIdx(o["corp"].substr(2));
      float col[3] = {.35f, .65f, .9f};
      if (n >= 0) beCorp(foundCorp("Harbour Systems", (uint8_t)atoi(o["corp"].c_str()), G.nat[n].cap, col, 8));
      ui::started();
      if (n >= 0) ui::cam.x = W.node[G.nat[n].cap].x, ui::cam.y = W.node[G.nat[n].cap].y, ui::cam.z = 5;
    }
    if (o.count("war")) printf("war: %s\n", declareWar(G.player, typeIdx(o["war"])).c_str());
    if (o.count("attack"))
      for (auto& u : G.units)
        if (u.nat == G.player) u.mode = ATTACK;
    int d = o.count("days") ? atoi(o["days"].c_str()) : 0;
    if (o.count("staff"))
      G.staff.on = (uint8_t)atoi(o["staff"].c_str()), G.staff.aim = 2, G.staff.stance = ATTACK, G.staff.size = 1,
      G.staff.keep = 6;
    int me_ = G.player;
    if (o.count("auto")) G.player = -1;  // let the computer command everyone
    for (int i = 0; i < d * TICKS; i++) {
      step();
      while (G.asks.size() > (o.count("ask") ? 1 : 0)) answer(G.asks[0].id, 0);
      if (o.count("auto")) {
        if (o.count("track") && i % TICKS == 0) {  // who holds a town each day, and how much land its attacker has
          string l = o["track"] + ",";
          printf("day %d: %.0f cells", i / TICKS, (double)G.nat[typeIdx(o["as"])].cells);
          for (size_t p = 0, q; (q = l.find(',', p)) != string::npos; p = q + 1)
            for (int t = 0; t < W.NT; t++)
              if (W.town[t].name == l.substr(p, q - p)) printf(" %s=%s", W.town[t].name.c_str(), G.nat[hold(t)].name.c_str());
          puts("");
        }
      }
    }
    G.player = me_;
    if (o.count("auto") && o.count("as")) playAs(typeIdx(o["as"]));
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
    if (o.count("clash")) printf("clash: %s\n", startClash(typeIdx(o["clash"]), G.player).c_str());
    if (o.count("strike")) {  // weapon:count:town, as many as you like with commas
      string l = o["strike"];
      for (size_t i = 0; i < l.size();) {
        size_t j = l.find(',', i);
        if (j == string::npos) j = l.size();
        int wp = 4, ct = 6;
        char tn[64] = "";
        if (sscanf(l.substr(i, j - i).c_str(), "%d:%d:%63[^,]", &wp, &ct, tn) == 3)
          for (int t = 0; t < W.NT; t++)
            if (W.town[t].name == tn) {
              G.freeAll = true;
              printf("strike %s %s\n", tn, strike(G.player, wp, ct, W.node[t], -1).c_str());
              break;
            }
        i = j + 1;
      }
    }
    if (o.count("clean")) ui::clean();
    if (o.count("news")) ui::newsStyle(true);
    if (o.count("mode")) ui::style.mode = atoi(o["mode"].c_str());
    if (o.count("log"))
      for (auto& e : G.log)
        if (e.kind == 3 || e.kind == 4 || o["log"] == "2") printf("%d %s\n", e.tick / TICKS, e.t.c_str());
    if (o.count("replay")) {  // format:length:look, and make the film straight away
      int f = 0, l = 0, k = 0;
      sscanf(o["replay"].c_str(), "%d:%d:%d", &f, &l, &k);
      ui::replaySetup(f, l, k);
      printf("replay %d\n", ui::openReplay());
      if (o.count("film")) printf("film %d\n", ui::startFilm(o["film"]));
    }
    if (o.count("open")) {  // "Economy:3,Diplomacy"
      string w;
      for (char c : o["open"] + ",")
        if (c == ',')
          ui::open(w), w.clear();
        else
          w += c;
    }
    if (o.count("free")) G.freeAll = true;
    if (o.count("flags")) ui::flagSheet = true;
    if (o.count("form")) {  // take the land and proclaim it
      for (auto& f : formables)
        if (f.name == o["form"]) {
          for (int t : f.towns)
            if (hold(t) != G.player) giveTown(t, G.player);
          printf("form: %s\n", formNation(G.player, f, true).c_str());
          view::refreshColours();
          break;
        }
    }
    if (o.count("nuke")) {
      auto q = o["nuke"];
      printf("nuke: %s\n", nukeLaunch(G.player, typeIdx(q.substr(0, 3)), 3, q.size() > 4 ? atoi(q.c_str() + 4) : 20).c_str());
    }
    if (o.count("layer")) ui::showLayer(atoi(o["layer"].c_str()));
    string l = o["win"];
    for (size_t i = 0; i < l.size();) {
      size_t j = l.find(',', i);
      if (j == string::npos) j = l.size();
      ui::open(l.substr(i, j - i));
      i = j + 1;
    }
  }
  Reel reel;
  bool cine = o.count("reel") && o.count("cine") && reel.load(o["reel"]);
#ifndef _WIN32
  if (cine) {
    reel.out = popen(("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s " + std::to_string(w) + "x" + std::to_string(h) +
                      " -r 30 -i - -vf vflip -c:v libx264 -crf 13 -preset veryfast -pix_fmt yuv420p '" + o["cine"] + "'")
                         .c_str(),
                     "w");
    ui::clean();
  }
#endif
  cine = cine && reel.out;
  double last = glfwGetTime(), acc = 0;
  float live = o.count("live") ? (float)atof(o["live"].c_str()) : 0;  // keep the clock running for this long before the picture
  int every = o.count("every") ? atoi(o["every"].c_str()) : 0, film = 0;
  if (live > 0 && o.count("speed")) ui::speed = atoi(o["speed"].c_str());
  int fr = 0;
  double t0 = last;
  static const float sp[] = {0, 1.5f, 5, 12, 30, 70};
  while (!glfwWindowShouldClose(win) && !ui::quit) {
    glfwPollEvents();
    double now = glfwGetTime();
    float dt = (float)std::min(.1, now - last);
    last = now;
    if (shot) dt = .05f;
    bool ready = !view::loading() && reel.frame + fr > 3;
    if (cine) dt = ready ? 1 / 30.f : 1e-4f;
    int W_, H_;
    glfwGetFramebufferSize(win, &W_, &H_);
    if (W_ < 8 || H_ < 8) {
      glfwWaitEventsTimeout(.1);
      continue;
    }
    if (cine) ui::paused = reel.speed <= 0 || !ready, ui::speed = 4;
    if (!cine && !ui::paused && !ui::menu && !G.over) {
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
    int fw = 0, fh = 0;
    bool shoot = ui::filming(fw, fh);
    if (cine) shoot = true, fw = w, fh = h;
    if (shoot) dt = 1 / 30.f;
    view::resize(shoot ? fw : W_, shoot ? fh : H_);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    if (cine) ImGui::GetIO().DeltaTime = dt;
    if (shoot) {
      ImGui::GetIO().DisplaySize = {(float)fw, (float)fh};
      ImGui::GetIO().DisplayFramebufferScale = {1, 1};
    }
    ImGui::NewFrame();
    if (cine) {
      float t = reel.frame / 30.f;
      ui::castTime = t;
      reel.cues(t);
      if (ready && reel.speed > 0)
        for (reel.acc += reel.speed / 30; reel.acc >= 1; reel.acc--) step();
      if (ui::replaying)
        ui::replaySeek(reel.d0 + (reel.d1 - reel.d0) * clampv((t - reel.t0) / std::max(.01f, reel.t1 - reel.t0), 0.f, 1.f));
      reel.aim(t);
    } else if (ui::replaying)
      ui::replayFrame(dt, ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
    else
      ui::input(dt);
    ui::prepare();
    if (shoot) view::canvas(fw, fh);
    view::draw(ui::shaken(), ui::style);
    ui::frame(dt);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (shoot) {
      static vector<uint8_t> px;
      view::takeCanvas(px);
      if (cine) {
        if (!view::loading() && ready) fwrite(px.data(), 1, px.size(), reel.out), reel.frame++;
        fr++;
        if (reel.frame >= int(reel.dur * 30)) break;
        view::canvas(0, 0);
        continue;
      }
      view::showCanvas(W_, H_);
      ui::filmed(px.data());
    } else
      ui::afterDraw();
    if (shot) {
      fr++;
      if (live > 0 && fr > 14 && !view::loading()) ui::paused = false;
      int a_, b_;
      if (ui::filming(a_, b_)) continue;
      if (o.count("film")) {
        printf("made %s\n", ui::replayFile().c_str());
        break;
      }
      if (!ui::paused && live > 0) {
        live -= dt;
        if (every && film % every == 0) {
          char n[32];
          snprintf(n, 32, "%04d.png", film / every);
          view::screenshot(o["shot"] + n);
        }
        film++;
      }
      if (fr > 12 && live <= 0 && !view::loading()) {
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
#ifndef _WIN32
  if (reel.out) pclose(reel.out);
#endif
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwTerminate();
  fflush(nullptr);
  std::_Exit(0);  // tile threads are still waiting for work, so leave without tearing them down
}
