#pragma once
#include <Arduino.h>

// Motors, cliff sensors and the belly light sensor are owned by a high-priority task, so edge detection
// keeps running while the main loop blocks on I2C, gestures or the network.
namespace motion {
enum class Move : uint8_t { None, Stop, Creep, WiggleLeft, WiggleRight };
void begin();
void request(Move m);
uint8_t cliffMask();  // bit0 FL, bit1 FR, bit2 RL, bit3 RR (1 = no surface)
int lightLevel();     // raw ADC, lower = brighter
inline bool lifted() { return cliffMask() == 0x0F; }
}
