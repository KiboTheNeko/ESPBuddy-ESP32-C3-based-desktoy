#pragma once
#include <Adafruit_SSD1306.h>
#include "telemetry.h"

struct Stopwatch {
  uint32_t startedAt = 0, total = 0;
  bool running = false;
  void toggle(uint32_t at) {
    if (running) total += at - startedAt;
    else startedAt = at;
    running = !running;
  }
  void reset() { total = 0; running = false; }
  uint32_t elapsed(uint32_t now) const { return total + (running ? now - startedAt : 0); }
};

enum class Card : uint8_t { System, Ai, Weather, Timer, Count };

void drawCard(Adafruit_SSD1306& d, Card card, const Telemetry& t, bool fresh, const Stopwatch& sw);
