#pragma once

#include <I18n.h>

#include "activities/Activity.h"
#include "apps_local/readertext/TouchZone.h"
#include "components/OptionPopup.h"
#include "components/UiAppHost.h"

namespace touchzone {
inline constexpr StrId ACTION_LABELS[] = {
    StrId::STR_TOUCH_ZONE_NO_ACTION,
    StrId::STR_NEXT_PAGE,
    StrId::STR_PREV_PAGE,
    StrId::STR_READER_MENU,
    StrId::STR_BOOKMARK_OPTION,
    StrId::STR_SELECT_CHAPTER,
    StrId::STR_DICTIONARY,
    StrId::STR_SAVE_CLIPPING,
    StrId::STR_TOUCH_ZONE_NEXT_CHAPTER,
    StrId::STR_TOUCH_ZONE_PREV_CHAPTER,
    StrId::STR_HOME_SHORTCUT,
};
static_assert(sizeof(ACTION_LABELS) / sizeof(ACTION_LABELS[0]) == static_cast<size_t>(touchzone::Action::Count));

inline constexpr StrId PRESET_LABELS[] = {
    StrId::STR_TOUCH_ZONE_PRESET_DEFAULT, StrId::STR_TOUCH_ZONE_PRESET_TAP_ANYWHERE, StrId::STR_TOUCH_ZONE_PRESET_LEFT,
    StrId::STR_TOUCH_ZONE_PRESET_RIGHT,   StrId::STR_TOUCH_ZONE_PRESET_TOP_BOTTOM,   StrId::STR_TOUCH_ZONE_PRESET_CLEAR,
};
static_assert(sizeof(PRESET_LABELS) / sizeof(PRESET_LABELS[0]) == static_cast<size_t>(touchzone::Preset::Count));
}  // namespace touchzone

// The 3x3 reader tap grid, from @loitq07: tap an area to pick its action, and the buttons
// below turn the grid on or off and apply a preset.
class TouchZoneSettingsActivity final : public Activity, private UiAppHost {
 public:
  TouchZoneSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool allowsRemoteControl() const override { return true; }

 private:
  static constexpr int kToggleItem = touchzone::kZoneCount;
  static constexpr int kPresetItem = touchzone::kZoneCount + 1;
  static constexpr int kItemCount = touchzone::kZoneCount + 2;
  static constexpr freeink::ui::ActionId ACTION_ITEM = 1;

  OptionPopup optionPopup;
  int focusIndex = 0;
  bool buttonFocus = false;
  char toggleLabel[64]{};
  char zoneHeadline[64]{};

  static void screenTrampoline(UiScreen& screen, void* user);
  static void onAction(const freeink::ui::ActionEvent& event, void* user);

  void buildScreen(UiScreen& screen);
  void activateItem(int index);
  void save();
};
