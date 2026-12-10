/*
 * MintOS — a clean, mint-on-black smartwatch firmware for the
 * Waveshare ESP32-S3-Touch-AMOLED-2.06.
 *
 * Pages (swipe left/right): Watch face · Weather · Stopwatch · Timer · Settings
 * Time and weather are pushed from an iPhone over Bluetooth LE (see /companion).
 *
 * Buttons: PWR (short) = screen on/off · BOOT = back to watch face / stop alarm
 */
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include "config.h"
#include "watch.h"
#include "app_state.h"
#include "hal.h"
#include "ui.h"
#include "ble_link.h"
#include "hw_display.h"

void setup() {
    Serial.begin(115200);
    // Native USB serial drops on reset; wait (max 5 s) for the monitor to reconnect
    while (!Serial && millis() < 5000) delay(10);
    delay(200);
    Serial.println("\nMintOS " MINT_FW_VERSION);
    Serial.printf("[boot] heap %u, psram %u\n", ESP.getFreeHeap(), ESP.getPsramSize());

    Wire.begin(IIC_SDA, IIC_SCL);
    Wire.setClock(400000);

    // Display first (same order as Waveshare's examples) so the panel is
    // cleared to black even if a later subsystem fails.
    Serial.println("[boot] display...");
    if (!display_init()) {
        Serial.println("[boot] DISPLAY INIT FAILED - halting");
        for (;;) { delay(1000); Serial.println("[boot] display init failed"); }
    }
    Serial.println("[boot] display ok");

    Serial.println("[boot] hardware...");
    watch_hw_init();            // settings, PMU, RTC, audio
    display_set_brightness(g_settings.brightness);

    Serial.println("[boot] ui...");
    ui_init();
    lv_timer_handler();         // draw the first frame right away
    Serial.println("[boot] ble...");
    ble_init(hal_device_name());
    Serial.printf("[boot] done. Advertising as %s, heap %u\n", hal_device_name(), ESP.getFreeHeap());
}

void loop() {
    static uint32_t last_ui;
    uint32_t now = millis();

    ble_poll();
    watch_poll();

    static uint32_t last_status;
    if (now - last_status >= 5000) {   // heartbeat for debugging over USB
        last_status = now;
        Serial.printf("[status] up %lus | screen %s | lvgl flushes %lu | heap %u | battery %d%%%s | ble %s\n",
                      (unsigned long)(now / 1000), display_is_on() ? "on" : "off",
                      (unsigned long)display_flush_count(), ESP.getFreeHeap(), hal_battery_pct(),
                      hal_is_charging() ? " (charging)" : "", hal_ble_connected() ? "connected" : "advertising");
    }

    if (now - last_ui >= 50) {  // clock / stopwatch / timer bookkeeping
        last_ui = now;
        ui_tick();
    }

    if (display_is_on()) {
        uint32_t wait = lv_timer_handler();
        delay(wait > 5 ? 5 : (wait ? wait : 1));
    } else {
        delay(40);              // screen off: just watch for wake events
    }
}
