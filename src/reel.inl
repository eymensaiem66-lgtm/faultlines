// Filming to a script: --reel FILE --cine OUT.mp4. Smooth camera moves and countries lighting up on cue, at a steady 30
// frames a second however slow the computer is. Needs ffmpeg. The words it understands are in tools/reels.
struct ReelKey {
  float t, x, y, z;
  bool cut;
};
struct Reel {
  std::vector<ReelKey> key;
  std::vector<std::pair<float, std::vector<string>>> cue;
  float dur = 5, speed = 0, acc = 0, d0 = 0, d1 = -1, t0 = 0, t1 = 0;
  size_t next = 0;
  int frame = 0;
  FILE* out = nullptr;
  bool load(const string& f) {
    FILE* h = fopen(f.c_str(), "r");
    if (!h) return false;
    char b[400];
    while (fgets(b, 400, h)) {
      std::vector<string> w;
      for (char* q = strtok(b, " \t\r\n"); q; q = strtok(nullptr, " \t\r\n")) w.push_back(q);
      if (w.empty() || w[0][0] == '#') continue;
      if (w[0] == "dur")
        dur = (float)atof(w[1].c_str());
      else if (w[0] == "key" && w.size() > 4) {
        V2 p = lonlat((float)atof(w[2].c_str()), (float)atof(w[3].c_str()));
        key.push_back({(float)atof(w[1].c_str()), p.x, p.y, (float)std::log(atof(w[4].c_str())), w.size() > 5});
      } else if (w.size() > 1)
        cue.push_back({(float)atof(w[1].c_str()), w});
    }
    fclose(h);
    std::stable_sort(cue.begin(), cue.end(), [](auto& a, auto& b) { return a.first < b.first; });
    return key.size() > 0;
  }
  void aim(float t) {  // one smooth curve through the keys, broken only where a cut is asked for
    size_t i = 0;
    while (i + 1 < key.size() && key[i + 1].t <= t) i++;
    auto& a = key[i];
    float v[3] = {a.x, a.y, a.z};
    if (i + 1 < key.size() && !key[i + 1].cut) {
      auto& b = key[i + 1];
      float h = b.t - a.t, u = clampv((t - a.t) / h, 0.f, 1.f);
      auto at = [](const ReelKey& k, int c) { return c == 0 ? k.x : c == 1 ? k.y : k.z; };
      for (int c = 0; c < 3; c++) {
        auto slope = [&](size_t k) {
          bool l = k > 0 && !key[k].cut, r = k + 1 < key.size() && !key[k + 1].cut;
          if (!l || !r) return 0.f;
          float s0 = (at(key[k], c) - at(key[k - 1], c)) / (key[k].t - key[k - 1].t),
                s1 = (at(key[k + 1], c) - at(key[k], c)) / (key[k + 1].t - key[k].t);
          return s0 * s1 <= 0 ? 0.f : 2 * s0 * s1 / (s0 + s1);  // never swings past a key
        };
        float p0 = at(a, c), p1 = at(b, c), m0 = slope(i) * h, m1 = slope(i + 1) * h, u2 = u * u, u3 = u2 * u;
        v[c] = (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * m0 + (3 * u2 - 2 * u3) * p1 + (u3 - u2) * m1;
      }
    }
    ui::cam.x = v[0], ui::cam.y = v[1], ui::cam.z = std::exp(v[2]);
    float s = clampv((ui::cam.z - 9) / 34, 0.f, 1.f);
    ui::cam.tilt = ui::replaying ? 0 : .74f * s * s * (3 - 2 * s);
    ui::focus({v[0], v[1]}, ui::cam.z);
  }
  void cues(float t) {
    while (next < cue.size() && cue[next].first <= t + 1e-4f) {
      auto& w = cue[next++].second;
      auto num = [&](size_t i) { return i < w.size() ? (float)atof(w[i].c_str()) : 0.f; };
      auto nat = [&](size_t i) { return i < w.size() ? typeIdx(w[i]) : -1; };
      if (w[0] == "cast")
        for (size_t i = 2; i < w.size(); i++) ui::castOn(nat(i), t);
      else if (w[0] == "uncast")
        for (size_t i = 2; i < w.size(); i++) ui::castOff(nat(i));
      else if (w[0] == "beam")
        ui::castBeam(nat(3), nat(4), num(1), num(2), w.size() > 5);
      else if (w[0] == "ship")
        ui::castShip(lonlat(num(3), num(4)), lonlat(num(5), num(6)), num(1), num(2));
      else if (w[0] == "speed")
        speed = num(2);
      else if (w[0] == "layer")
        ui::showLayer((int)num(2));
      else if (w[0] == "news")
        ui::newsStyle(num(2) > 0);
      else if (w[0] == "mode")
        ui::style.mode = (int)num(2);
      else if (w[0] == "days")
        t0 = num(1), t1 = num(2), d0 = num(3), d1 = num(4);
      else if (w[0] == "take") {  // land changes hands: winner, loser, and the corners of a box if it's only part of it
        int a = nat(2), b = nat(3);
        V2 p0 = lonlat(num(4), num(7)), p1 = lonlat(num(6), num(5));
        for (int c = 0; a >= 0 && c < W.W * W.H; c++) {
          if (W.area[c] == SEA || G.own[c] != b) continue;
          V2 p = W.cellPos(c);
          if (w.size() > 7 && (p.x < p0.x || p.x > p1.x || p.y < p0.y || p.y > p1.y)) continue;
          setCell(c, (uint16_t)a);
        }
      }else if (w[0] == "strike") {
        for (int k = 0; k < W.NT; k++)
          if (W.town[k].name == w[5]) {
            G.freeAll = true;
            string e = strike(nat(2), (int)num(3), (int)num(4), W.node[k], -1);
            if (!e.empty()) printf("strike: %s\n", e.c_str());
            break;
          }
      }
    }
  }
};
