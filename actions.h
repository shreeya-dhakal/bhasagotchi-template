#ifndef BHASAGOTCHI_ACTIONS_H
#define BHASAGOTCHI_ACTIONS_H

#include <Arduino.h>
#include "pet.h"
#include "animations.h"
#include "buzzer.h"

// =====================================================================
//  actions.h — Feed / Play / Care item tables (TEMPLATE PLACEHOLDER)
//
//  TODO: Replace these placeholder entries with items from your language.
//  Optional last field: TASTE_LOVE or TASTE_DISLIKE (defaults to TASTE_OK).
// =====================================================================

enum Taste : uint8_t {
  TASTE_OK = 0,
  TASTE_LOVE,
  TASTE_DISLIKE,
  TASTE_COUNT,
};

struct ActionItem {
  const char *name;
  const char *gloss;
  uint8_t     gain;
  PetAnim     anim;
  Taste       taste;
};

// --- Feed: raises STAT_HUNGER ----------------------------------------
static const ActionItem FOOD_ITEMS[] = {
  {"food 1", "meaning 1", 15, ANIM_FEED_ACTION},
  {"food 2", "meaning 2", 18, ANIM_FEED_ACTION, TASTE_LOVE},
  {"food 3", "meaning 3", 12, ANIM_FEED_ACTION, TASTE_DISLIKE},
};
static const uint8_t FOOD_COUNT = sizeof(FOOD_ITEMS) / sizeof(FOOD_ITEMS[0]);

// --- Play: raises STAT_ENERGY ----------------------------------------
static const ActionItem GAME_ITEMS[] = {
  {"game 1", "meaning 1", 15, ANIM_PLAY_ACTION},
  {"game 2", "meaning 2", 20, ANIM_PLAY_ACTION, TASTE_LOVE},
  {"game 3", "meaning 3", 12, ANIM_PLAY_ACTION, TASTE_DISLIKE},
};
static const uint8_t GAME_COUNT = sizeof(GAME_ITEMS) / sizeof(GAME_ITEMS[0]);

// --- Care: raises STAT_CLEANLINESS -----------------------------------
static const ActionItem CARE_ITEMS[] = {
  {"care 1", "meaning 1", 15, ANIM_CARE_ACTION},
  {"care 2", "meaning 2", 20, ANIM_CARE_ACTION, TASTE_LOVE},
  {"care 3", "meaning 3", 12, ANIM_CARE_ACTION, TASTE_DISLIKE},
};
static const uint8_t CARE_COUNT = sizeof(CARE_ITEMS) / sizeof(CARE_ITEMS[0]);

#endif  // BHASAGOTCHI_ACTIONS_H
