// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "HaScreens.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "../ui/BackButton.h"
#include "../ui/Dashboard.h"
#include "../ui/PageIndicator.h"
#include "../ui/ToyboxIcons.h"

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

// The tiles page and the player page share this control at the bottom of both.
fui::Rect pageBand(const fui::DeviceContext& device) {
  const auto body = contentBand(device);
  return fui::makeRect(body.x, body.bottom() - 48, body.width, 48);
}

// Fingers land lower than the arrows, so their touch areas reach the edges of the screen.
void pager(toybox::Screen& screen, const int page, const int pages, const fui::ActionId action, const int previous,
           const int next) {
  constexpr int kAbove = 6;
  constexpr int kBeside = 10;
  const auto band = pageBand(screen.device());
  pageui::build(screen, band, page, pages, action, previous, action, next);
  if (!screen.device().hasTouch) return;
  const auto arrows = pageui::layout(band);
  const auto edge = screen.device().screen();
  const int top = band.y - kAbove;
  const int right = arrows.after.x - kBeside;
  if (page > 1)
    dashboard::hit(screen, fui::makeRect(edge.x, top, arrows.before.right() + kBeside - edge.x, edge.bottom() - top),
                   action, previous);
  if (page < pages)
    dashboard::hit(screen, fui::makeRect(right, top, edge.right() - right, edge.bottom() - top), action, next);
}

void pageControl(toybox::Screen& screen, const int page) { pager(screen, page, 2, ActionTurnPage, 1, 2); }

fui::Rect refreshButton(const fui::DeviceContext& device) {
  const auto band = pageBand(device);
  return fui::makeRect(band.x, band.y - kGap - toybox::kPillHeight, band.width, toybox::kPillHeight);
}

// The tiles sit between the header and the refresh button.
fui::Rect tileBand(const fui::DeviceContext& device) {
  const auto body = contentBand(device);
  return fui::makeRect(body.x, body.y + 8, body.width, refreshButton(device).y - 16 - (body.y + 8));
}

fui::Rect cell(const fui::Rect& band, const int index, const int rows) {
  const int width = (band.width - kGap * (kColumns - 1)) / kColumns;
  const int height = (band.height - kGap * (rows - 1)) / rows;
  return fui::makeRect(band.x + (index % kColumns) * (width + kGap), band.y + (index / kColumns) * (height + kGap),
                       width, height);
}

