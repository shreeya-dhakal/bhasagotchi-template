#ifndef BHASAGOTCHI_UI_H
#define BHASAGOTCHI_UI_H

#include <Arduino_GFX_Library.h>
#include "esp_memory_utils.h"
#include "config.h"
#include "pet.h"
#include "animations.h"
#include "buzzer.h"
#include "devanagari.h"
#include "battery.h"

// =====================================================================
//  ui.h — display bring-up, input, and shared drawing
//  Everything screens draw with lives here. Screens own layout and
//  state; ui.h owns pixels and buttons.
// =====================================================================

static Arduino_DataBus *g_bus    = nullptr;
static Arduino_GFX     *g_panel  = nullptr;
static Arduino_Canvas  *g_canvas = nullptr;

static bool g_fbInPsram = false;


// ---------------------------------------------------------------------
//  Screens
//  Lives here rather than in a screen file because every screen needs
//  to name the others in order to return a transition.
// ---------------------------------------------------------------------
enum Screen : uint8_t {
  SCR_WELCOME,
  SCR_HOME,
  SCR_MENU,
  SCR_ABOUT,
  SCR_HEALTH,   // stage 9
  SCR_FEED,     // stage 6
  SCR_PLAY,     // stage 7
  SCR_CARE,     // stage 7
  SCR_LEARN,    // stage 8
  SCR_PROGRESS, // the learner's own numbers, not the pet's
  SCR_SETTINGS, // sound, pace, name, reset
};


// ---------------------------------------------------------------------
//  Starfield
//  Generated once from a fixed seed with our own PRNG, so the stars are
//  identical on every boot and never jump between frames.
// ---------------------------------------------------------------------
static void uiDrawGrid() {
  const int16_t step = GRID_DASH_ON + GRID_DASH_OFF;

  for (int16_t x = GRID_SPACING; x < SCREEN_W; x += GRID_SPACING) {
    for (int16_t y = 0; y < SCREEN_H; y += step) {
      g_canvas->fillRect(x, y, 1, GRID_DASH_ON, COLOR_GRID);
    }
  }
  for (int16_t y = GRID_SPACING; y < SCREEN_H; y += GRID_SPACING) {
    for (int16_t x = 0; x < SCREEN_W; x += step) {
      g_canvas->fillRect(x, y, GRID_DASH_ON, 1, COLOR_GRID);
    }
  }
}

static void uiDrawBackground() {
  g_canvas->fillScreen(COLOR_BG);
  uiDrawGrid();
}


// ---------------------------------------------------------------------
//  Pet placeholder
//  Stands in for the 192x192 sprite until stage 5, in the same box, so
//  the layout settled now is the layout the real art inherits.
// ---------------------------------------------------------------------
static const int16_t PET_X = (SCREEN_W - SPRITE_W) / 2;   // 24
static const int16_t PET_Y = 38;



// ---------------------------------------------------------------------
//  Animation player
//  Non-blocking, millis-based. Holds which animation is running and how
//  far through it is; the frames themselves come from animations.h.
// ---------------------------------------------------------------------
struct AnimPlayer {
  PetAnim  anim;
  uint8_t  frame;
  uint32_t lastStep;
  bool     done;      // non-looping animation reached its last frame
};

static void animStart(AnimPlayer &p, PetAnim a) {
  p.anim     = a;
  p.frame    = 0;
  p.lastStep = millis();
  p.done     = false;
}

// Start only if it is not already the running animation, so calling this
// every frame from a draw path does not reset the playback.
static inline void animEnsure(AnimPlayer &p, PetAnim a) {
  if (p.anim != a) animStart(p, a);
}

static void animUpdate(AnimPlayer &p) {
  const Animation &an = animInfo(p.anim);
  if (an.frameCount <= 1) {
    if (!an.loop) p.done = true;
    return;
  }

  const uint32_t now = millis();
  if (now - p.lastStep < an.frameMs) return;
  p.lastStep = now;

  if (p.frame + 1 < an.frameCount) {
    p.frame++;
  } else if (an.loop) {
    p.frame = 0;
  } else {
    p.done = true;   // hold on the last frame
  }
}

static inline bool animDone(const AnimPlayer &p) { return p.done; }

// Walk cycles put the lifted-paw poses on the odd frames, so stepping
// only between the even ones keeps all four feet on the ground. Used
// while the pet is resting, so it stops walking on the spot but its
// tail still moves.
static void animUpdatePlanted(AnimPlayer &p) {
  const Animation &an = animInfo(p.anim);
  if (an.frameCount < 3) return;

  const uint32_t now = millis();
  if (now - p.lastStep < (uint32_t)an.frameMs * 2) return;
  p.lastStep = now;
  p.frame = (p.frame == 0) ? 2 : 0;
}

// `dim` shows a neglected pet, since frames now carry their own colours
// and there is no tint to switch. The Feed/Play/Care screens sit the pet
// higher so the word card can go underneath it; Home uses the x offset
// and mirror to let it wander.
static void animDrawAt(const AnimPlayer &p, int16_t y, bool dim,
                       int16_t dx = 0, bool mirror = false) {
  animBlit(g_canvas, PET_X + dx, y, animFrameAt(p.anim, p.frame),
           PET_DIM_WHEN_LOW ? dim : false, mirror);
}


