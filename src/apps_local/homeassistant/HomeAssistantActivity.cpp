// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "HomeAssistantActivity.h"

#include <BoardConfig.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>

#include "../../DevMode.h"
#include "../../HapticFeedback.h"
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
// Six checks a second apart, enough for a cloud device such as Tuya to report its new state.
constexpr int kConfirmChecks = 6;
constexpr size_t kMaxTaps = 8;
constexpr uint32_t kConfirmIntervalMs = 1000;
constexpr int kPlayerChecks = 3;
constexpr uint32_t kPlayerCheckMs = 10000;
// Taps wait while a check runs, so we check less often once Home Assistant stops answering.
constexpr uint32_t kPlayerRetryMs = 30000;
constexpr uint32_t kPlayerTimeoutMs = 5000;
constexpr int kSourceRetries = 2;
constexpr uint32_t kSourceRetryMs = 2000;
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
  playerId_ = ha::loadPlayerId();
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
  // A tap meant for the previous screen must not reach this one.
  taps_.clear();
  repaint();
}

void HomeAssistantActivity::repaint() {
  interactionsReady_ = false;
  requestUpdate();
}

void HomeAssistantActivity::readTap() {
  int x = 0, y = 0;
  const bool tiles = view_ == View::Home || view_ == View::Group;
  const bool held = tiles && mappedInput.wasScreenLongPress(x, y);
  if (held) mappedInput.swallowCurrentTouch();
  if ((!held && !mappedInput.wasScreenTapped(x, y)) || taps_.size() >= kMaxTaps) return;
  Tap tap{static_cast<int16_t>(x), static_cast<int16_t>(y), held, false};
  // The table is complete while the panel refreshes, so the sound does not wait for the refresh.
  for (size_t n = 0; interactionsReady_ && !tap.heard && n < interactions_.count(); ++n)
    tap.heard = interactions_.data()[n].rect.contains(tap.x, tap.y);
  if (tap.heard) haptic_feedback::touchAction(held);
  taps_.push_back(tap);
}

