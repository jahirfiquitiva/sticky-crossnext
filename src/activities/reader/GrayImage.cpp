#include "GrayImage.h"

#include <Epub/converters/ImageToFramebufferDecoder.h>
#include <FsHelpers.h>
#include <GrayScaler.h>
#include <HalStorage.h>
#include <JpegToBmpConverter.h>
#include <Logging.h>
#include <Memory.h>
#include <PngToBmpConverter.h>
#include <Print.h>
#include <ProgressiveJpeg.h>

#include <cstring>

namespace {
// The memory the rest of the firmware needs while an image is open.
constexpr size_t PSRAM_RESERVE = 512 * 1024;

size_t availablePsram() {
  const size_t free = HalMemory::getPsramHeap().freeBytes;
  return free > PSRAM_RESERVE ? free - PSRAM_RESERVE : 0;
}

// Receives the 8-bit BMP our converters write, from top to bottom, and keeps its pixels.
class BmpRows final : public Print {
 public:
  using Allocate = uint8_t* (*)(void* context, int width, int height);
  BmpRows(Allocate allocate, void* context) : allocate_(allocate), context_(context) {}

  size_t write(uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* bytes, size_t count) override {
    const size_t written = count;
    while (count && !failed_) {
      if (at_ < HEADER) {
        header_[at_++] = *bytes++;
        --count;
        if (at_ == HEADER) start();
        continue;
      }
      if (at_ < PIXELS) {
        const size_t skipped = std::min(count, PIXELS - at_);
        at_ += skipped;
        bytes += skipped;
        count -= skipped;
        continue;
      }
      const size_t copied = std::min(count, stride_ - filled_);
      std::memcpy(row_.get() + filled_, bytes, copied);
      filled_ += copied;
      bytes += copied;
      count -= copied;
      if (filled_ < stride_) continue;
      filled_ = 0;
      failed_ = !scaler_.row(row_.get());
    }
    return failed_ ? 0 : written;
  }
  bool ok() const { return !failed_ && output_; }

 private:
  static constexpr size_t HEADER = 26, PIXELS = 14 + 40 + 256 * 4;

  void start() {
    int32_t width, height;
    std::memcpy(&width, header_ + 18, 4);
    std::memcpy(&height, header_ + 22, 4);
    height = -height;
    failed_ = true;
    if (width <= 0 || height <= 0) return;
    int divisor = 1;
    while (size_t(width / divisor) * (height / divisor) > availablePsram() && divisor < 8) ++divisor;
    width_ = std::max<int>(1, width / divisor);
    const int outputHeight = std::max<int>(1, height / divisor);
    stride_ = (width + 3) / 4 * 4;
    row_ = makeUniqueNoThrow<uint8_t[]>(stride_);
    output_ = allocate_(context_, width_, outputHeight);
    failed_ = !row_ || !output_ ||
              !scaler_.begin(
                  width, height, width_, outputHeight,
                  [](void* context, const uint8_t* gray, int y) {
                    auto& self = *static_cast<BmpRows*>(context);
                    std::memcpy(self.output_ + size_t(y) * self.width_, gray, self.width_);
                    return true;
                  },
                  this);
  }

  Allocate allocate_;
  void* context_;
  GrayScaler scaler_;
  std::unique_ptr<uint8_t[]> row_;
  uint8_t header_[HEADER] = {};
  uint8_t* output_ = nullptr;
  size_t at_ = 0, stride_ = 0, filled_ = 0;
  int width_ = 0;
  bool failed_ = false;
};
}  // namespace

bool GrayImage::supports(const std::string& path) {
  return FsHelpers::hasJpgExtension(path) || FsHelpers::hasPngExtension(path);
}

bool GrayImage::allocate(int width, int height) {
  pixels_ = HalMemory::allocatePsram(size_t(width) * height);
  if (!pixels_) return false;
  std::memset(pixels_.get(), 255, size_t(width) * height);
  ref_ = {};
  ref_.width = uint16_t(width);
  ref_.height = uint16_t(height);
  ref_.stride = uint16_t(width);
  ref_.bits = 8;
  return true;
}

bool GrayImage::loadProgressive(const std::string& path) {
  HalFile file;
  auto jpeg = makeUniqueNoThrow<ProgressiveJpeg>();
  if (!jpeg || !Storage.openFileForRead("IMGV", path, file)) return false;
  if (!jpeg->open([](void* context, uint8_t* bytes,
                     int count) -> int { return static_cast<HalFile*>(context)->read(bytes, count); },
                  &file))
    return false;
  for (int detail = 8; detail > 1; --detail) {
    const int width = jpeg->scaledWidth(detail), height = jpeg->scaledHeight(detail);
    if (jpeg->memoryFor(detail) + size_t(width) * height > availablePsram()) continue;
    auto memory = HalMemory::allocatePsram(jpeg->memoryFor(detail));
    if (!memory || !allocate(width, height)) continue;
    LOG_INF("IMGV", "Progressive JPEG at %d/8: %dx%d", detail, width, height);
    uint32_t lastYield = millis();
    return jpeg->decode(
        detail, memory.get(),
        [](void* context, const uint8_t* gray, int stride, int y, int count) {
          auto& self = *static_cast<GrayImage*>(context);
          for (int row = 0; row < count; ++row)
            std::memcpy(self.pixels_.get() + size_t(y + row) * self.ref_.stride, gray + row * stride, self.ref_.width);
          return true;
        },
        this,
        [](void* context) {
          ImageToFramebufferDecoder::yieldDuringDecode(*static_cast<uint32_t*>(context));
          return true;
        },
        &lastYield);
  }
  return false;
}

bool GrayImage::load(const std::string& path) {
  const bool jpeg = FsHelpers::hasJpgExtension(path);
  if (jpeg && loadProgressive(path)) return true;
  // The memory of an unfinished attempt counts as free for the next one.
  pixels_.reset();
  HalFile file;
  if (!Storage.openFileForRead("IMGV", path, file)) return false;
  auto rows = makeUniqueNoThrow<BmpRows>(
      [](void* context, int width, int height) -> uint8_t* {
        auto& self = *static_cast<GrayImage*>(context);
        return self.allocate(width, height) ? self.pixels_.get() : nullptr;
      },
      this);
  const bool decoded = rows && (jpeg ? JpegToBmpConverter::jpegFileToGrayBmpStreamNative(file, *rows)
                                     : PngToBmpConverter::pngFileToGrayBmpStreamNative(file, *rows));
  if (decoded && rows->ok()) return true;
  LOG_ERR("IMGV", "Cannot open image %s", path.c_str());
  pixels_.reset();
  ref_ = {};
  return false;
}
