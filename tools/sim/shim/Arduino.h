// Host shim for the simulator. Just enough Arduino to compile the
// project's headers natively - no hardware, no timing.
#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>

#define PROGMEM
#define HIGH 1
#define LOW 0
#define INPUT_PULLUP 2
#define OUTPUT 1

// XIAO ESP32S3 pin names, so config.h compiles unchanged.
static const uint8_t D0=1, D1=2, D2=3, D3=4, D4=5, D5=6, D6=43, D7=44,
                     D8=7, D9=8, D10=9;

// Two hosts share this shim. The screen simulator steps time itself so
// renders are deterministic; the emulator runs on the wall clock and
// reads real keys. EMU_HOST picks which.
#ifdef EMU_HOST
uint32_t emuMillis();
void     emuDelay(uint32_t ms);
int      emuPinRead(int pin);
void     emuPinWrite(int pin, int level);
void     emuTone(int pin, unsigned freq, unsigned long dur);
void     emuSleepTick();
inline uint32_t millis() { return emuMillis(); }
inline void delay(uint32_t ms) { emuDelay(ms); }
#else
extern uint32_t g_simMillis;
inline uint32_t millis() { return g_simMillis; }
inline void delay(uint32_t) {}
#endif

// PSRAM is just the heap on the host.
inline void *ps_malloc(size_t n) { return malloc(n); }
inline bool  psramFound() { return true; }

inline void pinMode(int, int) {}
#ifdef EMU_HOST
inline void digitalWrite(int p, int v) { emuPinWrite(p, v); }
inline int  digitalRead(int p) { return emuPinRead(p); }
inline void tone(int p, unsigned f, unsigned long d = 0) { emuTone(p, f, d); }
#else
inline void digitalWrite(int, int) {}
inline int  digitalRead(int) { return HIGH; }
inline void tone(int, unsigned, unsigned long = 0) {}
#endif
inline int  digitalPinToGPIONumber(int p) { return p; }

struct SerialStub {
  void begin(unsigned) {}
  void setTxTimeoutMs(uint32_t) {}
#ifdef EMU_HOST
  // The device's own log, on the terminal. Half of "emulating the
  // setup" is seeing what it would have told you over serial.
  void flush() { fflush(stdout); }
  void println() { putchar('\n'); }
  void println(const char *s) { puts(s); }
  void print(const char *s) { fputs(s, stdout); }
  template <class... A> void printf(const char *f, A... a) { std::printf(f, a...); }
#else
  void flush() {}
  void println() {}
  void println(const char *s) { (void)s; }
  void print(const char *s) { (void)s; }
  template <class... A> void printf(const char *, A...) {}

// There is no ADC on the host, so battery.h takes its reading from
// batterySetMock() instead of D0. Defined here rather than in each
// host build, because "this is the shim" is exactly the condition.
#ifndef BATTERY_SENSE
#define BATTERY_SENSE 0
#endif

#endif
};
static SerialStub Serial;
