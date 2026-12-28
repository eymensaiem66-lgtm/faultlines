// Headless check: runs the world with no window and reports what happened.
#include "game.h"
#include <chrono>
int main(int c, char** v) {
  int c_ = c;
  string e;
  if (!loadWorld("assets", e)) {
    puts(e.c_str());
    return 1;
  }
  loadLayers("assets");
  loadFormables("assets");
  loadEconomy("assets");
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
  loadParties("assets");
  loadScenarios("assets/scenarios");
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
  if (which == 8) {  // strikes below the level of war, and the press that covers them
    newGame(typeIdx(c > 2 ? v[2] : "ISR"), 1);
    int a = G.player, b = typeIdx(c > 3 ? v[3] : "IRN"), days = c > 4 ? atoi(v[4]) : 120;
    G.aiWars = c > 5;
    if (!G.aiWars) puts(startClash(b, a).c_str());
    std::map<string, int> n;
    run("clash", days, [&](int d) {
      if (d % 10 == 9)
        for (auto& x : G.clashes)
          printf("  d%d %s-%s heat %.0f %s hits %d/%d dealt %.1f/%.1f\n", d + 1, G.nat[x.a].name.c_str(), G.nat[x.b].name.c_str(),
                 x.heat, clashStep(x), x.hits[0], x.hits[1], x.dealt[0], x.dealt[1]);
    });
    for (auto& l : G.log)
      if (l.kind >= 3 || l.mine) printf("  %s: %s\n", dateStr(l.tick).c_str(), l.t.c_str());
    for (auto& p : G.papers)
      printf("\n%s, %s\n  %s\n  %s\n  %s\n", p.paper.c_str(), dateStr(p.tick).c_str(), p.head.c_str(), p.sub.c_str(),
             p.body.c_str());
    for (auto& m : G.msgs) printf("\n%s of %s: %s\n", leaderName(m.from).c_str(), G.nat[m.from].name.c_str(), m.text.c_str());
    size_t z = rec.base.size() * 4;
    for (auto& d : rec.days) z += d.runs.size() * 4 + d.dots.size() * sizeof(ReplayDot);
    string e;
    printf("\ntape %zu days %.1f MB, save %d load %d %s\n", rec.days.size(), z / 1e6, saveGame("/tmp/t.sav"),
           loadGame("/tmp/t.sav", e), e.c_str());
    printf("after load %zu days\n", rec.days.size());
    WorldCard k;
    k.title = "Test";
    printf("share %d ", shareWorld("/tmp/t.flworld", k));
    printf("read %d %s load %d\n", readCard("/tmp/t.flworld", k), k.title.c_str(), loadWorldFile("/tmp/t.flworld", e));
    vector<uint8_t> raw;
    FILE* f = fopen("/tmp/t.flworld", "rb");
    for (int ch; (ch = fgetc(f)) != EOF;) raw.push_back((uint8_t)ch);
    fclose(f);
    int bad = 0, ran = 0;
    srand(5);
    for (int i = 0; i < 60; i++) {  // damage it every way we can think of: it must refuse, never crash
      auto q = raw;
      if (i % 3 == 0)
        q.resize(rand() % q.size());
      else
        for (int j = 0; j < 1 + i / 12; j++)
          q[rand() % std::min<size_t>(q.size(), i % 3 == 1 ? 900000 : q.size())] = (uint8_t)rand();
      f = fopen("/tmp/t2.flworld", "wb");
      fwrite(q.data(), 1, q.size(), f);
      fclose(f);
      if (loadWorldFile("/tmp/t2.flworld", e)) {
        ran++;
        for (int j = 0; j < 40; j++) step();
      } else
        bad++;
    }
    printf("damaged files: %d refused, %d loaded and ran\n", bad, ran);
  }
  if (which == 7) {  // the sea: who fights, who lands, who starves
    const Scenario* sc = nullptr;
    for (auto& s : scenarios)
      if (c > 2 && s.file == string(v[2]) + ".txt") sc = &s;
    newGame(-1, 1, sc);
    if (!sc && c > 4) puts(declareWar(typeIdx(v[3]), typeIdx(v[4])).c_str());
    if (!sc) G.aiWars = 0;
    int days = c > 5 ? atoi(v[5]) : 120;
    float n0 = 0;
    for (auto& n : G.nat) n0 += n.navy;
    std::map<string, int> seen;
    size_t lg = 0;
    int plans = 0, last = 0;
    run("sea", days, [&](int d) {
      for (auto& l : G.landings)
        if (l.id > last)
          last = l.id, plans++,
          printf("  d%d %s plans %d brigades %s -> %s\n", d, G.nat[l.nat].name.c_str(), (int)l.units.size(),
                 W.town[l.port].name.c_str(), W.town[l.town].name.c_str());
      if (d % 30 == 29) {
        float n1 = 0;
        for (auto& n : G.nat) n1 += n.navy;
        printf("d%d ships %.0f/%.0f fleets %zu landings %zu\n", d + 1, n1, n0, G.fleets.size(), G.landings.size());
        for (auto& n : G.nat)
          if (n.alive && inWar(int(&n - G.nat.data())) && (n.block > .1f || n.shipsLost > 1))
            printf("    %s blockade %.0f%% lost %.1f left %.1f\n", n.name.c_str(), n.block * 100, n.shipsLost, n.navy);
      }
    });
    (void)lg;
    for (auto& l : G.log)
      if (l.t.find("land") != string::npos || l.t.find("sea") != string::npos || l.t.find("sunk") != string::npos ||
          l.t.find("beach") != string::npos)
        printf("  %s: %s\n", dateStr(l.tick).c_str(), l.t.c_str());
    printf("plans %d\n", plans);
  }
  if (which == 5) {  // armed groups on the modern map
    loadParties("assets");
    loadScenarios("assets/scenarios");
    newGame(-1, 1);
    printf("%s", scenarioTrouble().c_str());
    auto show = [&] {
      for (size_t i = 0; i < G.nat.size(); i++) {
        auto& n = G.nat[i];
        if (n.host < 0) continue;
        string foes;
        for (int e : enemiesOf((int)i)) foes += " " + G.nat[e].name;
        printf("  %-24s %-5s from %-12s land %6.1fk towns %2zu brig %2d of host %3d home %-16s rockets %.0f drones %.0f  %s\n",
               n.name.c_str(), n.alive ? "" : "dead", G.nat[n.host].name.c_str(), n.cells * .0137, townsOf((int)i).size(),
               brigades((int)i), brigades(n.host), W.town[n.cap].name.c_str(), n.stock[ROCKET], n.stock[OWDRONE],
               foes.empty() ? "quiet" : ("fighting" + foes).c_str());
      }
    };
    show();
    int days = c > 2 ? atoi(v[2]) : 365;
    run("today", days, [&](int) {});
    show();
    for (auto& l : G.log)
      if (l.kind >= 3) printf("  %s: %s\n", dateStr(l.tick).c_str(), l.t.c_str());
  }
  if (which == 6) {  // how one army holds up: simtest 6 scenario CODE days
    for (auto& sc : scenarios) {
      if (sc.file != string(v[2]) + ".txt") continue;
      newGame(-1, 1, &sc);
      int n = typeIdx(v[3]);
      run("army", atoi(v[4]), [&](int d) {
        if (d % 15 != 14) return;
        if (c_ > 5) {
          std::map<string, int> w;
          for (auto& u : G.units)
            if (u.nat == n && u.cutoff && !u.dead)
              w[(u.a < W.NT ? W.town[u.a].name + (hold(u.a) == n ? "+" : "/" + G.nat[hold(u.a)].name) : string("sea"))]++;
          int src = 0, dep = 0;
          for (int t = 0; t < W.NT; t++)
            if (hold(t) == n)
              src += t == G.nat[n].cap || W.town[t].factory || G.ts[t].b[B_FACTORY], dep += G.ts[t].b[B_DEPOT] > 0;
          printf("   sources %d depots %d cap %s held by %s: ", src, dep, W.town[G.nat[n].cap].name.c_str(),
                 G.nat[hold(G.nat[n].cap)].name.c_str());
          int k = 0;
          for (auto& [a, b] : w)
            if (k++ < 14) printf("%s %d, ", a.c_str(), b);
          puts("");
        }
        auto& c = G.nat[n];
        float hp = 0, org = 0, sup = 0;
        int k = 0, cut = 0, rest = 0, at = 0, df = 0, abroad = 0;
        for (auto& u : G.units)
          if (u.nat == n && !u.dead)
            hp += u.hp, org += u.org, sup += u.sup, k++, cut += u.cutoff, rest += u.rest, at += u.fight == 2, df += u.fight == 1,
                abroad += u.a < W.NT && G.ts[u.a].legal != n;
        printf(
            "d%3d brig %3d hp %.2f org %.2f sup %.2f cut %d rest %d atk %d def %d abroad %d land %.0f men %.0f train %zu rif "
            "%.0f truck %.0f gun %.0f shell %.0f money %.0f lost %.0fk towns %zu\n",
            d + 1, k, hp / k, org / k, sup / k, cut, rest, at, df, abroad, c.cells * .0137, c.men, c.train.size(), c.stock[RIFLE],
            c.stock[TRUCK], c.stock[GUN], c.stock[SHELL], c.money, c.lost / 1000, townsOf(n).size());
      });
    }
  }
  if (which == 4) {  // every weapon at a real target
    newGame(typeIdx("USA"), .01f);
    int a = typeIdx("USA"), b = typeIdx("CHN");
    a = G.player = typeIdx("RUS"), b = typeIdx("UKR");
    declareWar(a, b);
    for (int i = 0; i < 30; i++) step();
    int t = G.nat[b].cap;
    for (int k = 0; k < BUILDN; k++) G.ts[t].b[k] = 3;
    for (int w = 0; w < STRIKES; w++) {
      V2 p = W.node[t];
      if (w == 1)
        for (auto& u : G.units)
          if (u.nat == b) {
            V2 f;
            if (strikeFrom(a, 1, u.p, f)) p = u.p;
          }
      float before = G.nat[a].stock[strikeDef(w).eq];
      size_t lg = G.log.size();
      string e = strike(a, w, 12, p, w == 1 ? 100 : -1);
      printf("%s: '%s' stock %.0f -> %.0f flights %zu\n", strikeName(w), e.c_str(), before, G.nat[a].stock[strikeDef(w).eq],
             G.flights.size());
      for (int i = 0; i < 40; i++) step();
      for (size_t i = lg; i < G.log.size(); i++)
        if (G.log[i].t.find("fired") != string::npos || G.log[i].t.find(" hit ") != string::npos ||
            G.log[i].t.find("shot down") != string::npos)
          printf("    %s\n", G.log[i].t.c_str());
    }
  }
  if (which == 9) {  // can everybody form something, and is anything free on day one
    newGame(-1, 1);
    int bad = 0;
    for (int n = 0; n < (int)G.nat.size(); n++) {
      if (!G.nat[n].alive) continue;
      auto l = formsOf(n);
      if (l.empty()) printf("NOTHING for %s\n", G.nat[n].name.c_str()), bad++;
      for (auto& f : l)
        if (formShare(n, f) * 100 >= f.at)
          printf("free: %s -> %s %.0f%%\n", G.nat[n].name.c_str(), f.name.c_str(), formShare(n, f) * 100);
    }
    printf("%zu formables, %d without\n", formables.size(), bad);
    for (auto& f : formables) {
      if (f.towns.size() < 2) printf("tiny: %s %zu\n", f.name.c_str(), f.towns.size());
      if (f.cap.size()) {
        bool ok = false;
        for (int t : f.towns) ok |= W.town[t].name == f.cap;
        if (!ok) printf("no such capital: %s in %s\n", f.cap.c_str(), f.name.c_str());
      }
    }
  }
  if (which == 10) {  // money
    newGame(typeIdx(c > 2 ? v[2] : "IRL"), 1);
    int days = c > 3 ? atoi(v[3]) : 365;
    auto show = [&] {
      printf("day %d  world:", G.day());
      for (int g = 0; g < GOODN; g++) printf(" %s %.2f", GOOD[g].key, G.world[g]);
      puts("");
      for (auto* k : {"USA", "CHN", "DEU", "IRL", "SAU", "IND", "NGA", "ARG", "UKR", "RUS", "PRK", "COD"}) {
        int n = typeIdx(k);
        auto& e = G.eco[n];
        auto& N = G.nat[n];
        float mn = 1;
        int mg = 0;
        for (int g = 0; g < GOODN; g++)
          if (e.met[g] < mn) mn = e.met[g], mg = g;
        printf(
            "%s idx %.2f jobless %.1f%% infl %.1f rate %.1f bond %.1f fx %.2f conf %.0f %s debt %.0f%% money %.0f net %.2f of "
            "%.2f bank %.1f shares %.2f trade %+.0f%% short %s %.2f stab %.0f\n",
            k, e.idx, e.jobless * 100, N.infl, e.rate, e.bond, N.fx, e.conf, rating(n), debtShare(n) * 100, N.money, N.lastNet,
            N.income, e.bank, e.shares, e.bal * 100, GOOD[mg].key, mn, N.stab);
      }
      std::map<string, int> r;
      vector<float> x, i;
      for (int n = 0; n < (int)G.nat.size(); n++)
        if (G.nat[n].alive && G.nat[n].kind == STATE) r[rating(n)]++, x.push_back(G.eco[n].idx), i.push_back(G.nat[n].infl);
      std::sort(x.begin(), x.end()), std::sort(i.begin(), i.end());
      for (auto& q : r) printf(" %s:%d", q.first.c_str(), q.second);
      printf("  idx %.2f %.2f %.2f  infl %.1f %.1f %.1f\n", x[x.size() / 10], x[x.size() / 2], x[x.size() * 9 / 10],
             i[i.size() / 10], i[i.size() / 2], i[i.size() * 9 / 10]);
    };
    for (int d = 0; d <= days; d++) {
      while (G.asks.size()) answer(G.asks[0].id, G.asks[0].kind == 3 ? 0 : 1);
      if (d == 1 || d == 30 || d == days / 2 || d == days) show();
      for (int k = 0; k < TICKS; k++) step();
    }
  }
  if (which == 12) {  // the levers a player pulls, and whether they do what they say
    auto go = [&](const char* name, std::function<void(int, Eco&, Nation&)> f, int days = 300) {
      newGame(typeIdx("IRL"), .2f);
      G.aiWars = 0;
      int n = G.player;
      for (int d = 0; d < days; d++) {
        while (G.asks.size()) answer(G.asks[0].id, (int)G.asks[0].opts.size() > 2 ? 2 : 1);
        if (d == 5) f(n, G.eco[n], G.nat[n]);
        for (int k = 0; k < TICKS; k++) step();
      }
      auto& e = G.eco[n];
      auto& N = G.nat[n];
      printf(
          "%-22s idx %.2f jobless %.1f infl %.1f rate %.1f fx %.2f conf %.0f %s net %+.2f bank %.1f shares %.2f workers %.2f biz "
          "%.2f mid %.2f stab %.0f crude price %.2f food met %.2f power met %.2f cars out %.4f imp %.4f\n",
          name, e.idx, e.jobless * 100, N.infl, e.rate, N.fx, e.conf, rating(n), N.lastNet, e.bank, e.shares, N.happy[WORKERS],
          N.happy[BUSINESS], N.happy[MIDDLE], N.stab, G.world[CRUDE], e.met[FOOD], e.met[POWER], e.out[CARS], e.imp[CARS]);
    };
    go("nothing", [](int, Eco&, Nation&) {});
    go("print 20%", [](int n, Eco&, Nation&) { setFreeBank(n, false), puts(printMoney(n, yearOf(n) * .2).c_str()); });
    go("default", [](int n, Eco&, Nation&) { stopPaying(n); });
    go("income tax up", [](int, Eco& e, Nation&) {
      for (float& b : e.band) b += .15f;
    });
    go("no sales tax", [](int, Eco& e, Nation&) { e.vat[0] = e.vat[1] = e.vat[2] = 0; });
    go("rate 15", [](int n, Eco& e, Nation&) { setFreeBank(n, false), e.rateAim = 15; });
    go("car tariff 100%", [](int, Eco& e, Nation&) { e.tar[CARS] = 1; });
    go("60 hour week", [](int, Eco& e, Nation&) { e.hours = 60; });
    go(
        "build cars x3",
        [](int n, Eco&, Nation& N) {
          N.money += 500;
          for (int i = 0; i < 3; i++) puts(invest(n, CARS).c_str());
        },
        420);
    go("crude subsidy, gas out", [](int, Eco& e, Nation&) { e.mix[PW_GAS] = 0; });
    go("sanctioned by all", [](int n, Eco&, Nation&) {
      for (auto& x : G.nat) x.sanction[n] = 1;
    });
    go("saudi pumps 40%", [](int, Eco&, Nation&) {
      for (auto* c : {"SAU", "IRQ", "ARE", "KWT", "IRN", "RUS"}) G.eco[typeIdx(c)].quota = .4f;
    });
    newGame(typeIdx("IRL"), 1);
    invest(G.player, CARS), nukeProgramme(G.player, 2);
    for (int k = 0; k < 200; k++) step();
    float a = G.eco[G.player].price[FOOD], b = G.nat[G.player].nuke;
    size_t j = G.jobs.size();
    bool sv = saveGame("/tmp/e.sav");
    string e;
    bool ld = loadGame("/tmp/e.sav", e);
    printf("save %d load %d same price %d nuke %d jobs %d\n", sv, ld, a == G.eco[G.player].price[FOOD], b == G.nat[G.player].nuke,
           j == G.jobs.size());
  }
  if (which == 11) {  // the end of the world
    newGame(typeIdx("USA"), 1);
    int a = typeIdx(c > 2 ? v[2] : "USA"), b = typeIdx(c > 3 ? v[3] : "RUS");
    for (int k = 0; k < 40; k++) step();
    auto g = nukeGuess(a, b, 3, c > 4 ? atoi(v[4]) : 1700);
    printf("guess: %d hits, %.0f million dead, %.0f come back, soot %.2f\n", g.hits, g.deaths, g.back, g.soot);
    printf("launch '%s'\n", nukeLaunch(a, b, 3, c > 4 ? atoi(v[4]) : 1700).c_str());
    for (int d = 0; d < 700; d++) {
      while (G.asks.size()) answer(G.asks[0].id, 1);
      if (d == 0 || d == 3 || d == 30 || d == 200 || d == 699) {
        float a = 0, b = 0, p = 0;
        for (int n = 0; n < (int)G.nat.size(); n++)
          if (G.nat[n].alive) a += G.nat[n].pop * G.eco[n].met[FOOD], b += G.nat[n].pop * G.eco[n].met[CROPS], p += G.nat[n].pop;
        auto& e = G.eco[typeIdx("NGA")];
        printf(
            "world pop %.0f food %.2f crops %.2f  NGA cap %.3f out %.3f need %.3f stock %.1f mul %.2f world bid %.2f offer "
            "%.2f\n",
            p, a / p, b / p, e.cap[CROPS], e.out[CROPS], e.need[CROPS], e.stock[CROPS], e.mul[CROPS], G.wanted[CROPS],
            G.offered[CROPS]);
      }
      if (d == 0 || d == 3 || d == 30 || d == 200 || d == 699)
        printf(
            "day %d soot %.2f dead %.0fm scars %zu crops %.2f food met: BRA %.2f NGA %.2f  %s pop %.0f idx %.2f  %s pop %.0f idx "
            "%.2f\n",
            G.day(), G.soot, G.nukeDead, G.scars.size(), G.world[CROPS], G.eco[typeIdx("BRA")].met[FOOD],
            G.eco[typeIdx("NGA")].met[FOOD], G.nat[a].name.c_str(), G.nat[a].pop, G.eco[a].idx, G.nat[b].name.c_str(),
            G.nat[b].pop, G.eco[b].idx);
      for (int k = 0; k < TICKS; k++) step();
    }
  }
  if (which == 3) {  // every scenario: does it load cleanly, and what happens
    loadParties("assets");
    loadScenarios("assets/scenarios");
    for (auto& sc : scenarios) {
      if (c > 2 && sc.file != string(v[2]) + ".txt") continue;
      newGame(-1, 1, &sc);
      int al = 0, tot = 0;
      for (auto& n : G.nat) al += n.alive;
      for (auto& u : G.units) tot += !u.dead;
      printf("\n== %s  %s  countries %d brigades %d\n", sc.title.c_str(), dateStr(0).c_str(), al, tot);
      printf("%s", scenarioTrouble().c_str());
      auto show = [&] {
        for (auto& p : sc.play) {
          int i = typeIdx(p);
          if (i < 0) {
            printf("   MISSING %s\n", p.c_str());
            continue;
          }
          auto& n = G.nat[i];
          printf("   %-26s %s land %7.0f brig %3d power %5.0f shells %.1f money %.1f %+.2f stab %.0f lost %.0fk cap %s\n",
                 n.name.c_str(), n.alive ? "" : "DEAD", n.cells * .0137, brigades(i), power(i),
                 n.stock[SHELL] / (n.want[SHELL] + 1), n.money, n.lastNet, n.stab, n.lost / 1000, W.town[n.cap].name.c_str());
        }
      };
      show();
      int days = c > 3 ? atoi(v[3]) : 120;
      run(sc.file.c_str(), days, [&](int) {});
      show();
      int k = 0;
      for (auto& l : G.log)
        if ((l.kind == 3 || l.kind == 4 || l.kind == 5) && k++ < 22)
          printf("     %s: %s\n", dateStr(l.tick).c_str(), l.t.c_str());
    }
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
