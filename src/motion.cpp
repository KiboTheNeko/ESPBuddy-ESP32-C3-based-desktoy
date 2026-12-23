#include "motion.h"
#include "config.h"

namespace motion {
namespace {

enum class State : uint8_t { Idle, Forward, Turn, EscapeBack, EscapeTurn };

volatile Move pending = Move::None;
volatile uint8_t mask = 0;
volatile int light = 4095;
State state = State::Idle;
uint32_t stateStart = 0, brakeStart = 0;
int targetL = 0, targetR = 0, curL = 0, curR = 0;
int turnDir = 1;  // +1 = clockwise (to the right)

void writeMotor(uint8_t in1, uint8_t in2, int speed, bool invert) {
  if (invert) speed = -speed;
  analogWrite(in1, speed > 0 ? speed : 0);
  analogWrite(in2, speed < 0 ? -speed : 0);
}

void brake() {  // DRV8833: both inputs high = brake
  if (MOTORS_ENABLED) {
    for (uint8_t p : {PIN_L_IN1, PIN_L_IN2, PIN_R_IN1, PIN_R_IN2}) analogWrite(p, 255);
  }
  targetL = targetR = curL = curR = 0;
  brakeStart = millis();
  state = State::Idle;
}

void enter(State s, int l, int r) {
  state = s;
  stateStart = millis();
  targetL = l;
  targetR = r;
  brakeStart = 0;
}

int ramp(int cur, int target) { return cur + constrain(target - cur, -RAMP_STEP, RAMP_STEP); }

void tick() {
  static uint8_t previous = 0;
  static bool wasBright = false;
  const uint8_t pins[4] = {PIN_CLIFF_FL, PIN_CLIFF_FR, PIN_CLIFF_RL, PIN_CLIFF_RR};
  uint8_t raw = 0;
  for (int i = 0; i < 4; i++)
    if (digitalRead(pins[i]) == CLIFF_EDGE_LEVEL) raw |= 1 << i;
  mask = raw & previous;  // two consecutive samples
  previous = raw;

  light = analogRead(PIN_LIGHT);
  const bool brightNow = light < LIGHT_STOP_RAW;
  const bool bright = brightNow && wasBright;
  wasBright = brightNow;

  const bool front = mask & 0x03, rear = mask & 0x0C;
  const Move cmd = pending;
  pending = Move::None;

  // Light under the belly means the desk is gone: stop, even mid-escape, and stay put.
  if (cmd == Move::Stop || mask == 0x0F || bright) {
    if (state != State::Idle) brake();
  } else if (state == State::Idle && cmd != Move::None) {
    // Never start a move that could already be over an edge.
    if (cmd == Move::Creep && !mask) enter(State::Forward, DRIVE_PWM, DRIVE_PWM);
    if (cmd == Move::WiggleLeft && !mask) enter(State::Turn, -DRIVE_PWM, DRIVE_PWM);
    if (cmd == Move::WiggleRight && !mask) enter(State::Turn, DRIVE_PWM, -DRIVE_PWM);
  }

  const uint32_t age = millis() - stateStart;
  switch (state) {
    case State::Forward:
      if (front) {
        turnDir = (mask & 0x01) ? 1 : -1;  // turn away from the side that tripped
        brake();
        if (!rear) enter(State::EscapeBack, -DRIVE_PWM, -DRIVE_PWM);
      } else if (rear || age >= CREEP_MS) brake();
      break;
    case State::Turn:
      if (mask || age >= WIGGLE_MS) brake();
      break;
    case State::EscapeBack:
      if (rear || age >= ESCAPE_BACK_MS) {
        brake();
        if (!mask) enter(State::EscapeTurn, turnDir * DRIVE_PWM, -turnDir * DRIVE_PWM);
      }
      break;
    case State::EscapeTurn:
      if (mask || age >= ESCAPE_TURN_MS) brake();
      break;
    case State::Idle:
      break;
  }

  if (!MOTORS_ENABLED) return;
  // Hold the brake briefly before an escape move reverses the motors.
  if ((state == State::EscapeBack || state == State::EscapeTurn) && millis() - stateStart < BRAKE_MS) return;
  if (state != State::Idle) {
    curL = ramp(curL, targetL);
    curR = ramp(curR, targetR);
    writeMotor(PIN_L_IN1, PIN_L_IN2, curL, INVERT_LEFT);
    writeMotor(PIN_R_IN1, PIN_R_IN2, curR, INVERT_RIGHT);
  } else if (brakeStart && millis() - brakeStart > 100) {  // release to coast
    writeMotor(PIN_L_IN1, PIN_L_IN2, 0, false);
    writeMotor(PIN_R_IN1, PIN_R_IN2, 0, false);
    brakeStart = 0;
  }
}

void task(void*) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    tick();
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5));
  }
}

}  // namespace

void begin() {
  for (uint8_t p : {PIN_L_IN1, PIN_L_IN2, PIN_R_IN1, PIN_R_IN2}) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  // Pull-ups make an unplugged sensor read as "edge", which is the safe failure.
  for (uint8_t p : {PIN_CLIFF_FL, PIN_CLIFF_FR, PIN_CLIFF_RL, PIN_CLIFF_RR}) pinMode(p, INPUT_PULLUP);
  xTaskCreate(task, "motion", 3072, nullptr, 10, nullptr);
}

void request(Move m) { pending = m; }
uint8_t cliffMask() { return mask; }
int lightLevel() { return light; }

}  // namespace motion
