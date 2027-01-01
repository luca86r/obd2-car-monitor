#pragma once

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// 9x9 icons
extern const uint8_t ICON_BATTERY[];
extern const uint8_t ICON_TEMPERATURE[];
extern const uint8_t ICON_OIL[];
extern const uint8_t ICON_FILTER[];
extern const uint8_t ICON_AIR[];
extern const uint8_t ICON_GAUGE[];

// A value to show. NAN is a missing one
struct ScreenValue {
  const char* name;
  const char* unit;
  float value;
  int decimals;
  float min;
  float max;
  const uint8_t* icon;
};

struct ScreenStatus {
  bool isLoop;
  bool isAuto;
  bool hasDTC;
};

// Every screen. Only drawing: each method draws a whole screen and sends it to the display.
// The codes in the comments are the ones of the prototypes and of the demo.
class Screens {
  public:
    static const int CHART_POINTS = 128;

    Screens(Adafruit_SSD1306& display) : display(display) {}
    bool init(); // false if there is no display: then nothing is drawn

    void number(const ScreenValue& v, const ScreenStatus& status);                             // S1
    void chart(const ScreenValue& v, const float* history, const ScreenStatus& status);        // S2, oldest value first
    void arc(const ScreenValue& v, const ScreenStatus& status);                                // G1
    void twoValues(const ScreenValue* v, const ScreenStatus& status);                          // M2
    void threeValues(const ScreenValue* v, const ScreenStatus& status);                        // M3
    void fourValues(const ScreenValue* v, const ScreenStatus& status);                         // M4
    void regeneration(float progress, float filterLevel, unsigned long elapsedMs, const ScreenStatus& status); // R1
    // timeLeft goes from 1 to 0 while the screen stays on
    void regenerationDone(float levelBefore, float levelNow, int minutes, float timeLeft);                     // F1
    void regenerationStopped(int stoppedAt, float levelBefore, float levelNow, int minutes, float timeLeft);   // F2
    void regenerationOver(float levelBefore, float levelNow, int minutes, float timeLeft);                     // F3, no outcome
    void troubleCode(const char* code, int index, int count, const ScreenStatus& status);      // D1
    void noTroubleCodes(const ScreenStatus& status);                                           // D2
    void splash(unsigned long elapsedMs);                                                      // A1
    void connecting();                                                                         // C1
    void setupHold(float part);                                                                // W0, from 0 to 1
    void setupNetwork(const char* network, const char* password);                              // W1, with a QR code
    void setupConnected(const char* address);                                                  // W2
    void updating();                                                                           // W3

  private:
    struct Number {
      char text[12];
      int font;  // in points
      int width; // unit included
      const char* unit;
    };

    Adafruit_SSD1306& display;
    bool isReady = false;

    bool begin();
    void smallText(int x, int y, const char* text, int size = 1, uint16_t color = SSD1306_WHITE);
    void boldText(int x, int baseline, const char* text, int font);
    int boldWidth(const char* text, int font);
    Number fit(const ScreenValue& v, int width, int largestFont, int smallestFont);
    void drawNumber(int x, int baseline, const Number& number);
    void drawIcon(int x, int y, const uint8_t* icon, uint16_t color = SSD1306_WHITE);
    void dottedLine(int x, int y, int length, bool isVertical = false);
    int badges(const ScreenStatus& status, char* letters);
    void drawBadgesFromLeft(int x, int y, const ScreenStatus& status);
    void drawBadgesFromRight(const ScreenStatus& status);
    void drawHeading(const char* title, const char* right);
    void drawHeadingBadges(int x, ScreenStatus status);
    void drawRing(float part);
    void drawRows(const ScreenValue* v, int count, int height, const ScreenStatus& status);
    void drawTroubleCodesHeading(const char* right, ScreenStatus status);
    void drawResult(const char* title, float levelBefore, float levelNow, int minutes, float timeLeft);
};
