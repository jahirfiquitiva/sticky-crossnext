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

#include "StickyAppDetails.h"

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPPS";
constexpr char kExtension[] = ".elf";

bool isApp(const char* name) {
  const size_t length = std::strlen(name);
  const size_t extension = sizeof(kExtension) - 1;
  return name[0] != '.' && length > extension && strcasecmp(name + length - extension, kExtension) == 0;
}

std::vector<AppFile> appFiles(const char* folder) {
  std::vector<AppFile> files;
  HalFile root = Storage.open(folder);
  if (!root.isOpen() || !root.isDirectory()) return files;
  for (;;) {
    HalFile entry = root.openNextFile();
    if (!entry.isOpen()) break;
    char name[64];
    entry.getName(name, sizeof(name));
    if (!entry.isDirectory() && isApp(name))
      files.push_back({name, static_cast<uint32_t>(entry.fileSize()), entry.modificationTime()});
  }
  std::sort(files.begin(), files.end(), [](const AppFile& a, const AppFile& b) { return a.name < b.name; });
  return files;
}

/**
 * @param from Folder to look in.
 * @param to Folder the apps of `type` belong in.
 * @param type Value of the type marker that belongs in `to`.
 * @param cache Details saved for the apps.
 */
void moveApps(const char* from, const char* to, const char* type, AppDetailsCache& cache) {
  for (const auto& file : appFiles(from)) {
    if (cache.get(from, file).type != type) continue;
    const std::string source = std::string(from) + "/" + file.name;
    const std::string target = std::string(to) + "/" + file.name;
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

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

std::unique_ptr<AppIcon> iconOf(const std::string& hex) {
  constexpr size_t kDigits = sizeof(AppIcon::bits) * 2;
  if (hex.size() != kDigits) return nullptr;
  auto icon = std::make_unique<AppIcon>();
  for (size_t i = 0; i < sizeof(icon->bits); ++i) {
    const int high = hexDigit(hex[2 * i]), low = hexDigit(hex[2 * i + 1]);
    if (high < 0 || low < 0) return nullptr;
    icon->bits[i] = static_cast<uint8_t>(high << 4 | low);
  }
  return icon;
}

}  // namespace

void sortByType(AppDetailsCache& cache) {
  moveApps(kAppsFolder, kGamesFolder, "game", cache);
  moveApps(kGamesFolder, kAppsFolder, "app", cache);
}

std::vector<InstalledApp> list(const char* folder, AppDetailsCache& cache) {
  std::vector<InstalledApp> apps;
  for (const auto& file : appFiles(folder)) {
    AppDetails details = cache.get(folder, file);
    // We hide files without a version, such as loitq07's games, because they can't run here.
    if (details.version.empty()) continue;
    apps.push_back(
        {titleOf(file.name), std::move(details.title), std::string(folder) + "/" + file.name, iconOf(details.icon)});
  }
  return apps;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
