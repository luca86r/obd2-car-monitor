#include "Screens.h"
#include "QrCode.h"

#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

const uint8_t ICON_BATTERY[] PROGMEM = {0x63, 0x00, 0xFF, 0x80, 0x80, 0x80, 0xA2, 0x80, 0xEB, 0x80, 0xA2, 0x80, 0x80, 0x80, 0xFF, 0x80, 0x00, 0x00};
const uint8_t ICON_TEMPERATURE[] PROGMEM = {0x1C, 0x00, 0x14, 0x00, 0x17, 0x00, 0x14, 0x00, 0x17, 0x00, 0x1C, 0x00, 0x3E, 0x00, 0x3E, 0x00, 0x1C, 0x00};
const uint8_t ICON_OIL[] PROGMEM = {0x08, 0x00, 0x08, 0x00, 0x1C, 0x00, 0x3E, 0x00, 0x3E, 0x00, 0x7F, 0x00, 0x5F, 0x00, 0x2E, 0x00, 0x1C, 0x00};
const uint8_t ICON_FILTER[] PROGMEM = {0x00, 0x00, 0xFF, 0x80, 0xAA, 0x80, 0xD5, 0x80, 0xAA, 0x80, 0xD5, 0x80, 0xAA, 0x80, 0xFF, 0x80, 0x00, 0x00};
const uint8_t ICON_AIR[] PROGMEM = {0x06, 0x00, 0x01, 0x00, 0xFD, 0x00, 0x01, 0x00, 0xFE, 0x00, 0x00, 0x00, 0xF8, 0x00, 0x04, 0x00, 0x18, 0x00};
const uint8_t ICON_GAUGE[] PROGMEM = {0x3E, 0x00, 0x41, 0x00, 0x82, 0x80, 0x84, 0x80, 0x88, 0x80, 0x9C, 0x80, 0x9C, 0x80, 0x41, 0x00, 0x3E, 0x00};

static const uint8_t SCREEN_ADDRESS = 0x3C;
static const int WIDTH = 128;
static const int HEIGHT = 64;
static const int LETTER = 6; // width of a letter of the built-in font

static const GFXfont& boldFont(int points) {
  switch (points) {
    case 24: return FreeSansBold24pt7b;
    case 18: return FreeSansBold18pt7b;
    case 12: return FreeSansBold12pt7b;
    default: return FreeSansBold9pt7b;
  }
}

static int smallerFont(int points) {
  return points == 24 ? 18 : points == 18 ? 12 : 9;
}

static int textWidth(const char* text) {
  return strlen(text) * LETTER;
}

static bool isCelsius(const char* unit) {
  return strcmp(unit, "C") == 0;
}

static int unitWidth(const char* unit) {
  return isCelsius(unit) ? 10 : textWidth(unit); // the degree sign is drawn
}

static int roundUp(float value) { // halves always go up
  return (int)floorf(value + 0.5f);
}

// Position of the value between its minimum and its maximum, from 0 to 1
static float share(const ScreenValue& v) {
  if (isnan(v.value)) {
    return 0;
  }
  return constrain((v.value - v.min) / (v.max - v.min), 0.0f, 1.0f);
}

// === Pieces ===

bool Screens::init() {
  isReady = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  if (isReady) {
    display.clearDisplay();
    display.display();
  }
  return isReady;
}

bool Screens::begin() {
  if (!isReady) {
    return false;
  }
  display.clearDisplay();
  display.setTextWrap(false);
  return true;
}

void Screens::smallText(int x, int y, const char* text, int size, uint16_t color) {
  display.setFont();
  display.setTextSize(size);
  display.setTextColor(color);
  display.setCursor(x, y);
  display.print(text);
}

void Screens::boldText(int x, int baseline, const char* text, int font) {
  display.setFont(&boldFont(font));
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(x, baseline);
  display.print(text);
  display.setFont();
}

int Screens::boldWidth(const char* text, int font) {
  const GFXfont& f = boldFont(font);
  int width = 0;
  for (; *text; text++) {
    width += f.glyph[*text - f.first].xAdvance;
  }
  return width;
}

