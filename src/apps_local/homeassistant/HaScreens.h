// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include <string>
#include <vector>

#include "../ui/ToyboxScreen.h"
#include "HaCore.h"

namespace haui {
namespace fui = freeink::ui;

enum : fui::ActionId {
  ActionBack = 1,
  ActionEdit,
  ActionRefresh,
  ActionTile,
  ActionMember,
  ActionAll,
  ActionPower,
  ActionStep,
  ActionSlider,
  ActionPick,
  ActionPage,
  ActionDone,
  ActionRetry,
  ActionTurnPage,
  ActionEditPlayer,
  ActionPlayPause,
  ActionPrevious,
  ActionNext,
  ActionVolume,
  ActionSources,
  ActionChoose,
};

// The selected tiles, in the order they were picked.
struct HomeModel {
  const std::vector<std::string>* selected = nullptr;
  const std::vector<ha::Entity>* entities = nullptr;
};

struct GroupModel {
  const ha::Entity* group = nullptr;
  const std::vector<ha::Entity>* entities = nullptr;
  int page = 0;
};

struct PickerModel {
  const std::vector<ha::Entity>* entities = nullptr;
  const std::vector<std::string>* selected = nullptr;
  int page = 0;
};

struct PlayerModel {
  const ha::Player* player = nullptr;
  // The last check failed, so the screen says that what it shows may be old.
  bool stale = false;
  // The skip button that was pressed, filled until the new song arrives.
  fui::ActionId skipping = fui::NO_ACTION;
};

// A list where one row is chosen, for the player and for where it plays.
struct ChoiceModel {
  const char* title = "";
  const std::vector<std::string>* names = nullptr;
  // -1 when none is chosen yet.
  int current = -1;
  int page = 0;
  const char* emptyMessage = "";
};

int groupCapacity();
int pickerCapacity();

void buildHome(toybox::Screen& screen, const HomeModel& model);
void buildGroup(toybox::Screen& screen, const GroupModel& model);
void buildBrightness(toybox::Screen& screen, const ha::Entity& light, int percent);
// The slider's track, so the activity can turn a tap on it into a percentage.
fui::Rect sliderTrack(const fui::DeviceContext& device);
void buildPicker(toybox::Screen& screen, const PickerModel& model);
void buildPlayer(toybox::Screen& screen, const PlayerModel& model);
void buildChoices(toybox::Screen& screen, const ChoiceModel& model);
void buildBusy(toybox::Screen& screen, const char* message);
// `action` 0 shows no button, for problems a retry cannot fix.
void buildMessage(toybox::Screen& screen, const char* title, const char* message, fui::ActionId action,
                  const char* label);

}  // namespace haui
