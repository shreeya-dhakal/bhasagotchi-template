// Host tests for the logic that is not visible on screen.
//
// The simulator checks what the device looks like; this checks what it
// does. The interesting parts are the ones a wrong answer would corrupt
// quietly: decay arithmetic across a long sleep, clamping, the sick
// state's deliberate asymmetry, and the progress records that hold
// someone's learning.
//
//   ./tools/test/run.sh

#include <cstdio>
#include <cstdint>
#include <cstring>

uint32_t g_simMillis = 0;

#include "config.h"
#include "settings.h"
#include "pet.h"
#include "progress.h"
#include "daily.h"
#include "words.h"
#include "actions.h"

#include "battery.h"

static int g_checks = 0, g_failed = 0;

static void ok(bool cond, const char *what) {
  g_checks++;
  if (!cond) {
    g_failed++;
    printf("  FAIL  %s\n", what);
  }
}

static void eq(long got, long want, const char *what) {
  g_checks++;
  if (got != want) {
    g_failed++;
    printf("  FAIL  %s: got %ld, want %ld\n", what, got, want);
  }
}

static void advance(uint32_t ms) { g_simMillis += ms; petTick(); }

static void reset(uint8_t h, uint8_t e, uint8_t c) {
  g_simMillis = 1000;
  petBegin();
  petSet(STAT_HUNGER, h);
  petSet(STAT_ENERGY, e);
  petSet(STAT_CLEANLINESS, c);
  petTick();
}

// --- stats ----------------------------------------------------------

static void test_clamping() {
  printf("clamping\n");
  reset(95, 93, 92);

  petAdd(STAT_HUNGER, 50);
  eq(petGet(STAT_HUNGER), STAT_MAX, "gain cannot exceed STAT_MAX");

  petAdd(STAT_ENERGY, -200);
  eq(petGet(STAT_ENERGY), 0, "loss cannot go below zero");

  petSet(STAT_CLEANLINESS, -5);
  eq(petGet(STAT_CLEANLINESS), 0, "negative set clamps to zero");
}

static void test_decay() {
  printf("decay\n");
  reset(100, 100, 100);

  advance(kDecayMs[STAT_HUNGER] - 1);
  eq(petGet(STAT_HUNGER), 100, "nothing is lost before one interval");

  advance(2);
  eq(petGet(STAT_HUNGER), 99, "exactly one point after one interval");

  // The reason decay is computed by division rather than a loop: coming
  // back from a long sleep must not take a thousand iterations, and
  // must not overshoot into a negative.
  reset(100, 100, 100);
  advance(kDecayMs[STAT_HUNGER] * 40);
  eq(petGet(STAT_HUNGER), 60, "forty intervals at once lose forty points");

  reset(10, 100, 100);
  advance(kDecayMs[STAT_HUNGER] * 500);
  eq(petGet(STAT_HUNGER), 0, "a very long gap floors at zero, not below");
}

static void test_sick() {
  printf("sick state\n");
  reset(50, 20, 20);          // the others deliberately below SICK_RECOVER
  ok(!petIsSick(), "a healthy pet is not unwell");

  petAdd(STAT_HUNGER, -50);
  ok(petIsSick(), "any stat reaching zero makes it unwell");

  // The asymmetry is the point: one stat at zero causes it, but every
  // stat has to come back up to clear it.
  petAdd(STAT_HUNGER, SICK_RECOVER + 5);
  ok(petIsSick(), "raising only the stat that failed is not enough");

  petSet(STAT_ENERGY, SICK_RECOVER);
  petSet(STAT_CLEANLINESS, SICK_RECOVER);
  petUpdateSick();
  ok(!petIsSick(), "every stat above the threshold clears it");
}

static void test_decay_pauses_when_sick() {
  printf("decay pauses while unwell\n");
  reset(1, 80, 80);
  advance(kDecayMs[STAT_HUNGER] * 2);
  ok(petIsSick(), "decay to zero makes it unwell");

  const uint8_t e = petGet(STAT_ENERGY);
  advance(kDecayMs[STAT_ENERGY] * 10);
  eq(petGet(STAT_ENERGY), e,
     "nothing decays while unwell, or recovery could be unreachable");
}

