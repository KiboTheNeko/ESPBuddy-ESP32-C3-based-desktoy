// Copy to include/secrets.h (git-ignored) and fill in.
#pragma once
#define WIFI_SSID "your-2.4GHz-network"
#define WIFI_PASS "your-wifi-password"
#define MQTT_HOST "192.168.0.10"   // LAN IP of the PC
#define MQTT_PORT 1883
#define MQTT_USER "c3"
#define MQTT_PASS "your-mqtt-password"
// 8+ letters, digits, or . _ - characters. Anyone who knows it can reflash the robot, so do not keep this value.
#define OTA_PASS "your-ota-password"
