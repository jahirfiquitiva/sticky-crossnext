#include "TouchZoneSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "apps_local/ui/PixelMenuTheme.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

constexpr int kBarHeight = 48, kBarGap = 12;

TouchZoneSettingsActivity::TouchZoneSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("TouchZoneSettings", renderer, mappedInput), UiAppHost(renderer) {}

void TouchZoneSettingsActivity::onEnter() {
  Activity::onEnter();
  focusIndex = 0;
  buttonFocus = !mappedInput.hasTouch();
  resetUi();
  app.on(ACTION_ITEM, &TouchZoneSettingsActivity::onAction, this);
  app.setScreen(&TouchZoneSettingsActivity::screenTrampoline, this);
  requestUpdate();
}

void TouchZoneSettingsActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<TouchZoneSettingsActivity*>(user)->buildScreen(screen);
}

void TouchZoneSettingsActivity::onAction(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<TouchZoneSettingsActivity*>(user);
  self->app.clearTapFlash();
  haptic_feedback::touchAction();
  self->focusIndex = std::clamp<int>(event.value, 0, kItemCount - 1);
  self->activateItem(self->focusIndex);
}

void TouchZoneSettingsActivity::save() {
  SETTINGS.saveToFile();
  requestUpdate();
}

void TouchZoneSettingsActivity::activateItem(const int index) {
  if (index == kToggleItem) {
    SETTINGS.touchZoneEnabled = !SETTINGS.touchZoneEnabled;
    save();
  } else if (index == kPresetItem) {
    optionPopup.show(StrId::STR_TOUCH_ZONE_PRESETS, touchzone::PRESET_LABELS, int(touchzone::Preset::Count), 0,
                     [this](const int choice) {
                       if (choice < 0 || choice >= int(touchzone::Preset::Count)) return requestUpdate();
                       SETTINGS.touchZones = touchzone::preset(touchzone::Preset(choice));
                       SETTINGS.touchZoneEnabled = 1;
                       save();
                     });
    requestUpdate();
  } else if (index >= 0 && index < touchzone::kZoneCount) {
    static constexpr StrId kRows[] = {StrId::STR_TOP, StrId::STR_CENTER, StrId::STR_BOTTOM};
    static constexpr StrId kCols[] = {StrId::STR_DIR_LEFT, StrId::STR_CENTER, StrId::STR_DIR_RIGHT};
    std::snprintf(zoneHeadline, sizeof(zoneHeadline), "%s \xc2\xb7 %s", I18N.get(kRows[index / touchzone::kCols]),
                  I18N.get(kCols[index % touchzone::kCols]));
    const char* labels[int(touchzone::Action::Count)]{};
    for (int n = 0; n < int(touchzone::Action::Count); ++n) labels[n] = I18N.get(touchzone::ACTION_LABELS[n]);
    optionPopup.show(tr(STR_TOUCH_ZONE), zoneHeadline, labels, int(touchzone::Action::Count),
                     touchzone::normalizeAction(SETTINGS.touchZones[index]), [this, index](const int choice) {
                       if (choice < 0 || choice >= int(touchzone::Action::Count)) return requestUpdate();
                       SETTINGS.touchZones[index] = uint8_t(choice);
                       SETTINGS.touchZoneEnabled = 1;
                       save();
                     });
    requestUpdate();
  }
}

void TouchZoneSettingsActivity::loop() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route.routed && route.snap.touchReleased && buttonFocus) {
    buttonFocus = false;
    requestUpdate();
  }
  if (route.routed && app.invalidated()) requestUpdate();
  if (route) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateItem(focusIndex);
  } else if (mappedInput.wasPressed(MappedInputManager::Button::NavNext) ||
             mappedInput.wasPressed(MappedInputManager::Button::NavPrevious)) {
    const int step = mappedInput.wasPressed(MappedInputManager::Button::NavNext) ? 1 : kItemCount - 1;
    buttonFocus = true;
    focusIndex = (focusIndex + step) % kItemCount;
    requestUpdate();
  }
}

