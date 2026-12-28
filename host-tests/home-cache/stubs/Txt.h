#pragma once
#include <cstddef>
#include <string>
class Txt {
 public:
  static bool isTxtOrMd(const std::string&) { return false; }
  static bool validateCache(const std::string&, const std::string&, size_t) { return true; }
};
