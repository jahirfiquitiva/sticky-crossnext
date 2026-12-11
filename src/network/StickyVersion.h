#pragma once

#include <cstdlib>
#include <cstring>

// Our versions add a revision to CrossNext's, such as 2.1.0-sticky.2, and the updater only
// compares the three numbers, so we compare the revisions when those are the same.
namespace stickyversion {

inline int revision(const char* version) {
  const char* at = std::strstr(version, "-sticky.");
  return at ? std::atoi(at + std::strlen("-sticky.")) : 0;
}

/**
 * @param latest Version of the latest release, without its "v".
 * @param current Version of the running firmware.
 */
inline bool hasNewerRevision(const char* latest, const char* current) { return revision(latest) > revision(current); }

}  // namespace stickyversion
