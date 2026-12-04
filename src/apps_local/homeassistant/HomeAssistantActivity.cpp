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

void HomeAssistantActivity::needNetwork(const Step next, const char* busyMessage) {
  if (WiFi.status() == WL_CONNECTED) {
    request(next, busyMessage);
    return;
  }
  WiFi.mode(WIFI_STA);
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this, next, busyMessage](const ActivityResult& result) {
                           RenderLock lock(*this);
                           if (result.isCancelled) {
                             message(tr(STR_HA_TITLE), tr(STR_HA_NEEDS_WIFI), next);
                             return;
                           }
                           request(next, busyMessage);
                         });
}

void HomeAssistantActivity::message(const char* title, const char* text, const Step retry, const View returnTo) {
  messageTitle_ = title;
  messageText_ = text;
  retry_ = retry;
  messageReturn_ = returnTo;
  show(View::Message);
}

void HomeAssistantActivity::fail(const ha::Result result, const Step retry) {
  switch (result) {
    case ha::Result::Unreachable:
      message(tr(STR_HA_TITLE), tr(STR_HA_UNREACHABLE), retry);
      return;
    case ha::Result::Unauthorized:
      message(tr(STR_HA_SETUP_TITLE), tr(STR_HA_UNAUTHORIZED), Step::None);
      return;
    case ha::Result::Failed:
      message(tr(STR_HA_TITLE), tr(STR_HA_FAILED), retry);
      return;
    case ha::Result::Ok:
      return;
  }
}

void HomeAssistantActivity::run(const Step step) {
  switch (step) {
    case Step::LoadAll: {
      const auto result = ha::fetchAll(config_, all_);
      if (result != ha::Result::Ok) return fail(result, Step::LoadAll);
      if (all_.empty()) return message(tr(STR_HA_PICK_TITLE), tr(STR_HA_NONE_FOUND), Step::LoadAll);
      picking_ = selected_;
      page_ = 0;
      show(View::Picker);
      return;
    }
    case Step::LoadSelected: {
      const auto result = ha::fetchSelected(config_, selected_, entities_);
      if (result != ha::Result::Ok) return fail(result, Step::LoadSelected);
      show(View::Home);
      return;
    }
    case Step::Send: {
      const auto result = ha::send(config_, pendingCall_);
      if (result != ha::Result::Ok) return fail(result, Step::Send);
      // A failed refresh after a successful call leaves the optimistic state on
      // screen, which is what Home Assistant was just told to do.
      ha::fetchSelected(config_, selected_, entities_);
      if (view_ == View::Busy || view_ == View::Message) view_ = afterCall_;
      show(view_);
      return;
    }
    case Step::None:
      return;
  }
}

void HomeAssistantActivity::back() {
  switch (view_) {
    case View::Home:
    case View::Busy:
      shelf::leave(renderer, mappedInput);
      return;
    case View::Message:
      // Nothing loaded yet means there is no screen behind the message.
      if (messageReturn_ == View::Home && entities_.empty()) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      show(messageReturn_);
      return;
    case View::Group:
      show(View::Home);
      return;
    case View::Brightness:
      show(returnView_);
      return;
    case View::Picker:
      if (selected_.empty()) {
        shelf::leave(renderer, mappedInput);
        return;
      }
      show(View::Home);
      return;
  }
}

void HomeAssistantActivity::queueCall(const ha::ServiceCall& call) {
  pendingCall_ = call;
  afterCall_ = view_;
  step_ = Step::Send;
  interactionsReady_ = false;
  requestUpdate();
}

void HomeAssistantActivity::tapEntity(const std::string& id, const bool longPress) {
  auto it = std::find_if(entities_.begin(), entities_.end(), [&](const ha::Entity& e) { return e.id == id; });
  if (it == entities_.end() || it->power == ha::Power::Unavailable) return;
  if (it->isGroup()) {
    groupId_ = id;
    page_ = 0;
    show(View::Group);
    return;
  }
  if (longPress && it->dimmable) {
    openBrightness(*it);
    return;
  }
  const bool on = it->power != ha::Power::On;
  it->power = on ? ha::Power::On : ha::Power::Off;
  if (!on) it->brightness = -1;
  queueCall(ha::powerCall(id, on));
}

void HomeAssistantActivity::openBrightness(const ha::Entity& light) {
  lightId_ = light.id;
  percent_ = ha::stepBrightness(light.brightness > 0 ? light.brightness : 100, 0);
  brightnessPending_ = false;
  returnView_ = view_;
  show(View::Brightness);
}

void HomeAssistantActivity::setBrightness(const int percent) {
  percent_ = percent;
  brightnessChangedAtMs_ = millis();
  brightnessPending_ = true;
  interactionsReady_ = false;
  requestUpdate();
}

void HomeAssistantActivity::togglePick(const int index) {
  if (index < 0 || index >= static_cast<int>(all_.size())) return;
  if (ha::toggleSelected(picking_, all_[index].id) == ha::SelectResult::Full) {
    message(tr(STR_HA_PICK_TITLE), tr(STR_HA_PICK_FULL), Step::None, View::Picker);
    return;
  }
  show(View::Picker);
}

void HomeAssistantActivity::finishPicking() {
  if (!ha::saveSelected(picking_)) {
    message(tr(STR_HA_TITLE), tr(STR_HA_SAVE_FAILED), Step::None);
    return;
  }
  selected_ = picking_;
  if (selected_.empty()) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  request(Step::LoadSelected, tr(STR_HA_LOADING));
}

