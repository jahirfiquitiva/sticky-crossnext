#pragma once

#include <I18n.h>
#include <Memory.h>

#include <memory>

#include "ConfirmationActivity.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "apps_local/ui/TouchLock.h"

// On the Sticky, only holding both side keys unlocks the touchscreen, so we explain that before
// locking, while touch still works to tap Lock. From loitq07's CrossNext for Sticky.
namespace touchlockhint {

inline bool needed() { return touchlock::usesSideCombo() && !SETTINGS.touchScreenLocked; }

inline std::unique_ptr<ConfirmationActivity> make(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  auto dialog =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_TOUCHSCREEN_LOCK),
                                              tr(STR_TOUCH_LOCK_HINT_BODY), tr(STR_CANCEL), tr(STR_TOUCH_LOCK_CONFIRM));
  if (dialog) dialog->useMessageBody();
  return dialog;
}

inline void confirmLock(MappedInputManager& mappedInput) {
  SETTINGS.touchScreenLocked = 1;
  // The tap on Lock is still in progress, and it must not reach the screen underneath.
  mappedInput.swallowCurrentTouch();
  mappedInput.resetHomeButtonInput();
  SETTINGS.saveToFile();
}

}  // namespace touchlockhint
