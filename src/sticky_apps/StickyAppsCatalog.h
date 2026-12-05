// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// The Sticky apps catalog ships with the firmware. It is a regular CrossNext SD plugin, written to
// the card when it is first needed, so the plugin catalog screen can browse and download it.

namespace stickyapps {

// The plugin's folder name, which is how the catalog screen finds it.
constexpr char kCatalogPlugin[] = "sticky-apps";

// Writes the catalog plugin to /plugins/sticky-apps and turns plugins on. The files are written
// every time, so a firmware update also updates the catalog's addresses.
bool installCatalog();

}  // namespace stickyapps
