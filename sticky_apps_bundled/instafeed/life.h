// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// The photo of each post: a Game of Life board, grown from a random start for a random number
// of generations. The same post number and seed always grow the same board.

#include <stdint.h>

namespace life {

constexpr int kMaxSide = 64;
constexpr int kMaxGenerations = 120;

// A xorshift generator, because the loader's libc has no rand.
struct Random {
  uint32_t state = 0x9E3779B9u;
  uint32_t operator()() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }
  void seed(const uint32_t value) { state ^= value | 1; }
};

inline uint32_t hash(uint32_t value) {
  value ^= value >> 16;
  value *= 0x7FEB352Du;
  value ^= value >> 15;
  value *= 0x846CA68Bu;
  return value ^ (value >> 16);
}

struct Board {
  int side = 0;
  bool cells[kMaxSide][kMaxSide];
  bool next[kMaxSide][kMaxSide];
  int generation = 0;
  int alive = 0;
  // Picks the account, caption and counts shown around the photo.
  uint32_t traits = 0;

  // The board wraps around its edges, so nothing dies just for reaching one.
  void step() {
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) {
        int neighbors = 0;
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx)
            if ((dx || dy) && cells[(y + dy + side) % side][(x + dx + side) % side]) ++neighbors;
        next[y][x] = neighbors == 3 || (neighbors == 2 && cells[y][x]);
      }
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) cells[y][x] = next[y][x];
  }

  void grow(const uint32_t post, const uint32_t seed) {
    Random random;
    random.seed(hash(post ^ seed));
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) cells[y][x] = random() % 4 == 0;
    generation = 1 + static_cast<int>(random() % kMaxGenerations);
    for (int i = 0; i < generation; ++i) step();
    alive = 0;
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) alive += cells[y][x];
    traits = random();
  }
};

}  // namespace life
