// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "QuietHoursActivity.h"

#include <I18n.h>

#include <cstdio>

#include "../ui/GameFrontDoor.h"
#include "../ui/PixelMenuTheme.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/SideButtonNavigation.h"
#include "util/KeySound.h"

namespace fui = freeink::ui;
namespace {
constexpr fui::ActionId Toggle = 1, Step = 2, Save = 3;
constexpr int kMinuteStep = 5;
}  // namespace

void QuietHoursActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  enabled = SETTINGS.keySoundQuietHours != 0;
  hours[0] = SETTINGS.keySoundQuietStartHour;
  minutes[0] = SETTINGS.keySoundQuietStartMinute;
  hours[1] = SETTINGS.keySoundQuietEndHour;
  minutes[1] = SETTINGS.keySoundQuietEndMinute;
  requestUpdate();
}
void QuietHoursActivity::step(const int field, const int delta) {
  if (field == 0) {
    enabled = delta > 0;
  } else {
    const int time = (field - 1) / 2;
    // Each part wraps on its own, so a minute past :55 does not change the hour.
    if (field % 2)
      hours[time] = (hours[time] + delta + 24) % 24;
    else
      minutes[time] = (minutes[time] + delta * kMinuteStep + 60) % 60;
  }
  selected = field;
  ready = false;
  requestUpdate();
}
void QuietHoursActivity::commit() {
  SETTINGS.keySoundQuietHours = enabled;
  SETTINGS.keySoundQuietStartHour = hours[0];
  SETTINGS.keySoundQuietStartMinute = minutes[0];
  SETTINGS.keySoundQuietEndHour = hours[1];
  SETTINGS.keySoundQuietEndMinute = minutes[1];
  SETTINGS.saveToFile();
  finish();
}
void QuietHoursActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (!ready) return;
  if (const int move = int(mappedInput.wasReleased(MappedInputManager::Button::Down)) -
                       int(mappedInput.wasReleased(MappedInputManager::Button::Up))) {
    selected = (selected + move + kFieldCount) % kFieldCount;
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) step(selected, -1);
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) step(selected, 1);
  if (!interactions.hasButtonFocus() && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    commit();
    return;
  }
  int x, y;
  if (!sidebuttons::poll(interactions, mappedInput, x, y)) return;
  fui::InputSnapshot input;
  input.touchReleased = true;
  input.touchX = x;
  input.touchY = y;
  const auto e = sidebuttons::route(interactions, input, mappedInput, *this);
  if (e.action == Toggle)
    step(0, e.value);
  else if (e.action == Step)
    step(e.value / 2, e.value % 2 ? 1 : -1);
  else if (e.action == Save)
    commit();
}
void QuietHoursActivity::render(RenderLock&&) {
  renderer.clearScreen();
  auto target = toybox::makeTarget(renderer);
  pixelui::bindFonts(target, renderer);
  const fui::InputSnapshot input{};
  toybox::Frame frame(target, target.deviceContext(), input, interactions, nullptr, toybox::headerStatus(renderer));
  toybox::Screen screen(frame);
  frontdoor::begin(screen, tr(STR_KEY_SOUND_QUIET_HOURS));
  const auto b = screen.body();
  const int rowH = 84, labelH = 36, gap = 10, width = (b.width - gap) / 2;

  const auto toggle = fui::makeRect(b.x, b.y, b.width, 58);
  dashboard::segment(screen, toggle, 0, 2, tr(STR_STATE_OFF), Toggle, -1, !enabled);
  dashboard::segment(screen, toggle, 1, 2, tr(STR_STATE_ON), Toggle, 1, enabled);
  if (selected == 0)
    dashboard::frame(screen, fui::makeRect(toggle.x - 4, toggle.y - 4, toggle.width + 8, toggle.height + 8), 3);

  static constexpr StrId titles[] = {StrId::STR_KEY_SOUND_QUIET_START, StrId::STR_KEY_SOUND_QUIET_END};
  static constexpr StrId parts[] = {StrId::STR_CLOCK_HOUR, StrId::STR_CLOCK_MINUTE};
  int top = toggle.bottom() + gap * 2;
  for (int time = 0; time < 2; ++time) {
    char clock[12], heading[48];
    keysound::formatTime(clock, sizeof(clock), hours[time], minutes[time]);
    std::snprintf(heading, sizeof(heading), "%s: %s", I18N.get(titles[time]), clock);
    pixelui::text(target, fui::makeRect(b.x, top, b.width, labelH), heading, 1, fui::Color::Black,
                  fui::TextAlign::Left);
    top += labelH;
    for (int part = 0; part < 2; ++part) {
      const int field = 1 + time * 2 + part;
      const auto r = fui::makeRect(b.x + part * (width + gap), top, width, rowH);
      dashboard::frame(screen, r, field == selected ? 3 : 2);
      pixelui::text(target, fui::makeRect(r.x + 56, r.y + 2, r.width - 112, 28), I18N.get(parts[part]), 3,
                    fui::Color::Black, fui::TextAlign::Center);
      char value[8];
      if (part == 1)
        std::snprintf(value, sizeof(value), "%02d", minutes[time]);
      else
        keysound::formatHour(value, sizeof(value), hours[time]);
      pixelui::text(target, fui::makeRect(r.x + 56, r.y + 30, r.width - 112, rowH - 32), value, 1, fui::Color::Black,
                    fui::TextAlign::Center);
      dashboard::button(screen, fui::makeRect(r.x + 6, r.y + 10, 46, rowH - 20), "-", Step, field * 2);
      dashboard::button(screen, fui::makeRect(r.right() - 52, r.y + 10, 46, rowH - 20), "+", Step, field * 2 + 1);
    }
    top += rowH + gap * 2;
  }
  dashboard::button(screen, fui::makeRect(b.x, b.bottom() - 58, b.width, 58), tr(STR_CONFIRM), Save, 0, true);
  ready = true;
  toybox::reportOverflow(interactions, "Quiet hours", &renderer);
  renderer.displayBuffer();
}
