// Renders the shaped test words to a PNG, so the output can be looked
// at and not just diffed. Uses the simulator shim for drawing.
//
//   c++ -std=c++17 -O1 -w -DPROGMEM= -I ../sim/shim shape_preview.cpp -o pv
#include <cstdio>
#include <Arduino_GFX_Library.h>
#include "../../deva_shape.h"

static const int W = 520, H = 720;
static const uint16_t BG = 0xFFBD, INK = 0x1908, HI = 0xFC4C;

static Arduino_GFX *g;

// y is the top of the line; the glyphs are placed from its baseline.
static int drawText(int x, int y, const char *s, uint16_t color) {
  const int base = y + GLYPH_ASCENT;
  ShapedGlyph out[64];
  const uint8_t n = devaShape(s, out, 64);
  for (uint8_t i = 0; i < n; i++) {
    const Glyph *gl = devaGlyph(out[i].gid);
    if (!gl) continue;
    if (gl->w > 0 && gl->h > 0)
      g->drawBitmap(x + gl->xoff + out[i].dx, base + gl->yoff + out[i].dy,
                    GLYPH_BITS + gl->off, gl->w, gl->h, color);
    x += out[i].ax;
  }
  return x;
}

int main() {
  Arduino_GFX canvas(W, H);
  g = &canvas;
  canvas.fillScreen(BG);

  const char *words[] = {
    "भाषा", "तिमीले", "नेपाली", "कम्प्युटर", "प्रयोग", "क्षमता", "सप्तरी",
    "कि", "की", "ति", "ती", "नि", "मे", "से",
    "क्", "क्त", "क्त्र", "क्न", "क्म",
    "क्ष", "त्र", "ज्ञ", "श्र",
    "सप्त", "शब्द", "प्रश्न", "स्वास्थ्य",
    "नमस्ते", "धन्यवाद", "खुसी", "दुखी", "र्क", "कं", "कृ",
  };
  int y = 16;
  for (const char *w : words) {
    drawText(16, y, w, (y / 34) % 2 ? INK : HI);
    y += 34;
    if (y > H - 40) break;
  }

  FILE *f = fopen("/tmp/claude-501/shaped.ppm", "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (uint16_t p : canvas.fb) {
    unsigned char rgb[3] = {(unsigned char)(((p >> 11) & 0x1F) * 255 / 31),
                            (unsigned char)(((p >> 5) & 0x3F) * 255 / 63),
                            (unsigned char)((p & 0x1F) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("ok\n");
  return 0;
}