// A flattened ellipse on the ground. Without it the sprite reads as
// pasted onto the background rather than standing on it.
static void uiDrawShadow(int16_t cx, int16_t groundY, bool dim) {
  const int16_t rx = 40, ry = 5;
  const uint16_t c = dim ? COLOR_GRID : COLOR_BAR_TRACK;
  for (int16_t dy = -ry; dy <= ry; dy++) {
    const float t = 1.0f - (float)(dy * dy) / (float)(ry * ry);
    if (t <= 0) continue;
    const int16_t w = (int16_t)(rx * sqrtf(t));
    g_canvas->fillRect(cx - w, groundY + dy, w * 2, 1, c);
  }
}

// ---------------------------------------------------------------------
//  Celebration
//  Fires when every stat crosses the happy threshold at once - the only
//  thing in the game that counts as winning, and it used to be silent.
// ---------------------------------------------------------------------
static uint32_t g_celebrateUntil = 0;

static inline void uiCelebrate() { g_celebrateUntil = millis() + CELEBRATE_MS; }
static inline bool uiCelebrating() { return (int32_t)(millis() - g_celebrateUntil) < 0; }

// A four-pointed sparkle, drawn rather than stored - used for the
// celebration, which has no artwork of its own.
static void uiDrawSparkle(int16_t cx, int16_t cy, int16_t r, uint16_t c) {
  for (int16_t i = -r; i <= r; i++) {
    const int16_t t = r - (i < 0 ? -i : i);
    g_canvas->fillRect(cx - t / 2, cy + i, t > 0 ? t : 1, 1, c);
    g_canvas->fillRect(cx + i, cy - t / 2, 1, t > 0 ? t : 1, c);
  }
}


// Sparkles around the pet, twinkling out of phase with each other.
// Positions are fixed so they do not jitter; only the size changes.
static void uiDrawCelebration(int16_t cx, int16_t cy) {
  static const int8_t kSpark[CELEBRATE_SPARKS][2] = {
    {-72, -40}, {-30, -72}, {28, -70}, {74, -34},
    {-78, 18}, {80, 16}, {0, -88},
  };
  const uint32_t t = millis() / 110;

  for (uint8_t i = 0; i < CELEBRATE_SPARKS; i++) {
    const uint8_t phase = (uint8_t)((t + i * 2) % 6);
    const int16_t r = 3 + (phase < 3 ? phase : 5 - phase) * 2;
    uiDrawSparkle(cx + kSpark[i][0], cy + kSpark[i][1], r, COLOR_HILITE);
  }
}


// ---------------------------------------------------------------------
//  Wandering
//  Strolls for a while, rests for a while, turns at the edges. Movement
//  is a drift plus a bob, not a walk cycle - there is no walk artwork.
// ---------------------------------------------------------------------
struct Wander {
  int16_t  x;          // offset from centre, -WANDER_RANGE..+WANDER_RANGE
  int8_t   dir;        // -1 left, +1 right
  bool     facingLeft;
  bool     moving;
  uint8_t  bob;
  uint32_t nextStep;   // when to move one more pixel
  uint32_t nextPhase;  // when to start or stop strolling
};

static inline uint32_t wanderSpan(uint16_t lo, uint16_t hi) {
  return lo + (esp_random() % (uint32_t)(hi - lo + 1));
}

static void wanderBegin(Wander &w) {
  w = Wander{0, 1, false, false, 0, 0, 0};
  w.nextPhase = millis() + wanderSpan(WANDER_REST_MIN, WANDER_REST_MAX);
}

// Begin already strolling, rather than resting first. Used where the
// window is short - the post-play celebration is only a couple of
// seconds, and waiting out a rest phase would waste most of it.
static void wanderStart(Wander &w) {
  wanderBegin(w);
  w.moving = true;
  w.dir = (esp_random() & 1) ? 1 : -1;
  w.facingLeft = (w.dir < 0);
  w.nextPhase = millis() + wanderSpan(WANDER_WALK_MIN, WANDER_WALK_MAX);
}

// Stop where it stands, without snapping back to the centre.
static void wanderHalt(Wander &w) {
  w.moving = false;
  w.bob = 0;
  w.nextPhase = millis() + WANDER_REST_MAX;
}

static void wanderUpdate(Wander &w) {
#if !WANDER_ENABLED
  (void)w;
  return;
#else
  const uint32_t now = millis();

  if (now >= w.nextPhase) {
    w.moving = !w.moving;
    if (w.moving) {
      // Head away from the edge if we are already near one, otherwise
      // pick a side at random.
      if (w.x >= WANDER_RANGE)       w.dir = -1;
      else if (w.x <= -WANDER_RANGE) w.dir = 1;
      else                           w.dir = (esp_random() & 1) ? 1 : -1;
      w.facingLeft = (w.dir < 0);
      w.nextPhase = now + wanderSpan(WANDER_WALK_MIN, WANDER_WALK_MAX);
    } else {
      w.bob = 0;
      w.nextPhase = now + wanderSpan(WANDER_REST_MIN, WANDER_REST_MAX);
    }
  }

  if (!w.moving || now < w.nextStep) return;
  w.nextStep = now + WANDER_STEP_MS;

  w.x += w.dir;
  if (w.x > WANDER_RANGE || w.x < -WANDER_RANGE) {
    w.x -= w.dir;                 // stay inside
    w.dir = -w.dir;               // and turn around
    w.facingLeft = (w.dir < 0);
  }

  w.bob = w.bob ? 0 : WANDER_BOB_PX;
#endif
}


