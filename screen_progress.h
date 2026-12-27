#ifndef BHASAGOTCHI_SCREEN_PROGRESS_H
#define BHASAGOTCHI_SCREEN_PROGRESS_H

#include "config.h"
#include "words.h"
#include "progress.h"
#include "ui.h"

// =====================================================================
//  screen_progress.h — the learner's numbers, not the pet's
//
//  Three totals out of WORD_COUNT (learned, seen, never met), then the
//  same split per category from words.h, scrolling because twelve
//  categories do not fit.
//
//  The whole point is the "next" line: a count on its own tells you
//  where you are but not what to do, so one category is named, the
//  selection opens on it, and its row carries the accent dot.
//
//  Read only. A leaves, B and C scroll.
// =====================================================================

// The summary panel and the next-up line sit above the list, so the
// list starts well below LIST_TOP and only four rows clear the hints.
static const int16_t PROG_PANEL_Y   = 34;
static const int16_t PROG_PANEL_H   = 58;
static const int16_t PROG_BAR_H     = 12;
static const int16_t PROG_NEXT_Y    = 98;
static const int16_t PROG_LIST_TOP  = 112;
static const uint8_t PROG_LIST_ROWS = 4;

struct CatTally {
  uint8_t total;
  uint8_t seen;     // met at least once
  uint8_t learned;  // recalled enough times to count
};

static ListView g_progList;
static CatTally g_progCat[TAMA_COUNT];
static uint8_t  g_progSeenN    = 0;
static uint8_t  g_progLearnedN = 0;
static uint8_t  g_progNext     = TAMA_COUNT;   // TAMA_COUNT = nothing left

// Counted on entry rather than kept up to date, because the Learn
// screen can change any of it between visits and a hundred words is
// one pass.
static void progTally() {
  memset(g_progCat, 0, sizeof(g_progCat));
  g_progSeenN = g_progLearnedN = 0;

  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    CatTally &c = g_progCat[WORDS[i].cat];
    c.total++;
    if (progressSeen(i))  { c.seen++;    g_progSeenN++; }
    if (progressKnown(i)) { c.learned++; g_progLearnedN++; }
  }
}

// What to study next: the category with the most words never met, so a
// whole untouched section is offered before one already half done.
// Once everything has been met at least once, the one with the most
// still to recall. TAMA_COUNT when there is nothing left.
static uint8_t progNextCat() {
  uint8_t best = TAMA_COUNT, most = 0;

  for (uint8_t c = 0; c < TAMA_COUNT; c++) {
    const uint8_t unmet = g_progCat[c].total - g_progCat[c].seen;
    if (unmet > most) { most = unmet; best = c; }
  }
  if (best != TAMA_COUNT) return best;

  for (uint8_t c = 0; c < TAMA_COUNT; c++) {
    const uint8_t left = g_progCat[c].total - g_progCat[c].learned;
    if (left > most) { most = left; best = c; }
  }
  return best;
}

// Label then "learned/total". Padded to a fixed column so the counts
// line up, and short enough to clear the badge and the scroll arrows.
static const char *progItemAt(uint8_t i) {
  static char buf[20];
  snprintf(buf, sizeof(buf), "%-9s%2u/%-2u", CATEGORY_LABELS[i],
           g_progCat[i].learned, g_progCat[i].total);
  return buf;
}

// Finished categories are muted: there is nothing to do there.
static bool progRowDone(uint8_t i) {
  return g_progCat[i].learned >= g_progCat[i].total;
}

static bool progRowNext(uint8_t i) { return i == g_progNext; }

static void progressEnter() {
  progTally();
  g_progNext = progNextCat();

  // Opens on the category it is recommending, so the suggestion is
  // already under the cursor instead of needing to be hunted for.
  uiListReset(g_progList, TAMA_COUNT,
              (g_progNext < TAMA_COUNT) ? g_progNext : 0, PROG_LIST_ROWS);

  Serial.printf("progress: learned %u, seen %u of %u; next %s\n",
                g_progLearnedN, g_progSeenN, WORD_COUNT,
                (g_progNext < TAMA_COUNT) ? CATEGORY_LABELS[g_progNext] : "-");
}

static Screen progressUpdate() {
  if (uiTakePress(BTN_B)) uiListMove(g_progList, +1);
  if (uiTakePress(BTN_C)) uiListMove(g_progList, -1);
  if (uiTakePress(BTN_A)) return SCR_MENU;
  return SCR_PROGRESS;
}

static void progressDrawSummary() {
  const int16_t x = SAFE_INSET + 10;
  const int16_t w = SCREEN_W - 2 * (SAFE_INSET + 10);

  g_canvas->fillRoundRect(SAFE_INSET, PROG_PANEL_Y, SCREEN_W - 2 * SAFE_INSET,
                          PROG_PANEL_H, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, PROG_PANEL_Y, SCREEN_W - 2 * SAFE_INSET,
                          PROG_PANEL_H, 10, COLOR_GRID);

  char line[24];
  g_canvas->setTextSize(2);
  g_canvas->setTextColor(COLOR_TEXT);
  g_canvas->setCursor(x, PROG_PANEL_Y + 8);
  g_canvas->print("learned");

  snprintf(line, sizeof(line), "%u/%u", g_progLearnedN, WORD_COUNT);
  uiPrintRight(x + w, PROG_PANEL_Y + 8, line, 2, COLOR_TEXT);

  // The same bar as Health, on the same 0-100 scale, so the colour
  // walks from tomato to green as the vocabulary is worked through.
  const uint8_t pct = (uint8_t)(((uint16_t)g_progLearnedN * 100) / WORD_COUNT);
  uiDrawStatBar(x, PROG_PANEL_Y + 28, w, PROG_BAR_H, pct);

  snprintf(line, sizeof(line), "seen %u", g_progSeenN);
  g_canvas->setTextSize(1);
  g_canvas->setTextColor(COLOR_TEXT_DIM);
  g_canvas->setCursor(x, PROG_PANEL_Y + 46);
  g_canvas->print(line);

  snprintf(line, sizeof(line), "%u not met yet", WORD_COUNT - g_progSeenN);
  uiPrintRight(x + w, PROG_PANEL_Y + 46, line, 1, COLOR_TEXT_DIM);
}

static void progressDrawNext() {
  if (g_progNext >= TAMA_COUNT) {
    uiPrintCenteredFit(PROG_NEXT_Y, "every word learned - nothing left", 1,
                       COLOR_BAR_GOOD);
    return;
  }

  const CatTally &c = g_progCat[g_progNext];
  const uint8_t unmet = c.total - c.seen;

  char line[40];
  if (unmet) {
    snprintf(line, sizeof(line), "next: %s - %u new",
             CATEGORY_LABELS[g_progNext], unmet);
  } else {
    snprintf(line, sizeof(line), "next: %s - %u to recall",
             CATEGORY_LABELS[g_progNext], (uint8_t)(c.total - c.learned));
  }
  uiPrintCenteredFit(PROG_NEXT_Y, line, 1, COLOR_ACCENT);
}

static void progressDraw() {
  uiDrawBackground();
  progressDrawSummary();
  progressDrawNext();
  uiDrawList("Progress", g_progList, progItemAt, progRowDone, progRowNext,
             PROG_LIST_TOP);
  uiDrawHints("back", "down", "up");
}

#endif  // BHASAGOTCHI_SCREEN_PROGRESS_H
