// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "AppStoreActivity.h"

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../activities/plugins/PluginCatalogActivity.h"
#include "../activities/util/ConfirmationActivity.h"
#include "../apps_local/Shelf.h"
#include "../apps_local/ui/BackButton.h"
#include "../apps_local/ui/Dashboard.h"
#include "../apps_local/ui/NavigationIcons.h"
#include "../apps_local/ui/PageIndicator.h"
#include "../apps_local/ui/PixelMenuTheme.h"
#include "../apps_local/ui/ToyboxFonts.h"
#include "../components/SideButtonNavigation.h"
#include "BundledApps.h"
#include "StickyAppDetails.h"
#include "StickyAppsCatalog.h"

namespace fui = freeink::ui;

namespace {

constexpr char kTag[] = "APPSTORE";
constexpr int kRowHeight = 64;
constexpr int kGap = 12;

enum : fui::ActionId { ActionDelete = 1, ActionPage, ActionGetApps };

fui::Rect contentBand(const fui::DeviceContext& device) {
  return pixelui::geometry(device, 12).body.inset(fui::Insets{8, 4, 0, 4});
}

// The Get apps and games button sits at the bottom, with the page indicator above it.
fui::Rect getAppsButton(const fui::Rect& band) {
  return fui::makeRect(band.x, band.bottom() - kRowHeight, band.width, kRowHeight);
}

int capacity(const fui::Rect& band) {
  return std::max(1, (band.height - kRowHeight - kGap - 56) / (kRowHeight + kGap));
}

}  // namespace

std::unique_ptr<Activity> AppStoreActivity::create(GfxRenderer& renderer, MappedInputManager& input) {
  auto activity = makeUniqueNoThrow<AppStoreActivity>(renderer, input);
  if (!activity) LOG_ERR(kTag, "OOM: AppStoreActivity");
  return activity;
}

void AppStoreActivity::onEnter() {
  Activity::onEnter();
  navigation_.begin(mappedInput.isPressed(MappedInputManager::Button::NavNext) ||
                    mappedInput.isPressed(MappedInputManager::Button::NavPrevious));
  toybox::ensureFonts(renderer);
  scan();
  requestUpdate();
}

void AppStoreActivity::onExit() {
  shelf::refresh();
  Activity::onExit();
}

void AppStoreActivity::scan() {
  stickyapps::AppDetailsCache cache;
  stickyapps::sortByType(cache);
  apps_ = stickyapps::list(stickyapps::kGamesFolder, cache);
  gameCount_ = apps_.size();
  // Bundled apps are only hidden from the shelf, like the built-in ones, so we leave them out here.
  const size_t folderLength = std::strlen(stickyapps::kAppsFolder) + 1;
  for (auto& app : stickyapps::list(stickyapps::kAppsFolder, cache))
    if (!stickyapps::isBundled(app.path.c_str() + folderLength)) apps_.push_back(std::move(app));
}

void AppStoreActivity::confirmDelete(const int index) {
  if (index < 0 || index >= static_cast<int>(apps_.size())) return;
  char message[128];
  std::snprintf(message, sizeof(message), tr(STR_STICKY_APP_DELETE_CONFIRM), apps_[index].title.c_str());
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_STICKY_APP_DELETE_TITLE),
                                                              message, tr(STR_CANCEL), tr(STR_DELETE));
  if (!confirmation) {
    LOG_ERR(kTag, "OOM: delete confirmation");
    return;
  }
  const std::string path = apps_[index].path;
  startActivityForResult(std::move(confirmation), [this, path](const ActivityResult& result) {
    RenderLock lock(*this);
    if (!result.isCancelled && !Storage.remove(path.c_str())) LOG_ERR(kTag, "Could not delete %s", path.c_str());
    scan();
    interactionsReady_ = false;
  });
}

void AppStoreActivity::getApps() {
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
  startActivityForResult(std::move(catalog), [this](const ActivityResult&) {
    RenderLock lock(*this);
    // The catalog may have downloaded apps while it was open.
    scan();
    interactionsReady_ = false;
  });
}

void AppStoreActivity::loop() {
  if (!navigation_.capture(mappedInput, millis())) LOG_ERR("APP-NAV", "Navigation queue full");
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  sectionnav::Input::Event nav{};
  const bool hasNav = navigation_.pop(nav);
  const auto band = contentBand(toybox::makeTarget(renderer).deviceContext());
  const int lastPage = std::max(0, (static_cast<int>(apps_.size()) - 1) / capacity(band));
  if (hasNav && nav.kind == sectionnav::Input::Kind::Back) {
    finish();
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
  if (event.action == ActionDelete) {
    confirmDelete(event.value);
  } else if (event.action == ActionGetApps) {
    getApps();
  } else if (event.action == ActionPage) {
    page_ = std::clamp(page_ + event.value, 0, lastPage);
    interactionsReady_ = false;
    requestUpdate();
  }
}

void AppStoreActivity::render(RenderLock&&) {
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
  if (apps_.empty()) {
    dashboard::prose(screen, fui::makeRect(band.x, band.y + 24, band.width, getApps.y - band.y - 2 * 48),
                     tr(STR_STICKY_APPS_EMPTY), fui::TextAlign::Left, 8);
  } else {
    const int rows = capacity(band);
    const int pages = (static_cast<int>(apps_.size()) + rows - 1) / rows;
    // A deleted app can leave fewer pages than before.
    page_ = std::min(page_, pages - 1);
    const int first = page_ * rows;
    const int count = std::min(rows, static_cast<int>(apps_.size()) - first);
    for (int i = 0; i < count; ++i) {
      const auto row = fui::makeRect(band.x, band.y + 8 + i * (kRowHeight + kGap), band.width, kRowHeight);
      const int index = first + i;
      const auto* icon = index < static_cast<int>(gameCount_) ? &navicons::Games32 : &navicons::Apps32;
      dashboard::action(screen, row, apps_[index].title.c_str(), ActionDelete, icon, false, index);
    }
    if (pages > 1)
      pageui::build(screen, fui::makeRect(band.x, getApps.y - kGap - 48, band.width, 48), page_ + 1, pages, ActionPage,
                    -1, ActionPage, 1);
  }
  interactionsReady_ = true;
  toybox::reportOverflow(interactions_, "AppStore", &renderer);
  renderer.displayBuffer();
}

#endif  // CONFIG_ELF_LOADER
