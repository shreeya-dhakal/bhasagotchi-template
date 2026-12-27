#ifndef BHASAGOTCHI_SCREEN_HEALTH_H
#define BHASAGOTCHI_SCREEN_HEALTH_H

#include "config.h"
#include "pet.h"
#include "ui.h"

// =====================================================================
//  screen_health.h — the three stats as labelled bars with percentages.
//  Read only. Any button returns to the Menu.
// =====================================================================

static const int16_t HEALTH_ROW_Y  = 62;
static const int16_t HEALTH_ROW_DY = 62;
static const int16_t HEALTH_BAR_H  = 20;

static Screen healthUpdate() {
  return uiTakeAnyPress() ? SCR_MENU : SCR_HEALTH;
}

static void healthDraw() {
  uiDrawBackground();
  uiPrintCentered(LIST_TITLE_Y, "Health", 2, COLOR_TEXT);

  const int16_t x = SAFE_INSET + 8;
  const int16_t w = SCREEN_W - 2 * (SAFE_INSET + 8);

  const int16_t panelH = HEALTH_ROW_DY * STAT_COUNT + 4;
  g_canvas->fillRoundRect(SAFE_INSET, HEALTH_ROW_Y - 14,
                          SCREEN_W - 2 * SAFE_INSET, panelH, 10, COLOR_PANEL);

  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    const PetStat st = (PetStat)i;
    const uint8_t v  = petGet(st);
    const int16_t y  = HEALTH_ROW_Y + (int16_t)i * HEALTH_ROW_DY;

    g_canvas->setTextSize(2);
    g_canvas->setTextColor(COLOR_TEXT);
    g_canvas->setCursor(x, y);
    g_canvas->print(petStatName(st));

    char pct[8];
    snprintf(pct, sizeof(pct), "%u%%", v);
    uiPrintRight(x + w, y, pct, 2, uiStatColor(v));

    uiDrawStatBar(x, y + 22, w, HEALTH_BAR_H, v);
  }

  if (petIsSick()) {
    char line[40];
    snprintf(line, sizeof(line), "%s is unwell - raise every bar", settingsPetName());
    uiPrintCenteredFit(uiHintTop() - 14, line, 1, COLOR_ACCENT);
  }

  uiDrawHints("back", "back", "back");
}

#endif  // BHASAGOTCHI_SCREEN_HEALTH_H
