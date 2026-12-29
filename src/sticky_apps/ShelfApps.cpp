// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "ShelfApps.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <Logging.h>
#include <Memory.h>
#include <strings.h>

#include <cstring>
#include <string>

#include "../apps_local/ShelfState.h"
#include "BundledApps.h"
#include "StickyAppActivity.h"
#include "StickyAppDetails.h"

namespace stickyapps {
namespace {

std::vector<InstalledApp> games;
std::vector<InstalledApp> apps;
std::string selectedPath;

std::vector<InstalledApp> listForShelf(const char* folder, AppDetailsCache& cache) {
  auto list = stickyapps::list(folder, cache);
  for (auto& app : list)
    if (app.title.size() > shelf::MAX_ITEM_TITLE) app.title.resize(shelf::MAX_ITEM_TITLE);
  return list;
}

}  // namespace

void reload() {
  installBundled();
  AppDetailsCache cache;
  sortByType(cache);
  games = listForShelf(kGamesFolder, cache);
  apps = listForShelf(kAppsFolder, cache);
}

const std::vector<InstalledApp>& installed(const char* folder) {
  return std::strcmp(folder, kGamesFolder) == 0 ? games : apps;
}

const char* label(const char* title) {
  for (const auto* list : {&games, &apps})
    for (const auto& app : *list)
      if (!app.label.empty() && std::strcmp(app.title.c_str(), title) == 0) return app.label.c_str();
  return nullptr;
}

void select(const char* title) {
  selectedPath.clear();
  for (const auto* list : {&games, &apps})
    for (const auto& app : *list)
      if (strcasecmp(app.title.c_str(), title) == 0) {
        selectedPath = app.path;
        return;
      }
}

std::unique_ptr<Activity> openSelected(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (selectedPath.empty()) return nullptr;
  auto activity = makeUniqueNoThrow<StickyAppActivity>(renderer, mappedInput, selectedPath);
  if (!activity) LOG_ERR("STICKYAPPS", "OOM: StickyAppActivity");
  return activity;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
