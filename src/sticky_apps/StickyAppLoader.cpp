// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "StickyAppLoader.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <Logging.h>
#include <esp_elf.h>
#include <private/elf_symbol.h>

#include <cstring>
#include <new>

#include "StickyAppFiles.h"

// StickyAppSymbols.c
extern "C" const struct esp_elfsym sticky_app_symbols[];

namespace stickyapps {
namespace {

constexpr char kTag[] = "STICKYAPP";
constexpr char kEntry[] = "sticky_app";

struct FileSource {
  HalFile file;
  size_t size = 0;
};

size_t sourceSize(void* ctx) { return static_cast<FileSource*>(ctx)->size; }

int sourceRead(void* ctx, const size_t offset, void* buffer, const size_t length) {
  auto* source = static_cast<FileSource*>(ctx);
  if (!source->file.seek(offset)) return -1;
  return readThrough(source->file, buffer, length) == static_cast<int>(length) ? 0 : -1;
}

void sourceClose(void* ctx) { static_cast<FileSource*>(ctx)->file.close(); }

}  // namespace

LoadError LoadedApp::load(const char* path) {
  unload();
  FileSource source;
  source.file = Storage.open(path);
  if (!source.file.isOpen()) return LoadError::Open;
  source.size = source.file.size();

  // Registered before the first app links, and kept for every app after it.
  static const bool registered = esp_elf_register_symbol(sticky_app_symbols) == 0;
  if (!registered) LOG_ERR(kTag, "Could not register the app symbols");

  elf_ = new (std::nothrow) esp_elf_t();
  if (!elf_ || esp_elf_init(elf_) != 0) {
    source.file.close();
    unload();
    return LoadError::Relocate;
  }
  // The loader closes the source itself, whether it succeeds or not.
  const elf_source_t reader{sourceSize, sourceRead, sourceClose, &source};
  if (esp_elf_relocate_source(elf_, &reader) != 0) {
    LOG_ERR(kTag, "Could not relocate %s", path);
    unload();
    return LoadError::Relocate;
  }

  StickyAppEntry entry = nullptr;
  for (int i = 0; i < elf_->num; ++i) {
    if (elf_->symtab[i].name && std::strcmp(elf_->symtab[i].name, kEntry) == 0) {
      entry = reinterpret_cast<StickyAppEntry>(elf_->symtab[i].addr);
      break;
    }
  }
  const StickyApp* app = entry ? entry() : nullptr;
  if (!app) {
    unload();
    return LoadError::NoEntry;
  }
  // Checked before any other field. Older versions only lack the fields added after them, and a
  // newer app may rely on calls this firmware does not have.
  if (app->api_version < 1 || app->api_version > STICKY_APP_API_VERSION) {
    LOG_ERR(kTag, "%s wants API %u, firmware has %u", path, static_cast<unsigned>(app->api_version),
            static_cast<unsigned>(STICKY_APP_API_VERSION));
    unload();
    return LoadError::Version;
  }
  if (!app->start || !app->build || !app->action) {
    unload();
    return LoadError::NoEntry;
  }
  app_ = app;
  return LoadError::None;
}

void LoadedApp::unload() {
  app_ = nullptr;
  if (!elf_) return;
  esp_elf_deinit(elf_);
  delete elf_;
  elf_ = nullptr;
}

}  // namespace stickyapps

#endif  // CONFIG_ELF_LOADER
