#include "Preferences.h"
#include "config.h"
#include "BluetoothManager.h"
#include "ChartHistory.h"
#include "ELM327Manager.h"
#include "RegenerationMonitor.h"
#include "Screens.h"
#include "Settings.h"
#include "WebSetup.h"
#include "OneButton.h"

// === Preferences ===
Preferences preferences;
#define PREF_CURRENT_SCREEN "ShowedScreen"
#define PREF_DISPLAY_PIDS_ROTATING "PidsRotating"
#define PREF_DISPLAY_PIDS_AUTO "PidsAuto"
#define PREF_START_SETUP "StartSetup"

// === Settings ===
Settings settings; // changed only from the setup page, which restarts the device
WebSetup* webSetup = NULL; // only in setup mode, which takes the place of everything else

// === Bluetooth ===
BluetoothManager bluetoothManager;

// === ELM327 ===
ELM327Manager elm327Manager;

// === Display ===
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Screens screens(display);
ChartHistory* chartHistories[MANAGED_PIDS_COUNT] = {NULL}; // only for the PIDs that have a chart
static_assert(ChartHistory::POINTS == Screens::CHART_POINTS, "The chart shows the whole history");

// === DPF regeneration ===
RegenerationMonitor regenerationMonitor;

// === Tasks ===
TaskHandle_t taskLoadingAnimation = NULL;
TaskHandle_t taskReadDataFromELM327 = NULL;

// === Other ===
unsigned long lastEndLoop = 0;
unsigned long splashStartedMs = 0;
bool isLoading = true;
volatile bool isStoppingLoadingAnimation = false;
int currentScreen = 0; // position in settings.screens; settings.screenCount is the one of the trouble codes
uint8_t currentDtcIndex = 0;
bool isDisplayPidsRotating = false;
unsigned long lastPidRotationMs = 0;
bool isDisplayPidsAuto = false;
bool isEngineStarted = false;
bool hasEngineBeenStarted = false;
unsigned long msEngineStopped = 0;
OneButton btnMain;
volatile unsigned long buttonDownSinceMs = 0; // 0: not pressed

// === Hardware ===
#define BUTTON_MAIN  13

void savePreferences() {
  preferences.putInt(PREF_CURRENT_SCREEN, currentScreen);
  preferences.putBool(PREF_DISPLAY_PIDS_ROTATING, isDisplayPidsRotating);
  preferences.putBool(PREF_DISPLAY_PIDS_AUTO, isDisplayPidsAuto);
}

void setCurrentScreen(int screen, bool pidsRotating, bool pidsAuto, bool savePreference) {
  currentScreen = screen;
  isDisplayPidsRotating = pidsRotating;
  isDisplayPidsAuto = pidsAuto;

  if (savePreference) {
    savePreferences();
  }
}

bool isTroubleCodesScreen(int screen) {
  return screen == settings.screenCount;
}

void loadPreferences() {
  int savedScreen = preferences.getInt(PREF_CURRENT_SCREEN);
  bool isValid = savedScreen >= 0 && savedScreen <= settings.screenCount;
  bool pidsRotating = preferences.getBool(PREF_DISPLAY_PIDS_ROTATING);
  bool pidsAuto = preferences.getBool(PREF_DISPLAY_PIDS_AUTO);

  setCurrentScreen(isValid ? savedScreen : 0, pidsRotating, pidsAuto, false);
}

void setPrevScreen() {

  bool isFirstOrLast = currentScreen == 0 || isTroubleCodesScreen(currentScreen);
  int screen = isFirstOrLast ? settings.screenCount - 1 : currentScreen - 1;

  setCurrentScreen(screen, isDisplayPidsRotating, isDisplayPidsAuto, true);
}

// For the button. After the last screen comes the loop mode
void setNextScreen() {

  if (isTroubleCodesScreen(currentScreen) && !isDisplayPidsRotating) {
    // Prevent immediatly rotation on next loop
    lastPidRotationMs = millis();
    setCurrentScreen(currentScreen, true, false, true);
    return;
  }

  setCurrentScreen((currentScreen + 1) % (settings.screenCount + 1), false, false, true);
}

