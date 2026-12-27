#ifndef BHASAGOTCHI_SCREEN_ABOUT_H
#define BHASAGOTCHI_SCREEN_ABOUT_H

#include "config.h"
#include "settings.h"
#include "ui.h"

// =====================================================================
//  screen_about.h — name, version, credits
//  Reached with C from Home. Text only, no pet, no animation.
//  Any button returns Home.
// =====================================================================

// Three pages: who this is, what it is for, and which button does
// A leaves. A dot indicator shows where you are.
static const uint8_t ABOUT_PAGES = 3;
static uint8_t g_aboutPage = 0;

static void aboutEnter() { g_aboutPage = 0; }

static Screen aboutUpdate() {
  if (uiTakePress(BTN_A)) return SCR_HOME;
  if (uiTakePress(BTN_B)) g_aboutPage = (uint8_t)((g_aboutPage + 1) % ABOUT_PAGES);
  if (uiTakePress(BTN_C)) {
    g_aboutPage = (uint8_t)((g_aboutPage + ABOUT_PAGES - 1) % ABOUT_PAGES);
  }
  return SCR_ABOUT;
}

static void aboutDots() {
  const int16_t r = 3;
  const int16_t gap = 12;
  const int16_t total = (ABOUT_PAGES - 1) * gap;
  const int16_t y = uiHintTop() - 12;
  int16_t x = (SCREEN_W - total) / 2;

  for (uint8_t i = 0; i < ABOUT_PAGES; i++, x += gap) {
    if (i == g_aboutPage) g_canvas->fillCircle(x, y, r, COLOR_BRAND);
    else                  g_canvas->drawCircle(x, y, r, COLOR_TEXT_DIM);
  }
}

// Page 1: what this is and whose it is.
static void aboutPageIdentity() {
  const int16_t rowH   = 16;   // text size 2
  const int16_t rowGap = 12;
  const int16_t pad    = 16;
  const int16_t tagGap = 16;

  const int16_t cardH = pad + 4 * rowH + 3 * rowGap + tagGap + 8 + pad;
  const int16_t stack = DEVA_TITLE.h + 14 + cardH;
  const int16_t top   = (uiHintTop() - 18 - stack) / 2;

  int16_t y = top;
  y += uiDrawDevaWordOutlined(y, DEVA_TITLE, COLOR_BRAND, COLOR_OUTLINE) + 14;

  g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_GRID);

  char line[48];
  int16_t ry = y + pad;

  snprintf(line, sizeof(line), "Pet:     %s", settingsPetName());
  uiPrintCenteredFit(ry, line, 2, COLOR_TEXT);
  ry += rowH + rowGap;

  snprintf(line, sizeof(line), "Owner:   %s", OWNER_NAME);
  uiPrintCenteredFit(ry, line, 2, COLOR_TEXT);
  ry += rowH + rowGap;

  snprintf(line, sizeof(line), "Version: %s", PROJECT_VERSION);
  uiPrintCenteredFit(ry, line, 2, COLOR_TEXT_DIM);
  ry += rowH + rowGap;

  if (batteryCharging()) snprintf(line, sizeof(line), "Power:   charging");
  else snprintf(line, sizeof(line), "Power:   %u%%", batteryPercent());
  uiPrintCenteredFit(ry, line, 2,
                     batteryIsLow() ? COLOR_ACCENT : COLOR_TEXT_DIM);
  ry += rowH + tagGap;

  uiPrintCenteredFit(ry, "A Nepali-language tamagotchi", 1, COLOR_TEXT_DIM);
}

// Page 2: what the thing is for, then how to drive it. The purpose
// comes first - a list of buttons tells you what they do, not why.
// Row 1 names the pet, which the owner chooses at first boot, so it is
// built at draw time. nullptr marks the slot; "" is a real blank line.
// Text size 2, so about 16 characters fit across the card. The null
// entry is the pet's name, which is chosen at runtime; "" is a
// paragraph break rather than a line.
static const char *kIntro[] = {
  "Feed, Care, Play",
  nullptr,                        // "keep <name> well"
  "while you learn.",
  "",
  "Learn gives you",
  "5 new words.",
};static const uint8_t INTRO_ROWS = sizeof(kIntro) / sizeof(kIntro[0]);

