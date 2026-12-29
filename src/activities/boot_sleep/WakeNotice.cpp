#include "WakeNotice.h"

#include <ChromeRegion.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include "components/UITheme.h"

void showWakeNotice(GfxRenderer& renderer) {
  // The light style draws its border inside the box, and the others around it.
  const int border = chrome::lightHeader ? 0 : UITheme::getInstance().getMetrics().popupFrameThickness;
  for (const bool onBlack : {false, true}) {
    renderer.clearScreen(onBlack ? 0x00 : 0xFF);
    // As wide as the box shown when going to sleep, so both look the same.
    const Rect box = GUI.paintPopup(renderer, tr(STR_WAKING_UP), tr(STR_ENTERING_SLEEP));
    renderer.displayNotice(box.x - border, box.y - border, box.width + 2 * border, box.height + 2 * border, onBlack);
  }
  renderer.clearScreen();
}
