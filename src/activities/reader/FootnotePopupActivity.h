#pragma once

#include <Epub/Page.h>
#include <GfxRenderer.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "FootnotePopupScreen.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "util/ButtonNavigator.h"

// Floating popup viewer for an EPUB footnote overlaid on the active reading page.
// Dismisses back to the reading page on Close/Back/outside-tap, or returns a
// non-cancelled ActivityResult when the user taps "Show in book".
class FootnotePopupActivity final : public Activity, protected UiAppHost {
 public:
  FootnotePopupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title, std::string html,
                        bool canShowInBook);

  void showOverPage(std::unique_ptr<Page> page, int font, int x, int y, freeink::ui::Rect anchor);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override {
    dismiss();
    return true;
  }
  bool handleReaderTextSettingsGesture() override {
    dismiss();
    return true;
  }

 private:
  struct Line {
    uint32_t start;
    uint16_t len;
  };

  dictionaryui::Layout screenLayout() const;
  void prepareContent();
  bool layoutHtmlPages(const freeink::ui::Rect& body);
  void wrapPlainText(const freeink::ui::Rect& body);
  int measureSpan(int fontId, const char* text, size_t len) const;
  void drawBody(int fontId, int x, int startY) const;
  void turnPage(int delta);
  void dismiss();
  void activateShowInBook();

  static void buildScreen(UiScreen& screen, void* context);

  std::string title;
  std::string html;
  std::string plainText;
  bool canShowInBook = false;

  std::unique_ptr<Page> readingPage;
  int readingFont = 0;
  int readingX = 0;
  int readingY = 0;
  GfxRenderer::Orientation readingOrientation{};
  freeink::ui::Rect anchorRect{};

  std::vector<std::unique_ptr<Page>> pages;
  std::vector<Line> lines;
  int currentPage = 0;
  int totalPages = 1;
  int linesPerPage = 1;
  int bodyFontId = 0;
  ButtonNavigator buttonNavigator;
};
