#pragma once

#include <Arduino.h>

// Not a number, so it is different from any real reading. Check it with isnan(), never with ==
#define PID_NO_VALUE NAN

class PidObj {
	public:

        PidObj(int pidId, const char* name, const char* unit, int fDecimalPoint);
        PidObj(int pidId, const char* name, const char* unit, int fDecimalPoint, float fMinValue, float fMaxValue, long minReadDelayFromEmlMs);

        int getPidId();
        const char* getName();
        const char* getUnit();
        float getFValue();
        void setFValue(float value);
        void setReadFailed();
        unsigned long getLastValueMs();
        int getFDecimalPoint();
        float getFMinValue();
        float getFMaxValue();
        long getMinReadDelayFromEmlMs();

    private:
        // ID of the PID
        int pidId = -1;

        // Name of the PID
        const char* name;

        // Unit of the float value of the PID
        const char* unit;

        // Float value of the PID (volatile: written by ELM327 task, read by main loop)
        volatile float fValue = PID_NO_VALUE;

        // When the value was read (volatile for the same reason)
        volatile unsigned long lastValueMs = 0;

        // Reads failed since the last good one
        int failedReads = 0;

        // Decimal point of the float value of the PID
        int fDecimalPoint = 0;

        // Min value of the float value of the PID
        float fMinValue = -1;
        
        // Max value of the float value of the PID
        float fMaxValue = -1;

        // Min delay between two reading of this PID from EML
        long minReadDelayFromEmlMs = 1000;
};
