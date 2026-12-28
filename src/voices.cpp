// The world talking back: newspaper front pages, and leaders who threaten, beg and gloat. Every person here is invented.
#include "game.h"
static uint32_t hashOf(const string& s) {
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
  return h ^ h >> 15;
}
static string pick(std::initializer_list<const char*> l) { return *(l.begin() + rint_((int)l.size())); }
static string fill(string t, const std::map<string, string>& m) {
  for (auto& [k, v] : m) {
    string q = "{" + k + "}";
    for (size_t p; (p = t.find(q)) != string::npos;) t.replace(p, q.size(), v);
  }
  return t;
}
static const char* F[7][8] = {{"Thomas", "Elena", "Marek", "Ingrid", "Stefan", "Claire", "Viktor", "Helena"},
                              {"Karim", "Layan", "Yusuf", "Samira", "Tariq", "Nadira", "Faisal", "Rania"},
                              {"Wei", "Min-seo", "Haruto", "Linh", "Arjun", "Meera", "Bayar", "Suda"},
                              {"Kwame", "Amara", "Tendai", "Zola", "Sekou", "Nia", "Baraka", "Halima"},
                              {"Mateo", "Lucia", "Rafael", "Camila", "Diego", "Paloma", "Andres", "Ines"},
                              {"Grant", "Marian", "Walter", "Joan", "Curtis", "Evelyn", "Dale", "Ruth"},
                              {"Tane", "Moana", "Jack", "Leilani", "Sione", "Kiri", "Bruce", "Mere"}};
static const char* L[7][8] = {{"Varga", "Holm", "Dravic", "Lenoir", "Brandau", "Kestrel", "Moroz", "Ostrander"},
                              {"Al-Darwani", "Haddani", "Zubairi", "Qasimov", "Rahimzad", "Sayegh", "Mansourian", "Tabari"},
                              {"Zhangwei", "Okamori", "Baeksu", "Phanrat", "Deshkar", "Tranvu", "Gankhuyar", "Sirikun"},
                              {"Abdalleh", "Mwendai", "Okonjwo", "Dialoba", "Nkosani", "Tesfali", "Chirwada", "Boatengi"},
                              {"Quintero", "Salvatier", "Brizuelo", "Montaldo", "Arrieta", "Cordobes", "Valdivar", "Peralte"},
                              {"Hollister", "Whitcombe", "Redfearn", "Ashdown", "Calloway", "Thornbury", "Marlowe", "Keating"},
                              {"Tuilagi", "Parata", "Whitlam-Hart", "Faleolo", "Ngatai", "Bannerman", "Vaka", "Rangi"}};
static int regionOf(int n) {
  auto& c = G.nat[n];
  static const char* me =
      "TUR SYR LBN ISR PSX JOR IRQ IRN SAU YEM OMN ARE QAT BHR KWT EGY LBY TUN DZA MAR AFG AZE UZB TKM TJK HOU HEZ HAM KTH ISL ";
  return strstr(me, (c.code + " ").c_str()) ? 1
         : c.cont == "Asia"                 ? 2
         : c.cont == "Africa"               ? 3
         : c.cont == "South America"        ? 4
         : c.cont == "North America"        ? (c.code == "USA" || c.code == "CAN" ? 5 : 4)
         : c.cont == "Oceania"              ? 6
                                            : 0;
}
string madeName(int n, uint32_t k) {
  int r = regionOf(n);
  return string(F[r][k % 8]) + " " + L[r][(k / 8) % 8];
}
string leaderName(int n) {  // the same invented person every time. A real leader is never quoted, a spokesperson talks instead
  auto& c = G.nat[n];
  if (n < (int)G.realm.size() && !G.realm[n].real && G.realm[n].leader.size()) return G.realm[n].leader;
  if (c.code == "ISR") return "Avner Talmari";
  int r = regionOf(n);
  int k = 0;  // counted, not hashed, so no two leaders in one region share a name
  static vector<std::pair<uint32_t, int>> seen;
  static uint32_t sd = 0;
  if (sd != G.seed) sd = G.seed, seen.clear();
  for (auto& q : seen)
    if (q.first == uint32_t(n))
      return string(F[r][q.second % 64 * 3 % 8]) + " " + L[r][(q.second % 64 * 5 + q.second % 64 / 8) % 8];
  k = int(hashOf(c.code.empty() ? c.name : c.code) % 64);
  for (bool hit = true; hit;) {
    hit = false;
    for (auto& q : seen)
      if (q.second % 64 == k && (int)(q.second / 64) == r) hit = true;
    if (hit) k = (k + 1) % 64;
    if (seen.size() > 400) break;
  }
  seen.push_back({uint32_t(n), r * 64 + k});
  return string(F[r][k * 3 % 8]) + " " + L[r][(k * 5 + k / 8) % 8];
}
string leaderRole(int n) {
  auto& c = G.nat[n];
  if (n < (int)G.realm.size() && G.realm[n].real) return "Government spokesperson";
  if (n < (int)G.realm.size() && G.realm[n].title.size()) return G.realm[n].title;
  if (c.kind == MILITANT) return "Commander";
  if (c.kind == UPRISING) return "Leader";
  return c.ideo == MONARCHY    ? "Head of the royal court"
         : c.ideo == JUNTA     ? "General"
         : c.ideo == SOCIALIST ? "Party secretary"
         : c.ideo == DEMOCRACY ? "Prime minister"
         : c.ideo == RELIGIOUS ? "Head of government"
                               : "President";
}

