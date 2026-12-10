// Hardware implementation of hal.h + power management for the watch.
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <sys/time.h>
#include <esp_mac.h>
#include <lvgl.h>
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include "config.h"
#include "hal.h"
#include "app_state.h"
#include "watch.h"
#include "ui.h"
#include "ble_link.h"
#include "hw_display.h"
#include "hw_rtc.h"
#include "hw_audio.h"

static XPowersPMU s_pmu;
static bool s_pmu_ok = false;
static Preferences s_prefs;
static bool s_time_valid = false;
static int s_battery = -1;
static bool s_charging = false;
static char s_name[24];

// ------------------------------------------------------------- hal.h
uint32_t hal_millis(void) { return millis(); }
bool hal_time_valid(void) { return s_time_valid; }

int64_t hal_utc_now(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec;
}

void hal_local_time(struct tm *out) {
    time_t t = (time_t)(hal_utc_now() + g_settings.tz_offset_s);
    gmtime_r(&t, out);
}

int hal_battery_pct(void) { return s_battery; }
bool hal_is_charging(void) { return s_charging; }
bool hal_ble_connected(void) { return ble_is_connected(); }
const char *hal_device_name(void) { return s_name; }
void hal_set_brightness(uint8_t pct) { display_set_brightness(pct); }
void hal_settings_changed(void) { settings_save(); }
void hal_alarm_sound(bool on) { audio_alarm(on); }

void hal_wake_screen(void) {
    if (!display_is_on()) {
        setCpuFrequencyMhz(240);
        display_wake();
    }
    lv_display_trigger_activity(NULL);
}

// ------------------------------------------------------------- settings
void settings_load(void) {
    settings_defaults(&g_settings);
    s_prefs.begin("mintos", true);
    g_settings.brightness = s_prefs.getUChar("bright", g_settings.brightness);
    g_settings.timeout_s = s_prefs.getUShort("tmo", g_settings.timeout_s);
    g_settings.use24h = s_prefs.getBool("h24", g_settings.use24h);
    g_settings.sound = s_prefs.getBool("snd", g_settings.sound);
    g_settings.tz_offset_s = s_prefs.getInt("tz", g_settings.tz_offset_s);
    s_prefs.end();
}

void settings_save(void) {
    s_prefs.begin("mintos", false);
    s_prefs.putUChar("bright", g_settings.brightness);
    s_prefs.putUShort("tmo", g_settings.timeout_s);
    s_prefs.putBool("h24", g_settings.use24h);
    s_prefs.putBool("snd", g_settings.sound);
    s_prefs.putInt("tz", g_settings.tz_offset_s);
    s_prefs.end();
}

// ------------------------------------------------------------- time
static void set_system_clock(int64_t utc) {
    struct timeval tv = {(time_t)utc, 0};
    settimeofday(&tv, NULL);
}

void watch_set_time(int64_t utc) {
    set_system_clock(utc);
    rtc_write_utc(utc);
    s_time_valid = true;
}

void watch_chirp(void) { audio_chirp(); }

// ------------------------------------------------------------- power
static void read_battery(void) {
    if (!s_pmu_ok) return;
    s_charging = s_pmu.isCharging();
    s_battery = s_pmu.isBatteryConnect() ? s_pmu.getBatteryPercent() : -1;
    if (s_battery > 100) s_battery = 100;
}

void watch_hw_init(void) {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(s_name, sizeof s_name, MINT_DEVICE_PREFIX "-%02X%02X", mac[4], mac[5]);

    settings_load();
    Serial.println("[hw] settings ok, pmu...");

    s_pmu_ok = s_pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
    if (s_pmu_ok) {
        s_pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
        s_pmu.clearIrqStatus();
        s_pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);
        s_pmu.enableBattDetection();
        s_pmu.enableBattVoltageMeasure();
        s_pmu.enableVbusVoltageMeasure();
        s_pmu.enableSystemVoltageMeasure();
        s_pmu.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
        read_battery();
    } else {
        Serial.println("[pmu] AXP2101 not found");
    }

    Serial.println("[hw] rtc...");
    // System clock runs in UTC; the UI applies the phone's offset itself.
    setenv("TZ", "UTC0", 1);
    tzset();
    int64_t utc;
    if (rtc_read_utc(&utc)) {
        set_system_clock(utc);
        s_time_valid = true;
    } else {
        set_system_clock(utc_from_civil(2026, 1, 1, 12, 0, 0));
        Serial.println("[rtc] time not set - waiting for phone sync");
    }

    pinMode(BTN_BOOT, INPUT_PULLUP);
    Serial.println("[hw] audio...");
    if (!audio_init()) Serial.println("[audio] init failed (continuing without sound)");
    Serial.println("[hw] done");
}

// Short PWR press toggles the screen; BOOT goes home (or dismisses the alarm).
void watch_poll(void) {
    uint32_t now = millis();

    static uint32_t last_bat;
    if (now - last_bat > 5000) {
        last_bat = now;
        int pb = s_battery; bool pc = s_charging;
        read_battery();
        if (pb != s_battery || pc != s_charging) ble_publish_status(s_battery, s_charging);
    }

    bool pwr_short = false;
    static uint32_t last_irq;
    if (s_pmu_ok && now - last_irq > 50) {
        last_irq = now;
        s_pmu.getIrqStatus();
        pwr_short = s_pmu.isPekeyShortPressIrq();
        s_pmu.clearIrqStatus();
    }

    static bool boot_prev = false;
    bool boot_now = digitalRead(BTN_BOOT) == LOW;
    bool boot_press = boot_now && !boot_prev;
    boot_prev = boot_now;

    if (display_is_on()) {
        if (boot_press) {
            if (ui_alarm_active()) ui_alarm_dismiss();
            else ui_go_home();
            lv_display_trigger_activity(NULL);
        }
        bool idle = lv_display_get_inactive_time(NULL) > (uint32_t)g_settings.timeout_s * 1000;
        if (pwr_short && ui_alarm_active()) { ui_alarm_dismiss(); pwr_short = false; }
        if (pwr_short || (idle && !ui_alarm_active())) {
            display_sleep();
            setCpuFrequencyMhz(80);
        }
    } else {
        if (pwr_short || boot_press) {
            hal_wake_screen();
        } else if (touch_is_pressed()) {
            touch_block_until_release();  // the waking tap must not press a button
            hal_wake_screen();
        }
    }
}
