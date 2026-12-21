#pragma once
#include <Arduino.h>

struct AiUsage {
  int h5 = -1, wk = -1;  // percent used, -1 = unknown
  char rst[8] = "--";    // time until the 5 h window resets
  bool stale = true;
};

struct Telemetry {
  int cpu = -1, ram = -1, gpu = -1, gtemp = -1;
  AiUsage ai[3];  // Claude, Codex (ChatGPT), Antigravity
  int temp = -99, hum = -1, rain = -1;
  char sky[14] = "--";
  uint32_t rxAt = 0;  // millis() of last message, 0 = never
};

namespace telemetry {
void begin();
void loop();
Telemetry data();  // snapshot
inline bool fresh(const Telemetry& t) { return t.rxAt && millis() - t.rxAt < 15000; }
}
