#pragma once

#include <ChromeRegion.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "apps_local/ui/LightUi.h"
#include "apps_local/ui/PageIndicator.h"
#include "apps_local/ui/PixelMenu.h"
#include "apps_local/words/DictionaryScreen.h"

namespace footnoteui {
namespace fui = freeink::ui;

enum Action : fui::ActionId { Close = 1, ShowInBook, Previous, Next };

struct Model {
  const char* title = "";
  int page = 1;
  int pages = 1;
  bool canShowInBook = false;
  bool rounded = false;
};

template <typename Screen>
void buildOverlay(Screen& screen, const dictionaryui::Layout& area, const Model& model) {
  auto& target = screen.target();
  const auto black = fui::Paint::solid(fui::Color::Black);
  const auto white = fui::Paint::solid(fui::Color::White);
  const auto ink = model.rounded ? black : white;
  const auto textColor = model.rounded ? fui::Color::Black : fui::Color::White;
  const int radius = model.rounded ? 8 : 0;

  target.fill(area.panel, white, radius);
  if (!model.rounded) target.fill(area.header, black);
  target.stroke(area.panel, black, model.rounded ? 1 : 2, radius);
  if (model.rounded) target.fill(fui::makeRect(area.body.x, area.header.bottom(), area.body.width, 1), black);
  target.fill(fui::makeRect(area.body.x, area.footer.y - 3, area.body.width, 1), black);

  constexpr int closeWidth = 64, closeRadius = 11, titleGap = 8;
  const auto close = fui::makeRect(area.header.right() - closeWidth, area.header.y, closeWidth, area.header.height);
  const int16_t cx = close.x + close.width / 2;
  const int16_t cy = close.y + close.height / 2;
  target.line({int16_t(cx - closeRadius), int16_t(cy - closeRadius)},
              {int16_t(cx + closeRadius), int16_t(cy + closeRadius)}, 3, ink);
  target.line({int16_t(cx + closeRadius), int16_t(cy - closeRadius)},
              {int16_t(cx - closeRadius), int16_t(cy + closeRadius)}, 3, ink);
  screen.frame().hit(close, Close, 0, fui::InputTouch);

  fui::TextStyle heading;
  heading.font = pixelui::kBody;
  heading.color = textColor;
  heading.maxLines = 1;
  target.text(
      fui::makeRect(area.body.x, area.header.y, std::max(0, close.x - area.body.x - titleGap), area.header.height),
      model.title, heading);

  constexpr int kPagerWidth = 160;
  constexpr int kControlHeight = 34;
  constexpr int kControlGap = 10;
  const bool showPager = model.pages > 1;
  if (showPager) {
    const auto pagerBand = fui::makeRect(area.footer.right() - kPagerWidth, area.footer.y, kPagerWidth, area.footer.height);
    pageui::build(screen, pagerBand, model.page, model.pages, Previous, 0, Next, 0, pixelui::kSmall, kControlHeight);
  }

  if (model.canShowInBook) {
    const char* label = tr(STR_FOOTNOTE_SHOW_IN_BOOK);
    fui::TextStyle btnTextStyle;
    btnTextStyle.font = pixelui::kSmall;
    const int availWidth = showPager ? std::max(0, area.footer.width - kPagerWidth - kControlGap) : area.footer.width;
    const int measured = target.measureText(pixelui::kSmall, label, btnTextStyle).width;
    const int btnWidth = std::clamp(measured + 24, std::min(100, availWidth), availWidth);
    const int btnX = showPager ? area.footer.x : area.footer.x + (area.footer.width - btnWidth) / 2;
    const int btnY = area.footer.y + (area.footer.height - kControlHeight) / 2;
    const auto btn = fui::makeRect(btnX, btnY, btnWidth, kControlHeight);
    lightui::surface(target, btn, white);
    lightui::outline(target, btn, black, pixelui::kBorder);
    pixelui::text(target, btn, label, pixelui::kSmall, fui::Color::Black, fui::TextAlign::Center);
    screen.frame().hit(btn, ShowInBook, 0, fui::InputTouch);
  }
}

}  // namespace footnoteui
