#pragma once
#include <cstdint>
#include <string>
inline unsigned testMetadataLoads = 0;
class BookMetadataCache {
 public:
  static bool readProgressSizes(const std::string&, uint16_t spine, uint32_t& before, uint32_t& through,
                                uint32_t& total, uint32_t& first) {
    ++testMetadataLoads;
    if (spine > 2) return false;
    first = 500;
    total = 1000;
    before = spine * 500u;
    through = spine == 2 ? total : before + 500;
    return true;
  }
};
