#pragma once

#include <Memory.h>

#include <algorithm>
#include <cstdint>
#include <memory>

// Shrinks 8-bit gray rows by averaging every source pixel each output pixel covers, so thin lines
// and small text survive. Rows go in from top to bottom and come out the same way.
class GrayScaler {
 public:
  using RowFn = bool (*)(void* context, const uint8_t* gray, int y);

  // The output can't be larger than the source on either axis.
  bool begin(int sourceWidth, int sourceHeight, int width, int height, RowFn emit, void* context) {
    if (width <= 0 || height <= 0 || width > sourceWidth || height > sourceHeight) return false;
    sourceWidth_ = sourceWidth;
    sourceHeight_ = sourceHeight;
    width_ = width;
    height_ = height;
    emit_ = emit;
    context_ = context;
    sums_ = makeUniqueNoThrow<uint32_t[]>(width);
    line_ = makeUniqueNoThrow<uint8_t[]>(width);
    return sums_ && line_;
  }

  bool row(const uint8_t* gray) {
    if (outputRow_ >= height_) return true;
    const uint32_t top = sourceRow_++ * kOne;
    uint32_t from = top;
    while (outputRow_ < height_) {
      const uint32_t edge = boundary(outputRow_ + 1, sourceHeight_, height_);
      const uint32_t to = std::min(edge, top + kOne);
      add(gray, to - from);
      weight_ += to - from;
      if (to < edge) return true;
      for (int x = 0; x < width_; ++x) {
        line_[x] = uint8_t((sums_[x] / weight_ + kFraction / 2) / kFraction);
        sums_[x] = 0;
      }
      weight_ = 0;
      if (!emit_(context_, line_.get(), outputRow_++)) return false;
      from = to;
      if (from == top + kOne) return true;
    }
    return true;
  }

 private:
  static constexpr uint32_t kOne = 256, kFraction = 16;

  static uint32_t boundary(int index, int source, int output) {
    return uint32_t(uint64_t(index) * source * kOne / output);
  }

  void add(const uint8_t* gray, uint32_t weight) {
    if (!weight) return;
    uint32_t from = 0;
    for (int x = 0; x < width_; ++x) {
      const uint32_t to = boundary(x + 1, sourceWidth_, width_);
      const uint32_t first = from / kOne, last = (to - 1) / kOne;
      uint32_t sum = first == last ? gray[first] * (to - from) : gray[first] * ((first + 1) * kOne - from);
      if (first != last) {
        for (uint32_t n = first + 1; n < last; ++n) sum += gray[n] * kOne;
        sum += gray[last] * (to - last * kOne);
      }
      sums_[x] += sum * kFraction / (to - from) * weight;
      from = to;
    }
  }

  int sourceWidth_ = 0, sourceHeight_ = 0, width_ = 0, height_ = 0;
  int outputRow_ = 0;
  uint32_t sourceRow_ = 0, weight_ = 0;
  RowFn emit_ = nullptr;
  void* context_ = nullptr;
  std::unique_ptr<uint32_t[]> sums_;
  std::unique_ptr<uint8_t[]> line_;
};
