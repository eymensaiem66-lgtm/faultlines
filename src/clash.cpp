// The rung below war: two states trade missiles and air strikes, nobody's army crosses the border, and it either burns out or
// boils over.
#include "game.h"
Clash* clashOf(int a, int b) {
  for (auto& c : G.clashes)
    if ((c.a == a && c.b == b) || (c.a == b && c.b == a)) return &c;
  return nullptr;
}
bool canHit(int a, int b) { return atWar(a, b) || (a != b && a >= 0 && b >= 0 && clashOf(a, b)); }
static const char* STEP[] = {"Warning shots", "Trading strikes", "Open exchange", "On the edge of war"};
const char* clashStep(const Clash& c) { return STEP[c.heat < 22 ? 0 : c.heat < 50 ? 1 : c.heat < 78 ? 2 : 3]; }
static float& dueOf(Clash& c, int n) { return c.due[c.a == n ? 0 : 1]; }
static void hist_(int a, int b, float v) { G.hist[K(a, b)] = (int8_t)clampv(G.hist[K(a, b)] + v, -100.f, 100.f); }
bool canReach(int n, int o) {  // anything at all that could hit them
  V2 q, t = W.node[G.nat[o].cap];
  for (int w = 2; w < STRIKES; w++)
    if (strikeOK(w) && G.nat[n].stock[strikeDef(w).eq] >= 3 && strikeFrom(n, w, t, q)) return true;
  return raidReady(n, t) > 0;
}
string startClash(int a, int b) {
  if (a == b || !G.nat[a].alive || !G.nat[b].alive) return "Not possible";
  if (atWar(a, b)) return "You are already at war";
  if (clashOf(a, b)) return "";
  if (allied(a, b)) return "Break the alliance first";
  if (pacted(a, b)) return "A truce or pact still holds";
  Clash c;
  c.a = a;
  c.b = b;
  c.since = c.last = G.day();
  c.heat = 14;
  G.clashes.push_back(c);
  G.trade[a * MAXN + b] = G.trade[b * MAXN + a] = 0;
  hist_(a, b, -18);
  G.tension = std::min(100.f, G.tension + .6f);
  say(G.nat[a].name + " and " + G.nat[b].name + " have started trading strikes", 3, W.node[G.nat[b].cap], {a, b});
  press(P_CLASH, a, b, G.nat[b].cap);
  return "";
}
void endClash(int a, int b, bool quiet) {
  for (size_t i = 0; i < G.clashes.size(); i++) {
    auto c = G.clashes[i];
    if (!((c.a == a && c.b == b) || (c.a == b && c.b == a))) continue;
    G.clashes.erase(G.clashes.begin() + i);
    if (a == G.player || b == G.player)  // nothing left to answer
      G.asks.erase(std::remove_if(G.asks.begin(), G.asks.end(),
                                  [&](const Ask& q) { return q.kind == 8 && q.from == (a == G.player ? b : a); }),
                   G.asks.end());
    if (quiet) return;
    G.pact[K(a, b)] = std::max(G.pact[K(a, b)], G.day() + 100 + rint_(120));
    say(G.nat[a].name + " and " + G.nat[b].name + " have agreed a ceasefire", 4, W.node[G.nat[b].cap], {a, b});
    press(P_CALM, a, b, G.nat[b].cap);
    return;
  }
}
// something landed on b. how: 0 to about 3, how much it hurt
void clashHit(int a, int b, float how, int town) {
  auto* c = clashOf(a, b);
  if (!c) return;
  int s = c->a == a ? 0 : 1;
  c->dealt[s] += how;
  c->hits[s]++;
  c->last = G.day();
  c->lastBy = a;
  c->heat = std::min(100.f, c->heat + 4 + how * 7);
  hist_(a, b, -2 - how * 2);
  G.tension = std::min(100.f, G.tension + .04f + how * .06f);
  float when = G.day() + 1 + rnd() * 3.5f;
  if (dueOf(*c, b) < G.day()) dueOf(*c, b) = when;
  if (how > 1.3f) press(P_STRIKE, a, b, town, 3 + how * 4);
  if (b == G.player && !c->autoHit) {
    bool asked = false;
    for (auto& q : G.asks) asked |= q.kind == 8 && q.from == a;
    if (!asked && c->askDay + 4 <= G.day()) {
      c->askDay = G.day();
      Ask q;
      q.id = G.uid++;
      q.kind = 8;
      q.from = a;
      q.title = G.nat[a].name + " has hit us";
      q.text = "Missiles or aircraft have struck " + (town >= 0 ? W.town[town].name : string("our territory")) +
               ". This isn't a war yet. What we do next decides whether it becomes one.";
      q.opts = {"Hit back", "Always hit back", "Hold fire", "Go to war"};
      G.asks.push_back(q);
    }
  }
}
bool hitBack(int n, int o, float size) {  // a strike in proportion, with whatever will reach
  auto& N = G.nat[n];
  struct Go {
    int w, t, count;
    float s;
  } best{-1, -1, 0, 0};
  auto all = townsOf(o);
  static std::map<int, int> before;  // not the same town twice running
  for (int k = 0; k < 45 && !all.empty(); k++) {
    int t = k ? all[rint_((int)all.size())] : G.nat[o].cap;
    if (hold(t) != o || (all.size() > 1 && before[n] == t)) continue;
    auto& s = G.ts[t];
    float v = .25f + s.b[B_AIRBASE] * 1.4f + s.b[B_DEPOT] * .8f + s.b[B_FACTORY] * 1.1f + (W.town[t].factory ? .8f : 0) +
              (G.nat[o].cap == t ? .2f + G.nat[n].aggr * .5f : 0) + std::min(.6f, W.town[t].pop * .15f);
    for (int w = 0; w < STRIKES; w++) {
      if (w == 1 || !strikeOK(w)) continue;
      int have = w ? (int)N.stock[strikeDef(w).eq] : raidReady(n, W.node[t]);
      if (have < (w ? 3 : 1)) continue;
      V2 q;
      if (w && !strikeFrom(n, w, W.node[t], q)) continue;
      int c = w == 0 ? std::min(have, std::max(1, int(1 + size * 1.5f)))
                     : std::min(have, std::max(3, int((w == 2 ? 9 : 5) * (.5f + size))));
      float z = v * (.4f + rnd()) * (w == 0 ? .9f : w == 4 ? 1.2f : 1);
      if (z > best.s) best = {w, t, c, z};
    }
  }
  if (best.w < 0) return false;
  before[n] = best.t;
  if (!strike(n, best.w, best.count, W.node[best.t], best.w == 0 ? B_AIRBASE : -1).empty()) return false;
  if (n != G.player && o != G.player) {
    auto* c = clashOf(n, o);
    static const char* wn[] = {"has bombed targets near ", "has fired rockets at ", "has sent a swarm of drones at ",
                               "has fired cruise missiles at ", "has launched ballistic missiles at "};
    if (c && c->hits[0] + c->hits[1] < 40) say(G.nat[n].name + " " + wn[best.w] + W.town[best.t].name, 3, W.node[best.t], {n, o});
  }
  return true;
}
string offerCalm(int n, int o) {
  auto* c = clashOf(n, o);
  if (!c) return "Nobody is shooting";
  int s = c->a == o ? 0 : 1;  // the other side
  float behind = c->dealt[1 - s] - c->dealt[s];
  if (o != G.player && !(G.freeAll && n == G.player)) {
    if (c->lastBy == n && G.day() - c->last < 4)
      return G.nat[o].name + " wants the last word first. Let them answer, then ask again";
    if (behind > 1.6f + G.nat[o].aggr * 2) return G.nat[o].name + " took the worse of it and won't stop yet";
  }
  endClash(n, o);
  return "";
}
void clashes() {  // every day
  for (size_t i = 0; i < G.clashes.size(); i++) {
    Clash c = G.clashes[i];
    if (!G.nat[c.a].alive || !G.nat[c.b].alive || atWar(c.a, c.b) || allied(c.a, c.b)) {
      endClash(c.a, c.b, true);
      i--;
      continue;
    }
    {
      auto& q = G.clashes[i];
      q.heat = std::max(0.f, q.heat - 1.f - .02f * q.heat);
      c = q;
    }
    int quiet = G.day() - c.last;
    bool over = false;
    for (int s = 0; s < 2 && !over; s++) {
      int n = s ? c.b : c.a, o = s ? c.a : c.b;
      if (n == G.player && !c.autoHit) continue;
      auto* q = clashOf(n, o);
      if (!q) break;
      if (G.freeze && n != G.player) continue;
      float behind = c.dealt[1 - s] - c.dealt[s];
      if (q->due[s] > 0 && q->due[s] <= G.day()) {
        q->due[s] = 0;
        float will =
            .62f + G.nat[n].aggr * .5f + behind * .22f - c.heat * .004f;  // the hotter it gets, the more they think twice
        if (n == G.player || rnd() < will) hitBack(n, o, clampv(.5f + behind * .5f + rnd() * .6f, .3f, 3.f));
      } else if (n != G.player && !c.hits[0] && !c.hits[1] && s == 0 && quiet > 0 && rnd() < .6f)
        hitBack(n, o, .5f);  // whoever started it fires first
      q = clashOf(n, o);
      if (!q) break;
      if (n != G.player && q->heat > 88 && rnd() < .02f * (.3f + G.nat[n].aggr) * G.aiAggr && wouldMarch(n, o)) {
        endClash(n, o, true);
        declareWar(n, o, true);
        over = true;
      }
    }
    if (over) {
      i--;
      continue;
    }
    auto* q = clashOf(c.a, c.b);
    if (!q) {
      i--;
      continue;
    }
    bool player = c.a == G.player || c.b == G.player;
    int age = G.day() - q->since;  // the longer it goes on, the harder everyone's friends push for a ceasefire
    if (!player && age > 9 && rnd() < std::min(.12f, (age - 9) * .0045f)) {
      endClash(c.a, c.b);
      i--;
      continue;
    }
    if (quiet > (player ? 30 : 12) && q->heat < 12) {
      endClash(c.a, c.b);
      i--;
    }
  }
}
void aiClash(int n) {  // states that hate each other but can't, or won't, march
  auto& N = G.nat[n];
  if (N.kind == MILITANT && N.sponsor < 0) return;
  if (inWar(n) || rnd() > .012f * G.aiAggr * (1 + N.aggr * 2) * (1 + G.tension / 100) || !G.aiWars) return;
  for (auto& c : G.clashes)
    if (c.a == n || c.b == n) return;
  int b = -1;
  float bs = 34;
  for (int o = 0; o < (int)G.nat.size(); o++) {
    if (o == n || !G.nat[o].alive || allied(n, o) || pacted(n, o) || atWar(n, o)) continue;
    if (G.hist[K(n, o)] > -34 || hiding(o)) continue;
    // two nuclear powers don't test each other lightly
    if (G.nat[n].stock[NUKE] >= 1 && G.nat[o].stock[NUKE] >= 1 && G.hist[K(n, o)] > -75) continue;
    auto& O = G.nat[o];
    if (O.kind == STATE && (G.hist[K(n, o)] > -50 || (N.ideo == DEMOCRACY && O.ideo == DEMOCRACY))) continue;
    if (O.kind != STATE && O.host != n && O.sponsor < 0 && len(W.node[N.cap] - W.node[O.cap]) > 260) continue;
    if (O.kind == STATE && len(W.node[G.nat[n].cap] - W.node[G.nat[o].cap]) > 350 && G.hist[K(n, o)] > -60) continue;
    float s = -opinion(n, o) * (.6f + .7f * rnd()) + std::min(20.f, power(n) / std::max(1.f, power(o)) * 6);
    if (s > bs) bs = s, b = o;
  }
  if (b >= 0 && canReach(n, b)) startClash(n, b);
}
