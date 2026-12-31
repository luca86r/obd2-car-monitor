#include "PidObj.h"
#include "config.h"

PidObj::PidObj(int pidId, const char* name, const char* unit, int fDecimalPoint) :
    pidId(pidId),
    name(name),
    unit(unit),
    fDecimalPoint(fDecimalPoint)
{}

PidObj::PidObj(int pidId, const char* name, const char* unit, int fDecimalPoint, float fMinValue, float fMaxValue, long minReadDelayFromEmlMs) :
    pidId(pidId),
    name(name),
    unit(unit),
    fDecimalPoint(fDecimalPoint),
    fMinValue(fMinValue),
    fMaxValue(fMaxValue),
    minReadDelayFromEmlMs(minReadDelayFromEmlMs)
{}

int PidObj::getPidId() {
    return pidId;
}

const char* PidObj::getName() {
    return name;
}

const char* PidObj::getUnit() {
    return unit;
}

float PidObj::getFValue() {
    return fValue;
}

void PidObj::setFValue(float value) {
    DBG_PRINT("Set: ");
    DBG_PRINTLN(value);
    fValue = value;
    lastValueMs = millis();
    failedReads = 0;
}

unsigned long PidObj::getLastValueMs() {
    return lastValueMs;
}

// A single failed read is not enough to drop the last value: it would look like a stopped engine or like the end
// of a DPF regeneration
void PidObj::setReadFailed() {
    failedReads++;
    if (failedReads >= PID_MAX_FAILED_READS) {
        fValue = PID_NO_VALUE;
    }
}

int PidObj::getFDecimalPoint() {
    return fDecimalPoint;
}

float PidObj::getFMinValue() {
    return fMinValue;
}

float PidObj::getFMaxValue() {
    return fMaxValue;
}

long PidObj::getMinReadDelayFromEmlMs() {
    return minReadDelayFromEmlMs;
}