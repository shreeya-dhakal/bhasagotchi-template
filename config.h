#ifndef BHASAGOTCHI_CONFIG_H
#define BHASAGOTCHI_CONFIG_H

#include <Arduino.h>

// =====================================================================
//  Bhasagotchi — pins, colors, tuning
//  Seeed XIAO ESP32S3 (8MB PSRAM)
//  Everything you need to match your wiring lives in this file.
// =====================================================================


// ---------------------------------------------------------------------
//  1. PINS  >>> FILL THESE IN BEFORE YOU FLASH <<<
//
//  All eight are -1 placeholders. Replace each -1 with the XIAO pin you
//  actually wired to, then set PINS_CONFIGURED to 1 to silence the
//  compile warning.
//
//  Use the D-names (D0..D10), not raw GPIO numbers — the core maps them.
//
//  XIAO ESP32S3 pin map, for reference:
//    D0 =GPIO1   D1 =GPIO2   D2 =GPIO3   D3 =GPIO4   D4 =GPIO5
//    D5 =GPIO6   D6 =GPIO43(TX)  D7 =GPIO44(RX)
//    D8 =GPIO7(SCK)  D9 =GPIO8(MISO)  D10=GPIO9(MOSI)
//
//  We need exactly 8 pins and D0..D7 are exactly what is left after SPI,
//  so there is no slack. Suggested assignment in the comments below —
//  wire it that way and you can just copy the values across.
// ---------------------------------------------------------------------

#define PINS_CONFIGURED 1   // <- set back to 0 if you rewire and want the guard again

// --- Display: SPI bus (fixed by the XIAO, do not change) ---
static const int8_t PIN_LCD_SCK  = D8;   // GPIO7  — hardware SPI clock
static const int8_t PIN_LCD_MOSI = D10;  // GPIO9  — hardware SPI data

// --- Display: control lines ---
static const int8_t PIN_LCD_CS   = D1;   // GPIO2
static const int8_t PIN_LCD_DC   = D3;   // GPIO4
// No reset pin. The panel's RST is tied to 3V3 through 10k instead, and
// Arduino_ST7789::tftInit() sends SWRESET over SPI whether or not a reset
// pin is given, so the panel still resets on a cold boot. That frees D0,
// the only ADC-capable pad that was not already doing a job, for the
// battery divider. -1 is GFX_NOT_DEFINED, which config.h cannot name
// because it does not include the display library.
static const int8_t PIN_LCD_RST  = -1;   // was D0 / GPIO1
static const int8_t PIN_LCD_BL   = D9;   // GPIO8  (the MISO pin, reused: this
                                         //         panel is write-only, so we
                                         //         never configure a MISO line)

// --- Buttons: active low, wired pin -> button -> GND, INPUT_PULLUP ---
// Diagonally opposite legs on the tactile switch, per the test sketch.
static const int8_t PIN_BTN_A    = D5;   // GPIO6   select / Menu
static const int8_t PIN_BTN_B    = D6;   // GPIO43  down / word bubble
static const int8_t PIN_BTN_C    = D7;   // GPIO44  up / About

// --- Slide switch: POWER.
//     Closed to GND (LOW) = on. Open (pulled high) = off, which puts the
//     board into deep sleep. GPIO3 is an RTC GPIO, so it can wake the chip
//     again when you slide it back.
//     It is also a strapping pin, but it only selects JTAG source, which is
//     irrelevant when flashing over USB. ---
static const int8_t PIN_SWITCH_POWER = D2;  // GPIO3

// --- Buzzer: PASSIVE buzzer on a 2N3904.
//     base -> 1k -> PIN_BUZZER, emitter -> GND, buzzer + -> 3V3 rail.
//     No oscillator of its own, so the firmware supplies the waveform
//     with tone(). The transistor inverts it, which is harmless — an
//     inverted square wave is still a square wave. ---
static const int8_t PIN_BUZZER   = D4;   // GPIO5

