#pragma once

namespace release_sources {
constexpr const char* const kUrls[] = {
#ifdef STICKY_RELEASE_SOURCE
    STICKY_RELEASE_SOURCE,
#else
    "https://api.github.com/repos/manuelx900/CrossNext/releases/latest",
#endif
};
constexpr int kCount = static_cast<int>(sizeof(kUrls) / sizeof(kUrls[0]));
}  // namespace release_sources
