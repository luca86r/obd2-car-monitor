
const char * const OBD_BT_DEVICE_NAME = "vLinker MC-Android";

// #define DEBUG_MODE  // Uncomment to enable serial debug output

#ifdef DEBUG_MODE
  #define DBG_PRINT(x)    Serial.print(x)
  #define DBG_PRINTLN(x)  Serial.println(x)
  #define DBG_PRINTF(...) Serial.printf(__VA_ARGS__)
  #define DBG_CALL(x)     (x)
#else
  #define DBG_PRINT(x)
  #define DBG_PRINTLN(x)
  #define DBG_PRINTF(...)
  #define DBG_CALL(x)
#endif

// loop(), delay in ms
const unsigned long LOOP_DELAY = 300;

// delay between reading data from EML327Manager (in ms)
const unsigned long READ_ELM327_DATA_DELAY = 0;

// Read PID data if it was getted in the last X ms
const unsigned long READ_ELM327_DATA_GET_LIMIT_MS = 5000;

// Consecutive failed reads after which a PID has no value
const int PID_MAX_FAILED_READS = 2;

// Enable prefetch of PID's value
const bool PIDS_PREFETCH_ENABLED = false;

// Duration of the splash screen, shown while the connection is already starting
const unsigned long SPLASH_DURATION_MS = 2300;

const unsigned int DISPLAY_PIDS_ROTATION_DELAY = 5000;

// Auto mode
const unsigned long AUTO_DISPLAY_BATTERY_ON_START_FOR_MILLIS = 30000;
const unsigned long AUTO_DISPLAY_EGR_ERROR_FLIP_FLOP_ON_ENGINE_STOP_FOR_MILLIS = 10000;
const float AUTO_DISPLAY_DPF_DIRT_LEVEL_THRESHOLD = 80.0; // in %
const unsigned long ENGINE_COOLANT_IS_COLD_THRESHOLD = 65;

// DPF regeneration
// How long the result stays on the display
const unsigned long REGENERATION_RESULT_MS = 15000;
// Limit to wait for the last filter level and kilometers when it ends
const unsigned long REGENERATION_LAST_READ_MS = 3000;
// It is over if the engine has been off for this long
const unsigned long REGENERATION_ENGINE_OFF_MS = 3000;
// It is over if the car has not told its progress for this long, with the engine running
const unsigned long REGENERATION_NO_ANSWER_MS = 30000;
// From this progress on, in %, it is never reported as stopped
const float REGENERATION_ALMOST_DONE = 95;

// Interval between DTC (Diagnostic Trouble Code) polling reads, in milliseconds (default: 5 minutes)
const unsigned long DTC_CHECK_INTERVAL_MS = 300000;

// Delay before trying again when a DTC read fails, in milliseconds
const unsigned long DTC_RETRY_INTERVAL_MS = 10000;
