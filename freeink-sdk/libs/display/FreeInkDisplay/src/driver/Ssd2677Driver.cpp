#include "Ssd2677Driver.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <string.h>
#if defined(BOARD_HAS_PSRAM)
#include <esp_heap_caps.h>
#endif

namespace freeink {

namespace {

inline void pack_mono_byte_to_2bpp(uint8_t mono, uint8_t* out) {
  out[0] = 0;
  out[1] = 0;
  for (uint8_t i = 0; i < 8U; i++) {
    const uint8_t bit = static_cast<uint8_t>((mono >> (7U - i)) & 0x01U);
    const uint8_t pair = bit != 0U ? 0x03U : 0x00U;
    if (i < 4U) {
      out[0] |= static_cast<uint8_t>(pair << (6U - i * 2U));
    } else {
      out[1] |= static_cast<uint8_t>(pair << (14U - i * 2U));
    }
  }
}

inline void pack_interleave(uint8_t high_plane, uint8_t low_plane, uint8_t* out) {
  out[0] = 0;
  out[1] = 0;
  for (uint8_t i = 0; i < 8U; i++) {
    const uint8_t pair =
        static_cast<uint8_t>((((high_plane >> (7U - i)) & 0x01U) << 1U) | ((low_plane >> (7U - i)) & 0x01U));
    if (i < 4U) {
      out[0] |= static_cast<uint8_t>(pair << (6U - i * 2U));
    } else {
      out[1] |= static_cast<uint8_t>(pair << (14U - i * 2U));
    }
  }
}

uint8_t ssd2677_mono_full_waveform_for_temperature(uint8_t temp) {
  if (temp <= 10U) return 0xE8U;
  if (temp <= 20U) return 0xEBU;
  if (temp <= 30U) return 0xEEU;
  if (temp <= 127U) return 0xF1U;
  return 0xE8U;
}

uint8_t ssd2677_partial_waveform_for_temperature(uint8_t temp) {
  if (temp <= 10U) return 0x08U;
  if (temp <= 20U) return 0x0FU;
  if (temp <= 30U) return 0x19U;
  if (temp <= 127U) return 0x23U;
  return 0x08U;
}

uint8_t ssd2677_gray4_waveform_for_temperature(uint8_t temp) {
  if (temp <= 15U) return 0xF1U;
  if (temp <= 127U) return 0xFAU;
  return 0xF1U;
}

}  // namespace

const Ssd2677Config& ssd2677DefaultConfig() {
  static const Ssd2677Config cfg{};
  return cfg;
}

Ssd2677Driver::Ssd2677Driver(const Ssd2677Config& cfg)
    : _cfg(cfg),
      _w(800),
      _h(480),
      _wb(_w / 8),
      _bufferSize(static_cast<uint32_t>(_wb) * _h),
      _gray4BufferSize(static_cast<uint32_t>(_w / 4) * _h) {
  if (BoardConfig::ACTIVE.displayWidth && BoardConfig::ACTIVE.displayHeight) {
    _w = BoardConfig::ACTIVE.displayWidth;
    _h = BoardConfig::ACTIVE.displayHeight;
    _wb = _w / 8;
    _bufferSize = static_cast<uint32_t>(_wb) * _h;
    _gray4BufferSize = static_cast<uint32_t>(_w / 4) * _h;
  }
#if defined(BOARD_HAS_PSRAM)
  _prevFb = static_cast<uint8_t*>(heap_caps_malloc(_bufferSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
  _prevFb = static_cast<uint8_t*>(malloc(_bufferSize));
#endif
  if (_prevFb) {
    memset(_prevFb, 0xFF, _bufferSize);
  }
}

