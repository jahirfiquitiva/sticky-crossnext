#include "FootnotePopupActivity.h"

#include <ChromeRegion.h>
#include <FontCacheManager.h>
#include <I18n.h>
#include <Logging.h>
#include <SdCardFontSystem.h>
#include <Utf8.h>

#include <algorithm>
#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "apps_local/ui/PixelMenuTheme.h"
#include "util/DictHtmlPages.h"
#include "util/HtmlToPlainText.h"

extern SdCardFontSystem sdFontSystem;

namespace {
constexpr size_t MAX_LINE_BYTES = 191;
constexpr float PLAIN_TEXT_LINE_SPACING = 1.2f;
constexpr size_t MAX_STYLED_HTML_BYTES = 16 * 1024;
}  // namespace

FootnotePopupActivity::FootnotePopupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title,
                                             std::string html, const bool canShowInBook)
    : Activity("FootnotePopup", renderer, mappedInput),
      UiAppHost(renderer),
      title(std::move(title)),
      html(std::move(html)),
      canShowInBook(canShowInBook) {}

void FootnotePopupActivity::showOverPage(std::unique_ptr<Page> page, const int font, const int x, const int y,
                                         const freeink::ui::Rect anchor) {
  readingPage = std::move(page);
  readingFont = font;
  readingX = x;
  readingY = y;
  readingOrientation = renderer.getOrientation();
  anchorRect = anchor;
}

void FootnotePopupActivity::onEnter() {
  sdFontSystem.ensureBundledFonts(renderer);
  Activity::onEnter();
  resetUi();
  app.setScreen(&FootnotePopupActivity::buildScreen, this);
  setEdgeBackEnabled(true);
  for (auto action : {footnoteui::Close, footnoteui::ShowInBook, footnoteui::Previous, footnoteui::Next}) {
    app.on(
        action,
        [](const freeink::ui::ActionEvent& event, void* context) {
          auto& self = *static_cast<FootnotePopupActivity*>(context);
          self.app.clearTapFlash();
          switch (event.action) {
            case footnoteui::Close:
              self.dismiss();
              break;
            case footnoteui::ShowInBook:
              self.activateShowInBook();
              break;
            case footnoteui::Previous:
              self.turnPage(-1);
              break;
            case footnoteui::Next:
              self.turnPage(1);
              break;
          }
        },
        this);
  }
  prepareContent();
  requestUpdate();
}

void FootnotePopupActivity::onExit() {
  Activity::onExit();
  if (auto* fcm = renderer.getFontCacheManager()) {
    fcm->releaseSdFontCaches();
  }
}

dictionaryui::Layout FootnotePopupActivity::screenLayout() const {
  return dictionaryui::overlayLayout(uiTarget.deviceContext(), anchorRect);
}

void FootnotePopupActivity::prepareContent() {
  pages.clear();
  lines.clear();
  plainText.clear();
  currentPage = 0;
  totalPages = 1;
  bodyFontId = SETTINGS.getReaderFontId();

  const auto body = screenLayout().body;
  if (html.size() <= MAX_STYLED_HTML_BYTES && layoutHtmlPages(body)) {
    return;
  }

  plainText = htmlToPlainText(html);
  if (plainText.empty()) {
    plainText = html;
  }
  wrapPlainText(body);
}

bool FootnotePopupActivity::layoutHtmlPages(const freeink::ui::Rect& body) {
  if (body.width <= 0 || body.height <= 0) return false;
  if (!buildDictionaryHtmlPages(renderer, bodyFontId, html, static_cast<uint16_t>(body.width),
                                static_cast<uint16_t>(body.height), pages)) {
    return false;
  }
  totalPages = static_cast<int>(pages.size());
  currentPage = 0;
  return true;
}

int FootnotePopupActivity::measureSpan(const int fontId, const char* text, size_t len) const {
  char buf[MAX_LINE_BYTES + 1];
  len = std::min(len, MAX_LINE_BYTES);
  memcpy(buf, text, len);
  buf[len] = '\0';
  return renderer.getTextAdvanceX(fontId, buf, EpdFontFamily::REGULAR);
}

