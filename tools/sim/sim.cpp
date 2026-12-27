// Screen simulator: renders the real screen code to PPM files.
//
// It includes the project's own headers, so layout, fonts, colours and
// sprites all come from the firmware rather than being reimplemented.
// If a screen changes, this changes with it.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

uint32_t g_simMillis = 0;

#include "config.h"
#include "pet.h"
#include "buzzer.h"
#include "power.h"
#include "words.h"
#include "progress.h"
#include "speech.h"
#include "animations.h"
#include "ui.h"
#include "screen_welcome.h"
#include "screen_home.h"
#include "screen_menu.h"
#include "screen_about.h"
#include "screen_health.h"
#include "screen_action.h"
#include "screen_feed.h"
#include "tutorial.h"
#include "screen_play.h"
#include "screen_care.h"
#include "screen_learn.h"
#include "screen_progress.h"
#include "screen_settings.h"

static void save(const char *name) {
  char path[256];
  snprintf(path, sizeof(path), "tools/sim/out/%s.ppm", name);
  FILE *f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  const uint16_t *fb = g_canvas->getFramebuffer();
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    const uint16_t c = fb[i];
    const unsigned char rgb[3] = {
        (unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
        (unsigned char)(((c >> 5) & 0x3F) * 255 / 63),
        (unsigned char)((c & 0x1F) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("  %s\n", name);
}

static void setStats(uint8_t hunger, uint8_t energy, uint8_t clean) {
  petSet(STAT_HUNGER, hunger);
  petSet(STAT_ENERGY, energy);
  petSet(STAT_CLEANLINESS, clean);
}

int main() {
  g_canvas = new Arduino_Canvas(SCREEN_W, SCREEN_H);
  settingsBegin();   // no NVS on the host, so this is always a first run
  petBegin();

  printf("rendering:\n");

  welcomeEnter();  welcomeDraw();  save("01_welcome");

  setStats(95, 93, 92);
  homeEnter();     homeDraw();     save("02_home_happy");

  setStats(42, 93, 92);
  homeEnter();     homeDraw();     save("03_home_hungry");

  // Home with the word bubble open.
  setStats(95, 93, 92);
  homeEnter();
  g_homePhase = HOME_WORD;
  g_wordIdx = 1;                   // "momo"
  homeDraw();                      save("04_home_word");

  // Churpi speaking in context. The word is not hardcoded here: the cue
  // comes from the stats through speech.h and picks its own word, so
  // these shots fail if the table or the layout stops working.
  struct { const char *name; uint8_t h, e, c; SpeechCue cue; } says[] = {
      {"04i_say_greet",  95, 93, 92, CUE_GREET},     // first sight
      {"04j_say_ate",    95, 93, 92, CUE_ATE},       // after a favourite
      {"04k_say_happy",  95, 93, 92, CUE_COUNT},     // CUE_COUNT = ask the stats
      {"04l_say_hungry", 30, 93, 92, CUE_COUNT},
      {"04m_say_tired",  95, 25, 92, CUE_COUNT},
      {"04n_say_dirty",  95, 93, 18, CUE_COUNT},
      {"04o_say_sick",    0, 20, 15, CUE_COUNT},
      {"04p_say_idle",   70, 65, 60, CUE_COUNT},
  };
  for (auto &s : says) {
    setStats(s.h, s.e, s.c);
    petUpdateSick();
    homeEnter();
    homeSay(speechPickFor(s.cue == CUE_COUNT ? speechCueNow() : s.cue));
    homeDraw();
    save(s.name);
  }

  // The two worst cases for the bubble: the longest word Churpi can say,
  // and the longest gloss. A collision with the stat strip or the hints
  // shows up here rather than on the device.
  // Found rather than named, so adding a longer phrase to words.h
  // moves the test with it instead of leaving it pointed at whatever
  // used to be longest.
  {
    uint8_t longWord = 0, longGloss = 0, longSay = 0;
    for (uint8_t i = 0; i < WORD_COUNT; i++) {
      if (strlen(WORDS[i].word) > strlen(WORDS[longWord].word)) longWord = i;
      if (strlen(WORDS[i].meaning) > strlen(WORDS[longGloss].meaning)) longGloss = i;
      if (WORDS[i].say && strlen(WORDS[i].say) > strlen(WORDS[longSay].say)) longSay = i;
    }
    printf("  worst cases: word '%s', gloss '%s', say '%s'\n",
           WORDS[longWord].word, WORDS[longGloss].meaning, WORDS[longSay].say);

    // The list may trim a row, but the detail card must not: it is
    // where you go to read the whole thing. uiFitSize stops shrinking
    // at size 1 rather than truncating, so anything wider than the
    // card at size 1 would run off its edge in silence. Checked here,
    // against the real font, so the ceiling is a number and not a
    // hope. A gloss wraps at spaces, so what has to fit is its
    // longest unbroken run.
    const int16_t inner = SCREEN_W - 2 * SAFE_INSET - 16;
    int16_t widest = 0;
    uint8_t overflow = 0;
    for (uint8_t i = 0; i < WORD_COUNT; i++) {
      const char *fields[3] = {WORDS[i].word, WORDS[i].say, nullptr};
      for (uint8_t f = 0; f < 2; f++) {
        if (!fields[f]) continue;
        const int16_t w = uiTextWidth(fields[f], 1);
        if (w > widest) widest = w;
        if (w > inner) {
          printf("  OVERFLOW: '%s' is %dpx, card fits %d\n",
                 fields[f], w, inner);
          overflow++;
        }
      }
      const char *g = WORDS[i].meaning;
      for (const char *a = g; *a; ) {
        const char *b = strchr(a, ' ');
        const size_t n = b ? (size_t)(b - a) : strlen(a);
        const int16_t w = (int16_t)n * 6;
        if (w > widest) widest = w;
        if (w > inner) {
          printf("  OVERFLOW: gloss run '%.*s' is %dpx\n", (int)n, a, w);
          overflow++;
        }
        a = b ? b + 1 : a + n;
      }
    }
    printf("  detail card: %d words fit, widest %dpx of %d (%d spare)%s\n",
           WORD_COUNT, widest, inner, inner - widest,
           overflow ? "  *** OVERFLOW ***" : "");

    setStats(30, 93, 92); petUpdateSick();
    homeEnter(); homeSay(longWord);  homeDraw(); save("04q_say_longest_word");
    homeEnter(); homeSay(longGloss); homeDraw(); save("04r_say_longest_gloss");
    setStats(95, 93, 92); petUpdateSick();

    // The Learn card and the list row for the same worst cases: the
    // card has a size ladder to fall back on, the row does not.
    learnEnter();
    g_learnPick[0] = longWord; g_learnPick[1] = longGloss;
    g_learnPick[2] = longSay;  g_learnCount = 3;
    g_learnPhase = LEARN_LIST; g_learnTitle = "Browse";
    uiListReset(g_learnList, (uint8_t)(g_learnCount + 1), 1);
    learnDraw();                   save("14c_learn_list_longest");
    g_learnShown = 0; g_learnPhase = LEARN_DETAIL;
    learnDraw();                   save("15b_learn_detail_longest");
  }

  // The five idle states, as Home actually chooses them.
  setStats(95, 93, 92); homeEnter(); homeDraw(); save("04a_idle_happy");
  setStats(30, 93, 92); homeEnter(); homeDraw(); save("04b_idle_hungry");
  setStats(95, 25, 92); homeEnter(); homeDraw(); save("04c_idle_tired");
  setStats(95, 93, 18); homeEnter(); homeDraw(); save("04d_idle_dirty");
  setStats(22, 30, 15); homeEnter(); homeDraw(); save("04e_idle_many");

  // Wandering: left edge, centre facing right, right edge.
  setStats(95, 93, 92); homeEnter();
  g_homeWander.x = -WANDER_RANGE; g_homeWander.facingLeft = true;
  g_homeWander.bob = 1; homeDraw();  save("04f_wander_left");
  g_homeWander.x = 0; g_homeWander.facingLeft = false;
  g_homeWander.bob = 0; homeDraw();  save("04g_wander_mid");
  g_homeWander.x = WANDER_RANGE; g_homeWander.facingLeft = false;
  g_homeWander.bob = 1; homeDraw();  save("04h_wander_right");

  // Walking: the four beats, drifting right.
  setStats(95, 93, 92); homeEnter();
  g_homeWander.moving = true; g_homeWander.facingLeft = false;
  for (uint8_t f = 0; f < 4; f++) {
    g_homeWander.x   = (int16_t)(-12 + f * 8);
    g_homeWander.bob = (f % 2) ? 1 : 0;
    g_homeAnim.frame = f;
    homeDraw();
    char n[32]; snprintf(n, sizeof(n), "04w_walk_%u", f);
    save(n);
  }

  // Celebration overlay, two moments in its twinkle.
  setStats(95, 93, 92); homeEnter(); uiCelebrate();
  g_simMillis = 0;   homeDraw();  save("04y_celebrate_a");
  g_simMillis = 330; homeDraw();  save("04z_celebrate_b");
  g_simMillis = 0;
  g_celebrateUntil = 0;

  // The daily goal row: empty, part way with a run going, and met with
  // only a best run to show. Words are marked through progress.h so the
  // count is the real derivation, not a number poked into place.
  setStats(95, 93, 92); homeEnter();
  homeDraw();                       save("04x_goal_none");

  for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) progressMarkAnswer(0, true);
  g_streak = 4; g_best = 4;
  homeDraw();                       save("04x_goal_part");

  for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) {
    progressMarkAnswer(1, true);
    progressMarkAnswer(2, true);
  }
  g_streak = 0; g_best = 7;
  homeDraw();                       save("04x_goal_met");

  // Back to a clean slate: the Learn screens below count learned words
  // in their title.
  memset(g_correct, 0, sizeof(g_correct));
  g_streak = g_best = 0;

  // Unwell, and a list with items recovering.
  setStats(0, 20, 15); petUpdateSick();
  homeEnter(); homeDraw();          save("04s_sick");
  setStats(95, 93, 92); petUpdateSick();

  feedEnter();
  g_feed.phase = PHASE_LIST;
  g_feedUsed[1] = 1; g_feedUsed[2] = 1; g_feedUsed[4] = 1;   // recovering
  feedDraw();                       save("10b_feed_cooldown");
  g_feedUsed[1] = g_feedUsed[2] = g_feedUsed[4] = 0;

  // Festival on Home, and a favourite being eaten.
  setStats(95, 93, 92);
  festivalSet(0);
  homeEnter(); homeDraw();          save("04t_festival");
  festivalSet(-1);

  setStats(95, 93, 92);
  menuEnter();     menuDraw();     save("05_menu");

  setStats(22, 93, 18); petUpdateSick();
  menuEnter();     menuDraw();     save("05b_menu_needs");
  setStats(95, 93, 92); petUpdateSick();

  // Progress, before anything has been learned, then after a session.
  // Drawn here rather than next to the Learn shots so "nothing met yet"
  // really is nothing: marking words is not undoable.
  progressEnter(); progressDraw();  save("19_progress_new");

  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    if (WORDS[i].cat > TAMA_FAMILY) continue;   // later sections untouched
    progressMarkSeen(i);
    if (i % 3 == 0) {
      for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) progressMarkAnswer(i, true);
    }
  }
  progressEnter(); progressDraw();  save("20_progress_mixed");

  // Scrolled to the bottom, so both arrows and a finished row show.
  g_progList.sel = 0;
  uiListMove(g_progList, -1);
  progressDraw();                   save("21_progress_scrolled");

  // Everything but the last section learned: finished rows go quiet and
  // the recommendation falls back to what is left to recall.
  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    progressMarkSeen(i);
    if (WORDS[i].cat == TAMA_DESCRIBE) continue;
    for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) progressMarkAnswer(i, true);
  }
  progressEnter(); progressDraw();  save("22_progress_nearly_done");

  // Mark two of the words actually on screen, to see the list markers.
  learnEnter();
  for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) {
    progressMarkAnswer(g_learnPick[1], true);
    progressMarkAnswer(g_learnPick[3], true);
  }
  learnDraw();                     save("14b_learn_marks");
  // Battery, at three levels plus charging, so the states can be seen
  // side by side. Mocked: the divider does not exist on the board yet.
  for (auto b : {std::pair<uint16_t, const char *>{4150, "full"},
                 {3760, "half"}, {3480, "low"}, {4400, "charging"}}) {
    batterySetMock(b.first);
    homeEnter(); homeDraw();
    save((std::string("05x_battery_") + b.second).c_str());
  }
  batterySetMock(3900);

  aboutEnter();    aboutDraw();     save("06_about");
  g_aboutPage = 1; aboutDraw();     save("06b_about_help");
  g_aboutPage = 2; aboutDraw();     save("06c_about_keys");
  g_aboutPage = 0;
  healthDraw();                    save("07_health_high");

  setStats(88, 35, 12);
  healthDraw();                    save("08_health_low");

  // Feed, each phase.
  setStats(40, 93, 92);
  feedEnter();     feedDraw();     save("09_feed_idle");
  g_feed.phase = PHASE_LIST;       feedDraw();  save("10_feed_list");
  g_feed.list.sel = 9;             // scrolled, both arrows showing
  uiListMove(g_feed.list, 0);
  g_feed.list.top = 5;
  feedDraw();                      save("11_feed_scrolled");
  // Mirror what selecting an item actually does: phase, then the item's
  // own animation, then the word lookup.
  g_feed.phase   = PHASE_ACTION;
  g_feed.chosen  = 1;                           // momo
  g_feed.wordIdx = wordIndexOf(FOOD_ITEMS[1].name);
  animStart(g_feed.anim, FOOD_ITEMS[1].anim);
  for (uint8_t f = 0; f < animInfo(FOOD_ITEMS[1].anim).frameCount; f++) {
    g_feed.anim.frame = f;
    char n[32]; snprintf(n, sizeof(n), "12_feed_action_%u", f);
    feedDraw(); save(n);
  }

  g_feed.chosen  = 6;                           // gundruk, long gloss
  g_feed.wordIdx = wordIndexOf(FOOD_ITEMS[6].name);
  animStart(g_feed.anim, FOOD_ITEMS[6].anim);
  g_feed.anim.frame = 1;
  feedDraw();                      save("12b_feed_action_long");
  setStats(98, 93, 92);
  g_feed.phase = PHASE_DONE;       feedDraw();  save("13_feed_done");

  // Play's done state: walking, tail wagging, trotting about.
  setStats(95, 98, 92);
  playEnter();
  g_play.phase = PHASE_DONE;
  animStart(g_play.anim, kPlaySpec.doneAnim);
  wanderStart(g_play.wander);
  for (uint8_t f = 0; f < 4; f++) {
    g_play.anim.frame   = f;
    g_play.wander.x     = (int16_t)(-9 + f * 6);
    g_play.wander.bob   = (f % 2) ? 1 : 0;
    g_play.wander.facingLeft = false;
    playDraw();
    char n[32]; snprintf(n, sizeof(n), "13p_play_done_%u", f);
    save(n);
  }

  // The tutorial overlay, on each screen it speaks on.
  g_tutDone = false;
  setStats(40, 93, 92);
  g_tutBeat = 0; homeEnter(); homeDraw(); tutorialDraw(SCR_HOME); save("50_tut_home");
  g_tutBeat = 1; menuEnter(); menuDraw(); tutorialDraw(SCR_MENU); save("51_tut_menu");
  g_tutBeat = 2; feedEnter(); g_feed.phase = PHASE_LIST;
  feedDraw(); tutorialDraw(SCR_FEED); save("52_tut_feed");
  g_tutBeat = 3;
  g_feed.phase = PHASE_ACTION; g_feed.chosen = 1;
  g_feed.wordIdx = wordIndexOf(FOOD_ITEMS[1].name);
  animStart(g_feed.anim, FOOD_ITEMS[1].anim);
  feedDraw(); tutorialDraw(SCR_FEED); save("53_tut_word");
  g_tutDone = true;
  setStats(95, 93, 92);

  learnEnter();    learnDraw();    save("14_learn_list");
  g_learnPhase = LEARN_DETAIL;
  g_learnShown = 0;
  learnDraw();                     save("15_learn_detail");

  // The quiz: shown once a word has enough exposures to be worth asking.
  quizBuild(g_learnPick[0]);
  g_quizList.sel = 1;
  learnDraw();                     save("16_learn_quiz");

  g_quizRight = true;  g_learnPhase = LEARN_RESULT; learnDraw(); save("17_quiz_right");
  g_quizRight = false; learnDraw();                              save("18_quiz_wrong");
  g_learnPhase = LEARN_LIST;

  // Every frame of each distinct animation set, drawn on the real
  // background, so the art can be flipped through here.
  struct { PetAnim anim; const char *label; } sets[] = {
      {ANIM_HAPPY,       "a_happy"},
      {ANIM_NEED_HUNGER, "b_need"},
      {ANIM_FEED_ACTION, "c_feed"},
      {ANIM_CARE_ACTION, "d_care"},
      {ANIM_PLAY_ACTION, "g_play"},
      {ANIM_FEED_DONE,   "e_feeddone"},
      {ANIM_CARE_DONE,   "f_caredone"},
  };

  setStats(95, 93, 92);
  for (auto &set : sets) {
    const Animation &info = animInfo(set.anim);
    for (uint8_t f = 0; f < info.frameCount; f++) {
      AnimPlayer p;
      animStart(p, set.anim);
      p.frame = f;
      uiDrawBackground();
      animDrawAt(p, PET_Y, false);
      char name[64];
      snprintf(name, sizeof(name), "2%s_%u", set.label, f);
      save(name);
    }
  }

  // --- settings ---------------------------------------------------
  settingsEnter();  settingsDraw(); save("33_settings");

  settingsSetSound(false);
  settingsSetPace(PACE_GENTLE);
  settingsEnter();
  g_settings.sel = SET_PACE;
  settingsDraw();                   save("34_settings_quiet_gentle");
  settingsSetSound(true);
  settingsSetPace(PACE_NORMAL);

  // The confirmation, with some words actually learned so the count is
  // not zero, then the acknowledgement.
  for (uint8_t k = 0; k < RECALL_TO_KNOW; k++) {
    progressMarkAnswer(0, true);
    progressMarkAnswer(3, true);
    progressMarkAnswer(9, true);
  }
  settingsEnter();
  g_settings.sel = SET_RESET;
  g_setPhase = SPHASE_CONFIRM;      settingsDraw(); save("35_settings_confirm");
  g_setPhase = SPHASE_ERASED;       settingsDraw(); save("36_settings_erased");
  g_setPhase = SPHASE_LIST;

  // The chosen name where it shows up: Home, About, and a Feed caption.
  setStats(0, 20, 15); petUpdateSick();
  homeEnter();      homeDraw();     save("37_named_home_sick");
  setStats(95, 93, 92); petUpdateSick();
  aboutEnter();     aboutDraw();    save("38_named_about");
  g_aboutPage = 1;  aboutDraw();    save("38b_named_about_help");
  g_aboutPage = 2;  aboutDraw();    save("38c_named_about_keys");
  g_aboutPage = 0;

  setStats(40, 93, 92);
  feedEnter();      feedDraw();     save("39_named_feed_idle");

  // Back to the shipped default, so the menu shot below is the stock one.
  setStats(95, 93, 92);
  menuEnter();      menuDraw();     save("40_menu_settings_row");

  printf("done\n");
  return 0;
}