// For the loop mode. It does not save the preferences: it would write to flash every few seconds
void rotateScreen() {

  int screen = currentScreen;
  do {
    screen = (screen + 1) % (settings.screenCount + 1);
  } while (!isTroubleCodesScreen(screen) && !settings.screens[screen].isInLoop);

  setCurrentScreen(screen, true, false, false);
}

ScreenStatus getScreenStatus() {
  return {isDisplayPidsRotating, isDisplayPidsAuto, elm327Manager.getDTCCount() > 0};
}

const uint8_t* getIconForPid(managed_pids pid) {
  switch (pid) {
    case BATTERY_VOLTAGE:
      return ICON_BATTERY;
    case COMMANDEDEGR:
    case EGRERROR:
      return ICON_AIR;
    case DPF_DIRT_LEVEL:
    case DPF_KMS_SINCE:
    case DPF_REGEN_STATUS:
      return ICON_FILTER;
    case OIL_TEMP:
      return ICON_OIL;
    case MANIFOLDPRESSURE:
    case ENG_LOAD:
    case ENG_RPM:
      return ICON_GAUGE;
    default:
      return ICON_TEMPERATURE;
  }
}

ScreenValue getScreenValue(managed_pids pid, bool prefetchNext) {
  return {elm327Manager.getNameForPID(pid),
          elm327Manager.getUnitForPID(pid),
          elm327Manager.getDataForPID(pid, prefetchNext),
          elm327Manager.getDecimalPointForPID(pid),
          elm327Manager.getMinForPID(pid),
          elm327Manager.getMaxForPID(pid),
          getIconForPid(pid)};
}

// Goes on while the chart is not on the display
void updateChartHistories() {

  for (int i = 0; i < MANAGED_PIDS_COUNT; i++) {
    if (chartHistories[i] != NULL) {
      chartHistories[i]->add(elm327Manager.getDataInBackgroundForPID((managed_pids)i), millis());
    }
  }
}

void displayScreen(const ScreenSettings& screen, bool prefetchNext) {

  ScreenValue values[4];
  for (int i = 0; i < valuesOf(screen.layout); i++) {
    values[i] = getScreenValue(screen.pids[i], prefetchNext);
  }

  switch (screen.layout) {
    case Layout::S1:
      screens.number(values[0], getScreenStatus());
      break;
    case Layout::S2: {
      float history[ChartHistory::POINTS];
      chartHistories[screen.pids[0]]->copyTo(history);
      screens.chart(values[0], history, getScreenStatus());
      break;
    }
    case Layout::G1:
      screens.arc(values[0], getScreenStatus());
      break;
    case Layout::M2:
      screens.twoValues(values, getScreenStatus());
      break;
    case Layout::M3:
      screens.threeValues(values, getScreenStatus());
      break;
    case Layout::M4:
      screens.fourValues(values, getScreenStatus());
      break;
  }
}

// For the automatic mode
void displayPid(managed_pids pid) {

  displayScreen({Layout::S1, {pid}, false}, false);
}

void displayTroubleCodes() {

  uint8_t dtcCount = elm327Manager.getDTCCount();
  if (dtcCount == 0) {
    screens.noTroubleCodes(getScreenStatus());
    return;
  }

  if (currentDtcIndex >= dtcCount) {
    currentDtcIndex = 0;
  }
  screens.troubleCode(elm327Manager.getDTCCode(currentDtcIndex), currentDtcIndex, dtcCount, getScreenStatus());
}

void displayCurrentScreen(bool prefetchNext) {

  if (isTroubleCodesScreen(currentScreen)) {
    displayTroubleCodes();
  }
  else {
    displayScreen(settings.screens[currentScreen], prefetchNext);
  }
}

