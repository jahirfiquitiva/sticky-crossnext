#pragma once

// Reads a page tap through the touch zone grid, when it is on. Swipes keep turning pages as the
// page turn gestures say, because the grid only answers taps.

#include <optional>

#include "CrossPointSettings.h"
#include "TouchZone.h"
#include "activities/reader/EpubReaderMenuActivity.h"
#include "activities/reader/ReaderUtils.h"

namespace touchzone {
// Replaces a tap's page turn in `touch` with the one its area asks for, and returns its action.
inline Action readerTap(const GfxRenderer& renderer, const MappedInputManager& input, const bool rtlBook,
                        ReaderUtils::TouchPageTurn& touch) {
  int x = 0, y = 0;
  if (!SETTINGS.touchZoneEnabled || !SETTINGS.touchReaderControls || !input.hasTouch() ||
      input.wasSwipe() != MappedInputManager::SwipeDir::None || !input.wasScreenTapped(x, y))
    return Action::NoAction;
  const auto action =
      actionAtPoint(SETTINGS.touchZones, x, y, renderer.getScreenWidth(), renderer.getScreenHeight(), rtlBook);
  touch.next = action == Action::NextPage;
  touch.prev = action == Action::PrevPage;
  touch.heldMs = gpio.lastTouchHeldMs();
  return action;
}

// The reader menu option that runs the same action, so the reader keeps one place that does it.
inline std::optional<EpubReaderMenuActivity::MenuAction> menuAction(const Action action) {
  using MA = EpubReaderMenuActivity::MenuAction;
  switch (action) {
    case Action::Bookmark:
      return MA::TOGGLE_BOOKMARK;
    case Action::Contents:
      return MA::SELECT_CHAPTER;
    case Action::Dictionary:
      return MA::DICTIONARY;
    case Action::SaveClipping:
      return MA::SAVE_CLIPPING;
    case Action::Home:
      return MA::GO_HOME;
    default:
      return std::nullopt;
  }
}
}  // namespace touchzone
