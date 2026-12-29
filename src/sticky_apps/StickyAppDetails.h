// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include "StickyAppDetailsText.h"

namespace stickyapps {

struct AppFile {
  std::string name;
  uint32_t size;
  uint32_t modified;
};

// Reading every app takes about two seconds of each wake, so we save what they declare and only
// read the ones whose size or date changed. It saves the changes when it goes out of scope.
class AppDetailsCache {
 public:
  AppDetailsCache();
  ~AppDetailsCache();
  AppDetailsCache(const AppDetailsCache&) = delete;
  AppDetailsCache& operator=(const AppDetailsCache&) = delete;

  AppDetails get(const char* folder, const AppFile& file);

 private:
  std::vector<SavedDetails> apps_;
  bool changed_ = false;
};

}  // namespace stickyapps