// ---------------------------------------------------------------------
//  Buttons
//  Active low with INPUT_PULLUP. Debounced by requiring a raw level to
//  hold steady for BTN_DEBOUNCE_MS before it counts as a change.
//  A press is delivered once, as an event you take; nothing polls the
//  raw pin outside this file.
// ---------------------------------------------------------------------
enum BtnId : uint8_t { BTN_A = 0, BTN_B = 1, BTN_C = 2, BTN_COUNT = 3 };

static const int8_t  kBtnPins[BTN_COUNT]  = {PIN_BTN_A, PIN_BTN_B, PIN_BTN_C};
static const char   *kBtnNames[BTN_COUNT] = {"A", "B", "C"};

struct BtnState {
  bool     down;
  bool     lastRaw;
  uint32_t lastChange;
  bool     event;
};

static BtnState g_btn[BTN_COUNT];

static void uiInitButtons() {
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    pinMode(kBtnPins[i], INPUT_PULLUP);
    g_btn[i] = BtnState{false, false, 0, false};
  }
}

static void uiPollButtons() {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    BtnState &b = g_btn[i];
    const bool raw = (digitalRead(kBtnPins[i]) == LOW);

    if (raw != b.lastRaw) {
      b.lastRaw    = raw;
      b.lastChange = now;
      continue;
    }

    if ((now - b.lastChange) <= BTN_DEBOUNCE_MS || raw == b.down) continue;

    b.down = raw;
    if (raw) {
      b.event = true;
      Serial.printf("btn %s\n", kBtnNames[i]);
    }
  }
}

// Take a press if one is waiting. Clears it, so each press is handled once.
static inline bool uiTakePress(BtnId id) {
  if (!g_btn[id].event) return false;
  g_btn[id].event = false;
  return true;
}

// True if any button press is waiting; clears all of them. For screens
// dismissed by "any button".
static bool uiTakeAnyPress() {
  bool any = false;
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    if (g_btn[i].event) { g_btn[i].event = false; any = true; }
  }
  return any;
}

// ---------------------------------------------------------------------
//  Text helpers
//  The built-in font is 6x8 per character, scaled by the text size.
// ---------------------------------------------------------------------
static inline int16_t uiTextWidth(const char *s, uint8_t size) {
  return (int16_t)strlen(s) * 6 * size;
}

static void uiPrintCentered(int16_t y, const char *s, uint8_t size, uint16_t color) {
  g_canvas->setTextSize(size);
  g_canvas->setTextColor(color);
  g_canvas->setCursor((SCREEN_W - uiTextWidth(s, size)) / 2, y);
  g_canvas->print(s);
}

// Largest text size at or below maxSize that fits in maxW. Item names and
// glosses are hand-edited, so a long one must shrink rather than run off
// the screen.
static uint8_t uiFitSize(const char *s, int16_t maxW, uint8_t maxSize) {
  for (uint8_t sz = maxSize; sz > 1; sz--) {
    if (uiTextWidth(s, sz) <= maxW) return sz;
  }
  return 1;
}

static void uiPrintCenteredFit(int16_t y, const char *s, uint8_t maxSize,
                               uint16_t color,
                               int16_t maxW = SCREEN_W - 2 * SAFE_INSET) {
  uiPrintCentered(y, s, uiFitSize(s, maxW, maxSize), color);
}

// English glosses run to 27 characters, which uiFitSize can only make
// fit by dropping to size 1 — too small to be the subject of a quiz
// question. Two lines at size 2 beat one line at size 1.
static const int16_t UI_WRAP_GAP = 3;   // px between the two lines

struct UiWrap {
  uint8_t size;    // text size chosen
  int16_t split;   // index of the space to break at, or -1 for one line
  int16_t h;       // total height, so a panel can be sized around it
};

// Decides size and break point without drawing anything, so callers can
// lay out around text before it exists on screen.
static UiWrap uiWrapFit(const char *s, uint8_t maxSize, int16_t maxW) {
  const int16_t n = (int16_t)strlen(s);

  for (uint8_t sz = maxSize; sz >= 1; sz--) {
    if (uiTextWidth(s, sz) <= maxW) return {sz, -1, (int16_t)(8 * sz)};

    // Break at the space nearest the middle, so a wrapped gloss reads as
    // a phrase rather than as one long line plus a stray word.
    int16_t best = -1, bestD = 32767;
    for (int16_t i = 1; i < n - 1; i++) {
      if (s[i] != ' ') continue;
      const int16_t d = (i * 2 > n) ? (int16_t)(i * 2 - n) : (int16_t)(n - i * 2);
      if (d < bestD) { bestD = d; best = i; }
    }
    if (best > 0 && best * 6 * sz <= maxW && (n - best - 1) * 6 * sz <= maxW) {
      return {sz, best, (int16_t)(2 * 8 * sz + UI_WRAP_GAP)};
    }
  }
  return {1, -1, 8};
}

