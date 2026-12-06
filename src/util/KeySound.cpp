// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "KeySound.h"

#include <ctime>

#include "apps_local/power/FrontlightSchedule.h"

namespace keysound {

uint8_t volume() {
  if (!SETTINGS.keySoundQuietHours) return SETTINGS.keySoundVolume;
  // We read the system clock rather than the RTC over I2C, because this runs on every key press.
  // An unset clock leaves the sound on.
  const time_t epoch = std::time(nullptr);
  struct tm local;
  if (epoch <= 0 || !localtime_r(&epoch, &local) || local.tm_year < 120) return SETTINGS.keySoundVolume;
  const unsigned minute = local.tm_hour * 60u + local.tm_min;
  const unsigned start = SETTINGS.keySoundQuietStartHour * 60u + SETTINGS.keySoundQuietStartMinute;
  const unsigned end = SETTINGS.keySoundQuietEndHour * 60u + SETTINGS.keySoundQuietEndMinute;
  return frontlightschedule::activeAt(minute, start, end) ? 0 : SETTINGS.keySoundVolume;
}

bool isQuietHoursTime(uint8_t CrossPointSettings::* value) {
  return value == &CrossPointSettings::keySoundQuietStartHour ||
         value == &CrossPointSettings::keySoundQuietStartMinute || value == &CrossPointSettings::keySoundQuietEndHour ||
         value == &CrossPointSettings::keySoundQuietEndMinute;
}

}  // namespace keysound
