// Host shim for Arduino_GFX. Implements only the calls the project makes,
// drawing into a plain RGB565 buffer, so the real screen code renders
// unmodified and the simulator cannot drift from the firmware.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "Arduino.h"

#define GFX_NOT_DEFINED -1

// The library's own 6x8 font, so text metrics and glyph shapes match.
#include "glcdfont_sim.h"

class Arduino_DataBus {};
class Arduino_ESP32SPI : public Arduino_DataBus {
 public:
  Arduino_ESP32SPI(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) {}
};

class Arduino_GFX {
 public:
  int16_t w = 0, h = 0;
  std::vector<uint16_t> fb;

  int16_t cx = 0, cy = 0;
  uint8_t tsize = 1;
  uint16_t tcolor = 0xFFFF;

  Arduino_GFX(int16_t ww = 0, int16_t hh = 0) : w(ww), h(hh), fb(ww * hh, 0) {}
  virtual ~Arduino_GFX() {}

  inline void px(int16_t x, int16_t y, uint16_t c) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    fb[(size_t)y * w + x] = c;
  }
  void drawPixel(int16_t x, int16_t y, uint16_t c) { px(x, y, c); }
  void fillScreen(uint16_t c) { std::fill(fb.begin(), fb.end(), c); }

  void fillRect(int16_t x, int16_t y, int16_t ww, int16_t hh, uint16_t c) {
    for (int16_t j = 0; j < hh; j++)
      for (int16_t i = 0; i < ww; i++) px(x + i, y + j, c);
  }
  void drawRect(int16_t x, int16_t y, int16_t ww, int16_t hh, uint16_t c) {
    for (int16_t i = 0; i < ww; i++) { px(x + i, y, c); px(x + i, y + hh - 1, c); }
    for (int16_t j = 0; j < hh; j++) { px(x, y + j, c); px(x + ww - 1, y + j, c); }
  }
  void fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t c) {
    for (int16_t j = -r; j <= r; j++)
      for (int16_t i = -r; i <= r; i++)
        if (i * i + j * j <= r * r) px(x0 + i, y0 + j, c);
  }
  void drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t c) {
    for (int a = 0; a < 360; a++) {
      double rad = a * 3.14159265 / 180.0;
      px(x0 + (int16_t)lround(r * cos(rad)), y0 + (int16_t)lround(r * sin(rad)), c);
    }
  }
  void fillRoundRect(int16_t x, int16_t y, int16_t ww, int16_t hh, int16_t r, uint16_t c) {
    if (r * 2 > ww) r = ww / 2;
    if (r * 2 > hh) r = hh / 2;
    fillRect(x + r, y, ww - 2 * r, hh, c);
    fillRect(x, y + r, r, hh - 2 * r, c);
    fillRect(x + ww - r, y + r, r, hh - 2 * r, c);
    fillCircle(x + r, y + r, r, c);
    fillCircle(x + ww - r - 1, y + r, r, c);
    fillCircle(x + r, y + hh - r - 1, r, c);
    fillCircle(x + ww - r - 1, y + hh - r - 1, r, c);
  }
  void drawRoundRect(int16_t x, int16_t y, int16_t ww, int16_t hh, int16_t r, uint16_t c) {
    if (r * 2 > ww) r = ww / 2;
    if (r * 2 > hh) r = hh / 2;
    for (int16_t i = r; i < ww - r; i++) { px(x + i, y, c); px(x + i, y + hh - 1, c); }
    for (int16_t j = r; j < hh - r; j++) { px(x, y + j, c); px(x + ww - 1, y + j, c); }
    for (int a = 0; a <= 90; a++) {
      double rad = a * 3.14159265 / 180.0;
      int16_t dx = (int16_t)(r - r * cos(rad)), dy = (int16_t)(r - r * sin(rad));
      px(x + dx, y + dy, c);
      px(x + ww - 1 - dx, y + dy, c);
      px(x + dx, y + hh - 1 - dy, c);
      px(x + ww - 1 - dx, y + hh - 1 - dy, c);
    }
  }
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                    int16_t x2, int16_t y2, uint16_t c) {
    int16_t minx = std::min({x0, x1, x2}), maxx = std::max({x0, x1, x2});
    int16_t miny = std::min({y0, y1, y2}), maxy = std::max({y0, y1, y2});
    auto side = [](int16_t ax, int16_t ay, int16_t bx, int16_t by, int16_t pxx, int16_t pyy) {
      return (bx - ax) * (pyy - ay) - (by - ay) * (pxx - ax);
    };
    for (int16_t y = miny; y <= maxy; y++)
      for (int16_t x = minx; x <= maxx; x++) {
        int d1 = side(x0, y0, x1, y1, x, y), d2 = side(x1, y1, x2, y2, x, y),
            d3 = side(x2, y2, x0, y0, x, y);
        bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
        bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
        if (!(neg && pos)) px(x, y, c);
      }
  }

  // 1-bit source, unset bits left untouched.
  void drawBitmap(int16_t x, int16_t y, const unsigned char bitmap[],
                  int16_t ww, int16_t hh, uint16_t c) {
    const int16_t stride = (ww + 7) / 8;
    for (int16_t j = 0; j < hh; j++)
      for (int16_t i = 0; i < ww; i++)
        if (bitmap[j * stride + i / 8] & (0x80 >> (i & 7))) px(x + i, y + j, c);
  }

  void draw16bitRGBBitmapWithTranColor(int16_t x, int16_t y, uint16_t *bitmap,
                                       uint16_t tran, int16_t ww, int16_t hh) {
    for (int16_t j = 0; j < hh; j++)
      for (int16_t i = 0; i < ww; i++) {
        uint16_t c = bitmap[j * ww + i];
        if (c != tran) px(x + i, y + j, c);
      }
  }

  void setCursor(int16_t x, int16_t y) { cx = x; cy = y; }
  void setTextSize(uint8_t s) { tsize = s ? s : 1; }
  void setTextColor(uint16_t c) { tcolor = c; }
  // No-ops: the shim only has the built-in 6x8 table, which is the one
  // the reel's "raw bytes" asset wants anyway. Anything that selects a
  // real font cannot be previewed here and says so at the call site.
  void setFont(const void * = nullptr) {}
  void setUTF8Print(bool) {}

  void drawChar(char ch, int16_t x, int16_t y) {
    const unsigned char *g = sim_font + (uint8_t)ch * 5;
    for (int8_t col = 0; col < 5; col++)
      for (int8_t row = 0; row < 8; row++)
        if (g[col] & (1 << row))
          fillRect(x + col * tsize, y + row * tsize, tsize, tsize, tcolor);
  }
  void print(const char *s) {
    for (; *s; ++s) { drawChar(*s, cx, cy); cx += 6 * tsize; }
  }
  void print(char ch) { char b[2] = {ch, 0}; print(b); }
  void print(int v) { char b[16]; snprintf(b, sizeof(b), "%d", v); print(b); }
  void print(unsigned v) { char b[16]; snprintf(b, sizeof(b), "%u", v); print(b); }
  void print(unsigned char v) { print((unsigned)v); }
};

class Arduino_ST7789 : public Arduino_GFX {
 public:
  Arduino_ST7789(Arduino_DataBus *, int8_t = -1, uint8_t = 0, bool = false,
                 int16_t ww = 240, int16_t hh = 280, uint8_t = 0, uint8_t = 0,
                 uint8_t = 0, uint8_t = 0)
      : Arduino_GFX(ww, hh) {}
};

class Arduino_Canvas : public Arduino_GFX {
 public:
  Arduino_Canvas(int16_t ww, int16_t hh, Arduino_GFX * = nullptr,
                 int16_t = 0, int16_t = 0, uint8_t = 0)
      : Arduino_GFX(ww, hh) {}
  bool begin(int32_t = 0) { return true; }
  uint16_t *getFramebuffer() { return fb.data(); }
  void flush() {}
};
