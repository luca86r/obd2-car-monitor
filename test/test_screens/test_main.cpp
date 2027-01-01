// Every screen, compared with an image in test/screens, whose name starts with its code.
#include <Scenario.h>
#include <Screen.h>

#include "../../src/Screens.h"

static const ScreenStatus NO_STATUS = {false, false, false};
static const ScreenStatus ALL = {true, false, true};

static const ScreenValue ECT = {"ECT", "C", 89, 0, -20, 120, ICON_TEMPERATURE};
static const ScreenValue OIL = {"Oil", "C", 95, 0, -20, 120, ICON_OIL};
static const ScreenValue BATTERY = {"Battery", "v", 14.2, 2, 10, 15.5, ICON_BATTERY};
static const ScreenValue MANIFOLD = {"Manifold", "bar", 1.03, 2, 0, 1.6, ICON_GAUGE};
static const ScreenValue RPM = {"RPM", "", 1780, 0, 0, 6000, ICON_GAUGE};
static const ScreenValue EGR_ERROR = {"EGR Error", "%", -101, 2, -101, 101, ICON_AIR};
static const ScreenValue MISSING = {"DPF level", "%", NAN, 0, 0, 100, ICON_FILTER};

void setUp() {}
void tearDown() {}

static void screenTest(const std::function<void(Screens &)> &scenario) {
  boot([scenario] {
    Adafruit_SSD1306 display(128, 64, &Wire, -1);
    Screens screens(display);
    screens.init();
    scenario(screens);
  });
}

void test_one_value() {
  screenTest([](Screens &screens) {
    screens.number(BATTERY, ALL);
    ASSERT_SCREEN("S1_number");
    screens.number(EGR_ERROR, NO_STATUS);
    ASSERT_SCREEN("S1_number_widest");
    screens.number(MISSING, NO_STATUS);
    ASSERT_SCREEN("S1_number_missing");
    screens.arc(MANIFOLD, ALL);
    ASSERT_SCREEN("G1_arc");
    screens.arc(EGR_ERROR, NO_STATUS);
    ASSERT_SCREEN("G1_arc_minimum");
    screens.arc(MISSING, NO_STATUS);
    ASSERT_SCREEN("G1_arc_missing");
  });
}

void test_chart() {
  screenTest([](Screens &screens) {
    float history[Screens::CHART_POINTS];
    for (int i = 0; i < Screens::CHART_POINTS; i++) history[i] = 0.5 + (i * 7 % 64) / 100.0;
    screens.chart(MANIFOLD, history, ALL);
    ASSERT_SCREEN("S2_chart");
    // Just started. With this number of points none falls halfway between two pixels, where computers may round differently
    for (int i = 0; i < 96; i++) history[i] = NAN;
    screens.chart(MANIFOLD, history, NO_STATUS);
    ASSERT_SCREEN("S2_chart_just_started");
    for (float &point : history) point = NAN;
    screens.chart(MISSING, history, NO_STATUS);
    ASSERT_SCREEN("S2_chart_missing");
  });
}

void test_more_values() {
  screenTest([](Screens &screens) {
    ScreenValue values[] = {ECT, OIL, BATTERY, MANIFOLD};
    screens.twoValues(values, ALL);
    ASSERT_SCREEN("M2_two_values");
    screens.threeValues(values, ALL);
    ASSERT_SCREEN("M3_three_values");
    screens.fourValues(values, ALL);
    ASSERT_SCREEN("M4_four_values");
    ScreenValue widest[] = {EGR_ERROR, RPM, MISSING, EGR_ERROR};
    screens.twoValues(widest, NO_STATUS);
    ASSERT_SCREEN("M2_two_values_widest");
    screens.threeValues(widest, NO_STATUS);
    ASSERT_SCREEN("M3_three_values_widest");
    screens.fourValues(widest, NO_STATUS);
    ASSERT_SCREEN("M4_four_values_widest");
  });
}

void test_regeneration() {
  screenTest([](Screens &screens) {
    delay(1000 - millis()); // so that the stripes are always in the same place
    screens.regeneration(45, 62, 754000, ALL);
    ASSERT_SCREEN("R1_progress");
    screens.regeneration(100, 100, 5999000, ALL);
    ASSERT_SCREEN("R1_progress_widest");
    screens.regenerationDone(82, 18, 14, 0.75);
    ASSERT_SCREEN("F1_done");
    screens.regenerationDone(100, 18, 114, 0);
    ASSERT_SCREEN("F1_done_widest");
    screens.regenerationStopped(64, 82, 44, 9, 0.75);
    ASSERT_SCREEN("F2_stopped");
    screens.regenerationOver(NAN, 44, 9, 0.75);
    ASSERT_SCREEN("F3_over_missing");
  });
}

void test_trouble_codes_and_start() {
  screenTest([](Screens &screens) {
    screens.troubleCode("P2002", 1, 3, NO_STATUS);
    ASSERT_SCREEN("D1_code");
    screens.troubleCode("U0100", 9, 10, ALL);
    ASSERT_SCREEN("D1_code_network");
    screens.noTroubleCodes(NO_STATUS);
    ASSERT_SCREEN("D2_no_codes");
    screens.splash(700);
    ASSERT_SCREEN("A1_splash");
    screens.splash(2100);
    ASSERT_SCREEN("A1_splash_end");
    delay(1000 - millis());
    screens.connecting();
    ASSERT_SCREEN("C1_connecting");
  });
}

void test_setup() {
  screenTest([](Screens &screens) {
    screens.setupHold(0.5);
    ASSERT_SCREEN("W0_setup_hold");
    screens.setupNetwork("OBD2-SETUP", "48271639");
    ASSERT_SCREEN("W1_setup_network");
    screens.setupConnected("192.168.4.1");
    ASSERT_SCREEN("W2_setup_connected");
    screens.updating();
    ASSERT_SCREEN("W3_updating");
  });
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_one_value);
  RUN_TEST(test_chart);
  RUN_TEST(test_more_values);
  RUN_TEST(test_regeneration);
  RUN_TEST(test_trouble_codes_and_start);
  RUN_TEST(test_setup);
  return UNITY_END();
}
