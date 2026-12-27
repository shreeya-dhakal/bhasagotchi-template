#ifndef BHASAGOTCHI_SCREEN_HOME_H
#define BHASAGOTCHI_SCREEN_HOME_H

#include "config.h"
#include "pet.h"
#include "words.h"
#include "progress.h"
#include "daily.h"
#include "speech.h"
#include "events.h"
#include "festival.h"
#include "animations.h"
#include "ui.h"

// =====================================================================
//  screen_home.h
//  Two phases. IDLE shows the pet in whatever state the stats imply.
//  WORD overlays something Churpi has to say — chosen from its own state
//  by speech.h, shown with its meaning, so the pet teaches while it
//  idles rather than only when you deliberately open Learn.
//
//  A -> Menu     B -> a word now     C -> About
//
//  Today's goal rides along the bottom, in the gap between the pet's box
//  and the hints: the one number a learner should see without asking.
//
//  Drawn by the animation player. Which animation runs is decided by the
//  stats alone, so real art needs no change here.
// =====================================================================

enum HomePhase : uint8_t { HOME_IDLE, HOME_WORD };

static HomePhase  g_homePhase  = HOME_IDLE;
static AnimPlayer g_homeAnim;
static Wander     g_homeWander;
static uint32_t  g_wordStart   = 0;
static uint8_t   g_wordIdx     = 0;

// Which animation the stats call for.
static PetAnim homeAnim() {
  // Unwell outranks everything: it is the state the player has to act on.
  if (petIsSick()) return ANIM_NEED_MANY;
  if (petIsContent()) return ANIM_HAPPY;

  // Several things wrong at once gets its own idle, rather than silently
  // picking one and letting the others go unmentioned.
  uint8_t low = 0;
  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    if (petGet((PetStat)i) <= STAT_BAR_LOW) low++;
  }
  if (low >= NEED_MANY_COUNT) return ANIM_NEED_MANY;

  switch (petLowest()) {
    case STAT_HUNGER:      return ANIM_NEED_HUNGER;
    case STAT_ENERGY:      return ANIM_NEED_ENERGY;
    case STAT_CLEANLINESS: return ANIM_NEED_CLEAN;
    default:               return ANIM_HAPPY;
  }
}

// Put a word up, if speech.h gave us one. The exposure has already been
// recorded by then, so this only has to do the display.
// An event has its own line ("found a fish"), which replaces the
// dictionary gloss for as long as the bubble is up. Null means the
// ordinary meaning, which is what speech uses.
static const char *g_wordLine = nullptr;

static void homeSay(int16_t wordIdx) {
  if (wordIdx < 0) return;
  g_wordIdx   = (uint8_t)wordIdx;
  g_wordLine  = nullptr;
  g_wordStart = millis();
  g_homePhase = HOME_WORD;
}

static void homeEnter() {
  g_homePhase = HOME_IDLE;
  speechFirstSight();   // arms "namaste" the first time Home is reached
  animStart(g_homeAnim, homeAnim());
  wanderBegin(g_homeWander);
}

static Screen homeUpdate() {
  // Follows the stats: if the lowest one changes, so does the animation.
  const PetAnim want = homeAnim();
  animEnsure(g_homeAnim, want);

  // Out of energy means out of energy: the pet stays where it is and
  // only its icon moves. Pacing about while complaining of tiredness
  // reads as a bug, not a mood.
  // Noticed you: stop walking and hold still for a moment.
  if (uiAttentive()) {
    wanderHalt(g_homeWander);
    animUpdatePlanted(g_homeAnim);
  } else if (want == ANIM_NEED_ENERGY || petIsSick()) {
    wanderHalt(g_homeWander);
    animUpdate(g_homeAnim);
  } else {
    wanderUpdate(g_homeWander);

    // Legs only move when the pet is actually going somewhere. Cycling
    // the paws on the spot looked like a treadmill.
    if (g_homeWander.moving) animUpdate(g_homeAnim);
    else                     animUpdatePlanted(g_homeAnim);
  }

  if (g_homePhase == HOME_WORD) {
    // Any press dismisses the bubble and is consumed by it, so you never
    // land somewhere unexpected while clearing a word off the screen.
    if (uiTakeAnyPress() || (millis() - g_wordStart >= WORD_BUBBLE_MS)) {
      g_homePhase = HOME_IDLE;
    }
    return SCR_HOME;
  }

  if (uiTakePress(BTN_A)) return SCR_MENU;
  if (uiTakePress(BTN_C)) return SCR_ABOUT;

  // B is still the deliberate "say something" trigger; it just says
  // something about the situation now instead of a word off the shelf.
  if (uiTakePress(BTN_B)) {
    homeSay(speechOnDemand());
    return SCR_HOME;
  }

  // Otherwise Churpi speaks up by itself, on speech.h's schedule. Not
  // while it has turned to look at you: the attention bob is its own
  // beat, and a bubble on top buries the nicest thing the pet does.
  if (!uiAttentive() && !uiTransitioning()) homeSay(speechPoll());

  // Events only while the pet is simply standing there: eventPoll's own
  // gate, so nothing can land on top of a bubble, an action or a
  // transition. It applies the stat change and the sound itself; all
  // that is left is to show it.
  const bool calm = (g_homePhase == HOME_IDLE) && !uiAttentive() && !uiTransitioning();
  const int8_t ev = eventPoll(calm);
  if (ev >= 0) {
    homeSay(wordIndexOf(EVENTS[ev].word));
    g_wordLine = EVENTS[ev].line;
  }

  return SCR_HOME;
}