// From stage 1 on the pins are actually used, so a placeholder build is
// broken by definition. Fail at compile time rather than at 2am.
#if !PINS_CONFIGURED
#error "config.h: pins are still -1 placeholders. Wire the display, fill in the pin constants above, then set PINS_CONFIGURED to 1."
#endif


// ---------------------------------------------------------------------
//  1b. PSRAM GUARD
//  The canvas framebuffer lives in PSRAM, so a build without it is
//  broken. Arduino IDE 2 defaults Tools > PSRAM to "Disabled", which
//  used to produce a binary that compiled fine and then failed on the
//  board. Fail at compile time instead.
//
//  Fix: Tools > PSRAM > "OPI PSRAM"   (arduino-cli: PSRAM=opi)
//  Set REQUIRE_PSRAM to 0 only if you deliberately want a no-PSRAM build.
// ---------------------------------------------------------------------
#define REQUIRE_PSRAM 1

#if REQUIRE_PSRAM && !defined(BOARD_HAS_PSRAM)
#error "PSRAM is disabled in this build. Arduino IDE: Tools > PSRAM > OPI PSRAM. arduino-cli: add PSRAM=opi to the FQBN."
#endif


// ---------------------------------------------------------------------
//  2. DISPLAY PANEL
//  Waveshare 1.69" LCD, ST7789V2, 240x280 portrait.
//  This panel's visible area starts 20 rows down in controller memory.
// ---------------------------------------------------------------------
static const int16_t SCREEN_W   = 240;
static const int16_t SCREEN_H   = 280;
static const int16_t SCREEN_COL_OFFSET = 0;
static const int16_t SCREEN_ROW_OFFSET = 20;   // verify in stage 1
static const uint8_t SCREEN_ROTATION   = 0;

// The module has physically rounded corners: anything drawn into the
// extreme corners is hidden by the bezel. Keep UI content inside this
// inset. Confirmed on hardware in stage 1 with the calibration frame.
static const int16_t SAFE_INSET = 14;

// Breathing room between the safe-area edge and anything drawn near it.
// Without this, bottom-aligned text lands on the safe-area boundary.
static const int16_t UI_EDGE_PAD = 10;
static const uint32_t LCD_SPI_HZ       = 40000000UL;


// ---------------------------------------------------------------------
//  3. COLORS (RGB565)
//  The brand palette from the video reels, converted from the RGB values
//  in make_video_5.py so the device and the videos agree exactly.
// ---------------------------------------------------------------------
// Dark theme. The ivory ground is right on the panel and wrong on
// camera: it blows out under room light and the pet loses its edges
// against it. Set THEME_DARK to 0 for the original.
//
// Only these constants change. The pet sprites key out magenta and the
// label bitmaps are 1-bit masks drawn in a colour the firmware picks,
// so both composite onto either ground without being regenerated.
#define THEME_DARK 1

#if THEME_DARK

static const uint16_t COLOR_BG        = 0x10C6;  // #141A33 deep navy, graph paper
static const uint16_t COLOR_GRID      = 0x2149;  // #232B48 faint rule lines
static const uint16_t COLOR_TEXT      = 0xF79D;  // #F5F2E9 warm ivory, body text
static const uint16_t COLOR_TEXT_DIM  = 0x94F7;  // #959DBE secondary text
static const uint16_t COLOR_BRAND     = 0xFC4C;  // #FF8A65 coral, the wordmark
static const uint16_t COLOR_ACCENT    = 0xFB49;  // #FF6A4A tomato, lifted to carry on navy
static const uint16_t COLOR_PANEL     = 0x1908;  // #1C2342 card fill, a step above the ground
static const uint16_t COLOR_HILITE    = 0xFEA7;  // #FFD43B highlighter yellow
static const uint16_t COLOR_OUTLINE   = 0x0864;  // #0B0F20 wordmark outline, darker than the ground
static const int16_t  OUTLINE_WEIGHT  = 3;       // outline thickness in px

