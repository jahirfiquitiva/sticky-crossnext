// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#pragma once

// Text, shapes and memmove for Instafeed, from the kit in sticky-crossnext-apps. We copy only
// the helpers Instafeed uses, so there is no second copy of the whole kit to keep identical.

#include "StickyAppApi.h"

namespace draw {

inline StickyRect rect(const int x, const int y, const int w, const int h) {
  return StickyRect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w), static_cast<int16_t>(h)};
}

// The loader's libc has no snprintf, so we join text and numbers by hand. Each returns the end
// of what it wrote, so calls chain: put(put(line, "Post "), post).
inline char* put(char* out, const char* text) {
  while (*text) *out++ = *text++;
  *out = 0;
  return out;
}

inline char* put(char* out, int number) {
  if (number < 0) {
    *out++ = '-';
    number = -number;
  }
  char digits[10];
  int count = 0;
  do {
    digits[count++] = static_cast<char>('0' + number % 10);
    number /= 10;
  } while (number && count < 10);
  while (count) *out++ = digits[--count];
  *out = 0;
  return out;
}

/**
 * Fills a triangle with horizontal lines, because the host draws no polygons.
 *
 * @param host Host to draw with.
 * @param x0 First corner's x.
 * @param y0 First corner's y.
 * @param x1 Second corner's x.
 * @param y1 Second corner's y.
 * @param x2 Third corner's x.
 * @param y2 Third corner's y.
 */
inline void triangle(const StickyHost* host, int x0, int y0, int x1, int y1, int x2, int y2) {
  auto swap = [](int& a, int& b) {
    const int t = a;
    a = b;
    b = t;
  };
  if (y1 < y0) swap(y0, y1), swap(x0, x1);
  if (y2 < y0) swap(y0, y2), swap(x0, x2);
  if (y2 < y1) swap(y1, y2), swap(x1, x2);
  if (y2 == y0) return;
  for (int y = y0; y <= y2; ++y) {
    const int a = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
    const int b = y < y1 ? (y1 == y0 ? x1 : x0 + (x1 - x0) * (y - y0) / (y1 - y0))
                         : (y2 == y1 ? x1 : x1 + (x2 - x1) * (y - y1) / (y2 - y1));
    host->fill(rect(a < b ? a : b, y, (a < b ? b - a : a - b) + 1, 1), true);
  }
}

// An outlined heart: two discs and a triangle filled black, then hollowed out in white.
inline void heart(const StickyHost* host, const int cx, const int cy) {
  host->disc(cx - 7, cy - 5, 9, true);
  host->disc(cx + 7, cy - 5, 9, true);
  triangle(host, cx - 15, cy - 2, cx + 15, cy - 2, cx, cy + 14);
  host->disc(cx - 7, cy - 5, 6, false);
  host->disc(cx + 7, cy - 5, 6, false);
  host->fill(rect(cx - 11, cy - 5, 22, 5), false);
  host->fill(rect(cx - 8, cy, 16, 4), false);
  host->fill(rect(cx - 4, cy + 4, 8, 4), false);
}

inline void comment(const StickyHost* host, const int cx, const int cy) {
  host->disc(cx, cy, 14, true);
  host->disc(cx, cy, 11, false);
  triangle(host, cx - 12, cy + 6, cx - 4, cy + 12, cx - 15, cy + 16);
}

inline void send(const StickyHost* host, const int cx, const int cy) {
  host->line(cx - 14, cy - 12, cx + 14, cy - 12, 3);
  host->line(cx + 14, cy - 12, cx + 2, cy + 14, 3);
  host->line(cx + 2, cy + 14, cx - 2, cy - 2, 3);
  host->line(cx - 2, cy - 2, cx - 14, cy - 12, 3);
  host->line(cx - 2, cy - 2, cx + 14, cy - 12, 3);
}

inline void bookmark(const StickyHost* host, const int cx, const int cy) {
  host->line(cx - 10, cy - 14, cx + 10, cy - 14, 3);
  host->line(cx - 10, cy - 14, cx - 10, cy + 14, 3);
  host->line(cx + 10, cy - 14, cx + 10, cy + 14, 3);
  host->line(cx - 10, cy + 14, cx, cy + 5, 3);
  host->line(cx + 10, cy + 14, cx, cy + 5, 3);
}

}  // namespace draw

// Copies that move structs compile to memmove, which the firmware does not export to apps. Only
// app.cpp includes this header, so it is defined once.
extern "C" void* memmove(void* to, const void* from, const unsigned int length) {
  auto* out = static_cast<unsigned char*>(to);
  const auto* in = static_cast<const unsigned char*>(from);
  if (out < in)
    for (unsigned int i = 0; i < length; ++i) out[i] = in[i];
  else
    for (unsigned int i = length; i > 0; --i) out[i - 1] = in[i - 1];
  return to;
}
