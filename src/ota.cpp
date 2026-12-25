#include "ota.h"
#include <ArduinoOTA.h>
#include <WiFi.h>
#include "motion.h"
#include "secrets.h"

#ifndef OTA_PASS
#error "Add OTA_PASS to include/secrets.h (see include/secrets.example.h)"
#endif
// ArduinoOTA skips authentication when the password is empty.
static_assert(sizeof(OTA_PASS) > 8, "OTA_PASS must be at least 8 characters");

namespace ota {
void loop() {
  static bool started = false;
  if (!started && WiFi.status() == WL_CONNECTED) {
    started = true;
    ArduinoOTA.setHostname("espbuddy");
    ArduinoOTA.setPassword(OTA_PASS);
    ArduinoOTA.onStart([] {
      // Flash writes stall the motion task, so be parked before the first one.
      motion::request(motion::Move::Stop);
      delay(150);
    });
    ArduinoOTA.begin();
  }
  ArduinoOTA.handle();  // blocks during an update, so no new moves start
}
}  // namespace ota
