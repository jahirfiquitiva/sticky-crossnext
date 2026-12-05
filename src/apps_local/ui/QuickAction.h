#pragma once
#include <cstdint>
namespace quickui {
enum class Shortcut : uint8_t {
  Dark,
  Refresh,
  Rotate,
  Light,
  Wifi,
  Lock,
  Sleep,
  Off,
  Restart,
  Warm,
  Bluetooth,
  Home,
  Settings,
  None,
  Count
};
inline constexpr int kSlots = 4;
// Light and Warmth need a front light, so boards without one never offer them.
inline bool offered(Shortcut shortcut, bool light, bool temperature) {
  if (shortcut == Shortcut::Light) return light;
  if (shortcut == Shortcut::Warm) return light && temperature;
  return shortcut < Shortcut::Count;
}
}  // namespace quickui
