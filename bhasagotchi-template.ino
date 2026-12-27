// =====================================================================
//  Bhasagotchi — a Nepali-language tamagotchi
//  Seeed XIAO ESP32S3 + Waveshare 1.69" ST7789V2 240x280
//
//  Stage 10: real stats — millis() decay and NVS persistence, all of it
//  inside pet.h.
// =====================================================================

#include "config.h"
#include "settings.h"
#include "pet.h"
#include "buzzer.h"
#include "power.h"
#include "words.h"
#include "progress.h"
#include "daily.h"
#include "speech.h"
#include "events.h"
#include "festival.h"
#include "animations.h"
#include "ui.h"
#include "screen_welcome.h"
#include "screen_home.h"
#include "screen_menu.h"
#include "screen_feed.h"
#include "tutorial.h"
#include "screen_play.h"
#include "screen_care.h"
#include "screen_learn.h"
#include "screen_progress.h"
#include "screen_health.h"
#include "screen_about.h"
#include "screen_settings.h"

static bool   g_ready  = false;
static Screen g_screen = SCR_WELCOME;

// Screens do their own setup on entry rather than in a constructor, so a
// screen can be re-entered cleanly from anywhere.
// Menu and its children feel like going "in"; anything returning to Home
// feels like coming "out". The slide direction follows that.
static int8_t screenDirection(Screen from, Screen to) {
  if (to == SCR_HOME) return -1;
  if (from == SCR_HOME) return 1;
  return (to == SCR_MENU) ? -1 : 1;
}

static void enterScreen(Screen s) {
  uiTransitionBegin(screenDirection(g_screen, s));
  g_screen = s;
  switch (s) {
    case SCR_WELCOME: welcomeEnter(); break;
    case SCR_HOME:    homeEnter();    break;
    case SCR_MENU:    menuEnter();    break;
    case SCR_ABOUT:   aboutEnter();   break;
    case SCR_SETTINGS: settingsEnter(); break;
    case SCR_FEED:    feedEnter();    break;
    case SCR_PLAY:    playEnter();    break;
    case SCR_CARE:    careEnter();    break;
    case SCR_LEARN:   learnEnter();   break;
    case SCR_PROGRESS: progressEnter(); break;
    default: break;
  }
  Serial.printf("screen -> %u\n", (unsigned)s);
}

void setup() {
  Serial.begin(115200);

  // Never block on a serial write. This is native USB CDC, and the
  // core's default is to wait up to 100ms for the host to drain the
  // buffer - retried, so one printf can stall for far longer. With no
  // monitor attached, which is every time this runs on its own, the
  // "btn A" line in uiPollButtons() made every press feel late. Zero
  // means drop the text instead of waiting for a reader that is not
  // there.
  Serial.setTxTimeoutMs(0);

  delay(300);  // let USB CDC enumerate before the first print

  Serial.println();
  Serial.printf("%s %s — stage 10\n", PROJECT_NAME, PROJECT_VERSION);

  // First, because pet.h asks it for the decay pace and buzzer.h asks it
  // whether it is allowed to make a sound.
  settingsBegin();
  petBegin();
  progressBegin();
  dailyBegin();      // after progressBegin(): it snapshots what is known
  eventsBegin();
  tutorialBegin();
  buzzerBegin();
  powerBegin();
  g_ready = uiBegin();
  Serial.println(g_ready ? "ui: ready" : "ui: FAILED");

  enterScreen(SCR_WELCOME);

#if STARTUP_MELODY
  melodyStart(MELODY_STARTUP, MELODY_STARTUP_LEN);
#endif
}

static Screen updateCurrent() {
  switch (g_screen) {
    case SCR_WELCOME: return welcomeUpdate();
    case SCR_HOME:    return homeUpdate();
    case SCR_MENU:    return menuUpdate();
    case SCR_FEED:    return feedUpdate();
    case SCR_PLAY:    return playUpdate();
    case SCR_CARE:    return careUpdate();
    case SCR_LEARN:   return learnUpdate();
    case SCR_PROGRESS: return progressUpdate();
    case SCR_HEALTH:  return healthUpdate();
    case SCR_ABOUT:   return aboutUpdate();
    case SCR_SETTINGS: return settingsUpdate();
    default:          return SCR_HOME;   // unbuilt screens fall back
  }
}

