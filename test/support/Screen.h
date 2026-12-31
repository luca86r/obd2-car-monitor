// Looks at what is on the simulated panel: searches for text and compares it with the reference images in
// test/screens. Run the tests with UPDATE_SCREENS=1 to rewrite those images, then look at them.
#pragma once

#include <Adafruit_GFX.h>
#include <DeviceSim.h>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unity.h>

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

// Icons in the top corners
inline bool iconShows(const std::string &letter, bool inverted = false) {
  return screenShows(letter, 1, inverted, 120, 2) && sim::panel.pixel(117, 5) != inverted;
}

#define ASSERT_SCREEN(name) assertScreenAt(name, __LINE__)
#define ASSERT_SHOWS(...) TEST_ASSERT_TRUE_MESSAGE(screenShows(__VA_ARGS__), "not on the screen: " #__VA_ARGS__)
#define ASSERT_NOT_SHOWS(...) TEST_ASSERT_FALSE_MESSAGE(screenShows(__VA_ARGS__), "still on the screen: " #__VA_ARGS__)
