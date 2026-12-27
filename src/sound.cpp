// Every sound in the game is worked out here from noise and simple waves, including the music. There are no recordings.
#include "fx.h"
#include <atomic>
#include <mutex>
#include <thread>
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
namespace snd {
float music = .55f, effects = .8f;
bool mute = false;
static const int SR = 44100;
static const float PI2 = 6.2831853f;
using Buf = vector<float>;
static Buf clip[SNDN];
static uint32_t sd = 12345;
static float ns() {
  sd ^= sd << 13, sd ^= sd >> 17, sd ^= sd << 5;
  return (sd & 0xffff) / 32768.f - 1;
}
struct LP {
  float y = 0;
  float operator()(float x, float hz) {
    y += (1 - std::exp(-PI2 * hz / SR)) * (x - y);
    return y;
  }
};
struct BP {  // resonant band
  float l = 0, b = 0;
  float operator()(float x, float hz, float q) {
    float f = 2 * std::sin(3.14159f * std::min(hz, 9000.f) / SR);
    for (int i = 0; i < 2; i++) {
      l += f * .5f * b;
      float h = x - l - b / q;
      b += f * .5f * h;
    }
    return b;
  }
};
static float sat(float x) { return std::tanh(x); }
static void room(Buf& b, float mix, float tail) {  // a big outdoor echo
  size_t n = b.size();
  b.resize(n + size_t(tail * SR), 0);
  static const int d[4] = {1931, 2741, 3727, 5039};
  Buf w(b.size(), 0);
  for (int k = 0; k < 4; k++) {
    Buf c(d[k], 0);
    LP f;
    for (size_t i = 0; i < b.size(); i++) {
      float o = c[i % d[k]];
      c[i % d[k]] = b[i] + f(o, 2600) * .78f;
      w[i] += o * .25f;
    }
  }
  for (size_t i = 0; i < b.size(); i++) b[i] += w[i] * mix;
}
static void norm(Buf& b, float peak) {
  float m = 1e-6f;
  for (float v : b) m = std::max(m, std::fabs(v));
  for (float& v : b) v *= peak / m;
  for (size_t i = 0; i < 600 && i < b.size(); i++) b[b.size() - 1 - i] *= i / 600.f;
}
static Buf blast(float sec, float f0, float f1, float bright, float body) {
  Buf b(size_t(sec * SR));
  LP a, c, r;
  float ph = 0;
  for (size_t i = 0; i < b.size(); i++) {
    float t = float(i) / SR, n = ns(), f = f1 + (f0 - f1) * std::exp(-t * 14);
    ph += PI2 * f / SR;
    float crack = a(n, 200 + bright * std::exp(-t * 16)) * std::exp(-t * 5.5f) * 2.2f;
    float rum = c(r(n, 170), 110) * 9 * std::exp(-t * 3.2f / sec * 1.4f) * (.75f + .25f * std::sin(t * 23 + std::sin(t * 9) * 2));
    b[i] = sat(1.7f * (crack + std::sin(ph) * body * std::exp(-t * 5) + rum * .8f)) * std::min(1.f, t * 900);
  }
  return b;
}
static void makeClips() {
  clip[ARTY] = blast(.9f, 85, 36, 900, .9f);
  room(clip[ARTY], .5f, .7f);
  clip[BOOM] = blast(1.6f, 130, 34, 5200, 1.1f);
  room(clip[BOOM], .5f, 1.1f);
  clip[BIGBOOM] = blast(3.0f, 120, 27, 7000, 1.5f);
  room(clip[BIGBOOM], .7f, 1.8f);
  clip[NUKEBOOM] = blast(7.5f, 90, 18, 5200, 1.9f);
  {
    Buf& b = clip[NUKEBOOM];  // a long roll of thunder after the crack
    LP l, m;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR;
      b[i] = sat(b[i] + m(l(ns(), 130), 80) * 16 * std::min(1.f, t * 1.3f) * std::exp(-t * .45f) * (.7f + .3f * std::sin(t * 5)));
    }
    room(b, .8f, 2.6f);
    Buf& s = clip[SIREN];
    s.resize(SR * 6);
    float ph = 0;
    for (size_t i = 0; i < s.size(); i++) {
      float t = float(i) / SR, f = 300 + 260 * (.5f - .5f * std::cos(t * PI2 / 3));
      ph += f / SR;
      float w = 2 * (ph - std::floor(ph)) - 1;
      s[i] = (std::sin(ph * PI2) * .7f + w * .2f) * std::min(1.f, t * 2) * std::min(1.f, (6 - t) * 1.2f);
    }
    room(s, .6f, 1.6f);
  }
  {
    Buf& b = clip[LAUNCH];
    b.resize(SR * 2.6);
    LP l, h;
    BP p;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, n = ns(), e = std::min(1.f, t * 9) * std::exp(-std::max(0.f, t - .25f) * 1.9f);
      b[i] = sat((p(n, 380 + 1300 * std::min(1.f, t * .9f), 1.6f) * .9f + l(n, 260) * 3.2f) * e * 1.5f +
                 (t < .08f ? h(n, 4000) * (1 - t / .08f) : 0));
    }
    room(b, .4f, .8f);
  }
  {
    Buf& b = clip[ROCKETS];
    b.resize(SR * .8);
    BP p;
    LP l;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, n = ns();
      b[i] = sat((p(n, 700 + 2600 * t, 2.2f) + l(n, 500)) * std::min(1.f, t * 40) * std::exp(-t * 5.5f) * 2);
    }
    room(b, .35f, .5f);
  }
  {
    Buf& b = clip[JETPASS];
    b.resize(SR * 3.2);
    BP p, q;
    LP l;
    float ph = 0;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, d = (t - 1.25f) / .55f, e = t < 1.25f ? std::exp(-d * d * .8f) : std::exp(-(t - 1.25f) * 1.5f),
            k = 1 / (1 + std::exp((t - 1.25f) * 5)), n = ns();
      ph += (210 + 190 * k) / SR;
      float saw = 2 * (ph - std::floor(ph)) - 1;
      b[i] = sat((p(n, 450 + 1500 * k, 1.3f) * 1.1f + q(n, 160, 1.2f) * 1.6f + l(saw, 900) * .16f) * e * 1.5f);
    }
    room(b, .4f, .8f);
  }
  {
    Buf& b = clip[FLAK];
    b.resize(SR * .35);
    LP l;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR;
      b[i] = sat(l(ns(), 500 + 4200 * std::exp(-t * 50)) * std::exp(-t * 15) * 4);
    }
    room(b, .6f, .7f);
  }
  {
    Buf& b = clip[SPLASH];
    b.resize(SR * 1.3);
    LP l, h;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, n = ns(), x = l(n, 2600);
      b[i] = (x - h(x, 380)) * std::min(1.f, t * 18) * std::exp(-t * 3.6f) + std::sin(PI2 * 55 * t) * std::exp(-t * 14) * .8f;
    }
    room(b, .3f, .5f);
  }
  auto tone = [](Buf& b, float at, float hz, float len_, float g, float harm) {
    size_t s = size_t(at * SR), n = size_t(len_ * SR);
    if (b.size() < s + n) b.resize(s + n, 0);
    for (size_t i = 0; i < n; i++) {
      float t = float(i) / SR, e = std::min(1.f, t * 300) * std::exp(-t * 5 / len_);
      b[s + i] += g * e *
                  (std::sin(PI2 * hz * t) + harm * std::sin(PI2 * hz * 2 * t) * std::exp(-t * 9) +
                   harm * .5f * std::sin(PI2 * hz * 3.01f * t) * std::exp(-t * 14));
    }
  };
  tone(clip[CLICK], 0, 1150, .035f, .5f, .3f);
  tone(clip[MSG], 0, 587.3f, .35f, .5f, .3f);
  tone(clip[MSG], .11f, 880, .6f, .5f, .3f);
  room(clip[MSG], .3f, .4f);
  tone(clip[ALERT], 0, 440, .3f, .5f, .8f);
  tone(clip[ALERT], .17f, 440, .3f, .5f, .8f);
  tone(clip[ALERT], .34f, 349.2f, .8f, .6f, .8f);
  room(clip[ALERT], .35f, .5f);
  {
    Buf& b = clip[PAPER];  // a rustle, then it lands on the desk
    b.resize(SR * .75);
    BP p;
    LP l;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, n = ns(), g = 0;
      for (float a : {.02f, .10f, .17f, .27f, .33f}) g += t > a ? std::exp(-(t - a) * 34) : 0;
      b[i] = p(n, 3400, 1) * g * .4f + (t > .42f ? l(n, 240) * 4 * std::exp(-(t - .42f) * 26) : 0);
    }
  }
  {
    Buf& b = clip[RADIO];  // somebody shouting through a bad line
    b.resize(SR * 1.9);
    BP f1, f2, f3;
    LP l;
    float ph = 0, syl = 0, a1 = 600, a2 = 1400, pit = 130, tgt1 = 600, tgt2 = 1400, on = 0;
    for (size_t i = 0; i < b.size(); i++) {
      float t = float(i) / SR, n = ns();
      if (t > syl) {
        syl = t + .09f + .10f * (ns() * .5f + .5f);
        tgt1 = 380 + 300 * (ns() + 1), tgt2 = 1100 + 500 * (ns() + 1);
        pit = 112 + 26 * (ns() + 1);
        on = t < .12f || t > 1.65f ? 0 : ns() > -.62f ? 1 : 0;
      }
      a1 += (tgt1 - a1) * .0016f, a2 += (tgt2 - a2) * .0016f;
      ph += pit / SR;
      float saw = 2 * (ph - std::floor(ph)) - 1, v = l(on, 26) * (saw * .8f + n * .25f);
      float x = f1(v, a1, 7) + f2(v, a2, 8) * .7f;
      float hiss = n * (t < .06f || t > 1.72f ? .5f : .055f);
      b[i] = sat(f3(sat(x * 2.5f) + hiss, 1500, .9f) * 1.6f) * (t < 1.84f ? 1 : 0);
    }
  }
  {
    Buf& b = clip[HORN];  // low brass
    b.resize(SR * 3.4);
    for (float hz : {73.42f, 110.f, 146.83f, 174.61f, 73.9f, 146.2f}) {
      LP l1, l2;
      float ph = ns();
      for (size_t i = 0; i < b.size(); i++) {
        float t = float(i) / SR, e = std::min(1.f, t * 5) * (t < 1.7f ? 1 : std::exp(-(t - 1.7f) * 2.6f));
        ph += hz * (1 + .0025f * std::sin(t * 29) * std::min(1.f, t)) / SR;
        float saw = 2 * (ph - std::floor(ph)) - 1;
        b[i] += l2(l1(saw, 200 + 1100 * e * e), 300 + 1300 * e) * e * .2f;
      }
    }
    room(b, .5f, 1.2f);
  }
  static const float pk[SNDN] = {.75f, .9f, .97f, .75f, .6f, .7f, .7f, .55f, .16f, .45f, .5f, .4f, .34f, .72f};
  for (int i = 0; i < SNDN; i++) norm(clip[i], pk[i]);
}

