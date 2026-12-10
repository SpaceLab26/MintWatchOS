// Screen layout: a horizontal tileview of pages with an indicator row.
#include "ui.h"
#include "ui_common.h"
#include "hal.h"
#include <stdio.h>

static lv_obj_t *s_tileview;
static lv_obj_t *s_tiles[PAGE_COUNT];
static lv_obj_t *s_dots[PAGE_COUNT];
static int s_page = PAGE_FACE;

// ---------------------------------------------------------------- helpers
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, text);
    return l;
}

void ui_button_set_primary(lv_obj_t *btn, bool primary) {
    lv_obj_set_style_bg_color(btn, primary ? C_MINT : C_SURFACE, 0);
    lv_obj_set_style_border_width(btn, primary ? 0 : 2, 0);
    lv_obj_t *icon = lv_obj_get_child(btn, 0);
    if (icon) lv_obj_set_style_text_color(icon, primary ? C_BG : C_MINT, 0);
}

lv_obj_t *ui_round_button(lv_obj_t *parent, int size, bool primary, const char *symbol) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, size, size);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(b, C_MINT_DARK, 0);
    lv_obj_set_style_transform_width(b, -4, LV_STATE_PRESSED);
    lv_obj_set_style_transform_height(b, -4, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, LV_STATE_PRESSED);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_t *l = ui_label(b, F_LARGE, C_MINT, symbol);
    lv_obj_center(l);
    ui_button_set_primary(b, primary);
    return b;
}

lv_obj_t *ui_page_title(lv_obj_t *parent, const char *text) {
    lv_obj_t *t = ui_label(parent, F_BODY, C_MINT_DIM, text);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 26);
    return t;
}

void ui_battery_symbol(char *out, int pct, bool charging) {
    const char *sym;
    if (charging) sym = LV_SYMBOL_CHARGE;
    else if (pct < 0) sym = LV_SYMBOL_BATTERY_EMPTY;
    else if (pct > 85) sym = LV_SYMBOL_BATTERY_FULL;
    else if (pct > 60) sym = LV_SYMBOL_BATTERY_3;
    else if (pct > 35) sym = LV_SYMBOL_BATTERY_2;
    else if (pct > 12) sym = LV_SYMBOL_BATTERY_1;
    else sym = LV_SYMBOL_BATTERY_EMPTY;
    if (pct < 0) snprintf(out, 24, "%s", sym);
    else snprintf(out, 24, "%d%% %s", pct, sym);
}

// ---------------------------------------------------------------- paging
static void update_dots(void) {
    for (int i = 0; i < PAGE_COUNT; i++) {
        bool on = (i == s_page);
        lv_obj_set_width(s_dots[i], on ? 22 : 8);
        lv_obj_set_style_bg_color(s_dots[i], on ? C_MINT : C_MINT_DARK, 0);
    }
}

static void tile_changed_cb(lv_event_t *e) {
    (void)e;
    lv_obj_t *act = lv_tileview_get_tile_active(s_tileview);
    for (int i = 0; i < PAGE_COUNT; i++)
        if (s_tiles[i] == act) s_page = i;
    update_dots();
    if (s_page == PAGE_WEATHER) page_weather_refresh();
}

void ui_go_page(int page, bool anim) {
    if (page < 0 || page >= PAGE_COUNT) return;
    lv_tileview_set_tile(s_tileview, s_tiles[page], anim ? LV_ANIM_ON : LV_ANIM_OFF);
    s_page = page;
    update_dots();
    if (page == PAGE_WEATHER) page_weather_refresh();
}

void ui_go_home(void) { ui_go_page(PAGE_FACE, s_page != PAGE_FACE); }

// ---------------------------------------------------------------- init
void ui_init(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, C_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, C_MINT_LIGHT, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    s_tileview = lv_tileview_create(scr);
    lv_obj_set_size(s_tileview, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_tileview, C_BG, 0);
    lv_obj_set_scrollbar_mode(s_tileview, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(s_tileview, tile_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);

    for (int i = 0; i < PAGE_COUNT; i++) {
        lv_dir_t dir = LV_DIR_NONE;
        if (i > 0) dir = (lv_dir_t)(dir | LV_DIR_LEFT);
        if (i < PAGE_COUNT - 1) dir = (lv_dir_t)(dir | LV_DIR_RIGHT);
        s_tiles[i] = lv_tileview_add_tile(s_tileview, i, 0, dir);
        lv_obj_set_scrollbar_mode(s_tiles[i], LV_SCROLLBAR_MODE_OFF);
    }

    page_face_create(s_tiles[PAGE_FACE]);
    page_weather_create(s_tiles[PAGE_WEATHER]);
    page_stopwatch_create(s_tiles[PAGE_STOPWATCH]);
    page_timer_create(s_tiles[PAGE_TIMER]);
    page_settings_create(s_tiles[PAGE_SETTINGS]);

    // Page indicator
    lv_obj_t *dots = lv_obj_create(scr);
    lv_obj_remove_style_all(dots);
    lv_obj_set_size(dots, LV_SIZE_CONTENT, 8);
    lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(dots, 6, 0);
    lv_obj_align(dots, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_remove_flag(dots, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < PAGE_COUNT; i++) {
        s_dots[i] = lv_obj_create(dots);
        lv_obj_remove_style_all(s_dots[i]);
        lv_obj_set_size(s_dots[i], 8, 8);
        lv_obj_set_style_radius(s_dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(s_dots[i], LV_OPA_COVER, 0);
    }
    update_dots();
}

void ui_tick(void) {
    page_face_tick();
    page_stopwatch_tick();
    page_timer_tick();
    page_settings_tick();
}

void ui_weather_updated(void) {
    page_weather_refresh();
    page_face_tick();
}

bool ui_alarm_active(void) { return page_timer_alarm_active(); }
void ui_alarm_dismiss(void) { page_timer_alarm_dismiss(); }

// Used by the pages to skip redrawing what is off-screen.
int ui_current_page(void) { return s_page; }
