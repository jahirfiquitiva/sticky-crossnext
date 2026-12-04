#include "HomeAssistantActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>

#include "../../DevMode.h"
#include "../../SilentRestart.h"
#include "../../activities/network/WifiSelectionActivity.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "HaScreens.h"
#include "components/SideButtonNavigation.h"

namespace fui = freeink::ui;

namespace {
constexpr char kTag[] = "HOMEASSISTANT";
constexpr uint32_t kBrightnessSettleMs = 800;
}  // namespace

std::unique_ptr<Activity> HomeAssistantActivity::create(GfxRenderer& renderer, MappedInputManager& input) {
  auto activity = makeUniqueNoThrow<HomeAssistantActivity>(renderer, input);
  if (!activity) LOG_ERR(kTag, "OOM: HomeAssistantActivity");
  return activity;
}

void HomeAssistantActivity::onEnter() {
  Activity::onEnter();
  navigation_.begin(mappedInput.isPressed(MappedInputManager::Button::NavNext) ||
                    mappedInput.isPressed(MappedInputManager::Button::NavPrevious));
  toybox::ensureFonts(renderer);
  switch (ha::loadConfig(config_)) {
    case ha::ConfigResult::Missing:
      message(tr(STR_HA_SETUP_TITLE), tr(STR_HA_NO_CONFIG), Step::None);
      return;
    case ha::ConfigResult::Invalid:
      message(tr(STR_HA_SETUP_TITLE), tr(STR_HA_BAD_CONFIG), Step::None);
      return;
    case ha::ConfigResult::Ok:
      break;
  }
  ha::loadSelected(selected_);
  needNetwork(selected_.empty() ? Step::LoadAll : Step::LoadSelected, tr(STR_HA_LOADING));
}

void HomeAssistantActivity::onExit() {
  Activity::onExit();
  // The radio has to come down before the activity does, as in Instapaper,
  // unless Developer Mode brought it up and still needs it.
  if (WiFi.getMode() != WIFI_MODE_NULL && !devmode::holdsRadio()) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void HomeAssistantActivity::show(const View view) {
  view_ = view;
  interactionsReady_ = false;
  requestUpdate();
}

void HomeAssistantActivity::request(const Step next, const char* busyMessage) {
  busyMessage_ = busyMessage;
  step_ = next;
  show(View::Busy);
}

