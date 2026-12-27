#ifndef BHASAGOTCHI_ANIMATIONS_H
#define BHASAGOTCHI_ANIMATIONS_H

#include <Arduino_GFX_Library.h>
#include "config.h"
#include "sprites/churpi_main.h"
#include "sprites/churpi_idle_happy.h"
#include "sprites/churpi_need_hunger.h"
#include "sprites/churpi_need_energy.h"
#include "sprites/churpi_need_clean.h"
#include "sprites/churpi_need_many.h"
#include "sprites/churpi_food.h"
#include "sprites/churpi_clean.h"
#include "sprites/churpi_play.h"

// =====================================================================
//  animations.h — the animation table
//
//  Every animation is a list of frame pointers plus a frame interval.
//  As new art arrives, add the sprite include and swap that animation's
//  frame list. Nothing else changes.
//
//  Frames are RGB565 at SPRITE_SRC_W x SPRITE_SRC_H, carrying the
//  artwork's own colours, and are scaled SPRITE_SCALE x when drawn.
//  Pixels equal to SPRITE_TRANSPARENT are holes.
//
//  Two single points of control, both in this file:
//    animFrameAt()  — the only frame lookup. Anything missing, empty or
//                     out of range falls back to frame 0 of the test
//                     sprite rather than dereferencing a null pointer.
//    animBlit()     — the only place a frame becomes pixels.

enum PetAnim : uint8_t {
  ANIM_HAPPY = 0,     // Home, all stats above STAT_HAPPY_ABOVE

  ANIM_NEED_HUNGER,   // Home + Feed idle when hunger is the problem
  ANIM_NEED_ENERGY,   // Home + Play idle
  ANIM_NEED_CLEAN,    // Home + Care idle
  ANIM_NEED_MANY,     // Home only: two or more stats are low

  ANIM_FEED_ACTION,   // plays once when a food item is selected
  ANIM_FEED_DONE,     // stat is above the threshold afterwards
  ANIM_PLAY_ACTION,
  ANIM_PLAY_DONE,
  ANIM_CARE_ACTION,
  ANIM_CARE_DONE,

  ANIM_COUNT,
};

// --- Frame lists -----------------------------------------------------
// Each animation names its own frame array and count. To add art:
//   python3 tools/gen_sprites.py churpi_play churpi/play/*.png
// then include it above and point the row at churpi_play_frames.
//
// churpi_main (the single standing frame) stays as the fallback that
// animFrameAt() returns for anything missing or out of range.
//
// sprites/churpi_happy.h is generated and kept, but no longer included:
// the content state walks instead of looping in place, so nothing played
// its four frames. The linker was already dropping them, so this costs
// no flash either way - it is here so the next reader does not go
// looking for where the happy loop is used. Re-including the header and
// pointing ANIM_HAPPY at churpi_happy_frames brings it back.
// The Home idle walks; the done states stand still, because the pet is
// reacting to something rather than wandering.
#define FRAMES_WALK   churpi_idle_happy_frames, churpi_idle_happy_count
#define FRAMES_HUNGRY churpi_need_hunger_frames, churpi_need_hunger_count
#define FRAMES_TIRED  churpi_need_energy_frames, churpi_need_energy_count
#define FRAMES_DIRTY  churpi_need_clean_frames,  churpi_need_clean_count
#define FRAMES_MANY   churpi_need_many_frames,   churpi_need_many_count
#define FRAMES_FOOD   churpi_food_frames,     churpi_food_count
#define FRAMES_CLEAN  churpi_clean_frames,    churpi_clean_count
#define FRAMES_PLAY   churpi_play_frames,     churpi_play_count

// Some states are a slice of a set rather than the whole thing, so they
// are spelled out here by frame.
//
// The food set is a sequence: full bowl, half eaten, sparkle, then empty
// bowl with the eyes open. That last frame is what "full" looks like, so
// the done state holds it rather than borrowing the happy loop.
static const uint16_t *const kFramesFeedDone[] = {
  churpi_food_03,
};

// The clean set fades its sparkles 3 -> 2 -> 1, so looping the sparkle
// frames alone reads as "clean and still gleaming". Frame 0 has no
// sparkles and belongs only at the start of the action.
static const uint16_t *const kFramesCareDone[] = {
  churpi_clean_01, churpi_clean_02, churpi_clean_03,
};

