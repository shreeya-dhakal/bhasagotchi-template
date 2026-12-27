#ifndef BHASAGOTCHI_SCREEN_LEARN_H
#define BHASAGOTCHI_SCREEN_LEARN_H

#include "config.h"
#include "words.h"
#include "progress.h"
#include "ui.h"

// =====================================================================
//  screen_learn.h — vocabulary, and whether you can recall it
//
//  No pet, no animation. Learn is a menu of four ways to study, because
//  one fixed behaviour cannot serve both "show me something new" and
//  "drill the ones I keep getting wrong".
//
//    MODE    -> New words · Review · Browse · Reverse quiz
//    LIST    -> "<- Back" plus whichever words the mode chose
//    CATS    -> "<- Back" plus the categories, for Browse
//    DETAIL  -> Devanagari, romanization, meaning, category, progress
//    QUIZ    -> a stem and three choices, either direction
//    RESULT  -> right or wrong
//    EMPTY   -> Review with nothing in it, which is news, not a blank
//
//  The modes differ only in which words land in g_learnPick and in where
//  a quiz hands back to, so they share one quiz, one list and one detail
//  view rather than each growing their own.
//
//  Which of DETAIL and QUIZ you get is decided by progress.h: a word is
//  only tested once it has been shown enough times to be worth asking.
// =====================================================================

enum LearnPhase : uint8_t {
  LEARN_MODE, LEARN_LIST, LEARN_CATS,
  LEARN_DETAIL, LEARN_QUIZ, LEARN_RESULT, LEARN_EMPTY,
};

enum LearnMode : uint8_t { LEARN_NEW, LEARN_REVIEW, LEARN_BROWSE, LEARN_REVERSE };

// Row order matches LearnMode, offset by the "<- Back" row.
static const char *kLearnModes[] = {
  "<- Back",
  "New words",
  "Review",
  "Browse",
  "Reverse quiz",
};
static const uint8_t LEARN_MODE_COUNT =
    sizeof(kLearnModes) / sizeof(kLearnModes[0]);

static LearnPhase g_learnPhase = LEARN_MODE;
static LearnMode  g_learnMode  = LEARN_NEW;
static ListView   g_learnModeList;
static ListView   g_learnCatList;
static ListView   g_learnList;

// One buffer for every mode. Sized to the whole vocabulary because
// Browse shows a category whole, and a cap there would silently hide
// words that words.h says are in the block.
static uint8_t     g_learnPick[WORD_COUNT];
static uint8_t     g_learnCount = 0;      // how many of g_learnPick are live
static uint8_t     g_learnShown = 0;      // index into g_learnPick
static const char *g_learnTitle = "Learn";
static const char *g_learnEmptyWhy = "";

static ListView   g_quizList;
static uint8_t    g_quizWord = 0;          // index into WORDS
static uint8_t    g_quizChoice[QUIZ_CHOICES];
static uint8_t    g_quizAnswer = 0;        // which choice is right
static bool       g_quizRight = false;
static bool       g_quizReverse = false;   // English stem, Nepali choices
static uint32_t   g_quizShown = 0;

// Learned words carry a tick. Progress is only motivating if you can
// see it where you are working, not just as a number in the title.
static const char *learnItemAt(uint8_t i) {
  static char buf[28];
  if (i == 0) return "<- Back";

  const uint8_t w = g_learnPick[i - 1];
  snprintf(buf, sizeof(buf), "%s%s", progressKnown(w) ? "* " : "  ", WORDS[w].word);
  return buf;
}

static const char *learnModeItemAt(uint8_t i) { return kLearnModes[i]; }

static const char *learnCatItemAt(uint8_t i) {
  return (i == 0) ? "<- Back" : CATEGORY_LABELS[i - 1];
}

// Review is dimmed when there is nothing in it, so the state is readable
// before the press rather than only after it.
static bool learnModeDim(uint8_t i) {
  return (i == 1 + LEARN_REVIEW) && progressReviewCount() == 0;
}

// The stem of the question: the Nepali word, or its English meaning in
// reverse. Choices are the other side of the same pair.
static const char *quizStem() {
  return g_quizReverse ? WORDS[g_quizWord].meaning : WORDS[g_quizWord].word;
}

