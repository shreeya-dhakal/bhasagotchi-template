#ifndef BHASAGOTCHI_SCREEN_ACTION_H
#define BHASAGOTCHI_SCREEN_ACTION_H

#include "config.h"
#include "pet.h"
#include "actions.h"
#include "words.h"
#include "festival.h"
#include "progress.h"
#include "speech.h"
#include "animations.h"
#include "ui.h"

// =====================================================================
//  screen_action.h — the shared Feed / Play / Care machine
//
//  All three screens have the same four phases and differ only in their
//  table, stat, animations and wording. That difference is an ActionSpec;
//  screen_feed.h, screen_play.h and screen_care.h each supply one and
//  own nothing else.
//
//    IDLE   -> need or done animation, depending on the stat
//              leaves after ACTION_IDLE_MS, or on any button
//    LIST   -> "<- Back" plus the category's items, scrolling
//              A selects, A on Back leaves to the Menu
//    ACTION -> the item's animation once, stat already applied
//              leaves when the animation finishes
//    DONE   -> stat is above the threshold; holds ACTION_DONE_MS
//              or until any button, then back to LIST
// =====================================================================

// The pet is drawn higher here than on Home, leaving room for the word
// strip underneath. ACTION_CARD_Y is where that strip starts.
static const int16_t ACTION_PET_Y  = 16;
static const int16_t ACTION_CARD_Y = 214;

enum ActionPhase : uint8_t {
  PHASE_IDLE,
  PHASE_LIST,
  PHASE_ACTION,
  PHASE_DONE,
};

struct ActionSpec {
  const char       *title;
  const ActionItem *items;
  uint8_t           itemCount;
  PetStat           stat;
  PetAnim           needAnim;
  PetAnim           doneAnim;
  const char       *needText;    // caption while the pet still wants this
  const char       *doneText;    // caption once the stat is satisfied
  bool              doneWanders; // trot about during the done phase
  const Note       *tune;        // played when an item is selected
  uint8_t           tuneLen;
  uint32_t         *lastUsed;    // per item, millis()+1, 0 = never
};

struct ActionState {
  ActionPhase phase;
  ListView    list;
  AnimPlayer  anim;
  uint32_t    phaseStart;
  uint8_t     chosen;            // index into spec.items
  int16_t     wordIdx;           // index into WORDS, or -1
  Wander      wander;            // only used when the spec asks for it
  uint32_t    toastUntil;        // brief message over the list
  const char *toast;
  const char *reaction;          // "loves it!", a festival name, or null
};

// The list widget takes items through a plain function pointer, so the
// active spec is parked here for the duration of a draw. Only one action
// screen can be open at a time, so a single slot is enough.
static const ActionSpec *g_actionSpec = nullptr;

// An item just used is still recovering. Without this a stat goes 0 to
// 100 in four presses and the choice of item means nothing.
static bool actionOnCooldown(const ActionSpec &sp, uint8_t item) {
  if (!sp.lastUsed) return false;
  const uint32_t stamp = sp.lastUsed[item];
  if (stamp == 0) return false;
  return (millis() - (stamp - 1)) < ITEM_COOLDOWN_MS;
}

static bool actionRowDimmed(uint8_t row) {
  if (row == 0 || !g_actionSpec) return false;      // "<- Back" is always live
  return actionOnCooldown(*g_actionSpec, (uint8_t)(row - 1));
}

static const char *actionItemAt(uint8_t i) {
  static char buf[28];
  if (i == 0) return "<- Back";

  const ActionItem &it = g_actionSpec->items[i - 1];
  const uint32_t *stamps = g_actionSpec->lastUsed;

  // A dimmed row says no; it should say "not yet", which is a different
  // and much less annoying message.
  if (stamps && stamps[i - 1]) {
    const uint32_t gone = millis() - (stamps[i - 1] - 1);
    if (gone < ITEM_COOLDOWN_MS) {
      const uint32_t left = (ITEM_COOLDOWN_MS - gone + 59999) / 60000;
      snprintf(buf, sizeof(buf), "%s  %lum", it.name, (unsigned long)left);
      return buf;
    }
  }
  return it.name;
}

static inline bool actionSatisfied(const ActionSpec &sp) {
  return petGet(sp.stat) > STAT_HAPPY_ABOVE;
}

