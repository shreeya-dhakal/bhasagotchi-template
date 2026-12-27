#ifndef BHASAGOTCHI_SCREEN_PLAY_H
#define BHASAGOTCHI_SCREEN_PLAY_H

#include "screen_action.h"

// =====================================================================
//  screen_play.h — Play. Behaviour is in screen_action.h; this is the
//  data that makes it Play.
// =====================================================================

static uint32_t g_playUsed[GAME_COUNT] = {0};

static const ActionSpec kPlaySpec = {
  "Play",
  GAME_ITEMS,
  GAME_COUNT,
  STAT_ENERGY,
  ANIM_NEED_ENERGY,
  ANIM_PLAY_DONE,
  "is bored",
  "is lively!",
  true,    // trots about after a game
  MELODY(MELODY_PLAY),
  g_playUsed,
};

static ActionState g_play;

static void   playEnter()  { actionEnter(g_play, kPlaySpec); }
static Screen playUpdate() { return actionUpdate(g_play, kPlaySpec, SCR_PLAY); }
static void   playDraw()   { actionDraw(g_play, kPlaySpec); }

#endif  // BHASAGOTCHI_SCREEN_PLAY_H
