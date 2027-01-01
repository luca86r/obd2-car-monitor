// Demo of every screen on the real display, with made-up values: no Bluetooth, no car, saved settings untouched.
// Upload it with: pio run -e demo -t upload
//
// The screens follow one another. Click: next one, double click: previous one, both stop the automatic sequence;
// long press: starts it again. In the last seconds of each screen the loop and trouble code icons are shown.
// The serial monitor prints the details of the board and how many times per second each screen is drawn.
#include <Arduino.h>

#include "OneButton.h"
#include "Screens.h"

static const uint8_t DEMO_BUTTON = 13;
static const unsigned long BOARD_MS = 5000;
static const unsigned long TITLE_MS = 1300;
static const unsigned long ICONS_MS = 4000;

static Adafruit_SSD1306 demoDisplay(128, 64, &Wire, -1);
static Screens screens(demoDisplay);
static OneButton demoButton;

static float chartHistory[Screens::CHART_POINTS];
static ScreenStatus status;
static float progress; // of the time of the current screen, from 0 to 1

// Moves slowly around a value, always inside its range
static float wave(float base, float swing, float seconds, float phase) {
  return base + swing * (0.6f * sinf(seconds / 3 + phase) + 0.4f * sinf(seconds * 1.1f + phase));
}
static float now() { return millis() / 1000.0f; }

static ScreenValue battery() { return {"Battery", "v", wave(14.2, 0.15, now(), 0), 2, 10, 15.5, ICON_BATTERY}; }
static ScreenValue ect() { return {"ECT", "C", wave(88, 2, now(), 1), 0, -20, 120, ICON_TEMPERATURE}; }
static ScreenValue oil() { return {"Oil", "C", wave(94, 3, now(), 2), 0, -20, 120, ICON_OIL}; }
static ScreenValue rpm() { return {"RPM", "", wave(2400, 1600, now(), 3), 0, 0, 6000, ICON_GAUGE}; }
static ScreenValue manifold(float seconds) { return {"Manifold", "bar", wave(0.9, 0.7, seconds, 4), 2, 0, 1.6, ICON_GAUGE}; }
static ScreenValue catalyst(const char* name, float base) { return {name, "C", wave(base, 20, now(), base), 0, -20, 800, ICON_TEMPERATURE}; }

static void drawA1() { screens.splash((unsigned long)(progress * 8000) % 4000); }
static void drawS1() { screens.number(battery(), status); }
static void drawS2() {
  for (int i = 0; i < Screens::CHART_POINTS; i++) {
    chartHistory[i] = manifold(now() - (Screens::CHART_POINTS - 1 - i) * 60.0f / Screens::CHART_POINTS).value;
  }
  screens.chart(manifold(now()), chartHistory, status);
}
static void drawG1() { screens.arc(rpm(), status); }
static void drawM2() { ScreenValue v[] = {ect(), oil()}; screens.twoValues(v, status); }
static void drawM3() { ScreenValue v[] = {ect(), oil(), battery()}; screens.threeValues(v, status); }
static void drawM4() {
  ScreenValue v[] = {catalyst("B1 S1", 412), catalyst("B1 S2", 385), catalyst("B2 S1", 301), catalyst("B2 S2", 276)};
  screens.fourValues(v, status);
}
static void drawR1() { screens.regeneration(progress * 100, 82 - 64 * progress, progress * 840000, status); }
static void drawF1() { screens.regenerationDone(82, 18, 14, 1 - progress); }
static void drawF2() { screens.regenerationStopped(64, 82, 44, 9, 1 - progress); }
static void drawF3() { screens.regenerationOver(82, 44, 9, 1 - progress); }
static const char* const CODES[] = {"P2002", "P0401", "U0100"};
static int codeIndex() { return min((int)(progress * 3), 2); }
static void drawD1() { screens.troubleCode(CODES[codeIndex()], codeIndex(), 3, status); }
static void drawD2() { screens.noTroubleCodes(status); }
static void drawC1() { screens.connecting(); }
static void drawW0() { screens.setupHold(progress); }
static void drawW1() { screens.setupNetwork("OBD2-SETUP", "48271639"); }
static void drawW2() { screens.setupConnected("192.168.4.1"); }
static void drawW3() { screens.updating(); }

