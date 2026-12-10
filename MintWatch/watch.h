#pragma once
// ESP32-side glue shared by the main sketch and the BLE link.
#include <stdint.h>

void watch_hw_init(void);          // PMU, RTC -> system clock, settings, audio
void watch_poll(void);             // buttons, battery, sleep handling
void watch_set_time(int64_t utc);  // system clock + RTC
void settings_load(void);
void settings_save(void);
void watch_chirp(void);
