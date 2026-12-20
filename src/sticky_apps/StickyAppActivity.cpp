// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "StickyAppActivity.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalBuzzer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../DevMode.h"
#include "../SilentRestart.h"
#include "../activities/network/WifiSelectionActivity.h"
#include "../activities/util/KeyboardEntryActivity.h"
#include "../apps_local/Shelf.h"
#include "../apps_local/ui/BackButton.h"
#include "../apps_local/ui/Dashboard.h"
#include "../apps_local/ui/ExtraIcons.h"
#include "../apps_local/ui/FitText.h"
#include "../apps_local/ui/PixelMenuTheme.h"
#include "../apps_local/ui/ToyboxFonts.h"
#include "../apps_local/ui/ToyboxIcons.h"
#include "../components/SideButtonNavigation.h"
#include "../network/HttpDownloader.h"
#include "../util/KeySound.h"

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
bool keepAwake = false;
// Where the finger was at the last touch event sent to the app, while it is down.
bool touchDown = false;
int touchX = 0;
int touchY = 0;
// Measured once on enter, so apps can lay out outside build too.
StickyRect content{};

// ask_text runs inside the app's own callback, so the keyboard opens from the next loop instead.
struct TextRequest {
  bool pending = false;
  std::string title;
  std::string initial;
  uint32_t maxLength = 0;
  int action = 0;
} textRequest;

// fetch runs inside the app's callback too, so the download starts from the next loop.
struct FetchRequest {
  bool pending = false;
  std::string url;
  std::string path;
  int action = 0;
} fetchRequest;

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

void hostHeaderIcon(const char* title, const int icon, const int action) {
  if (!screen) return;
  pixelui::Header header;
  header.title = title;
  header.back = screen->device().hasTouch;
  if (action > 0) {
    header.mark = fui::bitmapFromIcon(icon == STICKY_ICON_SETTINGS ? icon_go_settings_32 : extra_information_32);
    header.markAction = static_cast<fui::ActionId>(action);
  }
  pixelui::header(*screen, header);
  backui::publish(header.back, pixelui::geometry(screen->device()).back);
}

void hostHeader(const char* title) { hostHeaderIcon(title, STICKY_ICON_INFO, 0); }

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

// We skip rects with no area, because the renderer turns a negative size into a column thousands
// of pixels long, and drawing it outlasts the watchdog.
bool hasArea(const StickyRect rect) { return rect.w > 0 && rect.h > 0; }

void hostFill(const StickyRect rect, const bool black) {
  if (screen && hasArea(rect)) screen->target().fill(rectOf(rect), paintOf(black));
}

void hostFrame(const StickyRect rect) {
  if (screen && hasArea(rect)) dashboard::frame(*screen, rectOf(rect));
}

// Lines and discs are drawn a pixel or a row at a time, so we skip ones far past the screen.
bool nearScreen(const int x, const int y) { return x > -1000 && x < 2000 && y > -1000 && y < 2000; }

void hostLine(const int16_t x0, const int16_t y0, const int16_t x1, const int16_t y1, const int16_t width) {
  if (!nearScreen(x0, y0) || !nearScreen(x1, y1)) {
    LOG_ERR(kTag, "Skipped line (%d, %d) to (%d, %d)", x0, y0, x1, y1);
    return;
  }
  if (screen)
    screen->target().line({x0, y0}, {x1, y1}, static_cast<uint8_t>(std::clamp<int16_t>(width, 1, 16)), paintOf(true));
}

void hostDisc(const int16_t cx, const int16_t cy, const int16_t radius, const bool black) {
  if (screen && radius < 1000 && nearScreen(cx, cy))
    toybox::disc(*screen, cx, cy, radius, black ? fui::Color::Black : fui::Color::White);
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
  // We only create the folder when it is missing, because SdFat's mkdir fails on one that exists.
  if ((!Storage.exists(folder) && !Storage.mkdir(folder)) || !Storage.openFileForWrite(kTag, path, file)) return false;
  const bool written = file.write(static_cast<const uint8_t*>(buffer), length) == length;
  file.close();
  return written;
}

void hostLog(const char* message) { LOG_INF(kTag, "%s: %s", running ? running->id : "?", message ? message : ""); }

void hostParagraph(const StickyRect rect, const char* text, const int font, const int align, const int maxLines) {
  if (!screen) return;
  fui::TextStyle style;
  style.font = std::clamp(font, 0, 2);
  style.align = alignOf(align);
  style.color = fui::Color::Black;
  // Bold like titles drawn with text, which go through pixelui::text.
  style.bold = !chrome::lightHeader && style.font == pixelui::kTitle;
  fittext::draw(screen->target(), rectOf(rect), text, style, std::clamp(maxLines, 1, 16));
}

