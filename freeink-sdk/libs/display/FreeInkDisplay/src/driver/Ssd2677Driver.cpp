// By Loi Tran (loitq07), from CrossNext for Sticky (MIT):
// https://github.com/loitq07/CrossNext-for-Sticky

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
  _needsInitialFull = true;
  _inGrayscaleMode = false;
  _absoluteInput = false;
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

void Ssd2677Driver::display(EpdBus& bus, const uint8_t* fb, const uint8_t* prev, RefreshMode mode, bool turnOff) {
  displayStart(bus, fb, prev, mode, turnOff);
  displayFinish(bus, fb);
}

bool Ssd2677Driver::displayStart(EpdBus& bus, const uint8_t* fb, const uint8_t* prev, RefreshMode mode, bool turnOff) {
  if ((_needsInitialFull || _inGrayscaleMode) && mode == RefreshMode::Fast) {
    mode = RefreshMode::Full;
  }
  _pendingTurnOff = turnOff;
  _lastRefreshMode = mode;
  if (mode != RefreshMode::Fast) {
    _needsInitialFull = false;
    _inGrayscaleMode = false;
  }

  latchWaveform(bus, mode, false);

  const uint8_t* effectivePrev = prev ? prev : _prevFb;
  if (mode == RefreshMode::Fast && effectivePrev) {
    streamPartialDiff(bus, effectivePrev, fb);
  } else {
    streamFullMono(bus, fb);
  }

  if (!_refreshPowered) {
    bus.cmd(0x04);
    bus.waitBusy("ssd2677_pon");
    _refreshPowered = true;
  }

  const uint8_t zero = 0x00;
  bus.cmd(0x12);
  bus.data(zero);

  return true;
}

void Ssd2677Driver::displayFinish(EpdBus& bus, const uint8_t* fb) {
  bus.waitBusy("ssd2677_drf_done");

  if (_lastRefreshMode != RefreshMode::Fast || _pendingTurnOff) {
    const uint8_t zero = 0x00;
    bus.cmd(0x02);
    bus.data(zero);
    bus.waitBusy("ssd2677_pof");
    _refreshPowered = false;
  }
  _pendingTurnOff = false;

  if (_prevFb && fb) {
    memcpy(_prevFb, fb, _bufferSize);
  }
}

void Ssd2677Driver::displayWindow(EpdBus& bus, const uint8_t* fb, const uint8_t* prev, uint16_t x, uint16_t y,
                                  uint16_t w, uint16_t h, bool turnOff) {
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  display(bus, fb, prev, RefreshMode::Fast, turnOff);
}

void Ssd2677Driver::seedPreviousFrame(EpdBus& bus, const uint8_t* buf) {
  (void)bus;
  if (_prevFb && buf) {
    memcpy(_prevFb, buf, _bufferSize);
  }
}