// Looks for the largest font in which the value fits; if there is none, drops the decimals one by one
Screens::Number Screens::fit(const ScreenValue& v, int width, int largestFont, int smallestFont) {
  Number number;
  number.unit = v.unit;

  for (int decimals = v.decimals; decimals >= 0; decimals--) {
    if (isnan(v.value)) {
      strcpy(number.text, "-");
    }
    else {
      snprintf(number.text, sizeof(number.text), "%.*f", decimals, v.value);
    }

    for (int font = largestFont; font >= smallestFont; font = smallerFont(font)) {
      number.font = font;
      number.width = boldWidth(number.text, font) + 2 + unitWidth(v.unit);
      if (number.width <= width) {
        return number;
      }
      if (font == smallestFont) {
        break;
      }
    }
  }

  number.font = 9;
  number.width = boldWidth(number.text, 9) + 2 + unitWidth(v.unit);
  return number;
}

void Screens::drawNumber(int x, int baseline, const Number& number) {
  boldText(x, baseline, number.text, number.font);

  x += boldWidth(number.text, number.font) + 2;
  if (isCelsius(number.unit)) {
    display.drawRect(x, baseline - 7, 3, 3, SSD1306_WHITE);
    x += 4;
  }
  smallText(x, baseline - 7, number.unit);
}

void Screens::drawIcon(int x, int y, const uint8_t* icon, uint16_t color) {
  display.drawBitmap(x, y, icon, 9, 9, color);
}

void Screens::dottedLine(int x, int y, int length, bool isVertical) {
  for (int i = 0; i < length; i += 3) {
    display.drawPixel(isVertical ? x : x + i, isVertical ? y + i : y, SSD1306_WHITE);
  }
}

int Screens::badges(const ScreenStatus& status, char* letters) {
  int count = 0;
  if (status.isLoop) letters[count++] = 'L';
  if (status.isAuto) letters[count++] = 'A';
  if (status.hasDTC) letters[count++] = '!';
  return count;
}

void Screens::drawBadgesFromLeft(int x, int y, const ScreenStatus& status) {
  char letters[3];
  int count = badges(status, letters);
  for (int i = 0; i < count; i++) {
    char text[2] = {letters[i], 0};
    display.fillRect(x + i * 11, y, 9, 9, SSD1306_WHITE);
    smallText(x + i * 11 + 2, y + 1, text, 1, SSD1306_BLACK);
  }
}

// In the top right corner
void Screens::drawBadgesFromRight(const ScreenStatus& status) {
  char letters[3];
  int count = badges(status, letters);
  for (int i = 0; i < count; i++) {
    char text[2] = {letters[i], 0};
    int x = WIDTH - 9 - i * 11;
    display.fillRect(x, 0, 9, 9, SSD1306_WHITE);
    smallText(x + 2, 1, text, 1, SSD1306_BLACK);
  }
}

void Screens::drawHeading(const char* title, const char* right) {
  display.fillRect(0, 0, WIDTH, 12, SSD1306_WHITE);
  smallText(3, 2, title, 1, SSD1306_BLACK);
  smallText(WIDTH - 2 - textWidth(right), 2, right, 1, SSD1306_BLACK);
}

// White letters on black, inside a heading
void Screens::drawHeadingBadges(int x, ScreenStatus status) {
  char letters[3];
  int count = badges(status, letters);
  for (int i = 0; i < count; i++) {
    char text[2] = {letters[i], 0};
    display.fillRect(x + i * 11, 1, 9, 10, SSD1306_BLACK);
    smallText(x + i * 11 + 2, 2, text);
  }
}

// Half ring around (64, 62), full up to the given part. A pixel is in the full part when it is on the left of the
// line towards the value
void Screens::drawRing(float part) {
  float angle = PI * part;
  float lineX = -cosf(angle);
  float lineY = sinf(angle);
  for (int y = 2; y <= 62; y++) {
    for (int x = 4; x <= 124; x++) {
      int dx = x - 64;
      int dy = 62 - y;
      int distance2 = dx * dx + dy * dy;
      if (distance2 > 3630 || distance2 < 2652) {
        continue;
      }
      bool isFull = lineX * dy - lineY * dx >= -0.001f;
      bool isEdge = distance2 > 3510 || distance2 < 2756;
      if (isFull || isEdge) {
        display.drawPixel(x, y, SSD1306_WHITE);
      }
    }
  }
}

