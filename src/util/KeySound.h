// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>

namespace keysound {

/**
 * The key sound volume to play now: 0 during quiet hours, otherwise the volume in Settings.
 */
uint8_t volume();

/**
 * The volume for an alarm, such as a timer ending: 0 during quiet hours, otherwise the volume in
 * Settings, or 50% when key sounds are off, so users still hear it.
 */
uint8_t alarmVolume();

/**
 * Writes a quiet hours time as the clock setting shows times, such as "22:15" or "10:15 PM".
 *
 * @param buffer Where the text goes, at least 9 bytes.
 * @param size Size of `buffer`.
 * @param hour Hour, 0 to 23.
 * @param minute Minute, 0 to 59.
 */
void formatTime(char* buffer, size_t size, int hour, int minute);

/**
 * Writes an hour as the clock setting shows it, such as "22" or "10 PM".
 *
 * @param buffer Where the text goes, at least 6 bytes.
 * @param size Size of `buffer`.
 * @param hour Hour, 0 to 23.
 */
void formatHour(char* buffer, size_t size, int hour);

}  // namespace keysound