void chrome(toybox::Screen& screen, const char* title, const freeink::Icon* mark = nullptr,
            const fui::ActionId action = fui::NO_ACTION) {
  pixelui::begin(screen);
  pixelui::Header header;
  header.title = title;
  header.back = screen.device().hasTouch;
  if (mark) {
    header.mark = fui::bitmapFromIcon(*mark);
    header.markAction = action;
  }
  pixelui::header(screen, header);
  backui::publish(header.back, pixelui::geometry(screen.device()).back);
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

const char* stateLabel(const ha::PlayState state) {
  switch (state) {
    case ha::PlayState::Playing:
      return tr(STR_HA_PLAYING);
    case ha::PlayState::Paused:
      return tr(STR_HA_PAUSED);
    case ha::PlayState::Idle:
      return tr(STR_HA_NOTHING_PLAYING);
    case ha::PlayState::Unavailable:
      return tr(STR_HA_UNAVAILABLE);
  }
  return "";
}

// The title with the artist right below it, centered together in `area`. Both keep the case they
// came with.
void song(toybox::Screen& screen, const fui::Rect& area, const char* title, const std::string& artist) {
  auto& target = screen.target();
  fui::TextStyle titleStyle;
  titleStyle.font = pixelui::kBody;
  titleStyle.align = fui::TextAlign::Center;
  titleStyle.maxLines = 3;
  fui::TextStyle artistStyle = titleStyle;
  artistStyle.font = 4;
  artistStyle.maxLines = 2;
  constexpr int kArtistGap = 8;
  const int titleHeight = fui::measureWrappedText(target, title, titleStyle, area.width).height;
  const int artistHeight =
      artist.empty() ? 0 : fui::measureWrappedText(target, artist.c_str(), artistStyle, area.width).height;
  const int used = titleHeight + (artistHeight ? kArtistGap + artistHeight : 0);
  const int top = area.y + std::max(0, (area.height - used) / 2);
  target.text(fui::makeRect(area.x, top, area.width, titleHeight), title, titleStyle);
  if (artistHeight)
    target.text(fui::makeRect(area.x, top + titleHeight + kArtistGap, area.width, artistHeight), artist.c_str(),
                artistStyle);
}

// Drawn from shapes, so the four symbols take no space in flash as bitmaps.
void transport(toybox::Screen& screen, const fui::Rect& box, const fui::ActionId action, const bool primary,
               const bool playing = false) {
  const bool filled = screen.frame().buttonSelected(action, 0, primary);
  dashboard::button(screen, box, "", action, 0, primary);
  const auto paint = filled ? dashboard::paper : dashboard::ink;
  auto& target = screen.target();
  const int x = box.x + box.width / 2;
  const int y = box.y + box.height / 2;
  constexpr int kHalf = 20;
  if (playing) {
    target.fill(fui::makeRect(x - 17, y - kHalf, 12, kHalf * 2), paint);
    target.fill(fui::makeRect(x + 5, y - kHalf, 12, kHalf * 2), paint);
    return;
  }
  const int side = action == ActionPrevious ? -1 : 1;
  const auto point = [](const int px, const int py) {
    return fui::Point{static_cast<int16_t>(px), static_cast<int16_t>(py)};
  };
  target.triangle(point(x - side * 15, y - kHalf), point(x - side * 15, y + kHalf), point(x + side * 17, y), paint);
  if (action != ActionPlayPause) target.fill(fui::makeRect(x + side * 20 - 3, y - kHalf, 6, kHalf * 2), paint);
}

}  // namespace

int groupCapacity() { return kColumns * kGroupRows; }
int pickerCapacity() { return kPickerRows; }

void buildHome(toybox::Screen& screen, const HomeModel& model) {
  chrome(screen, tr(STR_HA_TITLE), &icon_go_settings_32, ActionEdit);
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
  dashboard::button(screen, refreshButton(screen.device()), tr(STR_HA_REFRESH), ActionRefresh);
  pageControl(screen, 1);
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
  const auto band = fui::makeRect(body.x, allBand.bottom() + 16, body.width,
                                  pageBand(screen.device()).y - allBand.bottom() - 16 - (pages > 1 ? kGap : 0));
  const int first = model.page * capacity;
  for (int n = 0; n < capacity && first + n < static_cast<int>(members.size()); ++n) {
    ha::Entity missing;
    missing.id = members[first + n];
    missing.name = missing.id;
    const ha::Entity* member = ha::find(*model.entities, missing.id);
    tile(screen, cell(band, n, kGroupRows), member ? *member : missing, *model.entities, ActionMember, first + n);
  }
  if (pages > 1) pager(screen, model.page + 1, pages, ActionPage, -1, 1);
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
  chrome(screen, tr(STR_HA_PICK_TITLE), &extra_check_32, ActionDone);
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
  if (pages > 1) pager(screen, model.page + 1, pages, ActionPage, -1, 1);
}