struct HelpRow {
  const char *key;
  const char *what;
};

// On a page of their own now, and set at size 2. The descriptions are
// clipped to what fits beside the key at that size: 14 characters,
// measured, not guessed.
static const HelpRow kHelp[] = {
  {"A", "select / menu"},
  {"B", "down / a word"},
  {"C", "up / this page"},
};
static const uint8_t HELP_ROWS = sizeof(kHelp) / sizeof(kHelp[0]);

static void aboutPageHelp() {
  const int16_t introH = 18;   // text size 2
  const int16_t introH2 = introH / 2;   // a paragraph break, not a line
  const int16_t pad    = 14;

  // Resolve the rows once: one of them carries the pet's name, and the
  // heights have to be measured on what will actually be drawn.
  char named[40];
  snprintf(named, sizeof(named), "keep %s well", settingsPetName());

  const char *rows[INTRO_ROWS];
  int16_t introTotal = 0;
  for (uint8_t i = 0; i < INTRO_ROWS; i++) {
    rows[i] = kIntro[i] ? kIntro[i] : named;
    introTotal += rows[i][0] ? introH : introH2;
  }

  const int16_t cardH = pad * 2 + introTotal;
  const int16_t stack = 16 + 10 + cardH;
  const int16_t top   = (uiHintTop() - 18 - stack) / 2;

  uiPrintCentered(top, "How to play", 2, COLOR_TEXT);

  const int16_t y = top + 16 + 10;
  g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_GRID);

  int16_t ry = y + pad;
  for (uint8_t i = 0; i < INTRO_ROWS; i++) {
    if (rows[i][0]) uiPrintCenteredFit(ry, rows[i], 2, COLOR_TEXT);
    ry += rows[i][0] ? introH : introH2;
  }
}

// Page 3: which button does what. Its own page because at a readable
// size the legend will not share one - three rows at size 2 need the
// width that the purpose text was using.
static void aboutPageKeys() {
  const int16_t rowH = 18;   // text size 2
  const int16_t pad  = 16;
  const int16_t keyX = SAFE_INSET + 12;
  const int16_t txtX = keyX + 26;   // two characters plus a gap

  const int16_t cardH = pad * 2 + HELP_ROWS * rowH + 10 + 1 + 10 + 16;
  const int16_t stack = 16 + 10 + cardH;
  const int16_t top   = (uiHintTop() - 18 - stack) / 2;

  uiPrintCentered(top, "Buttons", 2, COLOR_TEXT);

  const int16_t y = top + 16 + 10;
  g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10, COLOR_GRID);

  int16_t ry = y + pad;
  for (uint8_t i = 0; i < HELP_ROWS; i++, ry += rowH) {
    g_canvas->setTextSize(2);
    g_canvas->setTextColor(COLOR_BRAND);
    g_canvas->setCursor(keyX, ry);
    g_canvas->print(kHelp[i].key);

    g_canvas->setTextColor(COLOR_TEXT_DIM);
    g_canvas->setCursor(txtX, ry);
    g_canvas->print(kHelp[i].what);
  }

  // The slide switch is not a button, so it sits under a rule rather
  // than in the list - and it needs the full width at this size.
  ry += 10;
  g_canvas->fillRect(keyX, ry, SCREEN_W - 2 * keyX, 1, COLOR_GRID);
  ry += 10;
  uiPrintCenteredFit(ry, "slide: turn off", 2, COLOR_TEXT_DIM);
}

static void aboutDraw() {
  uiDrawBackground();

  if (g_aboutPage == 0)      aboutPageIdentity();
  else if (g_aboutPage == 1) aboutPageHelp();
  else                       aboutPageKeys();

  aboutDots();

  // Down and up, not next and prev: it is the vocabulary every list on
  // the device already uses, and inventing another for one screen
  // would cost more than it explains.
  uiDrawHints("back", "down", "up");
}

#endif  // BHASAGOTCHI_SCREEN_ABOUT_H
