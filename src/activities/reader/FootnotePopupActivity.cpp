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