static int16_t uiPrintCenteredWrap(int16_t y, const char *s, uint8_t maxSize,
                                   uint16_t color,
                                   int16_t maxW = SCREEN_W - 2 * SAFE_INSET) {
  const UiWrap w = uiWrapFit(s, maxSize, maxW);
  if (w.split < 0) {
    uiPrintCentered(y, s, w.size, color);
  } else {
    char head[48];
    snprintf(head, sizeof(head), "%.*s", (int)w.split, s);
    uiPrintCentered(y, head, w.size, color);
    uiPrintCentered(y + 8 * w.size + UI_WRAP_GAP, s + w.split + 1, w.size, color);
  }
  return w.h;
}

// Bottom-aligned text: y of the top row for a given text size, kept clear
// of the safe-area edge by UI_EDGE_PAD.
static inline int16_t uiBottomTextY(uint8_t size) {
  return SCREEN_H - SAFE_INSET - UI_EDGE_PAD - (int16_t)(8 * size);
}

// Hint strip along the bottom: one label per button, in three columns
// that line up left-to-right with the physical buttons. Columns rather
// than one run of text, because "A:x B:y C:z" is wider than the screen
// at any size worth reading.
//
// HINT_MAX_SIZE is a ceiling, not a setting: the row picks the largest
// size at which EVERY label fits, so the longest word decides. Sizing
// columns independently makes the row look ragged.
// Text size must be a whole number - it is a pixel multiplier, so 1.5
// silently truncates to 1.
static const uint8_t HINT_MAX_SIZE = 3;    // ceiling; the longest label wins
static const int16_t HINT_GAP      = 20;   // space between labels
static const int16_t HINT_EDGE     = 20;   // minimum margin at the screen edges
static const uint8_t HINT_ONE_SIZE = 2;    // when all three buttons agree

// Top edge of the hint strip, so screens can centre their content in the
// space above it instead of guessing at a bottom margin.
static inline int16_t uiHintTop() {
  return uiBottomTextY(HINT_MAX_SIZE) + 8 * (HINT_MAX_SIZE - HINT_ONE_SIZE);
}

static void uiDrawHints(const char *a, const char *b, const char *c) {
  const char *items[3] = {a, b, c};
  const int16_t y = uiBottomTextY(HINT_MAX_SIZE);

  // When every button does the same thing, three columns of the same word
  // says nothing three times. Draw it once, centred, as a statement about
  // the screen rather than a map of the buttons.
  if (strcmp(a, b) == 0 && strcmp(b, c) == 0) {
    // Smaller than a three-label row: it is one quiet word, not a menu.
    uiPrintCenteredFit(y + 8 * (HINT_MAX_SIZE - HINT_ONE_SIZE), a,
                       HINT_ONE_SIZE, COLOR_TEXT_DIM);
    return;
  }

  // Laid out as a centred group with even gaps, not as equal thirds.
  // Thirds forced the outer labels toward the screen edges whenever they
  // were short; this keeps the margins honest and lets the group breathe.
  const int16_t avail = SCREEN_W - 2 * HINT_EDGE;

  uint8_t sz = HINT_MAX_SIZE;
  for (; sz > 1; sz--) {
    const int16_t total = uiTextWidth(items[0], sz) + uiTextWidth(items[1], sz)
                        + uiTextWidth(items[2], sz) + 2 * HINT_GAP;
    if (total <= avail) break;
  }

  int16_t total = 2 * HINT_GAP;
  for (uint8_t i = 0; i < 3; i++) total += uiTextWidth(items[i], sz);

  int16_t x = (SCREEN_W - total) / 2;
  for (uint8_t i = 0; i < 3; i++) {
    g_canvas->setTextSize(sz);
    g_canvas->setTextColor(COLOR_TEXT_DIM);
    g_canvas->setCursor(x, y + 8 * (HINT_MAX_SIZE - sz));
    g_canvas->print(items[i]);
    x += uiTextWidth(items[i], sz) + HINT_GAP;
  }
}

// Right-aligned text, for percentages sitting against a panel edge.
static void uiPrintRight(int16_t rightX, int16_t y, const char *s,
                         uint8_t size, uint16_t color) {
  g_canvas->setTextSize(size);
  g_canvas->setTextColor(color);
  g_canvas->setCursor(rightX - uiTextWidth(s, size), y);
  g_canvas->print(s);
}


// ---------------------------------------------------------------------
//  Stat bar
//  Track plus fill, rounded, with the colour chosen by the value.
// ---------------------------------------------------------------------
static inline uint16_t uiStatColor(uint8_t value) {
  if (value > STAT_HAPPY_ABOVE) return COLOR_BAR_GOOD;
  if (value > STAT_BAR_LOW)     return COLOR_BAR_MID;
  return COLOR_BAR_LOW;
}

