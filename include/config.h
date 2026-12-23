#pragma once
#include <Arduino.h>

// ---- Pins ----
constexpr uint8_t PIN_L_IN1 = 0, PIN_L_IN2 = 1;
constexpr uint8_t PIN_R_IN1 = 3, PIN_R_IN2 = 10;
constexpr uint8_t PIN_CLIFF_FL = 4, PIN_CLIFF_FR = 5;
constexpr uint8_t PIN_CLIFF_RL = 20, PIN_CLIFF_RR = 21;  // GPIO21 needs the 1k series resistor
constexpr uint8_t PIN_LIGHT = 2;     // belly LDR to GND, 10k to 3V3: bright = low reading
constexpr uint8_t PIN_TOUCH = 6;
constexpr uint8_t PIN_APDS_INT = 7;   // wired, reserved (firmware polls)
constexpr uint8_t PIN_SDA = 8, PIN_SCL = 9;

// ---- Motion ----
// Keep false until the cliff sensors are proven on your desk (see README).
#ifdef WOKWI_SIM
constexpr bool MOTORS_ENABLED = true;
constexpr uint32_t NUDGE_MIN_MS = 3000, NUDGE_MAX_MS = 6000;
#else
constexpr bool MOTORS_ENABLED = false;
constexpr uint32_t NUDGE_MIN_MS = 20000, NUDGE_MAX_MS = 60000;
#endif
constexpr bool INVERT_LEFT = false, INVERT_RIGHT = false;
constexpr uint8_t CLIFF_EDGE_LEVEL = HIGH;  // module DO level when it sees NO surface
constexpr int LIGHT_STOP_RAW = 2500;        // 0..4095, stop below this; calibrate (see README)
constexpr int DRIVE_PWM = 150;              // 0..255
constexpr int RAMP_STEP = 10;               // PWM change per 5 ms (limits inrush)
constexpr uint32_t CREEP_MS = 250, WIGGLE_MS = 180;
constexpr uint32_t ESCAPE_BACK_MS = 410, ESCAPE_TURN_MS = 510;  // includes BRAKE_MS
constexpr uint32_t BRAKE_MS = 60;

// ---- Input ----
constexpr uint32_t DOUBLE_TAP_MS = 350, LONG_PRESS_MS = 900;
constexpr uint8_t PROX_SQUINT = 15;   // APDS9960 proximity 0..255
constexpr bool SWAP_SWIPE = false;    // flip if the sensor is mounted rotated

// ---- Debug ----
constexpr bool DEBUG_SENSORS = true;  // print cliff bits and light level over USB serial

#define MQTT_TOPIC "deskbuddy/telemetry"
