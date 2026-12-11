// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "KeySound.h"

#include <cstdio>
#include <ctime>

#include "CrossPointSettings.h"
#include "apps_local/power/FrontlightSchedule.h"

namespace keysound {

namespace {

bool quietNow() {
  if (!SETTINGS.keySoundQuietHours) return false;
  // We read the system clock rather than the RTC over I2C, because this runs on every key press.
  // An unset clock leaves the sound on.
  const time_t epoch = std::time(nullptr);
  struct tm local;
  if (epoch <= 0 || !localtime_r(&epoch, &local) || local.tm_year < 120) return false;
  const unsigned minute = local.tm_hour * 60u + local.tm_min;
  const unsigned start = SETTINGS.keySoundQuietStartHour * 60u + SETTINGS.keySoundQuietStartMinute;
  const unsigned end = SETTINGS.keySoundQuietEndHour * 60u + SETTINGS.keySoundQuietEndMinute;
  return frontlightschedule::activeAt(minute, start, end);
}

}  // namespace

uint8_t volume() { return quietNow() ? 0 : SETTINGS.keySoundVolume; }

uint8_t alarmVolume() {
  if (quietNow()) return 0;
  return SETTINGS.keySoundVolume ? SETTINGS.keySoundVolume : 50;
}

void formatTime(char* buffer, const size_t size, const int hour, const int minute) {
  if (SETTINGS.clockFormat == 1)
    std::snprintf(buffer, size, "%d:%02d %s", hour % 12 ? hour % 12 : 12, minute, hour < 12 ? "AM" : "PM");
  else
    std::snprintf(buffer, size, "%02d:%02d", hour, minute);
}

void formatHour(char* buffer, const size_t size, const int hour) {
  if (SETTINGS.clockFormat == 1)
    std::snprintf(buffer, size, "%d %s", hour % 12 ? hour % 12 : 12, hour < 12 ? "AM" : "PM");
  else
    std::snprintf(buffer, size, "%02d", hour);
}

}  // namespace keysound
