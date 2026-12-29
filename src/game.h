// Fault Lines - shared types. The simulation knows nothing about drawing; the interface reads it and calls the actions.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using std::string;
using std::vector;
struct V2 {
  float x = 0, y = 0;
};
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator*(V2 a, float k) { return {a.x * k, a.y * k}; }
inline float len(V2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline float dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
template <class T>
T clampv(T v, T a, T b) {
  return v < a ? a : v > b ? b : v;
}

constexpr int TICKS = 12;        // ticks per day, two hours each
constexpr uint16_t SEA = 65535;  // control grid value for water
constexpr int MAXN = 384;        // countries plus every faction you create

/* ---------- fixed world ---------- */
struct Town {
  int nat;
  V2 p;
  string name;
  float money, men, oil, steel, rough, pop;
  bool factory = false;
};
struct Edge {
  int a, b;
  uint8_t lvl;
  bool rail, sea;
  float km;
  vector<V2> pts, rpts;
  vector<float> cum, rcum;
};
struct Adj {
  int to, e;
};
struct World {
  int G = 3, W = 0, H = 0;
  float U = 225, y0 = 0;
  int nx = 16, ny = 8, NT = 0, NN = 0;
  vector<Town> town;
  vector<V2> node;
  vector<Edge> edge;
  vector<vector<Adj>> adj;
  vector<uint16_t> area;
  vector<vector<int>> link;
  vector<std::array<int16_t, 2>> base, hd;
  vector<vector<int>> areaBox;  // grid bounds of each town's land
  vector<int> byPop;
  vector<uint8_t> isCap;
  float kmPer(float y) const;
  int cell(V2 p) const {
    int x = int(p.x * G), y = int((p.y - y0) * G);
    return x < 0 || y < 0 || x >= W || y >= H ? -1 : y * W + x;
  }
  V2 cellPos(int c) const { return {(c % W + .5f) / G, (c / W + .5f) / G + y0}; }
};
extern World W;
bool loadWorld(const string& dir, string& err);
V2 along(const Edge& e, bool rail, float t, float* ang = nullptr);

/* ---------- things armies use ---------- */
enum Eq { RIFLE, SHELL, TRUCK, AFV, TANK, GUN, AA, DRONE, JET, BOMB, MISSILE, SHIP, ROCKET, OWDRONE, BALLISTIC, NUKE, EQN };
struct EqDef {
  const char* name;
  float days, steel, money, oil;
  const char* use;
};  // cost of one unit of kit
extern const EqDef EQ[EQN];
enum Bn { INF, MOTOR, MECH, ARMOR, ARTY, AIRDEF, RECON, ENGR, SOF, MILITIA, BNN };
struct BnDef {
  const char* name;
  const char* tag;
  float atk, def, speed, width, men;
  std::array<float, 8> need;
};  // need: rifles, shells/day, trucks, afv, tanks, guns, aa, drones
extern const BnDef BN[BNN];
struct Template {
  string name;
  vector<uint8_t> bns;
};
enum Mode : uint8_t { MANUAL, DEFEND, ATTACK };
struct Unit {
  int id = 0, nat = 0, no = 0;
  string name;
  vector<uint8_t> bns;
  float hp = 1, org = .8f, sup = 1, xp = 0;
  int a = 0, e = -1;
  float t = 0;
  vector<int> path;
  float stop = 1;
  Mode mode = DEFEND;
  V2 p;
  float ang = 0;
  int homeDepot = -1;
  float supKm = 0;
  uint8_t fight = 0;
  bool dug = false, cutoff = false, dead = false, rest = false;
  int convoy = 0;
  float vx = 0;
};
struct Convoy {
  int id, nat, unit, depot;
  float load;
  vector<int> path;
  int a = 0, e = -1;
  float t = 0;
  V2 p;
  float ang = 0;
  bool rail = false, dead = false;
};
enum Mission : uint8_t { M_IDLE, M_PATROL, M_CAS, M_STRIKE, M_INTERDICT };
struct Squadron {
  int id, nat;
  uint8_t kind;
  float planes = 12, ready = 1;
  int base;
  Mission mission = M_IDLE;
  int target = -1;
  string name;
  uint8_t weapon = 0;
};
struct Flight {
  int id, nat, sq;
  V2 from, to, p;
  float t = 0, ang = 0;
  uint8_t kind;
  Mission mission;
  int target;
  bool back = false, dead = false, manual = false;
  int8_t aim = -1;  // a building to go for, 100 for troops, -1 for anything
};
extern const char* SQK[4];
extern const float SQRANGE[4];
enum FleetJob : uint8_t { J_AUTO, J_MANUAL, J_GUARD, J_HUNT, J_BLOCKADE, J_SHELL };
struct Fleet {
  int id = 0, nat = 0, no = 0;
  string name;
  float ships = 1, org = 1, hurt = 0;
  V2 p, goal;
  float ang = 0;
  vector<int> path;
  bool moving = false, fight = false, rest = false;
  FleetJob job = J_AUTO;
  int target = -1, home = -1, escort = 0;  // escort: the landing it covers
};
struct Landing {
  int id = 0, nat = 0, port = 0, town = 0, since = 0;
  vector<int> units;
  uint8_t phase = 0;  // 0 marching to the port, 1 loading, 2 at sea and on the beach
  float done = 0;
  bool escort = true, told = false;
};
struct Side {
  int nat = -1;
  float str = 0, sup = 0, org = 0;
  int n = 0, wait = 0, dirs = 1;
};
struct Battle {
  V2 p;
  int town = -1;
  Side A, D;
  float r = .5f, air = 0, terrain = 1, fort = 1, city = 1, flank = 1, dug = 1, eng = 1, art = 0, sea = 0, beach = 1;
  int id = 0;
  float lossA = 0, lossD = 0;
  int days = 0;
};

/* ---------- countries ---------- */
enum Kind : uint8_t { STATE, UPRISING, MILITANT };
enum Ideo : uint8_t { DEMOCRACY, MONARCHY, SOCIALIST, NATIONALIST, RELIGIOUS, JUNTA, ANARCHIST, IDEON };
extern const char* IDEO[IDEON];
extern const char* KIND[3];
enum Cls { WORKERS, MIDDLE, BUSINESS, MILITARY, FARMERS, CLERGY, CLSN };
extern const char* CLS[CLSN];
constexpr int POLN = 8;
struct PolicyDef {
  const char* name;
  std::array<const char*, 3> opt;
  float like[CLSN][3];
  float money[3], stab[3];
};
extern const PolicyDef POL[POLN];
struct Figure {
  string name;
  uint8_t role;
  Cls cls;
  float loyalty = .6f, power = .3f;
  int wantPol = 0, wantOpt = 0;
};
extern const char* ROLE[6];
struct Line {
  uint8_t eq = RIFLE;
  int fac = 1;
  float prog = 0, eff = .5f;
};
struct Flag {
  uint8_t layout = 0, emblem = 0;
  float c[3][3] = {{.8f, .1f, .1f}, {1, 1, 1}, {.1f, .1f, .1f}};
  float ec[3] = {1, .85f, .2f};
};
struct Site {
  int town;
  uint8_t kind;
  int left;
};
enum Build : uint8_t { B_CIV, B_FACTORY, B_DEPOT, B_AIRBASE, B_FORT, B_WELL, B_MINE, B_RAIL, BUILDN };
struct BuildDef {
  const char* name;
  float money, steel;
  int days, max;
  const char* what;
};
extern const BuildDef BLD[BUILDN];
struct Hist {
  vector<float> gdp, men, land, dead, stab, ammo;
};
struct Nation {
  string code, name, cont;
  int flag = -1;
  Flag custom;
  bool alive = false, player = false;
  Kind kind = STATE;
  Ideo ideo = DEMOCRACY;
  int cap = 0, lord = -1, host = -1, sponsor = -1;
  float col[3] = {.5f, .5f, .5f};
  float q = 1, pop = 1, gdp0 = 1, gdp = 1, wage = 1;
  double money = 0, debt = 0;
  float infl = 2, fx = 1;
  float tax[3] = {.3f, .2f, .1f};
  float spend[5] = {.5f, .5f, .5f, .5f, .5f};  // welfare, health, schools, roads, defence
  float income = 0, costs = 0, trade = 0, upkeep = 0, lastNet = 0, parts[8] = {};
  float men = 0, menDay = 0, oil = 0, oilDay = 0, oilUse = 0, steel = 0, steelDay = 0, steelUse = 0;
  float stock[EQN] = {}, made[EQN] = {}, used[EQN] = {}, want[EQN] = {};
  vector<Line> lines;
  int facs = 0;
  uint8_t draft = 0;
  float stab = 60, support = 60, tired = 0;
  float happy[CLSN] = {.5f, .5f, .5f, .5f, .5f, .5f};
  uint8_t pol[POLN] = {};
  int polCd = 0;
  vector<Figure> figs;
  float tech[6] = {};
  float nuke = 0;                    // how far a bomb programme has got, 1 is a working bomb
  uint8_t nukeOn = 0, nukeRule = 1;  // 1 openly, 2 in secret; 0 never first, 1 last resort, 2 whenever it helps
  int nukeSeen = 0;                  // the day the world found out
  int res = -1;
  float resLeft = 0, resAll = 1;
  vector<Template> temps;
  vector<Site> sites;
  struct Train {
    Template t;
    int left, all, town;
  };
  vector<Train> train;
  float navy = 0, aggr = .2f, lost = 0, kills = 0, cells = 0, share = 0, start = 1;
  int seq[2] = {0, 0}, cnt = 0;
  int envoy = 0;
  std::map<int, int> claim;
  Hist hist;
  int think = 0;
  bool fixedIdeo = false;
  std::array<uint8_t, MAXN> sanction = {};  // countries it won't trade with
  float block = 0, shipsLost = 0;           // share of its ports an enemy navy has closed
  int sit = 0;                              // stays on the defensive until this day
};
/* ---------- goods and money ---------- */
enum Good : uint8_t {
  CROPS,
  LIVESTOCK,
  FISH,
  TIMBER,
  COTTON,
  COAL,
  CRUDE,
  GAS,
  IRON,
  ORE,
  RARE,
  GOLD,
  CEMENT,
  POWER,
  FUEL,
  STEEL,
  METALS,
  CHEMICALS,
  FERTILISER,
  PLASTICS,
  PAPER,
  FOOD,
  DRINKS,
  CLOTHING,
  MEDICINE,
  FURNITURE,
  CHIPS,
  ELECTRONICS,
  CARS,
  MACHINERY,
  PLANES,
  WEAPONS,
  BUILDING,
  SHOPS,
  HAULAGE,
  SOFTWARE,
  BANKING,
  TOURISM,
  HOUSING,
  SERVICES,
  GOODN
};
enum Plant : uint8_t { PW_COAL, PW_GAS, PW_OIL, PW_NUCLEAR, PW_HYDRO, PW_WIND, PW_SOLAR, PLANTN };
struct GoodDef {
  const char *key, *name;
  uint8_t group;  // 0 from the land, 1 materials, 2 things people buy, 3 heavy goods, 4 services
  bool trade;
  int from;          // first year it exists
  float poor, rich;  // share of what a poor and a rich country spends on it
  float work;        // jobs for each unit of value
  const char* what;
};
extern const GoodDef GOOD[GOODN];
extern const char* PLANTNAME[PLANTN];
struct GoodUse {
  uint8_t g;
  float k;
};
const vector<GoodUse>& madeFrom(int g);  // what one unit of it uses up
struct Eco {                             // one country's economy
  float mul[GOODN], add[GOODN], cap[GOODN], out[GOODN], need[GOODN], met[GOODN], price[GOODN], stock[GOODN], imp[GOODN],
      exp[GOODN];
  float tar[GOODN], sub[GOODN], keep[GOODN], order[GOODN];
  float mix[PLANTN], plant[PLANTN], quota;
  float idx, jobless, wage, cpi, slow, conf, bond, rate, rateAim, bank, reserves, shares, cbDebt, push, access, level;
  float band[4], allowance, capGain, vat[3], windfall, minWage, hours, retire, dole;
  float drift;    // wages creeping into higher bands
  float fund[3];  // shares, gold and bitcoin the state owns
  float tax, bal, imports, exports, subCost, stateGain, doleCost, idle;
  int shut, imf, imfNext, strikeTill, crisis, defaults;
  uint8_t index, peg, freeBank, closed, controls, strike;
  uint8_t own[GOODN];  // 0 private, 1 state, 2 owned by its workers
  float imfLeft, pegAt;
};
struct Job {  // a factory, a mine or a power station going up
  int nat = 0;
  uint8_t kind = 0, what = 0;  // kind: 0 capacity for a good, 1 power plant
  float add = 0;
  int left = 0, all = 0;
};
struct Scar {  // where a nuclear weapon went off
  V2 p;
  int day = 0;
  float k = 1;
};
enum Racket : uint8_t { K_COCAINE, K_HEROIN, K_SYNTH, K_CANNABIS, K_GUNS, K_FUEL, K_GOLD, K_GOODS, K_PROTECT, RACKETN };
struct RacketDef {
  const char *key, *name, *what;
  float col[3];
};
extern const RacketDef RACKET[RACKETN];
struct Crime {  // the shadow side of a country or an armed group. Floats first, the save check counts on it
  float make[RACKETN] = {}, earn[RACKETN] = {};
  float heat = 0, bribe = .3f, cells = 0, front = 0;  // groups: how hunted, what they pay, hidden members, fake shops
  float police = .4f, clean = .2f, corrupt = .3f, lost = 0, seized = 0, tax = 0;  // countries
  int home = -1, hideDay = 0, hideTill = 0, raidDay = -99, actDay = -99, dealDay = -999;
  uint8_t hidden = 0, legal = 0, mob = 0;  // legal: one bit for each drug that shops may sell. mob: never wants to run a country
};
/* ---------- parties, movements and companies ---------- */
enum Lean : uint8_t {
  LN_COM,
  LN_LEFT,
  LN_SOC,
  LN_GREEN,
  LN_CEN,
  LN_LIB,
  LN_CON,
  LN_NAT,
  LN_REL,
  LN_REG,
  LN_BIG,
  LN_KING,
  LN_ARMY,
  LEANN
};
struct LeanDef {
  char key;
  const char* name;
  Ideo rule;         // what a takeover turns the country into
  float at;          // left to right, -1 to 1
  float like[CLSN];  // who listens to it
  float col[3];
};
extern const LeanDef LEAN[LEANN];
enum Sort : uint8_t { S_PARTY, S_UNION, S_OFFICERS, S_CLERGY, S_STUDENTS, S_TYCOONS, S_CELL, SORTN };
struct SortDef {
  const char *name, *what;
};
extern const SortDef SORT[SORTN];
enum Hold : uint8_t { H_ARMY, H_POLICE, H_COURTS, H_MEDIA, HOLDN };  // places a movement can have its own people
extern const char* HOLDS[HOLDN];
struct Party {
  string name, tag, boss;  // boss: always invented, and only for groups the player made or runs
  uint8_t lean = LN_CEN, sort = S_PARTY;
  bool gov = false, banned = false, made = false;
  float seats = 0, votes = 0, base = 0;         // shares, 0 to 1
  float cash = 0, men = 1, heat = 0, arms = 0;  // millions, thousands of members, how hard the police look, armed followers
  float reach[HOLDN] = {};
  float col[3] = {.5f, .5f, .5f};
};
struct Realm {  // who runs a country
  string leader, title;
  bool last = false;                      // may not stand again
  bool real = false;                      // a real person holds the office. The game never makes up words for them
  int lead = -1, next = -1, since = 0;    // leading party, day of the next vote
  float every = 4, fair = 5, street = 0;  // street: protests, 100 brings the government down
  vector<Party> p;
};
const int PROMISEN = 8, DEEDN = 14;
struct PromiseDef {
  const char *name, *test;
  float like[CLSN];
};
extern const PromiseDef PROMISE[PROMISEN];
struct Role {        // what the player is when not simply a country
  uint8_t kind = 0;  // 0 a country, 1 a party or movement, 2 a company
  int nat = -1, id = -1;
  float cap = 20;                          // political capital
  int plan = -1, backer = -1, power = -1;  // day the coup plan began, who pays in secret, day it took office
  uint8_t vow = 0;                         // promises made, one bit each
  int cd[DEEDN] = {};
  float woo[CLSN] = {};
  float due = 0;  // the money the open question is about
  int lastAsk = -1;
  std::map<int, int> branch;
  vector<string> report;
};
enum Field : uint8_t { F_TECH, F_ARMS, F_MEDS, F_ENERGY, F_MINING, F_FOOD, F_CARS, F_BUILD, F_MEDIA, F_SOLDIERS, FIELDN };
struct FieldDef {
  const char *key, *name, *what, *site;
  uint8_t good[2];
  float margin;
  const char* idea[4];  // big projects
  float col[3];
};
extern const FieldDef FIELD[FIELDN];
struct Plant_ {
  int town = -1;
  float size = 1, hp = 1;
};
struct Contract {
  int id = 0, nat = -1;
  uint8_t eq = 0;                    // for soldiers: brigades
  float qty = 0, left = 0, pay = 0;  // pay in total, or a day for soldiers
  int days = 0, till = 0;
  vector<int> units;
};
struct Corp {
  string name;
  uint8_t field = 0;
  bool alive = true, mine = false;
  int nat = 0, hq = 0;
  float col[3] = {.5f, .5f, .5f};
  double cash = 5, debt = 0;                                                    // billions
  float quality = 30, brand = 10, price = 1, wage = 1, lab = .02f, ads = .01f;  // lab and ads: share of sales
  float sales = 0, profit = 0, year = 0, share = 0, stake = 1, value = 5, royal = 0, heat = 0, men = 0;
  int idea = -1, ideaLeft = 0, ideaAll = 1, done = 0;
  vector<Plant_> site;
  std::map<int, float> pull;  // how much each government listens
  vector<Contract> deal;
  vector<float> log;
};
struct Dated {  // something that happened on a known day
  int day = 0, a = -1, b = -1, c = -1, n = 0;
  V2 p;
  string what, text;
  bool done = false;
};
struct War {
  int id, since;
  bool grand = false;  // fought to the end, no early way out
  vector<int> A, B;
  std::map<int, float> dead;
  string name;
};
struct Bloc {
  string name;
  vector<int> m;
};
struct Clash {  // two states trading strikes without being at war
  int a = 0, b = 0, since = 0, last = 0, lastBy = -1, askDay = -9;
  float heat = 0, dealt[2] = {}, due[2] = {};
  int hits[2] = {};
  bool autoHit = false;  // the player's staff answers every strike by itself
};
struct Paper {
  int id = 0, tick = 0, a = -1, b = -1;
  uint8_t kind = 0;
  V2 at;
  string paper, head, sub, body;
  bool mine = false, seen = false;
};
struct Msg {
  int id = 0, day = 0, from = 0, vs = -1;
  uint8_t kind = 0;
  string text;
  vector<string> opts;
  vector<int> act;
  bool done = false, seen = false;
  int8_t said = -1;
};
struct TBloc {  // a trade bloc
  string name, tag;
  float col[3] = {.5f, .5f, .5f};
  vector<int> m;
};
struct LogLine {
  int tick;
  string t;
  uint8_t kind;
  V2 p;
  bool mine;
};  // kind: 0 plain 1 good 2 bad 3 war 4 peace 5 politics
struct Ask {
  int id;
  uint8_t kind;
  int from = -1, vs = -1, war = -1;
  int data = 0;
  string title, text;
  vector<string> opts;
  vector<std::array<float, 6>> fx;
};  // fx: money, stab, men, steel, workers, military
struct Boom {
  V2 p;
  float t;
  uint8_t kind;  // 0 hit, 1 small, 2 shot down in the air, 3 answer to a click, 4 bombing run, 5 flak, 6 nuclear
  int id = 0;    // the missile or aircraft it belongs to
};
struct TownState {
  uint16_t hold = 0, legal = 0, core = 0;
  uint8_t b[BUILDN] = {};
  float unrest = .1f, hit = 0, cells = 0, siege = 0;
};  // siege: ticks an enemy has stood in the streets

enum StaffJob { SF_MONEY, SF_ARMS, SF_BUILD, SF_TROOPS, SF_LAB, STAFFN };
struct Staff {         // ministers who do the player's paperwork
  uint8_t on = 0;      // one bit a job
  uint8_t aim = 1;     // 0 growth, 1 balanced, 2 war
  uint8_t stance = 1;  // what new brigades do, a Mode
  float keep = 20;     // days of spending they never touch
  float size = .85f;   // how full they keep the army
  float told = 0;
  int shop[3] = {-99, -99, -99};
  int built = 0, raised = 0, drafted = -99;
  vector<string> did;  // "date|what", newest first
};
extern const char *STAFFNAME[STAFFN], *STAFFWHAT[STAFFN];
bool staffed(int job);
double staffKeep();
void staffDay();

struct Game {
  int tick = 0;
  uint32_t seed = 1;
  int player = -1, uid = 1;
  vector<Nation> nat;
  vector<uint16_t> own;
  vector<TownState> ts;
  vector<Unit> units;
  vector<Convoy> convoys;
  vector<Squadron> squads;
  vector<Flight> flights;
  vector<War> wars;
  vector<Battle> battles;
  vector<Bloc> blocs;
  vector<TBloc> tblocs;
  vector<Fleet> fleets;
  vector<Landing> landings;
  vector<Clash> clashes;
  vector<Paper> papers;
  vector<Msg> msgs;
  vector<Eco> eco;                              // one for every slot, used or not
  vector<std::array<float, GOODN>> cap0, use0;  // what each homeland made and used on the first day
  std::array<float, GOODN> world, ratio0, offered, wanted;
  float soot = 0;                          // what the bombs threw into the sky, 0 to 1
  bool nukeFirst = true;                   // whether the computer may use the bomb first
  std::array<float, 3> asset = {1, 1, 1};  // world shares, gold, bitcoin
  vector<Job> jobs;
  vector<std::array<float, 2>> size0;  // each homeland's wealth and oil on the first day
  vector<Scar> scars;
  double nukeDead = 0;
  vector<Realm> realm;  // one for every slot
  Role role;
  vector<Corp> corps;
  vector<Contract> offers;
  vector<Crime> crime;                 // one for every slot, like eco
  std::array<float, 9> black, black0;  // street prices, and what they are measured against
  vector<string> formed;               // nations that have been proclaimed
  vector<int8_t> hist;
  vector<uint8_t> ally, trade;
  vector<int> pact;
  std::array<float, 3> price = {1, .8f, 1};
  float tension = 5;
  int lastWar = -999;  // the last time one country declared war on another
  vector<LogLine> log;
  vector<Ask> asks;
  vector<Boom> booms;
  int aiWars = 1;
  bool freeze = false, freeAll = false, instant = false;
  uint32_t box = 0;  // sandbox rules for politics and companies
  float boom = 1;    // how much the world buys
  Staff staff;
  float aiAggr = 1;
  bool over = false;
  int y0 = 2027, m0 = 1, d0 = 1;  // the first day
  float total = 1;                // how much of the country works for the war
  bool follow = true;             // dated events happen
  vector<Dated> dated;
  vector<int> brig;
  string scene;
  bool keepNote = false;
  int day() const { return tick / TICKS; }
};
extern Game G;
enum Box : uint32_t {
  BX_SAFE = 1,     // the police never touch the player's party
  BX_LUCK = 2,     // whatever the player tries works
  BX_FAIR = 4,     // every vote is counted honestly
  BX_NOVOTE = 8,   // no elections
  BX_CALM = 16,    // crowds never bring a government down
  BX_NOASK = 32,   // no surprises for the player's company
  BX_SOLID = 64,   // it can't go bankrupt, be bought, fined or seized
  BX_RIVALS = 128  // other companies stand still
};
inline bool boxed(Box b) { return G.box & b; }

/* ---------- lookups ---------- */
float rnd();
void askPlayer(int kind, int from, int data, const string& title, const string& text, const vector<string>& opts);
inline int rint_(int n) { return n > 0 ? int(rnd() * n) % n : 0; }
inline int K(int a, int b) { return a < b ? a * MAXN + b : b * MAXN + a; }
bool atWar(int a, int b);
bool allied(int a, int b);
bool friendly(int a, int b);
bool inWar(int n);
bool pacted(int a, int b);
inline int hold(int t) { return G.ts[t].hold; }
Unit* unitById(int id);
vector<int> enemiesOf(int n);
vector<int> townsOf(int n);
float unitAtk(const Unit& u), unitDef(const Unit& u), unitSpeed(const Unit& u), unitWidth(const Unit& u), unitMen(const Unit& u);
int unitIcon(const vector<uint8_t>& b);
float power(int n);
float airPower(int n);
int brigades(int n), brigadeCap(int n);
string uname(const Unit& u);
string dateStr(int tick, bool hour = false);
void say(const string& t, int kind, V2 p, std::initializer_list<int> who);
int typeIdx(const string& code);
extern vector<std::pair<int, int>> dirtyBlocks;
extern bool allDirty;  // parts of the control grid the screen must refresh

/* ---------- running the world ---------- */
struct Scenario;
void newGame(int player, float aggr, const Scenario* sc = nullptr);
void addNations();
void step();
void daily();
Unit& addUnit(int n, const Template& t, int town);
void rebuildIndex();
void removeDead();
bool route(int n, int from, int to, vector<int>& out, bool noSea = false);
string orderTo(Unit& u, V2 where);
bool orderTown(Unit& u, int town, bool noSea = false);
void moveUnits();
void fight();
void territory();
void takeTown(int t, int n);
void setCell(int c, uint16_t n);
void restoreArea(int t, int n);
extern vector<V2> frontDots;
void logistics();
void supplyNet(int n);
void airWar();
struct SupplyLine {
  int a, b, e, n;
};
extern vector<SupplyLine> supplyLines;
void economy();
void politics();
void aiCommand(int n);
void aiThink(int n);
void warCheck();
void unrest();

/* ---------- actions ---------- */
struct Reason {
  string t;
  float v;
};
float opinion(int of, int about, vector<Reason>* why = nullptr);
string declareWar(int a, int b, bool quiet = false);
void joinWar(War& w, int n, bool sideA);
string callAlly(int n, int ally, int war);
vector<int> wouldJoin(int a, int b);
float warScore(const War& w, bool sideA);
enum Terms { WHITE, KEEP, PUPPET, CEDE };
bool wouldAccept(const War& w, int from, Terms t, string* why = nullptr);
void makePeace(int war, Terms t, int by);
string offerPeace(int n, int war, Terms t);
void annex(int loser, int by, int how);
void die(int n);
string makeDeal(int n, int o, int what);
void answer(int ask, int opt);
void setLord(int n, int l);
string build(int n, int town, Build b);
string recruit(int n, const Template& t, int town);
string research(int n, int i);
float techCost(int n, int i);
int techDays(int n, int i);
extern const char* TECH[6];
extern const char* TECHWHAT[6];
float templateCost(const Template& t);
void setPolicy(int n, int p, int opt);
string trade(int n, int what, float qty);
struct Scenario {
  string file, title, about;
  int y = 2027, m = 1, d = 1;
  double lon = 0, lat = 30, zoom = 4;
  vector<string> play;
  vector<vector<string>> cmd;
};
extern vector<Scenario> scenarios;
extern Scenario today;
void loadScenarios(const string& dir);
string scenarioTrouble();
void modernTowns();
void scenarioWorld(const Scenario& s);
int scenarioPost(const Scenario& s, int n, const vector<int>& towns);
void scenarioPolitics(const Scenario& s);
void scenarioWars(const Scenario& s);
void datedEvents();
void runDated(int i);
int dayNo(int y, int m, int d);
V2 lonlat(float lon, float lat);
const vector<Nation>& modernNations();
// what exists in the year being played
int year();
bool eqOK(int e);
bool bnOK(int b);
bool sqOK(int k);
const char* eqName(int e);
const char* bnName(int b);
const char* sqName(int k);
float sqRange(int k);

const int STRIKES = 6;
struct StrikeDef {
  const char* name;
  Eq eq;
  float range, speed, town, men, stop;
  const char* what;
};
const StrikeDef& strikeDef(int w);
bool strikeOK(int w);
const char* strikeName(int w);
float strikeRange(int w);
bool strikeFrom(int n, int w, V2 p, V2& from);
int raidReady(int n, V2 p, vector<int>* ids = nullptr);
int strikeFoe(int n, V2 p);
string strike(int n, int w, int count, V2 p, int aim);
void missiles();
float strikeWant(int n, int e, int brig);
void aiStrikes(int n);

// trading strikes, below the level of war
Clash* clashOf(int a, int b);
bool canHit(int a, int b);  // at war, or trading strikes
const char* clashStep(const Clash& c);
string startClash(int a, int b), offerCalm(int n, int o);
void endClash(int a, int b, bool quiet = false);
void clashHit(int a, int b, float how, int town);
bool hitBack(int n, int o, float size);
bool canReach(int n, int o);
bool wouldMarch(int n, int o);
void clashes(), aiClash(int n);

// the world talking back
enum { P_WAR, P_CAPITAL, P_FALL, P_RISING, P_LAND, P_CLASH, P_STRIKE, P_CALM, P_PEACE, P_COUP, P_FORM, P_NUKE, P_BUST, P_CRIME };
void press(int kind, int a, int b, int town, float n = 1);
void voices();
string answerMsg(int id, int opt);
string leaderName(int n), leaderRole(int n);

// the bomb
struct NukeGuess {
  int hits = 0;
  float deaths = 0, back = 0, soot = 0;  // deaths in millions, warheads that would come back
};
extern const char* NUKEAIM[4];
void startNukes(), nukes();
bool nukeLand(Flight& f);
vector<int> nukeTargets(int n, int foe, int what, int count);
NukeGuess nukeGuess(int n, int foe, int what, int count);
string nukeLaunch(int n, int foe, int what, int count, bool answer = false);
string nukeProgramme(int n, int how);  // 0 stop, 1 openly, 2 in secret
void nukeUsed(int n, int foe);
float nukeRange(int n);

// goods, prices, banks and debt
void loadEconomy(const string& dir);
void startMarket();    // work out who makes and uses what on the first day
void market();         // one day
void ecoFresh(int n);  // sensible defaults for a new country
void aiMoney(int n);
float ecoDay(int n);     // the size of the economy, a day
float yearOf(int n);     // the same, a year
float debtShare(int n);  // debt as a share of a year's economy
const char* rating(int n);
float bandRate(const Eco& e, float drift = 0);  // what people pay on average
float investCost(int n, int g), plantCost(int n, int p);
int investDays(int g), plantDays(int p);
string invest(int n, int g), buildPlant(int n, int p);
string setOwner(int n, int g, int own);
float ownerCost(int n, int g, int own);
string borrow(int n, double amount), printMoney(int n, double amount), repayBank(int n, double amount), stopPaying(int n),
    callImf(int n);
string rescueBanks(int n, int how), setPeg(int n, bool on), setFreeBank(int n, bool on), tradeAsset(int n, int a, double amount);
void ecoAnswer(int n, int kind, int data, int opt);
bool plantOK(int p);
extern vector<float> priceLog[GOODN], worldLog[GOODN];  // a year of prices for whoever is playing

// the black market, and the groups that live off it
struct DrugRoute {
  int g, n;  // group and buyer
  uint8_t what;
  float v;
};
extern vector<DrugRoute> drugRoutes;
void startCrime(), underworld(), turfCount();
void rootCrime(int n, int town, bool mob, const vector<std::pair<int, float>>& r);  // gives a new group its rackets
bool goHide(int n), hiding(int n);
string surface(int n, int town, bool quiet);
vector<int> wayBack(int n);  // towns where it could step out into the open
void leaveWars(int n, int days);
string truceOffer(int n, int o, double pay);
float crimeIncome(int n), crimeBribes(int n), crimeReach(int n), gripOn(int t, int* who = nullptr);
float racketCost(int n, int r), gunCost(int e);
string growRacket(int n, int r), buyGuns(int n, int e, int qty), hireGunmen(int n), muscleIn(int n, int g),
    raidGang(int n, int g), scarePolice(int n), openFront(int n), legalise(int n, int drug, bool on);
void crimeAnswer(int kind, int from, int data, int opt);
void dig(int n, int from, int town, float radius);  // a ragged patch of ground around a town
void sendHome();

// parties, movements and taking power
void loadParties(const string& dir);
void startParties(), realms();
void freshRealm(int n);
string madeName(int n, uint32_t k);    // an invented person from that part of the world
const vector<float>& townVote(int t);  // how each party does in a town
vector<float> polls(int n);
int topParty(int t);
Party* myParty();
Realm* myRealm();
float partyScale(int n), partyPay(int n, const Party& p), armyLoyal(int n);
void beParty(int n, int id), beCorp(int id);
int foundParty(int n, const string& name, uint8_t lean, uint8_t sort, const float* col);
void newGov(int n, int lead, vector<int> with, int how);  // how: 0 a vote, 1 parliament, 2 a coup, 3 the streets
vector<int> coalition(int n, int lead);
void holdVote(int n, bool snap = false);
enum Deed {
  D_BRANCH,
  D_RALLY,
  D_ADS,
  D_WOO,
  D_ATTACK,
  D_CONFID,
  D_PACT,
  D_MARCH,
  D_STRIKE,
  D_REACH,
  D_ARM,
  D_BACK,
  D_FUND,
  D_LAW
};
struct DeedCost {
  float cap, cash;
  int days;
};
DeedCost deedCost(int d, int arg = 0);
string deed(int d, int arg = 0);               // does it, or says why not
float confidence(vector<int>* yes = nullptr);  // the share of seats that would vote the government out
struct CoupGoal {
  const char *name, *what;
  float guard;
};
vector<CoupGoal> coupGoals();
int coupMen();
float coupOdds(float men, float guard);
string planCoup(bool on), runCoup(const int* men), startRising(int town);
string callVote(int days), delayVote();
void partyAnswer(int kind, int from, int data, int opt);
bool kept(int n, int promise);

// companies
void startCorps(), corpsDay();
Corp* myCorp();
int foundCorp(const string& name, uint8_t field, int town, const float* col, double cash);
float siteCost(const Corp& c, int town), siteCap(const Corp& c), marketOf(int field);
string corpBuild(int town), corpSell(int i), corpIdea(int k), corpLobby(int n, int what), corpShares(int what), corpBuy(int i),
    corpLoan(double v), takeOffer(int i), corpCoup(int n);
float ideaCost(const Corp& c, int k), ideaOdds(const Corp& c, int k);
void corpAnswer(int kind, int from, int data, int opt);

// sandbox: change parties and companies by hand. These skip every cost and check that belongs to the game itself
void setShare(int n, int id, float v, bool seats);  // the others make room
string dropParty(int n, int id), mergeParty(int n, int from, int into);
void voteNow(int n), crowdWins(int n, int id);
void boxSite(int corp, int town, float add), boxWorth(int corp);
string boxMerge(int buyer, int bought), boxClose(int corp), boxHire(int corp, int n, int brigades, int days),
    boxOrder(int corp, int n, int eq, float qty);

// nations you can form
const int LAYOUTN = 21, EMBLEMN = 27;
extern const char* LAYOUTNAME[LAYOUTN];
extern const char* EMBLEMNAME[EMBLEMN];
struct Formable {
  string name, about, cap;
  vector<string> by, need;
  Flag flag;
  float col[3] = {.5f, .5f, .5f};
  bool old = false, rebel = false;
  int at = 80, gov = -1;
  vector<int> towns;
  float all = 0;  // people living there
};
extern vector<Formable> formables;
extern Formable shownForm;  // the one coloured on the map
void loadFormables(const string& dir);
void freshTemplates(int n);
int homeland(int town);                                                             // whose town it is on today's map
bool canForm(int n, const Formable& f);                                             // whether it's one of theirs at all
vector<Formable> formsOf(int n);                                                    // everything n could become
float formShare(int n, const Formable& f, std::map<int, float>* others = nullptr);  // how much of it n and its puppets hold
string formNation(int n, const Formable& f, bool force = false, bool keepGov = false);
string unionInvite(int n, int o, const Formable& f);  // ask a friend to join peacefully
float landPart(int o, const Formable& f),
    landPrice(int o, const Formable& f);  // how much of o's country it is, and what it costs
string buyLand(int n, int o, const Formable& f);
void aiForms();

// the sea
void startFleets();
void navyTick();
Fleet* fleetById(int id);
string orderFleet(Fleet& f, V2 to);
V2 offshore(int town);
bool seaRoute(int n, int from, int to, vector<int>& out, float* km = nullptr);
const vector<uint8_t>& seaShut(int n);
void seaPower(int n, V2 p, float& mine, float& theirs);
float navalGuns(int n, int town, V2 p);
float hitShips(int by, V2 p, float R, float k);
int seaLift(int n), liftUsed(int n);
bool embarked(int unit);
string planLanding(int n, vector<int> units, int town, bool escort);
void endLanding(int id, bool back);
void aiLanding(int n, vector<Unit*>& idle, bool front);
void splitFleet(int id);
void mergeFleets(const vector<int>& ids);

// what the map can be coloured by
const int FAITHN = 12;
extern const char* FAITH[FAITHN];
enum Layer {
  L_KIND,
  L_GOV,
  L_FAITH,
  L_SIDES,
  L_TRADE,
  L_LIKES,
  L_STAB,
  L_UNREST,
  L_WEALTH,
  L_ARMY,
  L_FORM,
  L_CRIME,
  L_PARTY,
  L_NEWS,
  LAYERN
};
struct LayerDef {
  const char *name, *what;
  bool town;
};
extern const LayerDef LAYER[LAYERN];
struct LayerKey {
  string name;
  float c[3];
  int n;
};
void loadLayers(const string& dir);
int layerColours(int layer, int who, vector<std::array<float, 3>>& col, vector<LayerKey>& key);  // 1 if one colour per town
string layerText(int layer, int n, int town, int who);
std::array<float, 3> newsColour(int n);  // the main colour of its flag
int newsEmblem(int n);                   // cell in emblems.webp, or -1
extern std::map<int, float> newsCast;    // when filming: only these, and how settled their colour is
extern int newsFocus;                    // the country the headline is about
int newsState(int n);                    // 0 not in the news, 1 at war, 2 trading strikes, 3 fighting rebels, 4 fresh peace
int townFaith(int t), nationFaith(int n);
void startTradeBlocs();
bool sameMarket(int a, int b);
string joinMarket(int n, int b), inviteMarket(int n, int b, int o), foundMarket(int n, int o, const string& name);
void leaveMarket(int n, int b, bool out = false);

// the whole war, day by day
struct ReplayDot {
  int id;
  uint16_t x, y;
  uint16_t nat;
  uint8_t icon;
};
struct ReplayNews {
  string t;
  V2 p;
  bool mine = false;
};
struct ReplayDay {
  int day = 0;
  vector<uint32_t> runs;  // first cell, then owner and length
  vector<uint32_t> wars;
  vector<ReplayDot> dots;
  vector<std::array<float, 3>> hits;
  vector<ReplayNews> news;
};
struct Replay {
  int first = 0;
  vector<uint32_t> base;
  vector<ReplayDay> days;
  ReplayDay now;
};
extern Replay rec;
void recStart(), recDay(), recCell(int c), recPause(bool p), recHit(V2 p, int kind), recNews(const string& t, V2 p, bool mine);

struct FactionSpec {
  string name;
  Flag flag;
  float col[3];
  Kind kind;
  Ideo ideo;
  int town;
  float radius;
  int force;
  int sponsor;
  bool war;
  bool play;
  bool hidden = false;  // lives in the shadows and holds no land
};
int createFaction(const FactionSpec& s, string& err);
void giveTown(int t, int n);
void paint(V2 p, float r, int n);
void playAs(int n);
bool saveGame(const string& f);
bool loadGame(const string& f, string& err);
struct WorldCard {  // the label on a world somebody shared
  string title, by, about, date;
  vector<string> sides;
  string file;
};
bool shareWorld(const string& f, const WorldCard& c);
bool readCard(const string& f, WorldCard& c);
bool loadWorldFile(const string& f, string& err);

inline float siegeTicks(int t) {
  auto& s = G.ts[t];
  float k = .2f + std::min(5.f, std::sqrt(W.town[t].pop) * 1.3f) + (G.nat[s.hold].cap == t ? 4 : 0) + s.b[B_FORT] * 1.5f;
  return TICKS * k * (s.core == s.hold ? 1 : .35f);
}  // big cities take days to clear even with no army inside