void TouchZoneSettingsActivity::buildScreen(UiScreen& screen) {
  pixelui::FontScope fonts(uiTarget, renderer, I18N.getLanguage() != Language::EN);
  const int hints = mappedInput.hasTouch() ? 0 : UITheme::getInstance().getMetrics().buttonHintsHeight;
  const auto grid = pixelui::geometry(screen.device(), kBarHeight + kBarGap + hints).body;
  if (grid.width <= 0 || grid.height <= 0) return;
  auto& target = screen.target();
  auto& frame = screen.frame();
  const auto black = fui::Paint::solid(fui::Color::Black);
  const bool showFocus = !mappedInput.hasTouch() || buttonFocus;
  auto colX = [&](const int c) { return int16_t(grid.x + grid.width * c / touchzone::kCols); };
  auto rowY = [&](const int r) { return int16_t(grid.y + grid.height * r / touchzone::kRows); };

  target.fill(grid, fui::Paint::solid(fui::Color::White));
  for (int n = 0; n < touchzone::kZoneCount; ++n) {
    const int c = n % touchzone::kCols, r = n / touchzone::kCols;
    const auto cell = fui::makeRect(colX(c), rowY(r), int16_t(colX(c + 1) - colX(c)), int16_t(rowY(r + 1) - rowY(r)));
    frame.hit(cell, ACTION_ITEM, int16_t(n), fui::InputTouch);
    const bool selected = showFocus && focusIndex == n;
    if (selected) target.fill(cell, black);
    fui::TextStyle style;
    style.font = pixelui::kSmall;
    style.color = selected ? fui::Color::White : fui::Color::Black;
    style.align = fui::TextAlign::Center;
    style.maxLines = 3;
    const char* label = I18N.get(touchzone::ACTION_LABELS[touchzone::normalizeAction(SETTINGS.touchZones[n])]);
    const int16_t width = std::max<int16_t>(1, int16_t(cell.width - 16));
    const auto measured = fui::measureWrappedText(target, label, style, width);
    const int16_t top = int16_t(cell.y + std::max(4, (cell.height - measured.height) / 2));
    target.text(fui::makeRect(int16_t(cell.x + 8), top, width, std::max<int16_t>(1, int16_t(cell.height - 8))), label,
                style);
  }
  for (int n = 1; n < touchzone::kCols; ++n) target.line({colX(n), grid.y}, {colX(n), grid.bottom()}, 1, black);
  for (int n = 1; n < touchzone::kRows; ++n) target.line({grid.x, rowY(n)}, {grid.right(), rowY(n)}, 1, black);
  target.stroke(grid, black, pixelui::kBorder);

  std::snprintf(toggleLabel, sizeof(toggleLabel), "%s: %s", tr(STR_TOUCH_ZONE),
                SETTINGS.touchZoneEnabled ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
  const int16_t barY = int16_t(grid.bottom() + kBarGap);
  const int16_t half = int16_t((grid.width - kBarGap) / 2);
  fui::ButtonProps button;
  button.styles = pixelui::buttonStyles();
  button.text.font = pixelui::kSmall;
  button.text.align = fui::TextAlign::Center;
  button.text.maxLines = 1;
  button.inputMask = fui::InputTouch;
  button.action = ACTION_ITEM;
  button.label = toggleLabel;
  button.value = kToggleItem;
  button.state = showFocus && focusIndex == kToggleItem ? fui::StateFocused : fui::StateNormal;
  fui::button(frame, fui::makeRect(grid.x, barY, half, kBarHeight), button);
  button.label = tr(STR_TOUCH_ZONE_PRESETS);
  button.value = kPresetItem;
  button.state = showFocus && focusIndex == kPresetItem ? fui::StateFocused : fui::StateNormal;
  fui::button(frame,
              fui::makeRect(int16_t(grid.x + half + kBarGap), barY, int16_t(grid.width - half - kBarGap), kBarHeight),
              button);
}

void TouchZoneSettingsActivity::render(RenderLock&&) {
  if (optionPopup.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, tr(STR_TOUCH_ZONE), I18N.getLanguage() != Language::EN);
  renderUi();
  if (!mappedInput.hasTouch()) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
