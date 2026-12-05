// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "HaCore.h"

#include <algorithm>
#include <cstdlib>

namespace ha {
namespace {

void split(const std::string& text, const char separator, std::vector<std::string>& out) {
  out.clear();
  size_t start = 0;
  while (true) {
    const size_t end = text.find(separator, start);
    out.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
    if (end == std::string::npos) return;
    start = end + 1;
  }
}

Power powerOf(const std::string& state) {
  if (state == "on") return Power::On;
  if (state == "off") return Power::Off;
  return Power::Unavailable;
}

// Home Assistant entity ids are lowercase letters, digits, `_` and one `.`. The
// client writes them into a template and a JSON body, so anything else is refused.
bool validId(const std::string& id) {
  if (std::count(id.begin(), id.end(), '.') != 1 || id.front() == '.' || id.back() == '.') return false;
  return std::all_of(id.begin(), id.end(), [](const char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
  });
}

}  // namespace

bool parseEntities(const std::string& text, std::vector<Entity>& out) {
  out.clear();
  std::vector<std::string> lines;
  std::vector<std::string> fields;
  split(text, '\n', lines);
  for (const auto& line : lines) {
    split(line, '|', fields);
    if (fields.size() != 6 || !validId(fields[0]) || find(out, fields[0])) continue;
    Entity entity;
    entity.id = fields[0];
    entity.name = fields[1].empty() ? fields[0] : fields[1];
    entity.power = powerOf(fields[2]);
    entity.dimmable = fields[4] == "1";
    const int raw = std::atoi(fields[3].c_str());
    if (entity.dimmable && entity.power == Power::On && raw >= 0)
      entity.brightness = std::max(1, (std::min(raw, 255) * 100 + 127) / 255);
    if (!fields[5].empty()) split(fields[5], ',', entity.members);
    out.push_back(std::move(entity));
  }
  return !out.empty();
}

const Entity* find(const std::vector<Entity>& entities, const std::string& id) {
  for (const auto& entity : entities)
    if (entity.id == id) return &entity;
  return nullptr;
}

int membersOn(const Entity& group, const std::vector<Entity>& entities) {
  int on = 0;
  for (const auto& id : group.members) {
    const Entity* member = find(entities, id);
    if (member && member->power == Power::On) ++on;
  }
  return on;
}

ServiceCall powerCall(const std::string& id, const bool on) {
  return {on ? "/api/services/homeassistant/turn_on" : "/api/services/homeassistant/turn_off",
          "{\"entity_id\":\"" + id + "\"}", id, on};
}

ServiceCall brightnessCall(const std::string& id, const int percent) {
  return {"/api/services/light/turn_on",
          "{\"entity_id\":\"" + id + "\",\"brightness_pct\":" + std::to_string(stepBrightness(percent, 0)) + "}", id,
          true};
}

bool confirms(const std::vector<Entity>& entities, const ServiceCall& call) {
  const Entity* entity = find(entities, call.id);
  return entity && entity->power != (call.on ? Power::Off : Power::On);
}

int stepBrightness(const int percent, const int steps) {
  const int rounded = (std::clamp(percent, 0, 100) + kBrightnessStep / 2) / kBrightnessStep * kBrightnessStep;
  return std::clamp(rounded + steps * kBrightnessStep, kBrightnessStep, 100);
}

int brightnessAt(const int offset, const int width) {
  if (width <= 0) return kBrightnessStep;
  return stepBrightness(std::clamp(offset, 0, width) * 100 / width, 0);
}

SelectResult toggleSelected(std::vector<std::string>& selected, const std::string& id) {
  const auto it = std::find(selected.begin(), selected.end(), id);
  if (it != selected.end()) {
    selected.erase(it);
    return SelectResult::Removed;
  }
  if (static_cast<int>(selected.size()) >= kMaxSelected) return SelectResult::Full;
  selected.push_back(id);
  return SelectResult::Added;
}

bool isSelected(const std::vector<std::string>& selected, const std::string& id) {
  return std::find(selected.begin(), selected.end(), id) != selected.end();
}

std::string serializeSelected(const std::vector<std::string>& selected) {
  std::string out;
  for (const auto& id : selected) out += id + "\n";
  return out;
}

void parseSelected(const std::string& text, std::vector<std::string>& out) {
  out.clear();
  std::vector<std::string> lines;
  split(text, '\n', lines);
  for (auto& line : lines) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (validId(line) && !isSelected(out, line) && static_cast<int>(out.size()) < kMaxSelected) out.push_back(line);
  }
}

}  // namespace ha
