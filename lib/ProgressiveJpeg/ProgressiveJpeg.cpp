#include "ProgressiveJpeg.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace {
constexpr uint8_t kZigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                                 41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                                 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
constexpr int kEnd = 0xD9, kFrame = 0xC2, kScan = 0xDA;
constexpr bool isRestart(int marker) { return marker >= 0xD0 && marker <= 0xD7; }
}  // namespace

int ProgressiveJpeg::byte() {
  if (inputAt_ == inputEnd_) {
    inputAt_ = 0;
    inputEnd_ = ended_ ? 0 : std::max(0, read_(readContext_, input_, kInput));
    if (!inputEnd_) {
      ended_ = true;
      return -1;
    }
  }
  return input_[inputAt_++];
}

int ProgressiveJpeg::word() {
  const int high = byte(), low = byte();
  return high < 0 || low < 0 ? -1 : high << 8 | low;
}

// Also passes over the data of a scan, where 0xFF is always followed by 0 or a restart marker.
int ProgressiveJpeg::nextMarker() {
  int value = marker_;
  marker_ = 0;
  if (value && !isRestart(value)) return value;
  while ((value = byte()) >= 0) {
    if (value != 0xFF) continue;
    while ((value = byte()) == 0xFF) {
    }
    if (value > 0 && !isRestart(value)) return value;
  }
  return kEnd;
}

bool ProgressiveJpeg::skip(int length) {
  while (length-- > 0)
    if (byte() < 0) return false;
  return true;
}

bool ProgressiveJpeg::readQuant(int length) {
  while (length > 0) {
    const int info = byte();
    if (info < 0 || (info & 15) > 3 || info >> 4 > 1) return false;
    const bool wide = info >> 4;
    for (int n = 0; n < 64; ++n) {
      const int value = wide ? word() : byte();
      if (value < 0) return false;
      quant_[info & 15][n] = uint16_t(value);
    }
    length -= wide ? 129 : 65;
  }
  return length == 0;
}

bool ProgressiveJpeg::readHuffman(int length) {
  while (length > 0) {
    const int info = byte();
    if (info < 0 || (info & 15) > 3 || info >> 4 > 1) return false;
    Huffman& table = info >> 4 ? ac_[info & 15] : dc_[info & 15];
    table = {};
    uint8_t counts[17] = {};
    int total = 0;
    for (int n = 1; n <= 16; ++n) {
      const int count = byte();
      if (count < 0) return false;
      counts[n] = uint8_t(count);
      total += count;
    }
    if (total > 256) return false;
    for (int n = 0; n < total; ++n) {
      const int value = byte();
      if (value < 0) return false;
      table.symbols[n] = uint8_t(value);
    }
    int code = 0, at = 0;
    for (int size = 1; size <= 16; ++size) {
      table.offset[size] = at - code;
      for (int n = 0; n < counts[size]; ++n, ++code, ++at) {
        if (code >= 1 << size) return false;
        if (size > 8) continue;
        const int first = code << (8 - size);
        for (int fill = 0; fill < 1 << (8 - size); ++fill)
          table.fast[first + fill] = uint16_t(size << 8 | table.symbols[at]);
      }
      table.maxCode[size] = code;  // First code that is too large for this size
      code <<= 1;
    }
    table.ready = true;
    length -= 17 + total;
  }
  return length == 0;
}