// One row past the choices is a way out. Without it, opening a word that
// happened to be due trapped you: A, B and C are all spoken for.
static const char *quizItemAt(uint8_t i) {
  if (i >= QUIZ_CHOICES) return "skip";
  const Word &w = WORDS[g_quizChoice[i]];
  return g_quizReverse ? w.word : w.meaning;
}

static void quizBuild(uint8_t wordIdx, bool reverse = false) {
  g_quizWord = wordIdx;
  g_quizReverse = reverse;
  g_quizAnswer = (uint8_t)(esp_random() % QUIZ_CHOICES);

  uint8_t used[QUIZ_CHOICES];
  uint8_t n = 0;
  for (uint8_t i = 0; i < QUIZ_CHOICES; i++) {
    if (i == g_quizAnswer) {
      g_quizChoice[i] = wordIdx;
    } else {
      g_quizChoice[i] = progressDistractor(wordIdx, used, n);
    }
    used[n++] = g_quizChoice[i];
  }
  uiListReset(g_quizList, QUIZ_CHOICES + 1);
  g_learnPhase = LEARN_QUIZ;
}


// ---------------------------------------------------------------------
//  Mode entry. Each one only has to fill g_learnPick and pick a phase.
// ---------------------------------------------------------------------

// Nothing to review has two causes and they want different advice, so
// name the cause rather than showing an empty list.
static void learnShowEmpty() {
  g_learnEmptyWhy = progressLearned() ? "Every word you have seen is learned."
                                      : "Try New words first.";
  g_learnPhase = LEARN_EMPTY;
}

static void learnOpenList(const char *title, uint8_t count) {
  g_learnTitle = title;
  g_learnCount = count;
  uiListReset(g_learnList, (uint8_t)(count + 1), 1);
  g_learnPhase = LEARN_LIST;
}

static void learnStartNew() {
  g_learnMode = LEARN_NEW;
  learnOpenList("New words", progressPickLeastSeen(g_learnPick, LEARN_PICK_COUNT));
}

static void learnStartReview() {
  g_learnMode = LEARN_REVIEW;
  const uint8_t n = progressPickReview(g_learnPick, LEARN_REVIEW_COUNT);
  if (n) learnOpenList("Review", n);
  else   learnShowEmpty();
}

static void learnStartBrowse() {
  g_learnMode = LEARN_BROWSE;
  uiListReset(g_learnCatList, (uint8_t)(TAMA_COUNT + 1), 1);
  g_learnPhase = LEARN_CATS;
}

static void learnOpenCategory(uint8_t cat) {
  learnOpenList(CATEGORY_LABELS[cat],
                wordsInCategory(cat, g_learnPick, WORD_COUNT));
}

static void learnAskReverse(uint8_t slot) {
  g_learnShown = slot;
  const uint8_t w = g_learnPick[slot];
  progressMarkSeen(w);          // being asked is an exposure either way
  quizBuild(w, true);
}

static void learnStartReverse() {
  g_learnMode  = LEARN_REVERSE;
  g_learnTitle = "Reverse quiz";

  g_learnCount = progressPickReview(g_learnPick, LEARN_REVERSE_COUNT);

  // Nothing seen yet: fall back to the least-seen words rather than
  // refuse. Picking a Nepali word out of three still teaches its shape,
  // so the mode is never dead on a fresh device.
  if (!g_learnCount) {
    g_learnCount = progressPickLeastSeen(g_learnPick, LEARN_REVERSE_COUNT);
  }
  if (!g_learnCount) { learnShowEmpty(); return; }

  learnAskReverse(0);
}

// A reverse run walks its own picks: there is no word list behind it, so
// the run itself is the session and it ends by handing back the menu.
static void learnNextReverse() {
  if (g_learnShown + 1 < g_learnCount) learnAskReverse(g_learnShown + 1);
  else                                 g_learnPhase = LEARN_MODE;
}

// Where a quiz or a word list hands back to.
static inline LearnPhase learnQuizReturn() {
  return (g_learnMode == LEARN_REVERSE) ? LEARN_MODE : LEARN_LIST;
}

static void learnEnter() {
  g_learnPhase = LEARN_MODE;
  uiListReset(g_learnModeList, LEARN_MODE_COUNT, 1);
  Serial.printf("learn: learned %u/%u, %u to review\n",
                progressLearned(), WORD_COUNT, progressReviewCount());
}


