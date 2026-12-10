// Weather page: current conditions + 4-day outlook pushed from the iPhone.
#include "ui_common.h"
#include "ui.h"
#include "hal.h"
#include "app_state.h"
#include <stdio.h>

static lv_obj_t *s_city, *s_icon, *s_temp, *s_cond, *s_hilo, *s_stats, *s_updated;
static lv_obj_t *s_fc_row, *s_empty;
static lv_obj_t *s_fc_day[WEATHER_FC_DAYS], *s_fc_icon[WEATHER_FC_DAYS], *s_fc_temp[WEATHER_FC_DAYS];
static lv_obj_t *s_content;

static const char *DOW3[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

void page_weather_create(lv_obj_t *parent) {
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    s_content = lv_obj_create(parent);
    lv_obj_remove_style_all(s_content);
    lv_obj_set_size(s_content, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(s_content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(s_content, LV_OBJ_FLAG_CLICKABLE);

    // Location
    s_city = ui_label(s_content, F_BODY, C_MINT_DIM, "");
    lv_obj_align(s_city, LV_ALIGN_TOP_MID, 0, 30);

    // Icon + big temperature, side by side
    lv_obj_t *hero = lv_obj_create(s_content);
    lv_obj_remove_style_all(hero);
    lv_obj_set_size(hero, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hero, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(hero, 20, 0);
    lv_obj_align(hero, LV_ALIGN_TOP_MID, 0, 72);
    s_icon = ui_label(hero, &font_icons_64, C_MINT, ICON_SUN);
    s_temp = ui_label(hero, &font_big, C_MINT_LIGHT, "--°");

    s_cond = ui_label(s_content, F_MED, C_MINT_LIGHT, "");
    lv_obj_align(s_cond, LV_ALIGN_TOP_MID, 0, 172);

    s_hilo = ui_label(s_content, F_BODY, C_MINT_MID, "");
    lv_obj_align(s_hilo, LV_ALIGN_TOP_MID, 0, 212);

    s_stats = ui_label(s_content, F_BODY, C_MINT_DIM, "");
    lv_obj_align(s_stats, LV_ALIGN_TOP_MID, 0, 244);

    // Forecast card
    s_fc_row = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_fc_row);
    lv_obj_set_size(s_fc_row, 350, 130);
    lv_obj_align(s_fc_row, LV_ALIGN_TOP_MID, 0, 292);
    lv_obj_set_style_bg_color(s_fc_row, C_SURFACE, 0);
    lv_obj_set_style_bg_opa(s_fc_row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_fc_row, 24, 0);
    lv_obj_set_flex_flow(s_fc_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_fc_row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(s_fc_row, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < WEATHER_FC_DAYS; i++) {
        lv_obj_t *col = lv_obj_create(s_fc_row);
        lv_obj_remove_style_all(col);
        lv_obj_set_size(col, 76, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(col, 8, 0);
        lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE);
        s_fc_day[i] = ui_label(col, F_SMALL, C_MINT_DIM, "");
        s_fc_icon[i] = ui_label(col, &font_icons_26, C_MINT, ICON_CLOUD);
        s_fc_temp[i] = ui_label(col, F_SMALL, C_MINT_LIGHT, "");
    }

    s_updated = ui_label(s_content, F_SMALL, C_MINT_DIM, "");
    lv_obj_align(s_updated, LV_ALIGN_TOP_MID, 0, 438);

    // Empty state
    s_empty = lv_obj_create(parent);
    lv_obj_remove_style_all(s_empty);
    lv_obj_set_size(s_empty, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *ic = ui_label(s_empty, &font_icons_64, C_MINT_MID, ICON_CLOUD_SUN);
    lv_obj_align(ic, LV_ALIGN_CENTER, 0, -70);
    lv_obj_t *t1 = ui_label(s_empty, F_MED, C_MINT_LIGHT, "No weather yet");
    lv_obj_align(t1, LV_ALIGN_CENTER, 0, 10);
    lv_obj_t *t2 = ui_label(s_empty, F_BODY, C_MINT_DIM, "Open the MintWatch companion\non your iPhone to sync.");
    lv_obj_set_style_text_align(t2, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(t2, LV_ALIGN_CENTER, 0, 70);

    page_weather_refresh();
}

void page_weather_refresh(void) {
    if (!s_content) return;
    bool v = g_weather.valid;
    if (v) lv_obj_remove_flag(s_content, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    if (v) lv_obj_add_flag(s_empty, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    if (!v) return;

    lv_label_set_text_fmt(s_city, LV_SYMBOL_GPS "  %s", g_weather.city);
    lv_label_set_text(s_icon, weather_icon(g_weather.code, g_weather.is_day));
    lv_label_set_text_fmt(s_temp, "%d°", g_weather.temp);
    lv_label_set_text(s_cond, weather_text(g_weather.code));
    lv_label_set_text_fmt(s_hilo, LV_SYMBOL_UP " %d°     " LV_SYMBOL_DOWN " %d°", g_weather.hi, g_weather.lo);
    lv_label_set_text_fmt(s_stats, "Humidity %u%%   •   Wind %d %s",
                          g_weather.humidity, g_weather.wind, g_weather.wind_unit);

    struct tm t;
    hal_local_time(&t);
    for (int i = 0; i < WEATHER_FC_DAYS; i++) {
        lv_obj_t *col = lv_obj_get_parent(s_fc_day[i]);
        if (i >= g_weather.fc_count) { lv_obj_add_flag(col, LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(col, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_fc_day[i], DOW3[(t.tm_wday + 1 + i) % 7]);
        lv_label_set_text(s_fc_icon[i], weather_icon(g_weather.fc[i].code, true));
        lv_label_set_text_fmt(s_fc_temp[i], "%d° / %d°", g_weather.fc[i].hi, g_weather.fc[i].lo);
    }

    int64_t age = hal_utc_now() - g_weather.updated_utc;
    if (age < 90) lv_label_set_text(s_updated, "Updated just now");
    else if (age < 3600) lv_label_set_text_fmt(s_updated, "Updated %d min ago", (int)(age / 60));
    else lv_label_set_text_fmt(s_updated, "Updated %d h ago", (int)(age / 3600));
}
