// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "BundledApps.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <BundledAppsData.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstring>
#include <string>

#include "StickyAppFiles.h"

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPPS";
constexpr char kTmpPath[] = "/apps/.bundled.tmp";

bool sameAsCard(const std::string& path, const BundledAppData& app) {
  HalFile file;
  if (!Storage.exists(path.c_str()) || !Storage.openFileForRead(kTag, path.c_str(), file)) return false;
  if (file.fileSize() != app.size) return false;
  uint8_t chunk[256];
  for (uint32_t offset = 0; offset < app.size;) {
    const int read = file.read(chunk, sizeof(chunk));
    if (read <= 0 || std::memcmp(chunk, app.data + offset, read) != 0) return false;
    offset += read;
  }
  return true;
}

bool write(const std::string& path, const BundledAppData& app) {
  HalFile file;
  if (!Storage.openFileForWrite(kTag, kTmpPath, file)) return false;
  const bool written = file.write(app.data, app.size) == app.size;
  file.close();
  return written && Storage.replaceFile(kTmpPath, path.c_str());
}

// Instafeed was Boring Feed in the catalog, so we replace that copy and keep its saved feed.
void replaceBoringFeed() {
  Storage.remove("/apps/boring-feed.elf");
  Storage.remove("/games/boring-feed.elf");
  if (Storage.exists("/apps/boring-feed") && !Storage.exists("/apps/instafeed"))
    Storage.rename("/apps/boring-feed", "/apps/instafeed");
}

}  // namespace

void installBundled() {
  if (!(Storage.exists(kAppsFolder) || Storage.mkdir(kAppsFolder))) return;
  replaceBoringFeed();
  for (const auto& app : kBundledApps) {
    const std::string path = std::string(kAppsFolder) + "/" + app.file;
    if (sameAsCard(path, app)) continue;
    if (!write(path, app)) LOG_ERR(kTag, "Could not write %s", path.c_str());
  }
}

bool isBundled(const char* fileName) {
  for (const auto& app : kBundledApps)
    if (std::strcmp(app.file, fileName) == 0) return true;
  return false;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
