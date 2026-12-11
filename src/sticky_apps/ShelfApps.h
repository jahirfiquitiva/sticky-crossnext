// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// The downloaded apps the shelf lists after its own rows in Games and Apps. A row's create
// function cannot say which app it is, so the shelf selects the app by title before opening it.

#include <memory>
#include <vector>

#include "StickyAppFiles.h"

class Activity;
class GfxRenderer;
class MappedInputManager;

namespace stickyapps {

/**
 * Sorts the apps into their folders and lists both again. The titles from installed() stay valid
 * until the next reload.
 */
void reload();

/**
 * The apps in `folder` as of the last reload(), titled to fit the shelf's saved state.
 */
const std::vector<InstalledApp>& installed(const char* folder);

/**
 * The name the app titled `title` sets with STICKY_APP_TITLE, or null when it sets none. It stays
 * valid until the next reload.
 */
const char* label(const char* title);

/**
 * Makes the next openSelected() open the app titled `title`.
 */
void select(const char* title);

/**
 * The create function of every downloaded row.
 *
 * @param renderer Screen the app draws on.
 * @param mappedInput Input the app reads.
 */
std::unique_ptr<Activity> openSelected(GfxRenderer& renderer, MappedInputManager& mappedInput);

}  // namespace stickyapps