/* ---------- music: three layers of one long loop, mixed by how bad things are ---------- */
static const int BEATS = 64;
static const float BPM = 76;
static const int MN = int(BEATS * 60 / BPM * SR);
static vector<int16_t> layer[3];
static std::atomic<bool> ready{false};
static float hz(int midi) { return 440 * std::pow(2.f, (midi - 69) / 12.f); }
static void compose() {
  static const int ch[8][4] = {{50, 57, 62, 65}, {46, 58, 62, 65}, {53, 57, 60, 65}, {48, 55, 64, 67},
                               {50, 57, 62, 65}, {43, 58, 62, 67}, {46, 58, 62, 65}, {45, 57, 61, 64}};
  float beat = 60 / BPM * SR;
  auto fin = [&](Buf& L, Buf& R, int k, float peak) {
    static const int d[2][5] = {{2203, 3121, 4357, 5501, 7433}, {2377, 3359, 4129, 5881, 7103}};
    for (int c = 0; c < 2; c++) {
      Buf& b = c ? R : L;
      Buf wet(MN, 0);
      for (int j = 0; j < 5; j++) {
        Buf q(d[c][j], 0);
        LP f;
        for (int pass = 0; pass < 2; pass++)  // twice round, so the tail of the end runs into the start
          for (int i = 0; i < MN; i++) {
            float& s = q[(size_t(pass) * MN + i) % q.size()];
            float o = s;
            s = b[i] + f(o, 2300) * .84f;
            if (pass) wet[i] += o * .2f;
          }
      }
      for (int i = 0; i < MN; i++) b[i] += wet[i] * .55f;
    }
    float m = 1e-6f;
    for (int i = 0; i < MN; i++) m = std::max(m, std::max(std::fabs(L[i]), std::fabs(R[i])));
    vector<int16_t> o(size_t(MN) * 2);
    for (int i = 0; i < MN; i++) o[i * 2] = int16_t(L[i] / m * peak * 32000), o[i * 2 + 1] = int16_t(R[i] / m * peak * 32000);
    layer[k] = std::move(o);
  };
  {  // calm: slow strings and a few lonely notes
    Buf L(MN, 0), R(MN, 0);
    for (int c = 0; c < 8; c++)
      for (int v = 0; v < 4; v++)
        for (int u = 0; u < 3; u++) {
          float f = hz(ch[c][v]) * (1 + (u - 1) * .0028f), ph = (ns() + 1) * .5f, pan = .5f + (u - 1) * .3f;
          LP a, b;
          int s = int(c * 8 * beat), n = int(8 * beat * 1.22f);
          for (int i = 0; i < n; i++) {
            float t = float(i) / n, e = std::sin(std::min(1.f, t * 1.15f) * 3.14159f);
            ph += f / SR;
            float saw = 2 * (ph - std::floor(ph)) - 1, x = b(a(saw, 260 + 520 * e), 900) * e * .10f;
            int k = (s + i) % MN;
            L[k] += x * (1 - pan), R[k] += x * pan;
          }
        }
    static const int note[][2] = {{4, 74},  {7, 77},  {10, 74}, {14, 70}, {19, 72}, {22, 69}, {26, 72}, {29, 67},
                                  {36, 74}, {38, 77}, {41, 82}, {44, 79}, {50, 77}, {54, 74}, {58, 73}, {61, 76}};
    for (auto& q : note)
      for (int e = 0; e < 3; e++) {
        float f = hz(q[1]), g = .16f * std::pow(.42f, e);
        int s = int((q[0] + e * .75f) * beat), n = int(3.2f * SR);
        for (int i = 0; i < n; i++) {
          float t = float(i) / SR, x = g * std::min(1.f, t * 200) * std::exp(-t * 1.9f) *
                                       (std::sin(PI2 * f * t) + .35f * std::sin(PI2 * f * 2 * t) * std::exp(-t * 4) +
                                        .12f * std::sin(PI2 * f * 4.02f * t) * std::exp(-t * 9));
          int k = (s + i) % MN;
          L[k] += x * (e == 1 ? .3f : .6f), R[k] += x * (e == 1 ? .7f : .45f);
        }
      }
    fin(L, R, 0, .62f);
  }
  {  // tension: low strings that won't sit still
    Buf L(MN, 0), R(MN, 0);
    static const int pat[8] = {0, 0, 12, 0, 7, 0, 12, 10};
    for (int i8 = 0; i8 < BEATS * 2; i8++) {
      int c = i8 / 16, root = ch[c][0] - 12;
      if (i8 % 8 == 7 && c % 2) continue;
      float f = hz(root + pat[i8 % 8] + (i8 % 8 == 7 && c == 7 ? 1 : 0)), g = i8 % 4 == 0 ? .34f : .22f;
      for (int u = 0; u < 2; u++) {
        LP a;
        BP bow;
        float ph = (ns() + 1) * .5f;
        int s = int(i8 * beat / 2), n = int(beat * .62f);
        for (int i = 0; i < n; i++) {
          float t = float(i) / SR, e = std::min(1.f, t * 110) * std::exp(-t * 7.5f);
          ph += f * (1 + u * .004f) / SR;
          float saw = 2 * (ph - std::floor(ph)) - 1, x = (a(saw, 240 + 1500 * e) + bow(ns(), 1900, 2) * .05f) * e * g;
          int k = (s + i) % MN;
          (u ? L : R)[k] += x, (u ? R : L)[k] += x * .45f;
        }
      }
    }
    for (int c = 0; c < 8; c++) {  // one high held note
      float f = hz(ch[c][3] + 12), ph = 0;
      LP a;
      int s = int(c * 8 * beat), n = int(8 * beat);
      for (int i = 0; i < n; i++) {
        float t = float(i) / n, e = std::sin(t * 3.14159f);
        ph += f * (1 + .004f * std::sin(i * PI2 * 5.1f / SR)) / SR;
        float x = a(2 * (ph - std::floor(ph)) - 1, 1500) * e * .035f;
        L[(s + i) % MN] += x * .4f, R[(s + i) % MN] += x * .7f;
      }
    }
    fin(L, R, 1, .60f);
  }
  {  // war: big drums and brass
    Buf L(MN, 0), R(MN, 0);
    auto drum = [&](float at, float g, float f0, float pan) {
      LP a;
      float ph = 0;
      int s = int(at * beat), n = int(.95f * SR);
      for (int i = 0; i < n; i++) {
        float t = float(i) / SR;
        ph += (f0 * .52f + f0 * .75f * std::exp(-t * 24)) / SR;
        float x = g * sat(1.6f * (std::sin(PI2 * ph) * std::exp(-t * 5.2f) + a(ns(), 900) * std::exp(-t * 34) * 1.1f));
        int k = (s + i) % MN;
        L[k] += x * (1 - pan), R[k] += x * pan;
      }
    };
    static const float hits[][3] = {{0, 1, 0},        {.75f, .5f, 1}, {1.5f, .7f, 0},  {2, .85f, 0},
                                    {2.75f, .45f, 1}, {3, .6f, 2},    {3.5f, .55f, 2}, {3.75f, .4f, 1}};
    for (int b = 0; b < BEATS / 4; b++)
      for (auto& h : hits)
        if (!(b % 4 == 3 && h[0] > 2.8f))
          drum(b * 4 + h[0], h[1], h[2] == 0 ? 78.f : h[2] == 1 ? 118.f : 152.f, h[2] == 0 ? .5f : h[2] == 1 ? .3f : .7f);
    for (int b = 3; b < BEATS / 4; b += 4)
      for (int i = 0; i < 5; i++) drum(b * 4 + 2.75f + i * .25f, .4f + i * .12f, 100 + i * 14.f, .25f + i * .12f);
    for (int c = 0; c < 8; c++)
      for (int v = 0; v < 3; v++) {
        float f = hz(ch[c][v] - (v ? 0 : 12)), ph = (ns() + 1) * .5f;
        LP a, b;
        int s = int((c * 8 + (c % 2 ? 0 : 0)) * beat), n = int((c % 2 ? 7 : 5) * beat);
        for (int i = 0; i < n; i++) {
          float t = float(i) / n, e = std::pow(std::sin(std::min(1.f, t * 1.05f) * 3.14159f), 1.4f) * (t < .06f ? 1.4f : 1);
          ph += f / SR;
          float x = b(a(2 * (ph - std::floor(ph)) - 1, 180 + 1700 * e * e), 2200) * e * .23f;
          int k = (s + i) % MN;
          L[k] += x * (v == 1 ? .7f : .5f), R[k] += x * (v == 2 ? .7f : .5f);
        }
      }
    fin(L, R, 2, .82f);
  }
}

