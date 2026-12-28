#pragma once

#include <HalMemory.h>

#include <string>

#include "apps_local/study/StudyImages.h"

// A book image in 8-bit gray, kept in PSRAM while it is on screen. It is as large as the memory
// that is free allows, up to its original size.
class GrayImage {
 public:
  // Reads JPEG and PNG files. False when the format or the memory does not allow it.
  bool load(const std::string& path);
  static bool supports(const std::string& path);

  const uint8_t* pixels() const { return pixels_.get(); }
  const study::ImageRef& ref() const { return ref_; }

 private:
  bool loadProgressive(const std::string& path);
  bool allocate(int width, int height);

  HalMemory::PsramBuffer pixels_;
  study::ImageRef ref_;
};
