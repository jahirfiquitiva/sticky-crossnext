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

bool ProgressiveJpeg::readFrame(int length) {
  const int precision = byte();
  height_ = word();
  width_ = word();
  componentCount_ = byte();
  if (precision != 8 || width_ <= 0 || height_ <= 0 || (componentCount_ != 1 && componentCount_ != 3) ||
      length != 6 + 3 * componentCount_)
    return false;
  for (int n = 0; n < componentCount_; ++n) {
    auto& part = components_[n];
    const int id = byte(), sampling = byte(), quant = byte();
    if (quant < 0 || quant > 3) return false;
    part = {uint8_t(id), uint8_t(sampling >> 4), uint8_t(sampling & 15), uint8_t(quant), 0, 0};
    if (part.h < 1 || part.h > 4 || part.v < 1 || part.v > 4) return false;
    maxH_ = std::max<int>(maxH_, part.h);
    maxV_ = std::max<int>(maxV_, part.v);
  }
  // Brightness is the first component. Files that store it smaller than the color are not in use.
  if (components_[0].h != maxH_ || components_[0].v != maxV_) return false;
  mcusWide_ = (width_ + 8 * maxH_ - 1) / (8 * maxH_);
  mcusHigh_ = (height_ + 8 * maxV_ - 1) / (8 * maxV_);
  components_[0].blocksWide = int16_t((width_ + 7) / 8);
  components_[0].blocksHigh = int16_t((height_ + 7) / 8);
  stride_ = mcusWide_ * maxH_;
  return true;
}

// Reads tables until the frame (while opening), a scan or the end of the file.
bool ProgressiveJpeg::readHeaders(int& marker) {
  while (true) {
    marker = nextMarker();
    if (marker == kEnd) return true;
    if (marker == 0xD8 || marker == 0x01) continue;
    if (marker == kScan) return width_ > 0;
    const int length = word() - 2;
    if (length < 0) return false;
    if (marker == kFrame) return !width_ && readFrame(length);
    if (marker == 0xDB) {
      if (!readQuant(length)) return false;
    } else if (marker == 0xC4) {
      if (!readHuffman(length)) return false;
    } else if (marker == 0xDD) {
      restartInterval_ = word();
      if (length != 2 || restartInterval_ < 0) return false;
    } else if (marker >= 0xC0 && marker <= 0xCF) {
      return false;
    } else if (!skip(length)) {
      return false;
    }
  }
}

bool ProgressiveJpeg::open(ReadFn read, void* context) {
  read_ = read;
  readContext_ = context;
  if (byte() != 0xFF || byte() != 0xD8) return false;
  int marker = 0;
  return readHeaders(marker) && marker == kFrame;
}

size_t ProgressiveJpeg::memoryFor(int k) const {
  const size_t blocks = size_t(stride_) * mcusHigh_ * maxV_;
  return blocks * (sizeof(uint64_t) + size_t(k) * k * sizeof(int16_t)) + size_t(stride_) * k * k;
}

bool ProgressiveJpeg::readScan(Scan& scan) {
  const int length = word();
  scan = {};
  scan.count = uint8_t(byte());
  if (scan.count < 1 || scan.count > componentCount_ || length != 6 + 2 * scan.count) return false;
  for (int n = 0; n < scan.count; ++n) {
    const int id = byte(), tables = byte();
    int found = 0;
    while (found < componentCount_ && components_[found].id != id) ++found;
    if (found == componentCount_ || tables < 0 || tables >> 4 > 3 || (tables & 15) > 3) return false;
    scan.component[n] = uint8_t(found);
    scan.dc[n] = uint8_t(tables >> 4);
    scan.ac = uint8_t(tables & 15);
  }
  const int first = byte(), last = byte(), shift = byte();
  if (shift < 0 || first > last || last > 63 || (first == 0) != (last == 0) || (first && scan.count != 1) ||
      (shift & 15) > 13)
    return false;
  scan.first = uint8_t(first);
  scan.last = uint8_t(last);
  scan.high = uint8_t(shift >> 4);
  scan.low = uint8_t(shift & 15);
  return true;
}

// The end of a scan reads as zeros, which is what a complete file never needs.
void ProgressiveJpeg::fillBits() {
  while (bitCount_ <= 24) {
    int value = 0;
    if (!marker_) {
      value = byte();
      if (value == 0xFF) {
        int next = byte();
        while (next == 0xFF) next = byte();
        if (next) {
          marker_ = next < 0 ? kEnd : next;
          value = 0;
        }
      } else if (value < 0) {
        marker_ = kEnd;
        value = 0;
      }
    }
    bitBuffer_ |= uint32_t(value) << (24 - bitCount_);
    bitCount_ += 8;
  }
}

