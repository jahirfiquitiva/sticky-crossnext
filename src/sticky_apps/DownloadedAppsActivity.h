// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// The apps the Sticky apps catalog downloaded to /apps, one row each. A row opens the app in
// StickyAppActivity, and returning from it lists the folder again.

#include <memory>
#include <string>
#include <vector>

#include "../activities/Activity.h"
#include "../apps_local/ui/SectionNavigation.h"
#include "../apps_local/ui/ToyboxScreen.h"

class DownloadedAppsActivity final : public Activity {
 public:
  DownloadedAppsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("DownloadedApps", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void scan();
  void open(int index);
  void getApps();
  // Opens `activity` on top, and lists the folder again when it returns.
  void openForResult(std::unique_ptr<Activity> activity);

  // File names without the folder, sorted so the order is the same on every visit.
  std::vector<std::string> files_;
  int page_ = 0;
  bool catalogFailed_ = false;

  sectionnav::Input navigation_;
  toybox::Interactions interactions_;
  bool interactionsReady_ = false;
};