void HomeAssistantActivity::request(const Step next, const char* busyMessage) {
  busyMessage_ = busyMessage;
  step_ = next;
  stepAtMs_ = millis();
  confirmChecksLeft_ = 0;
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

void HomeAssistantActivity::fail(const ha::Result result, const Step retry, const View returnTo) {
  switch (result) {
    case ha::Result::Unreachable:
      message(tr(STR_HA_TITLE), tr(STR_HA_UNREACHABLE), retry, returnTo);
      return;
    case ha::Result::Unauthorized:
      message(tr(STR_HA_SETUP_TITLE), tr(STR_HA_UNAUTHORIZED), Step::None, returnTo);
      return;
    case ha::Result::Failed:
      message(tr(STR_HA_TITLE), tr(STR_HA_FAILED), retry, returnTo);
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
    case Step::LoadPlayers: {
      const auto result = ha::fetchPlayers(config_, players_);
      if (result != ha::Result::Ok) return fail(result, Step::LoadPlayers, behindPlayerPicker());
      if (players_.empty())
        return message(tr(STR_HA_PLAYERS_TITLE), tr(STR_HA_NO_PLAYERS), Step::LoadPlayers, behindPlayerPicker());
      playerNames_.clear();
      int current = -1;
      for (const auto& player : players_) {
        if (player.id == playerId_) current = static_cast<int>(playerNames_.size());
        playerNames_.push_back(player.name);
      }
      openChoices(View::PlayerPicker, current);
      return;
    }
    case Step::LoadPlayer: {
      const auto result = ha::fetchPlayer(config_, playerId_, player_, kPlayerTimeoutMs);
      if (result != ha::Result::Ok) return fail(result, Step::LoadPlayer);
      playerLoaded_ = true;
      playerStale_ = false;
      playerCheckAtMs_ = millis() + kPlayerCheckMs;
      show(View::Player);
      return;
    }
    case Step::Send: {
      const auto result = ha::send(config_, pendingCall_);
      if (playerCall_) {
        // A failed call leaves the tapped state on the screen, so we read the real one either way.
        playerCheckAtMs_ = millis();
        // Spotify can answer "not found" the first time we move the music to a speaker, and accept
        // the same request seconds later. Moving it twice changes nothing, so we repeat it.
        if (result == ha::Result::Failed && playerAction_ == ha::PlayerAction::Source && sourceRetriesLeft_ > 0) {
          --sourceRetriesLeft_;
          step_ = Step::Send;
          stepAtMs_ = millis() + kSourceRetryMs;
          return;
        }
        sourceRetriesLeft_ = kSourceRetries;
        if (result != ha::Result::Ok) {
          skipping_ = fui::NO_ACTION;
          return fail(result, Step::Send, View::Player);
        }
        playerChecksLeft_ = kPlayerChecks;
        if (view_ == View::Busy || view_ == View::Message) show(View::Player);
        return;
      }
      if (result != ha::Result::Ok) return fail(result, Step::Send);
      // Home Assistant answers before a cloud device reports its new state, so reading it now
      // would put the old state back on the tile. The flipped tile stays until a check confirms it.
      confirmChecksLeft_ = kConfirmChecks;
      confirmFromMs_ = millis();
      if (view_ == View::Busy || view_ == View::Message)
        show(afterCall_);
      else
        repaint();
      return;
    }
    case Step::None:
      return;
  }
}

void HomeAssistantActivity::back() {
  switch (view_) {
    case View::Home:
    case View::Player:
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
    case View::Sources:
      show(View::Player);
      return;
    case View::PlayerPicker:
      show(behindPlayerPicker());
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
  playerCall_ = false;
  confirmChecksLeft_ = 0;
  afterCall_ = view_;
  step_ = Step::Send;
  stepAtMs_ = millis();
  repaint();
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
  // Home has nothing to show without a device, and Back already leaves the app.
  if (picking_.empty()) return;
  if (!ha::saveSelected(picking_)) {
    message(tr(STR_HA_TITLE), tr(STR_HA_SAVE_FAILED), Step::None);
    return;
  }
  selected_ = picking_;
  request(Step::LoadSelected, tr(STR_HA_LOADING));
}

void HomeAssistantActivity::openPlayerPage() {
  if (playerId_.empty()) return needNetwork(Step::LoadPlayers, tr(STR_HA_LOADING_PLAYER));
  if (!playerLoaded_) return needNetwork(Step::LoadPlayer, tr(STR_HA_LOADING_PLAYER));
  playerCheckAtMs_ = millis();
  show(View::Player);
}

void HomeAssistantActivity::openChoices(const View view, const int current) {
  choice_ = current;
  page_ = std::max(0, current) / haui::pickerCapacity();
  show(view);
}

void HomeAssistantActivity::choosePlayer(const int index) {
  if (index < 0 || index >= static_cast<int>(players_.size())) return;
  if (!ha::savePlayerId(players_[index].id)) {
    message(tr(STR_HA_TITLE), tr(STR_HA_SAVE_FAILED), Step::None, behindPlayerPicker());
    return;
  }
  playerId_ = players_[index].id;
  playerLoaded_ = false;
  playerChecksLeft_ = 0;
  skipping_ = fui::NO_ACTION;
  volumePending_ = false;
  needNetwork(Step::LoadPlayer, tr(STR_HA_LOADING_PLAYER));
}

void HomeAssistantActivity::chooseSource(const int index) {
  if (index < 0 || index >= static_cast<int>(player_.sources.size())) return;
  player_.source = player_.sources[index];
  view_ = View::Player;
  queuePlayerCall(ha::PlayerAction::Source);
}

void HomeAssistantActivity::setVolume(const int percent) {
  player_.volume = percent;
  volumeChangedAtMs_ = millis();
  volumePending_ = true;
  requestUpdate();
}

void HomeAssistantActivity::queuePlayerCall(const ha::PlayerAction action) {
  queueCall(ha::playerCall(playerId_, action, player_));
  playerCall_ = true;
  playerAction_ = action;
  sourceRetriesLeft_ = kSourceRetries;
  skipping_ = action == ha::PlayerAction::Previous ? haui::ActionPrevious
              : action == ha::PlayerAction::Next   ? haui::ActionNext
                                                   : fui::NO_ACTION;
  playerChecksLeft_ = 0;
}

void HomeAssistantActivity::checkPlayer() {
  ha::Player latest;
  const bool ok =
      WiFi.status() == WL_CONNECTED && ha::fetchPlayer(config_, playerId_, latest, kPlayerTimeoutMs) == ha::Result::Ok;
  if (playerChecksLeft_ > 0) {
    --playerChecksLeft_;
    if (ok && ha::settled(playerAction_, player_, latest)) playerChecksLeft_ = 0;
  }
  if (playerChecksLeft_ > 0) {
    playerCheckAtMs_ = millis() + kConfirmIntervalMs;
    return;
  }
  playerCheckAtMs_ = millis() + (ok ? kPlayerCheckMs : kPlayerRetryMs);
  if (skipping_ == fui::NO_ACTION && playerStale_ == !ok && (!ok || latest == player_)) return;
  RenderLock lock(*this);
  if (ok) player_ = std::move(latest);
  playerStale_ = !ok;
  skipping_ = fui::NO_ACTION;
  repaint();
}

void HomeAssistantActivity::confirmCall() {
  --confirmChecksLeft_;
  confirmFromMs_ = millis();
  std::vector<ha::Entity> latest;
  if (ha::fetchSelected(config_, selected_, latest) != ha::Result::Ok) return;
  // After the last check, what Home Assistant reports wins even if the device never changed.
  if (!ha::confirms(latest, pendingCall_) && confirmChecksLeft_ > 0) return;
  confirmChecksLeft_ = 0;
  entities_ = std::move(latest);
  repaint();
}

void HomeAssistantActivity::loop() {
  readTap();
  // The queued step runs once the screen announcing it is on the panel.
  if (step_ != Step::None && static_cast<int32_t>(millis() - stepAtMs_) >= 0) {
    const Step step = step_;
    step_ = Step::None;
    run(step);
    return;
  }
  if (confirmChecksLeft_ > 0 && millis() - confirmFromMs_ >= kConfirmIntervalMs) {
    confirmCall();
    return;
  }
  if (view_ == View::Player && step_ == Step::None) {
    if (volumePending_) {
      if (millis() - volumeChangedAtMs_ >= kBrightnessSettleMs) {
        volumePending_ = false;
        queuePlayerCall(ha::PlayerAction::Volume);
        return;
      }
    } else if (static_cast<int32_t>(millis() - playerCheckAtMs_) >= 0) {
      checkPlayer();
      return;
    }
  }
  if (view_ == View::Brightness && brightnessPending_ && millis() - brightnessChangedAtMs_ >= kBrightnessSettleMs) {
    brightnessPending_ = false;
    auto it = std::find_if(entities_.begin(), entities_.end(), [&](const ha::Entity& e) { return e.id == lightId_; });
    if (it != entities_.end()) {
      it->power = ha::Power::On;
      it->brightness = percent_;
    }
    queueCall(ha::brightnessCall(lightId_, percent_));
    return;
  }

  if (!navigation_.capture(mappedInput, millis())) LOG_ERR("APP-NAV", "Navigation queue full");
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  sectionnav::Input::Event nav{};
  const bool hasNav = navigation_.pop(nav);
  if (hasNav && nav.kind == sectionnav::Input::Kind::Back) {
    back();
    return;
  }
  // Without a touch screen, the side buttons have to reach the tiles, so they keep moving the focus.
  if ((view_ == View::Home || view_ == View::Player) && BoardConfig::hasTouch() && hasNav &&
      nav.kind != sectionnav::Input::Kind::Confirm) {
    if (nav.amount > 0 && view_ == View::Home) openPlayerPage();
    if (nav.amount < 0 && view_ == View::Player) show(View::Home);
    return;
  }
  const bool choices = view_ == View::Sources || view_ == View::PlayerPicker;
  const bool paged = view_ == View::Group || view_ == View::Picker || choices;
  if (paged && hasNav && nav.amount != 0) {
    const int capacity = view_ == View::Group ? haui::groupCapacity() : haui::pickerCapacity();
    const ha::Entity* group = ha::find(entities_, groupId_);
    const size_t count = view_ == View::Picker         ? all_.size()
                         : view_ == View::Sources      ? player_.sources.size()
                         : view_ == View::PlayerPicker ? playerNames_.size()
                         : group                       ? group->members.size()
                                                       : 0;
    const int total = static_cast<int>(count);
    page_ = std::clamp(page_ + (nav.amount > 0 ? 1 : -1), 0, std::max(0, (total - 1) / capacity));
    show(view_);
    return;
  }

  if (taps_.empty()) {
    int x = 0, y = 0;
    if (!sidebuttons::poll(interactions_, mappedInput, x, y) || !interactionsReady_) return;
    fui::InputSnapshot press;
    press.touchReleased = true;
    press.touchX = static_cast<int16_t>(x);
    press.touchY = static_cast<int16_t>(y);
    handle(sidebuttons::route(interactions_, press, mappedInput, *this), x);
    return;
  }
  // Several presses of + are added up before the next refresh.
  while (!taps_.empty() && interactionsReady_ && step_ == Step::None) {
    const Tap tap = taps_.front();
    taps_.erase(taps_.begin());
    fui::InputSnapshot touch;
    touch.longPress = tap.longPress;
    touch.touchReleased = true;
    touch.touchX = tap.x;
    touch.touchY = tap.y;
    const auto event = sidebuttons::route(interactions_, touch, mappedInput, *this);
    if (event && !tap.heard) haptic_feedback::touchAction(tap.longPress);
    handle(event, tap.x);
  }
}

void HomeAssistantActivity::handle(const fui::ActionEvent& event, const int tapX) {
  switch (event.action) {
    case haui::ActionBack:
      back();
      return;
    case haui::ActionEdit:
      request(Step::LoadAll, tr(STR_HA_LOADING));
      return;
    case haui::ActionRefresh:
      request(Step::LoadSelected, tr(STR_HA_LOADING));
      return;
    case haui::ActionTile:
      if (event.value >= 0 && event.value < static_cast<int>(selected_.size()))
        tapEntity(selected_[event.value], event.longPress);
      return;
    case haui::ActionMember: {
      const ha::Entity* group = ha::find(entities_, groupId_);
      if (group && event.value >= 0 && event.value < static_cast<int>(group->members.size()))
        tapEntity(group->members[event.value], event.longPress);
      return;
    }
    case haui::ActionAll: {
      const ha::Entity* group = ha::find(entities_, groupId_);
      if (!group) return;
      const bool on = event.value == 1;
      for (const auto& id : group->members) {
        auto it = std::find_if(entities_.begin(), entities_.end(), [&](const ha::Entity& e) { return e.id == id; });
        if (it != entities_.end() && it->power != ha::Power::Unavailable)
          it->power = on ? ha::Power::On : ha::Power::Off;
      }
      queueCall(ha::powerCall(groupId_, on));
      return;
    }
    case haui::ActionPower: {
      brightnessPending_ = false;
      auto it = std::find_if(entities_.begin(), entities_.end(), [&](const ha::Entity& e) { return e.id == lightId_; });
      if (it != entities_.end()) it->power = event.value == 1 ? ha::Power::On : ha::Power::Off;
      queueCall(event.value == 1 ? ha::brightnessCall(lightId_, percent_) : ha::powerCall(lightId_, false));
      return;
    }
    case haui::ActionStep:
      setBrightness(ha::stepBrightness(percent_, event.value));
      return;
    case haui::ActionSlider: {
      const auto track = haui::sliderTrack(toybox::makeTarget(renderer).deviceContext());
      setBrightness(ha::brightnessAt(tapX - track.x, track.width));
      return;
    }
    case haui::ActionPick:
      togglePick(event.value);
      return;
    case haui::ActionPage:
      page_ = std::max(0, page_ + event.value);
      show(view_);
      return;
    case haui::ActionTurnPage:
      if (event.value == 2) return openPlayerPage();
      show(View::Home);
      return;
    case haui::ActionEditPlayer:
      needNetwork(Step::LoadPlayers, tr(STR_HA_LOADING_PLAYER));
      return;
    case haui::ActionPlayPause:
      player_.state = player_.state == ha::PlayState::Playing ? ha::PlayState::Paused : ha::PlayState::Playing;
      queuePlayerCall(ha::PlayerAction::PlayPause);
      return;
    case haui::ActionPrevious:
      queuePlayerCall(ha::PlayerAction::Previous);
      return;
    case haui::ActionNext:
      queuePlayerCall(ha::PlayerAction::Next);
      return;
    case haui::ActionVolume:
      setVolume(ha::stepVolume(player_.volume, event.value));
      return;
    case haui::ActionSources: {
      const auto it = std::find(player_.sources.begin(), player_.sources.end(), player_.source);
      openChoices(View::Sources, it == player_.sources.end() ? -1 : static_cast<int>(it - player_.sources.begin()));
      return;
    }
    case haui::ActionChoose:
      if (view_ == View::Sources) return chooseSource(event.value);
      choosePlayer(event.value);
      return;
    case haui::ActionDone:
      finishPicking();
      return;
    case haui::ActionRetry:
      needNetwork(retry_, retry_ == Step::Send ? tr(STR_HA_SENDING) : tr(STR_HA_LOADING));
      return;
    default:
      return;
  }
}

void HomeAssistantActivity::render(RenderLock&&) {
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
  const ha::Entity* group = ha::find(entities_, groupId_);
  const ha::Entity* light = ha::find(entities_, lightId_);
  switch (view_) {
    case View::Home:
      haui::buildHome(screen, {&selected_, &entities_});
      break;
    case View::Group:
      if (group) haui::buildGroup(screen, {group, &entities_, page_});
      break;
    case View::Brightness:
      if (light) haui::buildBrightness(screen, *light, percent_);
      break;
    case View::Picker:
      haui::buildPicker(screen, {&all_, &picking_, page_});
      break;
    case View::Player:
      haui::buildPlayer(screen, {&player_, playerStale_, skipping_});
      break;
    case View::Sources:
      haui::buildChoices(screen, {tr(STR_HA_SOURCES_TITLE), &player_.sources, choice_, page_, tr(STR_HA_NO_SOURCES)});
      break;
    case View::PlayerPicker:
      haui::buildChoices(screen, {tr(STR_HA_PLAYERS_TITLE), &playerNames_, choice_, page_, tr(STR_HA_NO_PLAYERS)});
      break;
    case View::Busy:
      haui::buildBusy(screen, busyMessage_);
      break;
    case View::Message:
      haui::buildMessage(screen, messageTitle_, messageText_, retry_ == Step::None ? fui::NO_ACTION : haui::ActionRetry,
                         tr(STR_UI_TRY_AGAIN_B2CA91));
      break;
  }
  interactionsReady_ = true;
  toybox::reportOverflow(interactions_, "HomeAssistant", &renderer);
  renderer.displayBuffer();
}
