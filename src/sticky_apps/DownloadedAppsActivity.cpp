// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "DownloadedAppsActivity.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "../activities/plugins/PluginCatalogActivity.h"
#include "../apps_local/Shelf.h"
#include "../apps_local/ui/BackButton.h"
#include "../apps_local/ui/Dashboard.h"
#include "../apps_local/ui/PageIndicator.h"
#include "../apps_local/ui/PixelMenuTheme.h"
#include "../apps_local/ui/ToyboxFonts.h"
#include "../apps_local/ui/ToyboxIcons.h"
#include "../components/SideButtonNavigation.h"
#include "StickyAppActivity.h"
#include "StickyAppsCatalog.h"

namespace fui = freeink::ui;

namespace {

constexpr char kTag[] = "DOWNLOADEDAPPS";
constexpr char kAppsRoot[] = "/apps";
constexpr char kExtension[] = ".elf";
constexpr int kRowHeight = 64;
constexpr int kGap = 12;

enum : fui::ActionId { ActionOpen = 1, ActionPage, ActionGetApps };

fui::Rect contentBand(const fui::DeviceContext& device) {
  return pixelui::geometry(device, 12).body.inset(fui::Insets{8, 4, 0, 4});
}

// The Get apps button sits at the bottom, with the page indicator above it.
fui::Rect getAppsButton(const fui::Rect& band) {
  return fui::makeRect(band.x, band.bottom() - kRowHeight, band.width, kRowHeight);
}

int capacity(const fui::Rect& band) {
  return std::max(1, (band.height - kRowHeight - kGap - 56) / (kRowHeight + kGap));
}

bool isApp(const char* name) {
  const size_t length = std::strlen(name);
  const size_t extension = sizeof(kExtension) - 1;
  return name[0] != '.' && length > extension && strcasecmp(name + length - extension, kExtension) == 0;
}

// "tower-of-hanoi.elf" is listed as "TOWER OF HANOI", the way the shelf names its apps.
std::string titleOf(const std::string& file) {
  std::string title = file.substr(0, file.size() - (sizeof(kExtension) - 1));
  for (char& c : title) c = c == '-' || c == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return title;
}

}  // namespace

std::unique_ptr<Activity> DownloadedAppsActivity::create(GfxRenderer& renderer, MappedInputManager& input) {
  auto activity = makeUniqueNoThrow<DownloadedAppsActivity>(renderer, input);
  if (!activity) LOG_ERR(kTag, "OOM: DownloadedAppsActivity");
  return activity;
}

void DownloadedAppsActivity::onEnter() {
  Activity::onEnter();
  navigation_.begin(mappedInput.isPressed(MappedInputManager::Button::NavNext) ||
                    mappedInput.isPressed(MappedInputManager::Button::NavPrevious));
  toybox::ensureFonts(renderer);
  scan();
  requestUpdate();
}

void DownloadedAppsActivity::scan() {
  files_.clear();
  HalFile root = Storage.open(kAppsRoot);
  if (!root.isOpen() || !root.isDirectory()) return;
  for (;;) {
    HalFile entry = root.openNextFile();
    if (!entry.isOpen()) break;
    char name[64];
    entry.getName(name, sizeof(name));
    if (!entry.isDirectory() && isApp(name)) files_.emplace_back(name);
  }
  std::sort(files_.begin(), files_.end());
  page_ = 0;
}

void DownloadedAppsActivity::openForResult(std::unique_ptr<Activity> activity) {
  startActivityForResult(std::move(activity), [this](const ActivityResult&) {
    RenderLock lock(*this);
    // The catalog may have added or removed apps while the other screen was open.
    const int page = page_;
    scan();
    page_ = page;
    interactionsReady_ = false;
  });
}

void DownloadedAppsActivity::open(const int index) {
  if (index < 0 || index >= static_cast<int>(files_.size())) return;
  openForResult(
      std::make_unique<StickyAppActivity>(renderer, mappedInput, std::string(kAppsRoot) + "/" + files_[index]));
}