static void actionSetPhase(ActionState &st, const ActionSpec &sp, ActionPhase ph) {
  st.phase      = ph;
  st.phaseStart = millis();

  switch (ph) {
    case PHASE_IDLE:
      animStart(st.anim, actionSatisfied(sp) ? sp.doneAnim : sp.needAnim);
      break;
    case PHASE_DONE:
      animStart(st.anim, sp.doneAnim);
      if (sp.doneWanders) wanderStart(st.wander);
      break;
    case PHASE_LIST:
      animStart(st.anim, actionSatisfied(sp) ? sp.doneAnim : sp.needAnim);
      break;
    case PHASE_ACTION:
      break;  // the animation is started by the caller, per item
  }
}

static void actionEnter(ActionState &st, const ActionSpec &sp) {
  st.wordIdx = -1;
  st.toast = nullptr;
  st.toastUntil = 0;
  st.reaction = nullptr;
  uiListReset(st.list, (uint8_t)(sp.itemCount + 1), 1);  // +1 for "<- Back"
  actionSetPhase(st, sp, PHASE_IDLE);
}

static Screen actionUpdate(ActionState &st, const ActionSpec &sp, Screen self) {
  g_actionSpec = &sp;
  animUpdate(st.anim);

  if (st.phase == PHASE_DONE && sp.doneWanders) wanderUpdate(st.wander);

  switch (st.phase) {
    case PHASE_IDLE:
      if (uiTakeAnyPress() || (millis() - st.phaseStart >= ACTION_IDLE_MS)) {
        actionSetPhase(st, sp, PHASE_LIST);
      }
      break;

    case PHASE_LIST:
      if (uiTakePress(BTN_B)) uiListMove(st.list, +1);
      if (uiTakePress(BTN_C)) uiListMove(st.list, -1);

      if (uiTakePress(BTN_A)) {
        if (st.list.sel == 0) return SCR_MENU;

        const uint8_t pick = (uint8_t)(st.list.sel - 1);
        if (actionOnCooldown(sp, pick)) {
          melodyStart(MELODY(MELODY_WRONG));
          st.toast = "still recovering";
          st.toastUntil = millis() + 1200;
          break;
        }
        if (sp.lastUsed) sp.lastUsed[pick] = millis() + 1;

        st.chosen = pick;
        const ActionItem &it = sp.items[st.chosen];

        // Every item name is also a vocabulary word, so the action can
        // teach it rather than just applying a number.
        st.wordIdx = wordIndexOf(it.name);
        if (st.wordIdx >= 0) progressMarkSeen((uint8_t)st.wordIdx);

        // A favourite earns a "mitho!" — but not here. The bubble is
        // armed and said back on Home, because a speech bubble over the
        // action animation would cover the bowl the player just filled.
        if (sp.stat == STAT_HUNGER && it.gain >= SPEAK_LIKES_GAIN) {
          speechArm(CUE_ATE);
        }

        // Taste and the festival both scale the gain. A favourite is a
        // small discovery, a dislike a small cost; the festival treat is
        // the day's reason to pick that one item.
        uint16_t gain = it.gain;
        const char *reaction = nullptr;

        if (it.taste == TASTE_LOVE) {
          gain = (uint16_t)(gain * TASTE_LOVE_PERCENT / 100);
          reaction = "loves it!";
        } else if (it.taste == TASTE_DISLIKE) {
          gain = (uint16_t)(gain * TASTE_DISLIKE_PERCENT / 100);
          reaction = "not keen...";
        }
        if (festivalTreat(it.name)) {
          gain = (uint16_t)(gain * FESTIVAL_GAIN_PERCENT / 100);
          reaction = festivalNow()->name;
        }
        if (gain > STAT_MAX) gain = STAT_MAX;

        st.reaction = reaction;
        petAdd(sp.stat, (int16_t)gain);
        Serial.printf("%s: %s +%u -> %s %u\n", sp.title, it.name, it.gain,
                      petStatName(sp.stat), petGet(sp.stat));

        if (it.taste == TASTE_DISLIKE) melodyStart(MELODY(MELODY_WRONG));
        else                           melodyStart(sp.tune, sp.tuneLen);
        // Phase first, then the animation — PHASE_ACTION deliberately
        // starts nothing of its own so the per-item choice survives.
        actionSetPhase(st, sp, PHASE_ACTION);
        animStart(st.anim, it.anim);
      }
      break;

    case PHASE_ACTION:
      // The word stays up until the reader dismisses it. No timeout: how
      // long someone needs to take in a word they may never have seen is
      // not something a constant can know.
      if (!animDone(st.anim)) {
        // Swallow anything pressed during the animation, or an early
        // press would dismiss the card the instant it appeared.
        uiTakeAnyPress();
        break;
      }
      if (uiTakeAnyPress()) {
        actionSetPhase(st, sp, actionSatisfied(sp) ? PHASE_DONE : PHASE_LIST);
      }
      break;

    case PHASE_DONE:
      if (uiTakeAnyPress() || (millis() - st.phaseStart >= ACTION_DONE_MS)) {
        actionSetPhase(st, sp, PHASE_LIST);
      }
      break;
  }

  return self;
}

