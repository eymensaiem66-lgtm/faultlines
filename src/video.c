/* Turns finished pictures into an .mp4 (H.264) with no outside programs. */
#include "video.h"
#include <stdlib.h>
#include <string.h>
#define MINIH264_IMPLEMENTATION
#define H264E_MAX_THREADS 0
#include "minih264e.h"
#include "minimp4.h"
static FILE* out;
static H264E_persist_t* enc;
static H264E_scratch_t* scratch;
static MP4E_mux_t* mux;
static mp4_h26x_writer_t wr;
static uint8_t* yuv;
static void *encRaw, *scratchRaw;
static int W_, H_, PW, PH, fps_, kbps_;
static int put(int64_t off, const void* b, size_t n, void* t) {
  FILE* f = (FILE*)t;
  fseek(f, (long)off, SEEK_SET);
  return fwrite(b, 1, n, f) != n;
}
int videoOpen(const char* file, int w, int h, int fps, int kbps) {
  H264E_create_param_t c;
  int sp = 0, ss = 0;
  W_ = w, H_ = h, fps_ = fps, kbps_ = kbps;
  PW = (w + 15) & ~15, PH = (h + 15) & ~15;
  memset(&c, 0, sizeof c);
  c.enableNEON = 1;
  c.num_layers = 1;
  c.gop = fps * 2;
  c.width = w;
  c.height = h;
  c.vbv_size_bytes = kbps * 1000 / 8 * 2;
  c.const_input_flag = 1; /* 1080 is no multiple of 16, and this is what lets it crop */
  if (H264E_sizeof(&c, &sp, &ss)) return 0;
  encRaw = calloc(1, sp + 64);
  scratchRaw = calloc(1, ss + 64);
  if (!encRaw || !scratchRaw) return 0;
  enc = (H264E_persist_t*)(((uintptr_t)encRaw + 63) & ~(uintptr_t)63); /* the encoder uses SSE on these */
  scratch = (H264E_scratch_t*)(((uintptr_t)scratchRaw + 63) & ~(uintptr_t)63);
  yuv = (uint8_t*)malloc(PW * PH * 3 / 2);
  out = fopen(file, "wb");
  if (!enc || !scratch || !yuv || !out || H264E_init(enc, &c)) return 0;
  mux = MP4E_open(0, 0, out, put);
  return mux && MP4E_STATUS_OK == mp4_h26x_write_init(&wr, mux, w, h, 0);
}
int videoFrame(const uint8_t* rgb) { /* rows from the bottom up, as OpenGL gives them */
  int x, y;
  H264E_io_yuv_t f;
  H264E_run_param_t r;
  uint8_t* data;
  int n = 0;
  uint8_t *Y = yuv, *U = yuv + PW * PH, *V = U + PW * PH / 4;
  for (y = 0; y < PH; y++) {
    const uint8_t* s = rgb + (size_t)(H_ - 1 - (y < H_ ? y : H_ - 1)) * W_ * 3;
    for (x = 0; x < PW; x++) {
      const uint8_t* p = s + (x < W_ ? x : W_ - 1) * 3;
      Y[y * PW + x] = (uint8_t)((66 * p[0] + 129 * p[1] + 25 * p[2] + 4224) >> 8);
    }
  }
  for (y = 0; y < PH / 2; y++) {
    int a = 2 * y < H_ ? 2 * y : H_ - 1, b = 2 * y + 1 < H_ ? 2 * y + 1 : H_ - 1;
    const uint8_t *s = rgb + (size_t)(H_ - 1 - a) * W_ * 3, *t = rgb + (size_t)(H_ - 1 - b) * W_ * 3;
    for (x = 0; x < PW / 2; x++) {
      int i = (2 * x < W_ ? 2 * x : W_ - 1) * 3, j = (2 * x + 1 < W_ ? 2 * x + 1 : W_ - 1) * 3;
      int R = s[i] + s[j] + t[i] + t[j], G = s[i + 1] + s[j + 1] + t[i + 1] + t[j + 1], B = s[i + 2] + s[j + 2] + t[i + 2] + t[j + 2];
      U[y * PW / 2 + x] = (uint8_t)((-38 * R - 74 * G + 112 * B + 4 * 128 * 256 + 512) >> 10);
      V[y * PW / 2 + x] = (uint8_t)((112 * R - 94 * G - 18 * B + 4 * 128 * 256 + 512) >> 10);
    }
  }
  f.yuv[0] = Y, f.yuv[1] = U, f.yuv[2] = V;
  f.stride[0] = PW, f.stride[1] = f.stride[2] = PW / 2;
  memset(&r, 0, sizeof r);
  r.frame_type = H264E_FRAME_TYPE_DEFAULT;
  r.encode_speed = H264E_SPEED_BALANCED;
  r.desired_frame_bytes = kbps_ * 1000 / 8 / fps_;
  r.qp_min = 16;
  r.qp_max = 40;
  if (H264E_encode(enc, scratch, &r, &f, &data, &n)) return 0;
  return MP4E_STATUS_OK == mp4_h26x_write_nal(&wr, data, n, 90000 / fps_);
}
void videoClose(void) {
  if (mux) MP4E_close(mux), mp4_h26x_write_close(&wr);
  if (out) fclose(out);
  free(encRaw), free(scratchRaw), free(yuv);
  mux = 0, out = 0, enc = 0, scratch = 0, yuv = 0, encRaw = scratchRaw = 0;
}