void hostAskText(const char* title, const char* initial, const uint32_t maxLength, const int action) {
  textRequest.pending = true;
  textRequest.title = title ? title : "";
  textRequest.initial = initial ? initial : "";
  textRequest.maxLength = maxLength;
  textRequest.action = action;
}

void hostKeepAwake(const bool on) { keepAwake = on; }

void hostFetch(const char* url, const char* name, const int action) {
  char path[96];
  fetchRequest = {};
  fetchRequest.action = action;
  fetchRequest.pending = true;
  // A bad name still reaches the app as a failed fetch, from the next loop.
  if (url && filePath(name, path, sizeof(path))) {
    fetchRequest.url = url;
    fetchRequest.path = path;
  }
}

void hostBitmap(const StickyRect rect, const uint8_t* bits) {
  if (!screen || !bits || !hasArea(rect)) return;
  const fui::BitmapRef image{bits, static_cast<uint16_t>(rect.w), static_cast<uint16_t>(rect.h), fui::BitmapFormat::BW1,
                             false};
  screen->target().bitmap(rectOf(rect), image, fui::BitmapMode::Center);
}

// A version 1 or 2 app's struct ends before touch, so it is only read for version 3 apps.
void followTouch(const MappedInputManager& input) {
  if (!running || running->api_version < 3 || !running->touch) return;
  int x = 0, y = 0;
  if (input.isScreenTouchHeld(x, y)) {
    if (touchDown && x == touchX && y == touchY) return;
    const int phase = touchDown ? STICKY_TOUCH_MOVE : STICKY_TOUCH_DOWN;
    touchDown = true;
    touchX = x;
    touchY = y;
    running->touch(phase, static_cast<int16_t>(x), static_cast<int16_t>(y));
  } else if (touchDown) {
    touchDown = false;
    running->touch(STICKY_TOUCH_UP, static_cast<int16_t>(touchX), static_cast<int16_t>(touchY));
  }
}

void hostSound(const int sound) {
  if (sound == STICKY_SOUND_ALARM)
    HalBuzzer::alarm(keysound::alarmVolume());
  else
    HalBuzzer::click(keysound::volume());
}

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
    hostParagraph,
    hostAskText,
    hostKeepAwake,
    hostSound,
    hostBitmap,
    hostHeaderIcon,
    hostFetch,
};

}  // namespace

void StickyAppActivity::onEnter() {
  Activity::onEnter();
  navigation_.begin(mappedInput.isPressed(MappedInputManager::Button::NavNext) ||
                    mappedInput.isPressed(MappedInputManager::Button::NavPrevious));
  toybox::ensureFonts(renderer);
  const auto band = contentBand(toybox::makeTarget(renderer).deviceContext());
  content = StickyRect{band.x, band.y, band.width, band.height};
  refreshRequested = false;
  closeRequested = false;
  keepAwake = false;
  touchDown = false;
  textRequest = {};
  fetchRequest = {};
  ownsRadio_ = false;
  switch (loaded_.load(path_.c_str())) {
    case stickyapps::LoadError::None:
      running = loaded_.app();
      running->start(&kHost);
      break;
    case stickyapps::LoadError::Version:
      error_ = tr(STR_STICKY_APP_OUTDATED);
      break;
    default:
      error_ = tr(STR_STICKY_APP_LOAD_FAILED);
      break;
  }
  requestUpdate();
}

void StickyAppActivity::onExit() {
  if (running && running->stop) running->stop();
  running = nullptr;
  keepAwake = false;
  loaded_.unload();
  backui::publish(false, {});
  // We turn the radio off the way Xkcd and Hacker News do, unless Developer Mode turned it on.
  if (ownsRadio_ && WiFi.getMode() != WIFI_MODE_NULL && !devmode::holdsRadio()) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
  Activity::onExit();
}

bool StickyAppActivity::preventAutoSleep() { return keepAwake; }

void StickyAppActivity::back() {
  if (running && running->back && running->back()) return;
  shelf::leave(renderer, mappedInput);
}

void StickyAppActivity::openKeyboard() {
  textRequest.pending = false;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, textRequest.title,
                                                           textRequest.initial, textRequest.maxLength);
  if (!keyboard) {
    LOG_ERR(kTag, "OOM: keyboard");
    return;
  }
  const int action = textRequest.action;
  interactionsReady_ = false;
  startActivityForResult(std::move(keyboard), [this, action](const ActivityResult& result) {
    RenderLock lock(*this);
    // A version 1 app's struct ends before text_entered, so it is only read for version 2 apps.
    if (!result.isCancelled && running && running->api_version >= 2 && running->text_entered)
      running->text_entered(action, std::get<KeyboardResult>(result.data).text.c_str());
    requestUpdate();
  });
}

