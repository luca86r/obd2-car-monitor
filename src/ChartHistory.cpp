#include "ChartHistory.h"

#include <Arduino.h>

ChartHistory::ChartHistory() {
  for (float& point : points) {
    point = NAN;
  }
}

void ChartHistory::push(float value) {
  points[next] = value;
  next = (next + 1) % POINTS;
}

void ChartHistory::add(float value, unsigned long nowMs) {
  unsigned long periods = (nowMs - lastMs) / PERIOD_MS;
  if (periods == 0) {
    return;
  }

  // Leave a hole for the time without values, for example while the connection was lost
  for (unsigned long i = 1; i < periods && i < POINTS; i++) {
    push(NAN);
  }
  push(value);
  lastMs += periods * PERIOD_MS;
}

void ChartHistory::copyTo(float* values) const {
  for (int i = 0; i < POINTS; i++) {
    values[i] = points[(next + i) % POINTS];
  }
}
