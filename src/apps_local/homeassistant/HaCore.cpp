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
}  // namespace ha