// ---------------------------------------------------------------------
//  Update
// ---------------------------------------------------------------------
static Screen learnUpdate() {
  switch (g_learnPhase) {
    case LEARN_MODE:
      if (uiTakePress(BTN_B)) uiListMove(g_learnModeList, +1);
      if (uiTakePress(BTN_C)) uiListMove(g_learnModeList, -1);
      if (uiTakePress(BTN_A)) {
        switch (g_learnModeList.sel) {
          case 0:                return SCR_MENU;
          case 1 + LEARN_NEW:    learnStartNew();     break;
          case 1 + LEARN_REVIEW: learnStartReview();  break;
          case 1 + LEARN_BROWSE: learnStartBrowse();  break;
          default:               learnStartReverse(); break;
        }
      }
      break;

    case LEARN_CATS:
      if (uiTakePress(BTN_B)) uiListMove(g_learnCatList, +1);
      if (uiTakePress(BTN_C)) uiListMove(g_learnCatList, -1);
      if (uiTakePress(BTN_A)) {
        if (g_learnCatList.sel == 0) g_learnPhase = LEARN_MODE;
        else learnOpenCategory((uint8_t)(g_learnCatList.sel - 1));
      }
      break;

    case LEARN_EMPTY:
      if (uiTakeAnyPress()) g_learnPhase = LEARN_MODE;
      break;

    case LEARN_DETAIL:
      if (uiTakeAnyPress()) g_learnPhase = LEARN_LIST;
      break;

    case LEARN_QUIZ:
      if (uiTakePress(BTN_B)) uiListMove(g_quizList, +1);
      if (uiTakePress(BTN_C)) uiListMove(g_quizList, -1);
      if (uiTakePress(BTN_A)) {
        if (g_quizList.sel >= QUIZ_CHOICES) {    // skipped
          g_learnPhase = learnQuizReturn();
          break;
        }
        g_quizRight = (g_quizList.sel == g_quizAnswer);
        progressMarkAnswer(g_quizWord, g_quizRight);
        // Right gets the bright care motif; wrong gets a short low note,
        // not a buzzer - being wrong should not feel like a penalty.
        if (g_quizRight) melodyStart(MELODY(MELODY_CARE));
        else             melodyStart(MELODY(MELODY_WRONG));
        g_quizShown = millis();
        g_learnPhase = LEARN_RESULT;
        Serial.printf("quiz%s: %s -> %s\n", g_quizReverse ? "(rev)" : "",
                      WORDS[g_quizWord].word,
                      g_quizRight ? "correct" : "wrong");
      }
      break;

    case LEARN_RESULT:
      if (uiTakeAnyPress() || (millis() - g_quizShown >= QUIZ_RESULT_MS)) {
        if (g_learnMode == LEARN_REVERSE) learnNextReverse();
        else                              g_learnPhase = LEARN_LIST;
      }
      break;

    case LEARN_LIST:
      if (uiTakePress(BTN_B)) uiListMove(g_learnList, +1);
      if (uiTakePress(BTN_C)) uiListMove(g_learnList, -1);
      if (uiTakePress(BTN_A)) {
        if (g_learnList.sel == 0) {
          // Browse came in through the category list, so that is the
          // step back; the other modes came straight off the menu.
          g_learnPhase = (g_learnMode == LEARN_BROWSE) ? LEARN_CATS : LEARN_MODE;
          break;
        }

        g_learnShown = (uint8_t)(g_learnList.sel - 1);
        const uint8_t w = g_learnPick[g_learnShown];
        progressMarkSeen(w);

        // Browse is for looking a word up, so it always teaches. The
        // other modes ask instead of telling once a word has had enough
        // exposures to make the question recall rather than a guess.
        if (g_learnMode != LEARN_BROWSE && progressDueForRecall(w)) quizBuild(w);
        else                                                        g_learnPhase = LEARN_DETAIL;
      }
      break;
  }
  return SCR_LEARN;
}


// ---------------------------------------------------------------------
//  Draw
// ---------------------------------------------------------------------