/* ---------- front pages ---------- */
void press(int kind, int a, int b, int town, float n) {
  if (kind == P_LAND && a != G.player && b != G.player && power(a) < 300) return;
  int P = G.player;
  bool mine = a == P || b == P || (P >= 0 && (friendly(P, a) || (b >= 0 && friendly(P, b))));
  float big = power(a) + (b >= 0 ? power(b) : 0);
  static int last = -99, lastBig = -99;
  static uint32_t sd = 0;
  if (sd != G.seed || last > G.day()) sd = G.seed, last = lastBig = -99;
  if (kind == P_CRIME && !mine) return;
  if (kind == P_NUKE || (kind == P_FORM && n > .5f)) big = 9999;
  if (!mine && (big < 900 || kind == P_STRIKE || kind == P_CALM)) return;
  static int lastHit = -99;
  if (lastHit > G.day()) lastHit = -99;
  if (kind == P_STRIKE && G.day() - lastHit < 14) return;
  if (G.day() - last < (a == P || b == P ? 4 : 9)) {  // only something huge pushes in this soon
    if (!((a == P || b == P) && (kind == P_CAPITAL || kind == P_WAR || kind == P_FALL || kind == P_FORM || kind == P_BUST)) &&
        !(kind == P_NUKE && G.day() - last > 1) && !(kind == P_NUKE && (a == P || b == P)))
      return;
  }
  last = G.day();
  if (kind == P_STRIKE) lastHit = last;
  Paper p;
  p.id = G.uid++;
  p.tick = G.tick;
  p.kind = (uint8_t)kind;
  p.a = a;
  p.b = b;
  p.at = town >= 0 ? W.node[town] : W.node[G.nat[a].cap];
  int home = P >= 0 && G.nat[P].alive ? P : a;
  const string& city = W.town[G.nat[home].cap].name;
  static const char* tn[] = {"Herald", "Courier", "Gazette", "Tribune", "Chronicle", "Daily Post", "Observer", "Morning Star"};
  p.paper = "The " + city + " " + tn[hashOf(city) % 8];
  int since = 0, deadA = 0, deadB = 0;
  for (auto& w : G.wars) {
    bool x = std::count(w.A.begin(), w.A.end(), a), y = std::count(w.B.begin(), w.B.end(), a);
    if ((x || y) && b >= 0 && (std::count(w.A.begin(), w.A.end(), b) || std::count(w.B.begin(), w.B.end(), b))) {
      since = G.day() - w.since;
      for (int i : x ? w.A : w.B) deadA += (int)w.dead[i];
      for (int i : x ? w.B : w.A) deadB += (int)w.dead[i];
    }
  }
  auto num = [](int v) {
    string s = std::to_string(v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
  };
  std::map<string, string> m = {{"A", G.nat[a].name},
                                {"B", b >= 0 ? G.nat[b].name : ""},
                                {"T", town >= 0 ? W.town[town].name : "the border"},
                                {"C", b >= 0 ? W.town[G.nat[b].cap].name : ""},
                                {"LA", leaderName(a)},
                                {"LB", b >= 0 ? leaderName(b) : ""},
                                {"RA", leaderRole(a)},
                                {"RB", b >= 0 ? leaderRole(b) : ""},
                                {"D", since < 2 ? "hours" : std::to_string(since) + " days"},
                                {"DA", num(deadA / 100 * 100)},
                                {"DB", num(deadB / 100 * 100)},
                                {"NA", std::to_string(brigades(a))},
                                {"NB", b >= 0 ? std::to_string(brigades(b)) : "0"},
                                {"N", std::to_string(std::max(1, (int)n))}};
  bool we = a == P, us = b == P;
  string h, s, t;
  switch (kind) {
    case P_WAR:
      h = we   ? pick({"WE ARE AT WAR", "WAR WITH {B}", "THE TROOPS GO IN"})
          : us ? pick({"INVADED", "{A} ATTACKS", "WAR COMES TO US"})
               : pick({"{A} INVADES {B}", "WAR", "TANKS ROLL INTO {B}"});
      s = pick({"{NA} brigades face {NB} across the border", "{RA} {LA} says there was no other choice",
                "Borders closed as reservists get the call"});
      t = pick({"The announcement came before dawn. {RA} {LA} told the nation that talks were finished and that the army of {A} "
                "had its orders.",
                "Residents near the frontier woke to artillery. By breakfast the first columns were on the road and phone lines "
                "into {B} were down."}) +
          "\n" +
          pick({"In {C}, {RB} {LB} called it \"a crime we will answer\" and ordered every reserve unit to report by nightfall.",
                "Neighbouring governments urged both sides to stop. Nobody we spoke to expects them to."});
      break;
    case P_CAPITAL:
      h = we   ? pick({"{T} IS OURS", "VICTORY IN {T}", "FLAG RAISED OVER {T}"})
          : us ? pick({"{T} HAS FALLEN", "THE CAPITAL IS LOST"})
               : pick({"{T} FALLS", "{T} FALLS TO {A}", "CAPITAL CAPTURED"});
      s = "The capital of {B} is lost after {D} of fighting";
      t = pick({"Troops loyal to {A} reached the centre of {T} last night. Government buildings were empty and still smoking.",
                "The last defenders pulled out over the ring road as {A} closed in from two sides."}) +
          "\nOur correspondents put losses at about {DA} for the attackers and {DB} for {B}. {RB} {LB} has not been seen since.";
      break;
    case P_FALL:
      h = us ? "IT IS OVER" : pick({"{B} SURRENDERS", "{B} GIVES UP", "GUNS FALL SILENT"});
      s = "{A} dictates terms after {D} of war";
      t = "The signing took eleven minutes. {RB} {LB} left without speaking to reporters.\nThe war cost {A} around {DA} "
          "casualties and {B} around {DB}. Aid groups say the real number is higher.";
      break;
    case P_RISING:
      h = pick({"REVOLT IN {T}", "{A} RISES UP", "GUNFIRE IN {T}"});
      s = "Armed groups seize police stations and cut the roads";
      t = "Barricades went up across {T} overnight as fighters calling themselves {A} declared that {B} no longer speaks for "
          "them.\nThe government in {C} promised order within days. Local shopkeepers were boarding up for longer.";
      break;
    case P_LAND:
      h = we || !us ? pick({"BEACHES STORMED AT {T}", "WE'RE ASHORE", "THE LANDING AT {T}"})
                    : pick({"THEY CAME BY SEA", "ENEMY LANDS AT {T}"});
      if (!we && h == "WE'RE ASHORE") h = "{A} IS ASHORE";
      s = "{A} opens a new front on the coast of {B}";
      t = "Landing craft hit the shore near {T} at first light under a heavy barrage from the fleet.\nBy evening the first "
          "streets were in the hands of {A}, and engineers were clearing the harbour for what comes next.";
      break;
    case P_CLASH:
      h = we   ? pick({"WE STRIKE {B}", "MISSILES LAUNCHED"})
          : us ? pick({"UNDER ATTACK", "SIRENS OVER {C}"})
               : pick({"{A} STRIKES {B}", "MISSILES FLY", "NOT WAR, NOT PEACE"});
      s = "No troops cross the border, but nobody is calling this peace";
      t = "{RA} {LA} described it as a limited response. {RB} {LB} promised an answer.\nAirlines have rerouted, embassies "
          "are thinning out their staff, and both capitals insist they do not want a war.";
      break;
    case P_STRIKE:
      h = we   ? pick({"DIRECT HIT", "{T} IN FLAMES"})
          : us ? pick({"{T} HIT", "NIGHT OF FIRE IN {T}"})
               : pick({"{T} IN FLAMES", "{A} HITS {T}"});
      s = "Sirens, then silence, then smoke over {T}";
      t = "The first explosion was heard at 2:40 in the morning. Residents of {T} counted at least {N} more.\n{A} said it had "
          "struck military targets. {B} said it would answer at a time of its choosing.";
      break;
    case P_CALM:
      h = pick({"THE SKIES GO QUIET", "{A} AND {B} STEP BACK", "CEASEFIRE HOLDS"});
      s = "Neither side admits blinking first";
      t = "After weeks of missiles, the last sirens sounded two days ago. Shops in {C} have taken the tape off their "
          "windows.\nDiplomats credit back channels. Generals on both sides credit themselves.";
      break;
    case P_PEACE:
      h = pick({"PEACE", "IT'S OVER", "CEASEFIRE SIGNED"});
      s = "{A} and {B} end the war after {D}";
      t = "Crowds gathered before the ink was dry. The two sides have lost around {DA} and {DB} between them.\nWhat happens to "
          "the towns along the old front line is, for now, a question for the maps.";
      break;
    case P_COUP:
      h = pick({"ARMY TAKES POWER", "TANKS IN {T}", "GOVERNMENT TOPPLED"});
      s = "Generals promise elections, but not a date";
      t = "State television went to music at midnight. By morning a general was reading a statement and soldiers stood on every "
          "bridge in {T}.\nThe whereabouts of the old government of {A} are not known.";
      break;
    case P_FORM:
      h = we ? pick({"WE ARE {A}", "A NATION IS BORN", "{A}"}) : pick({"{A} IS BORN", "A NEW NAME ON THE MAP", "{A} PROCLAIMED"});
      s = "New flag raised over {T} as {RA} {LA} signs the proclamation";
      t =
          pick({"Church bells and car horns competed for an hour in {T}. By evening the old flags were gone from every public "
                "building and "
                "tailors were selling the new one from the pavement.\nNeighbouring governments asked for maps. They would like "
                "to know "
                "exactly where {A} thinks it ends.",
                "The crowd had been waiting since dawn. When {LA} read out the name, nobody could hear the rest.\nSchools close "
                "for a week. "
                "Printers have been told to start again on every map, stamp and banknote."});
      break;
    case P_NUKE:
      if (n > 3.5f) {
        h = pick({"{A} HAS THE BOMB", "THE GROUND SHOOK", "A NEW NUCLEAR POWER"});
        s = "Test felt hundreds of kilometres away";
        t = "Seismographs caught it first. An hour later {RA} {LA} confirmed that {A} had tested a nuclear weapon and called it "
            "a guarantee of "
            "peace.\nEmergency meetings are under way in a dozen capitals. Shops in neighbouring countries have sold out of "
            "tinned food.";
      } else if (n > 2.5f) {
        h = pick({"SECRET BOMB PROGRAMME FOUND", "WHAT WAS UNDER THE MOUNTAIN", "INSPECTORS EXPOSE {A}"});
        s = "Hidden plant was years into its work";
        t = "The factory was listed as a maker of refrigerators. Inspectors found long halls of centrifuges, still warm.\n{RA} "
            "{LA} of {A} says the "
            "site is for medicine. Sanctions are already being drafted.";
      } else {
        h = n > 1.5f ? pick({"THEY FIRED BACK", "{A} RETALIATES"}) : pick({"NUCLEAR WAR", "{C} IS GONE", "THE BOMB"});
        s = n > 1.5f ? "Missiles from {A} answer the attack within the hour" : "{A} launches nuclear weapons at {B}";
        t = "This edition was printed by hand. Power is out across the city and we do not know who will read it.\nIf you are "
            "indoors, stay there. "
            "Fill every container with water. Do not go to look for the light.";
      }
      break;
    case P_CRIME:
      if (n > 4.5f) {
        h = pick({"THE END OF {B}", "LAST OF {B} BEHIND BARS", "{B} IS FINISHED"});
        s = "Final arrests made near {T}";
        t = "The men who once ran {T} were led out one by one with coats over their heads. {RA} {LA} said {B} no longer exists.\n"
            "Neighbours were less sure. \"Somebody will want the corner,\" said one.";
      } else if (n > 3.5f) {
        h = pick({"CAUGHT WITH THE GUNS", "ARMS SCANDAL", "WHO SIGNED FOR THESE"});
        s = "{A} bought weapons on the black market";
        t = "The crates were marked as farm machinery. Inside were weapons with their numbers filed off, paid for by the "
            "government of {A}.\n{RA} {LA} has promised an inquiry. Friendly capitals have asked for one too.";
      } else if (n > 2.5f) {
        h = pick({"{A} IS BACK", "THEY NEVER LEFT", "FEAR RETURNS TO {T}"});
        s = "Armed men take over the streets of {T}";
        t = "They came back at night and by morning there were new faces at every junction in {T}. {A} had been written off as "
            "beaten.\nShops opened late. Police in {B} say the situation is under control, from a station outside town.";
      } else if (n > 1.5f) {
        h = pick({"{A} VANISHES", "WHERE DID THEY GO", "{A} GOES TO GROUND"});
        s = "Last positions near {T} found empty";
        t = "Soldiers of {B} walked into the last base of {A} without a shot. The beds were still warm.\nOfficials call it a "
            "victory. People who have watched this before call it a pause.";
      } else {
        h = pick({"DAWN RAID", "POLICE HIT {B}", "MILLIONS SEIZED"});
        s = "{B} loses money and men in {T}";
        t = "The doors went in at five. By breakfast police in {A} had a table covered in cash and a queue of men in "
            "handcuffs.\n{RA} {LA} called it a heavy blow against {B}. Nobody expects it to be the last raid.";
      }
      break;
    case P_BUST:
      if (n > 1.5f) {
        h = pick({"{A} STOPS PAYING", "BANKRUPT", "DEFAULT"});
        s = "Lenders lose more than half of what they are owed";
        t = "The finance ministry of {A} released two sentences after markets closed. The debt will not be paid, and there will "
            "be no "
            "questions.\nBanks in {T} put limits on withdrawals before the queue reached the corner. Economists expect the "
            "country to be "
            "locked out of borrowing for two years.";
      } else {
        h = pick({"BANKS SHUT THEIR DOORS", "RUN ON THE BANKS", "WHERE IS OUR MONEY"});
        s = "Queues in {T} as {A} runs out of cash";
        t = "It started with a rumour about one bank and a photograph of a locked door. By noon there were queues at all of "
            "them.\n{RA} {LA} says "
            "savings are safe. Nobody in the queue had heard the speech.";
      }
      break;
  }
  p.head = fill(h, m);
  for (char& c : p.head)
    if (c >= 'a' && c <= 'z') c -= 32;
  p.sub = fill(s, m);
  p.body = fill(t, m);
  p.mine = a == P || b == P;
  G.papers.push_back(p);
  if (G.papers.size() > 40) G.papers.erase(G.papers.begin());
}

/* ---------- messages from other leaders ---------- */
enum { R_NONE, R_BACKOFF, R_DEFY, R_TALK, R_ARMS, R_MONEY, R_SORRY, R_PEACE, R_NOPEACE, R_CALM, R_JOIN, R_THANKS };
static void msg(int from, int vs, int kind, const string& t, std::initializer_list<std::pair<const char*, int>> o) {
  for (auto& m : G.msgs)
    if ((m.from == from && G.day() - m.day < 40) || (m.from == from && m.kind == kind && kind == 3 && G.day() - m.day < 200))
      return;
  Msg m;
  m.id = G.uid++;
  m.day = G.day();
  m.from = from;
  m.vs = vs;
  m.kind = (uint8_t)kind;
  std::map<string, string> f = {{"ME", G.nat[from].name},
                                {"YOU", G.nat[G.player].name},
                                {"VS", vs >= 0 ? G.nat[vs].name : ""},
                                {"CAP", W.town[G.nat[from].cap].name},
                                {"YCAP", W.town[G.nat[G.player].cap].name}};
  m.text = fill(t, f);
  for (auto& x : o) m.opts.push_back(x.first), m.act.push_back(x.second);
  G.msgs.push_back(m);
  if (G.msgs.size() > 40) G.msgs.erase(G.msgs.begin());
}
static void hist_(int a, int b, float v) { G.hist[K(a, b)] = (int8_t)clampv(G.hist[K(a, b)] + v, -100.f, 100.f); }
string answerMsg(int id, int opt) {
  for (auto& m : G.msgs)
    if (m.id == id && !m.done && opt < (int)m.act.size()) {
      int P = G.player, o = m.from;
      m.done = true;
      m.said = (int8_t)opt;
      auto& N = G.nat[P];
      switch (m.act[opt]) {
        case R_BACKOFF:
          hist_(P, o, 14);
          N.stab = std::max(0.f, N.stab - 2);
          return G.nat[o].name + " has calmed down. Some people at home call it weakness";
        case R_DEFY:
          hist_(P, o, -10);
          N.stab = std::min(100.f, N.stab + 2);
          G.tension = std::min(100.f, G.tension + 1);
          return "Crowds at home cheer. " + G.nat[o].name + " does not";
        case R_TALK:
          hist_(P, o, 6);
          return "Talks are under way";
        case R_ARMS:
          return makeDeal(P, o, 9);
        case R_MONEY:
          return makeDeal(P, o, 4);
        case R_SORRY:
          hist_(P, o, -9);
          return "";
        case R_THANKS:
          hist_(P, o, 4);
          return "";
        case R_PEACE:
          for (auto& w : G.wars)
            if ((std::count(w.A.begin(), w.A.end(), P) && std::count(w.B.begin(), w.B.end(), o)) ||
                (std::count(w.B.begin(), w.B.end(), P) && std::count(w.A.begin(), w.A.end(), o))) {
              if ((std::count(w.A.begin(), w.A.end(), P) ? w.A[0] : w.B[0]) != P)
                return "Your ally leads this war, so it's their call";
              makePeace(w.id, KEEP, P);
              return "";
            }
          return "That war is already over";
        case R_CALM:
          endClash(P, o);
          return "";
        case R_JOIN:
          for (auto& w : G.wars)
            for (bool a : {true, false})
              if (std::count((a ? w.A : w.B).begin(), (a ? w.A : w.B).end(), o) &&
                  std::count((a ? w.B : w.A).begin(), (a ? w.B : w.A).end(), m.vs)) {
                joinWar(w, P, a);
                return "";
              }
          return "That war is already over";
      }
      return "";
    }
  return "";
}
void voices() {  // once a day
  int P = G.player;
  if (P < 0 || !G.nat[P].alive) return;
  for (auto& m : G.msgs)
    if (!m.done && G.day() - m.day > 20) m.done = true;
  int open = 0, newest = -99;
  for (auto& m : G.msgs) open += !m.done, newest = std::max(newest, m.day);
  if (open >= 3 || G.day() - newest < 3) return;
  int N = (int)G.nat.size();
  for (auto& w : G.wars) {
    bool A = std::count(w.A.begin(), w.A.end(), P), B = std::count(w.B.begin(), w.B.end(), P);
    if (!A && !B) continue;
    int o = (A ? w.B : w.A)[0], age = G.day() - w.since;
    if (age == 2 && rnd() < .8f) {
      msg(o, P, 0,
          (B ? pick({"This is your one chance to stand aside. My army is already on your roads and it will not stop at the "
                     "signposts.",
                     "You had every warning. Tell your people to stay indoors."})
             : pick({"You think you can walk in here? Every farmhouse between you and {CAP} has a rifle in it.",
                     "I have buried better generals than yours. Come and see.",
                     "You will remember this week for the rest of your life, however long that is."})),
          {{"We'll see", R_NONE}});
      return;
    }
    float sc = warScore(w, A);
    if (age > 25 && sc > 38 && rnd() < .12f) {
      msg(o, P, 1,
          pick({"Enough. Keep what you have taken. Just stop the guns before there is nothing left here to govern.",
                "I am writing this myself because my staff will not. Let us end it. The ground you hold is yours."}),
          {{"Accept, we keep the land", R_PEACE}, {"No. We finish this", R_NOPEACE}});
      return;
    }
    if (age > 15 && sc < -30 && rnd() < .08f) {
      msg(o, P, 0,
          pick({"Your maps must be depressing to look at by now. Mine are lovely.",
                "My soldiers send postcards from your towns. Shall I forward you one?"}),
          {{"Ignore it", R_NONE}});
      return;
    }
  }
  if (auto* c = [&]() -> Clash* {
        for (auto& x : G.clashes)
          if (x.a == P || x.b == P) return &x;
        return nullptr;
      }()) {
    int o = c->a == P ? c->b : c->a, s = c->a == P ? 0 : 1;
    if (G.day() - c->since > 8 && c->lastBy == o && c->dealt[s] - c->dealt[1 - s] < 1.8f && rnd() < .14f) {
      msg(o, P, 1,
          pick({"You've made your point and so have I. If your missiles stay in their tubes tonight, so do mine.",
                "This goes no further than the two of us. We stop, you stop, and we both tell our people we won."}),
          {{"Agreed. We stop", R_CALM}, {"Not yet", R_DEFY}});
      return;
    }
    if (G.day() - c->since == 1) {
      msg(o, P, 0,
          pick({"Strike us again and I promise you will not enjoy the reply.",
                "We can both keep this small. That depends on you."}),
          {{"Understood", R_NONE}, {"Is that a threat?", R_DEFY}});
      return;
    }
  }
  if (rnd() > .16f) return;
  int k = rint_(N);
  for (int i = 0; i < N; i++) {
    int o = (k + i) % N;
    auto& c = G.nat[o];
    if (o == P || !c.alive || atWar(o, P)) continue;
    if (allied(o, P) && inWar(o)) {
      vector<int> e = enemiesOf(o);
      if (e.empty()) continue;
      int v = e[0];
      for (int x : e)
        if (power(x) > power(v)) v = x;
      if (atWar(P, v) || power(v) < power(o) * .8f) continue;
      msg(o, v, 2,
          pick(
              {"{VS} is grinding us down and I am running out of ways to say that politely. We need rifles. Tonight, if you can.",
               "I have boys holding a line with forty rounds each. You are our friend. Act like it.",
               "{CAP} is still standing. I don't know for how much longer. Please."}),
          {{"Send weapons", R_ARMS}, {"Send money", R_MONEY}, {"Join the war", R_JOIN}, {"We can't help", R_SORRY}});
      return;
    }
    if (G.hist[K(o, P)] < -38 && power(o) > power(P) * .5f && c.kind == STATE && !allied(o, P) && c.cont == G.nat[P].cont &&
        rnd() < .3f) {
      msg(o, P, 3,
          pick({"Your jets keep brushing my airspace. Call them back, or I will assume you mean it.",
                "My generals want a war. I am telling them no. Give me a reason to keep telling them no.",
                "Every week you test me. One week I will stop being patient."}),
          {{"Pull back a little", R_BACKOFF}, {"Try me", R_DEFY}, {"Let's talk", R_TALK}});
      return;
    }
    if (c.lord == P && rnd() < .2f) {
      msg(o, P, 4,
          pick({"We fly your flag next to ours, as agreed. My people would like something in return besides the flag.",
                "{CAP} is loyal. {CAP} is also broke."}),
          {{"Send money", R_MONEY}, {"Be patient", R_SORRY}});
      return;
    }
    if (G.hist[K(o, P)] > 55 && G.nat[P].kills > 6 && rnd() < .06f) {
      msg(o, P, 5,
          pick({"We are all watching. My cabinet cheered, which they never do.",
                "Good hunting, my friend. If you need anything, ask before you need it."}),
          {{"Thank you", R_THANKS}});
      return;
    }
  }
}
