// =====================================================================
//  emu.cpp — the whole device, on a Mac
//
//  Not a mock-up and not a screen renderer: this compiles the actual
//  firmware — bhasagotchi.ino, its setup() and its loop() — against the
//  host shim, and drives it on the wall clock with real key presses.
//  Every screen, the stat decay, the animations, the speech schedule,
//  the random events, NVS, the power switch and the buzzer all behave
//  as they do on the panel, because it is the same code.
//
//  What is real here that the screen simulator (tools/sim) fakes:
//
//      time        wall clock, so decay and animation run at speed
//      buttons     keys, debounced by the firmware's own logic
//      the switch  toggles, and light sleep really blocks
//      NVS         files under tools/emu/nvs, so the pet persists
//      serial      the device's own log, on your terminal
//      the buzzer  square waves through the sound card
//
//  What is still not real: SPI timing, so it runs smoother than the
//  panel does; PSRAM is just the heap; and the battery does not exist.
//
//      ./tools/emu/run.sh
//
//  Keys
//      A / left     button A      select, menu
//      B / down     button B      down, say a word
//      C / up       button C      up, about
//      W            word browser: jump to the Learn card and step
//                   through all 100 with [ and ], for checking the
//                   spellings and the phonetics without navigating
//      P            the slide switch — hold it off and it light-sleeps
//      F            fast-forward: 60x, to watch the stats decay
//      S            save a screenshot to tools/emu/shot.ppm
//      Q / Esc      quit
// =====================================================================
#include <SDL.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define EMU_HOST 1

// ---------------------------------------------------------------- state
static bool     g_btnA = false, g_btnB = false, g_btnC = false;
static bool     g_switchOn = true;      // the slide switch, closed = on
static uint32_t g_speed = 1;            // 60 while fast-forwarding
static uint64_t g_startMs = 0;
static uint64_t g_virtual = 0;          // ms of emulated time elapsed
static uint64_t g_lastReal = 0;

static SDL_Window   *g_win = nullptr;
static SDL_Renderer *g_ren = nullptr;
static SDL_Texture  *g_tex = nullptr;
static bool          g_quit = false;
static bool          g_backlight = true;

static bool     g_browsing = false;
static int      g_browseIdx = 0;

static SDL_AudioDeviceID g_audio = 0;
static volatile unsigned g_toneHz = 0;
static volatile uint64_t g_toneUntil = 0;

static const int SCALE = 3;

static void pumpEvents();

// ---------------------------------------------------------------- hooks
// These are what the shim calls. Declared in tools/sim/shim/Arduino.h.
uint32_t emuMillis() {
  const uint64_t now = SDL_GetTicks64();
  g_virtual += (now - g_lastReal) * g_speed;
  g_lastReal = now;
  return (uint32_t)g_virtual;
}

void emuDelay(uint32_t ms) {
  const uint64_t until = SDL_GetTicks64() + ms;
  while (SDL_GetTicks64() < until && !g_quit) {
    pumpEvents();
    SDL_Delay(1);
  }
}

int emuPinRead(int pin) {
  // Buttons are wired pin -> switch -> GND with a pull-up, so pressed
  // reads LOW. The slide switch is the same: closed (on) is LOW.
  switch (pin) {
    case 6:  return g_btnA ? 0 : 1;        // D5
    case 43: return g_btnB ? 0 : 1;        // D6
    case 44: return g_btnC ? 0 : 1;        // D7
    case 3:  return g_switchOn ? 0 : 1;    // D2, the slide switch
    default: return 1;
  }
}

void emuPinWrite(int pin, int level) {
  if (pin == 8) g_backlight = (level != 0);   // D9, the backlight
}

void emuTone(int, unsigned freq, unsigned long dur) {
  g_toneHz = freq;
  g_toneUntil = SDL_GetTicks64() + (dur ? dur : 40);
}

// power.h spins here while the switch is off. Keep the window alive,
// or the emulator would freeze the moment you switch it off.
void emuSleepTick() {
  pumpEvents();
  SDL_Delay(10);
}

// ------------------------------------------------------- the firmware
// Included after the hooks so the shim's inline wrappers can see them.
#include "../../bhasagotchi.ino"

// ---------------------------------------------------- the word browser
// Reaches into the Learn screen's own state rather than reimplementing
// the card, so what you see is exactly what the device draws.
static void browseTo(int idx) {
  if (idx < 0) idx = WORD_COUNT - 1;
  if (idx >= WORD_COUNT) idx = 0;
  g_browseIdx = idx;

  for (uint8_t i = 0; i < WORD_COUNT; i++) g_learnPick[i] = i;
  g_learnCount = WORD_COUNT;
  g_learnShown = (uint8_t)idx;
  g_learnMode  = LEARN_BROWSE;
  g_learnTitle = "Browse";
  g_learnPhase = LEARN_DETAIL;
  g_screen     = SCR_LEARN;

  const Word &w = WORDS[idx];
  printf("[emu] %3d/%d  %-14s %-22s %s\n", idx + 1, WORD_COUNT, w.word,
         w.say ? w.say : "(no phonetic)", w.meaning);
}

