// Things you aim yourself: air raids, rockets, attack drones, cruise and ballistic missiles.
#include "game.h"
//                                 stock       range  km/tick  town  troops  stopped
static const StrikeDef DEF[STRIKES] = {
    {"Air raid", BOMB, 0, 900, 0, 0, 0, "Your bombers and strike jets fly one raid, then go back to their usual job."},
    {"Rocket salvo", ROCKET, 110, 700, .12f, .75f, .04f,
     "Short reach, fired by the brigade nearest the target. Best against troops."},
    {"Attack drones", OWDRONE, 1500, 330, .45f, .35f, .34f, "Cheap and slow. Send a lot at once and some get through."},
    {"Cruise missiles", MISSILE, 1900, 1500, 1.1f, .6f, .19f, "Low and accurate. Good for picking off one building."},
    {"Ballistic missiles", BALLISTIC, 1300, 5200, 1.7f, .9f, .15f, "Very hard to stop, very expensive."},
    {"Nuclear missile", NUKE, 20000, 5200, 6, 4, .05f,
     "One warhead on the spot you click. For more than one, open the war room."}};
struct Salvo {
  int left = 0, all = 0, shot = 0, nat = -1, foe = -1, w = 0;
  float men = 0;
  int planes = 0;
  float ships = 0;
  string broke;
};
static std::map<int, Salvo> salvos;
const StrikeDef& strikeDef(int w) { return DEF[w]; }
bool strikeOK(int w) { return w == 0 ? year() >= 1915 : eqOK(DEF[w].eq); }
const char* strikeName(int w) {
  if (w == 4 && year() < 1950) return "Long range rockets";
  return DEF[w].name;
}
float strikeRange(int w) {
  if (w == 4) return year() < 1950 ? 330.f : year() < 1975 ? 650.f : DEF[w].range;
  if (w == 1 && year() < 1980) return 60;
  if (w == 5) return G.player >= 0 ? nukeRange(G.player) : 20000;
  return DEF[w].range;
}
static float kmBetween(V2 a, V2 b) { return len(a - b) * W.kmPer((a.y + b.y) / 2); }
// where a shot at p would come from: a base of yours or a friend's, or a brigade
bool strikeFrom(int n, int w, V2 p, V2& from) {
  float bd = strikeRange(w) + 1;
  bool ok = false;
  if (w == 1) {
    for (auto& u : G.units)
      if (!u.dead && u.nat == n && u.a < W.NT) {
        float d = kmBetween(u.p, p);
        if (d < bd) bd = d, from = u.p, ok = true;
      }
    return ok;
  }
  for (int t = 0; t < W.NT; t++) {
    auto& s = G.ts[t];
    if (!s.b[B_DEPOT] && !s.b[B_AIRBASE] && t != G.nat[n].cap) continue;
    if (s.hold != n && !friendly(n, s.hold)) continue;  // friends let you launch from their bases
    float d = kmBetween(W.node[t], p);
    if (d < bd) bd = d, from = W.node[t], ok = true;
  }
  if (!ok)  // launchers travelling with an army abroad
    for (auto& u : G.units)
      if (!u.dead && u.nat == n && !u.cutoff) {
        float d = kmBetween(u.p, p);
        if (d < bd) bd = d, from = u.p, ok = true;
      }
  return ok;
}
int raidReady(int n, V2 p, vector<int>* ids) {  // squadrons that could fly at p right now, closest first
  vector<std::pair<float, int>> l;
  for (auto& q : G.squads)
    if (q.nat == n && q.kind != 0 && q.base >= 0 && q.planes >= 2 && q.ready >= .5f) {
      float d = kmBetween(W.node[q.base], p);
      if (d < sqRange(q.kind)) l.push_back({d, q.id});
    }
  std::sort(l.begin(), l.end());
  if (ids)
    for (auto& x : l) ids->push_back(x.second);
  return (int)l.size();
}
int strikeFoe(int n, V2 p) {  // who gets hit there, or -1
  int c = W.cell(p);
  for (auto& u : G.units)
    if (!u.dead && canHit(n, u.nat) && len(u.p - p) < .8f) return u.nat;
  for (auto& f : G.fleets)
    if (canHit(n, f.nat) && len(f.p - p) < 1.6f) return f.nat;
  if (c >= 0 && G.own[c] != SEA && canHit(n, G.own[c])) return G.own[c];
  if (c >= 0 && W.area[c] != SEA && canHit(n, hold(W.area[c])) && len(W.node[W.area[c]] - p) < 1) return hold(W.area[c]);
  return -1;
}
string strike(int n, int w, int count, V2 p, int aim) {
  auto& N = G.nat[n];
  bool fr = G.freeAll && n == G.player;
  if (!strikeOK(w)) return "Nobody has these yet";
  int foe = strikeFoe(n, p);
  if (foe < 0) return "Nobody you are fighting is there";
  count = clampv(count, 1, 60);
  if (w == 0) {
    vector<int> ids;
    raidReady(n, p, &ids);
    if (ids.empty()) return "No bombers are ready and in range";
    if (N.oil < 1 && !fr) return "No fuel for the aircraft";
    int c = W.cell(p), t = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
    for (int i = 0; i < count && i < (int)ids.size(); i++)
      for (auto& q : G.squads)
        if (q.id == ids[i]) {
          Flight f;
          f.id = G.uid++;
          f.nat = n;
          f.sq = q.id;
          f.from = f.p = W.node[q.base];
          f.to = p;
          f.kind = q.kind;
          f.mission = M_STRIKE;
          f.target = std::max(0, t);
          f.aim = (int8_t)aim;
          f.manual = true;
          V2 d = p - f.from;
          f.ang = std::atan2(d.y, d.x);
          q.ready = 0;
          if (!fr) N.oil = std::max(0.f, N.oil - .12f * q.planes / 12);
          G.flights.push_back(f);
        }
    return "";
  }
  V2 from;
  if (!strikeFrom(n, w, p, from))
    return w == 1 ? "No brigade close enough. They reach " + std::to_string((int)strikeRange(w)) + " km"
                  : "Out of range. They reach " + std::to_string((int)strikeRange(w)) +
                        " km from a depot, an air base or your troops";
  auto e = DEF[w].eq;
  if (!fr) {
    count = std::min(count, (int)N.stock[e]);
    if (count < 1) return string("You have no ") + eqName(e) + ". Build some in Production";
    N.stock[e] -= count;
    N.used[e] += count;
  }
  if (w == 5) {
    if (N.nuke < 1 && !fr) return "You have no nuclear weapons";
    count = std::min(count, 5);
    if (!atWar(n, foe)) return "Declare war first, or use the war room";
    nukeUsed(n, foe);
  }
  int id = G.uid++;
  auto& s = salvos[id];
  s.left = s.all = count;
  s.nat = n;
  s.foe = foe;
  s.w = w;
  for (int i = 0; i < count; i++) {
    Flight f;
    f.id = G.uid++;
    f.nat = n;
    f.sq = -id;
    f.from = f.p = from;
    float a = rnd() * 6.28f, r = rnd() * (w == 1 ? .45f : w == 4 ? .22f : .10f);
    f.to = {p.x + std::cos(a) * r, p.y + std::sin(a) * r};
    f.kind = (uint8_t)(10 + w);
    f.mission = M_STRIKE;
    f.target = 0;
    f.aim = (int8_t)aim;
    f.t = -.05f * i * (w == 1 ? .5f : 1);
    V2 d = f.to - f.from;
    f.ang = std::atan2(d.y, d.x);
    G.flights.push_back(f);
  }
  return "";
}
static void land(Flight& f) {
  if (f.kind == 15) {
    nukeLand(f);
    return;
  }
  int w = f.kind - 10;
  auto& D = DEF[w];
  auto& N = G.nat[f.nat];
  auto& s = salvos[-f.sq];
  f.dead = true;
  // air defence: battalions and town batteries nearby each get a try
  float guns = 0;
  for (auto& u : G.units)
    if (!u.dead && canHit(f.nat, u.nat) && len(u.p - f.to) < 2.6f)
      for (uint8_t b : u.bns) guns += b == AIRDEF ? 1.f : 0;
  int c = W.cell(f.to), t = c >= 0 && W.area[c] != SEA ? W.area[c] : -1;
  for (int k = 0; k < W.NT && t >= 0; k++)
    if (G.ts[k].b[B_RAIL] && canHit(f.nat, hold(k)) && len(W.node[k] - f.to) < 1.6f) guns += G.ts[k].b[B_RAIL] * 1.4f;
  for (auto& x : G.fleets)
    if (canHit(f.nat, x.nat) && len(x.p - f.to) < 2) guns += x.ships * .22f;  // destroyers screen the big ships
  float early = w == 4 && year() < 1988 ? 0 : 1;
  if (rnd() < 1 - std::pow(1 - D.stop * early / (1 + .08f * N.tech[5]), guns)) {
    s.shot++;
    G.booms.push_back({f.to, .7f, 2, f.id});
  } else {
    float q = 1 + .06f * N.tech[5];
    G.booms.push_back({f.to, w == 1 ? 1.2f : 1.9f, 0, f.id});
    if (w > 1) recHit(f.to, w);
    if (t >= 0 && canHit(f.nat, hold(t)) && len(W.node[t] - f.to) < 1.2f) {
      auto& x = G.ts[t];
      x.hit = std::min(3.f, x.hit + .22f * D.town * q);
      x.unrest = std::min(1.f, x.unrest + .004f);
      int hit = -1;
      if (f.aim >= 0 && f.aim < BUILDN) {
        if (x.b[f.aim] && rnd() < .30f * D.town * q) hit = f.aim;
      } else if (f.aim < 0)
        for (int j = 0, k0 = rint_(BUILDN); j < BUILDN && hit < 0; j++)
          if (x.b[(k0 + j) % BUILDN] && rnd() < .07f * D.town * q) hit = (k0 + j) % BUILDN;
      if (hit >= 0) {
        x.b[hit]--;
        if (s.broke.find(BLD[hit].name) == string::npos) s.broke += (s.broke.empty() ? "" : ", ") + string(BLD[hit].name);
      }
      for (auto& g : G.squads)
        if (g.base == t && canHit(f.nat, g.nat) && (f.aim < 0 || f.aim == B_AIRBASE)) {
          float l = std::min(g.planes, .35f * D.town * q);
          g.planes -= l;
          s.planes += l > .3f;
          break;
        }
    }
    float R = w == 1 ? .75f : .6f, k = D.men * q * (f.aim == 100 ? 1.5f : f.aim >= 0 ? .5f : 1);
    for (auto& u : G.units)
      if (!u.dead && canHit(f.nat, u.nat) && len(u.p - f.to) < R) {
        float m = unitMen(u), cover = u.dug ? .6f : 1;
        u.org = std::max(0.f, u.org - .035f * k * cover);
        u.hp -= .011f * k * cover;
        G.nat[u.nat].lost += m - unitMen(u);
        s.men += m - unitMen(u);
        if (u.hp < .08f) u.dead = true, N.kills++;
      }
    if (w > 1) s.ships += hitShips(f.nat, f.to, 2, .28f * D.town);
    for (auto& v : G.convoys)
      if (canHit(f.nat, v.nat) && len(v.p - f.to) < .5f) v.dead = true;
  }
  if (--s.left > 0) return;
  static const char* few[] = {"", "rockets", "attack drones", "cruise missiles", "ballistic missiles"};
  string where = t >= 0 ? W.town[t].name : string("the coast");
  if (s.nat == G.player || s.foe == G.player) {
    string r = (s.nat == G.player ? string("We") : G.nat[s.nat].name) + " fired " + std::to_string(s.all) + " " + few[w] +
               " at " + where + ". ";
    r += s.shot == s.all ? "All shot down" : s.shot ? std::to_string(s.shot) + " shot down" : "None were stopped";
    if (s.men > 20) r += ", " + std::to_string(int(s.men / 10) * 10) + " casualties";
    if (s.ships > .4f) r += ", " + std::to_string(std::max(1, (int)std::lround(s.ships))) + " ships hit";
    if (s.planes) r += ", aircraft burned on the ground";
    if (!s.broke.empty()) r += ", hit: " + s.broke;
    say(r, s.nat == G.player ? (s.shot == s.all ? 2 : 1) : 2, f.to, {s.nat, s.foe});
  }
  if (s.foe >= 0 && !atWar(s.nat, s.foe))
    clashHit(s.nat, s.foe, (s.all - s.shot) * DEF[w].town * .13f + s.men / 900 + (s.broke.empty() ? 0 : .5f), t);
  salvos.erase(-f.sq);
}
void missiles() {
  for (auto& f : G.flights) {
    if (f.kind < 10 || f.dead) continue;
    float km = std::max(20.f, len(f.to - f.from) * W.kmPer(f.from.y));
    f.t += std::min(.3f, DEF[f.kind - 10].speed / km);
    f.p = f.from + (f.to - f.from) * clampv(f.t, 0.f, 1.f);
    if (f.t >= 1) land(f);
  }
}
// who starts with what
float strikeWant(int n, int e, int brig) {
  static const char* cr = "USA RUS CHN GBR FRA IND ISR KOR IRN TUR UKR ";
  static const char* ba = "RUS CHN IRN PRK USA ISR IND PAK KOR SAU SYR EGY UKR IRQ LBY ";
  static const char* dr = "RUS IRN UKR TUR ISR CHN USA YEM AZE PAK IND POL ";
  auto& c = G.nat[n];
  if (c.kind && eqOK(e) && (c.code == "HOU" || c.code == "HEZ"))
    return e == ROCKET ? brig * 5.f : e == OWDRONE ? brig * 3.f : e == BALLISTIC ? brig * .6f : 0;
  if (c.kind && eqOK(e) && (c.code == "HAM" || c.code == "KTH")) return e == ROCKET ? brig * 5.f : e == OWDRONE ? brig * 1.5f : 0;
  if (!eqOK(e) || c.kind) return e == ROCKET && eqOK(e) ? brig * 2.f : 0;
  auto has = [&](const char* l) { return strstr(l, (c.code + " ").c_str()) != nullptr; };
  if (e == ROCKET) return brig * 3.f;
  if (e == OWDRONE) return has(dr) ? 20 + brig * 2.5f : 0;
  if (e == MISSILE) return has(cr) ? 6 + brig * (c.code == "USA" ? 2.2f : 1) : 0;
  if (e == BALLISTIC) return year() < 1950 ? (c.code == "DEU" ? 60.f : 0) : has(ba) ? 4 + brig * .7f : 0;
  return 0;
}
void aiStrikes(int n) {
  if (rnd() > .45f) return;
  auto& N = G.nat[n];
  for (int w = 4; w > 0; w--) {
    int e = DEF[w].eq, have = (int)N.stock[e];
    if (!strikeOK(w) || have < (w == 1 ? 12 : 4) || rnd() < .4f) continue;
    if (w == 1) {
      for (auto& b : G.battles)
        if (friendly(n, b.A.nat) != friendly(n, b.D.nat) && (b.A.nat == n || b.D.nat == n)) {
          int foe = b.A.nat == n ? b.D.nat : b.A.nat;
          for (auto& u : G.units)
            if (!u.dead && u.nat == foe && len(u.p - b.p) < 1) {
              strike(n, w, std::min(have / 2, 12), u.p, 100);
              return;
            }
        }
      continue;
    }
    int b = -1;
    float bs = 0;
    for (int t = 0; t < W.NT; t++) {
      auto& s = G.ts[t];
      if (!atWar(n, s.hold)) continue;
      float v = (s.b[B_AIRBASE] * 1.5f + s.b[B_DEPOT] + s.b[B_FACTORY] * 1.5f + (G.nat[s.hold].cap == t)) * (.4f + rnd());
      if (v <= bs) continue;
      V2 q;
      if (strikeFrom(n, w, W.node[t], q)) bs = v, b = t;
    }
    if (b >= 0) {
      strike(n, w, std::max(2, have / (w == 2 ? 3 : 5)), W.node[b], -1);
      return;
    }
  }
}
