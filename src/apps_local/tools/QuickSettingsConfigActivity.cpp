#include "QuickSettingsConfigActivity.h"

#include <CrossPointSettings.h>
#include <HalFrontlight.h>

#include "../ui/PixelMenuTheme.h"
#include "../ui/SettingsMenuStyle.h"
void QuickSettingsConfigActivity::drawChrome() {
  pixelui::drawHeader(renderer, headerTitle(), I18N.getLanguage() != Language::EN);
}
void QuickSettingsConfigActivity::onBackButton() {
  if (slot < 0) {
    finish();
    return;
  }
  const int previousSlot = slot;
  slot = -1;
  nav.reset(previousSlot);
  resetUi();
  requestUpdate();
}
void QuickSettingsConfigActivity::collectOptions() {
  optionCount = 0;
  for (int n = 0; n < int(quickui::Shortcut::Count); ++n)
    if (n != int(quickui::Shortcut::None) &&
        quickui::offered(quickui::Shortcut(n), Frontlight.present(), Frontlight.hasColorTemperature()))
      options[optionCount++] = uint8_t(n);
  // None is listed last, although Tilt is saved after it.
  options[optionCount++] = uint8_t(quickui::Shortcut::None);
}
quickui::Shortcut QuickSettingsConfigActivity::shownAs(const int slot) const {
  const auto shortcut = quickui::Shortcut(SETTINGS.quickActions[slot]);
  return quickui::offered(shortcut, Frontlight.present(), Frontlight.hasColorTemperature()) ? shortcut
                                                                                            : quickui::Shortcut::None;
}
void QuickSettingsConfigActivity::activateIndex(int index) {
  if (index < 0 || index >= listCount()) return;
  int selection = 0;
  if (slot < 0) {
    slot = index;
    collectOptions();
    for (int n = 0; n < optionCount; ++n)
      if (quickui::Shortcut(options[n]) == shownAs(slot)) selection = n;
  } else {
    selection = slot;
    const uint8_t choice = options[index];
    const uint8_t previous = SETTINGS.quickActions[slot];
    // A tile is in one slot at most, so picking one already in use moves it here.
    if (choice != uint8_t(quickui::Shortcut::None))
      for (int n = 0; n < quickui::kSlots; ++n)
        if (n != slot && SETTINGS.quickActions[n] == choice) SETTINGS.quickActions[n] = previous;
    SETTINGS.quickActions[slot] = choice;
    saveFailed = !SETTINGS.saveToFile();
    slot = -1;
  }
  nav.reset(selection);
  app.clearTapFlash();
  resetUi();
  requestUpdate();
}
void QuickSettingsConfigActivity::buildScreen(UiScreen& screen) {
  pixelui::FontScope fonts(uiTarget, renderer, I18N.getLanguage() != Language::EN);
  useCompactSettingsRows();
  pixelui::begin(screen, saveFailed ? 52 : 0);
  for (int n = 0; n < listCount(); ++n) {
    rows[n] = {};
    rows[n].actionValue = n;
    const auto shortcut = slot < 0 ? shownAs(n) : quickui::Shortcut(options[n]);
    if (shortcut != quickui::Shortcut::None) rows[n].icon = freeink::ui::bitmapFromIcon(quickui::icon(shortcut));
    if (slot < 0) {
      std::snprintf(names[n], sizeof(names[n]), tr(STR_QUICK_SLOT), n + 1);
      rows[n].label = names[n];
      rows[n].subtitle = quickui::label(shortcut);
    } else {
      rows[n].label = quickui::label(shortcut);
      rows[n].toggle = true;
      rows[n].toggleChecked = shownAs(slot) == shortcut;
    }
  }
  props = {};
  settingsui::styleRows(props);
  props.items = rows;
  props.count = listCount();
  props.action = ACTION_ROW;
  syncListViewport(screen, props);
  quickui::styleConfiguration(props, slot >= 0);
  pixelui::list(screen, props);
  if (saveFailed) {
    const auto safe = screen.device().safeRect();
    pixelui::text(screen.target(), freeink::ui::makeRect(safe.x + 12, safe.bottom() - 48, safe.width - 24, 44),
                  tr(STR_HOME_MENU_SAVE_FAILED), 3);
  }
}
