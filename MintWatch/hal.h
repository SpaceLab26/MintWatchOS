#pragma once
// Hardware abstraction used by the UI. Implemented by hal_esp32.cpp on the
// watch and by tools/sim/hal_sim.c for the desktop preview build.
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t hal_millis(void);
bool hal_time_valid(void);
int64_t hal_utc_now(void);              // seconds since epoch, UTC
void hal_local_time(struct tm *out);    // broken-down local time

int hal_battery_pct(void);              // -1 if unknown / no battery
bool hal_is_charging(void);
bool hal_ble_connected(void);
const char *hal_device_name(void);

void hal_set_brightness(uint8_t pct);   // applies immediately
void hal_settings_changed(void);        // persist g_settings
void hal_alarm_sound(bool on);          // repeating alarm beeps
void hal_wake_screen(void);             // turn display on / reset idle timer

#ifdef __cplusplus
}
#endif
