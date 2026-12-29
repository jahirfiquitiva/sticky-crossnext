// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// The Home Assistant app's model, with no Arduino, storage or JSON in it so the
// host test can build it on its own.

#include <cstdint>
#include <string>
#include <vector>

namespace ha {

constexpr int kMaxSelected = 6;
constexpr int kBrightnessStep = 5;
constexpr int kVolumeStep = 5;

enum class Power : uint8_t { Off, On, Unavailable };

struct Entity {
  std::string id;
  std::string name;
  Power power = Power::Unavailable;
  bool dimmable = false;
  // 0-100, or -1 while the light is off or cannot dim.
  int brightness = -1;
  // Group helpers list their members; a single light or switch has none.
  std::vector<std::string> members;

  bool isGroup() const { return !members.empty(); }
};

// Reads the lines the app's template renders, one entity per line:
// `id|name|state|brightness 0-255 or -1|dimmable 0 or 1|member,member`.
// An id seen twice keeps its first line, because a member can also be selected
// on its own. Returns false when no line could be read.
bool parseEntities(const std::string& text, std::vector<Entity>& out);

// nullptr when `id` is not in `entities`.
const Entity* find(const std::vector<Entity>& entities, const std::string& id);

// How many of a group's members are on, read from the entities around it.
int membersOn(const Entity& group, const std::vector<Entity>& entities);

// One `POST /api/services/<domain>/<service>` request.
struct ServiceCall {
  std::string path;
  std::string body;
  // The entity the call changes, and whether it should end up on.
  std::string id;
  bool on = false;
};

// homeassistant.turn_on/turn_off, which works for lights, switches and groups.
ServiceCall powerCall(const std::string& id, bool on);

// light.turn_on with brightness_pct.
ServiceCall brightnessCall(const std::string& id, int percent);

// True once `entities` shows the state `call` asked for, or shows its entity as unavailable,
// which a later check would not change either.
bool confirms(const std::vector<Entity>& entities, const ServiceCall& call);

// Moves `percent` by `steps` of kBrightnessStep, kept between 5 and 100 and on
// a multiple of 5 so the slider always lands on a value its buttons can reach.
int stepBrightness(int percent, int steps);

// A tap on the slider at `offset` of `width` pixels, as a multiple of 5.
int brightnessAt(int offset, int width);

enum class SelectResult : uint8_t { Added, Removed, Full };

// Adds `id` to the selection, or removes it if it is already there.
SelectResult toggleSelected(std::vector<std::string>& selected, const std::string& id);

bool isSelected(const std::vector<std::string>& selected, const std::string& id);

// The selection as stored on the SD card, one id per line, and back.
std::string serializeSelected(const std::vector<std::string>& selected);
void parseSelected(const std::string& text, std::vector<std::string>& out);

enum class PlayState : uint8_t { Idle, Playing, Paused, Unavailable };

// The media player shown on the second page.
struct Player {
  std::string name;
  PlayState state = PlayState::Unavailable;
  std::string title;
  std::string artist;
  // 0-100, or -1 while the player does not report it.
  int volume = -1;
  // Home Assistant's MediaPlayerEntityFeature bits.
  uint32_t features = 0;
  // The speaker or app it plays on, and the ones it can move to.
  std::string source;
  std::vector<std::string> sources;

  bool canPlayPause() const;
  bool canSkipBack() const;
  bool canSkipForward() const;
  bool canSetVolume() const;
  bool canSelectSource() const;
};
bool operator==(const Player& a, const Player& b);

// Reads the player template's answer, one value per line: state, features, volume, name,
// title, artist, source, then one line per source it can move to. An empty answer means Home
// Assistant does not have the player, which leaves `out` unavailable and returns false.
bool parsePlayer(const std::string& text, Player& out);

enum class PlayerAction : uint8_t { PlayPause, Previous, Next, Volume, Source };

// The request for `action`. `wanted` is the player as it should end up, so it holds the new
// state, volume or source.
ServiceCall playerCall(const std::string& id, PlayerAction action, const Player& wanted);

// True once `latest` shows what `action` asked for. `shown` is the player on the screen, which
// already has the new state, volume or source, but still the title from before a skip.
bool settled(PlayerAction action, const Player& shown, const Player& latest);

int stepVolume(int percent, int steps);

}  // namespace ha