void FootnotePopupActivity::wrapPlainText(const freeink::ui::Rect& body) {
  lines.clear();
  lines.reserve(plainText.size() / 32 + 8);
  renderer.ensureSdCardFontReady(bodyFontId, plainText.c_str(), 0x01);

  const int maxWidth = body.width;
  const int spaceWidth = renderer.getSpaceWidth(bodyFontId, EpdFontFamily::REGULAR);
  const int lineHeight = std::max(1, renderer.getLineHeight(bodyFontId, PLAIN_TEXT_LINE_SPACING));
  linesPerPage = std::max(1, body.height / lineHeight);

  const char* text = plainText.c_str();
  const uint32_t n = static_cast<uint32_t>(plainText.size());
  uint32_t lineStart = 0;
  uint32_t lineEnd = 0;
  int lineWidth = 0;

  const auto flushLine = [&](const uint32_t nextStart) {
    lines.push_back({lineStart, static_cast<uint16_t>(lineEnd - lineStart)});
    lineStart = nextStart;
    lineEnd = nextStart;
    lineWidth = 0;
  };

  uint32_t i = 0;
  while (i < n) {
    const char c = text[i];
    if (c == '\n' || c == '\0') {
      if (lineEnd > lineStart || (!lines.empty() && lines.back().len != 0))
        flushLine(i + 1);
      else
        lineStart = lineEnd = i + 1;
      ++i;
      continue;
    }
    if (c == ' ' || c == '\t' || c == '\r') {
      ++i;
      continue;
    }

    const uint32_t tokenStart = i;
    while (i < n && text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n' && text[i] != '\0' &&
           i - tokenStart < MAX_LINE_BYTES) {
      ++i;
    }
    while (i - tokenStart > 1 && (text[i] & 0xC0) == 0x80) --i;
    const uint32_t tokenLen = i - tokenStart;
    const int tokenWidth = measureSpan(bodyFontId, text + tokenStart, tokenLen);

    if (lineEnd == lineStart) {
      lineStart = tokenStart;
      lineEnd = tokenStart + tokenLen;
      lineWidth = tokenWidth;
    } else if (lineWidth + spaceWidth + tokenWidth <= maxWidth && tokenStart + tokenLen - lineStart <= UINT16_MAX) {
      lineEnd = tokenStart + tokenLen;
      lineWidth += spaceWidth + tokenWidth;
    } else {
      flushLine(tokenStart);
      lineEnd = tokenStart + tokenLen;
      lineWidth = tokenWidth;
    }

    while (lineWidth > maxWidth && lineEnd - lineStart > 1) {
      const uint32_t len = lineEnd - lineStart;
      uint32_t lastFit = 0;
      for (uint32_t f = 1; f <= len; ++f) {
        if (f == len || (text[lineStart + f] & 0xC0) != 0x80) {
          if (measureSpan(bodyFontId, text + lineStart, f) > maxWidth) break;
          lastFit = f;
        }
      }
      if (lastFit == 0) {
        lastFit = 1;
        while (lastFit < len && (text[lineStart + lastFit] & 0xC0) == 0x80) ++lastFit;
      }
      const uint32_t rest = lineStart + lastFit;
      lineEnd = rest;
      flushLine(rest);
      lineEnd = rest + (len - lastFit);
      lineWidth = measureSpan(bodyFontId, text + lineStart, lineEnd - lineStart);
    }
  }
  if (lineEnd > lineStart) flushLine(n);
  while (!lines.empty() && lines.back().len == 0) lines.pop_back();

  totalPages = std::max(1, (static_cast<int>(lines.size()) + linesPerPage - 1) / linesPerPage);
  currentPage = 0;
}

