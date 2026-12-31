// The demo for the real display: every screen comes in turn, and the button moves between them.
#include <Arduino.h>
#include <Scenario.h>
#include <Screen.h>
#include <set>

#include "../../demo/main.cpp"

void setUp() {}
void tearDown() {}

static void runFor(uint32_t ms) {
  double end = sim::nowMs() + ms;
  while (sim::nowMs() < end) {
    runDemo();
    delay(1);
  }
}
static void press(uint32_t ms) {
  sim::setPin(DEMO_BUTTON, LOW);
  runFor(ms);
  sim::setPin(DEMO_BUTTON, HIGH);
}
static bool titleShows(const char *code) { return screenShows(code, 4); }

void test_starts_with_the_details_of_the_board() {
  boot([] {
    startDemo();
    ASSERT_SHOWS("S0", 4);
    showBoard();
    ASSERT_SHOWS("ESP32-SIM rev 3");
    ASSERT_SHOWS("Flash 4096 KB");
  });
}

void test_every_screen_comes_in_turn() {
  boot([] {
    startDemo();
    std::set<std::string> different;
    for (const DemoScreen &screen : DEMO) {
      TEST_ASSERT_TRUE_MESSAGE(titleShows(screen.code), screen.code);
      runFor(TITLE_MS + 500);
      TEST_ASSERT_FALSE_MESSAGE(titleShows(screen.code), screen.code);
      different.insert(screenAsPng());
      double limit = sim::nowMs() + screen.durationMs + 1000;
      int shown = current;
      while (current == shown && sim::nowMs() < limit) runDemo();
    }
    TEST_ASSERT_EQUAL(DEMO_COUNT, different.size());
    ASSERT_SHOWS("S0", 4); // starts again
  });
}

void test_button() {
  boot([] {
    startDemo();
    press(120);
    runFor(700);
    ASSERT_SHOWS("S1", 4);
    runFor(60000); // a click stops the automatic sequence
    TEST_ASSERT_EQUAL_STRING("S1", DEMO[current].code);
    press(120);
    runFor(120);
    press(120);
    runFor(700);
    TEST_ASSERT_EQUAL_STRING("S0", DEMO[current].code);
    press(1200);
    runFor(12000);
    TEST_ASSERT_EQUAL_STRING("S1", DEMO[current].code);
  });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_with_the_details_of_the_board);
  RUN_TEST(test_every_screen_comes_in_turn);
  RUN_TEST(test_button);
  return UNITY_END();
}