static void uiDrawStatBar(int16_t x, int16_t y, int16_t w, int16_t h,
                          uint8_t value) {
  g_canvas->fillRoundRect(x, y, w, h, h / 2, COLOR_BAR_TRACK);

  // Never draw a fill narrower than the rounded cap, or it renders as a
  // smear rather than a stub.
  if (value > 0) {
    int16_t fw = (int16_t)(((int32_t)w * value) / STAT_MAX);
    if (fw < h) fw = h;
    g_canvas->fillRoundRect(x, y, fw, h, h / 2, uiStatColor(value));
  }
  g_canvas->drawRoundRect(x, y, w, h, h / 2, COLOR_TEXT_DIM);
}


// Three small bars in a row, for the top of Home. Each is labelled with
// just its initial and sits inline with the bar, so the whole strip is
// one text-line tall and clears the pet. Same widget and the same colour
// thresholds as the Health screen, where the full labels live.
static const int16_t STRIP_H     = 8;    // bar height
static const int16_t STRIP_INSET = 30;   // margin each side - raise to squeeze in
static const int16_t STRIP_GAP   = 8;    // space between the three bars

// A battery, 16x8, drawn rather than stored: an outline, a nub, and a
// fill proportional to what is left. Charging replaces the fill with a
// bolt, because a percentage read off the charger's output would be a
// number that is not true.
static const int16_t BATTERY_W = 22;   // glyph plus the gap before it

static void uiDrawBattery(int16_t x, int16_t y, uint8_t pct, bool charging) {
  const int16_t w = 16, h = 8;
  const uint16_t ink = (!charging && pct < BATTERY_LOW) ? COLOR_ACCENT
                                                        : COLOR_TEXT_DIM;
  g_canvas->drawRect(x, y, w, h, ink);
  g_canvas->fillRect(x + w, y + 2, 2, h - 4, ink);          // the nub

  if (charging) {
    // A bolt in the window: three short strokes, which is all that
    // reads at this size.
    g_canvas->fillRect(x + 8, y + 2, 2, 2, ink);
    g_canvas->fillRect(x + 6, y + 4, 4, 2, ink);
    g_canvas->fillRect(x + 7, y + 2, 2, 4, ink);
    return;
  }
  const int16_t fill = (int16_t)((w - 4) * pct / 100);
  if (fill > 0) g_canvas->fillRect(x + 2, y + 2, fill, h - 4, ink);
}

// `reserve` is room taken out of the right-hand end, for the battery.
static void uiDrawStatStrip(int16_t y, int16_t reserve = 0) {
  const int16_t gap   = STRIP_GAP;
  const int16_t slot  = (SCREEN_W - 2 * STRIP_INSET - 2 * gap - reserve) / STAT_COUNT;
  const int16_t label = 9;          // room for one character plus a space

  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    const PetStat st = (PetStat)i;
    const int16_t x  = STRIP_INSET + (int16_t)i * (slot + gap);

    g_canvas->setTextSize(1);
    g_canvas->setTextColor(COLOR_TEXT_DIM);
    g_canvas->setCursor(x, y);
    g_canvas->print(petStatName(st)[0]);

    uiDrawStatBar(x + label, y - 1, slot - label, STRIP_H, petGet(st));
  }
}


// ---------------------------------------------------------------------
//  Daily goal row
//  One text line tall, for the sliver between the pet's box and the hint
//  strip. A dot per word the goal asks for, filled as they are learned,
//  with a short label beside it: the dots say how close today is, the
//  label says how long the run is. Neither earns a second line.
//
//  Takes its numbers as arguments rather than reading daily.h, so ui.h
//  stays a drawing file and the screen keeps deciding what to show.
// ---------------------------------------------------------------------
static const int16_t GOAL_DOT_R    = 3;   // reads as a tally, not a bullet
static const int16_t GOAL_DOT_GAP  = 9;   // centre to centre
static const int16_t GOAL_TEXT_GAP = 8;   // dots to label

static void uiDrawGoalRow(int16_t y, uint8_t done, uint8_t goal,
                          const char *label) {
  const int16_t dotsW = goal ? (goal - 1) * GOAL_DOT_GAP + 2 * GOAL_DOT_R + 1 : 0;
  const int16_t textW = label ? uiTextWidth(label, 1) : 0;

  int16_t x = (SCREEN_W - (dotsW + (textW ? GOAL_TEXT_GAP + textW : 0))) / 2;

  // Dots centre on the text's middle row so the group sits on one line.
  const int16_t cy = y + 3;
  for (uint8_t i = 0; i < goal; i++) {
    const int16_t cx = x + GOAL_DOT_R + (int16_t)i * GOAL_DOT_GAP;
    // Track and fill, as the stat bars do it: an outlined ring at this
    // size reads as a letter O sitting in the label.
    g_canvas->fillCircle(cx, cy, GOAL_DOT_R,
                         (i < done) ? COLOR_BRAND : COLOR_BAR_TRACK);
  }

  if (!textW) return;
  g_canvas->setTextSize(1);
  g_canvas->setTextColor(COLOR_TEXT_DIM);
  g_canvas->setCursor(x + dotsW + GOAL_TEXT_GAP, y);
  g_canvas->print(label);
}


