// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include <cstdio>
#include <string>
#include <vector>

#include "../../src/apps_local/homeassistant/HaCore.h"

namespace {
int checks = 0;
int failures = 0;
#define CHECK(expr)                                  \
  do {                                               \
    ++checks;                                        \
    if (!(expr)) {                                   \
      ++failures;                                    \
      std::printf("FAIL %d: %s\n", __LINE__, #expr); \
    }                                                \
  } while (0)

// What Home Assistant renders for a home with a power strip grouped into one
// switch, a dimmable light, a plain light, and an outlet that dropped off Wi-Fi.
// The strip's members come after it, the way the selected-entities template
// emits them.
constexpr char kRendered[] =
    "switch.regleta|Regleta|on|-1|0|switch.monitor,switch.escritorio,switch.parlantes\n"
    "switch.monitor|Monitor|on|-1|0|\n"
    "switch.escritorio|Escritorio|off|-1|0|\n"
    "switch.parlantes|Parlantes|on|-1|0|\n"
    "light.estudio|Bombillo|on|153|1|\n"
    "light.bano|Bombillo Baño|off|-1|1|\n"
    "switch.enchufe|Enchufe|unavailable|-1|0|\n"
    "switch.monitor|Duplicate|off|-1|0|\n"
    "not a row\n";

void rendersTheTilesAndGroupGrid() {
  std::vector<ha::Entity> entities;
  CHECK(ha::parseEntities(kRendered, entities));
  CHECK(entities.size() == 7);

  const ha::Entity* strip = ha::find(entities, "switch.regleta");
  CHECK(strip && strip->isGroup() && strip->members.size() == 3);
  CHECK(strip && ha::membersOn(*strip, entities) == 2);
  // A member that is also listed later keeps its first state.
  CHECK(ha::find(entities, "switch.monitor")->power == ha::Power::On);

  const ha::Entity* dimmable = ha::find(entities, "light.estudio");
  CHECK(dimmable && dimmable->dimmable && dimmable->brightness == 60);
  const ha::Entity* off = ha::find(entities, "light.bano");
  CHECK(off && off->dimmable && off->brightness == -1 && off->name == "Bombillo Baño");
  CHECK(ha::find(entities, "switch.enchufe")->power == ha::Power::Unavailable);
}

void sendsTheRightServiceCalls() {
  const auto on = ha::powerCall("switch.regleta", true);
  CHECK(on.path == "/api/services/homeassistant/turn_on");
  CHECK(on.body == "{\"entity_id\":\"switch.regleta\"}");
  CHECK(ha::powerCall("light.estudio", false).path == "/api/services/homeassistant/turn_off");

  const auto dim = ha::brightnessCall("light.estudio", 62);
  CHECK(dim.path == "/api/services/light/turn_on");
  CHECK(dim.body == "{\"entity_id\":\"light.estudio\",\"brightness_pct\":60}");
}

// Tuya devices report their new state after Home Assistant answers the call, so the tile has
// to wait for a read that matches instead of taking the first one.
void waitsForTheStateTheCallAskedFor() {
  std::vector<ha::Entity> entities;
  ha::parseEntities(kRendered, entities);
  const auto turnOn = ha::powerCall("light.bano", true);
  CHECK(!ha::confirms(entities, turnOn));
  ha::parseEntities("light.bano|Bombillo Baño|on|255|1|\n", entities);
  CHECK(ha::confirms(entities, turnOn));
  CHECK(!ha::confirms(entities, ha::powerCall("light.bano", false)));
  CHECK(ha::confirms(entities, ha::brightnessCall("light.bano", 40)));

  ha::parseEntities(kRendered, entities);
  CHECK(ha::confirms(entities, ha::powerCall("switch.enchufe", true)));
  CHECK(!ha::confirms(entities, ha::powerCall("switch.missing", true)));
}

void movesTheSliderInStepsOfFive() {
  CHECK(ha::stepBrightness(60, 1) == 65);
  CHECK(ha::stepBrightness(60, -1) == 55);
  CHECK(ha::stepBrightness(5, -1) == 5);
  CHECK(ha::stepBrightness(100, 1) == 100);
  CHECK(ha::stepBrightness(62, 0) == 60);
  CHECK(ha::brightnessAt(300, 400) == 75);
  CHECK(ha::brightnessAt(-10, 400) == 5);
}

// The saved ids are written into the template the client sends, so a damaged
// file must not be able to close the template's quotes.
void keepsSixValidDevices() {
  std::vector<std::string> selected;
  for (int n = 0; n < ha::kMaxSelected; ++n)
    CHECK(ha::toggleSelected(selected, "light.l" + std::to_string(n)) == ha::SelectResult::Added);
  CHECK(ha::toggleSelected(selected, "light.extra") == ha::SelectResult::Full);
  CHECK(ha::toggleSelected(selected, "light.l2") == ha::SelectResult::Removed);
  CHECK(selected.size() == 5 && !ha::isSelected(selected, "light.l2"));

  std::vector<std::string> loaded;
  ha::parseSelected(ha::serializeSelected(selected) + "light.x']}{{ 7 }}\r\nlight.l0\nswitch.ok\r\n", loaded);
  CHECK(loaded.size() == 6);
  CHECK(loaded.back() == "switch.ok");
  CHECK(!ha::isSelected(loaded, "light.x']}{{ 7 }}"));
}
}  // namespace

int main() {
  rendersTheTilesAndGroupGrid();
  sendsTheRightServiceCalls();
  waitsForTheStateTheCallAskedFor();
  movesTheSliderInStepsOfFive();
  keepsSixValidDevices();
  std::printf("homeassistant: %d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
