// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "StickyAppFiles.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <Logging.h>
#include <strings.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "../util/FileMarker.h"
#include "StickyAppApi.h"

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPPS";
constexpr char kExtension[] = ".elf";

bool isApp(const char* name) {
  const size_t length = std::strlen(name);
  const size_t extension = sizeof(kExtension) - 1;
  return name[0] != '.' && length > extension && strcasecmp(name + length - extension, kExtension) == 0;
}

std::vector<std::string> fileNames(const char* folder) {
  std::vector<std::string> names;
  HalFile root = Storage.open(folder);
  if (!root.isOpen() || !root.isDirectory()) return names;
  for (;;) {
    HalFile entry = root.openNextFile();
    if (!entry.isOpen()) break;
    char name[64];
    entry.getName(name, sizeof(name));
    if (!entry.isDirectory() && isApp(name)) names.emplace_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

/**
 * @param from Folder to look in.
 * @param to Folder the apps of `type` belong in.
 * @param type Value of the type marker that belongs in `to`.
 */
void moveApps(const char* from, const char* to, const char* type) {
  for (const auto& name : fileNames(from)) {
    const std::string source = std::string(from) + "/" + name;
    if (filemarker::read(source, STICKY_APP_TYPE_MARKER) != type) continue;
    const std::string target = std::string(to) + "/" + name;
    if (!(Storage.exists(to) || Storage.mkdir(to)) ||
        (Storage.exists(target.c_str()) && !Storage.remove(target.c_str())) ||
        !Storage.rename(source.c_str(), target.c_str())) {
      LOG_ERR(kTag, "Could not move %s to %s", source.c_str(), to);
    }
  }
}

std::string titleOf(const std::string& file) {
  std::string title = file.substr(0, file.size() - (sizeof(kExtension) - 1));
  for (char& c : title) c = c == '-' || c == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return title;
}

// The main loop is the only caller, so one buffer serves every read and write.
uint8_t chunk[512];

}  // namespace

int readThrough(HalFile& file, void* buffer, const size_t length) {
  size_t total = 0;
  while (total < length) {
    const size_t wanted = std::min(sizeof(chunk), length - total);
    const int read = file.read(chunk, wanted);
    if (read < 0) return -1;
    std::memcpy(static_cast<uint8_t*>(buffer) + total, chunk, static_cast<size_t>(read));
    total += static_cast<size_t>(read);
    if (static_cast<size_t>(read) < wanted) break;
  }
  return static_cast<int>(total);
}

bool writeThrough(HalFile& file, const void* buffer, const size_t length) {
  for (size_t done = 0; done < length; done += sizeof(chunk)) {
    const size_t size = std::min(sizeof(chunk), length - done);
    std::memcpy(chunk, static_cast<const uint8_t*>(buffer) + done, size);
    if (file.write(chunk, size) != size) return false;
  }
  return true;
}

void sortByType() {
  moveApps(kAppsFolder, kGamesFolder, "game");
  moveApps(kGamesFolder, kAppsFolder, "app");
}

std::vector<InstalledApp> list(const char* folder) {
  std::vector<InstalledApp> apps;
  for (const auto& name : fileNames(folder)) {
    std::string path = std::string(folder) + "/" + name;
    // We hide files without a version, such as loitq07's games, because they can't run here.
    if (filemarker::read(path, STICKY_APP_VERSION_MARKER).empty()) continue;
    std::string label = filemarker::read(path, STICKY_APP_TITLE_MARKER);
    apps.push_back({titleOf(name), std::move(label), std::move(path)});
  }
  return apps;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
