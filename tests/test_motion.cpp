// g++ -std=c++17 -DWOKWI_SIM -Itests/stubs -Iinclude -Isrc tests/test_motion.cpp -o /tmp/test_motion && /tmp/test_motion
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "motion.cpp"  // included directly to reach tick()

using namespace motion;

static void run(int ticks) {
  while (ticks--) { fakeMillis += 5; tick(); }
}
static bool driving() { return state != State::Idle; }
static bool braking() { return pwm[PIN_L_IN1] == 255 && pwm[PIN_L_IN2] == 255 && pwm[PIN_R_IN1] == 255 && pwm[PIN_R_IN2] == 255; }
static void settle() { fakeLight = 4095; fakePin[PIN_CLIFF_FL] = LOW; run(400); assert(!driving()); }

int main() {
  // Dark: drives. One bright sample is noise, two stop it.
  for (Move m : {Move::Creep, Move::WiggleLeft, Move::WiggleRight}) {
    settle();
    request(m); run(5); assert(driving());
    fakeLight = LIGHT_STOP_RAW - 1; run(1); assert(driving());
    fakeLight = 4095; run(1); assert(driving());
    fakeLight = LIGHT_STOP_RAW - 1; run(2); assert(!driving() && braking());
    run(30); assert(pwm[PIN_L_IN1] == 0 && pwm[PIN_R_IN1] == 0);  // released to coast
    request(m); run(5); assert(!driving());                       // refuses to start in light
  }
  // Exactly at the threshold still counts as dark.
  settle(); fakeLight = LIGHT_STOP_RAW; run(2); request(Move::Creep); run(1); assert(driving());

  // A front cliff still backs away in the dark, and light stops that too.
  settle(); request(Move::Creep); run(5);
  fakePin[PIN_CLIFF_FL] = HIGH; run(2); assert(state == State::EscapeBack);
  run(20); assert(pwm[PIN_L_IN2] > 0);
  fakeLight = 0; run(2); assert(!driving() && braking());
  puts("motion tests OK");
}
