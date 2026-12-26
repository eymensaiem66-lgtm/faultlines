// Headless check: runs the world with no window and reports what happened.
#include "game.h"
#include <chrono>
int main(int c, char** v) {
  string e;
  if (!loadWorld("assets", e)) {
    puts(e.c_str());
    return 1;
  }
  auto run = [&](const char* tag, int days, std::function<void(int)> f) {
    auto t0 = std::chrono::steady_clock::now();
    double mx = 0;
    for (int d = 0; d < days; d++) {
      for (int k = 0; k < TICKS; k++) {
        auto a = std::chrono::steady_clock::now();
        step();
        mx = std::max(mx, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
      }
      while (G.asks.size()) answer(G.asks[0].id, G.asks[0].kind == 3 ? 0 : 1);
      f(d);
      for (auto& u : G.units)
        if (!(u.hp >= 0) || !(u.org >= 0) || !(u.p.x > -10)) {
          printf("BAD UNIT %s\n", u.name.c_str());
          exit(1);
        }
      for (auto& n : G.nat)
        if (!std::isfinite(n.money + n.steel + n.oil + n.men + n.stab)) {
          printf("BAD NATION %s\n", n.name.c_str());
          exit(1);
        }
    }
    printf("[%s] %d days, %.2f ms/tick, worst %.0f ms\n", tag, days,
           std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / days / TICKS, mx);
  };
  int which = c > 1 ? atoi(v[1]) : 0;
  auto cells = [](int n) { return (int)G.nat[n].cells; };
  if (which == 0) {
    newGame(-1, 1);
    {
      vector<float> v;
      for (auto& t : W.town) v.push_back(t.money / std::max(.001f, t.pop));
      std::sort(v.begin(), v.end());
      printf("money/pop q10 %.3f q50 %.3f q90 %.3f\n", v[v.size() / 10], v[v.size() / 2], v[v.size() * 9 / 10]);
    }
    run("world", 730, [&](int d) {
      if (d % 90 == 89) {
        int al = 0, br = 0, fk = 0;
        for (auto& n : G.nat) al += n.alive, br += n.alive && n.money <= 0, fk += n.alive && n.kind;
        float ls = 0, wt = 0;
        for (auto& n : G.nat)
          if (n.alive && inWar((int)(&n - G.nat.data()))) ls += n.stock[SHELL] / (n.want[SHELL] + 1), wt++;
        {
          float mu = 0, ms = 0;
          int k = 0;
          for (auto& t : G.ts) mu = std::max(mu, t.unrest);
          for (auto& n : G.nat)
            if (n.alive) ms += n.stab, k++;
          printf("maxunrest %.2f stab %.0f ", mu, ms / k);
        }
        printf(
            "day %d alive %d factions %d wars %zu battles %zu units %zu convoys %zu flights %zu broke %d shells %.2f tension "
            "%.0f\n",
            d + 1, al, fk, G.wars.size(), G.battles.size(), G.units.size(), G.convoys.size(), G.flights.size(), br,
            wt ? ls / wt : 0, G.tension);
      }
    });
    for (auto& l : G.log)
      if (l.t.find("uprising") != string::npos || l.t.find("fight against") != string::npos) printf("  * %s\n", l.t.c_str());
    for (int i = std::max(0, (int)G.log.size() - 25); i < (int)G.log.size(); i++)
      if (G.log[i].kind >= 3) printf("  %s: %s\n", dateStr(G.log[i].tick).c_str(), G.log[i].t.c_str());
  }
  auto duel = [&](const char* a, const char* b) {
    newGame(typeIdx(a), 0.01f);
    G.aiWars = 0;
    int x = typeIdx(a), y = typeIdx(b);
    for (auto& u : G.units)
      if (u.nat == x) u.mode = ATTACK;
    printf("\n%s (%.0f) v %s (%.0f) %s\n", a, power(x), b, power(y), declareWar(x, y).c_str());
    run(a, 240, [&](int d) {
      if (d % 20 == 19)
        printf(
            "  d%d cells %d/%d battles %zu sup %.2f lost %.0f/%.0f shells %.0f\n", d + 1, cells(x), cells(y), G.battles.size(),
            [&] {
              float s = 0;
              int k = 0;
              for (auto& u : G.units)
                if (u.nat == x) s += u.sup, k++;
              return k ? s / k : 0;
            }(),
            G.nat[x].lost, G.nat[y].lost, G.nat[x].stock[SHELL]);
    });
  };
  if (which == 1) {
    duel("TUR", "SYR");
    duel("POL", "BLR");
    duel("RUS", "UKR");
    duel("BRA", "PRY");
  }
  if (which == 2) {
    newGame(typeIdx("SYR"), .01f);
    FactionSpec f;
    f.name = "Free Coast";
    f.kind = UPRISING;
    f.ideo = DEMOCRACY;
    for (int t = 0; t < W.NT; t++)
      if (W.town[t].name == "Latakia" || W.town[t].name.find("Homs") != string::npos) f.town = t;
    f.radius = c > 2 ? atof(v[2]) : 5;
    f.force = c > 3 ? atoi(v[3]) : 8;
    f.sponsor = typeIdx("TUR");
    f.war = true;
    f.play = true;
    f.col[0] = f.col[1] = f.col[2] = .5f;
    int id = createFaction(f, e);
    printf("made %d %s home %s player %d\n", id, e.c_str(), W.town[f.town].name.c_str(), G.player);
    for (auto& u : G.units)
      if (u.nat == id) u.mode = c > 4 ? DEFEND : ATTACK;
    int sy = typeIdx("SYR");
    run("uprising", 200, [&](int d) {
      if (d % 20 == 19)
        printf("  d%d cells %d v %d brig %d v %d towns %zu money %.1f net %.2f shells %.0f stab %.0f alive %d\n", d + 1,
               cells(id), cells(sy), brigades(id), brigades(sy), townsOf(id).size(), G.nat[id].money, G.nat[id].lastNet,
               G.nat[id].stock[SHELL], G.nat[id].stab, G.nat[id].alive);
    });
    printf("save %d ", saveGame("/tmp/fl.sav"));
    int tk = G.tick;
    bool ok = loadGame("/tmp/fl.sav", e);
    printf("load %d %s same %d\n", ok, e.c_str(), tk == G.tick);
    step();
  }
  return 0;
}