// The quiz stem, as large as it will go: Devanagari when the word has it,
// otherwise text. A reverse stem is English, so it never has Devanagari,
// and it is a phrase rather than a word — it gets to wrap.
static int16_t learnDrawStem(int16_t y) {
  const int16_t inner = SCREEN_W - 2 * SAFE_INSET - 16;
  if (!g_quizReverse) {
    const int16_t devaH = uiDevaHeight(g_quizWord);
    if (devaH) {
      uiDrawDevaCentered(y, g_quizWord, COLOR_TEXT);
      return devaH;
    }
    const uint8_t sz = uiFitSize(quizStem(), inner, 4);
    uiPrintCentered(y, quizStem(), sz, COLOR_TEXT);
    return 8 * sz;
  }
  return uiPrintCenteredWrap(y, quizStem(), 3, COLOR_TEXT, inner);
}

static void learnDrawDetail() {
  const uint8_t idx = g_learnPick[g_learnShown];
  const Word &w = WORDS[idx];
  const int16_t inner = SCREEN_W - 2 * SAFE_INSET - 16;
  const bool known = progressKnown(idx);

  // Where the word sits in the vocabulary, and how close it is to being
  // learned. One line each, so they share the footer row.
  char status[16];
  if (known) snprintf(status, sizeof(status), "learned");
  else snprintf(status, sizeof(status), "recall %u/%u",
                progressCorrect(idx), RECALL_TO_KNOW);

  const int16_t devaH = uiDevaHeight(idx);

  // How to say it goes directly under the spelling, because that is
  // the order a reader needs them in: see the word, hear it, then
  // learn what it means.
  //
  // The meaning and the pronunciation are what the card is FOR, so
  // they get the space first. The romanized spelling gives way when
  // the three of them will not fit: it is the one line the reader has
  // already read on the list screen to get here.
  static const struct { uint8_t mean, say, word; } kSizes[] = {
    {4, 2, 4}, {4, 2, 3}, {3, 2, 4}, {3, 2, 3},
    {3, 1, 3}, {2, 2, 2}, {2, 1, 2}, {1, 1, 1},
  };

  uint8_t wordSz = 1, saySz = 1;
  UiWrap  mean   = uiWrapFit(w.meaning, 1, inner);
  int16_t panelH = 0;
  const int16_t room = uiHintTop() - 8;

  for (const auto &t : kSizes) {
    wordSz = uiFitSize(w.word, inner, t.word);
    saySz  = w.say ? uiFitSize(w.say, inner, t.say) : 0;
    mean   = uiWrapFit(w.meaning, t.mean, inner);
    panelH = 16 + (devaH ? devaH + 10 : 0) + 8 * wordSz
           + (w.say ? 8 + 8 * saySz : 0)
           + 12 + mean.h + 14 + 1 + 12 + 8 + 14;
    if (panelH <= room) break;
  }

  const int16_t panelY = (uiHintTop() - panelH) / 2;

  g_canvas->fillRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_GRID);

  int16_t y = panelY + 16;
  if (devaH) {
    uiDrawDevaCentered(y, idx, COLOR_TEXT);
    y += devaH + 10;
  }
  uiPrintCentered(y, w.word, wordSz, COLOR_TEXT);
  y += 8 * wordSz;
  if (w.say) {
    y += 8;
    uiPrintCenteredFit(y, w.say, saySz, COLOR_ACCENT);
    y += 8 * saySz;
  }
  y += 12;
  y += uiPrintCenteredWrap(y, w.meaning, mean.size, COLOR_TEXT_DIM, inner);

  // A rule, not a gap: the footer is metadata about the word, not more
  // of the teaching, and it should not read as a third gloss.
  y += 14;
  const int16_t fx = SAFE_INSET + 10;
  g_canvas->fillRect(fx, y, SCREEN_W - 2 * fx, 1, COLOR_GRID);
  y += 12;

  g_canvas->setTextSize(1);
  g_canvas->setTextColor(COLOR_TEXT_DIM);
  g_canvas->setCursor(fx, y);
  g_canvas->print(CATEGORY_LABELS[WORDS[idx].cat]);
  uiPrintRight(SCREEN_W - fx, y, status, 1,
               known ? COLOR_BAR_GOOD : COLOR_TEXT_DIM);

  uiDrawHints("back", "back", "back");
}

