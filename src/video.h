#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int videoOpen(const char* file, int w, int h, int fps, int kbps);
int videoFrame(const uint8_t* rgb);
void videoClose(void);
#ifdef __cplusplus
}
#endif
