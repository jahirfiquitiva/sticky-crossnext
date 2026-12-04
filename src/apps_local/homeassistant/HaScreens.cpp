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
}  // namespace haui
