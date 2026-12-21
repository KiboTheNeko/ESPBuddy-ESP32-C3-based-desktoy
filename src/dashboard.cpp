#include "dashboard.h"

namespace {
void title(Adafruit_SSD1306& d, const char* text) {
  d.setTextSize(1);
  d.setCursor(0, 0);
  d.print(text);
  d.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void bar(Adafruit_SSD1306& d, int y, const char* label, int pct) {
  d.setCursor(0, y);
  d.print(label);
  d.drawRect(26, y, 72, 8, SSD1306_WHITE);
  if (pct >= 0) d.fillRect(26, y, 72 * min(pct, 100) / 100, 8, SSD1306_WHITE);
  d.setCursor(102, y);
  if (pct >= 0) d.printf("%3d%%", pct);
  else d.print(" --");
}

void percent(Adafruit_SSD1306& d, int x, int y, int value) {
  d.setCursor(x, y);
  if (value >= 0) d.printf("%3d%%", value);
  else d.print("  --");
}
}  // namespace

void drawCard(Adafruit_SSD1306& d, Card card, const Telemetry& t, bool fresh, const Stopwatch& sw) {
  d.clearDisplay();
  d.setTextColor(SSD1306_WHITE);

  if (card == Card::Timer) {
    title(d, sw.running ? "STOPWATCH  running" : "STOPWATCH");
    const uint32_t ms = sw.elapsed(millis());
    d.setTextSize(2);
    d.setCursor(16, 24);
    d.printf("%02lu:%02lu.%lu", (unsigned long)(ms / 60000), (unsigned long)(ms / 1000 % 60),
             (unsigned long)(ms / 100 % 10));
    d.setTextSize(1);
    d.setCursor(0, 54);
    d.print("tap=go  hold=reset");
  } else if (!fresh) {
    title(d, "OFFLINE");
    d.setCursor(0, 28);
    d.print("Waiting for PC data");
  } else if (card == Card::System) {
    title(d, "SYSTEM");
    bar(d, 16, "CPU", t.cpu);
    bar(d, 28, "GPU", t.gpu);
    bar(d, 40, "RAM", t.ram);
    d.setCursor(0, 54);
    if (t.gtemp >= 0) d.printf("GPU temp %d C", t.gtemp);
  } else if (card == Card::Ai) {
    title(d, "AI USED  5h  wk reset");
    const char* names[3] = {"Claude", "Codex", "AGY"};
    for (int i = 0; i < 3; i++) {
      const int y = 16 + i * 14;
      d.setCursor(0, y);
      d.print(names[i]);
      if (t.ai[i].stale) d.print('*');
      percent(d, 44, y, t.ai[i].h5);
      percent(d, 70, y, t.ai[i].wk);
      d.setCursor(98, y);
      d.print(t.ai[i].rst);
    }
    d.setCursor(0, 56);
    d.print("* = old or no data");
  } else {
    title(d, "DHAKA WEATHER");
    d.setTextSize(3);
    d.setCursor(0, 18);
    if (t.temp > -99) d.printf("%dC", t.temp);
    else d.print("--");
    d.setTextSize(1);
    d.setCursor(64, 22);
    d.print(t.sky);
    d.setCursor(0, 50);
    if (t.hum >= 0) d.printf("Hum %d%%   ", t.hum);
    if (t.rain >= 0) d.printf("Rain %d%%", t.rain);
  }
  d.display();
}
