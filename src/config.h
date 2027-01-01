#pragma once


// The values called DEFAULT_ and the name of the adapter are the ones of a new device: after that they are changed from
// the setup page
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

// Delay between two reads of a PID that is needed only for its chart, on a screen not shown at the moment
const unsigned long BACKGROUND_READ_DELAY_MS = 450;

// Enable prefetch of PID's value
const bool PIDS_PREFETCH_ENABLED = false;

// Duration of the splash screen, shown while the connection is already starting
const unsigned long SPLASH_DURATION_MS = 2300;

const int DEFAULT_LOOP_SECONDS = 5; // of each screen

// Auto mode
const int DEFAULT_AUTO_BATTERY_SECONDS = 30;   // from the start
const int DEFAULT_AUTO_EGR_ERROR_SECONDS = 10; // after the engine stops
const int DEFAULT_AUTO_DPF_LEVEL = 80;         // in %
const int DEFAULT_AUTO_COOLANT_IS_COLD = 65;

// DPF regeneration
// How long the result stays on the display
const int DEFAULT_REGENERATION_RESULT_SECONDS = 15;
// Limit to wait for the last filter level and kilometers when it ends
const unsigned long REGENERATION_LAST_READ_MS = 3000;
// It is over if the engine has been off for this long
const unsigned long REGENERATION_ENGINE_OFF_MS = 3000;
// It is over if the car has not told its progress for this long, with the engine running
const unsigned long REGENERATION_NO_ANSWER_MS = 30000;
// From this progress on, in %, it is never reported as stopped
const float REGENERATION_ALMOST_DONE = 95;

// Setup mode
// How long to hold the button to enter, and from when the display says so
const unsigned long SETUP_HOLD_MS = 5000;
const unsigned long SETUP_HOLD_NOTICE_MS = 1800;
// It ends by itself if no phone is connected for this long
const unsigned long SETUP_IDLE_LIMIT_MS = 300000;

// Interval between DTC (Diagnostic Trouble Code) polling reads, in milliseconds (default: 5 minutes)
const unsigned long DTC_CHECK_INTERVAL_MS = 300000;

// Delay before trying again when a DTC read fails, in milliseconds
const unsigned long DTC_RETRY_INTERVAL_MS = 10000;