bool Ssd2677Driver::ensureGray4Buffer() {
  if (!_gray4Fb) {
#if defined(BOARD_HAS_PSRAM)
    _gray4Fb = static_cast<uint8_t*>(heap_caps_malloc(_gray4BufferSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
    _gray4Fb = static_cast<uint8_t*>(malloc(_gray4BufferSize));
#endif
    if (_gray4Fb) {
      memset(_gray4Fb, 0xFF, _gray4BufferSize);
    }
  }
  return _gray4Fb != nullptr;
}

GrayscaleCapabilities Ssd2677Driver::grayscaleCapabilities(GrayscaleMode mode) const {
  // SSD2677 only ships a full-screen 4-level OTP waveform (0xFA/0xF1); it has no
  // non-flashing overlay AA LUT. Advertise Absolute/Direct (Combined: the 4-gray
  // waveform drives all pixels directly with no separate B/W pre-refresh), and
  // report Overlay as unsupported so text AA stays crisp 1-bit without flashing.
  if (mode == GrayscaleMode::Absolute || mode == GrayscaleMode::Direct) {
    GrayscaleCapabilities caps;
    caps.encoding = GrayscaleEncoding::AbsolutePlanes;
    caps.base = GrayscaleBase::Combined;
    caps.asyncBase = false;
    caps.stagingWhileBusy = false;
    return caps;
  }
  return {};
}

void Ssd2677Driver::beginGrayscale(EpdBus& bus, const uint8_t* fb, GrayscaleMode mode, RefreshMode fallback,
                                   bool turnOff) {
  _absoluteInput = (mode == GrayscaleMode::Absolute || mode == GrayscaleMode::Direct);
  // Absolute/Direct planes supply all 4 tone levels; displayGray() drives the
  // full 4-gray waveform directly without a redundant B/W pre-flash.
  if (!_absoluteInput) {
    displayGrayscaleBase(bus, fb, fallback, turnOff);
  }
}

void Ssd2677Driver::copyGrayscaleLsb(EpdBus& bus, const uint8_t* lsb) {
  (void)bus;
  if (!lsb || !ensureGray4Buffer()) return;

  for (size_t i = 0; i < _bufferSize; i++) {
    const uint8_t byteLsb = lsb[i];
    const size_t outIdx = i * 2;
    if (_absoluteInput) {
      // AbsolutePlanes: level 0 (black)=00, 1 (dark: lsb=1,msb=0)->10,
      // 2 (light: lsb=0,msb=1)->01, 3 (white)=11. Place lsb in the high bit of
      // each MSB-first 2-bpp pixel pair (shifts 6, 4, 2, 0).
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t bit = static_cast<uint8_t>((byteLsb >> (7U - b)) & 1U);
        _gray4Fb[outIdx] = static_cast<uint8_t>((_gray4Fb[outIdx] & ~(2U << shift)) | (bit << (shift + 1U)));
      }
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t bit = static_cast<uint8_t>((byteLsb >> (3U - b)) & 1U);
        _gray4Fb[outIdx + 1] = static_cast<uint8_t>((_gray4Fb[outIdx + 1] & ~(2U << shift)) | (bit << (shift + 1U)));
      }
    } else {
      // Defensive Overlay fallback if a caller bypasses grayscaleCapabilities():
      // preserve white/black base from _prevFb while marking dark-gray pixels (0x02).
      const uint8_t baseByte = _prevFb ? _prevFb[i] : 0xFF;
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t lsbBit = static_cast<uint8_t>((byteLsb >> (7U - b)) & 1U);
        const uint8_t baseBit = static_cast<uint8_t>((baseByte >> (7U - b)) & 1U);
        const uint8_t px = lsbBit ? 0x02U : (baseBit ? 0x03U : 0x00U);
        _gray4Fb[outIdx] = static_cast<uint8_t>((_gray4Fb[outIdx] & ~(0x03U << shift)) | (px << shift));
      }
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t lsbBit = static_cast<uint8_t>((byteLsb >> (3U - b)) & 1U);
        const uint8_t baseBit = static_cast<uint8_t>((baseByte >> (3U - b)) & 1U);
        const uint8_t px = lsbBit ? 0x02U : (baseBit ? 0x03U : 0x00U);
        _gray4Fb[outIdx + 1] = static_cast<uint8_t>((_gray4Fb[outIdx + 1] & ~(0x03U << shift)) | (px << shift));
      }
    }
  }
}

