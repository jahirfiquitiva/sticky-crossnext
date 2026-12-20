// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

// Instafeed for Sticky CrossNext: an endless feed to wear out the habit of swiping. Every post
// looks like one in a photo feed, and its photo is a Game of Life board.

#include "StickyAppApi.h"
#include "draw.h"
#include "life.h"

namespace {

using draw::put;
using draw::rect;

enum Action { kStats = 1, kCloseStats };

constexpr int kCell = 8;
// How far a finger has to travel up or down to count as a swipe, in pixels.
constexpr int kSwipe = 60;
constexpr int kTopRow = 64;
constexpr int kActionRow = 60;
constexpr int kLine = 34;

constexpr const char* kAccounts[] = {"grid.daily",    "still.life", "cell.watcher", "blinker.fan",
                                     "beige.squares", "slow.grid",  "plain.dots",   "conway.notes"};
constexpr const char* kCaptions[] = {
    "Some cells are alive. Most are not.",
    "Another grid. It looks like the last one.",
    "Nothing moved much today.",
    "These squares were here yesterday too.",
    "A few cells turned black, then some turned white.",
    "No caption needed. There is nothing to say.",
};

struct Feed {
  uint32_t post;
  uint32_t swipes;
};

const StickyHost* host = nullptr;
Feed feed{1, 0};
life::Board board;
// Taken when the app opens, so every visit shows a new feed, and swiping back within one visit
// still shows the post you just saw.
uint32_t seed = 0;
bool showStats = false;
int touchStartY = 0;

void save() { host->save("feed", &feed, sizeof(feed)); }

void start(const StickyHost* stickyHost) {
  host = stickyHost;
  seed = life::hash(host->millis());
  uint32_t length = 0;
  if (!host->load("feed", &feed, sizeof(feed), &length) || length != sizeof(feed) || feed.post == 0) feed = Feed{1, 0};
  const StickyRect content = host->content();
  const int room = content.h - kTopRow - kActionRow - 3 * kLine;
  board.side = (content.w < room ? content.w : room) / kCell;
  if (board.side > life::kMaxSide) board.side = life::kMaxSide;
  board.grow(feed.post, seed);
}

void statLine(const StickyRect panel, const int row, const char* label, const int value) {
  char line[48];
  *put(put(line, label), value) = '\0';
  host->text(rect(panel.x + 16, panel.y + 16 + row * kLine, panel.w - 32, kLine), line, STICKY_FONT_BODY,
             STICKY_ALIGN_LEFT);
}

void buildStats(const StickyRect content) {
  const StickyRect panel = rect(content.x + 24, content.y + content.h / 4, content.w - 48, 4 * kLine + 100);
  host->fill(panel, false);
  host->frame(panel);
  statLine(panel, 0, "Post ", static_cast<int>(feed.post));
  statLine(panel, 1, "Generation ", board.generation);
  statLine(panel, 2, "Cells alive: ", board.alive);
  statLine(panel, 3, "Swipes so far: ", static_cast<int>(feed.swipes));
  host->button(rect(panel.x + 16, panel.y + panel.h - 72, panel.w - 32, 56), "CLOSE", kCloseStats, 0, true);
}

void build() {
  host->header_icon("INSTAFEED", STICKY_ICON_INFO, kStats);
  const StickyRect content = host->content();
  const int x = content.x;
  const uint32_t traits = board.traits;
  const char* account = kAccounts[traits % (sizeof(kAccounts) / sizeof(kAccounts[0]))];

  // Who posted it and when, as at the top of a post.
  host->disc(x + 24, content.y + kTopRow / 2, 22, true);
  host->disc(x + 24, content.y + kTopRow / 2, 19, false);
  host->fill(rect(x + 18, content.y + kTopRow / 2 - 6, 4, 4), true);
  host->fill(rect(x + 24, content.y + kTopRow / 2, 4, 4), true);
  host->fill(rect(x + 30, content.y + kTopRow / 2 - 6, 4, 4), true);
  char line[96];
  char* end = put(put(line, account), "  ·  ");
  static constexpr const char* kUnits[] = {"m", "h", "d"};
  *put(put(end, 1 + static_cast<int>(traits / 7 % 23)), kUnits[traits / 3 % 3]) = '\0';
  host->text(rect(x + 56, content.y, content.w - 112, kTopRow), line, STICKY_FONT_BODY, STICKY_ALIGN_LEFT);
  host->text(rect(x + content.w - 48, content.y, 48, kTopRow), "...", STICKY_FONT_TITLE, STICKY_ALIGN_RIGHT);

  // The photo: the board, centered.
  const int side = board.side;
  const StickyRect photo = rect(x + (content.w - side * kCell) / 2, content.y + kTopRow, side * kCell, side * kCell);
  host->frame(photo);
  for (int cy = 0; cy < side; ++cy)
    for (int cx = 0; cx < side; ++cx)
      if (board.cells[cy][cx])
        host->fill(rect(photo.x + cx * kCell + 1, photo.y + cy * kCell + 1, kCell - 1, kCell - 1), true);

  // The buttons under a post. They are only drawn, because nothing here is worth a like.
  const int actionsY = photo.y + photo.h + kActionRow / 2;
  draw::heart(host, x + 22, actionsY);
  draw::comment(host, x + 82, actionsY);
  *put(line, static_cast<int>(traits % 140)) = '\0';
  host->text(rect(x + 102, actionsY - 20, 60, 40), line, STICKY_FONT_BODY, STICKY_ALIGN_LEFT);
  draw::send(host, x + 178, actionsY);
  draw::bookmark(host, x + content.w - 18, actionsY);

  int y = photo.y + photo.h + kActionRow;
  host->text(rect(x, y, content.w, kLine), "Liked by nobody in particular and others", STICKY_FONT_BODY,
             STICKY_ALIGN_LEFT);
  y += kLine;
  *put(put(put(line, account), "  "), kCaptions[traits / 11 % (sizeof(kCaptions) / sizeof(kCaptions[0]))]) = '\0';
  host->paragraph(rect(x, y, content.w, 2 * kLine), line, STICKY_FONT_BODY, STICKY_ALIGN_LEFT, 2);

  if (showStats) buildStats(content);
}

void scroll(const int amount) {
  if (showStats || (amount < 0 && feed.post == 1)) return;
  feed.post += amount;
  ++feed.swipes;
  save();
  board.grow(feed.post, seed);
  host->refresh();
}

void action(const int id, int, bool) {
  if (id != kStats && id != kCloseStats) return;
  showStats = id == kStats;
  host->refresh();
}

// Swiping up shows the next post, as in every feed, and swiping down goes back one.
void touch(const int phase, int16_t, const int16_t y) {
  if (phase == STICKY_TOUCH_DOWN) touchStartY = y;
  if (phase != STICKY_TOUCH_UP) return;
  if (touchStartY - y >= kSwipe) scroll(1);
  if (y - touchStartY >= kSwipe) scroll(-1);
}

bool back() {
  if (!showStats) return false;
  action(kCloseStats, 0, false);
  return true;
}

// The side buttons scroll too.
void nav(const int amount) { scroll(amount > 0 ? 1 : -1); }

const StickyApp kApp = {
    3,       "instafeed", "Instafeed", STICKY_APP_VERSION("1.0.0"), start, build, action, nav, nullptr, back,
    nullptr, nullptr,     touch,
};

}  // namespace

extern "C" __attribute__((visibility("default"))) const StickyApp* sticky_app(void) { return &kApp; }

STICKY_APP_TYPE("app");

// The Instagram glyph as Lucide draws it (ISC license), flipped, because the feed is a joke on it.
STICKY_APP_ICON(
    "FFFFFFFFFF0000FFF800001FF000000FE1FFFF87C3FFFFC3C7FFFFE3CF7FFFF3"
    "8E3FFFF18F3C3FF18FF00FF18FE007F18FC3C3F18FC7E3F18F8FF3F18F8FF1F1"
    "8F8FF1F18F8FF3F18FC7E3F18FC3C3F18FE007F18FF00FF18FFE7FF18FFFFFF1"
    "CFFFFFF3C7FFFFE3C3FFFFC3E1FFFF87F000000FF800001FFF0000FFFFFFFFFF");
