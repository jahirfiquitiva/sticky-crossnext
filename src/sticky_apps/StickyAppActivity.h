// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Runs one downloaded app. The app draws through the StickyHost table in StickyAppActivity.cpp,
// so it only ever sees CrossNext's own header, buttons and text, never the firmware's classes.

#include <memory>
#include <string>

#include "../activities/Activity.h"
#include "../apps_local/ui/SectionNavigation.h"
#include "../apps_local/ui/ToyboxScreen.h"
#include "StickyAppLoader.h"

class StickyAppActivity final : public Activity {
 public:
  StickyAppActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
      : Activity("StickyApp", renderer, mappedInput), path_(std::move(path)) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override;

 private:
  void back();
  void openKeyboard();
  void startFetch();
  void download();
  void finishFetch(bool ok);

  std::string path_;
  stickyapps::LoadedApp loaded_;
  // Shown instead of the app when it could not be loaded.
  const char* error_ = nullptr;

  sectionnav::Input navigation_;
  toybox::Interactions interactions_;
  bool interactionsReady_ = false;
  // The download waits one loop after Wi-Fi connects, so the app's loading screen shows first.
  bool downloadQueued_ = false;
  // Set once this app turned the radio on, so leaving it turns the radio off again.
  bool ownsRadio_ = false;
  // The Wi-Fi picker closes on the Back press, so we skip its release, or the app closes too.
  bool backHeldFromPicker_ = false;
};