// Stat bars, in brand colours rather than traffic lights. The track is
// one step LIGHTER than the ground here, where on ivory it was darker -
// it also draws the pet's shadow, which on a dark ground reads as a
// pool of light rather than a dark ellipse.
static const uint16_t COLOR_BAR_TRACK = 0x298A;  // #2A3152
static const uint16_t COLOR_BAR_GOOD  = 0x5E4D;  // #5FC96A green
static const uint16_t COLOR_BAR_MID   = 0xFEA7;  // #FFD43B highlighter
static const uint16_t COLOR_BAR_LOW   = 0xFB49;  // #FF6A4A tomato

#else

static const uint16_t COLOR_BG        = 0xFFBD;  // #FAF7EE warm ivory, graph paper
static const uint16_t COLOR_GRID      = 0xEF3B;  // #E8E5DC faint rule lines
static const uint16_t COLOR_TEXT      = 0x1908;  // #1C2242 deep navy, body text
static const uint16_t COLOR_TEXT_DIM  = 0x5B10;  // #5C6280 secondary text
static const uint16_t COLOR_BRAND     = 0xFC4C;  // #FF8A65 coral, the wordmark
static const uint16_t COLOR_ACCENT    = 0xE245;  // #E64A2C tomato, subtitles
static const uint16_t COLOR_PANEL     = 0xFFFE;  // #FFFCF3 ivory card fill
static const uint16_t COLOR_HILITE    = 0xFEA7;  // #FFD43B highlighter yellow
static const uint16_t COLOR_OUTLINE   = 0x1908;  // wordmark outline, deep navy
static const int16_t  OUTLINE_WEIGHT  = 3;       // outline thickness in px

// Stat bars, in brand colours rather than traffic lights.
static const uint16_t COLOR_BAR_TRACK = 0xE71C;  // pale warm grey
static const uint16_t COLOR_BAR_GOOD  = 0x4D6A;  // #4CAF50 green
static const uint16_t COLOR_BAR_MID   = 0xFEA7;  // #FFD43B highlighter
static const uint16_t COLOR_BAR_LOW   = 0xE245;  // #E64A2C tomato

#endif

static const uint8_t  STAT_BAR_LOW    = 40;      // amber/red boundary

// How many stats must be at or below STAT_BAR_LOW before Home shows the
// "needs everything" idle rather than the single worst one.
static const uint8_t  NEED_MANY_COUNT = 2;


// ---------------------------------------------------------------------
//  4. BACKGROUND
//  Graph paper, matching the reels: faint dashed rules on warm ivory.
// ---------------------------------------------------------------------
static const int16_t  GRID_SPACING  = 24;   // px between rules
static const int16_t  GRID_DASH_ON  = 2;    // dash pattern, in pixels
static const int16_t  GRID_DASH_OFF = 4;


// ---------------------------------------------------------------------
//  5. TIMING
// ---------------------------------------------------------------------
static const uint16_t FRAME_INTERVAL_MS = 50;   // ~20 fps canvas flush

// Prints where each frame's milliseconds went, every two seconds. The
// loop polls buttons once per pass, so the longest pass is the worst
// input latency, which is the number that matters when a press feels
// late. Set to 0 once the answer is known.
#define FRAME_STATS 1

// Screens slide rather than snap. Short enough not to be in the way,
// long enough to show which direction you moved in.
#define SCREEN_TRANSITIONS 1
static const uint16_t TRANSITION_MS     = 160;

// The pet notices a button press: it stops, faces you and bobs. Costs
// no artwork and does more for attachment than any stat.
static const uint16_t ATTENTION_MS      = 900;
static const uint16_t BTN_DEBOUNCE_MS   = 25;
static const uint16_t WORD_BUBBLE_MS    = 3000; // Home word-of-the-moment dwell
static const uint16_t WELCOME_MS        = 3000; // boot splash before Home
static const uint16_t ACTION_IDLE_MS    = 1200; // Feed/Play/Care idle before the list
static const uint16_t ACTION_DONE_MS    = 2000; // how long the "done" animation holds

// How long each frame of a Feed/Play/Care action animation holds. These
// tell a small story - bowl, half eaten, sparkle, empty - and at the
// speed an idle loop wants, the story is over before you have read it.
static const uint16_t ACTION_FRAME_MS   = 420;

