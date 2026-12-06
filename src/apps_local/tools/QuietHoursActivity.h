// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Settings > Controls > Quiet hours: turns quiet hours on or off and sets their start and end
// times. Nothing is saved until Confirm, so Back leaves the settings as they were.

#include "../ui/ToyboxScreen.h"
#include "activities/Activity.h"

class QuietHoursActivity final : public Activity {
 public:
  QuietHoursActivity(GfxRenderer& r, MappedInputManager& i) : Activity("QuietHours", r, i) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  // Fields in side button order: on/off, start hour, start minute, end hour and end minute.
  static constexpr int kFieldCount = 5;
  void step(int field, int delta);
  void commit();
  bool enabled = false, ready = false;
  int hours[2] = {}, minutes[2] = {};
  int selected = 0;
  toybox::Interactions interactions;
};