static void test_pace() {
  printf("pace setting\n");
  reset(100, 100, 100);
  const uint32_t normal = petDecayMs(STAT_HUNGER);

  settingsSetPace(PACE_GENTLE);
  ok(petDecayMs(STAT_HUNGER) >= normal, "a gentler pace decays no faster");

  settingsSetPace(PACE_BRISK);
  ok(petDecayMs(STAT_HUNGER) <= normal, "a harder pace decays no slower");

  settingsSetPace(PACE_NORMAL);
}

// --- vocabulary and progress ----------------------------------------

static void test_word_table() {
  printf("word table\n");
  // The vocabulary is meant to grow, so its size is not pinned - but
  // word indices are uint8_t throughout (g_learnPick, progress, the
  // speech picker), so 255 is a real ceiling and crossing it would
  // wrap silently rather than fail to build.
  ok(WORD_COUNT >= 100, "the vocabulary has not shrunk");
  ok(WORD_COUNT <= 255, "the vocabulary still fits a uint8_t index");

  // Two rows may share a romanization: chha is both "six" and "is",
  // and they are one word in Devanagari too. What is NOT allowed is
  // something looking an ambiguous one up by name, because
  // wordIndexOf returns the first match - that is checked by
  // tools/test/test_names.py, which can see the caller tables.
  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    ok(WORDS[i].cat < TAMA_COUNT, "every word has a real category");
    ok(WORDS[i].say && WORDS[i].say[0], "every word says how to say it");
  }

  // Feeding Churpi momo is what teaches momo, so every item must
  // resolve to a word.
  const ActionItem *tables[] = {FOOD_ITEMS, GAME_ITEMS, CARE_ITEMS};
  const uint8_t counts[] = {FOOD_COUNT, GAME_COUNT, CARE_COUNT};
  for (uint8_t t = 0; t < 3; t++) {
    for (uint8_t i = 0; i < counts[t]; i++) {
      ok(wordIndexOf(tables[t][i].name) >= 0, "action item is a word");
    }
  }
}

static void test_progress() {
  printf("progress\n");
  progressBegin();

  const uint8_t w = 7;
  eq(progressSeen(w), 0, "a fresh word has not been seen");
  ok(!progressKnown(w), "a fresh word is not known");

  for (uint8_t i = 0; i < RECALL_AFTER_SEEN; i++) progressMarkSeen(w);
  ok(progressDueForRecall(w), "enough exposures makes a word testable");

  for (uint8_t i = 0; i < RECALL_TO_KNOW; i++) progressMarkAnswer(w, true);
  ok(progressKnown(w), "enough right answers marks it learned");
  ok(!progressDueForRecall(w), "a learned word is not re-tested");

  progressMarkAnswer(w, false);
  ok(!progressKnown(w), "a wrong answer costs a step back");

  // Out of range must be inert rather than reading past the array.
  progressMarkSeen(WORD_COUNT + 5);
  eq(progressSeen(WORD_COUNT + 5), 0, "an out-of-range word reads as zero");
}

static void test_least_seen_picks() {
  printf("word selection\n");
  progressBegin();

  for (uint8_t i = 0; i < 40; i++) progressMarkSeen(i);

  uint8_t pick[LEARN_PICK_COUNT];
  const uint8_t n = progressPickLeastSeen(pick, LEARN_PICK_COUNT);
  eq(n, LEARN_PICK_COUNT, "the asked-for number of words comes back");

  bool fresh = true, dup = false;
  for (uint8_t i = 0; i < n; i++) {
    if (progressSeen(pick[i]) > 0) fresh = false;
    for (uint8_t j = i + 1; j < n; j++) if (pick[i] == pick[j]) dup = true;
  }
  ok(fresh, "unseen words are offered before seen ones");
  ok(!dup, "the same word is not offered twice in one set");

  // Everything seen equally: it must still return a full, distinct set
  // rather than spinning looking for something fresher.
  progressBegin();
  for (uint8_t i = 0; i < WORD_COUNT; i++) progressMarkSeen(i);
  const uint8_t m = progressPickLeastSeen(pick, LEARN_PICK_COUNT);
  eq(m, LEARN_PICK_COUNT, "a fully-seen vocabulary still fills a set");
}

