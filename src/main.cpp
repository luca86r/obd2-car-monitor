#include "Preferences.h"
#include "config.h"
#include "BluetoothManager.h"
#include "ELM327Manager.h"
#include "RegenerationMonitor.h"
#include "Screens.h"
#include "OneButton.h"

// === Preferences ===
Preferences preferences;
#define PREF_CURRENT_SHOWED_PID "ShowedPid"
#define PREF_DISPLAY_PIDS_ROTATING "PidsRotating"
#define PREF_DISPLAY_PIDS_AUTO "PidsAuto"

// === Bluetooth ===
BluetoothManager bluetoothManager;

// === ELM327 ===
ELM327Manager elm327Manager;

// === Display ===
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Screens screens(display);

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
managed_pids currentShowedPid = BATTERY_VOLTAGE;
uint8_t currentDtcIndex = 0;
bool isDisplayPidsRotating = false;
unsigned long lastPidRotationMs = 0;
bool isDisplayPidsAuto = false;
bool isEngineStarted = false;
bool hasEngineBeenStarted = false;
unsigned long msEngineStopped = 0;
OneButton btnMain;

// === Hardware ===
#define BUTTON_MAIN  13

void savePreferences() {
  preferences.putInt(PREF_CURRENT_SHOWED_PID, currentShowedPid);
  preferences.putBool(PREF_DISPLAY_PIDS_ROTATING, isDisplayPidsRotating);
  preferences.putBool(PREF_DISPLAY_PIDS_AUTO, isDisplayPidsAuto);
}

void setCurrentPidSettings(managed_pids pid, bool pidsRotating, bool pidsAuto, bool savePreference) {
  currentShowedPid = pid;
  isDisplayPidsRotating = pidsRotating;
  isDisplayPidsAuto = pidsAuto;

  if (savePreference) {
    savePreferences();
  }
}

void loadPreferences() {
  int savedPid = preferences.getInt(PREF_CURRENT_SHOWED_PID);
  bool isValid = savedPid >= 0 && savedPid <= MANAGED_PIDS_COUNT; // MANAGED_PIDS_COUNT is the DTC screen
  managed_pids pid = isValid ? (managed_pids)savedPid : BATTERY_VOLTAGE;
  bool pidsRotating = preferences.getBool(PREF_DISPLAY_PIDS_ROTATING);
  bool pidsAuto = preferences.getBool(PREF_DISPLAY_PIDS_AUTO);

  setCurrentPidSettings(pid, pidsRotating, pidsAuto, false);
}

bool isLastPid(managed_pids pid) {
  return (int)pid == MANAGED_PIDS_COUNT;
}

void setPrevPid() {

  int i = (int) currentShowedPid;

  if (i == MANAGED_PIDS_COUNT || i == 0) {
    i = MANAGED_PIDS_COUNT - 1;
  }
  else {
    i = i - 1;
  }

  setCurrentPidSettings((managed_pids)i, isDisplayPidsRotating, isDisplayPidsAuto, true);

  // PID CAT_TEMP_B1S2, CAT_TEMP_B2S1 and CAT_TEMP_B2S2 are grouped with CAT_TEMP_B1S1; skipping..
  if (i == CAT_TEMP_B1S2 || i == CAT_TEMP_B2S1 || i == CAT_TEMP_B2S2) {
    setPrevPid();
  }
}

// enableRotationAtTheEnd is true for the button, false for the automatic rotation. Only the button saves the
// preferences: the rotation would write to flash every few seconds
void setNextPid(bool enableRotationAtTheEnd) {

  bool increase = true;
  bool rotate = isDisplayPidsRotating;
  if (enableRotationAtTheEnd) {
    if (isLastPid(currentShowedPid) && !isDisplayPidsRotating) { // Last PID and is not rotating

      // Enable rotation
      rotate = true;

      // Don't increase PID index
      increase = false;

      // Prevent immediatly rotation on next loop
      lastPidRotationMs = millis();
    }
    else {
      rotate = false;
    }
  }

  int i = (int) currentShowedPid;

  if (increase) {
    i = (abs(i + 1)) % (MANAGED_PIDS_COUNT + 1);
  }

  setCurrentPidSettings((managed_pids)i, rotate, false, enableRotationAtTheEnd);

  // PID CAT_TEMP_B1S2, CAT_TEMP_B2S1 and CAT_TEMP_B2S2 are grouped with CAT_TEMP_B1S1; skipping..
  if (i == CAT_TEMP_B1S2 || i == CAT_TEMP_B2S1 || i == CAT_TEMP_B2S2) {
    setNextPid(enableRotationAtTheEnd);
  }
}

