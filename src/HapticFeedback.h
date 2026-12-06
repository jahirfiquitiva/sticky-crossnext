#pragma once

#include <HalBuzzer.h>
#include <HalHaptics.h>

#include "CrossPointSettings.h"
#include "util/KeySound.h"

// Call only after the application accepts an interactive touch action.
// Sampling a contact or classifying a gesture must remain silent.
namespace haptic_feedback {
inline void touchAction(bool longPress = false) {
  const bool enabled = SETTINGS.vibration != CrossPointSettings::VIBRATION_OFF;
  if (longPress) {
    HalHaptics::longPress(enabled, SETTINGS.hapticIntensity);
    HalBuzzer::longPress(keysound::volume());
  } else {
    HalHaptics::feedback(enabled, true, SETTINGS.hapticIntensity);
    HalBuzzer::click(keysound::volume());
  }
}
}  // namespace haptic_feedback
