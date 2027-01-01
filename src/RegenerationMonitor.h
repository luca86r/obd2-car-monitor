#pragma once

// What the car says about the regeneration. NAN: not known
struct RegenerationReadings {
  float progress; // %, 0 when it is not running
  float rpm;
  float filterLevel; // %
  unsigned long filterLevelMs; // when it was read
  float kms; // since the last regeneration
  unsigned long kmsMs;
};

enum class RegenerationState {
  IDLE,
  RUNNING,
  RESULT
};

enum class RegenerationOutcome {
  DONE,
  STOPPED,
  UNKNOWN
};

// Follows a DPF regeneration and works out how it ended. The car only says that the progress went back to zero:
// the regeneration was completed if the kilometers since the last one started again, and it was stopped if they
// did not or if the engine was switched off.
class RegenerationMonitor {
  public:
    void setResultDuration(unsigned long ms) { resultDurationMs = ms; }
    RegenerationState update(const RegenerationReadings& readings, unsigned long nowMs);

    // True if update() needs all the readings and not only the progress
    bool needsReadings();
    // True once, when the last filter level and kilometers have to be read without waiting for their usual delay
    bool takeLastReadRequest();

    float getProgress(); // the last one above zero
    unsigned long getElapsedMs(unsigned long nowMs);
    RegenerationOutcome getOutcome();
    float getLevelBefore();
    int getMinutes();
    float getResultTimeLeft(unsigned long nowMs); // from 1 to 0

  private:
    RegenerationState state = RegenerationState::IDLE;
    RegenerationOutcome outcome = RegenerationOutcome::UNKNOWN;
    bool isEnding = false; // waiting for the last readings
    bool isEndedByEngine = false;
    bool isWaitingForEngine = false; // the car may still tell a progress for a while with the engine off
    bool isLastReadRequested = false;
    bool hasEngineRun = false;

    unsigned long resultDurationMs = 0;
    float progress = 0;
    float levelBefore = 0;
    float kmsBefore = 0;
    unsigned long startedMs = 0;
    unsigned long endedMs = 0;
    unsigned long resultMs = 0;
    unsigned long lastProgressMs = 0;
    unsigned long lastEngineOnMs = 0;

    void start(unsigned long nowMs);
    void end(bool byEngine, unsigned long nowMs);
    RegenerationOutcome findOutcome(const RegenerationReadings& readings);
};
