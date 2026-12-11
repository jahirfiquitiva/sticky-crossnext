#pragma once
#include <HalTiltSensor.h>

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
  // Tiles are saved as numbers, so a new one goes after None to keep saved slots the same.
  Tilt,
  Count
};
inline constexpr int kSlots = 4;
// Light and Warmth need a front light, so boards without one never offer them.
inline bool offered(Shortcut shortcut, bool light, bool temperature) {
  if (shortcut == Shortcut::Light) return light;
  if (shortcut == Shortcut::Warm) return light && temperature;
  if (shortcut == Shortcut::Tilt) return halTiltSensor.isAvailable();
  return shortcut < Shortcut::Count;
}
// Whether the panel draws this tile. Home is left out on the Home screen itself.
inline bool shows(Shortcut shortcut, bool light, bool temperature, bool atHome) {
  return shortcut != Shortcut::None && !(shortcut == Shortcut::Home && atHome) && offered(shortcut, light, temperature);
}
// Whether the panel has anything to show: the front light sliders or at least one tile.
inline bool hasContent(const uint8_t (&shortcuts)[kSlots], bool light, bool temperature, bool atHome) {
  if (light) return true;
  for (const uint8_t value : shortcuts)
    if (shows(Shortcut(value), light, temperature, atHome)) return true;
  return false;
}
// Over a book a stray palm matters most, so the Lock tile always shows there, as loitq07 does. It
// takes the first slot that shows nothing, or else the last tile's place.
inline void includeLock(uint8_t (&shortcuts)[kSlots], bool light, bool temperature) {
  int slot = kSlots - 1;
  for (int n = kSlots - 1; n >= 0; --n) {
    if (Shortcut(shortcuts[n]) == Shortcut::Lock) return;
    if (!shows(Shortcut(shortcuts[n]), light, temperature, false)) slot = n;
  }
  shortcuts[slot] = uint8_t(Shortcut::Lock);
}
}  // namespace quickui