// Today's goal, in the 10px band between the bottom of the pet's box and
// uiHintTop(): too little room for a second line, which is why the
// progress is dots rather than "2/3 words learned today".
//
// The streak is named only once there is one. A run of zero says nothing
// worth a label, so the best run takes its place - that is the moment it
// is motivating rather than a reproach.
static void homeDrawGoal() {
  char label[16];
  const char *text = nullptr;

  if (dailyStreak() > 0) {
    snprintf(label, sizeof(label), "streak %u", dailyStreak());
    text = label;
  } else if (dailyBest() > 0) {
    snprintf(label, sizeof(label), "best %u", dailyBest());
    text = label;
  }

  uiDrawGoalRow(PET_Y + SPRITE_H + 1, dailyLearnedToday(), DAILY_GOAL_WORDS, text);
}

static void homeDraw() {
  uiDrawBackground();

  // Above the pet, clear of its 192px box, which starts at PET_Y. The
  // battery sits at the right-hand end of the same row: it belongs
  // with the other things you check at a glance, and it is the only
  // one the pet cannot tell you about itself.
  uiDrawStatStrip(SAFE_INSET + 8, BATTERY_W);
  uiDrawBattery(SCREEN_W - STRIP_INSET - 18, SAFE_INSET + 7,
                batteryPercent(), batteryCharging());

  uiDrawShadow(PET_X + SPRITE_W / 2 + g_homeWander.x, PET_Y + 172,
               !petIsContent());

  animDrawAt(g_homeAnim, PET_Y + g_homeWander.bob, !petIsContent(),
             g_homeWander.x,
             uiAttentive() ? false : g_homeWander.facingLeft);

  if (uiCelebrating()) {
    uiDrawCelebration(PET_X + SPRITE_W / 2 + g_homeWander.x,
                      PET_Y + SPRITE_H / 2);
  }

  if (g_homePhase == HOME_WORD) {
    uiDrawBubble(WORDS[g_wordIdx].word,
                 g_wordLine ? g_wordLine : WORDS[g_wordIdx].meaning,
                 (int16_t)g_wordIdx);
  }

  // One band of screen, three things that want it. Unwell outranks
  // everything because it is the thing to act on; a festival is the
  // day's headline; otherwise the goal, which is the everyday case.
  // The bubble's bottom edge starts here too, and while Churpi is
  // saying "dukhi" the caption would only say it twice.
  if (g_homePhase != HOME_WORD) {
    char line[40];
    if (petIsSick()) {
      snprintf(line, sizeof(line), "%s is unwell", settingsPetName());
      uiPrintCenteredFit(uiHintTop() - 21, line, 2, COLOR_ACCENT);
    } else if (festivalActive()) {
      const Festival *f = festivalNow();
      snprintf(line, sizeof(line), "%s - %s", f->name, f->word);
      uiPrintCenteredFit(uiHintTop() - 21, line, 2, f->hi);
    } else {
      homeDrawGoal();
    }
  }

  uiDrawHints("menu", "word", "about");
}

#endif  // BHASAGOTCHI_SCREEN_HOME_H