// Name on the left and number on the right, one value per row, all in the same font
void Screens::drawRows(const ScreenValue* v, int count, int height, const ScreenStatus& status) {
  bool isTall = height > 28;
  int font = isTall ? 18 : 12;
  for (int i = 0; i < count; i++) {
    font = min(font, fit(v[i], WIDTH - textWidth(v[i].name) - 6, font, 9).font);
  }
  int digitHeight = font == 18 ? 25 : font == 12 ? 16 : 12;

  for (int i = 0; i < count; i++) {
    int top = i * height + (i > 0 && count < 3 ? 2 : i);
    Number number = fit(v[i], WIDTH - textWidth(v[i].name) - 6, font, font);

    smallText(0, top + 1, v[i].name);
    drawNumber(WIDTH - number.width, top + (height - 1 + digitHeight) / 2, number);
    if (i > 0) {
      dottedLine(0, top - 1, WIDTH);
    }
    if (isTall) {
      display.drawRect(0, top + 22, 40, 5, SSD1306_WHITE);
      display.fillRect(0, top + 22, roundUp(40 * share(v[i])), 5, SSD1306_WHITE);
    }
  }

  drawBadgesFromLeft(0, 10, status);
}

// === One value ===

void Screens::number(const ScreenValue& v, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  drawIcon(0, 0, v.icon);
  smallText(13, 1, v.name);
  drawBadgesFromRight(status);

  Number number = fit(v, WIDTH, 24, 12);
  drawNumber((WIDTH - number.width) / 2, number.font == 24 ? 49 : 45, number);

  dottedLine(0, 60, WIDTH);
  display.fillRect(0, 58, roundUp(WIDTH * share(v)), 5, SSD1306_WHITE);
  display.display();
}

void Screens::chart(const ScreenValue& v, const float* history, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  drawIcon(0, 0, v.icon);
  drawBadgesFromLeft(13, 0, status);
  smallText(0, 12, v.name);
  Number number = fit(v, 66, 12, 9);
  drawNumber(WIDTH - number.width, 17, number);

  float low = NAN;
  float high = NAN;
  for (int i = 0; i < CHART_POINTS; i++) {
    low = fminf(low, history[i]); // fminf and fmaxf ignore the missing values
    high = fmaxf(high, history[i]);
  }

  // Do not turn the noise of a steady value into mountains
  float minRange = (v.max - v.min) / 25;
  if (high - low < minRange) {
    float middle = (high + low) / 2;
    low = middle - minRange / 2;
    high = middle + minRange / 2;
  }

  int previousY = -1;
  for (int x = 0; x < CHART_POINTS; x++) {
    if (isnan(history[x])) {
      previousY = -1;
      continue;
    }
    int y = roundUp(61 - (history[x] - low) / (high - low) * 34);
    if (previousY >= 0) {
      display.drawLine(x - 1, previousY, x, y, SSD1306_WHITE);
    }
    previousY = y;

    for (int j = y + 2; x % 2 == 0 && j < HEIGHT; j++) {
      if ((x + j) % 4 == 0) {
        display.drawPixel(x, j, SSD1306_WHITE);
      }
    }
  }
  display.fillRect(0, 63, WIDTH, 1, SSD1306_WHITE);
  display.display();
}

void Screens::arc(const ScreenValue& v, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }

  drawRing(share(v));
  smallText(64 - strlen(v.name) * 3, 19, v.name);
  drawBadgesFromRight(status);
  Number number = fit(v, 88, 18, 12);
  drawNumber((WIDTH - number.width) / 2, 57, number);
  display.display();
}

// === More values ===

void Screens::twoValues(const ScreenValue* v, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  drawRows(v, 2, 31, status);
  display.display();
}

void Screens::threeValues(const ScreenValue* v, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  drawRows(v, 3, 21, status);
  display.display();
}

void Screens::fourValues(const ScreenValue* v, const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  for (int i = 0; i < 4; i++) {
    int x = i % 2 * 67;
    int y = i > 1 ? 34 : 0;
    smallText(x, y, v[i].name);
    drawNumber(x, y + 27, fit(v[i], 58, 12, 9));
  }
  dottedLine(0, 31, WIDTH);
  dottedLine(63, 0, HEIGHT, true);

  // Smaller badges, one above the other in the space between the columns
  static const uint8_t LETTER_WARNING[] PROGMEM = {0x40, 0x40, 0x40, 0x00, 0x40};
  static const uint8_t LETTER_L[] PROGMEM = {0x80, 0x80, 0x80, 0x80, 0xE0};
  static const uint8_t LETTER_A[] PROGMEM = {0x40, 0xA0, 0xE0, 0xA0, 0xA0};
  const uint8_t* letters[3];
  int count = 0;
  if (status.hasDTC) letters[count++] = LETTER_WARNING;
  if (status.isLoop) letters[count++] = LETTER_L;
  if (status.isAuto) letters[count++] = LETTER_A;
  for (int i = 0; i < count; i++) {
    int y = 27 - i * 8;
    display.fillRect(59, y - 1, 9, 9, SSD1306_BLACK);
    display.fillRect(60, y, 7, 7, SSD1306_WHITE);
    display.drawBitmap(62, y + 1, letters[i], 3, 5, SSD1306_BLACK);
  }
  display.display();
}

