#pragma once

#include <string>

#include "GrayImage.h"
#include "activities/Activity.h"
#include "apps_local/study/StudyImageView.h"
#include "apps_local/ui/ToyboxScreen.h"

// Shows an image of a book on its own, to zoom in, move around and rotate it. It uses the screen
// and the gestures of the flashcard images.
class BookImageActivity final : public Activity {
 public:
  BookImageActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
      : Activity("BookImage", renderer, mappedInput), path_(std::move(path)) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class State : uint8_t { Loading, Ready, Failed };

  void handleTouch();

  std::string path_;
  GrayImage image_;
  study::ImageView view_;
  toybox::Interactions interactions_;
  State state_ = State::Loading;
  bool interactionsReady_ = false, dragging_ = false;
  int dragX_ = 0, dragY_ = 0;
};