static void learnDrawQuiz() {
  uiPrintCentered(14, g_quizReverse ? "Which word means this?"
                                    : "What does this mean?",
                  1, COLOR_TEXT_DIM);

  const int16_t h = learnDrawStem(30);

  ListView lv = g_quizList;
  const int16_t top = 30 + h + 14;

  // One size for every option. Sizing each independently made a short
  // answer shout and a long one whisper, which reads as a glitch and
  // also hints at which one is the odd one out.
  uint8_t sz = 2;
  for (uint8_t i = 0; i < QUIZ_CHOICES; i++) {
    const uint8_t f = uiFitSize(quizItemAt(i), SCREEN_W - 2 * SAFE_INSET - 16, 2);
    if (f < sz) sz = f;
  }

  for (uint8_t i = 0; i <= QUIZ_CHOICES; i++) {
    const int16_t y = top + (int16_t)i * 32;
    const bool sel = (i == lv.sel);

    const bool out = (i >= QUIZ_CHOICES);     // the "skip" row
    const uint8_t rsz = out ? 1 : sz;

    g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, 28, 8,
                            sel ? COLOR_TEXT : COLOR_PANEL);
    if (!sel) {
      g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, 28, 8,
                              COLOR_GRID);
    }
    g_canvas->setTextSize(rsz);
    g_canvas->setTextColor(sel ? COLOR_PANEL : (out ? COLOR_TEXT_DIM : COLOR_TEXT));
    g_canvas->setCursor((SCREEN_W - uiTextWidth(quizItemAt(i), rsz)) / 2,
                        y + (28 - 8 * rsz) / 2);
    g_canvas->print(quizItemAt(i));
  }

  uiDrawHints("answer", "down", "up");
}

static void learnDrawResult() {
  const Word &w = WORDS[g_quizWord];
  const int16_t panelH = 96;
  const int16_t panelY = (uiHintTop() - panelH) / 2;

  g_canvas->fillRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_GRID);

  uiPrintCentered(panelY + 16, g_quizRight ? "Correct!" : "Not quite", 3,
                  g_quizRight ? COLOR_BAR_GOOD : COLOR_ACCENT);
  uiPrintCenteredFit(panelY + 50, w.word, 2, COLOR_TEXT);
  uiPrintCenteredFit(panelY + 72, w.meaning, 1, COLOR_TEXT_DIM);
}

static void learnDrawEmpty() {
  const int16_t inner = SCREEN_W - 2 * SAFE_INSET - 16;
  const UiWrap  why   = uiWrapFit(g_learnEmptyWhy, 2, inner);
  const int16_t panelH = 16 + 24 + 16 + why.h + 16;
  const int16_t panelY = (uiHintTop() - panelH) / 2;

  g_canvas->fillRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, panelY, SCREEN_W - 2 * SAFE_INSET,
                          panelH, 10, COLOR_GRID);

  uiPrintCentered(panelY + 16, "All caught up", 3, COLOR_BAR_GOOD);
  uiPrintCenteredWrap(panelY + 16 + 24 + 16, g_learnEmptyWhy, 2,
                      COLOR_TEXT_DIM, inner);

  uiDrawHints("back", "back", "back");
}

static void learnDraw() {
  uiDrawBackground();

  char title[24];

  switch (g_learnPhase) {
    case LEARN_DETAIL: learnDrawDetail(); return;
    case LEARN_QUIZ:   learnDrawQuiz();   return;
    case LEARN_RESULT: learnDrawResult(); return;
    case LEARN_EMPTY:  learnDrawEmpty();  return;

    case LEARN_CATS:
      uiDrawList("Browse", g_learnCatList, learnCatItemAt);
      break;

    case LEARN_LIST:
      // Review says how deep the backlog is; the other titles would only
      // be repeating the row count you can already see.
      if (g_learnMode == LEARN_REVIEW) {
        snprintf(title, sizeof(title), "Review  %u", g_learnCount);
      } else {
        snprintf(title, sizeof(title), "%s", g_learnTitle);
      }
      uiDrawList(title, g_learnList, learnItemAt);
      break;

    default:
      snprintf(title, sizeof(title), "Learn  %u/%u",
               progressLearned(), WORD_COUNT);
      uiDrawList(title, g_learnModeList, learnModeItemAt, learnModeDim);
      break;
  }

  uiDrawHints("select", "down", "up");
}

#endif  // BHASAGOTCHI_SCREEN_LEARN_H
