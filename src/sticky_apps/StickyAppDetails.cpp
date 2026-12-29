// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "StickyAppDetails.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>

#include "../util/FileMarker.h"
#include "StickyAppApi.h"
#include "StickyAppFiles.h"

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPPS";
constexpr char kPath[] = "/.crosspoint/sticky-apps.txt";
constexpr size_t kMaxBytes = 32 * 1024;

AppDetails readDetails(const std::string& path) {
  AppDetails details;
  details.type = filemarker::read(path, STICKY_APP_TYPE_MARKER);
  details.version = filemarker::read(path, STICKY_APP_VERSION_MARKER);
  // Without a version the app is not listed, so the rest is not needed.
  if (details.version.empty()) return details;
  details.title = filemarker::read(path, STICKY_APP_TITLE_MARKER);
  details.icon = filemarker::read(path, STICKY_APP_ICON_MARKER, sizeof(AppIcon::bits) * 2);
  return details;
}

}  // namespace

AppDetailsCache::AppDetailsCache() {
  std::string text;
  if (Storage.exists(kPath) && Storage.readFileToString(kTag, kPath, kMaxBytes, text)) apps_ = parseDetails(text);
}

AppDetailsCache::~AppDetailsCache() {
  const auto removed = std::remove_if(apps_.begin(), apps_.end(), [](const SavedDetails& app) { return !app.used; });
  if (removed == apps_.end() && !changed_) return;
  apps_.erase(removed, apps_.end());
  if (!Storage.writeFile(kPath, String(formatDetails(apps_).c_str()))) LOG_ERR(kTag, "Could not save app details");
}

AppDetails AppDetailsCache::get(const char* folder, const AppFile& file) {
  for (auto& app : apps_) {
    if (app.name != file.name || app.size != file.size || app.modified != file.modified) continue;
    app.used = true;
    return app.details;
  }
  AppDetails details = readDetails(std::string(folder) + "/" + file.name);
  // Without a date we could not tell when the file changes.
  if (file.modified != 0) {
    apps_.push_back({file.name, file.size, file.modified, details, true});
    changed_ = true;
  }
  return details;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
