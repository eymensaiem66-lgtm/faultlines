// Everything drawn on top of the ground: NATO symbols, names, battles, convoys and aircraft.
#include "fx.h"
namespace ui {
static std::unordered_map<int, V2> smooth;
static ImDrawList* dl;
static std::array<float, 4> B;
vector<Chip> chips;
struct NLabel {
  int n;
  V2 p;
  float r;
};
static vector<NLabel> nl;
static float nlT = 0;
static ImVec2 iv(V2 p) { return {p.x, p.y}; }
static bool vis(V2 p, float m = 0) { return p.x > B[0] - m && p.x < B[2] + m && p.y > B[1] - m && p.y < B[3] + m; }
void outText(ImDrawList* d, ImFont* f, float sz, ImVec2 p, ImU32 c, const char* t, int a) {
  ImU32 k = IM_COL32(0, 0, 0, a);
  for (int i = 0; i < 4; i++) d->AddText(f, sz, {p.x + (i & 1 ? 1.f : -1.f), p.y + (i & 2 ? 1.f : -1.f)}, k, t);
  d->AddText(f, sz, p, c, t);
}

/* ---------- flags ---------- */
void drawFlag(ImDrawList* d, ImVec2 p, float w, int n) { drawFlag(d, p, w, G.nat[n]); }
void drawFlag(ImDrawList* d, ImVec2 p, float w, const Nation& N) {
  float h = w * .68f;
  if (N.flag >= 0) {
    int c = N.flag % 16, r = N.flag / 16;
    float U = 1 / 16.f, V = 45.f / flagH;
    d->AddImage((ImTextureID)(intptr_t)flagTex, p, {p.x + w, p.y + h}, {c * U + .001f, r * V + .001f},
                {(c + 1) * U - .001f, (r + 1) * V - .001f});
  } else
    drawFlag(d, p, w, h, N.custom);
  d->AddRect(p, {p.x + w, p.y + h}, IM_COL32(0, 0, 0, 150));
}
// the fancier badges, each drawn in a box from -1 to 1
static void emblem(ImDrawList* d, ImVec2 o, float r, ImU32 e, int k) {
  auto P = [&](float x, float y) { return ImVec2(o.x + x * r, o.y + y * r); };
  auto poly = [&](std::initializer_list<ImVec2> v) {
    ImVec2 q[24];
    int n = 0;
    for (auto& a : v) q[n++] = P(a.x, a.y);
    d->AddConcavePolyFilled(q, n, e);
  };
  auto ln = [&](float a, float b, float c, float f, float t) { d->AddLine(P(a, b), P(c, f), e, std::max(1.f, t * r)); };
  auto st = [&](float x, float y, float s) {
    ImVec2 v[10];
    for (int i = 0; i < 10; i++) {
      float t = -1.5708f + i * .62832f, m = i & 1 ? s * .42f : s;
      v[i] = P(x + std::cos(t) * m, y + std::sin(t) * m);
    }
    d->AddConcavePolyFilled(v, 10, e);
  };
  switch (k) {
    case 7:
    case 8:  // wings spread, seen from the front
      for (int s : {-1, 1}) {
        poly({{s * .12f, -.30f},
              {s * .42f, -.72f},
              {s * .98f, -.80f},
              {s * .84f, -.42f},
              {s * .92f, -.36f},
              {s * .72f, -.06f},
              {s * .78f, .04f},
              {s * .50f, .22f},
              {s * .14f, .22f}});
        ln(s * .10f, .40f, s * .38f, .78f, .13f);
      }
      poly(
          {{-.17f, -.42f}, {.17f, -.42f}, {.21f, .20f}, {.09f, .48f}, {.32f, .98f}, {-.32f, .98f}, {-.09f, .48f}, {-.21f, .20f}});
      if (k == 7) {
        d->AddCircleFilled(P(.02f, -.60f), .20f * r, e, 14);
        d->AddTriangleFilled(P(-.10f, -.72f), P(-.40f, -.54f), P(-.10f, -.48f), e);
      } else
        for (int s : {-1, 1}) {
          ln(0, -.36f, s * .18f, -.62f, .17f);
          d->AddCircleFilled(P(s * .20f, -.72f), .16f * r, e, 12);
          d->AddTriangleFilled(P(s * .28f, -.82f), P(s * .54f, -.68f), P(s * .28f, -.62f), e);
        }
      break;
    case 9:
      d->PathArcTo(P(.04f, -.06f), .66f * r, -1.25f, 2.3f, 20);
      d->PathStroke(e, 0, .20f * r);
      ln(-.40f, .44f, -.72f, .80f, .20f);
      ln(-.38f, -.34f, .56f, .72f, .17f);
      ln(-.66f, -.14f, -.14f, -.62f, .30f);
      break;
    case 10:
      for (int i = 0; i < 12; i++) st(std::cos(i * .5236f) * .95f, std::sin(i * .5236f) * .95f, .20f);
      break;
    case 11:
      poly({{-.82f, -.42f}, {-.42f, .02f}, {0, -.66f}, {.42f, .02f}, {.82f, -.42f}, {.64f, .46f}, {-.64f, .46f}});
      d->AddRectFilled(P(-.64f, .54f), P(.64f, .74f), e);
      for (float x : {-.82f, 0.f, .82f}) d->AddCircleFilled(P(x, x ? -.50f : -.74f), .12f * r, e, 10);
      break;
    case 12:
      for (int s : {-1, 1}) {
        ln(-s * .62f, .66f, s * .80f, -.80f, .15f);
        ln(-s * .72f, .26f, -s * .22f, .76f, .13f);
        ln(-s * .62f, .66f, -s * .82f, .86f, .20f);
      }
      break;
    case 13:
      d->AddRectFilled(P(-.10f, .40f), P(.10f, .95f), e);
      for (int i = 0; i < 3; i++)
        d->AddTriangleFilled(P(0, -.98f + i * .36f), P(-.42f - i * .16f, -.22f + i * .36f), P(.42f + i * .16f, -.22f + i * .36f),
                             e);
      break;
    case 14:
      poly({{0, -.98f}, {.24f, -.52f}, {.13f, .10f}, {.13f, .22f}, {-.13f, .22f}, {-.13f, .10f}, {-.24f, -.52f}});
      for (int s : {-1, 1}) {
        d->PathArcTo(P(s * .52f, -.14f), .30f * r, s > 0 ? -3.3f : .16f - 0.f, s > 0 ? .5f : -3.64f, 14);
        d->PathStroke(e, 0, .20f * r);
        ln(s * .22f, -.08f, s * .10f, .30f, .16f);
        ln(s * .06f, .36f, s * .34f, .80f, .15f);
      }
      d->AddRectFilled(P(-.42f, .20f), P(.42f, .36f), e);
      ln(0, .30f, 0, .95f, .18f);
      break;
    case 15:
      ln(0, -.95f, 0, .95f, .16f);
      for (int s : {-1, 1}) ln(s * .56f, -.76f, s * .56f, -.10f, .15f), ln(s * .56f, -.12f, s * .30f, .22f, .15f);
      ln(-.34f, .20f, .34f, .20f, .15f);
      ln(-.24f, .60f, .24f, .60f, .13f);
      break;
    case 16:
      d->AddCircle(P(0, -.74f), .18f * r, e, 14, .12f * r);
      ln(0, -.56f, 0, .88f, .16f);
      ln(-.40f, -.30f, .40f, -.30f, .14f);
      d->PathArcTo(P(0, .14f), .74f * r, .25f, 2.89f, 16);
      d->PathStroke(e, 0, .16f * r);
      break;
    case 17:
      for (int i = 0; i < 28; i++) {
        auto O = [&](int k, float R, float x, float a) {
          float t = 3.14159f + (k / 14.f - 1) * (3.14159f - a);
          return P(x + std::cos(t) * R, std::sin(t) * R);
        };
        ImVec2 q[4] = {O(i, .8f, 0, .84f), O(i + 1, .8f, 0, .84f), O(i + 1, .64f, .3f, 1.196f), O(i, .64f, .3f, 1.196f)};
        d->AddTriangleFilled(q[0], q[1], q[2], e);
        d->AddTriangleFilled(q[0], q[2], q[3], e);
      }
      break;
    case 18:
      d->AddCircle(o, .82f * r, e, 30, .13f * r);
      d->AddCircleFilled(o, .18f * r, e, 14);
      for (int i = 0; i < 12; i++) ln(0, 0, std::cos(i * .5236f) * .8f, std::sin(i * .5236f) * .8f, .07f);
      break;
    case 19:
      poly({{0, -.86f}, {.98f, .74f}, {-.98f, .74f}});
      break;
    case 20:
      poly({{-1.05f, .68f}, {-.40f, -.42f}, {-.14f, -.04f}, {.24f, -.80f}, {1.05f, .68f}});
      break;
    case 21:
      poly({{-.24f, -.02f}, {.24f, -.02f}, {.10f, .96f}, {-.10f, .96f}});
      poly({{-.30f, -.12f}, {-.34f, -.46f}, {-.10f, -.62f}, {.04f, -.98f}, {.30f, -.56f}, {.34f, -.30f}, {.28f, -.12f}});
      break;
    case 22:
      poly({{0, -.98f},     {.20f, -.60f},  {.42f, -.70f},  {.34f, -.24f},  {.62f, -.46f}, {.70f, -.28f},
            {.98f, -.30f},  {.86f, .02f},   {.96f, .10f},   {.46f, .50f},   {.06f, .44f},  {.06f, .98f},
            {-.06f, .98f},  {-.06f, .44f},  {-.46f, .50f},  {-.96f, .10f},  {-.86f, .02f}, {-.98f, -.30f},
            {-.70f, -.28f}, {-.62f, -.46f}, {-.34f, -.24f}, {-.42f, -.70f}, {-.20f, -.60f}});
      break;
    case 23:
      st(0, -.80f, .28f), st(0, .80f, .32f), st(-.56f, -.10f, .27f), st(.52f, -.28f, .25f), st(.24f, .22f, .16f);
      break;
    case 24:
      for (int i = 0; i < 8; i++)
        ln(std::cos(i * .7854f) * .5f, std::sin(i * .7854f) * .5f, std::cos(i * .7854f) * .95f, std::sin(i * .7854f) * .95f,
           .28f);
      d->AddCircle(o, .52f * r, e, 26, .32f * r);
      break;
    case 25: {
      d->PathLineTo(P(.60f, .90f));
      d->PathLineTo(P(-.56f, .06f));
      d->PathBezierCubicCurveTo(P(-.80f, -.40f), P(-.50f, -.96f), P(-.20f, -.80f), 10);
      d->PathBezierCubicCurveTo(P(.10f, -.60f), P(.30f, -.40f), P(.66f, -.66f), 10);
      d->PathLineTo(P(.60f, .90f));
      d->PathStroke(e, 0, .16f * r);
      for (int i = 0; i < 5; i++)
        ln(-.32f + i * .19f, -.62f + i * .06f + (i > 2) * .02f, -.32f + i * .19f, .20f + i * .14f, .05f);
      break;
    }
    case 26:
      for (int i = 0; i < 3; i++) {
        float t = i * 2.0944f - 1.5708f, x = std::cos(t) * .46f, y = std::sin(t) * .46f;
        for (int j = 0; j < 16; j++) {
          float u = j / 15.f * 7.4f, q = .08f + u * .052f;
          d->PathLineTo(P(x + std::cos(u + t) * q, y + std::sin(u + t) * q));
        }
        d->PathStroke(e, 0, .13f * r);
      }
      break;
  }
}
void drawFlag(ImDrawList* d, ImVec2 p, float w, float h, const Flag& f) {
  auto C = [&](const float* c) { return ImGui::ColorConvertFloat4ToU32({c[0], c[1], c[2], 1}); };
  ImU32 a = C(f.c[0]), b = C(f.c[1]), c = C(f.c[2]), e = C(f.ec);
  auto R = [&](float x0, float y0, float x1, float y1, ImU32 k) {
    d->AddRectFilled({p.x + x0 * w, p.y + y0 * h}, {p.x + x1 * w, p.y + y1 * h}, k);
  };
  auto P = [&](float x, float y) { return ImVec2(p.x + x * w, p.y + y * h); };
  switch (f.layout) {
    case 0:
      R(0, 0, 1, .333f, a);
      R(0, .333f, 1, .667f, b);
      R(0, .667f, 1, 1, c);
      break;
    case 1:
      R(0, 0, .333f, 1, a);
      R(.333f, 0, .667f, 1, b);
      R(.667f, 0, 1, 1, c);
      break;
    case 2:
      R(0, 0, 1, .5f, a);
      R(0, .5f, 1, 1, b);
      d->AddTriangleFilled(P(0, 0), P(.42f, .5f), P(0, 1), c);
      break;
    case 3:
      R(0, 0, 1, 1, a);
      R(0, .4f, 1, .6f, b);
      R(.3f, 0, .3f + .2f * h / w, 1, b);
      break;
    case 4:
      R(0, 0, 1, 1, a);
      d->AddQuadFilled(P(0, .78f), P(.78f, 0), P(1, 0), P(0, 1), b);
      d->AddQuadFilled(P(0, 1), P(1, 0), P(1, .22f), P(.22f, 1), c);
      break;
    case 5:
      R(0, 0, 1, 1, a);
      R(0, .28f, 1, .72f, b);
      break;
    case 7:
      R(0, 0, 1, .5f, a);
      R(0, .5f, 1, 1, b);
      break;
    case 8:
      R(0, 0, .5f, 1, a);
      R(.5f, 0, 1, 1, b);
      break;
    case 9:
      R(0, 0, .5f, .5f, a);
      R(.5f, 0, 1, .5f, b);
      R(0, .5f, .5f, 1, b);
      R(.5f, .5f, 1, 1, a);
      break;
    case 10:
      for (int i = 0; i < 9; i++) R(0, i / 9.f, 1, (i + 1) / 9.f, i & 1 ? b : a);
      R(0, 0, .44f, 5 / 9.f, c);
      break;
    case 11:
      R(0, 0, 1, 1, a);
      d->PushClipRect(p, {p.x + w, p.y + h}, true);
      d->AddLine(P(-.05f, -.05f), P(1.05f, 1.05f), b, h * .19f);
      d->AddLine(P(-.05f, 1.05f), P(1.05f, -.05f), b, h * .19f);
      d->PopClipRect();
      break;
    case 12:
      R(0, 0, 1, 1, a);
      d->AddTriangleFilled(P(0, 1), P(1, 0), P(1, 1), b);
      break;
    case 13:
      R(0, 0, 1, 1, b);
      R(.09f, .13f, .91f, .87f, a);
      break;
    case 14:
      R(0, 0, 1, 1, a);
      R(.5f - .1f * h / w, 0, .5f + .1f * h / w, 1, b);
      R(0, .4f, 1, .6f, b);
      break;
    case 15:
      R(0, 0, 1, 1, a);
      d->PushClipRect(p, {p.x + w, p.y + h}, true);
      for (int i = 0; i < 16; i += 2) {
        float t = i * .3927f, q = w;
        d->AddTriangleFilled(P(.5f, .5f), {p.x + w * .5f + std::cos(t - .196f) * q, p.y + h * .5f + std::sin(t - .196f) * q},
                             {p.x + w * .5f + std::cos(t + .196f) * q, p.y + h * .5f + std::sin(t + .196f) * q}, b);
      }
      d->PopClipRect();
      break;
    case 16:
      R(0, 0, 1, 1, a);
      d->AddQuadFilled(P(.5f, .08f), P(.93f, .5f), P(.5f, .92f), P(.07f, .5f), b);
      d->AddCircleFilled(P(.5f, .5f), h * .25f, c, 28);
      break;
    case 17:
      R(0, 0, 1, .5f, b);
      R(0, .5f, 1, 1, c);
      R(0, 0, .34f, 1, a);
      break;
    case 18:
      for (int i = 0; i < 5; i++) R(0, i / 5.f, 1, (i + 1) / 5.f, i & 1 ? b : a);
      d->AddTriangleFilled(P(0, 0), P(.52f, .5f), P(0, 1), c);
      break;
    case 19:
      R(0, 0, 1, 1, a);
      R(0, .22f, 1, .78f, b);
      R(0, .29f, 1, .71f, c);
      break;
    case 20:
      R(0, 0, 1, 1, a);
      R(0, 0, .5f, .54f, b);
      break;
    default:
      R(0, 0, 1, 1, a);
  }
  int Y = f.layout;
  ImVec2 o = P(Y == 2 || Y == 18 ? .16f
               : Y == 3          ? .3f + .1f * h / w
               : Y == 10         ? .22f
               : Y == 17         ? .17f
               : Y == 20         ? .25f
                                 : .5f,
               Y == 10 || Y == 20 ? .27f : .5f);
  float r = h * (Y == 0 || Y == 2 || Y == 18 || Y == 14                ? .15f
                 : Y == 10 || Y == 20 || Y == 16 || Y == 17 || Y == 19 ? .17f
                                                                       : .24f);
  if (Y == 17 && f.emblem == 4) r *= .55f;
  auto star = [&](ImVec2 q, float s, ImU32 k, float rot = 0) {
    ImVec2 v[10];
    for (int i = 0; i < 10; i++) {
      float t = -1.5708f + rot + i * .62832f, m = i & 1 ? s * .4f : s;
      v[i] = {q.x + std::cos(t) * m, q.y + std::sin(t) * m};
    }
    for (int i = 1; i < 10; i += 2) d->AddTriangleFilled(v[i], v[(i + 1) % 10], v[(i + 2) % 10], k);
    ImVec2 q5[5];
    for (int i = 0; i < 5; i++) q5[i] = v[i * 2 + 1];
    d->AddConvexPolyFilled(q5, 5, k);
  };
  switch (f.emblem) {
    case 1:
      star(o, r * 1.3f, e);
      break;
    case 2:
      d->AddCircleFilled(o, r, e, 28);
      break;
    case 3: {
      d->AddCircleFilled(o, r, e, 28);
      ImU32 bg = f.layout == 0 || f.layout == 5 || f.layout == 3 ? b : f.layout == 2 ? c : f.layout == 1 ? b : a;
      d->AddCircleFilled({o.x + r * .42f, o.y}, r * .82f, bg, 28);
      star({o.x + r * .75f, o.y}, r * .5f, e);
      break;
    }
    case 4:
      for (int i = -1; i < 2; i++) star({o.x + i * r * 1.7f, o.y}, r * .75f, e);
      break;
    case 5:
      d->AddRectFilled({o.x - r * .28f, o.y - r}, {o.x + r * .28f, o.y + r}, e);
      d->AddRectFilled({o.x - r, o.y - r * .28f}, {o.x + r, o.y + r * .28f}, e);
      break;
    case 6: {
      for (int i = 0; i < 8; i++) {
        float t = i * .7854f;
        d->AddTriangleFilled({o.x + std::cos(t) * r * 1.4f, o.y + std::sin(t) * r * 1.4f},
                             {o.x + std::cos(t + .35f) * r * .7f, o.y + std::sin(t + .35f) * r * .7f},
                             {o.x + std::cos(t - .35f) * r * .7f, o.y + std::sin(t - .35f) * r * .7f}, e);
      }
      d->AddCircleFilled(o, r * .75f, e, 24);
      break;
    }
    default:
      if (f.emblem > 6) emblem(d, o, r * 1.25f, e, f.emblem);
  }
}

/* ---------- NATO symbols ---------- */
static void anchor(ImDrawList* d, ImVec2 m, float h, ImU32 c, float t) {
  float r = h * .09f, y0 = m.y - h * .27f, y1 = m.y + h * .27f;
  d->AddCircle({m.x, y0}, r, c, 14, t);
  d->AddLine({m.x, y0 + r}, {m.x, y1}, c, t);
  d->AddLine({m.x - h * .16f, m.y - h * .08f}, {m.x + h * .16f, m.y - h * .08f}, c, t);
  d->PathArcTo({m.x, y1 - h * .25f}, h * .25f, .25f, 2.89f, 14);
  d->PathStroke(c, 0, t);
}
void natoIcon(ImDrawList* d, ImVec2 a, ImVec2 b, int k, ImU32 c, float t) {
  float w = b.x - a.x, h = b.y - a.y;
  ImVec2 m = {(a.x + b.x) / 2, (a.y + b.y) / 2};
  auto X = [&] {
    d->AddLine(a, b, c, t);
    d->AddLine({a.x, b.y}, {b.x, a.y}, c, t);
  };
  auto O = [&] { d->AddEllipse(m, {w * .34f, h * .28f}, c, 0, 24, t); };
  switch (k) {
    case 99:
      anchor(d, m, h * 1.15f, c, t);
      break;
    case INF:
      X();
      break;
    case MOTOR:
      X();
      d->AddLine({m.x, a.y}, {m.x, b.y}, c, t);
      break;
    case MECH:
      X();
      O();
      break;
    case ARMOR:
      O();
      break;
    case ARTY:
      d->AddCircleFilled(m, h * .20f, c, 16);
      break;
    case AIRDEF:
      d->PathArcTo({m.x, b.y}, w * .30f, 3.14159f, 6.28318f, 16);
      d->PathStroke(c, 0, t);
      break;
    case RECON:
      d->AddLine({a.x, b.y}, {b.x, a.y}, c, t);
      break;
    case ENGR: {
      float x = w * .26f, y = h * .22f;
      d->AddLine({m.x - x, m.y - y}, {m.x + x, m.y - y}, c, t);
      for (float s : {-x, 0.f, x}) d->AddLine({m.x + s, m.y - y}, {m.x + s, m.y + y}, c, t);
      break;
    }
    case SOF: {
      float s = h * .62f;
      const char* q = "SF";
      ImVec2 z = fHead->CalcTextSizeA(s, 1e9f, 0, q);
      d->AddText(fHead, s, {m.x - z.x / 2, m.y - z.y / 2}, c, q);
      break;
    }
    case MILITIA:
      X();
      d->AddLine({a.x + w * .2f, b.y - h * .16f}, {b.x - w * .2f, b.y - h * .16f}, c, t);
      break;
  }
}
ImU32 sideCol(int n, float a) {
  int me = G.player;
  ImVec4 c = me < 0         ? ImVec4(.62f + G.nat[n].col[0] * .3f, .62f + G.nat[n].col[1] * .3f, .62f + G.nat[n].col[2] * .3f, a)
             : n == me      ? ImVec4(.52f, .80f, .98f, a)
             : atWar(me, n) ? ImVec4(.98f, .48f, .44f, a)
             : clashOf(me, n)  ? ImVec4(.98f, .70f, .34f, a)
             : friendly(me, n) ? ImVec4(.62f, .72f, .96f, a)
                               : ImVec4(.70f, .86f, .64f, a);
  return ImGui::ColorConvertFloat4ToU32(c);
}
static void chip(V2 s, float w, int nat, int icon, const char* ech, bool sel, bool hov, float a) {
  float h = w * .66f;
  ImVec2 p = {std::floor(s.x - w / 2), std::floor(s.y - h / 2)}, q = {p.x + w, p.y + h};
  ImU32 ink = IM_COL32(12, 14, 18, int(240 * a));
  dl->AddRectFilled({p.x + 2, p.y + 3}, {q.x + 2, q.y + 3}, IM_COL32(0, 0, 0, int(90 * a)));
  dl->AddRectFilled(p, q, sideCol(nat, a));
  natoIcon(dl, p, q, icon, ink, std::max(1.f, w / 24));
  dl->AddRect(p, q, sel ? IM_COL32(255, 255, 255, 255) : ink, 0, 0, sel ? 2.5f : 1.3f);
  if (sel || hov) dl->AddRect({p.x - 3, p.y - 3}, {q.x + 3, q.y + 3}, IM_COL32(255, 210, 90, sel ? 255 : 150), 0, 0, 1.5f);
  if (ech) {
    float z = w * .36f;
    ImVec2 e = fBold->CalcTextSizeA(z, 1e9f, 0, ech);
    outText(dl, fBold, z, {s.x - e.x / 2, p.y - e.y * .92f}, IM_COL32(245, 245, 240, int(255 * a)), ech, int(150 * a));
  }
}
static void arrow(vector<ImVec2>& v, ImU32 c, float th);
void pathLine(const Unit& u, ImU32 c, float th) {
  vector<ImVec2> v{iv(view::project(u.p))};
  int at = u.a;
  auto seg = [&](int e, float t0, float t1, bool f) {
    auto& E = W.edge[e];
    for (int i = 1; i <= 6; i++) {
      float t = t0 + (t1 - t0) * i / 6;
      v.push_back(iv(view::project(along(E, false, f ? t : 1 - t))));
    }
  };
  size_t k = 0;
  if (u.e >= 0) {
    bool f = W.edge[u.e].a == u.a;
    int b = f ? W.edge[u.e].b : W.edge[u.e].a;
    seg(u.e, u.t, u.path.empty() ? u.stop : 1, f);
    at = b;
  }
  for (; k < u.path.size(); k++) {
    int e = -1;
    for (auto& a : W.adj[at])
      if (a.to == u.path[k] && (e < 0 || W.edge[a.e].km < W.edge[e].km)) e = a.e;
    if (e < 0) break;
    seg(e, 0, k + 1 == u.path.size() ? u.stop : 1, W.edge[e].a == at);
    at = u.path[k];
  }
  arrow(v, c, th);
}
static void arrow(vector<ImVec2>& v, ImU32 c, float th) {
  if (v.size() < 2) return;
  dl->AddPolyline(v.data(), (int)v.size(), IM_COL32(0, 0, 0, 120), 0, th + 2);
  dl->AddPolyline(v.data(), (int)v.size(), c, 0, th);
  ImVec2 a = v[v.size() - 2], b = v.back();
  float g = std::atan2(b.y - a.y, b.x - a.x), s = th * 4 + 3;
  dl->AddTriangleFilled({b.x + std::cos(g) * s, b.y + std::sin(g) * s},
                        {b.x + std::cos(g + 2.4f) * s, b.y + std::sin(g + 2.4f) * s},
                        {b.x + std::cos(g - 2.4f) * s, b.y + std::sin(g - 2.4f) * s}, c);
}

/* ---------- the drug trade ---------- */
bool crimeMap = false;
static void drugLines() {
  float now = (float)ImGui::GetTime();
  for (auto& r : drugRoutes) {
    if (r.g >= (int)G.nat.size() || r.n >= (int)G.nat.size() || !G.nat[r.g].alive || !G.nat[r.n].alive || G.crime[r.g].home < 0)
      continue;
    V2 a = W.node[G.crime[r.g].home], b = W.node[G.nat[r.n].cap], d = b - a;
    float L = len(d);
    if (L < 1) continue;
    V2 up = {d.y / L * L * .16f, -std::fabs(d.x) / L * L * .16f};
    auto at = [&](float t) { return view::project(a + d * t + up * (4 * t * (1 - t))); };
    auto& c = RACKET[r.what].col;
    ImVec2 q[33];
    for (int i = 0; i <= 32; i++) q[i] = iv(at(i / 32.f));
    float w = (1 + .55f * r.v) * S;
    dl->AddPolyline(q, 33, IM_COL32(0, 0, 0, 90), 0, w + 2 * S);
    dl->AddPolyline(q, 33, ImGui::ColorConvertFloat4ToU32({c[0], c[1], c[2], .55f}), 0, w);
    int k = std::max(1, int(L / 160));
    for (int i = 0; i < k; i++) {
      float t = std::fmod(now * 26 / L + i / (float)k + r.g * .37f, 1.f);
      dl->AddCircleFilled(iv(at(t)), w + 1.2f * S, ImGui::ColorConvertFloat4ToU32({c[0], c[1], c[2], 1}), 10);
    }
  }
  vector<ImVec4> used;
  for (int g = 0; g < (int)G.nat.size(); g++) {
    auto& n = G.nat[g];
    if (!n.alive || n.kind == STATE || G.crime[g].home < 0) continue;
    V2 h = W.node[G.crime[g].home];
    if (!vis(h, 5)) continue;
    ImVec2 p = iv(view::project(h));
    float r = 5.5f * S;
    ImU32 f = ImGui::ColorConvertFloat4ToU32({n.col[0], n.col[1], n.col[2], 1});
    dl->AddNgonFilled(p, r + 2 * S, IM_COL32(0, 0, 0, 190), 4);
    dl->AddNgonFilled(p, r, f, 4);
    if (hiding(g)) dl->AddNgonFilled(p, r * .5f, IM_COL32(10, 12, 14, 255), 4);
    if (cam.z < 1.6f && g != G.player) continue;
    float sz = 13.5f * S;
    ImVec2 z = fBold->CalcTextSizeA(sz, 1e9f, 0, n.name.c_str());
    ImVec4 b = {p.x - z.x / 2, p.y + 9 * S, p.x + z.x / 2, p.y + 9 * S + z.y};  // under the mark, clear of town names
    bool hit = false;
    for (auto& u : used) hit |= b.x < u.z && b.z > u.x && b.y < u.w && b.w > u.y;
    if (hit) continue;
    used.push_back(b);
    outText(dl, fBold, sz, {b.x, b.y}, IM_COL32(255, 250, 240, 255), n.name.c_str(), 170);
  }
}

/* ---------- the news look ---------- */
bool newsMap = false;
#include "newsmap.inl"

/* ---------- names on the map ---------- */
static void nationLabels(float dt) {
  nlT -= dt;
  if (nlT <= 0) {
    nlT = 1.5f;
    nl.clear();
    vector<std::array<float, 4>> s(G.nat.size());
    for (int n = 0; n < (int)G.nat.size(); n++) {
      auto& c = G.nat[n];
      if (!c.alive || c.cells < 20) continue;
      V2 o = W.node[c.cap];
      float r = std::sqrt(c.cells) / 3 * .95f + 1;
      s[n] = {o.x, o.y, r, 0};
    }
    for (int it = 0; it < 4; it++) {
      vector<V2> m(G.nat.size());
      vector<float> k(G.nat.size());
      for (int t = 0; t < W.NT; t++) {
        int n = hold(t);
        if (s[n][2] <= 0) continue;
        V2 d = W.node[t] - V2{s[n][0], s[n][1]};
        if (len(d) > s[n][2] * 1.1f) continue;
        m[n] = m[n] + W.node[t];
        k[n]++;
      }
      for (size_t n = 0; n < s.size(); n++)
        if (k[n] > 0) s[n][0] = m[n].x / k[n], s[n][1] = m[n].y / k[n];
    }
    for (size_t n = 0; n < s.size(); n++)
      if (s[n][2] > 0) nl.push_back({(int)n, {s[n][0], s[n][1]}, s[n][2]});
    std::sort(nl.begin(), nl.end(), [](const NLabel& a, const NLabel& b) { return a.r > b.r; });
  }
  if (style.news) {
    newsLabels();
    return;
  }
  vector<ImVec4> used;
  for (auto& l : nl) {
    auto& c = G.nat[l.n];
    if (!vis(l.p)) continue;
    string t = c.name;
    for (char& ch : t)
      if (ch >= 'a' && ch <= 'z') ch -= 32;
    float px = l.r * cam.z, sz = clampv(px * 1.7f / (t.size() * .62f + 1.5f), 0.f, 60 * S),
          a = clampv((sz - 8 * S) / (4 * S), 0.f, 1.f) * clampv((22 - cam.z) / 8, 0.f, 1.f);
    if (a <= .02f) continue;
    float sp = sz * .16f, w = 0;
    for (char ch : t) {
      char b[2] = {ch, 0};
      w += fBold->CalcTextSizeA(sz, 1e9f, 0, b).x + sp;
    }
    V2 p = view::project(l.p);
    ImVec4 r = {p.x - w / 2, p.y - sz * .5f, p.x + w / 2, p.y + sz * .5f};
    bool hit = false;
    for (auto& q : used)
      if (r.x < q.z && r.z > q.x && r.y < q.w && r.w > q.y) hit = true;
    if (hit) continue;
    used.push_back(r);
    float x = r.x;
    int al = int(205 * a);
    if ((unsigned char)*std::max_element(t.begin(), t.end(), [](char a, char b) { return (unsigned char)a < (unsigned char)b; }) >
        127) {
      ImVec2 z = fBold->CalcTextSizeA(sz, 1e9f, 0, t.c_str());
      outText(dl, fBold, sz, {p.x - z.x / 2, r.y}, IM_COL32(255, 252, 244, al), t.c_str(), al / 2);
    } else
      for (char ch : t) {
        char b[2] = {ch, 0};
        outText(dl, fBold, sz, {x, r.y}, IM_COL32(255, 252, 244, al), b, al / 2);
        x += fBold->CalcTextSizeA(sz, 1e9f, 0, b).x + sp;
      }
    if (sz > 13 * S && c.kind != STATE) drawFlag(dl, {p.x - 11 * S, r.y - 17 * S}, 22 * S, l.n);
  }
}
static void townLabels() {
  if (cam.z < (style.news ? 5 : 2.2f)) return;
  ImFont* F = style.news ? fNewsS : fHead;
  static vector<uint8_t> occ;
  int gw = int(ImGui::GetIO().DisplaySize.x / (12 * S)) + 2, gh = int(ImGui::GetIO().DisplaySize.y / (12 * S)) + 2;
  occ.assign(gw * gh, 0);
  int shown = 0, lim = int(150 / S);
  float need = cam.z < 5 ? 1.2f : cam.z < 9 ? .35f : cam.z < 16 ? .08f : 0;
  for (int t : W.byPop) {
    auto& w = W.town[t];
    bool cap = G.nat[hold(t)].cap == t;
    if (w.name.find(" of ") != string::npos) {
      if (cam.z > 14 && vis(w.p)) {
        V2 p = view::project(w.p);
        dl->AddCircleFilled(iv(p), 1.8f * S, IM_COL32(235, 235, 230, 130), 8);
      }
      continue;
    }
    if (!vis(w.p) || (w.pop < need && !cap)) continue;
    if (shown > lim) break;
    V2 p = view::project(w.p);
    float sz = (w.pop > 3 ? 17 : w.pop > .5f ? 15 : 13) * S * (cam.z < 5 ? .9f : 1);
    ImVec2 z = F->CalcTextSizeA(sz, 1e9f, 0, w.name.c_str());
    int x0 = int((p.x - 5 * S) / (12 * S)), x1 = int((p.x + z.x + 10 * S) / (12 * S)), y0 = int((p.y - z.y / 2) / (12 * S)),
        y1 = int((p.y + z.y / 2) / (12 * S));
    bool bad = x0 < 0 || y0 < 0 || x1 >= gw || y1 >= gh;
    for (int y = y0; y <= y1 && !bad; y++)
      for (int x = x0; x <= x1; x++)
        if (occ[y * gw + x]) {
          bad = true;
          break;
        }
    if (bad) {
      if (cam.z > 9) dl->AddRectFilled({p.x - 1.5f, p.y - 1.5f}, {p.x + 1.5f, p.y + 1.5f}, IM_COL32(235, 235, 230, 150));
      continue;
    }
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) occ[y * gw + x] = 1;
    shown++;
    float r = (w.pop > 1 ? 3.2f : 2.3f) * S;
    bool war = G.player >= 0 && atWar(G.player, hold(t));
    if (cap) {
      dl->AddRectFilled({p.x - r - 1, p.y - r - 1}, {p.x + r + 1, p.y + r + 1}, IM_COL32(10, 10, 12, 230));
      dl->AddRectFilled({p.x - r, p.y - r}, {p.x + r, p.y + r},
                        style.news ? IM_COL32(255, 235, 40, 255) : IM_COL32(255, 214, 110, 255));
    } else {
      dl->AddCircleFilled(iv(p), r + 1, IM_COL32(10, 10, 12, 220), 14);
      dl->AddCircleFilled(iv(p), r, war ? IM_COL32(255, 160, 150, 255) : IM_COL32(240, 240, 235, 255), 14);
    }
    outText(dl, F, sz, {p.x + r + 4 * S, p.y - z.y / 2}, war ? IM_COL32(255, 205, 198, 245) : IM_COL32(250, 248, 240, 245),
            w.name.c_str(), 170);
    auto& s = G.ts[t];
    if (cam.z > 12) {
      float x = p.x + r + 4 * S;
      static const char* tag[BUILDN] = {"", "F", "D", "A", "#", "", "", "AA"};
      for (int i = 0; i < BUILDN; i++)
        if (s.b[i] && *tag[i]) {
          ImVec2 q = fHead->CalcTextSizeA(11 * S, 1e9f, 0, tag[i]);
          dl->AddRectFilled({x, p.y + z.y / 2}, {x + q.x + 5 * S, p.y + z.y / 2 + 12 * S}, IM_COL32(8, 10, 13, 190));
          dl->AddText(fHead, 11 * S, {x + 2.5f * S, p.y + z.y / 2}, IM_COL32(255, 214, 110, 255), tag[i]);
          x += q.x + 7 * S;
        }
    }
  }
}