int ProgressiveJpeg::bits(int count) {
  if (!count) return 0;
  if (bitCount_ < count) fillBits();
  const int value = int(bitBuffer_ >> (32 - count));
  bitBuffer_ <<= count;
  bitCount_ -= count;
  return value;
}

int ProgressiveJpeg::extended(int count) {
  const int value = bits(count);
  return count && value < 1 << (count - 1) ? value - (1 << count) + 1 : value;
}

int ProgressiveJpeg::symbol(const Huffman& table) {
  if (bitCount_ < 16) fillBits();
  const uint16_t fast = table.fast[bitBuffer_ >> 24];
  if (fast) {
    bitBuffer_ <<= fast >> 8;
    bitCount_ -= fast >> 8;
    return fast & 255;
  }
  for (int size = 9; size <= 16; ++size) {
    const int code = int(bitBuffer_ >> (32 - size));
    if (code >= table.maxCode[size]) continue;
    bitBuffer_ <<= size;
    bitCount_ -= size;
    return table.symbols[(table.offset[size] + code) & 255];
  }
  failed_ = true;
  return 0;
}

bool ProgressiveJpeg::restart() {
  bitBuffer_ = 0;
  bitCount_ = 0;
  eobRun_ = 0;
  std::fill(std::begin(predictor_), std::end(predictor_), 0);
  while (!marker_) {
    const int value = byte();
    if (value < 0) return false;
    if (value != 0xFF) continue;
    int next = byte();
    while (next == 0xFF) next = byte();
    if (next) marker_ = next < 0 ? kEnd : next;
  }
  if (!isRestart(marker_)) return false;
  marker_ = 0;
  return true;
}

void ProgressiveJpeg::store(int block, int k, int value) {
  nonZero_[block] |= uint64_t(1) << k;
  if (slot_[k] >= 0) coefficients_[size_t(block) * k_ * k_ + slot_[k]] = int16_t(value);
}

void ProgressiveJpeg::refine(int block, int k, int low) {
  if (!bits(1) || slot_[k] < 0) return;
  int16_t& value = coefficients_[size_t(block) * k_ * k_ + slot_[k]];
  if (value & (1 << low)) return;
  value = int16_t(value + (value >= 0 ? 1 << low : -(1 << low)));
}

// `block` is negative for the color, which is read to stay in step and then ignored.
void ProgressiveJpeg::dcBlock(const Scan& scan, int slot, int block) {
  if (scan.high) {
    if (bits(1) && block >= 0) coefficients_[size_t(block) * k_ * k_] |= int16_t(1 << scan.low);
    return;
  }
  const int size = symbol(dc_[scan.dc[slot]]);
  if (size > 15) {
    failed_ = true;
    return;
  }
  predictor_[slot] += extended(size);
  if (block >= 0) coefficients_[size_t(block) * k_ * k_] = int16_t(predictor_[slot] * (1 << scan.low));
}

void ProgressiveJpeg::acFirst(const Scan& scan, int block) {
  if (eobRun_) {
    --eobRun_;
    return;
  }
  for (int k = scan.first; k <= scan.last;) {
    const int code = symbol(ac_[scan.ac]), run = code >> 4, size = code & 15;
    if (size) {
      k += run;
      if (k > scan.last) {
        failed_ = true;
        return;
      }
      store(block, k++, extended(size) * (1 << scan.low));
    } else if (run < 15) {
      eobRun_ = (1 << run) - 1 + bits(run);
      return;
    } else {
      k += 16;
    }
  }
}

void ProgressiveJpeg::acRefine(const Scan& scan, int block) {
  int k = scan.first;
  if (!eobRun_) {
    for (; k <= scan.last; ++k) {
      const int code = symbol(ac_[scan.ac]);
      int run = code >> 4, value = 0;
      if (code & 15) {
        value = bits(1) ? 1 << scan.low : -(1 << scan.low);
      } else if (run < 15) {
        eobRun_ = (1 << run) + bits(run);
        break;
      }
      for (; k <= scan.last; ++k) {
        if (nonZero_[block] >> k & 1)
          refine(block, k, scan.low);
        else if (--run < 0)
          break;
      }
      if (value && k <= scan.last) store(block, k, value);
    }
  }
  if (!eobRun_) return;
  for (; k <= scan.last; ++k)
    if (nonZero_[block] >> k & 1) refine(block, k, scan.low);
  --eobRun_;
}

