// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Loads one app's ELF file from the SD card into memory and finds its `sticky_app` entry.

#include <cstdint>

#include "StickyAppApi.h"

struct esp_elf;

namespace stickyapps {

enum class LoadError : uint8_t { None, Open, Relocate, NoEntry, Version };

class LoadedApp {
 public:
  LoadedApp() = default;
  LoadedApp(const LoadedApp&) = delete;
  LoadedApp& operator=(const LoadedApp&) = delete;
  ~LoadedApp() { unload(); }

  LoadError load(const char* path);
  void unload();
  const StickyApp* app() const { return app_; }
  // What the ELF loader returned when loading failed, so the error screen can show it.
  int loaderCode() const { return loaderCode_; }

 private:
  esp_elf* elf_ = nullptr;
  const StickyApp* app_ = nullptr;
  int loaderCode_ = 0;
};

}  // namespace stickyapps
