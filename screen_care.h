#ifndef BHASAGOTCHI_SCREEN_CARE_H
#define BHASAGOTCHI_SCREEN_CARE_H

#include "screen_action.h"

// =====================================================================
//  screen_care.h — Care. Behaviour is in screen_action.h; this is the
//  data that makes it Care.
// =====================================================================

static uint32_t g_careUsed[CARE_COUNT] = {0};

static const ActionSpec kCareSpec = {
  "Care",
  CARE_ITEMS,
  CARE_COUNT,
  STAT_CLEANLINESS,
  ANIM_NEED_CLEAN,
  ANIM_CARE_DONE,
  "needs a wash",
  "is clean!",
  false,   // stays put so the sparkles read
  MELODY(MELODY_CARE),
  g_careUsed,
};

static ActionState g_care;

static void   careEnter()  { actionEnter(g_care, kCareSpec); }
static Screen careUpdate() { return actionUpdate(g_care, kCareSpec, SCR_CARE); }
static void   careDraw()   { actionDraw(g_care, kCareSpec); }

#endif  // BHASAGOTCHI_SCREEN_CARE_H
