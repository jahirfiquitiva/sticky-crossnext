#include "StickyAppActivity.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../apps_local/ui/BackButton.h"
#include "../apps_local/ui/Dashboard.h"
#include "../apps_local/ui/PixelMenuTheme.h"
#include "../apps_local/ui/ToyboxFonts.h"
#include "../components/SideButtonNavigation.h"

namespace fui = freeink::ui;

namespace {

constexpr char kTag[] = "STICKYAPP";
constexpr char kAppsRoot[] = "/apps";

// The host table is plain C, so the app's callbacks reach the screen through these. Only one
// app runs at a time, and `screen` is set only while the app's build runs.
toybox::Screen* screen = nullptr;
const StickyApp* running = nullptr;
bool refreshRequested = false;
bool closeRequested = false;
// Measured once on enter, so apps can lay out outside build too.
StickyRect content{};

fui::Rect rectOf(const StickyRect r) { return fui::makeRect(r.x, r.y, r.w, r.h); }

fui::Paint paintOf(const bool black) { return fui::Paint::solid(black ? fui::Color::Black : fui::Color::White); }

fui::TextAlign alignOf(const int align) {
  if (align == STICKY_ALIGN_LEFT) return fui::TextAlign::Left;
  if (align == STICKY_ALIGN_RIGHT) return fui::TextAlign::Right;
  return fui::TextAlign::Center;
}

fui::Rect contentBand(const fui::DeviceContext& device) {
  return pixelui::geometry(device, 12).body.inset(fui::Insets{8, 4, 0, 4});
}

// Files stay in the app's own folder, so an app cannot read or replace anything else on the card.
bool filePath(const char* name, char* out, const size_t size) {
  if (!running || !name || !*name || std::strchr(name, '/') || std::strstr(name, "..")) return false;
  return std::snprintf(out, size, "%s/%s/%s", kAppsRoot, running->id, name) < static_cast<int>(size);
}

StickyRect hostContent() { return content; }

void hostHeader(const char* title) {
  if (!screen) return;
  pixelui::Header header;
  header.title = title;
  header.back = screen->device().hasTouch;
  pixelui::header(*screen, header);
  backui::publish(header.back, pixelui::geometry(screen->device()).back);
}

void hostText(const StickyRect rect, const char* text, const int font, const int align) {
  if (screen) dashboard::text(*screen, rectOf(rect), text, std::clamp(font, 0, 2), alignOf(align));
}

void hostButton(const StickyRect rect, const char* label, const int action, const int value, const bool filled) {
  if (screen && action > 0)
    dashboard::button(*screen, rectOf(rect), label, static_cast<fui::ActionId>(action), value, filled);
}

void hostHit(const StickyRect rect, const int action, const int value) {
  if (screen && action > 0) dashboard::hit(*screen, rectOf(rect), static_cast<fui::ActionId>(action), value);
}

void hostFill(const StickyRect rect, const bool black) {
  if (screen) screen->target().fill(rectOf(rect), paintOf(black));
}

void hostFrame(const StickyRect rect) {
  if (screen) dashboard::frame(*screen, rectOf(rect));
}

void hostLine(const int16_t x0, const int16_t y0, const int16_t x1, const int16_t y1, const int16_t width) {
  if (screen)
    screen->target().line({x0, y0}, {x1, y1}, static_cast<uint8_t>(std::clamp<int16_t>(width, 1, 16)), paintOf(true));
}

void hostDisc(const int16_t cx, const int16_t cy, const int16_t radius, const bool black) {
  if (screen) toybox::disc(*screen, cx, cy, radius, black ? fui::Color::Black : fui::Color::White);
}

void hostRefresh() { refreshRequested = true; }
uint32_t hostMillis() { return millis(); }
void hostClose() { closeRequested = true; }

bool hostLoad(const char* name, void* buffer, const uint32_t capacity, uint32_t* length) {
  char path[96];
  HalFile file;
  if (!buffer || !filePath(name, path, sizeof(path)) || !Storage.openFileForRead(kTag, path, file)) return false;
  const int read = file.read(buffer, capacity);
  file.close();
  if (read < 0) return false;
  if (length) *length = static_cast<uint32_t>(read);
  return true;
}

bool hostSave(const char* name, const void* buffer, const uint32_t length) {
  char path[96];
  if (!buffer || !filePath(name, path, sizeof(path))) return false;
  char folder[64];
  std::snprintf(folder, sizeof(folder), "%s/%s", kAppsRoot, running->id);
  HalFile file;
  if (!Storage.mkdir(folder) || !Storage.openFileForWrite(kTag, path, file)) return false;
  const bool written = file.write(static_cast<const uint8_t*>(buffer), length) == length;
  file.close();
  return written;
}

void hostLog(const char* message) { LOG_INF(kTag, "%s: %s", running ? running->id : "?", message ? message : ""); }

const StickyHost kHost{
    STICKY_APP_API_VERSION,
    hostContent,
    hostHeader,
    hostText,
    hostButton,
    hostHit,
    hostFill,
    hostFrame,
    hostLine,
    hostDisc,
    hostRefresh,
    hostMillis,
    hostClose,
    hostLoad,
    hostSave,
    hostLog,
};

}  // namespace

#endif  // CONFIG_ELF_LOADER
