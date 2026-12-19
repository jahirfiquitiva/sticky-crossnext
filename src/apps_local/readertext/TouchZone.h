#pragma once

// The 3x3 grid of reader tap areas, from @loitq07's CrossNext for Sticky v2.2.4. Each area,
// in rows from the top left, runs one action when a page is tapped there.

#include <algorithm>
#include <array>
#include <cstdint>

namespace touchzone {
inline constexpr int kCols = 3;
inline constexpr int kRows = 3;
inline constexpr int kZoneCount = kCols * kRows;

// Saved by number in settings.json, so new actions go at the end.
enum class Action : uint8_t {
  NoAction,
  NextPage,
  PrevPage,
  ReaderMenu,
  Bookmark,
  Contents,
  Dictionary,
  SaveClipping,
  NextChapter,
  PrevChapter,
  Home,
  Count
};

enum class Preset : uint8_t { Default, TapAnywhere, OneHandLeft, OneHandRight, TopBottom, ClearAll, Count };
using Zones = std::array<uint8_t, kZoneCount>;

namespace detail {
constexpr uint8_t N = uint8_t(Action::NoAction), F = uint8_t(Action::NextPage), B = uint8_t(Action::PrevPage),
                  M = uint8_t(Action::ReaderMenu);
inline constexpr Zones kPresets[int(Preset::Count)] = {
    {B, F, F, B, M, F, B, F, F},  // Default
    {F, F, F, F, F, F, F, F, F},  // Tap anywhere
    {B, N, N, M, N, N, F, N, N},  // One-handed, left
    {N, N, B, N, N, M, N, N, F},  // One-handed, right
    {B, B, B, N, M, N, F, F, F},  // Top and bottom
    {N, N, N, N, N, N, N, N, N},  // Clear all
};
}  // namespace detail

constexpr uint8_t normalizeAction(const uint8_t raw) { return raw < uint8_t(Action::Count) ? raw : 0; }

constexpr const Zones& preset(const Preset which) {
  return detail::kPresets[int(which) < int(Preset::Count) ? int(which) : 0];
}

// RTL books and inverted page turns swap the directions, as they do for the plain tap areas.
constexpr Action actionAtPoint(const Zones& zones, const int x, const int y, const int width, const int height,
                               const bool invertDirection) {
  if (width <= 0 || height <= 0 || x < 0 || x >= width || y < 0 || y >= height) return Action::NoAction;
  const int index = std::min(kRows - 1, y * kRows / height) * kCols + std::min(kCols - 1, x * kCols / width);
  const auto action = Action(normalizeAction(zones[index]));
  if (!invertDirection) return action;
  switch (action) {
    case Action::NextPage:
      return Action::PrevPage;
    case Action::PrevPage:
      return Action::NextPage;
    case Action::NextChapter:
      return Action::PrevChapter;
    case Action::PrevChapter:
      return Action::NextChapter;
    default:
      return action;
  }
}
}  // namespace touchzone