void DownloadedAppsActivity::getApps() {
  catalogFailed_ = !stickyapps::installCatalog();
  if (catalogFailed_) {
    interactionsReady_ = false;
    requestUpdate();
    return;
  }
  auto catalog = makeUniqueNoThrow<PluginCatalogActivity>(
      renderer, mappedInput, false, PluginCatalogActivity::Origin::App, stickyapps::kCatalogPlugin);
  if (!catalog) {
    LOG_ERR(kTag, "OOM: PluginCatalogActivity");
    return;
  }
  openForResult(std::move(catalog));
}

void DownloadedAppsActivity::loop() {
  if (!navigation_.capture(mappedInput, millis())) LOG_ERR("APP-NAV", "Navigation queue full");
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  sectionnav::Input::Event nav{};
  const bool hasNav = navigation_.pop(nav);
  const auto band = contentBand(toybox::makeTarget(renderer).deviceContext());
  const int lastPage = std::max(0, (static_cast<int>(files_.size()) - 1) / capacity(band));
  if (hasNav && nav.kind == sectionnav::Input::Kind::Back) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (hasNav && nav.amount != 0) {
    page_ = std::clamp(page_ + (nav.amount > 0 ? 1 : -1), 0, lastPage);
    interactionsReady_ = false;
    requestUpdate();
    return;
  }

  int x = 0, y = 0;
  if (!sidebuttons::poll(interactions_, mappedInput, x, y) || !interactionsReady_) return;
  fui::InputSnapshot tap;
  tap.touchReleased = true;
  tap.touchX = static_cast<int16_t>(x);
  tap.touchY = static_cast<int16_t>(y);
  const auto event = sidebuttons::route(interactions_, tap, mappedInput, *this);
  if (event.action == ActionOpen) {
    open(event.value);
  } else if (event.action == ActionGetApps) {
    getApps();
  } else if (event.action == ActionPage) {
    page_ = std::clamp(page_ + event.value, 0, lastPage);
    interactionsReady_ = false;
    requestUpdate();
  }
}

void DownloadedAppsActivity::render(RenderLock&&) {
  interactions_.setFocusedIndex(-1);
  renderer.clearScreen();
  auto target = toybox::makeTarget(renderer);
  target.setFont(4, toybox::kLibraryFontId);
  pixelui::bindFonts(target, renderer);
  const fui::InputSnapshot noInput{};
  interactionsReady_ = false;
  const auto device = target.deviceContext();
  toybox::Frame frame(target, device, noInput, interactions_);
  toybox::Screen screen(frame);
  pixelui::begin(screen);
  pixelui::Header header;
  header.title = tr(STR_STICKY_APPS_TITLE);
  header.back = device.hasTouch;
  pixelui::header(screen, header);
  backui::publish(header.back, pixelui::geometry(device).back);

  const auto band = contentBand(device);
  const auto getApps = getAppsButton(band);
  dashboard::button(screen, getApps, tr(STR_STICKY_APPS_GET), ActionGetApps, 0, true);
  if (catalogFailed_)
    dashboard::text(screen, fui::makeRect(band.x, getApps.y - kGap - 40, band.width, 40), tr(STR_TOOLS_SAVE_FAILED));
  if (files_.empty()) {
    dashboard::prose(screen, fui::makeRect(band.x, band.y + 24, band.width, getApps.y - band.y - 2 * 48),
                     tr(STR_STICKY_APPS_EMPTY), fui::TextAlign::Left, 8);
  } else {
    const int rows = capacity(band);
    const int pages = (static_cast<int>(files_.size()) + rows - 1) / rows;
    // Apps removed while another screen was open can leave fewer pages than before.
    page_ = std::min(page_, pages - 1);
    const int first = page_ * rows;
    const int count = std::min(rows, static_cast<int>(files_.size()) - first);
    for (int i = 0; i < count; ++i) {
      const auto row = fui::makeRect(band.x, band.y + 8 + i * (kRowHeight + kGap), band.width, kRowHeight);
      dashboard::action(screen, row, titleOf(files_[first + i]).c_str(), ActionOpen, &icon_apps_32, false, first + i);
    }
    if (pages > 1)
      pageui::build(screen, fui::makeRect(band.x, getApps.y - kGap - 48, band.width, 48), page_ + 1, pages, ActionPage,
                    -1, ActionPage, 1);
  }
  interactionsReady_ = true;
  toybox::reportOverflow(interactions_, "DownloadedApps", &renderer);
  renderer.displayBuffer();
}

#endif  // CONFIG_ELF_LOADER
