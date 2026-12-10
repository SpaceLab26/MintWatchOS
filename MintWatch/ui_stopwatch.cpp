// Stopwatch with laps. Runs off hal_millis(), so it keeps counting while
// the screen is off.
#include "ui_common.h"
#include "ui.h"
#include "hal.h"
#include <stdio.h>

#define MAX_LAPS 99
#define SHOWN_LAPS 4

static lv_obj_t *s_main, *s_cs, *s_btn_left, *s_btn_right, *s_lap_box;
static lv_obj_t *s_lap_rows[SHOWN_LAPS][3];

static bool s_running;
static uint32_t s_start_ms;
static uint32_t s_accum_ms;
static uint32_t s_laps[MAX_LAPS];   // cumulative time at each lap
static int s_lap_count;
static uint32_t s_last_draw = 0xFFFFFFFF;

static uint32_t elapsed(void) {
    return s_accum_ms + (s_running ? hal_millis() - s_start_ms : 0);
}

static void fmt_time(char *out, size_t n, uint32_t ms, bool cs) {
    uint32_t h = ms / 3600000, m = (ms / 60000) % 60, s = (ms / 1000) % 60, c = (ms / 10) % 100;
    if (h) snprintf(out, n, "%u:%02u:%02u", (unsigned)h, (unsigned)m, (unsigned)s);
    else if (cs) snprintf(out, n, "%02u:%02u.%02u", (unsigned)m, (unsigned)s, (unsigned)c);
    else snprintf(out, n, "%02u:%02u", (unsigned)m, (unsigned)s);
}

static void draw_time(void) {
    uint32_t ms = elapsed();
    uint32_t key = ms / 10;
    if (key == s_last_draw) return;
    s_last_draw = key;
    char buf[16];
    fmt_time(buf, sizeof buf, ms, false);
    lv_label_set_text(s_main, buf);
    if (ms >= 3600000) lv_label_set_text(s_cs, "");
    else lv_label_set_text_fmt(s_cs, ".%02u", (unsigned)((ms / 10) % 100));
}

static void draw_laps(void) {
    for (int i = 0; i < SHOWN_LAPS; i++) {
        int idx = s_lap_count - 1 - i;
        lv_obj_t **r = s_lap_rows[i];
        if (idx < 0) { for (int k = 0; k < 3; k++) lv_label_set_text(r[k], ""); continue; }
        uint32_t split = s_laps[idx] - (idx ? s_laps[idx - 1] : 0);
        char a[16], b[16];
        fmt_time(a, sizeof a, split, true);
        fmt_time(b, sizeof b, s_laps[idx], true);
        lv_label_set_text_fmt(r[0], "Lap %d", idx + 1);
        lv_label_set_text(r[1], a);
        lv_label_set_text(r[2], b);
        lv_color_t c = i == 0 ? C_MINT_LIGHT : C_MINT_DIM;
        for (int k = 0; k < 3; k++) lv_obj_set_style_text_color(r[k], c, 0);
    }
}

static void set_label(lv_obj_t *btn, const char *txt, const lv_font_t *font) {
    lv_obj_t *l = lv_obj_get_child(btn, 0);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
}

static void refresh_buttons(void) {
    set_label(s_btn_right, s_running ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, F_LARGE);
    set_label(s_btn_left, s_running ? "Lap" : "Reset", F_BODY);
    bool idle = !s_running && elapsed() == 0;
    lv_obj_set_style_opa(s_btn_left, idle ? LV_OPA_40 : LV_OPA_COVER, 0);
}

static void right_cb(lv_event_t *e) {
    (void)e;
    if (s_running) { s_accum_ms += hal_millis() - s_start_ms; s_running = false; }
    else { s_start_ms = hal_millis(); s_running = true; }
    refresh_buttons();
    s_last_draw = 0xFFFFFFFF;
    draw_time();
}

static void left_cb(lv_event_t *e) {
    (void)e;
    if (s_running) {
        if (s_lap_count < MAX_LAPS) s_laps[s_lap_count++] = elapsed();
        else { // keep the most recent laps
            for (int i = 1; i < MAX_LAPS; i++) s_laps[i - 1] = s_laps[i];
            s_laps[MAX_LAPS - 1] = elapsed();
        }
    } else {
        s_accum_ms = 0;
        s_lap_count = 0;
    }
    draw_laps();
    refresh_buttons();
    s_last_draw = 0xFFFFFFFF;
    draw_time();
}

void page_stopwatch_create(lv_obj_t *parent) {
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    ui_page_title(parent, "Stopwatch");

    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 86);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
    s_main = ui_label(row, &font_big, C_MINT_LIGHT, "00:00");
    s_cs = ui_label(row, F_XL, C_MINT, ".00");
    lv_obj_set_style_pad_bottom(s_cs, 6, 0);

    s_btn_left = ui_round_button(parent, 96, false, "Reset");
    lv_obj_align(s_btn_left, LV_ALIGN_TOP_MID, -70, 206);
    lv_obj_add_event_cb(s_btn_left, left_cb, LV_EVENT_CLICKED, NULL);

    s_btn_right = ui_round_button(parent, 96, true, LV_SYMBOL_PLAY);
    lv_obj_align(s_btn_right, LV_ALIGN_TOP_MID, 70, 206);
    lv_obj_add_event_cb(s_btn_right, right_cb, LV_EVENT_CLICKED, NULL);

    s_lap_box = lv_obj_create(parent);
    lv_obj_remove_style_all(s_lap_box);
    lv_obj_set_size(s_lap_box, 340, LV_SIZE_CONTENT);
    lv_obj_align(s_lap_box, LV_ALIGN_TOP_MID, 0, 334);
    lv_obj_set_flex_flow(s_lap_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_lap_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_lap_box, 10, 0);
    lv_obj_remove_flag(s_lap_box, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < SHOWN_LAPS; i++) {
        lv_obj_t *row = lv_obj_create(s_lap_box);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 22);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
        static const lv_align_t al[3] = {LV_ALIGN_LEFT_MID, LV_ALIGN_CENTER, LV_ALIGN_RIGHT_MID};
        for (int k = 0; k < 3; k++) {
            s_lap_rows[i][k] = ui_label(row, F_BODY, C_MINT_DIM, "");
            lv_obj_align(s_lap_rows[i][k], al[k], k == 1 ? 10 : 0, 0);
        }
    }

    refresh_buttons();
    draw_time();
}

void page_stopwatch_tick(void) {
    if (!s_main || ui_current_page() != PAGE_STOPWATCH) return;
    draw_time();
}