void Ssd2677Driver::copyGrayscaleMsb(EpdBus& bus, const uint8_t* msb) {
  (void)bus;
  if (!msb || !ensureGray4Buffer()) return;

  for (size_t i = 0; i < _bufferSize; i++) {
    const uint8_t byteMsb = msb[i];
    const size_t outIdx = i * 2;
    if (_absoluteInput) {
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t bit = static_cast<uint8_t>((byteMsb >> (7U - b)) & 1U);
        _gray4Fb[outIdx] = static_cast<uint8_t>((_gray4Fb[outIdx] & ~(1U << shift)) | (bit << shift));
      }
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t bit = static_cast<uint8_t>((byteMsb >> (3U - b)) & 1U);
        _gray4Fb[outIdx + 1] = static_cast<uint8_t>((_gray4Fb[outIdx + 1] & ~(1U << shift)) | (bit << shift));
      }
    } else {
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t msbBit = static_cast<uint8_t>((byteMsb >> (7U - b)) & 1U);
        if (msbBit && ((_gray4Fb[outIdx] >> shift) & 0x03U) != 0x02U) {
          _gray4Fb[outIdx] = static_cast<uint8_t>((_gray4Fb[outIdx] & ~(0x03U << shift)) | (0x01U << shift));
        }
      }
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t shift = static_cast<uint8_t>((3U - b) * 2U);
        const uint8_t msbBit = static_cast<uint8_t>((byteMsb >> (3U - b)) & 1U);
        if (msbBit && ((_gray4Fb[outIdx + 1] >> shift) & 0x03U) != 0x02U) {
          _gray4Fb[outIdx + 1] = static_cast<uint8_t>((_gray4Fb[outIdx + 1] & ~(0x03U << shift)) | (0x01U << shift));
        }
      }
    }
  }
  _gray4Valid = true;
}

void Ssd2677Driver::displayGray(EpdBus& bus, const uint8_t* fb, bool turnOff, const unsigned char* lut,
                                bool factoryMode) {
  (void)lut;
  (void)factoryMode;
  if (!_gray4Fb || !_gray4Valid) {
    display(bus, fb, nullptr, RefreshMode::Full, turnOff);
    _absoluteInput = false;
    return;
  }

  latchWaveform(bus, RefreshMode::Full, true);
  streamGray4(bus);

  if (!_refreshPowered) {
    bus.cmd(0x04);
    bus.waitBusy("ssd2677_gray_pon");
    _refreshPowered = true;
  }

  const uint8_t zero = 0x00;
  bus.cmd(0x12);
  bus.data(zero);
  bus.waitBusy("ssd2677_gray_drf_done");

  // Always power off HV/VCOM after a full 4-gray refresh (matches seeed_epaper
  // ssd2677_power_refresh and displayFinish for Full), preventing idle fade.
  bus.cmd(0x02);
  bus.data(zero);
  bus.waitBusy("ssd2677_gray_pof");
  _refreshPowered = false;

  _needsInitialFull = false;
  _inGrayscaleMode = true;
  _gray4Valid = false;
  _absoluteInput = false;

  // Reconstruct a 1-bpp baseline from _gray4Fb instead of copying `fb` (which in
  // dual-plane flows still holds GRAYSCALE_MSB until restoreBwBuffer() runs).
  if (_prevFb) {
    for (size_t i = 0; i < _bufferSize; i++) {
      const uint8_t g0 = _gray4Fb[i * 2];
      const uint8_t g1 = _gray4Fb[i * 2 + 1];
      uint8_t mono = 0;
      for (uint8_t b = 0; b < 4; b++) {
        const uint8_t p0 = static_cast<uint8_t>((g0 >> ((3U - b) * 2U)) & 0x03U);
        const uint8_t p1 = static_cast<uint8_t>((g1 >> ((3U - b) * 2U)) & 0x03U);
        // 00=black, 10=dark -> 0 (black); 01=light, 11=white -> 1 (white)
        if (p0 == 0x01U || p0 == 0x03U) mono |= static_cast<uint8_t>(1U << (7U - b));
        if (p1 == 0x01U || p1 == 0x03U) mono |= static_cast<uint8_t>(1U << (3U - b));
      }
      _prevFb[i] = mono;
    }
  }
}

void Ssd2677Driver::cleanupGrayscaleBuffers(EpdBus& bus, const uint8_t* bw) {
  (void)bus;
  if (bw && _prevFb) {
    memcpy(_prevFb, bw, _bufferSize);
  }
  _inGrayscaleMode = false;
  _absoluteInput = false;
}

PanelDriver& ssd2677Driver() {
  static Ssd2677Driver instance;
  return instance;
}

}  // namespace freeink
