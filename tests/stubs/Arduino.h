// Just enough Arduino to compile src/motion.cpp on a PC.
#pragma once
#include <cstdint>
#include <initializer_list>
enum { LOW, HIGH, OUTPUT, INPUT_PULLUP };
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
using TickType_t = uint32_t;
#define pdMS_TO_TICKS(ms) (ms)
inline uint32_t fakeMillis = 1000;
inline int fakeLight = 4095, fakePin[22] = {}, pwm[22] = {};
inline uint32_t millis() { return fakeMillis; }
inline int digitalRead(int p) { return fakePin[p]; }
inline int analogRead(int) { return fakeLight; }
inline void analogWrite(int p, int v) { pwm[p] = v; }
inline void digitalWrite(int, int) {}
inline void pinMode(int, int) {}
inline uint32_t xTaskGetTickCount() { return 0; }
inline void vTaskDelayUntil(uint32_t*, uint32_t) {}
inline void xTaskCreate(void (*)(void*), const char*, int, void*, int, void*) {}
