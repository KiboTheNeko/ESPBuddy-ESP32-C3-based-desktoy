#include "telemetry.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <espMqttClient.h>
#include "config.h"
#include "secrets.h"

namespace telemetry {
namespace {
// The client runs in its own task (priority 1, core 0), so a slow TCP connect
// while the PC is off never freezes the animation. The lock guards `shared`.
espMqttClient mqtt(1, 0);
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Telemetry shared;
char buffer[1024];
uint32_t lastAttempt = 0;

void parse(size_t len) {
  JsonDocument doc;
  if (deserializeJson(doc, buffer, len)) return;
  Telemetry t;
  JsonObject sys = doc["sys"];
  t.cpu = sys["cpu"] | -1;
  t.ram = sys["ram"] | -1;
  t.gpu = sys["gpu"] | -1;
  t.gtemp = sys["gtemp"] | -1;
  const char* keys[3] = {"claude", "codex", "agy"};
  for (int i = 0; i < 3; i++) {
    JsonObject o = doc["ai"][keys[i]];
    t.ai[i].h5 = o["h5"] | -1;
    t.ai[i].wk = o["wk"] | -1;
    t.ai[i].stale = o["stale"] | true;
    strlcpy(t.ai[i].rst, o["rst"] | "--", sizeof(t.ai[i].rst));
  }
  JsonObject wx = doc["wx"];
  t.temp = wx["t"] | -99;
  t.hum = wx["hum"] | -1;
  t.rain = wx["rain"] | -1;
  strlcpy(t.sky, wx["sky"] | "--", sizeof(t.sky));
  t.rxAt = millis() | 1;
  portENTER_CRITICAL(&lock);
  shared = t;
  portEXIT_CRITICAL(&lock);
}

void onMessage(const espMqttClientTypes::MessageProperties&, const char*, const uint8_t* payload,
               size_t len, size_t index, size_t total) {
  if (total > sizeof(buffer)) return;
  memcpy(buffer + index, payload, len);
  if (index + len == total) parse(total);
}
}  // namespace

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  // Many C3 SuperMini boards connect more reliably at reduced TX power.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCredentials(MQTT_USER, MQTT_PASS);
  mqtt.onConnect([](bool) { mqtt.subscribe(MQTT_TOPIC, 0); });
  mqtt.onMessage(onMessage);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED && mqtt.disconnected() && millis() - lastAttempt > 5000) {
    lastAttempt = millis();
    mqtt.connect();
  }
}

Telemetry data() {
  portENTER_CRITICAL(&lock);
  const Telemetry copy = shared;
  portEXIT_CRITICAL(&lock);
  return copy;
}
}  // namespace telemetry
