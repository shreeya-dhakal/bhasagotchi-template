#ifndef BHASAGOTCHI_SCREEN_MENU_H
#define BHASAGOTCHI_SCREEN_MENU_H

#include "config.h"
#include "pet.h"
#include "ui.h"

// =====================================================================
//  screen_menu.h
//  A -> select   B -> down   C -> up   (wraps both ways)
//  There is no dedicated back button, so "<- Back" is the first row.
// =====================================================================

static const char *kMenuItems[] = {
  "<- Back",
  "Health",
  "Feed",
  "Play",
  "Care",
  "Learn",
  "Progress",
  "Settings",
};
static const uint8_t MENU_COUNT = sizeof(kMenuItems) / sizeof(kMenuItems[0]);

// Row order matches kMenuItems. Row 0 is handled separately.
static const Screen kMenuTargets[MENU_COUNT] = {
  SCR_HOME, SCR_HEALTH, SCR_FEED, SCR_PLAY, SCR_CARE, SCR_LEARN,
  SCR_PROGRESS, SCR_SETTINGS,
};

static ListView g_menu;

static void menuEnter() {
  uiListReset(g_menu, MENU_COUNT, 1);
}

static const char *menuItemAt(uint8_t i) { return kMenuItems[i]; }

// Which rows need attention. Drawn as a dot at the right edge rather
// than punctuation in the label: "Feed  !" read as part of the name.
static bool menuNeedsAttention(uint8_t i) {
  switch (i) {
    case 1: return petIsSick();                                  // Health
    case 2: return petGet(STAT_HUNGER)      <= STAT_BAR_LOW;     // Feed
    case 3: return petGet(STAT_ENERGY)      <= STAT_BAR_LOW;     // Play
    case 4: return petGet(STAT_CLEANLINESS) <= STAT_BAR_LOW;     // Care
    default: return false;
  }
}

static Screen menuUpdate() {
  if (uiTakePress(BTN_B)) uiListMove(g_menu, +1);
  if (uiTakePress(BTN_C)) uiListMove(g_menu, -1);

  if (uiTakePress(BTN_A)) {
    // Every row has a screen behind it. The two tables are parallel and
    // kMenuTargets is sized from kMenuItems, so a new row needs its
    // target in the same position - see the note above them.
    return kMenuTargets[g_menu.sel];
  }

  return SCR_MENU;
}

static void menuDraw() {
  uiDrawBackground();
  uiDrawList("Menu", g_menu, menuItemAt, nullptr, menuNeedsAttention);
  uiDrawHints("select", "down", "up");
}

#endif  // BHASAGOTCHI_SCREEN_MENU_H
