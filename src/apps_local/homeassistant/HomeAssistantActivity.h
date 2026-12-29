// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Home Assistant: up to six lights, switches or groups from a Home Assistant
// server on the same network, turned on and off from the shelf, and a second
// page that controls one media player.
//
// Network work never runs on the render path. A step is queued, the screen
// that announces it is painted, and the loop runs the step on its next pass,
// the same shape as Instapaper. A tap on a tile flips the tile first, so the
// panel answers before the network does, and the refresh after the call
// corrects it if Home Assistant disagrees.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../../activities/Activity.h"
#include "../ui/SectionNavigation.h"
#include "../ui/ToyboxScreen.h"
#include "HaClient.h"
#include "HaCore.h"

class HomeAssistantActivity final : public Activity {
 public:
  HomeAssistantActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("HomeAssistant", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class View : uint8_t { Home, Group, Brightness, Picker, Player, Sources, PlayerPicker, Busy, Message };
  enum class Step : uint8_t { None, LoadSelected, LoadAll, LoadPlayer, LoadPlayers, Send };

  struct Tap {
    int16_t x = 0;
    int16_t y = 0;
    bool longPress = false;
    // Its key sound already played, when the tap was read.
    bool heard = false;
  };

  void show(View view);
  void repaint();
  // Keeps the taps made while the panel refreshes, so quick presses of a button all count.
  void readTap();
  void handle(const freeink::ui::ActionEvent& event, int tapX);
  // Paints the busy screen, then runs `next` on the following pass.
  void request(Step next, const char* busyMessage);
  // Same, joining Wi-Fi first when the radio is down.
  void needNetwork(Step next, const char* busyMessage);
  void run(Step step);
  void fail(ha::Result result, Step retry, View returnTo = View::Home);
  // `retry` Step::None shows no retry button.
  void message(const char* title, const char* text, Step retry, View returnTo = View::Home);
  void back();

  void tapEntity(const std::string& id, bool longPress);
  // Flips the tile right away, then sends `call` on the next pass.
  void queueCall(const ha::ServiceCall& call);
  // Reads the selected devices once, keeping the flipped tiles until they match the last call.
  void confirmCall();
  void openBrightness(const ha::Entity& light);
  void setBrightness(int percent);
  void togglePick(int index);
  void finishPicking();

  void openPlayerPage();
  void choosePlayer(int index);
  void chooseSource(int index);
  void setVolume(int percent);
  // Shows `player_` as the tap left it, then sends the request on the next pass.
  void queuePlayerCall(ha::PlayerAction action);
  // Reads the player again and redraws only when something changed.
  void checkPlayer();
  void openChoices(View view, int current);
  // Where Back leads from the player list, which has no player page behind it the first time.
  View behindPlayerPicker() const { return playerId_.empty() ? View::Home : View::Player; }

  ha::Config config_;
  std::vector<std::string> selected_;
  // The picker edits a copy, so Back leaves the saved selection as it was.
  std::vector<std::string> picking_;
  std::vector<ha::Entity> entities_;
  std::vector<ha::Entity> all_;

  View view_ = View::Busy;
  View returnView_ = View::Home;
  View messageReturn_ = View::Home;
  Step step_ = Step::None;
  // When the queued step runs, later than now only for a repeated speaker change.
  uint32_t stepAtMs_ = 0;
  int sourceRetriesLeft_ = 0;
  Step retry_ = Step::None;
  ha::ServiceCall pendingCall_;
  // The view the pending call returns to once it is sent.
  View afterCall_ = View::Home;
  int confirmChecksLeft_ = 0;
  uint32_t confirmFromMs_ = 0;
  const char* busyMessage_ = "";
  const char* messageTitle_ = "";
  const char* messageText_ = "";

  std::string groupId_;
  std::string lightId_;
  int page_ = 0;
  int percent_ = 0;
  // The slider waits until the buttons stop being pressed before it sends, so
  // five presses of + are one request instead of five.
  uint32_t brightnessChangedAtMs_ = 0;
  bool brightnessPending_ = false;

  std::string playerId_;
  ha::Player player_;
  std::vector<ha::Entity> players_;
  std::vector<std::string> playerNames_;
  // The row checked in the list of players or sources, -1 for none.
  int choice_ = -1;
  bool playerLoaded_ = false;
  bool playerStale_ = false;
  // Whether `pendingCall_` is for the player, and what it asked for.
  bool playerCall_ = false;
  ha::PlayerAction playerAction_ = ha::PlayerAction::PlayPause;
  int playerChecksLeft_ = 0;
  freeink::ui::ActionId skipping_ = freeink::ui::NO_ACTION;
  uint32_t playerCheckAtMs_ = 0;
  uint32_t volumeChangedAtMs_ = 0;
  bool volumePending_ = false;

  std::vector<Tap> taps_;
  sectionnav::Input navigation_;
  toybox::Interactions interactions_;
  bool interactionsReady_ = false;
};