bool ProgressiveJpeg::decodeScan(const Scan& scan) {
  // The color has its own scans for everything but the average of each block.
  if (scan.count == 1 && scan.component[0] != 0) return true;
  for (int n = 0; n < scan.count; ++n)
    if (!scan.first && !scan.high && !dc_[scan.dc[n]].ready) return false;
  if (scan.first && !ac_[scan.ac].ready) return false;
  bitBuffer_ = 0;
  bitCount_ = 0;
  marker_ = 0;
  eobRun_ = 0;
  std::fill(std::begin(predictor_), std::end(predictor_), 0);
  const bool single = scan.count == 1;
  const int wide = single ? components_[0].blocksWide : mcusWide_;
  const int high = single ? components_[0].blocksHigh : mcusHigh_;
  int untilRestart = restartInterval_;
  for (int y = 0; y < high; ++y) {
    if (keepGoing_ && !keepGoing_(continueContext_)) return false;
    for (int x = 0; x < wide; ++x) {
      if (restartInterval_ && !untilRestart) {
        if (!restart()) return true;
        untilRestart = restartInterval_;
      }
      --untilRestart;
      if (scan.first) {
        scan.high ? acRefine(scan, y * stride_ + x) : acFirst(scan, y * stride_ + x);
      } else if (single) {
        dcBlock(scan, 0, y * stride_ + x);
      } else {
        for (int n = 0; n < scan.count; ++n) {
          const auto& part = components_[scan.component[n]];
          for (int v = 0; v < part.v; ++v)
            for (int h = 0; h < part.h; ++h)
              dcBlock(scan, n, scan.component[n] ? -1 : (y * maxV_ + v) * stride_ + x * maxH_ + h);
        }
      }
      if (failed_) return false;
    }
    // The file ended here, so the rows below keep what the previous passes gave them.
    if (marker_ == kEnd && ended_) return true;
  }
  return true;
}

// The inverse transform with K points instead of 8 gives the picture at K/8 of its size.
bool ProgressiveJpeg::emit(RowsFn rows, void* context) {
  float basis[8][8];
  for (int n = 0; n < k_; ++n)
    for (int f = 0; f < k_; ++f)
      basis[n][f] = (f ? std::sqrt(2.0f) : 1.0f) * std::cos((2 * n + 1) * f * 3.14159265f / (2 * k_));
  float scale[64] = {};
  const uint16_t* quant = quant_[components_[0].quant];
  for (int n = 0; n < 64; ++n)
    if (slot_[n] >= 0) scale[slot_[n]] = quant[n] / 8.0f;
  const size_t blocks = size_t(stride_) * mcusHigh_ * maxV_;
  auto* band = reinterpret_cast<uint8_t*>(coefficients_ + blocks * k_ * k_);
  const int rowBytes = stride_ * k_, visible = scaledHeight(k_);
  for (int y = 0; y < components_[0].blocksHigh; ++y) {
    if (keepGoing_ && !keepGoing_(continueContext_)) return false;
    for (int x = 0; x < components_[0].blocksWide; ++x) {
      const int16_t* input = coefficients_ + size_t(y * stride_ + x) * k_ * k_;
      float half[8][8];
      for (int row = 0; row < k_; ++row) {
        float line[8];
        for (int f = 0; f < k_; ++f) line[f] = input[row * k_ + f] * scale[row * k_ + f];
        for (int n = 0; n < k_; ++n) {
          float sum = 0;
          for (int f = 0; f < k_; ++f) sum += basis[n][f] * line[f];
          half[row][n] = sum;
        }
      }
      for (int row = 0; row < k_; ++row)
        for (int n = 0; n < k_; ++n) {
          float sum = 128.5f;
          for (int f = 0; f < k_; ++f) sum += basis[row][f] * half[f][n];
          band[row * rowBytes + x * k_ + n] = uint8_t(std::clamp(int(sum), 0, 255));
        }
    }
    const int top = y * k_;
    if (top < visible && !rows(context, band, rowBytes, top, std::min(k_, visible - top))) return false;
  }
  return true;
}

bool ProgressiveJpeg::decode(int k, void* memory, RowsFn rows, void* rowsContext, ContinueFn keepGoing,
                             void* continueContext) {
  if (k < 1 || k > 8 || !memory || !width_) return false;
  k_ = k;
  keepGoing_ = keepGoing;
  continueContext_ = continueContext;
  const size_t blocks = size_t(stride_) * mcusHigh_ * maxV_;
  std::memset(memory, 0, memoryFor(k));
  nonZero_ = static_cast<uint64_t*>(memory);
  coefficients_ = reinterpret_cast<int16_t*>(nonZero_ + blocks);
  for (int n = 0; n < 64; ++n) {
    const int row = kZigzag[n] / 8, column = kZigzag[n] % 8;
    slot_[n] = int8_t(row < k && column < k ? row * k + column : -1);
  }
  bool started = false;
  while (true) {
    int marker = 0;
    if (!readHeaders(marker)) {
      if (!ended_) return false;
      break;
    }
    if (marker == kEnd) break;
    Scan scan;
    if (!readScan(scan) || !decodeScan(scan)) return false;
    started = started || (!scan.first && scan.component[0] == 0);
    if (ended_) break;
  }
  return started && emit(rows, rowsContext);
}