void toggleDisplayPidsAuto() {

  setCurrentPidSettings(currentShowedPid, false, !isDisplayPidsAuto, true);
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

void displayDataForPid(managed_pids pid, bool prefetchNext) {

  if (pid == CAT_TEMP_B1S1 || pid == CAT_TEMP_B1S2 || 
      pid == CAT_TEMP_B2S1 || pid == CAT_TEMP_B2S2) {

    ScreenValue values[] = {getScreenValue(CAT_TEMP_B1S1, true), getScreenValue(CAT_TEMP_B1S2, true),
                            getScreenValue(CAT_TEMP_B2S1, true), getScreenValue(CAT_TEMP_B2S2, true)};
    screens.fourValues(values, getScreenStatus());
  }
  else if (pid == MANIFOLDPRESSURE || pid == ENG_RPM) {
    screens.arc(getScreenValue(pid, prefetchNext), getScreenStatus());
  }
  else {
    screens.number(getScreenValue(pid, prefetchNext), getScreenStatus());
  }
}

void displayDataForCurrentPid(bool prefetchNext) {

  if ((int)currentShowedPid == MANAGED_PIDS_COUNT) {
    uint8_t dtcCount = elm327Manager.getDTCCount();
    if (dtcCount > 0 && currentDtcIndex >= dtcCount) {
      currentDtcIndex = 0;
    }
    if (dtcCount > 0) {
      screens.troubleCode(elm327Manager.getDTCCode(currentDtcIndex), currentDtcIndex, dtcCount, getScreenStatus());
    }
    else {
      screens.noTroubleCodes(getScreenStatus());
    }
    return;
  }

  displayDataForPid(currentShowedPid, prefetchNext);
}

void displayDataForCurrentPid() {

  displayDataForCurrentPid(true);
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

  if (displayRegeneration()) {
    return;
  }

  if (isDisplayPidsRotating) {

    unsigned long currentMs = millis();
    if ((currentMs - lastPidRotationMs) > DISPLAY_PIDS_ROTATION_DELAY) {
      lastPidRotationMs = millis();
      setNextPid(false);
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

    if (hasEngineBeenStarted && !isEngineStarted && millis() - msEngineStopped <= AUTO_DISPLAY_EGR_ERROR_FLIP_FLOP_ON_ENGINE_STOP_FOR_MILLIS) {
      // Engine just stopped, display EGR ERROR PID during flip-flop loop
      displayDataForPid(EGRERROR, false);
      return;
    }
    
    if (!isEngineStarted || millis() <= AUTO_DISPLAY_BATTERY_ON_START_FOR_MILLIS) {

      // On engine not started or system uptime is less than 30 seconds, display battery PID
      displayDataForPid(BATTERY_VOLTAGE, false);
      return;
    }

    float dpfDirtLevel = elm327Manager.getDataForPID(DPF_DIRT_LEVEL, false);
    if (dpfDirtLevel >= AUTO_DISPLAY_DPF_DIRT_LEVEL_THRESHOLD) {
      // On DPF dirt level greater than threshold, display DPF_DIRT_LEVEL PID
      displayDataForPid(DPF_DIRT_LEVEL, false);
      return;
    }

    // Written so that a temperature not read yet counts as cold
    bool isCoolantCold = !(elm327Manager.getDataForPID(ENG_COOLANT_TEMP, false) >= ENGINE_COOLANT_IS_COLD_THRESHOLD);
    if (isEngineStarted && millis() > AUTO_DISPLAY_BATTERY_ON_START_FOR_MILLIS && isCoolantCold) {
      
      // On engine started and system uptime is greater than 30 seconds and engine coolant is cold, display ENG_COOLANT_TEMP PID
      displayDataForPid(ENG_COOLANT_TEMP, false);
      return;
    }
    
    // Else display "currentPid" (= last manually selected PID) without prefetching next PID
    displayDataForCurrentPid(false);
    return;
  }
  
  displayDataForCurrentPid();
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
    if (currentMs < SPLASH_DURATION_MS + splashStartedMs) {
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
  if ((int)currentShowedPid == MANAGED_PIDS_COUNT) {
    uint8_t dtcCount = elm327Manager.getDTCCount();
    if (dtcCount > 0 && currentDtcIndex < (uint8_t)(dtcCount - 1)) {
      currentDtcIndex++;
    } else {
      currentDtcIndex = 0;
      setNextPid(true);
    }
  } else {
    setNextPid(true);
  }
}

void handleButtonDoubleClick() {
  setPrevPid();
}

void handleButtonMainLongPressStart() {
  toggleDisplayPidsAuto();
}

void setup()
{
    Serial.begin(115200);

    // Bluetooth init
    bluetoothManager.init();

    // Display init
    if (!screens.init()) {
      DBG_PRINTLN("Display not found");
    }

    // Now and not in loop(), which first waits a few seconds for the Bluetooth connection
    splashStartedMs = millis();
    startLoadingAnimationAsync();

    // Init NVS memory for preferences
    preferences.begin("OBD2CarMonitor", false);
    loadPreferences();

    btnMain.setup(BUTTON_MAIN, INPUT_PULLUP, true);
    btnMain.attachClick(handleButtonMainClick);
    btnMain.attachDoubleClick(handleButtonDoubleClick);
    btnMain.attachLongPressStart(handleButtonMainLongPressStart);
}

void loop() {

  unsigned long currentMillis = millis();
  btnMain.tick();

  if (bluetoothManager.isConnected() && elm327Manager.isInitialized() && !isLoading) {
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