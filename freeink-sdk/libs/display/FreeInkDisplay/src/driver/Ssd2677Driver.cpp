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

Ssd2677Driver::~Ssd2677Driver() {
  if (_prevFb) {
    free(_prevFb);
    _prevFb = nullptr;
  }
  if (_gray4Fb) {
    free(_gray4Fb);
    _gray4Fb = nullptr;
  }
}

uint32_t Ssd2677Driver::spiHz() const {
  return BoardConfig::ACTIVE.displaySpiHz ? BoardConfig::ACTIVE.displaySpiHz : _cfg.spiHz;
}

PanelGeometry Ssd2677Driver::geometry() const { return {_w, _h, _wb, _bufferSize}; }

void Ssd2677Driver::initController(EpdBus& bus) {
  static const uint8_t psr[] = {0x2F, 0x0E};
  static const uint8_t booster[] = {0x0F, 0x8B, 0x93, 0xC1};
  static const uint8_t timing[] = {0x76, 0x76, 0x76, 0x5A, 0x9D, 0x8A, 0x76, 0x62};
  static const uint8_t resolution[] = {0x03, 0x20, 0x02, 0xA8};
  static const uint8_t gsst[] = {0x00, 0x00, 0x00, 0x00};

  bus.reset(10);
  bus.waitBusy("ssd2677_rst");

  bus.cmd(0x00);
  bus.data(psr, sizeof(psr));
  bus.waitBusy("ssd2677_psr");

  bus.cmd(0x06);
  bus.data(booster, sizeof(booster));

  bus.cmd(0xE7);
  bus.data(0xC1);

  bus.cmd(0x30);
  bus.data(0x08);

  bus.cmd(0x50);
  bus.data(0x77);

  bus.cmd(0x62);
  bus.data(timing, sizeof(timing));

  bus.cmd(0x61);
  bus.data(resolution, sizeof(resolution));

  bus.cmd(0xE0);
  bus.data(0x10);

  bus.cmd(0x65);
  bus.data(gsst, sizeof(gsst));

  bus.cmd(0xE9);
  bus.data(0x01);

  bus.waitBusy("ssd2677_init_ready");
}

uint8_t Ssd2677Driver::readTemperature(EpdBus& bus) {
  (void)bus;
  return _cfg.fallbackTemperature;
}

void Ssd2677Driver::latchWaveform(EpdBus& bus, RefreshMode mode, bool gray4) {
  const uint8_t temp = readTemperature(bus);
  uint8_t waveform = 0;
  if (gray4) {
    waveform = ssd2677_gray4_waveform_for_temperature(temp);
  } else if (mode == RefreshMode::Fast) {
    waveform = ssd2677_partial_waveform_for_temperature(temp);
  } else {
    waveform = ssd2677_mono_full_waveform_for_temperature(temp);
  }

  bus.cmd(0xE0);
  bus.data(0x12);
  bus.cmd(0xE6);
  bus.data(waveform);
  bus.cmd(0xA5);
  bus.waitBusy("ssd2677_latch");
  delay(10);
}

// The SSD2677 takes rows in gate order with no data-entry-mode register, but the
// Sticky mounts it gate-reversed relative to the SSD1677 revision (whose driver
// writes Y-decrementing). Stream the framebuffer bottom row first so both
// revisions show the same image; streaming top-down mirrors the portrait UI
// left-to-right.
void Ssd2677Driver::streamFullMono(EpdBus& bus, const uint8_t* fb) {
  constexpr size_t IN_CHUNK = 512;
  uint8_t out[IN_CHUNK * 2];
  const size_t rowsPerChunk = _wb && _wb <= IN_CHUNK ? IN_CHUNK / _wb : 1;

  bus.cmd(0x10);
  for (uint32_t row = 0; row < _h;) {
    size_t used = 0;
    for (size_t n = 0; n < rowsPerChunk && row < _h; n++, row++) {
      const uint8_t* src = fb + static_cast<size_t>(_h - 1U - row) * _wb;
      for (uint16_t i = 0; i < _wb; i++) pack_mono_byte_to_2bpp(src[i], &out[(used + i) * 2]);
      used += _wb;
    }
    bus.data(out, static_cast<uint16_t>(used * 2));
  }
}

void Ssd2677Driver::streamPartialDiff(EpdBus& bus, const uint8_t* prev, const uint8_t* curr) {
  constexpr size_t IN_CHUNK = 512;
  uint8_t out[IN_CHUNK * 2];
  const size_t rowsPerChunk = _wb && _wb <= IN_CHUNK ? IN_CHUNK / _wb : 1;

  bus.cmd(0x10);
  for (uint32_t row = 0; row < _h;) {
    size_t used = 0;
    for (size_t n = 0; n < rowsPerChunk && row < _h; n++, row++) {
      const size_t base = static_cast<size_t>(_h - 1U - row) * _wb;
      for (uint16_t i = 0; i < _wb; i++) pack_interleave(prev[base + i], curr[base + i], &out[(used + i) * 2]);
      used += _wb;
    }
    bus.data(out, static_cast<uint16_t>(used * 2));
  }
}

void Ssd2677Driver::streamGray4(EpdBus& bus) {
  if (!_gray4Fb || !_gray4Valid) return;
  const size_t stride = _w / 4U;

  bus.cmd(0x10);
  for (uint32_t row = 0; row < _h; row++) {
    bus.data(_gray4Fb + static_cast<size_t>(_h - 1U - row) * stride, static_cast<uint16_t>(stride));
  }
}

void Ssd2677Driver::begin(EpdBus& bus) {
  _refreshPowered = false;
  _pendingTurnOff = false;
  _gray4Valid = false;
  if (_prevFb) {
    memset(_prevFb, 0xFF, _bufferSize);
  }
  initController(bus);
}

void Ssd2677Driver::controllerIdle(EpdBus& bus) {
  if (!_refreshPowered) return;
  const uint8_t zero = 0x00;
  bus.cmd(0x02);
  bus.data(zero);
  bus.waitBusy("ssd2677_idle_pof");
  _refreshPowered = false;
}

void Ssd2677Driver::deepSleep(EpdBus& bus) {
  _pendingTurnOff = false;
  controllerIdle(bus);
  const uint8_t code = 0xA5;
  bus.cmd(0x07);
  bus.data(code);
}

