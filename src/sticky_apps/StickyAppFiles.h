// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Downloaded apps live in /apps and /games on the card, and the folder decides whether the shelf
// lists them under Apps or Games. The type an app declares with STICKY_APP_TYPE moves it to the
// right folder.

#include <cstddef>
#include <string>
#include <vector>

class HalFile;

namespace stickyapps {

/**
 * Reads from the file's current position into an app's memory, 512 bytes at a time through
 * internal memory. Apps and their files live in PSRAM, and the card driver can crash the Sticky
 * when it moves 512 bytes or more straight into PSRAM.
 *
 * @param file File to read.
 * @param buffer Where the bytes go.
 * @param length How many bytes to read at most.
 * @return How many bytes were read, or -1 when the read failed.
 */
int readThrough(HalFile& file, void* buffer, size_t length);

/**
 * Writes an app's memory to the file the same way, 512 bytes at a time through internal memory.
 *
 * @param file File to write.
 * @param buffer The bytes to write.
 * @param length How many bytes to write.
 * @return Whether every byte was written.
 */
bool writeThrough(HalFile& file, const void* buffer, size_t length);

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
