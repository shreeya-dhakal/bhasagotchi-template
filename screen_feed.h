#ifndef BHASAGOTCHI_SCREEN_FEED_H
#define BHASAGOTCHI_SCREEN_FEED_H

#include "screen_action.h"

// =====================================================================
//  screen_feed.h — Feed. All behaviour is in screen_action.h; this file
//  is the data that makes it Feed rather than Play or Care.
// =====================================================================

static uint32_t g_feedUsed[FOOD_COUNT] = {0};

static const ActionSpec kFeedSpec = {
  "Feed",
  FOOD_ITEMS,
  FOOD_COUNT,
  STAT_HUNGER,
  ANIM_NEED_HUNGER,
  ANIM_FEED_DONE,
  "is hungry",
  "is full!",
  false,   // stays put: the empty bowl is the point
  MELODY(MELODY_FEED),
  g_feedUsed,
};

static ActionState g_feed;

static void   feedEnter()  { actionEnter(g_feed, kFeedSpec); }
static Screen feedUpdate() { return actionUpdate(g_feed, kFeedSpec, SCR_FEED); }
static void   feedDraw()   { actionDraw(g_feed, kFeedSpec); }

#endif  // BHASAGOTCHI_SCREEN_FEED_H
