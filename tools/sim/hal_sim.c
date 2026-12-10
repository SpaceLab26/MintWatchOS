// Desktop stand-in for the watch hardware (used only by the preview build).
#include "hal.h"
#include "app_state.h"
#include <string.h>

uint32_t sim_ms = 0;
int sim_battery = 82;
bool sim_charging = false, sim_ble = true;
int64_t sim_epoch = 1796573370;   // 2026-12-06 16:09:30 UTC

uint32_t hal_millis(void) { return sim_ms; }
bool hal_time_valid(void) { return true; }
int64_t hal_utc_now(void) { return sim_epoch + sim_ms / 1000; }
void hal_local_time(struct tm *out) {
    time_t t = (time_t)(hal_utc_now() + g_settings.tz_offset_s);
    gmtime_r(&t, out);
}
int hal_battery_pct(void) { return sim_battery; }
bool hal_is_charging(void) { return sim_charging; }
bool hal_ble_connected(void) { return sim_ble; }
const char *hal_device_name(void) { return "MintWatch-3F2A"; }
void hal_set_brightness(uint8_t pct) { (void)pct; }
void hal_settings_changed(void) {}
void hal_alarm_sound(bool on) { (void)on; }
void hal_wake_screen(void) {}
