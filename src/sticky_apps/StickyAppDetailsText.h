// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace stickyapps {

// What an app file declares about itself, see StickyAppApi.h. Empty when it does not set it.
struct AppDetails {
  std::string type;
  std::string version;
  std::string title;
  // Hex digits of STICKY_APP_ICON.
  std::string icon;
};

struct SavedDetails {
  std::string name;
  uint32_t size = 0;
  uint32_t modified = 0;
  AppDetails details;
  bool used = false;
};

// Raise it when AppDetails changes, so apps are read again.
constexpr char kDetailsHeader[] = "sticky-app-details 1\n";

inline std::string formatDetails(const std::vector<SavedDetails>& apps) {
  std::string text = kDetailsHeader;
  const auto add = [&text](const std::string& value, char end) {
    for (const char c : value) text += c == '\t' || c == '\n' || c == '\r' ? ' ' : c;
    text += end;
  };
  for (const auto& app : apps) {
    add(app.name, '\t');
    add(std::to_string(app.size), '\t');
    add(std::to_string(app.modified), '\t');
    add(app.details.type, '\t');
    add(app.details.version, '\t');
    add(app.details.title, '\t');
    add(app.details.icon, '\n');
  }
  return text;
}

// Skips incomplete lines, so a file cut short by a power loss only makes us read those apps again.
inline std::vector<SavedDetails> parseDetails(const std::string& text) {
  std::vector<SavedDetails> apps;
  constexpr size_t kHeaderLength = sizeof(kDetailsHeader) - 1;
  if (text.compare(0, kHeaderLength, kDetailsHeader) != 0) return apps;
  for (size_t start = kHeaderLength, end; (end = text.find('\n', start)) != std::string::npos; start = end + 1) {
    std::string fields[7];
    int count = 0;
    for (size_t from = start; count < 7;) {
      const size_t tab = text.find('\t', from);
      const size_t to = tab == std::string::npos || tab > end ? end : tab;
      fields[count++] = text.substr(from, to - from);
      if (to == end) break;
      from = to + 1;
    }
    if (count != 7 || fields[0].empty()) continue;
    apps.push_back({fields[0],
                    static_cast<uint32_t>(std::strtoul(fields[1].c_str(), nullptr, 10)),
                    static_cast<uint32_t>(std::strtoul(fields[2].c_str(), nullptr, 10)),
                    {fields[3], fields[4], fields[5], fields[6]}});
  }
  return apps;
}

}  // namespace stickyapps