struct DemoScreen {
  const char* code;
  const char* name;
  void (*draw)();
  unsigned long durationMs;
};
static const DemoScreen DEMO[] = {
  {"A1", "Start", drawA1, 8000},
  {"S1", "Number", drawS1, 10000},
  {"S2", "Chart", drawS2, 10000},
  {"G1", "Arc", drawG1, 10000},
  {"M2", "Two values", drawM2, 10000},
  {"M3", "Three values", drawM3, 10000},
  {"M4", "Four values", drawM4, 10000},
  {"R1", "Regeneration", drawR1, 20000},
  {"F1", "Done", drawF1, 15000},
  {"F2", "Stopped", drawF2, 15000},
  {"F3", "No outcome", drawF3, 15000},
  {"D1", "Trouble codes", drawD1, 10000},
  {"D2", "No codes", drawD2, 6000},
  {"C1", "Connecting", drawC1, 10000},
  {"W0", "Setup, hold", drawW0, 5000},
  {"W1", "Setup, network", drawW1, 10000},
  {"W2", "Setup, page", drawW2, 6000},
  {"W3", "Setup, update", drawW3, 4000},
};
static const int DEMO_COUNT = sizeof(DEMO) / sizeof(DEMO[0]);

static int current = 0;
static bool isAutomatic = true;
static unsigned long shownSinceMs = 0;
static unsigned long drawnFrames = 0;

static void printCentered(const char* text, int y) {
  demoDisplay.setTextSize(1);
  demoDisplay.setTextColor(SSD1306_WHITE);
  demoDisplay.setCursor((128 - (int)strlen(text) * 6) / 2, y);
  demoDisplay.print(text);
}

static void showTitle() {
  demoDisplay.clearDisplay();
  demoDisplay.setTextSize(4);
  demoDisplay.setTextColor(SSD1306_WHITE);
  demoDisplay.setCursor(41, 8);
  demoDisplay.print(DEMO[current].code);
  printCentered(DEMO[current].name, 48);
  demoDisplay.display();
}

static void show(int index) {
  if (drawnFrames > 0) {
    unsigned long drawnForMs = millis() - shownSinceMs - TITLE_MS;
    Serial.printf("%s: %.1f frames per second\n", DEMO[current].code, drawnFrames * 1000.0f / drawnForMs);
  }

  current = (index + DEMO_COUNT) % DEMO_COUNT;
  shownSinceMs = millis();
  drawnFrames = 0;
  showTitle();
}

static void showBoard() {
  char lines[5][24];
  snprintf(lines[0], sizeof(lines[0]), "%s rev %d", ESP.getChipModel(), (int)ESP.getChipRevision());
  snprintf(lines[1], sizeof(lines[1]), "%d cores, %d MHz", (int)ESP.getChipCores(), (int)ESP.getCpuFreqMHz());
  snprintf(lines[2], sizeof(lines[2]), "Flash %d KB", (int)(ESP.getFlashChipSize() / 1024));
  snprintf(lines[3], sizeof(lines[3]), "PSRAM %d KB", (int)(ESP.getPsramSize() / 1024));
  snprintf(lines[4], sizeof(lines[4]), "Free RAM %d KB", (int)(ESP.getFreeHeap() / 1024));

  demoDisplay.clearDisplay();
  printCentered("DEMO", 0);
  for (int i = 0; i < 5; i++) {
    printCentered(lines[i], 14 + i * 10);
    Serial.println(lines[i]);
  }
  demoDisplay.display();
}

static void showNext() { isAutomatic = false; show(current + 1); }
static void showPrevious() { isAutomatic = false; show(current - 1); }
static void restartSequence() { isAutomatic = true; show(current); }

static void startDemo() {
  Serial.begin(115200);

  if (!screens.init()) {
    Serial.println("Display not found");
  }
  demoDisplay.setTextWrap(false);

  demoButton.setup(DEMO_BUTTON, INPUT_PULLUP, true);
  demoButton.attachClick(showNext);
  demoButton.attachDoubleClick(showPrevious);
  demoButton.attachLongPressStart(restartSequence);

  showBoard();
  delay(BOARD_MS);
  show(0);
}

static void runDemo() {
  demoButton.tick();

  unsigned long shownForMs = millis() - shownSinceMs;
  if (shownForMs < TITLE_MS) {
    return;
  }

  const DemoScreen& screen = DEMO[current];
  unsigned long elapsedMs = shownForMs - TITLE_MS;
  if (elapsedMs >= screen.durationMs && isAutomatic) {
    show(current + 1);
    return;
  }

  // Without the automatic sequence the screen starts again
  elapsedMs %= screen.durationMs;
  progress = (float)elapsedMs / screen.durationMs;
  bool hasIcons = elapsedMs + ICONS_MS > screen.durationMs;
  status = {hasIcons, false, hasIcons};

  screen.draw();
  drawnFrames++;
}

#ifndef PIO_UNIT_TESTING // the tests are linked with the firmware, which has its own
void setup() {
  startDemo();
}

void loop() {
  runDemo();
}
#endif
