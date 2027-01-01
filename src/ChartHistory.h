#pragma once

// The values of the last minute, for the chart
class ChartHistory {
  public:
    static const int POINTS = 128; // one for each column of the display
    static const unsigned long PERIOD_MS = 60000 / POINTS;

    ChartHistory();
    void add(float value, unsigned long nowMs); // keeps one value for each period
    void copyTo(float* values) const;           // oldest first, NAN where there is none

  private:
    float points[POINTS];
    int next = 0; // the oldest one
    unsigned long lastMs = 0;

    void push(float value);
};
