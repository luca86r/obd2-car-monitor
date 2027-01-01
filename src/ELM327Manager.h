#pragma once

#include "Arduino.h"
#include "ELMduino.h"
#include "BluetoothSerial.h"
#include "PidObj.h"

#define MANAGED_PIDS_COUNT 15

typedef enum { 
        BATTERY_VOLTAGE,
        COMMANDEDEGR,
        EGRERROR,
        MANIFOLDPRESSURE,
        DPF_DIRT_LEVEL,
        DPF_KMS_SINCE,
        DPF_REGEN_STATUS,
        ENG_COOLANT_TEMP,
        OIL_TEMP,
        CAT_TEMP_B1S1,
        CAT_TEMP_B1S2,
        CAT_TEMP_B2S1,
        CAT_TEMP_B2S2,
        ENG_LOAD,
        ENG_RPM
        } managed_pids;

class ELM327Manager {
	public:
		void checkOrInit(BluetoothSerial *btSerial);
                bool isInitialized();
                void resetInitState();

                String getNbRxStateString();

                const char* getNameForPID(managed_pids pid);
                float getDataForPID(managed_pids pid, bool prefetchNext);
                float getDataInBackgroundForPID(managed_pids pid);
                const char* getUnitForPID(managed_pids pid);
                float getMinForPID(managed_pids pid);
                float getMaxForPID(managed_pids pid);
                int getDecimalPointForPID(managed_pids pid);
                unsigned long getLastValueMsForPID(managed_pids pid);
                void readSoon(managed_pids pid);

                void readAllData();

                void readDTCCodes();
                uint8_t getDTCCount();
                const char* getDTCCode(int index);
                bool isDtcReadDue();

	private:
                ELM327 deviceELM327;
                BluetoothSerial *btSerial;

                bool isDeviceELM327Initialized = false;

                volatile uint8_t dtcCount = 0;
                char dtcCodes[DTC_MAX_CODES][DTC_CODE_LEN];
                unsigned long lastDtcReadMs = 0;
                unsigned long nextDtcReadDelayMs = 0; // 0: read as soon as possible

                unsigned long pidsLastGetDataMs[MANAGED_PIDS_COUNT] = {0};
                unsigned long pidsLastBackgroundGetMs[MANAGED_PIDS_COUNT] = {0};
                unsigned long pidsLastReadFromEmlMs[MANAGED_PIDS_COUNT] = {0};
                managed_pids currentReadingPid = BATTERY_VOLTAGE;
                bool isPidQueryPending = false; // sent, response not complete yet

                managed_pids nextPidToRead();
                bool isRecentlyGetData(managed_pids pid);
                bool isNeededInBackground(managed_pids pid);
                bool isTimeToReadFromEml(managed_pids pid);
                bool isNonBlockingReadCompleted(String pidName, float value);
                bool parseDTCCodes(const char* response);
                int32_t readRegenerationStatus();
                int32_t readKmsSinceDpf();
                int32_t readDpfDirtLevel();

                PidObj pidDefs[MANAGED_PIDS_COUNT] = {

                        //     id                   name            unit    decimal min     max   minReadDelayMs
                        PidObj(BATTERY_VOLTAGE,     "Battery",      "v",    2,      10,     15.5,   1000),
                        PidObj(COMMANDEDEGR,        "Cmd EGR",      "%",    2,      0,      100,       0),
                        PidObj(EGRERROR,            "EGR Error",    "%",    2,      -101,   101,       0),
                        PidObj(MANIFOLDPRESSURE,    "Manifold",     "bar",  2,      0,      1.6,       0),
                        PidObj(DPF_DIRT_LEVEL,      "DPF level",    "%",    0,      0,      100,   10000),
                        PidObj(DPF_KMS_SINCE,       "DPF last",     "km",   0,      0,      500,   10000),
                        PidObj(DPF_REGEN_STATUS,    "DPF Regen.",   "%",    0,      0,      100,    5000),
                        PidObj(ENG_COOLANT_TEMP,    "ECT",          "C",    0,      -20,    120,    1000),
                        PidObj(OIL_TEMP,            "Oil",          "C",    0,      -20,    120,    1000),
                        PidObj(CAT_TEMP_B1S1,       "B1 S1",        "C",    0,      -20,    800,    1000),
                        PidObj(CAT_TEMP_B1S2,       "B1 S2",        "C",    0,      -20,    800,    1000),
                        PidObj(CAT_TEMP_B2S1,       "B2 S1",        "C",    0,      -20,    800,    1000),
                        PidObj(CAT_TEMP_B2S2,       "B2 S2",        "C",    0,      -20,    800,    1000),
                        PidObj(ENG_LOAD,            "Load",         "%",    0,      0,      100,     500),
                        PidObj(ENG_RPM,             "RPM",          "",     0,      0,      6000,    500)
                };
                
};