// How long the celebration overlay lasts when every stat crosses the
// happy threshold at once.
static const uint16_t CELEBRATE_MS      = 2600;
static const uint8_t  CELEBRATE_SPARKS  = 7;

// --- Churpi's speech (speech.h) --------------------------------------
// Spontaneous speech is on a random interval in
// [SPEAK_GAP_MIN_MS, SPEAK_GAP_MIN_MS + SPEAK_GAP_SPAN_MS). Long enough
// that a bubble is an event you look up for rather than part of the
// furniture, short enough that an idle minute on Home still teaches you
// something. Random, because a fixed beat is just slower wallpaper.
static const uint32_t SPEAK_GAP_MIN_MS  = 22000UL;
static const uint32_t SPEAK_GAP_SPAN_MS = 28000UL;   // so 22s to 50s

// Floor between any two bubbles, however they were triggered. Without it
// a B press followed by a due spontaneous line reads as a stutter.
static const uint16_t SPEAK_MIN_GAP_MS  = 6000;

// How long an event waits before it is said. A reaction that lands in
// the same frame as the screen arrives looks like a UI pop, not a
// thought, and it would also collide with the screen transition.
static const uint16_t SPEAK_SETTLE_MS   = 700;

// And how long it stays worth saying. Feeding, then browsing the list,
// then walking back to Home takes a while; three minutes later "mitho!"
// is a non-sequitur.
static const uint32_t SPEAK_ARM_MS      = 60000UL;

// A Feed item at or above this gain counts as a favourite, which is what
// earns "mitho!". Food gains run 8-25, so this is roughly the better
// half rather than a token few.
static const uint8_t  SPEAK_LIKES_GAIN  = 18;

// Learn: how many words are offered per visit. Must be <= WORD_COUNT.
static const uint8_t  LEARN_PICK_COUNT  = 5;

// Review: how many of the weakest words to offer at once. The list
// scrolls, so this is not a layout limit — it is a session limit. The
// whole backlog on one screen reads as a chore rather than a sitting.
static const uint8_t  LEARN_REVIEW_COUNT = 12;

// Reverse quiz: questions per run. A run has to end somewhere, or the
// only way out is the skip row on every single question.
static const uint8_t  LEARN_REVERSE_COUNT = 5;

// Recall. A word is tested once it has been shown this many times, and
// counts as learned after this many correct answers. Testing earlier
// than RECALL_AFTER_SEEN is guessing rather than remembering.
static const uint8_t  RECALL_AFTER_SEEN = 3;
static const uint8_t  RECALL_TO_KNOW    = 2;
static const uint8_t  QUIZ_CHOICES      = 3;
static const uint16_t QUIZ_RESULT_MS    = 1600;

// Daily goal. Three newly learned words is a few minutes of quizzing —
// small enough to finish in one sitting, big enough that a day you did
// nothing does not count. A goal you cannot miss is not a goal.
static const uint8_t  DAILY_GOAL_WORDS  = 3;

// How much elapsed time counts as a day. There is no RTC, so this is
// measured in millis() the device lived through: light sleep counts,
// time fully powered down does not. daily.h documents what that costs.
static const uint32_t DAY_LENGTH_MS     = 86400000UL;  // 24h

// The day clock changes every loop, so it is written far more lazily
// than the stats are — a power cut costs at most this much of the
// current day, and the day clock needs no finer resolution than that.
static const uint32_t DAILY_SAVE_INTERVAL_MS = 300000UL;  // 5min


// ---------------------------------------------------------------------
//  6. PET STATS
//  Decay rates only take effect in stage 10; stage 3 is a plain stub.
// ---------------------------------------------------------------------
static const uint8_t  STAT_MAX          = 100;
static const uint8_t  STAT_HAPPY_ABOVE  = 90;   // all three above this = happy
static const uint32_t DECAY_HUNGER_MS      = 90000UL;   // -1% every 90s
static const uint32_t DECAY_ENERGY_MS      = 120000UL;  // -1% every 2min
static const uint32_t DECAY_CLEANLINESS_MS = 150000UL;  // -1% every 2.5min
static const uint32_t NVS_SAVE_INTERVAL_MS = 60000UL;   // periodic save

