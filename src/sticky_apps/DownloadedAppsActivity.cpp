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

#include "../apps_local/Shelf.h"
#include "../apps_local/ui/BackButton.h"
#include "../apps_local/ui/Dashboard.h"
#include "../apps_local/ui/PageIndicator.h"
#include "../apps_local/ui/PixelMenuTheme.h"
#include "../apps_local/ui/ToyboxFonts.h"
#include "../apps_local/ui/ToyboxIcons.h"
#include "../components/SideButtonNavigation.h"
#include "StickyAppActivity.h"

namespace fui = freeink::ui;

namespace {

constexpr char kTag[] = "DOWNLOADEDAPPS";
constexpr char kAppsRoot[] = "/apps";
constexpr char kExtension[] = ".elf";
constexpr int kRowHeight = 64;
constexpr int kGap = 12;

enum : fui::ActionId { ActionOpen = 1, ActionPage };

fui::Rect contentBand(const fui::DeviceContext& device) {
  return pixelui::geometry(device, 12).body.inset(fui::Insets{8, 4, 0, 4});
}

// Room for the page indicator under the rows.
int capacity(const fui::Rect& band) { return std::max(1, (band.height - 56) / (kRowHeight + kGap)); }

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

void DownloadedAppsActivity::open(const int index) {
  if (index < 0 || index >= static_cast<int>(files_.size())) return;
  const std::string path = std::string(kAppsRoot) + "/" + files_[index];
  startActivityForResult(std::make_unique<StickyAppActivity>(renderer, mappedInput, path),
                         [this](const ActivityResult&) {
                           RenderLock lock(*this);
                           // The catalog may have added or removed apps while one was open.
                           const int page = page_;
                           scan();
                           page_ = page;
                           interactionsReady_ = false;
                         });
}

#endif  // CONFIG_ELF_LOADER