// === DPF regeneration ===

static void formatLevel(char* text, size_t size, float level) {
  if (isnan(level)) {
    snprintf(text, size, "-");
  }
  else {
    snprintf(text, size, "%.0f", level);
  }
}

void Screens::regeneration(float progress, float filterLevel, unsigned long elapsedMs, const ScreenStatus& status) {
  char text[12];
  if (!begin()) {
    return;
  }

  unsigned long seconds = elapsedMs / 1000;
  snprintf(text, sizeof(text), "%lu:%02lu", seconds / 60, seconds % 60);
  drawHeading("  CLEANING", text);
  drawIcon(3, 1, ICON_FILTER, SSD1306_BLACK);
  drawHeadingBadges(68, status);

  snprintf(text, sizeof(text), "%.0f", progress);
  boldText(0, 49, text, 24);
  smallText(boldWidth(text, 24) + 1, 35, "%", 2);

  smallText(98, 17, "level");
  formatLevel(text, sizeof(text), filterLevel);
  boldText(WIDTH - 7 - boldWidth(text, 9), 41, text, 9);
  smallText(WIDTH - 6, 34, "%");

  // The stripes move by one pixel every 125 ms
  display.drawRect(0, 53, WIDTH, 11, SSD1306_WHITE);
  int width = roundUp((WIDTH - 4) * constrain(progress, 0.0f, 100.0f) / 100);
  int shift = 8 - millis() / 125 % 8;
  for (int y = 0; y < 7; y++) {
    for (int x = 0; x < width; x++) {
      if ((x + y + shift) % 8 < 5) {
        display.drawPixel(2 + x, 55 + y, SSD1306_WHITE);
      }
    }
  }
  display.display();
}

void Screens::drawResult(const char* title, float levelBefore, float levelNow, int minutes, float timeLeft) {
  char before[12];
  char now[12];
  char time[12];
  formatLevel(before, sizeof(before), levelBefore);
  formatLevel(now, sizeof(now), levelNow);
  snprintf(time, sizeof(time), "%d min", minutes);

  if (!begin()) {
    return;
  }
  drawHeading(title, time);

  int font = boldWidth(before, 18) + boldWidth(now, 18) > 84 ? 12 : 18;
  int x = WIDTH - 14 - boldWidth(now, font);
  smallText(0, 16, "before");
  smallText(x, 16, "now");
  boldText(0, 51, before, font);
  boldText(x, 51, now, font);
  smallText(WIDTH - 12, 37, "%", 2);

  int from = boldWidth(before, font) + 5;
  int to = x - 5;
  display.fillRect(from, 41, to - from - 4, 3, SSD1306_WHITE);
  for (int i = 0; i < 6; i++) {
    display.fillRect(to - i, 42 - i, 1, 1 + 2 * i, SSD1306_WHITE);
  }

  dottedLine(0, 61, WIDTH);
  display.fillRect(0, 60, roundUp(WIDTH * constrain(timeLeft, 0.0f, 1.0f)), 3, SSD1306_WHITE);
  display.display();
}

void Screens::regenerationDone(float levelBefore, float levelNow, int minutes, float timeLeft) {
  drawResult("CLEANING DONE", levelBefore, levelNow, minutes, timeLeft);
}

void Screens::regenerationStopped(int stoppedAt, float levelBefore, float levelNow, int minutes, float timeLeft) {
  char title[20];
  snprintf(title, sizeof(title), "STOPPED AT %d%%", stoppedAt);
  drawResult(title, levelBefore, levelNow, minutes, timeLeft);
}

void Screens::regenerationOver(float levelBefore, float levelNow, int minutes, float timeLeft) {
  drawResult("CLEANING OVER", levelBefore, levelNow, minutes, timeLeft);
}

// === Trouble codes ===

