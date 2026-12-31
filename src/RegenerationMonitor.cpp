#include <Arduino.h>

#include "RegenerationMonitor.h"
#include "config.h"

static bool isReadSince(float value, unsigned long readMs, unsigned long sinceMs) {
  return !isnan(value) && (long)(readMs - sinceMs) >= 0;
}

RegenerationState RegenerationMonitor::update(const RegenerationReadings& readings, unsigned long nowMs) {

  bool isEngineOn = readings.rpm > 0;
  bool isInProgress = readings.progress > 0;

  if (isWaitingForEngine && (isEngineOn || !isInProgress)) {
    isWaitingForEngine = false;
  }
  if (isInProgress && !isWaitingForEngine && (state != RegenerationState::RUNNING || isEnding)) {
    if (state == RegenerationState::RUNNING) {
      isEnding = false; // it was not over
    }
    else {
      start(nowMs);
    }
  }

  if (state == RegenerationState::RUNNING) {

    if (isEnding) {
      bool isAllRead = isReadSince(readings.filterLevel, readings.filterLevelMs, endedMs) && isReadSince(readings.kms, readings.kmsMs, endedMs);
      if (isAllRead || nowMs - endedMs >= REGENERATION_LAST_READ_MS) {
        outcome = findOutcome(readings);
        state = RegenerationState::RESULT;
        isEnding = false;
        resultMs = nowMs;
      }
      return state;
    }

    // The values of the beginning, not the ones left from an earlier use of the display
    if (isnan(levelBefore) && isReadSince(readings.filterLevel, readings.filterLevelMs, startedMs)) {
      levelBefore = readings.filterLevel;
    }
    if (isnan(kmsBefore) && isReadSince(readings.kms, readings.kmsMs, startedMs)) {
      kmsBefore = readings.kms;
    }

    if (isInProgress) {
      progress = readings.progress;
      lastProgressMs = nowMs;
    }
    if (isEngineOn) {
      hasEngineRun = true;
      lastEngineOnMs = nowMs;
    }

    if (hasEngineRun && nowMs - lastEngineOnMs >= REGENERATION_ENGINE_OFF_MS) {
      end(true, nowMs);
    }
    else if (readings.progress <= 0 || nowMs - lastProgressMs >= REGENERATION_NO_ANSWER_MS) {
      end(!isEngineOn && hasEngineRun, nowMs);
    }
  }
  else if (state == RegenerationState::RESULT) {
    if (findOutcome(readings) == RegenerationOutcome::DONE) {
      outcome = RegenerationOutcome::DONE; // the kilometers may start again a little later than the end
    }
    if (nowMs - resultMs >= REGENERATION_RESULT_MS) {
      state = RegenerationState::IDLE;
    }
  }

  return state;
}

void RegenerationMonitor::start(unsigned long nowMs) {
  state = RegenerationState::RUNNING;
  isEnding = false;
  hasEngineRun = false;
  progress = 0;
  levelBefore = NAN;
  kmsBefore = NAN;
  startedMs = nowMs;
  lastProgressMs = nowMs;
}

void RegenerationMonitor::end(bool byEngine, unsigned long nowMs) {
  isEnding = true;
  isEndedByEngine = byEngine;
  isWaitingForEngine = byEngine;
  isLastReadRequested = true;
  endedMs = nowMs;
}

RegenerationOutcome RegenerationMonitor::findOutcome(const RegenerationReadings& readings) {

  bool areKmsKnown = !isnan(kmsBefore) && isReadSince(readings.kms, readings.kmsMs, endedMs);

  if (areKmsKnown && readings.kms < kmsBefore) {
    return RegenerationOutcome::DONE;
  }

  bool haveKmsGoneOn = areKmsKnown && kmsBefore > 0;
  if ((haveKmsGoneOn || isEndedByEngine) && progress < REGENERATION_ALMOST_DONE) {
    return RegenerationOutcome::STOPPED;
  }

  return RegenerationOutcome::UNKNOWN;
}

bool RegenerationMonitor::needsReadings() {
  return state != RegenerationState::IDLE || isWaitingForEngine;
}

bool RegenerationMonitor::takeLastReadRequest() {
  bool isRequested = isLastReadRequested;
  isLastReadRequested = false;
  return isRequested;
}

float RegenerationMonitor::getProgress() {
  return progress;
}

unsigned long RegenerationMonitor::getElapsedMs(unsigned long nowMs) {
  return nowMs - startedMs;
}

RegenerationOutcome RegenerationMonitor::getOutcome() {
  return outcome;
}

float RegenerationMonitor::getLevelBefore() {
  return levelBefore;
}

int RegenerationMonitor::getMinutes() {
  return (endedMs - startedMs + 30000) / 60000;
}

float RegenerationMonitor::getResultTimeLeft(unsigned long nowMs) {
  return 1 - (float)(nowMs - resultMs) / REGENERATION_RESULT_MS;
}