// Shows the regeneration while it is running and its result for a while. Returns false if there is nothing to show
bool displayRegeneration() {

  RegenerationReadings readings = {NAN, NAN, NAN, 0, NAN, 0};
  readings.progress = elm327Manager.getDataForPID(DPF_REGEN_STATUS, false);
  if (regenerationMonitor.needsReadings()) {
    readings.rpm = elm327Manager.getDataForPID(ENG_RPM, false);
    // The time first: if a new value arrives in between, it must not make the old one look new
    readings.filterLevelMs = elm327Manager.getLastValueMsForPID(DPF_DIRT_LEVEL);
    readings.filterLevel = elm327Manager.getDataForPID(DPF_DIRT_LEVEL, false);
    readings.kmsMs = elm327Manager.getLastValueMsForPID(DPF_KMS_SINCE);
    readings.kms = elm327Manager.getDataForPID(DPF_KMS_SINCE, false);
  }

  unsigned long currentMs = millis();
  RegenerationState state = regenerationMonitor.update(readings, currentMs);

  if (regenerationMonitor.takeLastReadRequest()) {
    elm327Manager.readSoon(DPF_DIRT_LEVEL);
    elm327Manager.readSoon(DPF_KMS_SINCE);
  }

  if (state == RegenerationState::IDLE) {
    return false;
  }

  if (state == RegenerationState::RUNNING) {
    screens.regeneration(regenerationMonitor.getProgress(), readings.filterLevel, regenerationMonitor.getElapsedMs(currentMs), getScreenStatus());
    return true;
  }

  float levelBefore = regenerationMonitor.getLevelBefore();
  int minutes = regenerationMonitor.getMinutes();
  float timeLeft = regenerationMonitor.getResultTimeLeft(currentMs);
  switch (regenerationMonitor.getOutcome()) {
    case RegenerationOutcome::DONE:
      screens.regenerationDone(levelBefore, readings.filterLevel, minutes, timeLeft);
      break;
    case RegenerationOutcome::STOPPED:
      screens.regenerationStopped(regenerationMonitor.getProgress(), levelBefore, readings.filterLevel, minutes, timeLeft);
      break;
    case RegenerationOutcome::UNKNOWN:
      screens.regenerationOver(levelBefore, readings.filterLevel, minutes, timeLeft);
      break;
  }
  return true;
}

void displayData() {

  updateChartHistories();

  if (displayRegeneration()) {
    return;
  }

  if (isDisplayPidsRotating) {

    unsigned long currentMs = millis();
    if ((currentMs - lastPidRotationMs) > settings.loopSeconds * 1000UL) {
      lastPidRotationMs = millis();
      rotateScreen();
    }
  }

  if (isDisplayPidsAuto) {

    bool isEngineStartedPrev = isEngineStarted;
    isEngineStarted = elm327Manager.getDataForPID(ENG_RPM, false) > 0;
    bool isEngineJustStopped = isEngineStartedPrev && !isEngineStarted;
    
    if (isEngineJustStopped) {
      // When engine just stopped, record the time
      msEngineStopped = millis();
    }

    if (isEngineStarted) {
      // Reset engine stopped time
      msEngineStopped = 0;
      hasEngineBeenStarted = true;
    }

    unsigned long egrErrorMs = settings.egrError.limit * 1000UL;
    if (settings.egrError.isEnabled && hasEngineBeenStarted && !isEngineStarted && millis() - msEngineStopped <= egrErrorMs) {
      // Engine just stopped, display EGR ERROR PID during flip-flop loop
      displayPid(EGRERROR);
      return;
    }

    if (settings.battery.isEnabled && (!isEngineStarted || millis() <= settings.battery.limit * 1000UL)) {
      // Engine not started, or the device has just been switched on
      displayPid(BATTERY_VOLTAGE);
      return;
    }

    if (settings.filter.isEnabled && elm327Manager.getDataForPID(DPF_DIRT_LEVEL, false) >= settings.filter.limit) {
      displayPid(DPF_DIRT_LEVEL);
      return;
    }

    // Written so that a temperature not read yet counts as cold
    if (settings.coldEngine.isEnabled && isEngineStarted &&
        !(elm327Manager.getDataForPID(ENG_COOLANT_TEMP, false) >= settings.coldEngine.limit)) {
      displayPid(ENG_COOLANT_TEMP);
      return;
    }

    // Else display the last manually selected screen without prefetching next PID
    displayCurrentScreen(false);
    return;
  }

  displayCurrentScreen(true);
}