// Without the trouble code icon, which would say the same thing
void Screens::drawTroubleCodesHeading(const char* right, ScreenStatus status) {
  drawHeading("TROUBLE CODES", right);
  status.hasDTC = false;
  drawHeadingBadges(84, status);
}

void Screens::troubleCode(const char* code, int index, int count, const ScreenStatus& status) {
  char text[12];
  snprintf(text, sizeof(text), "%d/%d", index + 1, count);
  if (!begin()) {
    return;
  }
  drawTroubleCodesHeading(text, status);
  boldText((WIDTH - boldWidth(code, 18)) / 2, 43, code, 18);

  const char* system = code[0] == 'P' ? "Powertrain" : code[0] == 'C' ? "Chassis" : code[0] == 'B' ? "Body" : "Network";
  smallText((WIDTH - textWidth(system)) / 2, 54, system);
  display.display();
}

void Screens::noTroubleCodes(const ScreenStatus& status) {
  if (!begin()) {
    return;
  }
  drawTroubleCodesHeading("0", status);
  for (int i = 0; i < 5; i++) {
    display.drawLine(4, 36 + i, 11, 43 + i, SSD1306_WHITE);
    display.drawLine(11, 43 + i, 25, 29 + i, SSD1306_WHITE);
  }
  boldText(34, 45, "No codes", 9);
  display.display();
}

// === Start ===

// The ring fills up in one second and empties in another one
void Screens::splash(unsigned long elapsedMs) {
  float seconds = elapsedMs / 1000.0f;
  float part = seconds < 1 ? seconds : seconds < 2 ? 2 - seconds : 0;

  if (!begin()) {
    return;
  }
  drawRing(part * part * (3 - 2 * part));
  boldText((WIDTH - boldWidth("OBD2", 12)) / 2, 44, "OBD2", 12);
  smallText(31, 53, "car monitor");
  display.display();
}

void Screens::connecting() {
  if (!begin()) {
    return;
  }
  boldText((WIDTH - boldWidth("Connecting", 9)) / 2, 26, "Connecting", 9);
  smallText(22, 34, "to OBD2 dongle");

  int head = millis() / 125 % 12;
  for (int i = 0; i < 12; i++) {
    bool isOn = (head - i + 12) % 12 < 3;
    if (isOn) {
      display.fillRect(5 + i * 10, 52, 8, 6, SSD1306_WHITE);
    }
    else {
      display.fillRect(8 + i * 10, 54, 2, 2, SSD1306_WHITE);
    }
  }
  display.display();
}

// === Setup ===

void Screens::setupHold(float part) {
  if (!begin()) {
    return;
  }
  boldText((WIDTH - boldWidth("Keep holding", 9)) / 2, 22, "Keep holding", 9);
  smallText(13, 32, "to open the setup");
  display.drawRect(0, 50, WIDTH, 12, SSD1306_WHITE);
  display.fillRect(2, 52, roundUp((WIDTH - 4) * constrain(part, 0.0f, 1.0f)), 8, SSD1306_WHITE);
  display.display();
}

void Screens::setupNetwork(const char* network, const char* password) {
  char text[QrCode::MAX_LENGTH + 1];
  snprintf(text, sizeof(text), "WIFI:T:WPA;S:%s;P:%s;;", network, password);
  QrCode code(text);

  if (!begin()) {
    return;
  }
  display.fillRect(0, 0, HEIGHT, HEIGHT, SSD1306_WHITE);
  for (int y = 0; y < QrCode::SIZE; y++) {
    for (int x = 0; x < QrCode::SIZE; x++) {
      if (code.isDark(x, y)) {
        display.fillRect(3 + x * 2, 3 + y * 2, 2, 2, SSD1306_BLACK);
      }
    }
  }
  smallText(68, 3, "Wi-Fi");
  smallText(68, 14, network);
  dottedLine(68, 28, 60);
  smallText(68, 36, "Password");
  smallText(68, 47, password);
  display.display();
}

void Screens::setupConnected(const char* address) {
  if (!begin()) {
    return;
  }
  drawHeading("SETUP", "connected");
  smallText(25, 20, "Open the page");
  boldText((WIDTH - boldWidth(address, 9)) / 2, 45, address, 9);
  smallText(16, 54, "Click to go back");
  display.display();
}

void Screens::updating() {
  if (!begin()) {
    return;
  }
  boldText((WIDTH - boldWidth("Updating", 12)) / 2, 32, "Updating", 12);
  smallText(13, 46, "Do not switch off");
  display.display();
}
