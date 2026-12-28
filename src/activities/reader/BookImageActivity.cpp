#include "BookImageActivity.h"

#include <I18n.h>

#include "CrossPointSettings.h"
#include "GrayImageView.h"
#include "HapticFeedback.h"
#include "apps_local/study/StudyScreens.h"
#include "apps_local/ui/PixelMenuTheme.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

void BookImageActivity::onEnter() {
  Activity::onEnter();
  // A swipe from the edge moves the image instead of closing it.
  setEdgeBackEnabled(false);
  view_.reset();
  requestUpdate();
}

void BookImageActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (state_ == State::Loading) {
    RenderLock lock;
    GUI.drawLoadingScreen(renderer, tr(STR_LOADING_POPUP));
    state_ = image_.load(path_) ? State::Ready : State::Failed;
    requestUpdate();
    return;
  }
  handleTouch();
}

void BookImageActivity::handleTouch() {
  RenderLock lock;
  if (!interactionsReady_ || !interactions_.routable()) return;
  const auto touch = touchSnapshotFrom(mappedInput);
  const auto event = interactions_.route(touch);
  const auto area = studyui::imageViewport(toybox::makeTarget(renderer).deviceContext(), view_.zoom);
  if (event.action == studyui::ImagePan && touch.touchHeld && view_.zoom) {
    if (dragging_) {
      const int beforeX = view_.panX, beforeY = view_.panY;
      view_.panX += touch.touchX - dragX_;
      view_.panY += touch.touchY - dragY_;
      study::placeImage(image_.ref(), area.x, area.y, area.width, area.height, view_);
      if (view_.panX != beforeX || view_.panY != beforeY) requestUpdate();
    }
    dragging_ = true;
    dragX_ = touch.touchX;
    dragY_ = touch.touchY;
    return;
  }
  if (!touch.touchHeld) dragging_ = false;
  if (!touch.touchReleased) return;
  if (event && event.action != studyui::ImagePan) haptic_feedback::touchAction();
  switch (event.action) {
    case studyui::ImageStep: {
      const auto direction = study::imageStepDirection(event.value, view_.turns);
      if (!study::panImageThird(image_.ref(), area.width, area.height, view_, direction.x, direction.y)) return;
      break;
    }
    case studyui::ImageZoom:
      view_.magnify(event.value);
      break;
    case studyui::ImageRotate:
      view_.rotate(SETTINGS.rotationDirection != 0);
      break;
    case studyui::ImageFit:
      view_.fit();
      break;
    default:
      return;
  }
  requestUpdate();
}

void BookImageActivity::render(RenderLock&&) {
  if (state_ == State::Loading) return;
  renderer.clearScreen();
  auto target = toybox::makeTarget(renderer);
  pixelui::bindFonts(target, renderer, true);
  const fui::InputSnapshot none;
  toybox::Frame frame(target, target.deviceContext(), none, interactions_, nullptr, toybox::headerStatus(renderer));
  toybox::Screen screen(frame);
  studyui::buildImage(screen, view_.zoom, view_.turns);
  const auto area = studyui::imageViewport(screen.device(), view_.zoom);
  if (state_ == State::Ready) {
    bookimage::draw(renderer, image_.pixels(), image_.ref(), area, view_);
    renderer.preserveImagePolarity(area.x, area.y, area.width, area.height);
  } else {
    UITheme::drawCenteredWrappedText(renderer, Rect{area.x, area.y, area.width, area.height}, UI_12_FONT_ID,
                                     tr(STR_BOOK_IMAGE_ERROR), 4);
  }
  interactionsReady_ = true;
  toybox::reportOverflow(interactions_, "Book image", &renderer);
  renderer.displayBuffer();
}
