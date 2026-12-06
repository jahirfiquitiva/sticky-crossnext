// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>

#include "CrossPointSettings.h"

namespace keysound {

/**
 * The key sound volume to play now: 0 during quiet hours, otherwise the volume in Settings.
 */
uint8_t volume();

/**
 * Whether `value` is one of the quiet hours times, which Settings edits with a slider.
 */
bool isQuietHoursTime(uint8_t CrossPointSettings::* value);

}  // namespace keysound
