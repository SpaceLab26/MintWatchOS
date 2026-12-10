// Renders each MintOS page to PNG, driving the UI through simulated touch.
#include <lvgl.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "hal.h"
#include "app_state.h"

#define W 410
#define H 502
extern uint32_t sim_ms;
extern bool sim_ble;
static uint16_t fb[W * H];
static lv_color16_t drawbuf[W * 60];
static int tp_x, tp_y, tp_down;

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    uint16_t *src = (uint16_t *)px;
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++) fb[y * W + x] = *src++;
    lv_display_flush_ready(d);
}
static void rounder_cb(lv_event_t *e) {   // same even-alignment rule as the CO5300
    lv_area_t *a = (lv_area_t *)lv_event_get_param(e);
    a->x1 &= ~1; a->y1 &= ~1; a->x2 |= 1; a->y2 |= 1;
}
static void touch_cb(lv_indev_t *i, lv_indev_data_t *d) {
    (void)i; d->point.x = tp_x; d->point.y = tp_y;
    d->state = tp_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
static uint32_t tick_cb(void) { return sim_ms; }

static void run(uint32_t ms) {          // advance simulated time, run UI
    for (uint32_t t = 0; t < ms; t += 10) { sim_ms += 10; if (t % 50 == 0) ui_tick(); lv_timer_handler(); }
}
static void tap(int x, int y) { tp_x = x; tp_y = y; tp_down = 1; run(80); tp_down = 0; run(300); }
static void swipe_left(void) {
    tp_x = 360; tp_y = 250; tp_down = 1; run(30);
    for (int i = 0; i < 12; i++) { tp_x -= 25; run(20); }
    tp_down = 0; run(700);
}
static void snap(const char *name) {
    run(50);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    char path[256]; snprintf(path, sizeof path, "out/%s.ppm", name);
    FILE *f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
                                (unsigned char)(((c >> 5) & 0x3F) * 255 / 63),
                                (unsigned char)((c & 0x1F) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f); printf("wrote %s\n", path);
}

int main(void) {
    settings_defaults(&g_settings);
    g_settings.tz_offset_s = -6 * 3600;  // US Central -> 10:09 local
    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_flush_cb(d, flush_cb);
    lv_display_set_buffers(d, drawbuf, NULL, sizeof drawbuf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(d, rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, touch_cb);

    ui_init();
    run(200);
    snap("01_face_unsynced");
    swipe_left(); snap("02_weather_empty");

    // Weather arrives over BLE
    weather_t *w = &g_weather;
    memset(w, 0, sizeof *w);
    w->valid = true; w->updated_utc = hal_utc_now() - 240;
    strcpy(w->city, "Austin"); w->temp = 72; w->hi = 78; w->lo = 61; w->code = 2; w->is_day = true;
    w->humidity = 48; w->wind = 9; w->unit = 'F'; strcpy(w->wind_unit, "mph");
    w->fc_count = 4;
    w->fc[0] = (forecast_day_t){61, 70, 58}; w->fc[1] = (forecast_day_t){3, 66, 52};
    w->fc[2] = (forecast_day_t){0, 74, 55}; w->fc[3] = (forecast_day_t){95, 80, 63};
    ui_weather_updated();
    snap("03_weather");

    ui_go_page(PAGE_FACE, false);
    snap("04_face");

    // Stopwatch: start, two laps
    ui_go_page(PAGE_STOPWATCH, false);
    snap("05_stopwatch_idle");
    tap(275, 254);                 // start
    run(23450); tap(135, 254);     // lap 1
    run(31120); tap(135, 254);     // lap 2
    run(8770);
    snap("06_stopwatch_running");
    swipe_left();                  // -> timer, via a real swipe
    snap("07_timer_setup");
    tap(247, 310);                 // "10 m" preset chip
    run(400);
    snap("07b_timer_preset");
    tap(205, 402);                 // start
    run(184300);
    snap("08_timer_running");
    run(420000);                   // let it finish -> alarm
    snap("09_timer_alarm");
    tap(205, 250);                 // dismiss
    swipe_left();
    snap("10_settings");
    return 0;
}