static void actionDraw(ActionState &st, const ActionSpec &sp) {
  g_actionSpec = &sp;
  uiDrawBackground();

  if (st.phase == PHASE_LIST) {
    uiDrawList(sp.title, st.list, actionItemAt, actionRowDimmed);
    if ((int32_t)(millis() - st.toastUntil) < 0 && st.toast) {
      uiPrintCenteredFit(uiHintTop() - 14, st.toast, 1, COLOR_ACCENT);
    } else {
      uiDrawHints("select", "down", "up");
    }
    return;
  }

  // The pet sits higher on these screens than on Home, so the word card
  // can go below it. Every non-list phase uses the same position, so
  // nothing jumps between action and done.
  const bool ok = actionSatisfied(sp);
  const bool roam = (st.phase == PHASE_DONE) && sp.doneWanders;

  const int16_t dx = roam ? st.wander.x : 0;
  uiDrawShadow(PET_X + SPRITE_W / 2 + dx, ACTION_PET_Y + 172, !ok);

  animDrawAt(st.anim, ACTION_PET_Y + (roam ? st.wander.bob : 0), !ok,
             dx, roam ? st.wander.facingLeft : false);

  if (uiCelebrating()) {
    uiDrawCelebration(PET_X + SPRITE_W / 2 + dx, ACTION_PET_Y + SPRITE_H / 2);
  }

  if (st.phase == PHASE_ACTION) {
    // Word and meaning on a strip under the animation, not over it -
    // the bowl at the pet's feet is the subject, and a card across the
    // middle hid exactly that.
    const ActionItem &it = sp.items[st.chosen];

    const int16_t y = ACTION_CARD_Y;
    const int16_t h = SCREEN_H - SAFE_INSET - y;
    g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, h, 8, COLOR_PANEL);
    g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, h, 8, COLOR_GRID);

    const int16_t inner = SCREEN_W - 2 * SAFE_INSET - 16;
    int16_t cy = y + 7;

    if (st.reaction) {
      uiPrintCenteredFit(cy - 5, st.reaction, 1, COLOR_BRAND, inner);
      cy += 6;
    }

    // Devanagari first when the word has it, then the romanization.
    const int16_t devaH = (st.wordIdx >= 0) ? uiDevaHeight((uint8_t)st.wordIdx) : 0;
    if (devaH && devaH + 8 + 8 < h) {
      uiDrawDevaCentered(cy, (uint8_t)st.wordIdx, COLOR_TEXT);
      cy += devaH + 4;
      uiPrintCenteredFit(cy, it.gloss, 1, COLOR_TEXT_DIM, inner);
    } else {
      const uint8_t sz = uiFitSize(it.name, inner, 3);
      uiPrintCentered(cy, it.name, sz, COLOR_TEXT);
      cy += 8 * sz + 5;
      uiPrintCenteredFit(cy, it.gloss, 1, COLOR_TEXT_DIM, inner);
    }

    // A blinking chevron in the corner: the conventional "there is more,
    // press on". There is no room under the card for a hint strip.
    if (animDone(st.anim) && ((millis() / 450) & 1)) {
      const int16_t ax = SCREEN_W - SAFE_INSET - 12;
      const int16_t ay = y + h - 11;
      g_canvas->fillTriangle(ax - 5, ay, ax + 5, ay, ax, ay + 5, COLOR_TEXT_DIM);
    }
    return;
  }

  char caption[48];
  snprintf(caption, sizeof(caption), "%s %s", settingsPetName(), ok ? sp.doneText : sp.needText);
  uiPrintCenteredFit(ACTION_CARD_Y + 6, caption, 2, COLOR_TEXT);
}

#endif  // BHASAGOTCHI_SCREEN_ACTION_H
