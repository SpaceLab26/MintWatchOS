// Settings: brightness, screen timeout, 24h clock, sound, device info.
// The page scrolls vertically.
#include "ui_common.h"
#include "ui.h"
#include "hal.h"
#include "app_state.h"
#include "config.h"
#include <stdio.h>

static lv_obj_t *s_bright, *s_bright_val, *s_tmo, *s_sw24, *s_swsnd, *s_ble, *s_bat;
static const uint16_t TMO_VALUES[] = {10, 15, 30, 60};
static const char *TMO_MAP[] = {"10s", "15s", "30s", "1m", ""};

static lv_obj_t *card(lv_obj_t *parent, int h) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, 350, h);
    lv_obj_set_style_bg_color(c, C_SURFACE, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, 22, 0);
    lv_obj_set_style_pad_hor(c, 20, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
    return c;
}

static lv_obj_t *switch_row(lv_obj_t *parent, const char *title, bool on) {
    lv_obj_t *c = card(parent, 70);
    lv_obj_t *l = ui_label(c, F_BODY, C_MINT_LIGHT, title);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 64, 34);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(sw, C_MINT_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, C_MINT, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, C_MINT_LIGHT, LV_PART_KNOB);
    lv_obj_set_style_bg_color(sw, C_BG, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_remove_flag(sw, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_set_ext_click_area(sw, 12);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    return sw;
}

static lv_obj_t *info_row(lv_obj_t *parent, const char *title, lv_obj_t **value) {
    lv_obj_t *c = card(parent, 70);
    lv_obj_t *l = ui_label(c, F_BODY, C_MINT_DIM, title);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    *value = ui_label(c, F_BODY, C_MINT_LIGHT, "");
    lv_obj_align(*value, LV_ALIGN_RIGHT_MID, 0, 0);
    return c;
}

static void bright_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    int v = lv_slider_get_value(s_bright);
    g_settings.brightness = (uint8_t)v;
    lv_label_set_text_fmt(s_bright_val, "%d%%", v);
    if (code == LV_EVENT_VALUE_CHANGED) hal_set_brightness((uint8_t)v);
    else hal_settings_changed();  // released
}

static void tmo_cb(lv_event_t *e) {
    (void)e;
    uint32_t i = lv_buttonmatrix_get_selected_button(s_tmo);
    if (i < 4) { g_settings.timeout_s = TMO_VALUES[i]; hal_settings_changed(); }
}

static void sw_cb(lv_event_t *e) {
    lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    if (sw == s_sw24) g_settings.use24h = on;
    else g_settings.sound = on;
    hal_settings_changed();
}

void page_settings_create(lv_obj_t *parent) {
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(parent, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(parent, 26, 0);
    lv_obj_set_style_pad_bottom(parent, 48, 0);
    lv_obj_set_style_pad_row(parent, 12, 0);

    ui_label(parent, F_BODY, C_MINT_DIM, "Settings");

    // Brightness
    lv_obj_t *c = card(parent, 104);
    lv_obj_t *l = ui_label(c, F_BODY, C_MINT_LIGHT, LV_SYMBOL_EYE_OPEN "   Brightness");
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 16);
    s_bright_val = ui_label(c, F_BODY, C_MINT, "");
    lv_obj_align(s_bright_val, LV_ALIGN_TOP_RIGHT, 0, 16);
    s_bright = lv_slider_create(c);
    lv_obj_set_size(s_bright, 290, 12);
    lv_obj_align(s_bright, LV_ALIGN_BOTTOM_MID, 0, -22);
    lv_slider_set_range(s_bright, 5, 100);
    lv_slider_set_value(s_bright, g_settings.brightness, LV_ANIM_OFF);
    lv_label_set_text_fmt(s_bright_val, "%d%%", g_settings.brightness);
    lv_obj_set_style_bg_color(s_bright, C_MINT_DARK, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_bright, C_MINT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_bright, C_MINT_LIGHT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_bright, 6, LV_PART_KNOB);
    lv_obj_set_ext_click_area(s_bright, 16);
    lv_obj_remove_flag(s_bright, LV_OBJ_FLAG_SCROLL_CHAIN);
    lv_obj_add_event_cb(s_bright, bright_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_bright, bright_cb, LV_EVENT_RELEASED, NULL);

    // Screen timeout
    c = card(parent, 118);
    l = ui_label(c, F_BODY, C_MINT_LIGHT, LV_SYMBOL_POWER "   Screen timeout");
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 16);
    s_tmo = lv_buttonmatrix_create(c);
    lv_buttonmatrix_set_map(s_tmo, TMO_MAP);
    lv_buttonmatrix_set_button_ctrl_all(s_tmo, LV_BUTTONMATRIX_CTRL_CHECKABLE);
    lv_buttonmatrix_set_one_checked(s_tmo, true);
    lv_obj_set_size(s_tmo, 310, 54);
    lv_obj_align(s_tmo, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_set_style_bg_opa(s_tmo, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_tmo, 0, 0);
    lv_obj_set_style_pad_all(s_tmo, 0, 0);
    lv_obj_set_style_pad_column(s_tmo, 8, 0);
    lv_obj_set_style_bg_color(s_tmo, C_BG, LV_PART_ITEMS);
    lv_obj_set_style_text_color(s_tmo, C_MINT_DIM, LV_PART_ITEMS);
    lv_obj_set_style_text_font(s_tmo, F_SMALL, LV_PART_ITEMS);
    lv_obj_set_style_radius(s_tmo, 14, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(s_tmo, 0, LV_PART_ITEMS);
    lv_obj_set_style_border_width(s_tmo, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(s_tmo, C_MINT, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s_tmo, C_BG, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_remove_flag(s_tmo, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    for (int i = 0; i < 4; i++)
        if (TMO_VALUES[i] == g_settings.timeout_s) lv_buttonmatrix_set_button_ctrl(s_tmo, i, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_add_event_cb(s_tmo, tmo_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_sw24 = switch_row(parent, "24-hour time", g_settings.use24h);
    lv_obj_add_event_cb(s_sw24, sw_cb, LV_EVENT_VALUE_CHANGED, NULL);
    s_swsnd = switch_row(parent, "Timer sound", g_settings.sound);
    lv_obj_add_event_cb(s_swsnd, sw_cb, LV_EVENT_VALUE_CHANGED, NULL);

    info_row(parent, LV_SYMBOL_BLUETOOTH "  iPhone", &s_ble);
    info_row(parent, "Battery", &s_bat);

    lv_obj_t *about = ui_label(parent, F_SMALL, C_MINT_DIM, "");
    lv_label_set_text_fmt(about, "MintOS " MINT_FW_VERSION "  •  %s", hal_device_name());
    lv_obj_set_style_pad_top(about, 6, 0);

    page_settings_tick();
}

void page_settings_tick(void) {
    static uint32_t last;
    if (!s_ble) return;
    uint32_t now = hal_millis();
    if (now - last < 1000 && last) return;
    last = now;
    lv_label_set_text(s_ble, hal_ble_connected() ? "Connected" : "Not connected");
    lv_obj_set_style_text_color(s_ble, hal_ble_connected() ? C_MINT : C_MINT_DIM, 0);
    int pct = hal_battery_pct();
    if (pct < 0) lv_label_set_text(s_bat, hal_is_charging() ? "USB power" : "--");
    else lv_label_set_text_fmt(s_bat, "%d%%%s", pct, hal_is_charging() ? "  " LV_SYMBOL_CHARGE : "");
}