// ---------------------------------------------------------------------
//  List widget
//  Scrolls, wraps, and takes its items through a callback so the caller
//  can back it with any table. Sized so 20+ items work on a 240x280.
// ---------------------------------------------------------------------
static const int16_t LIST_TITLE_Y = 16;
static const int16_t LIST_TOP     = 44;
static const int16_t LIST_ROW_H   = 30;
static const uint8_t LIST_ROWS    = 6;
static const int16_t LIST_X       = SAFE_INSET;
static const int16_t LIST_W       = SCREEN_W - 2 * SAFE_INSET;

typedef const char *(*ListItemFn)(uint8_t index);

// Optional: rows this returns true for are drawn muted and read as
// unavailable. Null means every row is available.
typedef bool (*ListDimFn)(uint8_t index);

// Optional: rows this returns true for get a badge at the right edge.
// A drawn dot rather than a character, because the built-in font is
// ASCII only - there is no warning glyph, let alone an emoji.
typedef bool (*ListBadgeFn)(uint8_t index);

// `rows` is per-list rather than a constant, because a screen that puts
// something above its list has fewer rows to give it.
struct ListView {
  uint8_t count;
  uint8_t sel;
  uint8_t top;
  uint8_t rows;
};

// `startSel` exists because every list here has "<- Back" as row 0.
// Opening on it wasted the first press and made leaving look like the
// primary action. Back is still one press away, since the list wraps.
static void uiListReset(ListView &lv, uint8_t count, uint8_t startSel = 0,
                        uint8_t rows = LIST_ROWS) {
  lv.count = count;
  lv.sel   = (startSel < count) ? startSel : 0;
  lv.rows  = rows ? rows : 1;
  // A startSel below the fold has to bring the window with it, or the
  // list opens with nothing selected on screen.
  lv.top   = (lv.sel >= lv.rows) ? (uint8_t)(lv.sel - lv.rows + 1) : 0;
}

static void uiListMove(ListView &lv, int8_t delta) {
  if (lv.count == 0) return;

  const int16_t n = (int16_t)lv.count;
  lv.sel = (uint8_t)(((int16_t)lv.sel + delta + n) % n);

  // Keep the selection on screen, and snap the window when wrapping.
  if (lv.sel < lv.top) lv.top = lv.sel;
  if (lv.sel >= lv.top + lv.rows) lv.top = lv.sel - lv.rows + 1;
  if (lv.count <= lv.rows) lv.top = 0;
}

static void uiDrawList(const char *title, const ListView &lv, ListItemFn itemAt,
                       ListDimFn dimmed = nullptr, ListBadgeFn badged = nullptr,
                       int16_t top = LIST_TOP) {
  uiPrintCentered(LIST_TITLE_Y, title, 2, COLOR_TEXT);

  const int16_t h = lv.rows * LIST_ROW_H;
  g_canvas->fillRoundRect(LIST_X, top, LIST_W, h, 8, COLOR_PANEL);
  g_canvas->drawRoundRect(LIST_X, top, LIST_W, h, 8, COLOR_GRID);

  for (uint8_t row = 0; row < lv.rows; row++) {
    const uint8_t idx = lv.top + row;
    if (idx >= lv.count) break;

    const int16_t y   = top + row * LIST_ROW_H;
    const bool    sel = (idx == lv.sel);

    if (sel) {
      g_canvas->fillRoundRect(LIST_X + 2, y + 2, LIST_W - 4, LIST_ROW_H - 4,
                              6, COLOR_TEXT);
    }
    const bool off = dimmed && dimmed(idx);

    g_canvas->setTextSize(2);
    g_canvas->setTextColor(sel ? (off ? COLOR_GRID : COLOR_PANEL)
                               : (off ? COLOR_GRID : COLOR_TEXT));
    g_canvas->setCursor(LIST_X + 10, y + 8);

    // A row too long for the panel used to run off its edge, cut
    // mid-letter - which reads as a broken screen rather than as a
    // long word. Shrinking just this row would break the column, so
    // it is trimmed instead, and the detail screen has the whole
    // thing. Two dots, because three cost a character the word could
    // have used.
    const char *item = itemAt(idx);
    static char clipped[32];
    const int16_t room = LIST_W - 20 - (badged && badged(idx) ? 16 : 0);
    const uint8_t fits = (uint8_t)(room / (6 * 2));
    if (strlen(item) > fits) {
      const uint8_t keep = (uint8_t)(fits > 2 ? fits - 2 : 1);
      snprintf(clipped, sizeof(clipped), "%.*s..", keep, item);
      item = clipped;
    }
    g_canvas->print(item);

    if (badged && badged(idx)) {
      const bool arrowHere =
          (row == 0 && lv.top > 0) ||
          (row == lv.rows - 1 && lv.top + lv.rows < lv.count);
      const int16_t bx = LIST_X + LIST_W - (arrowHere ? 30 : 16);
      const int16_t by = y + LIST_ROW_H / 2;
      g_canvas->fillCircle(bx, by, 5, COLOR_ACCENT);
    }
  }

  // Scroll arrows at the right edge, clear of the row text.
  const int16_t ax = LIST_X + LIST_W - 12;
  if (lv.top > 0) {
    g_canvas->fillTriangle(ax, top + 4, ax - 5, top + 12,
                           ax + 5, top + 12, COLOR_TEXT_DIM);
  }
  if (lv.top + lv.rows < lv.count) {
    const int16_t by = top + h - 4;
    g_canvas->fillTriangle(ax, by, ax - 5, by - 8, ax + 5, by - 8, COLOR_TEXT_DIM);
  }
}


