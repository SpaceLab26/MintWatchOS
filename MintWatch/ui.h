#pragma once
// Public UI entry points (called from the main loop).
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void ui_init(void);
void ui_tick(void);               // call every ~50-100 ms, also while the screen is off
void ui_weather_updated(void);    // new weather arrived over BLE
void ui_go_home(void);            // jump back to the watch face
bool ui_alarm_active(void);       // timer alarm is ringing (keep screen on)
void ui_alarm_dismiss(void);

// Page indices (horizontal swipe order)
enum { PAGE_FACE = 0, PAGE_WEATHER, PAGE_STOPWATCH, PAGE_TIMER, PAGE_SETTINGS, PAGE_COUNT };
void ui_go_page(int page, bool anim);

#ifdef __cplusplus
}
#endif