/* ---------- supply traffic, aircraft, battles ---------- */
static void traffic(float dt) {
  if (cam.z > 3)
    for (auto& c : G.convoys) {
      if (!vis(c.p, 3) || (G.player >= 0 && c.nat != G.player && !friendly(G.player, c.nat) && cam.z < 9)) continue;
      auto& q = smooth[-c.id];
      if (!q.x || len(q - c.p) > 6)
        q = c.p;
      else
        q = q + (c.p - q) * std::min(1.f, dt * 5);
      V2 p = view::project(q);
      float L = (c.rail ? 9 : 5) * S, w = 2.6f * S, ca = std::cos(c.ang), sa = std::sin(c.ang);
      ImU32 k = sideCol(c.nat, 1);
      for (int i = 0; i < (c.rail ? 1 : 2); i++) {
        float o = -i * 8 * S;
        ImVec2 m = {p.x + ca * o, p.y + sa * o};
        dl->AddQuadFilled({m.x + ca * L - sa * w, m.y + sa * L + ca * w}, {m.x + ca * L + sa * w, m.y + sa * L - ca * w},
                          {m.x - ca * L * .4f + sa * w, m.y - sa * L * .4f - ca * w},
                          {m.x - ca * L * .4f - sa * w, m.y - sa * L * .4f + ca * w}, k);
      }
    }
}
static void battles() {
  battleHover = -1;
  float tm = (float)ImGui::GetTime();
  ImVec2 mp = ImGui::GetIO().MousePos;
  for (auto& b : G.battles) {
    if (!vis(b.p, 2) || cam.z < 1.2f) continue;
    bool mine = G.player < 0 || friendly(G.player, b.A.nat) || friendly(G.player, b.D.nat);
    V2 p = view::project(b.p, .1f);
    float r = (cam.z < 5 ? 6 : 10) * S, cut = b.r;
    for (int i = 0; i < 6 && cam.z > 5; i++) {
      float q = std::fmod(tm * (.7f + i * .13f) + b.id * .37f + i * .21f, 1.f),
            a = b.id * 1.7f + i * 2.1f + std::floor(tm * (.7f + i * .13f) + b.id * .37f + i * .21f) * 2.3f;
      if (q < .30f && !paused) {
        float d = (.18f + .16f * (i % 3)) * cam.z;
        fx::flash(dl, {p.x + std::cos(a) * d, p.y + std::sin(a) * d * .8f}, (4 + q * 20) * S, 1 - q / .30f);
      }
    }
    static std::map<int, float> thump;
    if (!paused && cam.z > 5) {
      auto& t = thump[b.id];
      if (tm > t) t = tm + .5f + std::fmod(b.id * .77f + tm, 1.6f), snd::play(snd::ARTY, b.p, .5f);
      if (thump.size() > 400) thump.clear();
    }
    bool hv = std::hypot(mp.x - p.x, mp.y - p.y) < r * 1.4f && !ImGui::GetIO().WantCaptureMouse;
    if (hv) battleHover = b.id;
    dl->AddCircleFilled(iv(p), r + 2, IM_COL32(8, 9, 12, 230), 28);
    dl->PathLineTo(iv(p));
    dl->PathArcTo(iv(p), r, -1.5708f, -1.5708f + 6.28318f * cut, 24);
    dl->PathFillConvex(sideCol(b.A.nat, mine ? 1 : .6f));
    dl->PathLineTo(iv(p));
    dl->PathArcTo(iv(p), r, -1.5708f + 6.28318f * cut, 4.71239f, 24);
    dl->PathFillConvex(sideCol(b.D.nat, mine ? 1 : .6f));
    float s = r * .45f;
    dl->AddLine({p.x - s, p.y - s}, {p.x + s, p.y + s}, IM_COL32(10, 10, 12, 255), 2 * S);
    dl->AddLine({p.x - s, p.y + s}, {p.x + s, p.y - s}, IM_COL32(10, 10, 12, 255), 2 * S);
    if (hv || battleSel == b.id) dl->AddCircle(iv(p), r + 4, IM_COL32(255, 210, 90, 255), 28, 1.5f);
  }
}