// ---------------------------------------------------------------------
//  Devanagari
//  Place a word anywhere. Height is 0 when the word has no bitmap, so
//  callers can lay out around it and fall back to the romanization.
// ---------------------------------------------------------------------
static inline int16_t uiDevaHeight(uint8_t wordIndex) {
  const DevaWord *d = devaAt(wordIndex);
  return d ? d->h : 0;
}

static int16_t uiDrawDeva(int16_t x, int16_t y, uint8_t wordIndex, uint16_t color) {
  const DevaWord *d = devaAt(wordIndex);
  devaBlit(g_canvas, x, y, d, color);
  return d ? d->h : 0;
}

static int16_t uiDrawDevaCentered(int16_t y, uint8_t wordIndex, uint16_t color) {
  const DevaWord *d = devaAt(wordIndex);
  if (!d) return 0;
  return uiDrawDeva((SCREEN_W - d->w) / 2, y, wordIndex, color);
}

// For standalone terms from the [extra] section, which are addressed by
// name rather than by vocabulary index — e.g. DEVA_BHASA.
static int16_t uiDrawDevaWord(int16_t x, int16_t y, const DevaWord &d, uint16_t color) {
  devaBlit(g_canvas, x, y, &d, color);
  return d.h;
}

static int16_t uiDrawDevaWordCentered(int16_t y, const DevaWord &d, uint16_t color) {
  return uiDrawDevaWord((SCREEN_W - d.w) / 2, y, d, color);
}

// Outlined version: the same 1-bit mask stamped at every offset within a
// disc of radius OUTLINE_WEIGHT, then once more on top in the fill
// colour. Costs a handful of extra blits of a small bitmap rather than a
// second stored image, and nothing in flash.
//
// The disc test (dx*dx + dy*dy <= w*w) rather than a square keeps the
// corners from bulging, which at 2px is clearly visible on round letters.
static int16_t uiDrawDevaWordOutlined(int16_t y, const DevaWord &d,
                                      uint16_t fill, uint16_t outline) {
  const int16_t x = (SCREEN_W - d.w) / 2;
  const int16_t w = OUTLINE_WEIGHT;

  for (int16_t dy = -w; dy <= w; dy++) {
    for (int16_t dx = -w; dx <= w; dx++) {
      if (dx == 0 && dy == 0) continue;
      if (dx * dx + dy * dy > w * w) continue;
      uiDrawDevaWord(x + dx, y + dy, d, outline);
    }
  }
  return uiDrawDevaWord(x, y, d, fill);
}


// ---------------------------------------------------------------------
//  Speech bubble
//  Used by the Home word-of-the-moment. Sits over the pet's lower half.
// ---------------------------------------------------------------------
// devaIndex < 0 means romanized only. The bubble measures its contents
// at the sizes they will actually render, then grows to fit, so a long
// word that shrinks does not leave a half-empty card.
static void uiDrawBubble(const char *word, const char *gloss, int16_t devaIndex) {
  const int16_t w     = 216;
  const int16_t inner = w - 16;
  const int16_t devaH = (devaIndex >= 0) ? uiDevaHeight((uint8_t)devaIndex) : 0;

  const uint8_t wordSz  = uiFitSize(word,  inner, 4);
  const uint8_t glossSz = uiFitSize(gloss, inner, 2);

  const int16_t h = 12 + (devaH ? devaH + 8 : 0)
                  + 8 * wordSz + 8 + 8 * glossSz + 12;
  const int16_t x = (SCREEN_W - w) / 2;
  const int16_t y = 224 - h;   // sits clear of the hint strip

  g_canvas->fillRoundRect(x, y, w, h, 10, COLOR_PANEL);
  g_canvas->drawRoundRect(x, y, w, h, 10, COLOR_TEXT);

  int16_t cy = y + 12;
  if (devaH) {
    uiDrawDevaCentered(cy, (uint8_t)devaIndex, COLOR_TEXT);
    cy += devaH + 8;
  }
  uiPrintCentered(cy, word, wordSz, COLOR_TEXT);
  cy += 8 * wordSz + 8;
  uiPrintCentered(cy, gloss, glossSz, COLOR_TEXT_DIM);
}


// ---------------------------------------------------------------------
//  Screen transitions
//  The outgoing screen is snapshotted, then slid off over the incoming
//  one. Only one extra framebuffer is needed that way: the new screen
//  draws normally into the canvas and the old is composited on top.
// ---------------------------------------------------------------------
#if SCREEN_TRANSITIONS
static uint16_t *g_snapshot = nullptr;
static uint32_t  g_transStart = 0;
static int8_t    g_transDir = 1;        // +1 forward, -1 back

