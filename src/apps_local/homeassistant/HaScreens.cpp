#include "HaScreens.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "../ui/BackButton.h"
#include "../ui/Dashboard.h"
#include "../ui/PageIndicator.h"

namespace haui {
namespace {

constexpr int kGap = 12;
constexpr int kColumns = 2;
constexpr int kGroupRows = 4;
constexpr int kPickerRows = 8;
constexpr int kRowHeight = 64;

fui::Rect contentBand(const fui::DeviceContext& device) {
  return pixelui::geometry(device, 12).body.inset(fui::Insets{8, 4, 0, 4});
}

fui::Rect footer(const fui::DeviceContext& device) {
  const auto body = contentBand(device);
  return fui::makeRect(body.x, body.bottom() - toybox::kPillHeight, body.width, toybox::kPillHeight);
}

// The tiles sit between the header and the footer button.
fui::Rect tileBand(const fui::DeviceContext& device) {
  const auto body = contentBand(device);
  return fui::makeRect(body.x, body.y + 8, body.width, body.height - toybox::kPillHeight - 24);
}

fui::Rect cell(const fui::Rect& band, const int index, const int rows) {
  const int width = (band.width - kGap * (kColumns - 1)) / kColumns;
  const int height = (band.height - kGap * (rows - 1)) / rows;
  return fui::makeRect(band.x + (index % kColumns) * (width + kGap), band.y + (index / kColumns) * (height + kGap),
                       width, height);
}

void chrome(toybox::Screen& screen, const char* title, const char* actionLabel = nullptr,
            const fui::ActionId action = fui::NO_ACTION) {
  pixelui::begin(screen);
  pixelui::Header header;
  header.title = title;
  header.back = screen.device().hasTouch;
  header.titleReserve = actionLabel ? 120 : 0;
  pixelui::header(screen.target(), screen.device(), header);
  const auto g = pixelui::geometry(screen.device());
  backui::publish(header.back, g.back);
  if (!actionLabel) return;
  const auto box = fui::makeRect(screen.device().safeRect().right() - 124, g.header.bottom() - 60, 112, 48);
  dashboard::button(screen, box, actionLabel, action);
}

void label(toybox::Screen& screen, const fui::Rect& rect, const char* value, const fui::FontId font,
           const bool inverse) {
  pixelui::text(screen.target(), rect, value, font, inverse ? fui::Color::White : fui::Color::Black,
                fui::TextAlign::Left, false, pixelui::LabelCase::Verbatim);
}

const freeink::Icon& iconFor(const ha::Entity& entity) {
  if (entity.id.rfind("light.", 0) == 0) return entity.power == ha::Power::On ? extra_light_on_32 : extra_light_off_32;
  return extra_power_32;
}

void stateText(const ha::Entity& entity, const std::vector<ha::Entity>& entities, char* out, const size_t size) {
  if (entity.power == ha::Power::Unavailable)
    std::snprintf(out, size, "%s", tr(STR_HA_UNAVAILABLE));
  else if (entity.isGroup())
    std::snprintf(out, size, tr(STR_HA_MEMBERS_ON), ha::membersOn(entity, entities),
                  static_cast<int>(entity.members.size()));
  else if (entity.power == ha::Power::On && entity.brightness > 0)
    std::snprintf(out, size, "%s, %d%%", tr(STR_HA_ON), entity.brightness);
  else
    std::snprintf(out, size, "%s", entity.power == ha::Power::On ? tr(STR_HA_ON) : tr(STR_HA_OFF));
}

// A filled tile is on, an outlined one is off, so the state reads at a glance
// without relying on gray levels the panel draws with dithering.
void tile(toybox::Screen& screen, const fui::Rect& box, const ha::Entity& entity,
          const std::vector<ha::Entity>& entities, const fui::ActionId action, const int value) {
  const bool on = entity.power == ha::Power::On && !entity.isGroup();
  lightui::surface(screen.target(), box, on ? dashboard::ink : dashboard::paper);
  lightui::outline(screen.target(), box, dashboard::ink, entity.power == ha::Power::Unavailable ? 1 : 2);
  const int side = 32;
  dashboard::icon(screen, fui::makeRect(box.x + 16, box.y + 16, side, side), iconFor(entity), on);
  const auto text = box.inset(fui::Insets{static_cast<int16_t>(side + 24), 12, 12, 16});
  label(screen, fui::makeRect(text.x, text.y, text.width, text.height - 40), entity.name.c_str(), pixelui::kBody, on);
  char state[48];
  stateText(entity, entities, state, sizeof(state));
  label(screen, fui::makeRect(text.x, text.bottom() - 36, text.width, 36), state, pixelui::kSmall, on);
  // Dimmable lights also answer a long press, which opens the brightness slider.
  const auto input = entity.dimmable && !entity.isGroup() ? fui::InputTouch | fui::InputLongPress : fui::InputTouch;
  screen.frame().hit(box, action, value, input);
}

int pageCount(const int count, const int capacity) { return std::max(1, (count + capacity - 1) / capacity); }

}  // namespace

int groupCapacity() { return kColumns * kGroupRows; }
int pickerCapacity() { return kPickerRows; }

void buildHome(toybox::Screen& screen, const HomeModel& model) {
  chrome(screen, tr(STR_HA_TITLE), tr(STR_HA_EDIT), ActionEdit);
  const auto band = tileBand(screen.device());
  const int rows = ha::kMaxSelected / kColumns;
  for (size_t n = 0; n < model.selected->size(); ++n) {
    const std::string& id = (*model.selected)[n];
    ha::Entity missing;
    missing.id = id;
    missing.name = id;
    const ha::Entity* entity = ha::find(*model.entities, id);
    tile(screen, cell(band, static_cast<int>(n), rows), entity ? *entity : missing, *model.entities, ActionTile,
         static_cast<int>(n));
  }
  dashboard::button(screen, footer(screen.device()), tr(STR_HA_REFRESH), ActionRefresh);
}

void buildGroup(toybox::Screen& screen, const GroupModel& model) {
  chrome(screen, model.group->name.c_str());
  const auto body = contentBand(screen.device());
  const auto allBand = fui::makeRect(body.x, body.y + 8, body.width, toybox::kPillHeight);
  const int half = (allBand.width - kGap) / 2;
  dashboard::button(screen, fui::makeRect(allBand.x, allBand.y, half, allBand.height), tr(STR_HA_ALL_ON), ActionAll, 1);
  dashboard::button(screen, fui::makeRect(allBand.x + half + kGap, allBand.y, half, allBand.height), tr(STR_HA_ALL_OFF),
                    ActionAll, 0);

  const auto& members = model.group->members;
  const int capacity = groupCapacity();
  const int pages = pageCount(static_cast<int>(members.size()), capacity);
  const auto pager = fui::makeRect(body.x, body.bottom() - 48, body.width, 48);
  const auto band = fui::makeRect(body.x, allBand.bottom() + 16, body.width,
                                  pager.y - allBand.bottom() - 16 - (pages > 1 ? kGap : 0));
  const int first = model.page * capacity;
  for (int n = 0; n < capacity && first + n < static_cast<int>(members.size()); ++n) {
    ha::Entity missing;
    missing.id = members[first + n];
    missing.name = missing.id;
    const ha::Entity* member = ha::find(*model.entities, missing.id);
    tile(screen, cell(band, n, kGroupRows), member ? *member : missing, *model.entities, ActionMember, first + n);
  }
  if (pages > 1) pageui::build(screen, pager, model.page + 1, pages, ActionPage, -1, ActionPage, 1);
}

fui::Rect sliderTrack(const fui::DeviceContext& device) {
  const auto body = contentBand(device);
  return fui::makeRect(body.x, body.y + 200, body.width, 64);
}

void buildBrightness(toybox::Screen& screen, const ha::Entity& light, const int percent) {
  chrome(screen, light.name.c_str());
  const auto body = contentBand(screen.device());
  dashboard::text(screen, fui::makeRect(body.x, body.y + 24, body.width, 40), tr(STR_HA_BRIGHTNESS), pixelui::kSmall);
  char value[8];
  std::snprintf(value, sizeof(value), "%d%%", percent);
  dashboard::digits(screen, fui::makeRect(body.x, body.y + 72, body.width, 104), value);

  const auto track = sliderTrack(screen.device());
  dashboard::bar(screen, track, static_cast<uint64_t>(percent), 100);
  dashboard::hit(screen, track, ActionSlider);

  const auto steps = fui::makeRect(body.x, track.bottom() + 32, body.width, 72);
  const int half = (steps.width - kGap) / 2;
  dashboard::button(screen, fui::makeRect(steps.x, steps.y, half, steps.height), "-", ActionStep, -1, false, nullptr,
                    pixelui::kTitle);
  dashboard::button(screen, fui::makeRect(steps.x + half + kGap, steps.y, half, steps.height), "+", ActionStep, 1,
                    false, nullptr, pixelui::kTitle);

  const bool on = light.power == ha::Power::On;
  dashboard::button(screen, footer(screen.device()), on ? tr(STR_HA_TURN_OFF) : tr(STR_HA_TURN_ON), ActionPower,
                    on ? 0 : 1, true);
}

void buildPicker(toybox::Screen& screen, const PickerModel& model) {
  chrome(screen, tr(STR_HA_PICK_TITLE), tr(STR_HA_DONE), ActionDone);
  const auto body = contentBand(screen.device());
  char hint[64];
  std::snprintf(hint, sizeof(hint), tr(STR_HA_PICK_HINT), static_cast<int>(model.selected->size()), ha::kMaxSelected);
  dashboard::text(screen, fui::makeRect(body.x, body.y + 4, body.width, 36), hint, pixelui::kSmall,
                  fui::TextAlign::Left);

  const auto& entities = *model.entities;
  const int count = static_cast<int>(entities.size());
  const int pages = pageCount(count, kPickerRows);
  const int first = model.page * kPickerRows;
  for (int n = 0; n < kPickerRows && first + n < count; ++n) {
    const ha::Entity& entity = entities[first + n];
    const auto row = fui::makeRect(body.x, body.y + 48 + n * kRowHeight, body.width, kRowHeight - 8);
    dashboard::check(screen, fui::makeRect(row.x + 4, row.y + (row.height - 32) / 2, 32, 32),
                     ha::isSelected(*model.selected, entity.id));
    label(screen, fui::makeRect(row.x + 52, row.y + 2, row.width - 56, row.height / 2), entity.name.c_str(),
          pixelui::kBody, false);
    label(screen, fui::makeRect(row.x + 52, row.y + row.height / 2, row.width - 56, row.height / 2), entity.id.c_str(),
          pixelui::kSmall, false);
    lightui::separator(screen.target(), fui::makeRect(row.x, row.bottom() + 3, row.width, 1));
    dashboard::hit(screen, row, ActionPick, first + n);
  }
  if (pages > 1)
    pageui::build(screen, fui::makeRect(body.x, body.bottom() - 48, body.width, 48), model.page + 1, pages, ActionPage,
                  -1, ActionPage, 1);
}

void buildBusy(toybox::Screen& screen, const char* message) {
  chrome(screen, tr(STR_HA_TITLE));
  const auto body = contentBand(screen.device());
  dashboard::text(screen, fui::makeRect(body.x, body.y + body.height / 2 - 40, body.width, 80), message,
                  pixelui::kBody);
}

void buildMessage(toybox::Screen& screen, const char* title, const char* message, const fui::ActionId action,
                  const char* buttonLabel) {
  chrome(screen, title);
  const auto body = contentBand(screen.device());
  dashboard::prose(screen, fui::makeRect(body.x, body.y + 24, body.width, body.height - 120), message,
                   fui::TextAlign::Left, 8);
  if (action) dashboard::button(screen, footer(screen.device()), buttonLabel, action, 0, true);
}

}  // namespace haui
