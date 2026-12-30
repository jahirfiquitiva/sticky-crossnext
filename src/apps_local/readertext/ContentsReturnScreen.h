#pragma once
#include "../ui/PixelMenu.h"

namespace readertext {
inline freeink::ui::Rect returnBox(const freeink::ui::DrawTarget& target, const freeink::ui::DeviceContext& device,
                                   int statusHeight) {
  const auto safe = device.safeRect();
  freeink::ui::TextStyle style;
  style.font = pixelui::kSmall;
  const int width = std::min(int(safe.width) - 24,
                             int(target.measureText(style.font, tr(STR_READER_RETURN_POSITION), style).width) + 36);
  return freeink::ui::makeRect(safe.right() - width - 12, safe.bottom() - statusHeight - 56, width, 44);
}
inline void paintReturn(freeink::ui::DrawTarget& target, freeink::ui::Rect box, bool grayMask) {
  namespace fui = freeink::ui;
  // Zero mask bits preserve the B/W control, including its white lettering.
  target.fill(box, fui::Paint::solid(fui::Color::Black),
              grayMask              ? 0
              : chrome::lightHeader ? lightui::kControlRadius
                                    : 0);
  if (!grayMask)
    pixelui::text(target, box, tr(STR_READER_RETURN_POSITION), pixelui::kSmall, fui::Color::White,
                  fui::TextAlign::Center);
}
template <typename Screen>
void returnControl(Screen& screen, freeink::ui::Rect box) {
  // Fingers land lower than the button, on the status bar, so its touch area reaches the corner.
  constexpr int margin = 16;
  const auto area = screen.device().screen();
  const auto touch = freeink::ui::makeRect(box.x - margin, box.y - margin, area.right() - box.x + margin,
                                           area.bottom() - box.y + margin);
  screen.frame().hit(touch, 1, 0, freeink::ui::InputTouch);
  paintReturn(screen.target(), box, false);
}
}  // namespace readertext
