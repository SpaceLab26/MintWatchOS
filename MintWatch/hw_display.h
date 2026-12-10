#pragma once
#include <stdint.h>
#include <stdbool.h>

bool display_init(void);              // panel + touch + LVGL
void display_set_brightness(uint8_t pct);
void display_sleep(void);             // panel off, touch keeps watching
void display_wake(void);
bool display_is_on(void);
bool touch_is_pressed(void);          // raw check, used to wake from sleep
void touch_block_until_release(void); // swallow the touch that woke us
uint32_t display_flush_count(void);       // diagnostics