// ---------------------------------------------------------------- audio
static void audioCb(void *, Uint8 *stream, int len) {
  static double phase = 0.0;
  float *out = (float *)stream;
  const int n = len / (int)sizeof(float);
  const unsigned hz = (SDL_GetTicks64() < g_toneUntil) ? g_toneHz : 0;
  if (!hz) {
    SDL_memset(stream, 0, len);
    phase = 0.0;
    return;
  }
  const double step = 2.0 * M_PI * hz / 44100.0;
  for (int i = 0; i < n; i++) {
    out[i] = (float)(0.08 * (sin(phase) > 0 ? 1.0 : -1.0));  // square, quiet
    phase += step;
  }
}

// ---------------------------------------------------------------- input
static void screenshot(const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f || !g_canvas) return;
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  const uint16_t *fb = g_canvas->getFramebuffer();
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    const uint16_t p = fb[i];
    unsigned char rgb[3] = {(unsigned char)(((p >> 11) & 0x1F) * 255 / 31),
                            (unsigned char)(((p >> 5) & 0x3F) * 255 / 63),
                            (unsigned char)((p & 0x1F) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("[emu] wrote %s\n", path);
}

static void pumpEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_QUIT) { g_quit = true; return; }
    if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
    const bool down = (e.type == SDL_KEYDOWN);
    switch (e.key.keysym.sym) {
      case SDLK_a: case SDLK_LEFT:  g_btnA = down; break;
      case SDLK_b: case SDLK_DOWN:  g_btnB = down; break;
      case SDLK_c: case SDLK_UP:    g_btnC = down; break;
      case SDLK_f: g_speed = down ? 60 : 1; break;
      case SDLK_p:
        if (down && !e.key.repeat) {
          g_switchOn = !g_switchOn;
          printf("[emu] slide switch %s\n", g_switchOn ? "ON" : "OFF");
        }
        break;
      case SDLK_s:
        if (down && !e.key.repeat) screenshot("tools/emu/shot.ppm");
        break;
      case SDLK_w:
        if (down && !e.key.repeat) { g_browsing = true; browseTo(g_browseIdx); }
        break;
      case SDLK_LEFTBRACKET:
        if (down && g_browsing) browseTo(g_browseIdx - 1);
        break;
      case SDLK_RIGHTBRACKET:
        if (down && g_browsing) browseTo(g_browseIdx + 1);
        break;
      case SDLK_q: case SDLK_ESCAPE: g_quit = true; break;
      default: break;
    }
  }
}

// ---------------------------------------------------------------- frame
static void present() {
  if (!g_canvas) return;
  const uint16_t *fb = g_canvas->getFramebuffer();
  uint32_t px[SCREEN_W * SCREEN_H];
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    const uint16_t p = fb[i];
    uint32_t r = ((p >> 11) & 0x1F) * 255 / 31;
    uint32_t g = ((p >> 5) & 0x3F) * 255 / 63;
    uint32_t b = (p & 0x1F) * 255 / 31;
    if (!g_backlight) { r /= 12; g /= 12; b /= 12; }   // the panel, dark
    px[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
  }
  SDL_UpdateTexture(g_tex, nullptr, px, SCREEN_W * (int)sizeof(uint32_t));
  SDL_RenderClear(g_ren);
  SDL_RenderCopy(g_ren, g_tex, nullptr, nullptr);
  SDL_RenderPresent(g_ren);
}

int main(int argc, char **argv) {
  // --frames N runs headless-ish for N frames and exits, so the build
  // can be checked without a window sitting open forever.
  long frameLimit = 0, startWord = -1;
  for (int i = 1; i < argc - 1; i++) {
    if (!strcmp(argv[i], "--frames")) frameLimit = atol(argv[i + 1]);
    if (!strcmp(argv[i], "--browse")) startWord = atol(argv[i + 1]);
  }

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
    return 1;
  }
  g_win = SDL_CreateWindow("bhasagotchi", SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, SCREEN_W * SCALE,
                           SCREEN_H * SCALE, SDL_WINDOW_SHOWN);
  g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
  g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);

  SDL_AudioSpec want{};
  want.freq = 44100;
  want.format = AUDIO_F32SYS;
  want.channels = 1;
  want.samples = 512;
  want.callback = audioCb;
  g_audio = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
  if (g_audio) SDL_PauseAudioDevice(g_audio, 0);

  g_lastReal = SDL_GetTicks64();
  g_startMs = g_lastReal;

  printf("[emu] A/B/C = buttons, P = slide switch, F = 60x, "
         "S = screenshot, Q = quit\n");
  setup();
  if (startWord >= 0) { g_browsing = true; browseTo((int)startWord); }

  long frames = 0;
  while (!g_quit) {
    pumpEvents();
    if (g_browsing) {
      // Hold the card: let the firmware draw but not navigate, so [ and
      // ] are the only things that move.
      g_learnPhase = LEARN_DETAIL;
      g_screen     = SCR_LEARN;
      g_learnShown = (uint8_t)g_browseIdx;
    }
    loop();            // the firmware's own loop, paced by its own timer
    present();
    SDL_Delay(1);
    if (frameLimit && ++frames >= frameLimit) { screenshot("tools/emu/shot.ppm"); break; }
  }

  if (g_audio) SDL_CloseAudioDevice(g_audio);
  SDL_DestroyTexture(g_tex);
  SDL_DestroyRenderer(g_ren);
  SDL_DestroyWindow(g_win);
  SDL_Quit();
  return 0;
}
