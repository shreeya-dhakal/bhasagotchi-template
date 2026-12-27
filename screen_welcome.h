#ifndef BHASAGOTCHI_SCREEN_WELCOME_H
#define BHASAGOTCHI_SCREEN_WELCOME_H

#include "config.h"
#include "settings.h"
#include "ui.h"

// =====================================================================
//  screen_welcome.h — boot splash
//  Shown once at power-on and never returned to. Auto-advances to Home
//  after WELCOME_MS; any button skips it, because nobody should have to
//  sit through a splash they have seen a hundred times.
// =====================================================================

static uint32_t g_welcomeStart = 0;

static void welcomeEnter() {
  g_welcomeStart = millis();
}

static Screen welcomeNext() { return SCR_HOME; }

static Screen welcomeUpdate() {
  if (uiTakeAnyPress()) return welcomeNext();
  if (millis() - g_welcomeStart >= WELCOME_MS) return welcomeNext();
  return SCR_WELCOME;
}

static void welcomeDraw() {
  uiDrawBackground();

  // Everything on this screen is set in the brand typefaces as bitmaps.
  // Mixing Grandstander with the built-in 6x8 pixel font looked like two
  // different products stacked on top of each other.
  //
  // The cost: OWNER_NAME is baked into label_greeting, so changing the
  // name means re-running
  //   python3 tools/gen_label.py greeting "Namaste, <name>!" 210 600 0 22
  //
  // Which is why the PET's name, which the owner now chooses at runtime
  // is not on this screen. Nothing on device can shape
  // Grandstander, so a chosen name could only be drawn in the built-in
  // 6x8 font, and one line of pixel font here would undo the whole
  // reason this screen is bitmaps. The greeting addresses the owner, so
  // it stays true whatever the pet is called.
  //
  // The greeting and K cha? are generated at the same point size, so they
  // match each other and both sit below the wordmark.

  // The credit is anchored to the foot; the rest is centred in the space
  // left above it, measured rather than positioned by hand so changing a
  // label's size cannot throw the balance out.
  const int16_t creditY = SCREEN_H - SAFE_INSET - 44;
  const int16_t gapTitle = 22;   // under the wordmark
  const int16_t gapLine  = 12;   // between the two lines

  const int16_t stack = DEVA_TITLE.h + gapTitle
                      + LABEL_GREETING.h + gapLine
                      + LABEL_KCHA.h;

  int16_t y = (creditY - stack) / 2;

  y += uiDrawDevaWordOutlined(y, DEVA_TITLE, COLOR_BRAND, COLOR_OUTLINE) + gapTitle;
  y += uiDrawDevaWordCentered(y, LABEL_GREETING, COLOR_TEXT) + gapLine;
  y += uiDrawDevaWordCentered(y, LABEL_KCHA, COLOR_ACCENT) + gapLine;

  uiDrawDevaWordCentered(creditY, LABEL_CREDIT, COLOR_TEXT_DIM);
}

#endif  // BHASAGOTCHI_SCREEN_WELCOME_H