// Pet pace, as a percentage applied to all three DECAY_*_MS above. One
// shared multiplier rather than three rate sets, so the stats always
// drain in the same proportion to each other and only the pressure
// changes. Larger = slower decay.
//
// A child wants a pet that forgives a day at school; an adult wants to
// be needed. Gentle is deliberately far out at 3x - at 100% a stat is
// gone in a couple of hours, which is a chore, not a companion. Indexed
// by PetPace in settings.h.
static const uint16_t kPacePercent[] = {300, 100, 60};

// An item cannot be used again until this has passed. Without it a stat
// goes 0 to 100 in four presses and nothing you choose matters.
static const uint32_t ITEM_COOLDOWN_MS     = 180000UL;  // 3 minutes

// A stat reaching zero makes the pet unwell. Decay stops while it is -
// otherwise it could be unrecoverable - but every stat has to be brought
// back above this before it is well again.
static const uint8_t  SICK_RECOVER         = 30;


// ---------------------------------------------------------------------
//  7. SPRITES
// ---------------------------------------------------------------------
// Frames are stored at source resolution in RGB565 and scaled by a whole
// number when drawn. Storing them pre-scaled would be 73KB a frame rather
// than 8KB, which is the only reason the firmware scales at all — it is an
// exact integer nearest-neighbour scale, so the result is identical.
static const int16_t SPRITE_SRC_W = 64;
static const int16_t SPRITE_SRC_H = 64;
static const int16_t SPRITE_SCALE = 3;

static const int16_t SPRITE_W = SPRITE_SRC_W * SPRITE_SCALE;   // 192
static const int16_t SPRITE_H = SPRITE_SRC_H * SPRITE_SCALE;   // 192

// RGB565 has no alpha, so one colour is reserved to mean "hole". Magenta
// is not in the palette of anything we draw.
static const uint16_t SPRITE_TRANSPARENT = 0xF81F;

// ---------------------------------------------------------------------
//  WANDERING
//  There is no walk cycle in the artwork, so "moving around" is the
//  sprite drifting sideways with a one-pixel bob, flipped to face the
//  way it is going. It reads as padding about; it is not a walk.
//  Set WANDER_ENABLED to 0 to pin the pet to the centre.
// ---------------------------------------------------------------------
#define WANDER_ENABLED 1
static const int16_t  WANDER_RANGE    = 22;    // px either side of centre
static const uint16_t WANDER_STEP_MS  = 70;    // ms per pixel moved
static const uint16_t WANDER_WALK_MIN = 1200;  // how long a stroll lasts
static const uint16_t WANDER_WALK_MAX = 3000;
static const uint16_t WANDER_REST_MIN = 900;   // and a pause between them
static const uint16_t WANDER_REST_MAX = 2600;
static const uint8_t  WANDER_BOB_PX   = 1;     // vertical bob while moving


// The mood tint is gone now that frames carry their own colours, so a
// neglected pet is shown dimmed instead. 0 keeps it always full colour.
#define PET_DIM_WHEN_LOW 0

// How bright a neglected pet is, as a percentage. Decay means the pet is
// below the threshold most of the time, so this wants to be a hint, not
// a punishment — 50 was far too dark to read the artwork through.
static const uint8_t PET_DIM_PERCENT = 100;


// ---------------------------------------------------------------------
//  8. BUZZER
//  Passive buzzer driven with tone(), which is non-blocking: it posts to
//  a queue serviced by its own task, so CHIRP_MS never stalls the loop.
//  Set BUZZER_ENABLED to 0 to silence the whole device in firmware.
//  There is no software mute: the slide switch is a power switch.
// ---------------------------------------------------------------------
#define BUZZER_ENABLED 1

// Also chirps on every button press while enabled, so the chain can be
// exercised without navigating anywhere. Set back to 0 when done.