void FootnotePopupActivity::loop() {
  if (readingPage && readingOrientation != renderer.getOrientation()) {
    dismiss();
    return;
  }

  RenderLock lock;
  const auto routed = routeTouch(mappedInput);

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    dismiss();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (canShowInBook) {
      activateShowInBook();
    } else {
      dismiss();
    }
    return;
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    turnPage(1);
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right) {
    turnPage(-1);
    return;
  }

  const auto& touch = routed.snap;
  if (!routed && touch.touchReleased && touch.touchX >= 0 && touch.touchY >= 0) {
    const auto area = screenLayout();
    if (readingPage && !area.panel.contains(touch.touchX, touch.touchY)) {
      dismiss();
      return;
    }
    if (totalPages > 1 && area.body.contains(touch.touchX, touch.touchY)) {
      turnPage(touch.touchX < area.body.x + area.body.width / 3 ? -1 : 1);
      return;
    }
  }

  buttonNavigator.onNext([this] { turnPage(1); });
  buttonNavigator.onPrevious([this] { turnPage(-1); });
}

void FootnotePopupActivity::drawBody(const int fontId, const int x, const int startY) const {
  if (!pages.empty()) {
    pages[currentPage]->render(renderer, fontId, x, startY);
    return;
  }
  const int lineHeight = renderer.getLineHeight(fontId, PLAIN_TEXT_LINE_SPACING);
  char buf[MAX_LINE_BYTES + 1];
  const int firstLine = currentPage * linesPerPage;
  const int lastLine = std::min(firstLine + linesPerPage, static_cast<int>(lines.size()));
  for (int i = firstLine; i < lastLine; ++i) {
    if (lines[i].len == 0) continue;
    const size_t len = std::min(static_cast<size_t>(lines[i].len), MAX_LINE_BYTES);
    memcpy(buf, plainText.c_str() + lines[i].start, len);
    buf[len] = '\0';
    renderer.drawText(fontId, x, startY + (i - firstLine) * lineHeight, buf);
  }
}

void FootnotePopupActivity::render(RenderLock&&) {
  if (readingPage && readingOrientation != renderer.getOrientation()) return;
  renderer.clearScreen();

  const auto body = screenLayout().body;
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  if (readingPage) readingPage->render(renderer, readingFont, readingX, readingY);
  drawBody(bodyFontId, body.x, body.y);
  scope.endScanAndPrewarm();

  if (readingPage) {
    readingPage->render(renderer, readingFont, readingX, readingY);
    if (anchorRect.width > 0 && anchorRect.height > 0) {
      renderer.drawRect(anchorRect.x - 1, anchorRect.y, anchorRect.width + 2, anchorRect.height);
    }
  }
  renderUi();
  const auto clip = renderer.getClipRect();
  renderer.setClipRect(body.x, body.y, body.width, body.height);
  drawBody(bodyFontId, body.x, body.y);
  renderer.setClipRect(clip[0], clip[1], clip[2], clip[3]);
  renderer.displayBuffer();
}

void FootnotePopupActivity::turnPage(const int delta) {
  if (!routingReady()) return;
  const int next = std::clamp(currentPage + delta, 0, totalPages - 1);
  if (next == currentPage) return;
  currentPage = next;
  requestUpdate();
}

void FootnotePopupActivity::dismiss() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void FootnotePopupActivity::activateShowInBook() {
  ActivityResult result;
  result.isCancelled = false;
  setResult(std::move(result));
  finish();
}

void FootnotePopupActivity::buildScreen(UiScreen& screen, void* context) {
  auto& self = *static_cast<FootnotePopupActivity*>(context);
  pixelui::FontScope fonts(self.uiTarget, self.renderer, I18N.getLanguage() != Language::EN);
  footnoteui::Model model;
  model.title = self.title.c_str();
  model.page = self.currentPage + 1;
  model.pages = self.totalPages;
  model.canShowInBook = self.canShowInBook;
  model.rounded = ::chrome::lightHeader;
  footnoteui::buildOverlay(screen, self.screenLayout(), model);
}
