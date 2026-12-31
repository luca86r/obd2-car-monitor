// DisplayManager with the real Adafruit libraries: every screen is compared with an image in test/screens.
#include <Scenario.h>
#include <Screen.h>

#include "../../src/DisplayManager.h"

static DisplayManager display;

void setUp() {}
void tearDown() {}

static void screenTest(const std::function<void()> &scenario) {
  boot([scenario] {
    display.init();
    scenario();
  });
}

void test_starts_blank() {
  screenTest([] { ASSERT_SCREEN("blank"); });
}

void test_loading_bar_grows_then_shrinks() {
  screenTest([] {
    for (int i = 0; i < 54; i++) display.loadingAnimation();
    ASSERT_SHOWS("Initializing...");
    ASSERT_SCREEN("loading_growing");
    for (int i = 0; i < 109; i++) display.loadingAnimation();
    ASSERT_SCREEN("loading_shrinking");
  });
}

void test_single_pid() {
  screenTest([] {
    display.printSinglePID("Battery", "12.60", "v", 47);
    ASSERT_SHOWS("Battery");
    ASSERT_SHOWS("12.60v", 3);
    ASSERT_SCREEN("single_pid");
  });
}

void test_single_pid_without_value() {
  screenTest([] {
    display.printSinglePID("Battery", "- ", "v", -200);
    ASSERT_SCREEN("single_pid_missing");
  });
}

void test_single_pid_bar_never_leaves_the_screen() {
  screenTest([] {
    display.printSinglePID("RPM", "6500", "", 100);
    std::string full = screenAsPng();
    display.printSinglePID("RPM", "6500", "", 108);
    TEST_ASSERT_TRUE(full == screenAsPng());
    ASSERT_SCREEN("single_pid_full_scale");
  });
}

void test_single_pid_widest_value() {
  screenTest([] {
    display.printSinglePID("EGR Error", "-99.22", "%", 0);
    ASSERT_SHOWS("-99.22%", 3);
    ASSERT_SCREEN("single_pid_widest");
  });
}

void test_gauge() {
  screenTest([] {
    display.printGaugePID("Manifold", "0.00", "bar", 0);
    ASSERT_SHOWS("bar"); // the needle covers the unit when it is vertical
    ASSERT_SCREEN("gauge_min");
    display.printGaugePID("Manifold", "0.80", "bar", 50);
    ASSERT_SHOWS("Manifold");
    ASSERT_SHOWS("0.80");
    ASSERT_SCREEN("gauge_middle");
    display.printGaugePID("Manifold", "1.60", "bar", 100);
    ASSERT_SCREEN("gauge_max");
  });
}

void test_four_pids() {
  screenTest([] {
    display.print4PID("Catalyst", "B1 S1", "310", "C", "B1 S2", "320", "C", "B2 S1", "- ", "C", "B2 S2", "340", "C");
    ASSERT_SHOWS("310C");
    ASSERT_SHOWS("320C");
    ASSERT_SHOWS("340C");
    ASSERT_SCREEN("four_pids");
  });
}

static void showRegeneration() { display.printSinglePIDWithWarning("DPF Regen.", "45.00", "%", 45, "DPF", "CLEANING!"); }

void test_warning_blinks_then_alternates_with_the_value() {
  screenTest([] {
    delay(6000);
    showRegeneration();
    ASSERT_SHOWS("CLEANING!", 2);
    ASSERT_SCREEN("warning");
    delay(1100);
    showRegeneration();
    ASSERT_SHOWS("CLEANING!", 2, true);
    ASSERT_SCREEN("warning_inverted");

    double blinkingUntil = sim::nowMs() + 12000;
    while (screenShows("CLEANING!", 2) || screenShows("CLEANING!", 2, true)) {
      TEST_ASSERT_TRUE_MESSAGE(sim::nowMs() < blinkingUntil, "the value never came back");
      delay(100);
      showRegeneration();
    }
    ASSERT_SHOWS("45.00%", 3);
    ASSERT_SCREEN("warning_value");
    delay(5100);
    showRegeneration();
    ASSERT_SHOWS("CLEANING!", 2);
  });
}

void test_trouble_codes() {
  screenTest([] {
    display.printDTCScreen(0, 0, nullptr);
    ASSERT_SHOWS("No DTC", 2);
    ASSERT_SCREEN("dtc_none");
    display.printDTCScreen(3, 1, "P0420");
    ASSERT_SHOWS("P0420", 2);
    ASSERT_SHOWS("2/3");
    ASSERT_SCREEN("dtc_second_of_three");
  });
}

// Draws one of the screens that carry the corner icons
static void drawScreen(int which) {
  switch (which) {
    case 0: display.printSinglePID("Battery", "12.60", "v", 47); break;
    case 1: display.printGaugePID("Manifold", "0.80", "bar", 50); break;
    case 2: display.print4PID("Catalyst", "B1 S1", "310", "C", "B1 S2", "320", "C", "B2 S1", "330", "C", "B2 S2", "340", "C"); break;
    case 3: showRegeneration(); break;
    case 4: display.printDTCScreen(1, 0, "P0301"); break;
  }
}

void test_icons_on_every_screen() {
  for (int which = 0; which < 5; which++)
    screenTest([which] {
      auto cornerIsEmpty = [](int left) {
        for (int y = 0; y < 11; y++)
          for (int x = 0; x < 11; x++)
            if (sim::panel.pixel(left + x, y)) return false;
        return true;
      };
      const int LEFT = 0, RIGHT = 117;
      drawScreen(which);
      TEST_ASSERT_TRUE(cornerIsEmpty(LEFT));
      TEST_ASSERT_TRUE(cornerIsEmpty(RIGHT));
      display.setLoopIndicator(true);
      drawScreen(which);
      TEST_ASSERT_TRUE(iconShows("L"));
      display.setLoopIndicator(false);
      display.setAutoIndicator(true);
      display.setDTCWarning(true);
      drawScreen(which);
      TEST_ASSERT_TRUE(iconShows("A"));
      // The trouble codes screen does not need the warning
      TEST_ASSERT_EQUAL(which == 4, cornerIsEmpty(LEFT));
    });
}

void test_icons_look() {
  screenTest([] {
    display.setLoopIndicator(true);
    display.setDTCWarning(true);
    drawScreen(0);
    ASSERT_SCREEN("icons_loop_and_dtc");
    display.setLoopIndicator(false);
    display.setAutoIndicator(true);
    delay(6000);
    drawScreen(3);
    delay(1100);
    drawScreen(3);
    ASSERT_SCREEN("icons_auto_and_dtc_inverted");
  });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_blank);
  RUN_TEST(test_loading_bar_grows_then_shrinks);
  RUN_TEST(test_single_pid);
  RUN_TEST(test_single_pid_without_value);
  RUN_TEST(test_single_pid_bar_never_leaves_the_screen);
  RUN_TEST(test_single_pid_widest_value);
  RUN_TEST(test_gauge);
  RUN_TEST(test_four_pids);
  RUN_TEST(test_warning_blinks_then_alternates_with_the_value);
  RUN_TEST(test_trouble_codes);
  RUN_TEST(test_icons_on_every_screen);
  RUN_TEST(test_icons_look);
  return UNITY_END();
}
