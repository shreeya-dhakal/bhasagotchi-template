#ifndef BHASAGOTCHI_POWER_H
#define BHASAGOTCHI_POWER_H

#include <Arduino.h>
#include "esp_sleep.h"
#include "esp_system.h"
#include "driver/rtc_io.h"
#include "driver/gpio.h"
#include "config.h"
#include "pet.h"

// =====================================================================
//  power.h — the slide switch as an on/off switch
//
//  Open (HIGH) puts the board into deep sleep: backlight off, stats
//  saved, everything down. Closing it again (LOW) wakes the chip through
//  ext0, which restarts from setup() — so waking looks like a fresh boot
//  and you get the welcome screen.
//
//  Note for stage 10: millis() restarts at zero after deep sleep, so
//  decay cannot be based on uptime alone. It will need a wall-clock
//  reference saved to NVS before sleeping.
// =====================================================================

static inline gpio_num_t powerGpio() {
  return (gpio_num_t)digitalPinToGPIONumber(PIN_SWITCH_POWER);
}

// Open contact = pulled high by the internal pull-up = off.
static inline bool powerSwitchIsOff() {
  return digitalRead(PIN_SWITCH_POWER) == HIGH;
}

static const char *wakeCauseName(esp_sleep_wakeup_cause_t c) {
  switch (c) {
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "UNDEFINED (not a deep-sleep exit)";
    case ESP_SLEEP_WAKEUP_EXT0:      return "EXT0 (our switch pin)";
    case ESP_SLEEP_WAKEUP_EXT1:      return "EXT1";
    case ESP_SLEEP_WAKEUP_TIMER:     return "TIMER";
    case ESP_SLEEP_WAKEUP_GPIO:      return "GPIO";
    case ESP_SLEEP_WAKEUP_UART:      return "UART";
    default:                         return "other";
  }
}

static const char *resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:   return "POWERON (fresh power, or USB re-enumeration)";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP (woke from sleep properly)";
    case ESP_RST_BROWNOUT:  return "BROWNOUT (supply collapsed)";
    case ESP_RST_SW:        return "SW (software restart)";
    case ESP_RST_PANIC:     return "PANIC (crash)";
    case ESP_RST_EXT:       return "EXT (reset pin)";
    case ESP_RST_WDT:       return "WDT";
    default:                return "other";
  }
}

// Kept so the welcome screen can show them, for diagnosing on battery or
// without a serial monitor attached.
// Set when a light-sleep "off" period ends. The main loop takes it and
// returns to the welcome screen, so switching on looks like switching on
// rather than resuming mid-thought.
static bool g_powerWoke = false;

static inline bool powerTakeWake() {
  if (!g_powerWoke) return false;
  g_powerWoke = false;
  return true;
}

static const char *g_resetName = "?";
static const char *g_wakeName   = "?";
static uint16_t    g_bootCount  = 0;   // survives light sleep, not a reset

static void powerBegin() {
  pinMode(PIN_SWITCH_POWER, INPUT_PULLUP);

  // A reset and a wake both land here and both draw the welcome screen,
  // so record which actually happened.
  g_resetName = resetReasonName(esp_reset_reason());
  g_wakeName  = wakeCauseName(esp_sleep_get_wakeup_cause());
  g_bootCount++;

  Serial.printf("power: reset reason = %s\n", g_resetName);
  Serial.printf("power: wake cause   = %s\n", g_wakeName);

  const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  const bool off = powerSwitchIsOff();

  Serial.printf("power: switch %s at boot%s\n",
                off ? "OFF" : "ON",
                cause == ESP_SLEEP_WAKEUP_EXT0 ? " (woken by the switch)" : "");

  // Woken by the switch, yet the switch still reads off: the pin is not
  // being held high through sleep, so it wakes on its own. Say so rather
  // than silently looping every POWER_BOOT_GRACE_MS.
  if (cause == ESP_SLEEP_WAKEUP_EXT0 && off) {
    Serial.println("power: WARNING — woken while the switch is still off. "
                   "The pin is floating rather than being pulled high.");
  }
}

#if POWER_USE_DEEP_SLEEP

static void powerSleep() {
  const gpio_num_t g = powerGpio();

  // Refuse to sleep while the wake condition is already true, or the chip
  // wakes the instant it sleeps.
  if (digitalRead(PIN_SWITCH_POWER) == LOW) {
    Serial.println("power: sleep aborted — switch reads ON");
    return;
  }

  Serial.println("power: switching off (deep sleep)");
  petSave();
  digitalWrite(PIN_LCD_BL, LOW);

  // Route the pad into the RTC domain BEFORE configuring the pull: a pull
  // set while the pad is in digital IO-MUX mode does not survive sleep,
  // and a floating pin reads low, which is the wake condition.
  rtc_gpio_init(g);
  rtc_gpio_set_direction(g, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(g);
  rtc_gpio_pullup_en(g);

  const uint32_t level = rtc_gpio_get_level(g);
  Serial.printf("power: rtc level before sleep = %lu%s\n",
                (unsigned long)level,
                level ? "" : "  <-- WRONG, will wake immediately");
  Serial.flush();

  if (level == 0) {
    Serial.println("power: sleep aborted — pull-up not holding the pin high");
    rtc_gpio_deinit(g);
    pinMode(PIN_SWITCH_POWER, INPUT_PULLUP);
    digitalWrite(PIN_LCD_BL, HIGH);
    return;
  }

  esp_sleep_enable_ext0_wakeup(g, 0);
  esp_deep_sleep_start();               // does not return
}

#else   // light sleep

// Blocks here for as long as the switch is off, so the device is "off"
// from the outside: screen dark, nothing drawn, nothing polled. Returning
// resumes the main loop exactly where it paused — no restart, no welcome
// screen, stats and millis() intact.
static void powerSleep() {
  if (digitalRead(PIN_SWITCH_POWER) == LOW) return;

  Serial.println("power: switching off (light sleep)");
  petSave();
  digitalWrite(PIN_LCD_BL, LOW);
  Serial.flush();

  const gpio_num_t g = powerGpio();
  gpio_wakeup_enable(g, GPIO_INTR_LOW_LEVEL);   // wake when it closes
  esp_sleep_enable_gpio_wakeup();

  // Anything else that wakes us — USB activity is the usual culprit —
  // just drops back into sleep rather than rebooting the device.
  uint32_t spurious = 0;
  while (powerSwitchIsOff()) {
    esp_light_sleep_start();
    if (powerSwitchIsOff()) spurious++;
  }

  gpio_wakeup_disable(g);
  digitalWrite(PIN_LCD_BL, HIGH);
  g_powerWoke = true;
  Serial.printf("power: switching on (%lu spurious wakes)\n",
                (unsigned long)spurious);
}

#endif  // POWER_USE_DEEP_SLEEP

static void powerPoll() {
  static uint32_t offSince = 0;

  // Always leave a window to flash, even if the switch boots in the off
  // position. See POWER_BOOT_GRACE_MS in config.h.
  if (millis() < POWER_BOOT_GRACE_MS) return;

  if (!powerSwitchIsOff()) {
    offSince = 0;
    return;
  }

  if (offSince == 0) {
    offSince = millis();
    return;
  }

  if (millis() - offSince >= POWER_OFF_HOLD_MS) powerSleep();
}

#endif  // BHASAGOTCHI_POWER_H
