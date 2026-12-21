#pragma once
#include <Arduino.h>

// Motors and cliff sensors are owned by a high-priority task, so edge detection
// keeps running while the main loop blocks on I2C, gestures or the network.
namespace motion {
enum class Move : uint8_t { None, Stop, Creep, WiggleLeft, WiggleRight };
void begin();
void request(Move m);
uint8_t cliffMask();  // bit0 FL, bit1 FR, bit2 RL, bit3 RR (1 = no surface)
inline bool lifted() { return cliffMask() == 0x0F; }
}