static void uiTransitionBegin(int8_t dir) {
  if (!g_snapshot) return;
  memcpy(g_snapshot, g_canvas->getFramebuffer(),
         (size_t)SCREEN_W * SCREEN_H * 2);
  g_transDir = dir;
  g_transStart = millis();
}

static inline bool uiTransitioning() {
  return g_snapshot && (millis() - g_transStart) < TRANSITION_MS;
}

// Composite the outgoing screen over the incoming one, shifted a little
// further off each frame.
static void uiTransitionDraw() {
  if (!uiTransitioning()) return;

  const uint32_t t = millis() - g_transStart;
  const int16_t shift = (int16_t)((int32_t)SCREEN_W * t / TRANSITION_MS);
  const int16_t off = (g_transDir > 0) ? -shift : shift;

  uint16_t *dst = g_canvas->getFramebuffer();
  for (int16_t y = 0; y < SCREEN_H; y++) {
    const uint16_t *src = g_snapshot + (size_t)y * SCREEN_W;
    uint16_t *row = dst + (size_t)y * SCREEN_W;
    for (int16_t x = 0; x < SCREEN_W; x++) {
      const int16_t sx = x - off;
      if (sx >= 0 && sx < SCREEN_W) row[x] = src[sx];
    }
  }
}
#else
static inline void uiTransitionBegin(int8_t) {}
static inline bool uiTransitioning() { return false; }
static inline void uiTransitionDraw() {}
#endif


// ---------------------------------------------------------------------
//  Attention
//  A press makes the pet stop and look at you for a moment.
// ---------------------------------------------------------------------
static uint32_t g_attentionUntil = 0;

static inline void uiAttention() { g_attentionUntil = millis() + ATTENTION_MS; }
static inline bool uiAttentive() {
  return (int32_t)(millis() - g_attentionUntil) < 0;
}


// ---------------------------------------------------------------------
//  Display bring-up
// ---------------------------------------------------------------------
static bool uiBegin() {
  // Backlight stays OFF until there is something worth showing. The
  // panel's RAM holds whatever random bits it powered up with, and the
  // init sequence turns the display on before we have drawn a thing, so
  // lighting it here means every cold boot opens on a screenful of
  // static. It is switched on below, after the first frame is sent -
  // and on failure too, so a dead panel still reads as "lit but blank"
  // rather than as no power at all.
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);

  g_bus = new Arduino_ESP32SPI(PIN_LCD_DC, PIN_LCD_CS,
                               PIN_LCD_SCK, PIN_LCD_MOSI,
                               GFX_NOT_DEFINED /* no MISO */);

  // ST7789V2, IPS panel. The 240x280 module's visible area starts
  // SCREEN_ROW_OFFSET rows into controller memory.
  g_panel = new Arduino_ST7789(g_bus, PIN_LCD_RST, SCREEN_ROTATION,
                               true /* IPS */, SCREEN_W, SCREEN_H,
                               SCREEN_COL_OFFSET, SCREEN_ROW_OFFSET);

  // Say which reset the panel is getting. Both arrangements light the
  // screen - the driver sends SWRESET whether or not a reset pin exists -
  // so without this line there is no way to tell from the bench which
  // firmware is actually running.
  Serial.printf("ui: reset pin %d (%s)\n", (int)PIN_LCD_RST,
                PIN_LCD_RST < 0 ? "none, software reset" : "hardware");

  g_canvas = new Arduino_Canvas(SCREEN_W, SCREEN_H, g_panel);
  if (!g_canvas->begin(LCD_SPI_HZ)) {
    Serial.println("ui: canvas begin() FAILED");
    digitalWrite(PIN_LCD_BL, HIGH);   // lit and blank beats dark and ambiguous
    return false;
  }

  // One known frame over the power-up garbage, then the light.
  g_canvas->fillScreen(COLOR_BG);
  g_canvas->flush();
  digitalWrite(PIN_LCD_BL, HIGH);

  // Arduino_Canvas allocates with aligned_alloc(), which lands in PSRAM
  // only because CONFIG_SPIRAM_USE_MALLOC routes large blocks there.
  // Verify rather than assume — internal RAM would work now and then
  // starve us later.
  uint16_t *fb = g_canvas->getFramebuffer();
  g_fbInPsram = fb && esp_ptr_external_ram(fb);
  Serial.printf("ui: framebuffer at %p — %s\n", fb,
                g_fbInPsram ? "PSRAM" : "INTERNAL RAM (unexpected)");

  uiInitButtons();

#if SCREEN_TRANSITIONS
  // In PSRAM, like the canvas. Without it transitions quietly disable
  // themselves rather than failing the boot.
  g_snapshot = (uint16_t *)ps_malloc((size_t)SCREEN_W * SCREEN_H * 2);
  Serial.printf("ui: transition buffer %s\n", g_snapshot ? "ok" : "unavailable");
#endif

  return true;
}

static inline void uiFlush() {
  g_canvas->flush();
}


#endif  // BHASAGOTCHI_UI_H