void StickyAppActivity::startFetch() {
  fetchRequest.pending = false;
  LOG_INF(kTag, "Fetch requested: %s, Wi-Fi %s", fetchRequest.url.c_str(),
          WiFi.status() == WL_CONNECTED ? "connected" : "off");
  if (fetchRequest.path.empty() || WiFi.status() == WL_CONNECTED) {
    downloadQueued_ = true;
    interactionsReady_ = false;
    requestUpdate();
    return;
  }
  ownsRadio_ = true;
  WiFi.mode(WIFI_STA);
  interactionsReady_ = false;
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           backHeldFromPicker_ = mappedInput.isPressed(MappedInputManager::Button::Back);
                           LOG_INF(kTag, "Wi-Fi picker %s", result.isCancelled ? "closed" : "connected");
                           if (result.isCancelled)
                             finishFetch(false);
                           else
                             downloadQueued_ = true;
                         });
}

void StickyAppActivity::download() {
  downloadQueued_ = false;
  const std::string& path = fetchRequest.path;
  bool ok = false;
  if (!path.empty() && ESP.getFreeHeap() >= HttpDownloader::MIN_TLS_FREE_HEAP) {
    Storage.mkdir(path.substr(0, path.rfind('/')).c_str());
    // downloadToFile writes to <path>.part first, so a failed download leaves no file.
    ok = HttpDownloader::downloadToFile(fetchRequest.url, path) == HttpDownloader::OK;
  }
  LOG_INF(kTag, "Fetch %s: %s, status %d", ok ? "done" : "failed", path.c_str(), HttpDownloader::lastStatus());
  finishFetch(ok);
}

// A version 1 to 3 app's struct ends before fetched, so it is only read for version 4 apps.
void StickyAppActivity::finishFetch(const bool ok) {
  RenderLock lock(*this);
  if (running && running->api_version >= 4 && running->fetched) running->fetched(fetchRequest.action, ok);
  interactionsReady_ = false;
  requestUpdate();
}

void StickyAppActivity::loop() {
  if (closeRequested) {
    closeRequested = false;
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (textRequest.pending) {
    openKeyboard();
    return;
  }
  if (fetchRequest.pending) {
    startFetch();
    return;
  }
  if (backHeldFromPicker_) {
    backHeldFromPicker_ = mappedInput.isPressed(MappedInputManager::Button::Back);
    return;
  }
  if (downloadQueued_) {
    download();
    return;
  }
  if (!navigation_.capture(mappedInput, millis())) LOG_ERR("APP-NAV", "Navigation queue full");
  // The app's callbacks run under the render lock, so its state never changes while it builds.
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  if (running && running->tick) running->tick(millis());
  followTouch(mappedInput);
  if (refreshRequested) {
    refreshRequested = false;
    interactionsReady_ = false;
    requestUpdate();
  }
  sectionnav::Input::Event nav{};
  const bool hasNav = navigation_.pop(nav);
  if (hasNav && nav.kind == sectionnav::Input::Kind::Back) {
    back();
    return;
  }
  if (hasNav && nav.amount != 0) {
    if (running && running->nav) running->nav(nav.amount > 0 ? 1 : -1);
    return;
  }

  int x = 0, y = 0;
  const bool held = mappedInput.wasScreenLongPress(x, y);
  if (!held && !sidebuttons::poll(interactions_, mappedInput, x, y)) return;
  if (!interactionsReady_ || !running) return;
  if (held) mappedInput.swallowCurrentTouch();
  fui::InputSnapshot tap;
  tap.longPress = held;
  tap.touchReleased = true;
  tap.touchX = static_cast<int16_t>(x);
  tap.touchY = static_cast<int16_t>(y);
  const auto event = sidebuttons::route(interactions_, tap, mappedInput, *this);
  if (event.action != fui::NO_ACTION) running->action(event.action, event.value, event.longPress);
}

void StickyAppActivity::render(RenderLock&&) {
  interactions_.setFocusedIndex(-1);
  renderer.clearScreen();
  auto target = toybox::makeTarget(renderer);
  target.setFont(4, toybox::kLibraryFontId);
  pixelui::bindFonts(target, renderer);
  const fui::InputSnapshot noInput{};
  interactionsReady_ = false;
  const auto device = target.deviceContext();
  toybox::Frame frame(target, device, noInput, interactions_);
  toybox::Screen built(frame);
  pixelui::begin(built);
  backui::publish(false, {});
  screen = &built;
  if (running) {
    running->build();
  } else {
    hostHeader(tr(STR_STICKY_APPS_TITLE));
    dashboard::prose(built, fui::makeRect(content.x, content.y + 24, content.w, content.h - 48), error_,
                     fui::TextAlign::Left, 8);
  }
  screen = nullptr;
  interactionsReady_ = true;
  toybox::reportOverflow(interactions_, "StickyApp", &renderer);
  renderer.displayBuffer();
}

#endif  // CONFIG_ELF_LOADER
