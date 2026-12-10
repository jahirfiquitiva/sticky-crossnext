#pragma once

#include <BoardConfig.h>

#include <cstdint>

// The touchscreen lock ignores every touch while the keys keep working. We only offer it where a
// key can unlock it again: the Home key, or on the Sticky, which has none, holding both side keys.
// From loitq07's CrossNext for Sticky.
namespace touchlock {

inline bool usesSideCombo() { return !BoardConfig::hasHomeKey() && BoardConfig::isSticky(); }
inline bool supported() { return BoardConfig::hasHomeKey() || usesSideCombo(); }

inline constexpr uint32_t ComboHoldMs = 1000;

// Up and Down held together. It fires once per hold, so both keys have to be released before
// the next hold toggles the lock again.
class SideCombo {
 public:
  bool update(bool bothHeld, uint32_t now) {
    if (!bothHeld) {
      state = State::Idle;
      return false;
    }
    if (state == State::Idle) {
      started = now;
      state = State::Waiting;
    }
    if (state == State::Waiting && uint32_t(now - started) >= ComboHoldMs) {
      state = State::Fired;
      return true;
    }
    return false;
  }

 private:
  enum class State : uint8_t { Idle, Waiting, Fired };
  State state = State::Idle;
  uint32_t started = 0;
};

}  // namespace touchlock