static void test_categories() {
  printf("categories\n");
  uint8_t buf[WORD_COUNT];
  uint16_t total = 0;
  for (uint8_t c = 0; c < TAMA_COUNT; c++) {
    const uint8_t n = wordsInCategory(c, buf, WORD_COUNT);
    ok(n > 0, "no category is empty");
    total += n;
  }
  eq(total, WORD_COUNT, "the categories partition the vocabulary exactly");
}

// --- battery -------------------------------------------------------
//
//  BATTERY_SENSE is 0 on the host, so batterySetMock() is the input and
//  the curve is the whole thing under test. A wrong answer here is the
//  quiet kind: the device still runs, it just lies about how much is
//  left.

static void test_battery_curve() {
  printf("battery curve\n");

  // Every measured point must return exactly the percentage it carries,
  // or the interpolation has drifted off its own anchors.
  for (uint8_t i = 0; i < BATTERY_POINTS; i++) {
    batterySetMock(BATTERY_CURVE[i].mv);
    eq(batteryPercent(), BATTERY_CURVE[i].pct, "curve point reads back exactly");
  }

  batterySetMock(4200); eq(batteryPercent(), 100, "above the top point clamps to 100");
  batterySetMock(3200); eq(batteryPercent(),   0, "below the bottom point clamps to 0");
  batterySetMock(0);    eq(batteryPercent(),   0, "zero volts is 0, not a wrap");

  // Interpolation lands between its neighbours, not on one of them.
  batterySetMock(3950); eq(batteryPercent(), 77, "halfway 3900-4000 interpolates");
  batterySetMock(3625); eq(batteryPercent(), 17, "halfway 3550-3650 interpolates");
}

static void test_battery_monotonic() {
  printf("battery monotonicity\n");

  // The one property that matters more than any single value: a cell
  // that is draining must never read as filling. This sweep is what
  // catches an off-by-one in the loop bounds.
  uint8_t prev = 0;
  bool rising = true, bounded = true;
  for (uint16_t mv = 3000; mv <= 4400; mv += 1) {
    batterySetMock(mv);
    const uint8_t p = batteryPercent();
    if (p < prev) rising = false;
    if (p > 100) bounded = false;
    prev = p;
  }
  ok(rising,  "percentage never falls as voltage rises");
  ok(bounded, "percentage never exceeds 100");
}

static void test_battery_states() {
  printf("battery states\n");

  batterySetMock(CHARGE_MV);     ok(batteryCharging(),  "at CHARGE_MV, reported as charging");
  batterySetMock(CHARGE_MV - 1); ok(!batteryCharging(), "just below CHARGE_MV is not charging");
  batterySetMock(4500);          ok(batteryCharging(),  "well above a full cell is charging");

  batterySetMock(3450); ok(batteryIsLow(),  "5% is low");
  batterySetMock(3550); ok(batteryIsLow(),  "10% is low");
  batterySetMock(3700); ok(!batteryIsLow(), "30% is not low");

  // Charging outranks low: while USB is attached the reading is the
  // charger's output, so "low" would be a guess dressed up as a fact.
  batterySetMock(4500);
  ok(!batteryIsLow(), "charging is never also low");
}

static void test_battery_divider_maths() {
  printf("battery divider\n");

  // What the bench rig should read. Two equal legs off 3V3 put half of
  // 3.30V on the pin, which doubles back to the bottom of the curve --
  // so a correctly wired 220k/220k divider reads 0%, not a fault.
  const uint16_t pin_mv = 1650;
  eq(pin_mv * BATTERY_RATIO, 3300, "equal legs off 3V3 double back to 3300mV");
  batterySetMock(pin_mv * BATTERY_RATIO);
  eq(batteryPercent(), 0, "the bench rig's 0% is a pass, not a flat cell");

  // A full cell through the same divider.
  batterySetMock(2100 * BATTERY_RATIO);
  eq(batteryPercent(), 100, "2.10V at the pin is a full cell");
}

int main() {
  printf("\nbhasagotchi host tests\n\n");

  test_clamping();
  test_decay();
  test_sick();
  test_decay_pauses_when_sick();
  test_pace();
  test_word_table();
  test_progress();
  test_least_seen_picks();
  test_categories();
  test_battery_curve();
  test_battery_monotonic();
  test_battery_states();
  test_battery_divider_maths();

  printf("\n%d checks, %d failed\n\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
