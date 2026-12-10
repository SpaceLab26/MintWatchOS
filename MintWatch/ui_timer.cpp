// Countdown timer: roller setup -> ring countdown -> full-screen alarm.
#include "ui_common.h"
#include "ui.h"
#include "hal.h"
#include "app_state.h"
#include <stdio.h>
#include <string.h>

#define ALARM_AUTO_STOP_MS 60000

enum { T_SETUP, T_RUNNING, T_PAUSED };

static lv_obj_t *s_setup, *s_run, *s_alarm;
static lv_obj_t *s_roll_h, *s_roll_m, *s_roll_s, *s_start;
static lv_obj_t *s_arc, *s_remain, *s_total, *s_pause, *s_cancel;
static lv_obj_t *s_alarm_icon;

static int s_state = T_SETUP;
static uint32_t s_total_ms, s_end_ms, s_left_ms;
static bool s_alarm_on;
static uint32_t s_alarm_start;
static uint32_t s_last_draw = 0xFFFFFFFF;

static char s_opts60[60 * 3 + 1], s_opts24[24 * 3 + 1];

static uint32_t remaining(void) {
    if (s_state == T_RUNNING) {
        int32_t d = (int32_t)(s_end_ms - hal_millis());
        return d > 0 ? (uint32_t)d : 0;
    }
    return s_left_ms;
}

