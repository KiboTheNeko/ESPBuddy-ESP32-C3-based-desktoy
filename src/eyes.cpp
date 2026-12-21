#include "eyes.h"

namespace eyes {
namespace {
float x = 0, y = 0, h = 34;
int tx = 0, ty = 0;
uint32_t nextLook = 0, nextBlink = 2000, blinkStart = 0, happyUntil = 0;
}

void happy() { happyUntil = millis() + 1500; }

void draw(Adafruit_SSD1306& d, uint32_t now, bool near, bool lifted) {
  if (now >= nextLook) {
    tx = random(-14, 15);
    ty = random(-8, 9);
    nextLook = now + random(1500, 4000);
  }
  if (now >= nextBlink) {
    blinkStart = now;
    nextBlink = now + random(2000, 6000);
  }
  x += ((near || lifted ? 0 : tx) - x) * 0.25f;
  y += ((near || lifted ? 0 : ty) - y) * 0.25f;
  h += ((lifted ? 46 : near ? 12 : 34) - h) * 0.35f;

  int height = (int)h;
  const uint32_t b = now - blinkStart;
  if (b < 180) height = max(3, (int)(h * abs((int)b - 90) / 90));

  d.clearDisplay();
  for (int cx : {36, 92}) {
    const int left = cx - 15 + (int)x, top = 32 - height / 2 + (int)y;
    d.fillRoundRect(left, top, 30, height, min(9, height / 2), SSD1306_WHITE);
    if (now < happyUntil)  // carve the lower half into a smile arc
      d.fillCircle(left + 15, top + height + 8, 23, SSD1306_BLACK);
  }
  d.display();
}
}  // namespace eyes
