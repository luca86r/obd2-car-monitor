// Looks at what is on the simulated panel: searches for text and compares it with the reference images in
// test/screens. Run the tests with UPDATE_SCREENS=1 to rewrite those images, then look at them.
#pragma once

#include <Adafruit_GFX.h>
#include <DeviceSim.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unity.h>
#include <vector>

// True if the text, in the given size, is on the panel: anywhere, or only at the given position
inline bool screenShows(const std::string &text, int size = 1, bool inverted = false, int atX = -1, int atY = -1) {
  sim::ClockStopped guard;
  int width = text.size() * 6 * size - size; // without the blank column after the last letter
  int height = 7 * size;
  if (width > sim::PANEL_WIDTH) return false;
  GFXcanvas1 expected(width + size, 8 * size);
  expected.setTextWrap(false);
  expected.setTextSize(size);
  expected.setTextColor(1);
  expected.print(text.c_str());
  for (int top = 0; top + height <= sim::PANEL_HEIGHT; top++)
    for (int left = 0; left + width <= sim::PANEL_WIDTH; left++) {
      if (atX >= 0 && (left != atX || top != atY)) continue;
      bool same = true;
      for (int y = 0; y < height && same; y++)
        for (int x = 0; x < width && same; x++)
          same = sim::panel.pixel(left + x, top + y) == (expected.getPixel(x, y) != inverted);
      if (same) return true;
    }
  return false;
}

