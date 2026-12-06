#include "FileMarker.h"

#include <HalStorage.h>

#include <algorithm>

namespace filemarker {

std::string read(const std::string& path, const std::string& marker) {
  constexpr size_t kMaxValue = 32;
  HalFile file = Storage.open(path.c_str());
  if (!file.isOpen()) return "";
  char buffer[512];
  std::string window, value;
  bool found = false;
  int read;
  while ((read = file.read(buffer, sizeof(buffer))) > 0) {
    (found ? value : window).append(buffer, read);
    if (!found) {
      const size_t at = window.find(marker);
      if (at != std::string::npos) {
        found = true;
        value = window.substr(at + marker.size());
      } else if (window.size() >= marker.size()) {
        // Keeps the tail, so a marker split across two reads is still found.
        window.erase(0, window.size() - marker.size() + 1);
      }
    }
    if (found && (value.find('\0') != std::string::npos || value.size() > kMaxValue)) break;
  }
  file.close();
  if (!found) return "";
  value.resize(std::min(value.find('\0'), kMaxValue));
  return value;
}

}  // namespace filemarker
