// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Apps from sticky_apps_bundled/ ship inside the firmware and run from the card like a downloaded
// app. Like the built-in apps, they can be hidden from the shelf but not deleted.

namespace stickyapps {

// Writes each bundled app to /apps when its file is missing or differs from the firmware's copy,
// so a firmware update also updates the app.
void installBundled();

// True for the file name of a bundled app, such as "instafeed.elf".
bool isBundled(const char* fileName);

}  // namespace stickyapps
