// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Downloaded apps live in /apps and /games on the card, and the folder decides whether the shelf
// lists them under Apps or Games. The type an app declares with STICKY_APP_TYPE moves it to the
// right folder.

#include <string>
#include <vector>

namespace stickyapps {

constexpr char kAppsFolder[] = "/apps";
constexpr char kGamesFolder[] = "/games";

struct InstalledApp {
  // "tower-of-hanoi.elf" becomes "TOWER OF HANOI", the way the shelf names its items.
  std::string title;
  // From STICKY_APP_TITLE, or empty when the app does not set one.
  std::string label;
  std::string path;
};

/**
 * Moves every app whose type names the other folder, replacing a file with the same name there,
 * so an update the catalog downloaded to /apps replaces the game it updates.
 */
void sortByType();

/**
 * Lists the apps in `folder` that have a version, sorted by file name so the order is the same on
 * every visit.
 */
std::vector<InstalledApp> list(const char* folder);

}  // namespace stickyapps