void buildPlayer(toybox::Screen& screen, const PlayerModel& model) {
  const ha::Player& player = *model.player;
  chrome(screen, player.name.c_str(), &icon_go_settings_32, ActionEditPlayer);
  const auto body = contentBand(screen.device());
  const auto pages = pageBand(screen.device());
  const auto source = fui::makeRect(body.x, pages.y - 16 - 64, body.width, 64);
  const auto volume = fui::makeRect(body.x, source.y - 16 - 72, body.width, 72);
  const auto controls = fui::makeRect(body.x, volume.y - 16 - 104, body.width, 104);

  const char* state = stateLabel(player.state);
  const auto top = fui::makeRect(body.x, body.y + 8, body.width, 40);
  if (model.stale)
    dashboard::text(screen, top, tr(STR_HA_NOT_UPDATED), pixelui::kSmall);
  else if (!player.title.empty())
    dashboard::text(screen, top, state, pixelui::kSmall);
  song(screen, fui::makeRect(body.x + 8, top.bottom(), body.width - 16, controls.y - 16 - top.bottom()),
       player.title.empty() ? state : player.title.c_str(), player.artist);

  if (player.state != ha::PlayState::Unavailable) {
    const int width = (body.width - kGap * 2) / 3;
    const auto column = [width](const fui::Rect& row, const int n) {
      return fui::makeRect(row.x + n * (width + kGap), row.y, width, row.height);
    };
    if (player.canSkipBack()) transport(screen, column(controls, 0), ActionPrevious, model.skipping == ActionPrevious);
    if (player.canPlayPause())
      transport(screen, column(controls, 1), ActionPlayPause, true, player.state == ha::PlayState::Playing);
    if (player.canSkipForward()) transport(screen, column(controls, 2), ActionNext, model.skipping == ActionNext);

    if (player.canSetVolume()) {
      dashboard::button(screen, column(volume, 0), "-", ActionVolume, -1, false, nullptr, pixelui::kTitle);
      dashboard::button(screen, column(volume, 2), "+", ActionVolume, 1, false, nullptr, pixelui::kTitle);
      const auto middle = column(volume, 1);
      char value[8];
      std::snprintf(value, sizeof(value), "%d%%", player.volume);
      dashboard::text(screen, fui::makeRect(middle.x, middle.y, middle.width, 32), tr(STR_HA_VOLUME), pixelui::kSmall);
      dashboard::text(screen, fui::makeRect(middle.x, middle.y + 32, middle.width, 40), value, pixelui::kBody);
    }

    if (player.canSelectSource()) {
      const bool on = screen.frame().buttonSelected(ActionSources, 0);
      lightui::surface(screen.target(), source, on ? dashboard::ink : dashboard::paper);
      lightui::outline(screen.target(), source, dashboard::ink, 2);
      label(screen, fui::makeRect(source.x + 16, source.y, source.width - 64, source.height),
            player.source.empty() ? tr(STR_HA_CHOOSE_SOURCE) : player.source.c_str(), pixelui::kBody, on);
      dashboard::chevron(screen.target(), fui::makeRect(source.right() - 40, source.y, 28, source.height), on);
      dashboard::hit(screen, source, ActionSources);
    }
  }
  pageControl(screen, 2);
}

void buildChoices(toybox::Screen& screen, const ChoiceModel& model) {
  chrome(screen, model.title);
  const auto body = contentBand(screen.device());
  const auto& names = *model.names;
  const int count = static_cast<int>(names.size());
  if (count == 0) {
    dashboard::prose(screen, fui::makeRect(body.x, body.y + 24, body.width, body.height - 120), model.emptyMessage,
                     fui::TextAlign::Left, 8);
    return;
  }
  const int first = model.page * kPickerRows;
  for (int n = 0; n < kPickerRows && first + n < count; ++n) {
    const auto row = fui::makeRect(body.x, body.y + 8 + n * kRowHeight, body.width, kRowHeight - 8);
    dashboard::check(screen, fui::makeRect(row.x + 4, row.y + (row.height - 32) / 2, 32, 32),
                     first + n == model.current);
    label(screen, fui::makeRect(row.x + 52, row.y, row.width - 56, row.height), names[first + n].c_str(),
          pixelui::kBody, false);
    lightui::separator(screen.target(), fui::makeRect(row.x, row.bottom() + 3, row.width, 1));
    dashboard::hit(screen, row, ActionChoose, first + n);
  }
  const int pages = pageCount(count, kPickerRows);
  if (pages > 1) pager(screen, model.page + 1, pages, ActionPage, -1, 1);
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
