#pragma once

#include <FreeInkUI.h>

#include <algorithm>
#include <cstdint>

#include "apps_local/study/StudyImageView.h"

namespace bookimage {

// Draws the visible part of an 8-bit gray image in black and white. Shrinking averages the pixels
// each dot covers, so small text survives, and enlarging blends them.
template <typename Target>
void draw(const Target& target, const uint8_t* gray, const study::ImageRef& image, const freeink::ui::Rect& area,
          study::ImageView& view) {
  const auto place = study::placeImage(image, area.x, area.y, area.width, area.height, view);
  if (!gray || !place.width) return;
  const int left = std::max<int>(place.left, area.x),
            right = std::min<int>(place.left + place.width, area.x + area.width);
  const int top = std::max<int>(place.top, area.y),
            bottom = std::min<int>(place.top + place.height, area.y + area.height);
  const bool quarter = place.turns % 2;
  // The image pixel for a position along the rotated picture, on the axis that runs backwards.
  const int lastX = image.width - 1, lastY = image.height - 1;
  const auto at = [&](int rx, int ry) -> int {
    if (!quarter) return gray[ry * image.stride + rx];
    return place.turns == 1 ? gray[(lastY - rx) * image.stride + ry] : gray[rx * image.stride + lastX - ry];
  };
  const bool shrink = place.width <= place.rotatedWidth;
  static constexpr uint8_t thresholds[4][4] = {
      {8, 136, 40, 168}, {200, 72, 232, 104}, {56, 184, 24, 152}, {248, 120, 216, 88}};
  for (int y = top; y < bottom; ++y) {
    const int fromY = int64_t(y - place.top) * place.rotatedHeight * 256 / place.height;
    const int toY = int64_t(y + 1 - place.top) * place.rotatedHeight * 256 / place.height;
    const int y0 = fromY >> 8;
    const int y1 = shrink ? std::max(y0 + 1, toY >> 8) : std::min(y0 + 1, place.rotatedHeight - 1);
    for (int x = left; x < right; ++x) {
      const int fromX = int64_t(x - place.left) * place.rotatedWidth * 256 / place.width;
      const int x0 = fromX >> 8;
      int value = 0;
      if (shrink) {
        const int toX = int64_t(x + 1 - place.left) * place.rotatedWidth * 256 / place.width;
        const int x1 = std::max(x0 + 1, toX >> 8);
        for (int sy = y0; sy < y1; ++sy)
          for (int sx = x0; sx < x1; ++sx) value += at(sx, sy);
        value /= (x1 - x0) * (y1 - y0);
      } else {
        const int x1 = std::min(x0 + 1, place.rotatedWidth - 1), ax = fromX & 255, ay = fromY & 255;
        value = ((at(x0, y0) * (256 - ax) + at(x1, y0) * ax) * (256 - ay) +
                 (at(x0, y1) * (256 - ax) + at(x1, y1) * ax) * ay) >>
                16;
      }
      if (value < thresholds[y & 3][x & 3]) target.drawPixel(x, y, true);
    }
  }
}

}  // namespace bookimage
