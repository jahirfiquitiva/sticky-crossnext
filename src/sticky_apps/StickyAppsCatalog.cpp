// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "StickyAppsCatalog.h"

// Only the Sticky build carries the ELF loader, so only it offers the catalog.
#ifdef CONFIG_ELF_LOADER

#include <CrossPointSettings.h>
#include <HalStorage.h>
#include <Logging.h>

#include "StickyAppApi.h"

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPPS";
constexpr char kFolder[] = "/plugins/sticky-apps";

constexpr char kManifest[] = R"({
  "title": "Sticky apps",
  "description": "Download apps and games"
}
)";

constexpr char kDevice[] = R"({
  "title": "Sticky apps",
  "description": "Download apps and games",
  "browse": {
    "url": "https://raw.githubusercontent.com/jahirfiquitiva/sticky-crossnext-apps/main/catalog/catalog.json",
    "items": "",
    "fields": {
      "title": "title",
      "author": "author",
      "id": "id",
      "version": "version",
      "url": "url",
      "description": "description",
      "repository": "repository"
    },
    "page_size": 5
  },
  "download": {
    "url": "{url}",
    "dest_dir": "/apps",
    "filename": "{id}.elf",
    "track_files": true,
    "track_dirs": ["/apps", "/games"],
    "version_marker": ")" STICKY_APP_VERSION_MARKER R"("
  }
}
)";

}  // namespace

bool installCatalog() {
  if (!(Storage.exists(kFolder) || Storage.mkdir(kFolder)) ||
      !Storage.writeFile("/plugins/sticky-apps/manifest.json", String(kManifest)) ||
      !Storage.writeFile("/plugins/sticky-apps/device.json", String(kDevice))) {
    LOG_ERR(kTag, "Could not write the catalog plugin");
    return false;
  }
  // The catalog screen only lists plugins while plugins are on.
  if (!SETTINGS.pluginsEnabled) {
    SETTINGS.pluginsEnabled = 1;
    SETTINGS.saveToFile();
  }
  return true;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
