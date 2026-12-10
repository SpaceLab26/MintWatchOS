// Watch face: stacked hours / minutes, date, status and a weather line.
#include "ui_common.h"
#include "ui.h"
#include "hal.h"
#include "app_state.h"
#include <stdio.h>

static lv_obj_t *s_date, *s_status, *s_hours, *s_minutes, *s_ampm, *s_secbar;
static lv_obj_t *s_wx_row, *s_wx_icon, *s_wx_temp, *s_wx_text;

static int s_last_sec = -1, s_last_min = -1;
static bool s_last_24h;
static int64_t s_last_wx = -1;
static int s_last_bat = -2;
static bool s_last_chg, s_last_ble;

static const char *DOW[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *MON[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                            "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

void page_face_create(lv_obj_t *parent) {
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // Top row: date (left) and status (right)
    s_date = ui_label(parent, F_BODY, C_MINT_LIGHT, "");
    lv_obj_align(s_date, LV_ALIGN_TOP_LEFT, 40, 34);

    s_status = ui_label(parent, F_BODY, C_MINT_DIM, "");
    lv_obj_align(s_status, LV_ALIGN_TOP_RIGHT, -40, 34);

    // Big stacked time. The 170 px font has generous line spacing, so the
    // two labels overlap their bounding boxes to keep digits close together.
    s_hours = ui_label(parent, &font_clock, C_MINT, "00");
    lv_obj_align(s_hours, LV_ALIGN_TOP_MID, 0, 74);

    s_minutes = ui_label(parent, &font_clock, C_MINT_LIGHT, "00");
    lv_obj_align(s_minutes, LV_ALIGN_TOP_MID, 0, 220);

    s_ampm = ui_label(parent, F_LABEL, C_MINT_MID, "");
    lv_obj_align_to(s_ampm, s_hours, LV_ALIGN_OUT_RIGHT_MID, 6, 0);

    // Seconds progress line
    s_secbar = lv_bar_create(parent);
    lv_obj_set_size(s_secbar, 180, 4);
    lv_obj_align(s_secbar, LV_ALIGN_TOP_MID, 0, 414);
    lv_bar_set_range(s_secbar, 0, 59);
    lv_obj_set_style_bg_color(s_secbar, C_MINT_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_secbar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_secbar, C_MINT, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_secbar, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(s_secbar, 2, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(s_secbar, 300, 0);

    // Weather line
    s_wx_row = lv_obj_create(parent);
    lv_obj_remove_style_all(s_wx_row);
    lv_obj_set_size(s_wx_row, LV_SIZE_CONTENT, 40);
    lv_obj_set_flex_flow(s_wx_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_wx_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_wx_row, 10, 0);
    lv_obj_align(s_wx_row, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_remove_flag(s_wx_row, LV_OBJ_FLAG_CLICKABLE);

    s_wx_icon = ui_label(s_wx_row, &font_icons_26, C_MINT, ICON_CLOUD);
    s_wx_temp = ui_label(s_wx_row, F_LABEL, C_MINT_LIGHT, "--°");
    s_wx_text = ui_label(s_wx_row, F_BODY, C_MINT_DIM, "");

    page_face_tick();
}

static void update_weather_row(void) {
    if (!g_weather.valid) {
        lv_label_set_text(s_wx_icon, LV_SYMBOL_BLUETOOTH);
        lv_obj_set_style_text_font(s_wx_icon, F_LABEL, 0);
        lv_label_set_text(s_wx_temp, "");
        lv_label_set_text(s_wx_text, "Sync with iPhone");
        lv_obj_add_flag(s_wx_temp, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(s_wx_temp, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_font(s_wx_icon, &font_icons_26, 0);
    lv_label_set_text(s_wx_icon, weather_icon(g_weather.code, g_weather.is_day));
    lv_label_set_text_fmt(s_wx_temp, "%d°", g_weather.temp);
    lv_label_set_text_fmt(s_wx_text, "H%d°  L%d°", g_weather.hi, g_weather.lo);
}

static void update_status(void) {
    char buf[48], bat[24];
    ui_battery_symbol(bat, hal_battery_pct(), hal_is_charging());
    snprintf(buf, sizeof buf, "%s%s", hal_ble_connected() ? LV_SYMBOL_BLUETOOTH "  " : "", bat);
    lv_label_set_text(s_status, buf);
}

void page_face_tick(void) {
    if (!s_hours) return;

    // Status changes (battery / BLE) — cheap checks, redraw only on change
    int bat = hal_battery_pct();
    bool chg = hal_is_charging(), ble = hal_ble_connected();
    if (bat != s_last_bat || chg != s_last_chg || ble != s_last_ble) {
        s_last_bat = bat; s_last_chg = chg; s_last_ble = ble;
        update_status();
    }
    if (g_weather.updated_utc != s_last_wx || (s_last_wx == -1)) {
        s_last_wx = g_weather.updated_utc;
        update_weather_row();
    }

    struct tm t;
    hal_local_time(&t);
    if (t.tm_sec == s_last_sec && t.tm_min == s_last_min && s_last_24h == g_settings.use24h) return;
    s_last_sec = t.tm_sec;
    lv_bar_set_value(s_secbar, t.tm_sec, t.tm_sec == 0 ? LV_ANIM_OFF : LV_ANIM_ON);

    if (t.tm_min == s_last_min && s_last_24h == g_settings.use24h) return;
    s_last_min = t.tm_min;
    s_last_24h = g_settings.use24h;

    int h = t.tm_hour;
    if (!g_settings.use24h) {
        lv_label_set_text(s_ampm, h < 12 ? "AM" : "PM");
        h %= 12;
        if (h == 0) h = 12;
    } else {
        lv_label_set_text(s_ampm, "");
    }
    lv_label_set_text_fmt(s_hours, "%02d", h);
    lv_label_set_text_fmt(s_minutes, "%02d", t.tm_min);
    lv_obj_align_to(s_ampm, s_hours, LV_ALIGN_OUT_RIGHT_MID, 6, 0);

    if (hal_time_valid())
        lv_label_set_text_fmt(s_date, "%s  %d %s", DOW[t.tm_wday % 7], t.tm_mday, MON[t.tm_mon % 12]);
    else
        lv_label_set_text(s_date, "Set time via app");
}