// ---------------------------------------------------------------------
//  8b. POWER SWITCH
// ---------------------------------------------------------------------
// Sleep is inhibited for this long after boot, so there is always a
// window to flash even if the switch is sitting in the off position.
// Without it, a board that boots "off" would sleep before esptool could
// reach it. Recovery if that ever happens: hold BOOT while plugging in.
static const uint32_t POWER_BOOT_GRACE_MS = 5000;

// How long the switch must read "off" before we act on it.
static const uint16_t POWER_OFF_HOLD_MS   = 150;

// 0 = light sleep (default), 1 = deep sleep.
//
// Deep sleep uses far less current, but it exits by RESTARTING: the chip
// reruns setup(), so switching back on replays the welcome screen and
// millis() returns to zero. It is also unreliable with USB attached — the
// S3's USB-Serial-JTAG tends to reset the chip on sleep entry, which looks
// like the device switching itself straight back on.
//
// Light sleep resumes exactly where it left off: no restart, no welcome
// screen, state and millis() intact, and a spurious wake just falls back
// to sleep instead of rebooting. It draws more current, but with the
// backlight off that is still a large saving.
#define POWER_USE_DEEP_SLEEP 0
static const uint16_t CHIRP_FREQ_HZ = 2200;  // piezo elements peak around here

// Startup jingle. 0 boots silently.
#define STARTUP_MELODY 1
static const uint16_t NOTE_GAP_MS = 14;   // silence between notes, so repeated
                                          // pitches articulate instead of slurring
static const uint16_t CHIRP_MS      = 40;    // short. It is a chirp, not a beep.


// ---------------------------------------------------------------------
//  8c. VARIETY — tastes, random events, festivals
//  Every item used to be interchangeable apart from its number. These
//  three knobs are what make one choice different from another.
// ---------------------------------------------------------------------

// A favourite is worth seeking out and a disliked item is worth avoiding,
// so the two multipliers sit well apart. Below 100 for a dislike rather
// than zero: refusing outright would make a low stat unrecoverable if
// the cooldowns happened to leave only disliked items free.
static const uint8_t TASTE_LOVE_PERCENT    = 150;
static const uint8_t TASTE_DISLIKE_PERCENT = 40;

// Random events. One roll every EVENT_CHECK_MS at EVENT_CHANCE_PCT, then
// a quiet spell, which works out at something happening maybe twice an
// hour. Rare on purpose: an event you can predict is a mechanic, and the
// whole point of these is to be a surprise.
static const uint32_t EVENT_CHECK_MS   = 30000UL;
static const uint8_t  EVENT_CHANCE_PCT = 6;
static const uint32_t EVENT_MIN_GAP_MS = 240000UL;  // 4 min of calm after one

// An event that costs a stat will not fire if it would leave that stat
// below this. A mess is meant to be a small nuisance, not the thing that
// makes the pet unwell - that has to stay the player's own doing.
static const uint8_t  EVENT_FLOOR      = 15;

// Festivals. A feast day is generous, but not so generous that it is the
// only sensible time to play.
static const uint8_t  FESTIVAL_GAIN_PERCENT = 130;


// ---------------------------------------------------------------------
//  9. BUILD INFO (About screen)
// ---------------------------------------------------------------------
static const char OWNER_NAME[]      = "Friend";        // who the pet greets
// The pet's name is only the DEFAULT now: the owner picks one on first
// boot and it is kept in NVS (settings.h). Screens must read it through
// settingsPetName(), never this constant, or a renamed pet shows up
// under two names.
static const char PET_NAME[]        = "Pet";       // the pet itself
// ASCII, because this is drawn with the built-in 6x8 font and printed to
// serial. The displayed wordmark is the bitmap DEVA_TITLE, generated from
// "भाषाgotchi" in tools/devanagari.txt — Devanagari cannot be drawn from a
// C string on this hardware.
static const char PROJECT_NAME[]    = "Bhasagotchi";
static const char PROJECT_VERSION[] = "v0.1";

#endif  // BHASAGOTCHI_CONFIG_H
