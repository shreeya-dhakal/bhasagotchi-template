#pragma once
typedef int gpio_num_t;
typedef enum { ESP_SLEEP_WAKEUP_UNDEFINED, ESP_SLEEP_WAKEUP_ALL, ESP_SLEEP_WAKEUP_EXT0,
               ESP_SLEEP_WAKEUP_EXT1, ESP_SLEEP_WAKEUP_TIMER, ESP_SLEEP_WAKEUP_TOUCHPAD,
               ESP_SLEEP_WAKEUP_ULP, ESP_SLEEP_WAKEUP_GPIO, ESP_SLEEP_WAKEUP_UART
             } esp_sleep_wakeup_cause_t;
inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() { return ESP_SLEEP_WAKEUP_UNDEFINED; }
inline int esp_sleep_enable_ext0_wakeup(gpio_num_t, int) { return 0; }
inline int esp_sleep_enable_gpio_wakeup() { return 0; }
inline void esp_deep_sleep_start() {}
#ifdef EMU_HOST
// power.h sleeps in a loop until the switch closes again, so this has
// to keep the window alive or the emulator would freeze "off" forever.
void emuSleepTick();
inline int esp_light_sleep_start() { emuSleepTick(); return 0; }
#else
inline int esp_light_sleep_start() { return 0; }
#endif