/* ---------- the mixer ---------- */
struct Voice {
  const Buf* b = nullptr;
  double at = 0;
  float l = 0, r = 0, rate = 1;
};
static Voice voice[36];
static std::mutex mu;
static std::atomic<float> want[3], vol{0}, duck{0};
static ma_device dev;
static bool opened = false;
static void mix(ma_device*, void* out, const void*, ma_uint32 n) {
  float* o = (float*)out;
  static float cur[3] = {}, mv = 0;
  static int pos = 0;
  std::lock_guard<std::mutex> g(mu);
  bool m = ready;
  for (ma_uint32 i = 0; i < n; i++) {
    float L = 0, R = 0;
    mv += (vol - mv) * .0002f;
    if (m) {
      for (int k = 0; k < 3; k++) {
        cur[k] += (want[k] - cur[k]) * .000012f;
        L += layer[k][pos * 2] / 32768.f * cur[k], R += layer[k][pos * 2 + 1] / 32768.f * cur[k];
      }
      if (++pos >= MN) pos = 0;
    }
    L *= mv, R *= mv;
    for (auto& v : voice)
      if (v.b) {
        size_t k = (size_t)v.at;
        if (k + 1 >= v.b->size()) {
          v.b = nullptr;
          continue;
        }
        float f = float(v.at - k), s = (*v.b)[k] * (1 - f) + (*v.b)[k + 1] * f;
        L += s * v.l, R += s * v.r;
        v.at += v.rate;
      }
    o[i * 2] = std::tanh(L), o[i * 2 + 1] = std::tanh(R);
  }
}
bool init() {
  ma_device_config c = ma_device_config_init(ma_device_type_playback);
  c.playback.format = ma_format_f32;
  c.playback.channels = 2;
  c.sampleRate = SR;
  c.dataCallback = mix;
  if (ma_device_init(nullptr, &c, &dev) != MA_SUCCESS) return false;
  opened = true;
  std::thread([] {
    makeClips();
    if (ma_device_start(&dev) != MA_SUCCESS) return;
    compose();
    ready = true;
  }).detach();
  return true;
}
static void start(Id s, float l, float r, float rate) {
  if (!opened || clip[s].empty()) return;
  std::lock_guard<std::mutex> g(mu);
  Voice* b = nullptr;
  float q = 1e9f;
  for (auto& v : voice) {
    if (!v.b) {
      b = &v;
      break;
    }
    float left = float(v.b->size() - v.at) * (v.l + v.r + .01f);
    if (left < q) q = left, b = &v;
  }
  *b = {&clip[s], 0, l, r, rate};
}
void play(Id s, V2 at, float gain) {
  if (!opened || mute || effects <= .001f || ui::replaying) return;
  static double last[SNDN] = {};
  double now = ImGui::GetTime();
  static const float gap[SNDN] = {.09f, .07f, .15f, .09f, .06f, .35f, .06f, .09f, .02f, .3f, .3f, .3f, 1, 2};
  if (now - last[s] < gap[s]) return;
  auto d = ImGui::GetIO().DisplaySize;
  V2 p = view::project(at);
  float x = (p.x - d.x / 2) / (d.x / 2), y = (p.y - d.y / 2) / (d.y / 2), away = std::sqrt(x * x + y * y);
  float g = gain * effects * clampv(std::pow(ui::cam.z / 15.f, .8f), .03f, 1.1f) /
            (1 + std::max(0.f, away - .5f) * std::max(0.f, away - .5f) * 6);
  if (g < .015f) return;
  last[s] = now;
  float pan = clampv(x * .45f, -.6f, .6f);
  start(s, g * (1 - std::max(0.f, pan)), g * (1 + std::min(0.f, pan)), .88f + .24f * (ns() * .5f + .5f));
}
void ui(Id s, float gain) {
  if (opened && !mute && !::ui::replaying) start(s, gain * effects, gain * effects, 1);
}
void frame(float dt, float war, bool menu) {
  (void)dt;
  want[0] = menu ? 1.f : 1 - .45f * war;
  want[1] = menu ? .25f : clampv(war * 1.8f, 0.f, .85f);
  want[2] = menu ? 0 : clampv((war - .38f) * 1.9f, 0.f, 1.f);
  vol = mute ? 0 : music * music * 1.1f;
}
static void wav(const string& f, const vector<int16_t>& d, int ch) {
  FILE* o = fopen(f.c_str(), "wb");
  if (!o) return;
  uint32_t n = uint32_t(d.size() * 2), h[11] = {0x46464952,
                                                36 + n,
                                                0x45564157,
                                                0x20746d66,
                                                16,
                                                uint32_t(ch) << 16 | 1,
                                                uint32_t(SR),
                                                uint32_t(SR * ch * 2),
                                                uint32_t(16) << 16 | uint32_t(ch * 2),
                                                0x61746164,
                                                n};
  fwrite(h, 4, 11, o);
  fwrite(d.data(), 2, d.size(), o);
  fclose(o);
}
void render(const char* dir) {
  makeClips();
  compose();
  for (int i = 0; i < SNDN; i++) {
    vector<int16_t> d;
    for (float v : clip[i]) d.push_back(int16_t(clampv(v, -1.f, 1.f) * 32000));
    wav(string(dir) + "/s" + std::to_string(i) + ".wav", d, 1);
  }
  for (int k = 0; k < 3; k++) wav(string(dir) + "/music" + std::to_string(k) + ".wav", layer[k], 2);
}
}  // namespace snd
