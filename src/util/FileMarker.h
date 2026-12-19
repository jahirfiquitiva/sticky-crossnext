#pragma once

#include <string>

namespace filemarker {

/**
 * Reads the text stored after `marker` in a file, up to the next NUL and at most `maxLength`
 * characters, without loading the file whole. Returns "" when the file cannot be read or has no
 * marker.
 *
 * @param path File on the card.
 * @param marker Text that comes right before the value, such as "@sticky-app-version:".
 * @param maxLength Most characters to return.
 */
std::string read(const std::string& path, const std::string& marker, size_t maxLength = 32);

}  // namespace filemarker