void restartInSetup() {

  DBG_PRINTLN("Restarting in setup mode...");
  preferences.putBool(PREF_START_SETUP, true);
  ESP.restart();
}

// Restarts in setup mode when the button is held down long enough, and says so on the display meanwhile. It returns
// false if there is nothing to show. Called by the task that is drawing: while the dongle is being searched loop() is
// blocked for many seconds, and that is when the setup may be needed to correct the name of the dongle
bool displaySetupHold() {

  unsigned long currentMs = millis();
  if (digitalRead(BUTTON_MAIN) == HIGH) {
    buttonDownSinceMs = 0;
    return false;
  }
  if (buttonDownSinceMs == 0) {
    buttonDownSinceMs = currentMs;
  }

  unsigned long heldMs = currentMs - buttonDownSinceMs;
  if (heldMs >= SETUP_HOLD_MS) {
    restartInSetup();
  }
  if (heldMs < SETUP_HOLD_NOTICE_MS) {
    return false;
  }
  screens.setupHold((float)(heldMs - SETUP_HOLD_NOTICE_MS) / (SETUP_HOLD_MS - SETUP_HOLD_NOTICE_MS));
  return true;
}

void taskReadDataFromELM327Func( void * parameter) {

  unsigned long lastLoopMillis = 0;
  unsigned long currentMillis = 0;

  for(;;) {

    currentMillis = millis();
 
    if ((currentMillis - lastLoopMillis) < READ_ELM327_DATA_DELAY) {

      DBG_PRINTLN("taskReadDataFromELM327Func() is skipping for delay...");
      continue;
    }

    elm327Manager.readAllData();

    if (elm327Manager.isDtcReadDue()) {
      elm327Manager.readDTCCodes();
    }

    lastLoopMillis = millis();
  }
}

void startReadDataFromELM327Async() {

  if (taskReadDataFromELM327 != NULL) {
    DBG_PRINTLN("Task taskReadDataFromELM327 already running? Skipping start...");
    return;
  }

  DBG_PRINTLN("Starting task taskReadDataFromELM327...");

  xTaskCreatePinnedToCore(
      taskReadDataFromELM327Func, /* Function to implement the task */
      "taskReadDataFromELM327", /* Name of the task */
      10000,  /* Stack size in words */
      NULL,  /* Task input parameter */
      0,  /* Priority of the task */
      &taskReadDataFromELM327,  /* Task handle. */
      0); /* Core where the task should run */

  DBG_PRINTLN("Started task taskReadDataFromELM327!");
}

void stopReadDataFromELM327Async() {

  if (taskReadDataFromELM327 != NULL) {

    DBG_PRINTLN("Stopping task taskReadDataFromELM327...");
    vTaskDelete(taskReadDataFromELM327);
    taskReadDataFromELM327 = NULL;
    DBG_PRINTLN("Stopped task taskReadDataFromELM327!");

    return;
  }

  DBG_PRINTLN("Task taskReadDataFromELM327 already stopped? Skipping stop...");
}

void taskLoadingAnimationFunc( void * parameter) {
  while (!isStoppingLoadingAnimation) {
    unsigned long currentMs = millis();
    if (displaySetupHold()) {
      // The connection goes on
    }
    else if (settings.hasSplash && currentMs < SPLASH_DURATION_MS + splashStartedMs) {
      screens.splash(currentMs - splashStartedMs);
    }
    else {
      screens.connecting();
    }
    delay(10);
  }
  while (true) {};
}

void startLoadingAnimationAsync() {

  if (taskLoadingAnimation != NULL) {
    DBG_PRINTLN("Task taskLoadingAnimation already running? Skipping start...");
    return;
  }

  DBG_PRINTLN("Starting task taskLoadingAnimation...");
  isStoppingLoadingAnimation = false;

  xTaskCreatePinnedToCore(
      taskLoadingAnimationFunc, /* Function to implement the task */
      "taskLoadingAnimation", /* Name of the task */
      10000,  /* Stack size in words */
      NULL,  /* Task input parameter */
      0,  /* Priority of the task */
      &taskLoadingAnimation,  /* Task handle. */
      0); /* Core where the task should run */

  DBG_PRINTLN("Started task taskLoadingAnimation!");
}

