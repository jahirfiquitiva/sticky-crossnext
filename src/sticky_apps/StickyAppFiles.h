// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Downloaded apps live in /apps and /games on the card, and the folder decides whether the shelf
// lists them under Apps or Games. The type an app declares with STICKY_APP_TYPE moves it to the
// right folder.

#include <Icon.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace stickyapps {

class AppDetailsCache;

constexpr char kAppsFolder[] = "/apps";
constexpr char kGamesFolder[] = "/games";

// From STICKY_APP_ICON. The icon points at the bits beside it, so we keep both on the heap where
// moving an InstalledApp does not move them.
struct AppIcon {
  uint8_t bits[128];
  freeink::Icon icon{32, 32, 16, bits};
};

struct InstalledApp {
  // "tower-of-hanoi.elf" becomes "TOWER OF HANOI", the way the shelf names its items.
  std::string title;
  // From STICKY_APP_TITLE, or empty when the app does not set one.
  std::string label;
  std::string path;
  // Empty when the app does not set one, and the shelf shows the folder's icon instead.
  std::unique_ptr<AppIcon> icon;
};

/**
 * Moves every app whose type names the other folder, replacing a file with the same name there,
 * so an update the catalog downloaded to /apps replaces the game it updates.
 */
void sortByType(AppDetailsCache& cache);

/**
 * Lists the apps in `folder` that have a version, sorted by file name so the order is the same on
 * every visit.
 */
std::vector<InstalledApp> list(const char* folder, AppDetailsCache& cache);

}  // namespace stickyapps