/* ---------- formations ---------- */
static void army(float dt) {
  chips.clear();
  float zq = std::pow(1.5f, std::floor(std::log(cam.z) / std::log(1.5f))), cell = (cam.z < 15 ? 58 : 46) * S / zq;
  bool join = cam.z < 40;
  std::unordered_map<int64_t, int> at;
  int me = G.player;
  for (auto& u : G.units) {
    if (u.dead) continue;
    auto& q = smooth[u.id];
    if (!q.x || len(q - u.p) > 8 || paused)
      q = u.p;
    else
      q = q + (u.p - q) * std::min(1.f, dt * 5);
    bool sl = sel.count(u.id) > 0;
    if (!vis(q, 2)) continue;
    if (!showAll && me >= 0 && u.nat != me && !friendly(me, u.nat) && !atWar(me, u.nat)) continue;
    if (cam.z < 1.6f && u.nat != me && me >= 0 && !atWar(me, u.nat)) continue;
    if (style.mode > 3 && cam.z < 9 && !sl) continue;  // map layers are for reading, so armies step aside
    int64_t k = join ? (int64_t(u.nat) << 40 | int64_t(q.x / cell) << 20 | int64_t((q.y - W.y0) / cell))
                     : (int64_t(u.nat) << 40 | int64_t(q.x * 8) << 20 | int64_t((q.y - W.y0) * 8));
    auto it = at.find(k);
    if (it == at.end()) {
      at[k] = (int)chips.size();
      chips.push_back({});
      it = at.find(k);
    }
    auto& c = chips[it->second];
    c.ids.push_back(u.id);
    c.nat = u.nat;
    c.w = c.w + q;
    c.sel |= sl;
    c.org += u.org;
    c.hp += u.hp;
    c.sup = std::min(c.sup, u.sup);
    c.fight |= u.fight;
    if (c.ids.size() == 1) c.icon = unitIcon(u.bns);
  }
  std::sort(chips.begin(), chips.end(), [&](const Chip& a, const Chip& b) {
    if (a.sel != b.sel) return !a.sel;
    return (a.nat == me) < (b.nat == me) || ((a.nat == me) == (b.nat == me) && a.w.y / a.ids.size() < b.w.y / b.ids.size());
  });
  chipHover = -1;
  ImVec2 mp = ImGui::GetIO().MousePos;
  vector<ImVec4> placed;
  float w = (cam.z < 3 ? 22 : cam.z < 8 ? 27 : cam.z < 20 ? 32 : 38) * S;
  for (auto& c : chips) {
    int n = (int)c.ids.size();
    c.w = c.w * (1.f / n);
    c.org /= n;
    c.hp /= n;
    V2 p = view::project(c.w);
    if (cam.z > 9) p.y -= 14 * S;
    for (int k = 0; k < 6; k++) {
      bool hit = false;
      for (auto& r : placed)
        if (std::fabs(r.x - p.x) < w * .98f && std::fabs(r.y - p.y) < w * .86f) {
          hit = true;
          if (r.z == (float)c.nat)
            p.y = r.y - w * .92f;
          else
            p.x = r.x + (p.x >= r.x ? 1 : -1) * w * 1.02f;
          break;
        }
      if (!hit) break;
    }
    placed.push_back({p.x, p.y, (float)c.nat, 0});
    c.s = p;
    c.size = w;
  }
  if (!ImGui::GetIO().WantCaptureMouse)
    for (size_t i = 0; i < chips.size(); i++) {
      auto& c = chips[i];
      if (std::fabs(mp.x - c.s.x) < c.size * .55f && std::fabs(mp.y - c.s.y) < c.size * .42f) chipHover = (int)i;
    }
  for (size_t i = 0; i < chips.size(); i++) {
    auto& c = chips[i];
    int n = (int)c.ids.size();
    V2 g = view::project(c.w);
    if (len(g - c.s) > w * .5f) {
      dl->AddLine(iv(g), iv(c.s), IM_COL32(10, 12, 15, 180), 1.5f);
      dl->AddCircleFilled(iv(g), 2.2f * S, sideCol(c.nat, 1));
    }
    bool hv = (int)i == chipHover;
    float dim = me < 0 || c.nat == me || friendly(me, c.nat) || atWar(me, c.nat) ? 1 : .72f;
    chip(c.s, w, c.nat, c.icon, n >= 12 ? "XXX" : n >= 4 ? "XX" : "X", c.sel, hv, dim);
    float h = w * .66f, x = c.s.x - w / 2, y = c.s.y + h / 2 + 2;
    if (cam.z > 2.4f) {
      dl->AddRectFilled({x, y}, {x + w, y + 6 * S}, IM_COL32(8, 10, 13, 210));
      dl->AddRectFilled({x + 1, y + 1}, {x + 1 + (w - 2) * c.org, y + 3 * S}, IM_COL32(112, 200, 120, 255));
      dl->AddRectFilled({x + 1, y + 3.4f * S}, {x + 1 + (w - 2) * c.hp, y + 5.2f * S}, IM_COL32(235, 180, 80, 255));
    }
    if (c.sup < .25f && (c.nat == me || me < 0)) {
      ImVec2 q = {c.s.x + w / 2, c.s.y - h / 2};
      dl->AddCircleFilled(q, 6 * S, IM_COL32(200, 40, 30, 255), 14);
      dl->AddText(fBold, 12 * S, {q.x - 2.4f * S, q.y - 7 * S}, IM_COL32_WHITE, "!");
    }
    if (n > 1) {
      char b[8];
      snprintf(b, 8, "%d", n);
      ImVec2 z = fHead->CalcTextSizeA(13 * S, 1e9f, 0, b);
      ImVec2 q = {c.s.x - w / 2 - z.x / 2 - 1, c.s.y - h / 2 - 5 * S};
      dl->AddRectFilled({q.x - 3, q.y + 1}, {q.x + z.x + 3, q.y + z.y}, IM_COL32(8, 10, 13, 230));
      dl->AddText(fHead, 13 * S, q, IM_COL32(255, 255, 255, 255), b);
    }
    // close up, a brigade opens into its battalions, then companies
    if (n == 1 && (cam.z > 46 || (c.sel && cam.z > 26)))
      if (auto* u = unitById(c.ids[0])) {
        float bw = 21 * S, k = (float)u->bns.size(), gap = bw * 1.25f;
        if (cam.z > 40) {
          ImVec2 z = fHead->CalcTextSizeA(14 * S, 1e9f, 0, u->name.c_str());
          outText(dl, fHead, 14 * S, {c.s.x - z.x / 2, c.s.y - h / 2 - 27 * S}, IM_COL32(255, 255, 255, 240), u->name.c_str(),
                  180);
        }
        for (size_t j = 0; j < u->bns.size(); j++) {
          V2 q = {c.s.x + (j - (k - 1) / 2) * gap, c.s.y + 44 * S};
          dl->AddLine({c.s.x, c.s.y + h / 2 + 8 * S}, {q.x, q.y - bw * .33f}, IM_COL32(230, 230, 230, 90));
          chip(q, bw, c.nat, u->bns[j], "II", false, false, dim * (.55f + .45f * u->hp));
          if (cam.z > 62)
            for (int m = 0; m < 3; m++)
              chip({q.x + (m - 1) * bw * .40f, q.y + (19 + (m == 1 ? 4 : 0)) * S}, 8.5f * S, c.nat, u->bns[j], nullptr, false,
                   false, dim);
        }
      }
  }
  if (chipHover >= 0 && !boxing) {
    auto& c = chips[chipHover];
    auto* u = unitById(c.ids[0]);
    if (u && ImGui::BeginTooltip()) {
      drawFlag(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), 24 * S, c.nat);
      ImGui::Dummy({26 * S, 16 * S});
      ImGui::SameLine();
      ImGui::Text("%s", c.ids.size() > 1 ? (G.nat[c.nat].name + ", " + std::to_string(c.ids.size()) + " brigades").c_str()
                                         : u->name.c_str());
      float a = 0, d = 0, m = 0;
      for (int i : c.ids)
        if (auto* x = unitById(i)) a += unitAtk(*x), d += unitDef(*x), m += unitMen(*x);
      ImGui::TextDisabled("%s men   attack %.0f   defence %.0f", num(m).c_str(), a, d);
      ImGui::TextDisabled("readiness %.0f%%   strength %.0f%%   supplies %.0f%%", c.org * 100, c.hp * 100, c.sup * 100);
      if (c.ids.size() == 1 && u->fight) ImGui::TextColored(cBad, u->fight == 1 ? "Attacking" : "Under attack");
      if (c.ids.size() == 1 && u->cutoff) ImGui::TextColored(cBad, "Cut off from supply");
      ImGui::EndTooltip();
    }
  }
}
/* ---------- ships and landings ---------- */
vector<FleetChip> fleetChips;
int fleetHover = -1;
std::set<int> selFleet;
static void navyMap(float dt) {
  int me = G.player;
  // landings: a broad arrow from the port to the beach
  for (auto& L : G.landings) {
    bool mine = L.nat == me, seen = mine || me < 0 || (friendly(me, L.nat)) || (L.phase == 2 && atWar(me, L.nat));
    if (!seen) continue;
    static std::map<int, vector<V2>> ways;
    auto& w = ways[L.id];
    if (w.empty()) {
      vector<int> p;
      w.push_back(W.node[L.port]);
      if (seaRoute(-1, L.port, L.town, p))
        for (int q : p) w.push_back(W.node[q]);
    }
    vector<ImVec2> v;
    for (size_t i = 0; i + 1 < w.size(); i++)  // rounded corners
      for (int k = 0; k < 6; k++) {
        V2 a = i ? (w[i - 1] + w[i]) * .5f : w[i], b = w[i], c = (w[i] + w[i + 1]) * .5f;
        float t = k / 6.f;
        v.push_back(iv(view::project(a * ((1 - t) * (1 - t)) + b * (2 * t * (1 - t)) + c * (t * t))));
      }
    v.push_back(iv(view::project(w.back())));
    ImU32 c = L.nat == me                   ? IM_COL32(120, 215, 255, 220)
              : me >= 0 && atWar(me, L.nat) ? IM_COL32(255, 110, 95, 220)
                                            : IM_COL32(200, 210, 230, 190);
    arrow(v, c, (L.phase == 2 ? 4.5f : 3) * S);
    if (cam.z > 2) {
      string t = L.phase == 0 ? "gathering"
                 : L.phase == 1
                     ? (L.done < 1 ? "loading " + std::to_string(int(L.done * 100)) + "%" : string("waiting for escort"))
                     : "landing";
      V2 p = view::project(L.phase == 2 ? w.back() : w[0]);
      t = std::to_string(L.units.size()) + " brigades, " + t;
      ImVec2 z = fHead->CalcTextSizeA(14 * S, 1e9f, 0, t.c_str()), q = {p.x - z.x / 2, p.y + 16 * S};
      dl->AddRectFilled({q.x - 5 * S, q.y - 1}, {q.x + z.x + 5 * S, q.y + z.y + 1}, IM_COL32(8, 10, 13, 200));
      dl->AddText(fHead, 14 * S, q, c, t.c_str());
    }
  }
  fleetChips.clear();
  float w = (cam.z < 3 ? 22 : cam.z < 8 ? 27 : 33) * S;
  for (auto& f : G.fleets) {
    auto& q = smooth[f.id];
    if (!q.x || len(q - f.p) > 14 || paused)
      q = f.p;
    else
      q = q + (f.p - q) * std::min(1.f, dt * 5);
    if (!vis(q, 4)) continue;
    if (!showAll && me >= 0 && f.nat != me && !atWar(me, f.nat) && !friendly(me, f.nat) && cam.z < 4) continue;
    if (cam.z < 1.3f && me >= 0 && f.nat != me && !atWar(me, f.nat)) continue;
    bool sl = selFleet.count(f.id) > 0;
    if (style.mode > 3 && cam.z < 9 && !sl) continue;
    if (sl && f.moving) {
      vector<ImVec2> v{iv(view::project(q))};
      for (int s : f.path) v.push_back(iv(view::project(W.node[s])));
      v.push_back(iv(view::project(f.goal)));
      arrow(v, IM_COL32(255, 214, 100, 255), 2.4f * S);
    }
    V2 s = view::project(q);
    FleetChip* c = nullptr;
    for (auto& x : fleetChips)
      if (x.nat == f.nat && std::fabs(x.s.x - s.x) < w * .9f && std::fabs(x.s.y - s.y) < w * .8f) c = &x;
    if (!c) {
      fleetChips.push_back({});
      c = &fleetChips.back();
      c->nat = f.nat;
      c->s = s;
      c->w = q;
      c->size = w;
    }
    c->ids.push_back(f.id);
    c->org += f.org * f.ships;
    c->ships += f.ships;
    c->sel |= sl;
    c->fight |= f.fight;
  }
  std::stable_sort(fleetChips.begin(), fleetChips.end(),
                   [&](const FleetChip& a, const FleetChip& b) { return (a.nat == me) < (b.nat == me); });
  fleetHover = -1;
  ImVec2 mp = ImGui::GetIO().MousePos;
  for (size_t i = 0; i < fleetChips.size(); i++) {
    auto& c = fleetChips[i];
    for (size_t j = 0; j < i; j++)
      if (std::fabs(fleetChips[j].s.x - c.s.x) < w * .98f && std::fabs(fleetChips[j].s.y - c.s.y) < w * .8f)
        c.s.y = fleetChips[j].s.y + w * .9f;
    if (!ImGui::GetIO().WantCaptureMouse && std::fabs(mp.x - c.s.x) < w * .55f && std::fabs(mp.y - c.s.y) < w * .42f)
      fleetHover = (int)i;
  }
  if (fleetHover >= 0) chipHover = -1;
  for (size_t i = 0; i < fleetChips.size(); i++) {
    auto& c = fleetChips[i];
    float d = me < 0 || c.nat == me || friendly(me, c.nat) || atWar(me, c.nat) ? 1 : .72f, h = w * .66f;
    if (c.fight) {
      float t = std::fmod((float)ImGui::GetTime() * .9f, 1.f);
      dl->AddCircle(iv(c.s), w * (.7f + t * .8f), IM_COL32(255, 180, 90, int(200 * (1 - t))), 32, 2 * S);
    }
    chip(c.s, w, c.nat, 99, nullptr, c.sel, (int)i == fleetHover, d);
    if (cam.z > 1.8f) {
      float x = c.s.x - w / 2, y = c.s.y + h / 2 + 2;
      dl->AddRectFilled({x, y}, {x + w, y + 4 * S}, IM_COL32(8, 10, 13, 210));
      dl->AddRectFilled({x + 1, y + 1}, {x + 1 + (w - 2) * c.org / std::max(.1f, c.ships), y + 3 * S},
                        IM_COL32(112, 200, 120, 255));
    }
    char b[12];
    snprintf(b, 12, "%d", std::max(1, (int)std::lround(c.ships)));
    ImVec2 z = fHead->CalcTextSizeA(13 * S, 1e9f, 0, b), q = {c.s.x - w / 2 - z.x / 2 - 1, c.s.y - h / 2 - 5 * S};
    dl->AddRectFilled({q.x - 3, q.y + 1}, {q.x + z.x + 3, q.y + z.y}, IM_COL32(8, 10, 13, 230));
    dl->AddText(fHead, 13 * S, q, IM_COL32(255, 255, 255, 255), b);
  }
  if (fleetHover >= 0 && !boxing) {
    auto& c = fleetChips[fleetHover];
    auto* f = fleetById(c.ids[0]);
    if (f && ImGui::BeginTooltip()) {
      drawFlag(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), 24 * S, c.nat);
      ImGui::Dummy({26 * S, 16 * S});
      ImGui::SameLine();
      ImGui::Text("%s, %s", G.nat[c.nat].name.c_str(),
                  c.ids.size() > 1 ? (std::to_string(c.ids.size()) + " fleets").c_str() : f->name.c_str());
      ImGui::TextDisabled("%.0f warships   readiness %.0f%%", c.ships, c.org / std::max(.1f, c.ships) * 100);
      if (c.fight) ImGui::TextColored(cBad, "In battle");
      ImGui::EndTooltip();
    }
  }
}
void drawMap(float dt) {
  dl = ImGui::GetBackgroundDrawList();
  B = view::bounds();
  if (smooth.size() > 20000) smooth.clear();
  if (style.mode == 0 && airShow >= 0)
    for (auto& s : G.squads)
      if (s.id == airShow && s.base >= 0) {
        V2 b = W.node[s.base];
        float R = sqRange(s.kind) / W.kmPer(b.y);
        vector<ImVec2> v;
        for (int i = 0; i < 72; i++)
          v.push_back(iv(view::project({b.x + std::cos(i * .0873f) * R, b.y + std::sin(i * .0873f) * R})));
        dl->AddPolyline(v.data(), 72, IM_COL32(120, 190, 255, 170), ImDrawFlags_Closed, 1.6f);
        if (s.mission == M_STRIKE && s.target >= 0)
          dl->AddLine(iv(view::project(b)), iv(view::project(W.node[s.target])), IM_COL32(255, 170, 90, 200), 1.6f);
      }
  if (overlay)
    for (int t = 0; t < W.NT; t++) {
      auto& w = W.town[t];
      if (!vis(w.p, 2)) continue;
      auto& s = G.ts[t];
      float v = overlay == 1   ? w.oil * 60
                : overlay == 2 ? w.steel * 60
                : overlay == 3 ? w.money * 12
                : overlay == 4 ? s.unrest * 1.3f
                               : w.pop * .35f;
      if (v < .06f) continue;
      static const ImU32 k[] = {0,
                                IM_COL32(20, 20, 24, 200),
                                IM_COL32(150, 165, 185, 180),
                                IM_COL32(240, 200, 80, 170),
                                IM_COL32(230, 70, 50, 170),
                                IM_COL32(120, 190, 250, 160)};
      V2 p = view::project(w.p);
      float r = std::sqrt(std::min(v, 12.f)) * std::min(16.f, 3 + cam.z * 1.1f) * S;
      dl->AddCircleFilled(iv(p), r, k[overlay], 24);
      dl->AddCircle(iv(p), r, IM_COL32(255, 255, 255, 90), 24);
    }
  if (menu) {
    battleHover = chipHover = fleetHover = -1;
    if (cam.z > 5) townLabels();
    return;
  }
  if (style.news) newsEdges({0, 0}, ImGui::GetIO().DisplaySize);
  if (crimeMap) drugLines();
  nationLabels(dt);
  townLabels();
  if (newsMap) newsTarget();
  traffic(dt);
  for (auto& u : G.units)
    if (!u.dead && u.path.size() && (sel.count(u.id) || (showOrders && u.nat == G.player)) && (vis(u.p, 20)))
      pathLine(u,
               sel.count(u.id)    ? IM_COL32(255, 214, 100, 255)
               : u.mode == ATTACK ? IM_COL32(255, 150, 110, 150)
                                  : IM_COL32(140, 200, 255, 130),
               sel.count(u.id) ? 2.6f * S : 1.6f * S);
  chipHover = fleetHover = -1;
  fleetChips.clear();
  if (showUnits) army(dt);
  if (showUnits) navyMap(dt);
  battles();
  fx::draw(dl, dt, B);
}
}  // namespace ui
