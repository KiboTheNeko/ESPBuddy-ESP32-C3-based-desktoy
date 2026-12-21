#pragma once
#include <Adafruit_SSD1306.h>
namespace eyes {
void happy();
void draw(Adafruit_SSD1306& d, uint32_t now, bool near, bool lifted);
}
