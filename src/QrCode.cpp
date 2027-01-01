#include "QrCode.h"

#include <Arduino.h>

// Product in the field of the Reed-Solomon code
static uint8_t multiply(uint8_t a, uint8_t b) {
  uint8_t result = 0;
  for (; b > 0; b >>= 1) {
    if (b & 1) {
      result ^= a;
    }
    a = (a << 1) ^ (a & 0x80 ? 0x1D : 0);
  }
  return result;
}

static void addCheckBytes(uint8_t* bytes, int dataCount, int checkCount) {
  uint8_t divisor[32] = {1}; // highest power first
  uint8_t root = 1;
  for (int i = 0; i < checkCount; i++) {
    for (int j = i + 1; j > 0; j--) {
      divisor[j] ^= multiply(divisor[j - 1], root);
    }
    root = multiply(root, 2);
  }

  uint8_t* check = bytes + dataCount;
  memset(check, 0, checkCount);
  for (int i = 0; i < dataCount; i++) {
    uint8_t factor = bytes[i] ^ check[0];
    memmove(check, check + 1, checkCount - 1);
    check[checkCount - 1] = 0;
    for (int j = 0; j < checkCount; j++) {
      check[j] ^= multiply(divisor[j + 1], factor);
    }
  }
}

QrCode::QrCode(const char* text) {
  int length = strlen(text) < MAX_LENGTH ? strlen(text) : MAX_LENGTH;

  // 4 bits for the type of data, 8 for the length, the text, 4 bits to end; then filling
  uint8_t bytes[DATA_BYTES + CHECK_BYTES] = {};
  bytes[0] = 0x40 | length >> 4;
  bytes[1] = length << 4;
  for (int i = 0; i < length; i++) {
    bytes[i + 1] |= (uint8_t)text[i] >> 4;
    bytes[i + 2] = (uint8_t)text[i] << 4;
  }
  for (int i = length + 2; i < DATA_BYTES; i++) {
    bytes[i] = (i - length) % 2 == 0 ? 0xEC : 0x11;
  }
  addCheckBytes(bytes, DATA_BYTES, CHECK_BYTES);

  drawPatterns();
  drawData(bytes);
}

void QrCode::set(int x, int y, bool isDark) {
  if (x >= 0 && y >= 0 && x < SIZE && y < SIZE) {
    modules[y][x] = RESERVED | isDark;
  }
}

void QrCode::drawPatterns() {
  // The three large squares in the corners, with their empty border
  const int corners[3][2] = {{3, 3}, {SIZE - 4, 3}, {3, SIZE - 4}};
  for (const int* corner : corners) {
    for (int y = -4; y <= 4; y++) {
      for (int x = -4; x <= 4; x++) {
        int distance = max(abs(x), abs(y));
        set(corner[0] + x, corner[1] + y, distance != 2 && distance != 4);
      }
    }
  }
  // The small one
  for (int y = -2; y <= 2; y++) {
    for (int x = -2; x <= 2; x++) {
      set(SIZE - 7 + x, SIZE - 7 + y, max(abs(x), abs(y)) != 1);
    }
  }
  for (int i = 8; i < SIZE - 8; i++) {
    set(i, 6, i % 2 == 0);
    set(6, i, i % 2 == 0);
  }

  // Error correction level L and mask 0, written twice
  const int format = 0x77C4;
  for (int i = 0; i < 15; i++) {
    bool isDark = format >> i & 1;
    if (i < 8) {
      set(8, i < 6 ? i : i + 1, isDark);
      set(SIZE - 1 - i, 8, isDark);
    }
    else {
      set(i == 8 ? 7 : 14 - i, 8, isDark);
      set(8, SIZE - 15 + i, isDark);
    }
  }
  set(8, SIZE - 8, true);
}

// In columns two modules wide, from the right, going up and down in turn
void QrCode::drawData(const uint8_t* bytes) {
  int bit = 0;
  bool isGoingUp = true;
  for (int right = SIZE - 1; right > 0; right -= 2) {
    if (right == 6) {
      right--; // the column of the dotted line
    }
    for (int i = 0; i < SIZE; i++) {
      int y = isGoingUp ? SIZE - 1 - i : i;
      for (int x = right; x > right - 2; x--) {
        if (modules[y][x] & RESERVED) {
          continue;
        }
        bool isSet = bit < (DATA_BYTES + CHECK_BYTES) * 8 && (bytes[bit / 8] >> (7 - bit % 8) & 1);
        bit++;
        modules[y][x] = isSet != ((x + y) % 2 == 0); // mask 0
      }
    }
    isGoingUp = !isGoingUp;
  }
}
