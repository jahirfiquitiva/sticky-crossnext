// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Settings > Connectivity > App Store: the apps and games downloaded to /apps and /games, one
// row each. A row asks to delete the app, and the button at the bottom opens the Sticky apps
// catalog. The shelf lists the apps again when this screen closes.

#include <memory>
#include <vector>

#include "../activities/Activity.h"
#include "../apps_local/ui/SectionNavigation.h"
#include "../apps_local/ui/ToyboxScreen.h"
#include "StickyAppFiles.h"

class AppStoreActivity final : public Activity {
 public:
  AppStoreActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("AppStore", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void scan();
  void confirmDelete(int index);
  void getApps();

  // Games first, then apps, each sorted by file name.
  std::vector<stickyapps::InstalledApp> apps_;
  size_t gameCount_ = 0;
  int page_ = 0;
  bool catalogFailed_ = false;

  sectionnav::Input navigation_;
  toybox::Interactions interactions_;
  bool interactionsReady_ = false;
};