static void show_state(int st) {
    s_state = st;
    if (st == T_SETUP) { lv_obj_remove_flag(s_setup, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(s_run, LV_OBJ_FLAG_HIDDEN); }
    else { lv_obj_add_flag(s_setup, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(s_run, LV_OBJ_FLAG_HIDDEN); }
    if (st != T_SETUP) {
        lv_label_set_text(lv_obj_get_child(s_pause, 0), st == T_RUNNING ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
        lv_obj_set_style_arc_color(s_arc, st == T_RUNNING ? C_MINT : C_MINT_MID, LV_PART_INDICATOR);
    }
    s_last_draw = 0xFFFFFFFF;
}

static void draw_run(void) {
    uint32_t ms = remaining();
    uint32_t secs = (ms + 999) / 1000;  // round up: show 00:01 until it really ends
    uint32_t key = secs * 1000 + (ms * 1000 / (s_total_ms ? s_total_ms : 1)) % 1000;
    if (key == s_last_draw) return;
    s_last_draw = key;
    uint32_t h = secs / 3600, m = (secs / 60) % 60, s = secs % 60;
    if (h) lv_label_set_text_fmt(s_remain, "%u:%02u:%02u", (unsigned)h, (unsigned)m, (unsigned)s);
    else lv_label_set_text_fmt(s_remain, "%02u:%02u", (unsigned)m, (unsigned)s);
    lv_arc_set_value(s_arc, s_total_ms ? (int32_t)((uint64_t)ms * 1000 / s_total_ms) : 0);
}

// ------------------------------------------------------------------ alarm
static void alarm_pulse_cb(void *obj, int32_t v) {
    lv_obj_set_style_text_opa((lv_obj_t *)obj, (lv_opa_t)v, 0);
}

static void alarm_show(bool on) {
    s_alarm_on = on;
    if (on) {
        s_alarm_start = hal_millis();
        lv_obj_remove_flag(s_alarm, LV_OBJ_FLAG_HIDDEN);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, s_alarm_icon);
        lv_anim_set_exec_cb(&a, alarm_pulse_cb);
        lv_anim_set_values(&a, LV_OPA_30, LV_OPA_COVER);
        lv_anim_set_duration(&a, 600);
        lv_anim_set_playback_duration(&a, 600);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
        hal_wake_screen();
        if (g_settings.sound) hal_alarm_sound(true);
    } else {
        lv_anim_delete(s_alarm_icon, alarm_pulse_cb);
        lv_obj_add_flag(s_alarm, LV_OBJ_FLAG_HIDDEN);
        hal_alarm_sound(false);
    }
}

bool page_timer_alarm_active(void) { return s_alarm_on; }
void page_timer_alarm_dismiss(void) { if (s_alarm_on) alarm_show(false); }

static void alarm_click_cb(lv_event_t *e) { (void)e; alarm_show(false); }

// ------------------------------------------------------------------ actions
static void start_cb(lv_event_t *e) {
    (void)e;
    uint32_t h = lv_roller_get_selected(s_roll_h);
    uint32_t m = lv_roller_get_selected(s_roll_m);
    uint32_t s = lv_roller_get_selected(s_roll_s);
    s_total_ms = ((h * 60 + m) * 60 + s) * 1000;
    if (!s_total_ms) return;
    s_end_ms = hal_millis() + s_total_ms;
    if (h) lv_label_set_text_fmt(s_total, "of %uh %02um", (unsigned)h, (unsigned)m);
    else if (m && s) lv_label_set_text_fmt(s_total, "of %um %us", (unsigned)m, (unsigned)s);
    else if (m) lv_label_set_text_fmt(s_total, "of %u min", (unsigned)m);
    else lv_label_set_text_fmt(s_total, "of %u sec", (unsigned)s);
    show_state(T_RUNNING);
    draw_run();
}

static void pause_cb(lv_event_t *e) {
    (void)e;
    if (s_state == T_RUNNING) { s_left_ms = remaining(); show_state(T_PAUSED); }
    else if (s_state == T_PAUSED) { s_end_ms = hal_millis() + s_left_ms; show_state(T_RUNNING); }
    draw_run();
}

static void cancel_cb(lv_event_t *e) { (void)e; show_state(T_SETUP); }

static void preset_cb(lv_event_t *e) {
    int mins = (int)(intptr_t)lv_event_get_user_data(e);
    lv_roller_set_selected(s_roll_h, mins / 60, LV_ANIM_ON);
    lv_roller_set_selected(s_roll_m, mins % 60, LV_ANIM_ON);
    lv_roller_set_selected(s_roll_s, 0, LV_ANIM_ON);
}

// ------------------------------------------------------------------ build
static lv_obj_t *make_roller(lv_obj_t *parent, const char *opts, const char *unit) {
    lv_obj_t *col = lv_obj_create(parent);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, 104, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 4, 0);

    lv_obj_t *r = lv_roller_create(col);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_width(r, 100);
    lv_obj_set_style_text_font(r, F_XL, 0);
    lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(r, C_BG, 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_text_color(r, lv_color_hex(0x2F6E57), 0);
    lv_obj_set_style_text_line_space(r, 8, 0);
    lv_obj_set_style_bg_color(r, C_SURFACE, LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_radius(r, 16, LV_PART_SELECTED);
    lv_obj_set_style_text_color(r, C_MINT, LV_PART_SELECTED);
    lv_obj_set_style_text_font(r, F_XL, LV_PART_SELECTED);
    lv_obj_set_style_anim_duration(r, 250, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_roller_set_visible_row_count(r, 3);   // after the font, so rows are full height

    ui_label(col, F_SMALL, C_MINT_DIM, unit);
    return r;
}

static lv_obj_t *make_chip(lv_obj_t *parent, const char *txt, int mins) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 74, 40);
    lv_obj_set_style_radius(b, 20, 0);
    lv_obj_set_style_bg_color(b, C_SURFACE, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(b, C_MINT_DARK, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_bg_color(b, C_MINT_DARK, LV_STATE_PRESSED);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_t *l = ui_label(b, F_SMALL, C_MINT, txt);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, preset_cb, LV_EVENT_CLICKED, (void *)(intptr_t)mins);
    return b;
}

static void fill_opts(char *buf, int n) {
    char *p = buf;
    for (int i = 0; i < n; i++) p += sprintf(p, i ? "\n%02d" : "%02d", i);
}

void page_timer_create(lv_obj_t *parent) {
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    ui_page_title(parent, "Timer");
    fill_opts(s_opts60, 60);
    fill_opts(s_opts24, 24);

    // ---- setup view
    s_setup = lv_obj_create(parent);
    lv_obj_remove_style_all(s_setup);
    lv_obj_set_size(s_setup, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(s_setup, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *rolls = lv_obj_create(s_setup);
    lv_obj_remove_style_all(rolls);
    lv_obj_set_size(rolls, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(rolls, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(rolls, 8, 0);
    lv_obj_align(rolls, LV_ALIGN_TOP_MID, 0, 66);
    s_roll_h = make_roller(rolls, s_opts24, "hours");
    s_roll_m = make_roller(rolls, s_opts60, "min");
    s_roll_s = make_roller(rolls, s_opts60, "sec");
    lv_roller_set_selected(s_roll_m, 5, LV_ANIM_OFF);

    lv_obj_t *chips = lv_obj_create(s_setup);
    lv_obj_remove_style_all(chips);
    lv_obj_set_size(chips, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(chips, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(chips, 10, 0);
    lv_obj_align(chips, LV_ALIGN_TOP_MID, 0, 290);
    make_chip(chips, "1 m", 1);
    make_chip(chips, "5 m", 5);
    make_chip(chips, "10 m", 10);
    make_chip(chips, "25 m", 25);

    s_start = ui_round_button(s_setup, 92, true, LV_SYMBOL_PLAY);
    lv_obj_align(s_start, LV_ALIGN_TOP_MID, 0, 356);
    lv_obj_add_event_cb(s_start, start_cb, LV_EVENT_CLICKED, NULL);

    // ---- running view
    s_run = lv_obj_create(parent);
    lv_obj_remove_style_all(s_run);
    lv_obj_set_size(s_run, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(s_run, LV_OBJ_FLAG_SCROLLABLE);

    s_arc = lv_arc_create(s_run);
    lv_obj_set_size(s_arc, 300, 300);
    lv_obj_align(s_arc, LV_ALIGN_TOP_MID, 0, 62);
    lv_arc_set_rotation(s_arc, 270);
    lv_arc_set_bg_angles(s_arc, 0, 360);
    lv_arc_set_range(s_arc, 0, 1000);
    lv_arc_set_value(s_arc, 1000);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 14, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 14, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, C_MINT_DARK, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc, C_MINT, LV_PART_INDICATOR);

    s_remain = ui_label(s_run, &font_big, C_MINT_LIGHT, "00:00");
    lv_obj_align_to(s_remain, s_arc, LV_ALIGN_CENTER, 0, -10);
    s_total = ui_label(s_run, F_BODY, C_MINT_DIM, "");
    lv_obj_align_to(s_total, s_arc, LV_ALIGN_CENTER, 0, 50);

    s_cancel = ui_round_button(s_run, 80, false, LV_SYMBOL_CLOSE);
    lv_obj_align(s_cancel, LV_ALIGN_TOP_MID, -64, 380);
    lv_obj_add_event_cb(s_cancel, cancel_cb, LV_EVENT_CLICKED, NULL);
    s_pause = ui_round_button(s_run, 80, true, LV_SYMBOL_PAUSE);
    lv_obj_align(s_pause, LV_ALIGN_TOP_MID, 64, 380);
    lv_obj_add_event_cb(s_pause, pause_cb, LV_EVENT_CLICKED, NULL);

    // Keep the remaining-time label centred whatever its width
    lv_obj_set_style_text_align(s_remain, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(s_remain, 280);
    lv_obj_align_to(s_remain, s_arc, LV_ALIGN_CENTER, 0, -10);

    // ---- alarm overlay (on the top layer so it covers every page)
    s_alarm = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_alarm);
    lv_obj_set_size(s_alarm, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_alarm, C_BG, 0);
    lv_obj_set_style_bg_opa(s_alarm, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_alarm, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_alarm, alarm_click_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *ring = lv_obj_create(s_alarm);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 200, 200);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(ring, C_MINT, 0);
    lv_obj_set_style_border_width(ring, 6, 0);
    lv_obj_set_style_bg_color(ring, C_SURFACE, 0);
    lv_obj_set_style_bg_opa(ring, LV_OPA_COVER, 0);
    lv_obj_align(ring, LV_ALIGN_CENTER, 0, -60);
    lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    s_alarm_icon = ui_label(ring, &font_icons_64, C_MINT, ICON_HOURGLASS);
    lv_obj_center(s_alarm_icon);

    lv_obj_t *t1 = ui_label(s_alarm, F_XL, C_MINT_LIGHT, "Time's up");
    lv_obj_align(t1, LV_ALIGN_CENTER, 0, 90);
    lv_obj_t *t2 = ui_label(s_alarm, F_BODY, C_MINT_DIM, "Tap anywhere to dismiss");
    lv_obj_align(t2, LV_ALIGN_CENTER, 0, 146);
    lv_obj_add_flag(s_alarm, LV_OBJ_FLAG_HIDDEN);

    show_state(T_SETUP);
}

void page_timer_tick(void) {
    if (!s_run) return;
    if (s_state == T_RUNNING && remaining() == 0) {
        show_state(T_SETUP);
        alarm_show(true);
    }
    if (s_alarm_on && hal_millis() - s_alarm_start > ALARM_AUTO_STOP_MS) alarm_show(false);
    if (s_state != T_SETUP && ui_current_page() == PAGE_TIMER) draw_run();
}
