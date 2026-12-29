// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

#include <string>
#include <vector>

#include "HaCore.h"

namespace ha {

constexpr char kConfigPath[] = "/homeassistant/config.json";
constexpr char kSelectedPath[] = "/homeassistant/devices.txt";
constexpr char kPlayerPath[] = "/homeassistant/player.txt";

struct Config {
  std::string url;  // "http://192.168.1.20:8123", no trailing slash
  std::string token;
};

enum class ConfigResult : uint8_t { Ok, Missing, Invalid };

ConfigResult loadConfig(Config& out);

void loadSelected(std::vector<std::string>& out);
bool saveSelected(const std::vector<std::string>& selected);

// The entity id of the media player on the second page, empty until one is chosen.
std::string loadPlayerId();
bool savePlayerId(const std::string& id);

enum class Result : uint8_t { Ok, Unreachable, Unauthorized, Failed };

// Every light, switch and group, for the picker.
Result fetchAll(const Config& config, std::vector<Entity>& out);

// The selected entities and the members of any group among them.
Result fetchSelected(const Config& config, const std::vector<std::string>& selected, std::vector<Entity>& out);

// Every media player, for its picker. Only their ids and names are meaningful.
Result fetchPlayers(const Config& config, std::vector<Entity>& out);

// A player Home Assistant no longer has comes back as unavailable. `timeoutMs` limits how long
// we wait for the answer, because taps are not read during a request.
Result fetchPlayer(const Config& config, const std::string& id, Player& out, uint32_t timeoutMs);

Result send(const Config& config, const ServiceCall& call);

}  // namespace ha
