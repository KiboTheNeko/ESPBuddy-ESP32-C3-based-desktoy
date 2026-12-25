#include <Adafruit_APDS9960.h>
#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "dashboard.h"
#include "eyes.h"
#include "motion.h"
#include "ota.h"
#include "telemetry.h"

namespace {
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_APDS9960 apds;
bool haveApds = false, dashboard = false;
Card card = Card::System;
Stopwatch stopwatch;
uint32_t nextNudge = 0, tapTime = 0;

enum class Tap { None, Single, Double, Long };

Tap pollTouch(uint32_t now) {
  static bool raw = false, stable = false, longSent = false;
  static uint32_t changed = 0, downAt = 0;
  static uint8_t taps = 0;
  const bool in = digitalRead(PIN_TOUCH);
  if (in != raw) { raw = in; changed = now; }
  if (now - changed > 20 && raw != stable) {
    stable = raw;
    if (stable) {
      downAt = now;
      longSent = false;
    } else if (!longSent) {
      tapTime = now;
      if (++taps == 2) { taps = 0; return Tap::Double; }
    }
  }
  if (stable && !longSent && now - downAt >= LONG_PRESS_MS) {
    longSent = true;
    taps = 0;
    return Tap::Long;
  }
  if (taps == 1 && !stable && now - tapTime > DOUBLE_TAP_MS) { taps = 0; return Tap::Single; }
  return Tap::None;
}

void stepCard(int dir) {
  const int n = (int)Card::Count;
  card = (Card)(((int)card + dir + n) % n);
}

void scheduleNudge(uint32_t now) { nextNudge = now + random(NUDGE_MIN_MS, NUDGE_MAX_MS); }

void setDashboard(bool on) {
  dashboard = on;
  motion::request(motion::Move::Stop);
  if (haveApds) apds.enableGesture(on);  // gesture engine only when needed
  scheduleNudge(millis());
}
}  // namespace

void setup() {
  motion::begin();  // first, so the motor pins are low as early as possible
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);
  pinMode(PIN_APDS_INT, INPUT_PULLUP);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println("OLED not found at 0x3C");
  haveApds = apds.begin();
  if (haveApds) apds.enableProximity(true);
  else Serial.println("APDS9960 not found at 0x39");
  randomSeed(esp_random());
  telemetry::begin();
  scheduleNudge(millis());
}

void loop() {
  static uint32_t lastFrame = 0, lastDebug = 0;
  telemetry::loop();
  ota::loop();
  const uint32_t now = millis();

  switch (pollTouch(now)) {
    case Tap::Double: setDashboard(!dashboard); break;
    case Tap::Single:
      if (!dashboard) eyes::happy();
      else if (card == Card::Timer) stopwatch.toggle(tapTime);
      else stepCard(1);  // also works without a gesture sensor
      break;
    case Tap::Long:
      if (dashboard && card == Card::Timer) stopwatch.reset();
      break;
    case Tap::None: break;
  }

  if (dashboard && haveApds) {
    const uint8_t g = apds.readGesture();  // may block briefly; motion task is unaffected
    if (g == APDS9960_LEFT) stepCard(SWAP_SWIPE ? -1 : 1);
    if (g == APDS9960_RIGHT) stepCard(SWAP_SWIPE ? 1 : -1);
  }

  if (now - lastFrame >= 33) {
    lastFrame = now;
    if (dashboard) {
      const Telemetry t = telemetry::data();
      drawCard(display, card, t, telemetry::fresh(t), stopwatch);
    } else {
      const bool near = haveApds && apds.readProximity() > PROX_SQUINT;
      eyes::draw(display, now, near, motion::lifted());
      if (near) scheduleNudge(now);  // hold still while a hand is close
    }
  }

  if (!dashboard && (int32_t)(now - nextNudge) >= 0) {
    const motion::Move moves[] = {motion::Move::Creep, motion::Move::WiggleLeft,
                                  motion::Move::WiggleRight};
    motion::request(moves[random(3)]);
    scheduleNudge(now);
  }

  if (DEBUG_SENSORS && now - lastDebug > 500) {
    lastDebug = now;
    const uint8_t m = motion::cliffMask();
    Serial.printf("edge FL=%d FR=%d RL=%d RR=%d light=%d%s\n", m & 1, (m >> 1) & 1, (m >> 2) & 1,
                  (m >> 3) & 1, motion::lightLevel(),
                  motion::lightLevel() < LIGHT_STOP_RAW ? " STOP" : "");
  }
  delay(2);
}