static void drawCurrent() {
  switch (g_screen) {
    case SCR_WELCOME: welcomeDraw(); break;
    case SCR_HOME:    homeDraw();    break;
    case SCR_MENU:    menuDraw();    break;
    case SCR_FEED:    feedDraw();    break;
    case SCR_PLAY:    playDraw();    break;
    case SCR_CARE:    careDraw();    break;
    case SCR_LEARN:   learnDraw();   break;
    case SCR_PROGRESS: progressDraw(); break;
    case SCR_HEALTH:  healthDraw();  break;
    case SCR_ABOUT:   aboutDraw();   break;
    case SCR_SETTINGS: settingsDraw(); break;
    default: break;
  }
}

void loop() {
  if (!g_ready) return;

  // Polled every loop, not per frame — debouncing needs the resolution.
  uiPollButtons();
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    if (g_btn[i].event) { uiAttention(); break; }
  }
  melodyUpdate();
  powerPoll();

  // Coming back from "off" starts at the welcome screen. Stale button
  // events are dropped first, or a press held across the wake would skip
  // straight past it.
  if (powerTakeWake()) {
    uiTakeAnyPress();
    speechGreetAgain();   // it reads as a fresh boot, so Churpi says hello
    enterScreen(SCR_WELCOME);
#if STARTUP_MELODY
    // Light sleep resumes here rather than re-running setup(), so the
    // jingle has to be restarted explicitly or switching on is silent.
    melodyStart(MELODY_STARTUP, MELODY_STARTUP_LEN);
#endif
  }
  petTick();
  progressTick();
  dailyTick();

  // Today's goal gets the same overlay and jingle as the stats crossing
  // over. Latched inside daily.h, so it fires once a day, wherever you
  // happened to be standing when the third word landed.
  if (dailyTakeGoalJustMet()) {
    uiCelebrate();
    melodyStart(MELODY(MELODY_CELEBRATE));
  }

  // Test hook. Whichever button went down first may already have moved us
  // off Home, so come back — Home is where the change is visible.
  // Crossing into "all three happy" is the game's only win condition.
  // Detected here rather than in a screen, so it fires wherever you
  // happened to be when it tipped over.
  static bool wasContent = false;
  const bool nowContent = petIsContent();
  if (nowContent && !wasContent) {
    uiCelebrate();
    melodyStart(MELODY(MELODY_CELEBRATE));
    Serial.println("pet: all stats happy");
  }
  wasContent = nowContent;

  // The tutorial watches what actually happens rather than driving it,
  // so the screens below know nothing about it.
  tutorialObserve(g_screen, g_screen == SCR_FEED && g_feed.phase == PHASE_ACTION);

  const Screen next = updateCurrent();
  if (next != g_screen) enterScreen(next);

  static uint32_t lastFrame = 0;
  const uint32_t now = millis();

#if FRAME_STATS
  // Measured around everything, because a press is only seen at the top
  // of a pass: however long the slowest pass takes is how late a button
  // can feel.
  static uint32_t passStart = 0, worstPass = 0;
  if (passStart) {
    const uint32_t pass = now - passStart;
    if (pass > worstPass) worstPass = pass;
  }
  passStart = now;
#endif

  if (now - lastFrame < FRAME_INTERVAL_MS) return;
  lastFrame = now;

  drawCurrent();
  tutorialDraw(g_screen);
  uiTransitionDraw();

#if FRAME_STATS
  const uint32_t afterDraw = millis();
#endif

  uiFlush();

#if FRAME_STATS
  static uint32_t drawMs = 0, flushMs = 0, frames = 0, lastReport = 0;
  drawMs  += afterDraw - now;
  flushMs += millis() - afterDraw;
  frames++;
  if (millis() - lastReport >= 2000) {
    Serial.printf("frame: draw %lums  flush %lums  %lu fps  worst pass %lums\n",
                  (unsigned long)(drawMs / frames),
                  (unsigned long)(flushMs / frames),
                  (unsigned long)(frames * 1000 /
                                  (millis() - lastReport ? millis() - lastReport : 1)),
                  (unsigned long)worstPass);
    drawMs = flushMs = frames = 0;
    worstPass = 0;
    lastReport = millis();
  }
#endif
}