void stopLoadingAnimationAsync() {

  if (taskLoadingAnimation != NULL) {

    DBG_PRINTLN("Stopping task taskLoadingAnimation...");
    isStoppingLoadingAnimation = true;
    delay(1000);
    vTaskDelete(taskLoadingAnimation);
    taskLoadingAnimation = NULL;
    DBG_PRINTLN("Stopped task taskLoadingAnimation!");
    return;
  }

  DBG_PRINTLN("Task taskLoadingAnimation already stopped? Skipping stop...");
}

void handleButtonMainClick() {
  if (isTroubleCodesScreen(currentScreen)) {
    uint8_t dtcCount = elm327Manager.getDTCCount();
    if (dtcCount > 0 && currentDtcIndex < (uint8_t)(dtcCount - 1)) {
      currentDtcIndex++;
      return;
    }
    currentDtcIndex = 0;
  }
  setNextScreen();
}

void handleButtonDoubleClick() {
  setPrevScreen();
}

// Saved only when the button is released: if it is held until the setup, the mode has not to change
void handleButtonMainLongPressStart() {
  setCurrentScreen(currentScreen, false, !isDisplayPidsAuto, false);
}

void handleButtonMainLongPressStop() {
  savePreferences();
}

void setup()
{
    Serial.begin(115200);

    btnMain.setup(BUTTON_MAIN, INPUT_PULLUP, true);
    btnMain.attachClick(handleButtonMainClick);
    btnMain.attachDoubleClick(handleButtonDoubleClick);
    btnMain.attachLongPressStart(handleButtonMainLongPressStart);
    btnMain.attachLongPressStop(handleButtonMainLongPressStop);

    // Init NVS memory for preferences
    preferences.begin("OBD2CarMonitor", false);
    settings = loadSettings();
    loadPreferences();

    // Display init
    if (!screens.init()) {
      DBG_PRINTLN("Display not found");
    }

    if (preferences.getBool(PREF_START_SETUP)) {
      preferences.putBool(PREF_START_SETUP, false); // only once, whatever happens
      webSetup = new WebSetup(screens, elm327Manager, BUTTON_MAIN);
      webSetup->begin(settings);
      return;
    }

    regenerationMonitor.setResultDuration(settings.resultSeconds * 1000UL);
    for (int i = 0; i < settings.screenCount; i++) {
      const ScreenSettings& screen = settings.screens[i];
      if (screen.layout == Layout::S2 && chartHistories[screen.pids[0]] == NULL) {
        chartHistories[screen.pids[0]] = new ChartHistory();
      }
    }

    // Bluetooth init
    bluetoothManager.init(settings.adapterName);

    // Now and not in loop(), which first waits a few seconds for the Bluetooth connection
    splashStartedMs = millis();
    startLoadingAnimationAsync();
}

void loop() {

  if (webSetup != NULL) {
    webSetup->loop();
    return;
  }

  unsigned long currentMillis = millis();
  btnMain.tick();

  if (bluetoothManager.isConnected() && elm327Manager.isInitialized() && !isLoading && !displaySetupHold()) {
    displayData();
  }

  if ((currentMillis - lastEndLoop) < LOOP_DELAY) {

    DBG_PRINTLN("loop() is skipping for delay...");
    return;
  }

  if (!bluetoothManager.isConnected()) {

    isLoading = true;

    stopReadDataFromELM327Async();
    startLoadingAnimationAsync();

    // If BT is not connected, forse EML327 init
    elm327Manager.resetInitState();
  }

  bluetoothManager.checkOrConnect();
  
  if (bluetoothManager.isConnected()) {

    elm327Manager.checkOrInit(bluetoothManager.getBtSerial());

    if (elm327Manager.isInitialized()) {

      if (isLoading) {
        isLoading = false;
        stopLoadingAnimationAsync();
        startReadDataFromELM327Async();
      }
    }
  }
  
  lastEndLoop = millis();
}
