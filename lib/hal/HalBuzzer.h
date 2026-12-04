#pragma once

#include <BoardConfig.h>

#include <cstdint>

#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
#include <Buzzer.h>
#endif

// Key sounds through the passive buzzer. Volume is a percentage, and 0 is silent.
class HalBuzzer {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
  // One instance, because only one LEDC channel can own the buzzer pin.
  static freeink::Buzzer& buzzer() {
    static freeink::Buzzer instance;
    return instance;
  }

  // A 50% duty square wave is the loudest the buzzer gets, so 100% maps to it.
  static void play(uint32_t freqHz, uint32_t durationMs, uint8_t volumePercent) {
    if (volumePercent == 0 || !buzzer().begin()) return;
    buzzer().tone(freqHz, durationMs, freeink::Buzzer::kMaxDuty * volumePercent / 100);
  }
#endif

 public:
  static void click(uint8_t volumePercent) {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    play(4000, 12, volumePercent);
#else
    (void)volumePercent;
#endif
  }

  // Lower and longer than a click, so a recognized long press sounds different.
  static void longPress(uint8_t volumePercent) {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    play(2500, 30, volumePercent);
#else
    (void)volumePercent;
#endif
  }

  // A floating buzzer pin can tick during deep sleep, so we release it and hold it low.
  static void prepareForDeepSleep() {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    if (!BoardConfig::hasBuzzer()) return;
    buzzer().end();
    pinMode(static_cast<uint8_t>(BoardConfig::ACTIVE.audio.buzzer), INPUT_PULLDOWN);
#endif
  }
};
