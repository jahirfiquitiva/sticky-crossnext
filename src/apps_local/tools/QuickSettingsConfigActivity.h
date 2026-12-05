#pragma once
#include "../../activities/UiListActivity.h"
#include "../ui/QuickSettingsScreen.h"
class QuickSettingsConfigActivity final : public UiListActivity {
 public:
  QuickSettingsConfigActivity(GfxRenderer& renderer, MappedInputManager& input)
      : UiListActivity("QuickSettingsConfig", renderer, input) {}

 protected:
  int listCount() const override { return slot < 0 ? quickui::kSlots : optionCount; }
  const char* headerTitle() const override { return tr(STR_QUICK_CUSTOMISE); }
  void buildScreen(UiScreen&) override;
  void drawChrome() override;
  void drawFooter() override {}
  void activateIndex(int) override;
  void onBackButton() override;

 private:
  // The tiles this board can use, in the order the list shows them.
  void collectOptions();
  // What a slot shows: a tile this board cannot use counts as empty.
  quickui::Shortcut shownAs(int slot) const;

  int slot = -1;
  bool saveFailed = false;
  uint8_t options[int(quickui::Shortcut::Count)]{};
  int optionCount = 0;
  freeink::ui::ListItem rows[int(quickui::Shortcut::Count)]{};
  freeink::ui::ListProps props;
  char names[4][48]{};
};
