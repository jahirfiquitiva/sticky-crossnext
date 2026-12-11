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

  static void chime(bool rising, uint8_t volumePercent) {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    // C7, E7 and G7, close to the buzzer's loudest range.
    constexpr uint32_t kNotes[] = {2093, 2637, 3136};
    for (int i = 0; i < 3; i++) {
      play(kNotes[rising ? i : 2 - i], i == 2 ? 90 : 50, volumePercent);
      if (i < 2) delay(20);
    }
#else
    (void)rising;
    (void)volumePercent;
#endif
  }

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

  // Two pairs of beeps, about 0.7 s, for an alarm such as a timer ending.
  static void alarm(uint8_t volumePercent) {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    for (int i = 0; i < 4; i++) {
      play(2700, 120, volumePercent);
      delay(i == 1 ? 220 : 60);
    }
#else
    (void)volumePercent;
#endif
  }

  // Three rising notes for the touchscreen lock and three falling ones for the unlock, so neither
  // sounds like a key press. About 200 ms, which is short enough to block on.
  static void touchLocked(uint8_t volumePercent) { chime(true, volumePercent); }
  static void touchUnlocked(uint8_t volumePercent) { chime(false, volumePercent); }

  // A floating buzzer pin can tick during deep sleep, so we release it and hold it low.
  static void prepareForDeepSleep() {
#if FREEINK_CAP_BUZZER && !CROSSPOINT_EMULATED
    if (!BoardConfig::hasBuzzer()) return;
    buzzer().end();
    pinMode(static_cast<uint8_t>(BoardConfig::ACTIVE.audio.buzzer), INPUT_PULLDOWN);
#endif
  }
};