struct Animation {
  const uint16_t *const *frames;
  uint8_t     frameCount;
  uint16_t    frameMs;    // per frame
  bool        loop;       // false = hold the last frame and report done
  const char *name;       // serial only
};

static const Animation kAnims[ANIM_COUNT] = {
  {FRAMES_WALK,  180, true,  "happy"},

  // One set per need, built by tools/make_need_frames.py: the same
  // fed-up pose with a different icon above the head - bowl, battery,
  // sparkle - so the pet says WHICH thing is wrong.
  {FRAMES_HUNGRY, 260, true, "need_hunger"},
  {FRAMES_TIRED,  260, true, "need_energy"},
  {FRAMES_DIRTY,  260, true, "need_clean"},
  {FRAMES_MANY,   200, true, "need_many"},

  // Plays the whole eating sequence once, ending on the empty bowl.
  {FRAMES_FOOD,  ACTION_FRAME_MS, false, "feed_action"},
  {kFramesFeedDone, 1, 400, true, "feed_done"},

  // The cat is the standing pose with the walk cycle's footwork; the
  // ball is drawn by tools/make_play_frames.py. A new cat pose could not
  // be synthesised, but a circle can.
  {FRAMES_PLAY,  ACTION_FRAME_MS, false, "play_action"},
  {FRAMES_WALK,  180, true,  "play_done"},   // walks, tail wagging

  {FRAMES_CLEAN, ACTION_FRAME_MS, false, "care_action"},
  {kFramesCareDone, 3, 220, true, "care_done"},
};

// --- The only frame lookup ------------------------------------------
static const uint16_t *animFrameAt(PetAnim a, uint8_t index) {
  if (a >= ANIM_COUNT) return churpi_main_frames[0];

  const Animation &an = kAnims[a];
  if (!an.frames || an.frameCount == 0 || index >= an.frameCount) {
    return churpi_main_frames[0];
  }

  const uint16_t *f = an.frames[index];
  return f ? f : churpi_main_frames[0];
}

static inline const Animation &animInfo(PetAnim a) {
  return kAnims[(a < ANIM_COUNT) ? a : ANIM_HAPPY];
}

// Scale each channel to PET_DIM_PERCENT, keeping RGB565 packing. Used to
// show a neglected pet without needing a second set of artwork.
static inline uint16_t animDim(uint16_t c) {
  const uint16_t r = (uint16_t)((((c >> 11) & 0x1F) * PET_DIM_PERCENT) / 100);
  const uint16_t g = (uint16_t)((((c >> 5)  & 0x3F) * PET_DIM_PERCENT) / 100);
  const uint16_t b = (uint16_t)(((c         & 0x1F) * PET_DIM_PERCENT) / 100);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// --- The only blit ---------------------------------------------------
// Expands one source row into a full-width buffer, then draws it
// SPRITE_SCALE times. Nearest-neighbour by construction, and the whole
// frame costs SPRITE_SRC_H row expansions rather than per-pixel calls.
static void animBlit(Arduino_GFX *gfx, int16_t x, int16_t y,
                     const uint16_t *frame, bool dim, bool mirror = false) {
  static uint16_t row[SPRITE_W];
  if (!frame) return;

  for (int16_t sy = 0; sy < SPRITE_SRC_H; sy++) {
    const uint16_t *src = frame + (int32_t)sy * SPRITE_SRC_W;

    for (int16_t sx = 0; sx < SPRITE_SRC_W; sx++) {
      // Mirroring is just reading the row backwards - the artwork faces
      // right, so this is what makes it face left when walking left.
      uint16_t c = src[mirror ? (SPRITE_SRC_W - 1 - sx) : sx];
      if (dim && c != SPRITE_TRANSPARENT) c = animDim(c);
      const int16_t base = sx * SPRITE_SCALE;
      for (int16_t k = 0; k < SPRITE_SCALE; k++) row[base + k] = c;
    }

    for (int16_t k = 0; k < SPRITE_SCALE; k++) {
      gfx->draw16bitRGBBitmapWithTranColor(
          x, y + sy * SPRITE_SCALE + k, row, SPRITE_TRANSPARENT, SPRITE_W, 1);
    }
  }
}

#endif  // BHASAGOTCHI_ANIMATIONS_H
