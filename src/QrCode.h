#pragma once

// QR code of a short text: version 3, error correction level L
class QrCode {
  public:
    static const int SIZE = 29;
    static const int MAX_LENGTH = 53;

    QrCode(const char* text); // a longer text is cut
    bool isDark(int x, int y) const { return modules[y][x] & 1; }

  private:
    static const int DATA_BYTES = 55;
    static const int CHECK_BYTES = 15;
    static const unsigned char RESERVED = 2; // not available for the data

    unsigned char modules[SIZE][SIZE] = {};

    void set(int x, int y, bool isDark);
    void drawPatterns();
    void drawData(const unsigned char* bytes);
};