// One-bit grayscale PNG, enlarged, with uncompressed data so that no library is needed
inline std::string screenAsPng() {
  sim::ClockStopped guard;
  const int SCALE = 3;
  auto u32 = [](uint32_t v) { return std::string{char(v >> 24), char(v >> 16), char(v >> 8), char(v)}; };
  auto chunk = [&](const std::string &type, const std::string &data) {
    std::string body = type + data;
    uint32_t crc = 0xFFFFFFFF;
    for (unsigned char c : body) {
      crc ^= c;
      for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return u32(data.size()) + body + u32(~crc);
  };

  std::string rows;
  for (int y = 0; y < sim::PANEL_HEIGHT * SCALE; y++) {
    rows += '\0'; // no filter
    std::string row(sim::PANEL_WIDTH * SCALE / 8, '\0');
    for (int x = 0; x < sim::PANEL_WIDTH * SCALE; x++)
      if (sim::panel.pixel(x / SCALE, y / SCALE)) row[x / 8] |= 0x80 >> (x % 8);
    rows += row;
  }
  uint32_t a = 1, b = 0;
  for (unsigned char c : rows) {
    a = (a + c) % 65521;
    b = (b + a) % 65521;
  }
  uint16_t size = rows.size(); // below the 65535 limit of a stored block
  std::string zlib = std::string("\x78\x01\x01", 3) + char(size) + char(size >> 8) + char(~size) + char(~size >> 8) +
                     rows + u32(b << 16 | a);
  return std::string("\x89PNG\r\n\x1a\n") +
         chunk("IHDR", u32(sim::PANEL_WIDTH * SCALE) + u32(sim::PANEL_HEIGHT * SCALE) + std::string("\x01\0\0\0\0", 5)) +
         chunk("IDAT", zlib) + chunk("IEND", "");
}

inline void assertScreenAt(const std::string &name, int line) {
  std::string path = "test/screens/" + name + ".png";
  std::string actual = screenAsPng();
  if (getenv("UPDATE_SCREENS")) {
    std::ofstream(path, std::ios::binary) << actual;
    return;
  }
  std::stringstream expected;
  expected << std::ifstream(path, std::ios::binary).rdbuf();
  if (expected.str() == actual) return;

  mkdir(".pio/screens", 0777);
  std::string actualPath = ".pio/screens/" + name + ".png";
  std::ofstream(actualPath, std::ios::binary) << actual;
  std::string message = "the screen differs from " + path + ": see " + actualPath;
  UNITY_TEST_FAIL(line, message.c_str());
}

// A text in one of the large fonts: its pixels and the empty ones around them, relative to the start of the baseline.
// The rest is not compared, because the arc comes close to the digits
struct LargeText {
  struct Point { int x, y; bool isOn; };
  std::vector<Point> points;
  int width;
  int lastLeft = 0, lastBaseline = 0; // where it was found, to look there first

  LargeText(const std::string &text, const GFXfont &font) : width(0) {
    const int LEFT = 4, BASELINE = 40;
    for (char c : text) width += font.glyph[c - font.first].xAdvance;
    GFXcanvas1 canvas(width + 2 * LEFT, BASELINE + 8);
    canvas.setTextWrap(false);
    canvas.setFont(&font);
    canvas.setTextColor(1);
    canvas.setCursor(LEFT, BASELINE);
    canvas.print(text.c_str());
    for (bool isOn : {true, false}) // the text first, to give up early
      for (int y = 1; y < canvas.height() - 1; y++)
        for (int x = 1; x < canvas.width() - 1; x++) {
          bool isNear = false;
          for (int i = 0; i < 9; i++) isNear |= canvas.getPixel(x - 1 + i % 3, y - 1 + i / 3) != 0;
          if (isNear && (canvas.getPixel(x, y) != 0) == isOn) points.push_back({x - LEFT, y - BASELINE, isOn});
        }
  }

  bool isAt(int left, int baseline) const {
    for (const Point &point : points) {
      int x = left + point.x, y = baseline + point.y;
      bool isInside = x >= 0 && y >= 0 && x < sim::PANEL_WIDTH && y < sim::PANEL_HEIGHT;
      if ((isInside && sim::panel.pixel(x, y)) != point.isOn) return false;
    }
    return true;
  }
};

// True if a value is on the panel in one of the large fonts, with its unit next to it
inline bool valueShows(const std::string &number, const std::string &unit = "") {
  sim::ClockStopped guard;
  static std::map<std::string, std::vector<LargeText>> cache;
  std::vector<LargeText> &sizes = cache[number];
  if (sizes.empty())
    for (const GFXfont *font : {&FreeSansBold9pt7b, &FreeSansBold12pt7b, &FreeSansBold18pt7b, &FreeSansBold24pt7b})
      sizes.emplace_back(number, *font);

  auto isFound = [&](const LargeText &text, int left, int baseline) {
    int unitX = left + text.width + 2 + (unit == "C" ? 4 : 0);
    return text.isAt(left, baseline) && (unit.empty() || screenShows(unit, 1, false, unitX, baseline - 7));
  };
  for (const LargeText &text : sizes)
    if (text.lastBaseline > 0 && isFound(text, text.lastLeft, text.lastBaseline)) return true;
  for (LargeText &text : sizes)
    for (int baseline = 8; baseline <= sim::PANEL_HEIGHT; baseline++)
      for (int left = -4; left + text.width <= sim::PANEL_WIDTH + 4; left++) {
        if (!isFound(text, left, baseline)) continue;
        text.lastLeft = left;
        text.lastBaseline = baseline;
        return true;
      }
  return false;
}

// L: loop mode, A: automatic mode, !: trouble codes. Each kind of screen has its own place for them
inline bool badgeShows(char letter) {
  sim::ClockStopped guard;
  std::string text(1, letter);
  for (int x : {121, 110}) // black on white, in the top right corner
    if (screenShows(text, 1, true, x, 1) && sim::panel.pixel(x - 2, 0) && sim::panel.pixel(x + 6, 8)) return true;
  for (int x : {70, 81, 86}) // white on black, inside a heading
    if (sim::panel.pixel(0, 0) && sim::panel.pixel(127, 11) && screenShows(text, 1, false, x, 2)) return true;

  const std::string rows = letter == 'L' ? "#..#..#..#..###" : letter == 'A' ? ".#.#.#####.##.#" : ".#..#..#.....#.";
  for (int y : {27, 19}) { // between the columns of the four values
    bool same = sim::panel.pixel(60, y) && sim::panel.pixel(66, y + 6);
    for (int i = 0; i < 15 && same; i++) same = sim::panel.pixel(62 + i % 3, y + 1 + i / 3) == (rows[i] != '#');
    if (same) return true;
  }
  return false;
}

#define ASSERT_SCREEN(name) assertScreenAt(name, __LINE__)
#define ASSERT_SHOWS(...) TEST_ASSERT_TRUE_MESSAGE(screenShows(__VA_ARGS__), "not on the screen: " #__VA_ARGS__)
#define ASSERT_NOT_SHOWS(...) TEST_ASSERT_FALSE_MESSAGE(screenShows(__VA_ARGS__), "still on the screen: " #__VA_ARGS__)
