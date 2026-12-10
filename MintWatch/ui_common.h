#pragma once
// Internal UI helpers: palette, fonts, shared widget builders.
#include <lvgl.h>
#include "icons.h"

// ---- Palette: mint on true black (black pixels are off on AMOLED) --------
#define C_BG         lv_color_hex(0x000000)
#define C_MINT       lv_color_hex(0x5FF5B4)   // primary accent
#define C_MINT_LIGHT lv_color_hex(0xD2FCEA)   // primary text (mint-tinted white)
#define C_MINT_MID   lv_color_hex(0x3CC48C)   // secondary accent
#define C_MINT_DIM   lv_color_hex(0x5E9C84)   // secondary text
#define C_MINT_DARK  lv_color_hex(0x123A2C)   // tracks, borders
#define C_SURFACE    lv_color_hex(0x0A1F18)   // cards / buttons

LV_FONT_DECLARE(font_clock)     // Montserrat Light 170px, digits + ':'
LV_FONT_DECLARE(font_big)       // Montserrat Light 72px, digits . : - + ° C F
LV_FONT_DECLARE(font_icons_64)
LV_FONT_DECLARE(font_icons_26)

#define F_SMALL  (&lv_font_montserrat_16)
#define F_BODY   (&lv_font_montserrat_20)
#define F_LABEL  (&lv_font_montserrat_24)
#define F_MED    (&lv_font_montserrat_28)
#define F_LARGE  (&lv_font_montserrat_32)
#define F_XL     (&lv_font_montserrat_48)

// Page builders (each fills one tileview tile)
void page_face_create(lv_obj_t *parent);
void page_face_tick(void);
void page_weather_create(lv_obj_t *parent);
void page_weather_refresh(void);
void page_stopwatch_create(lv_obj_t *parent);
void page_stopwatch_tick(void);
void page_timer_create(lv_obj_t *parent);
void page_timer_tick(void);
bool page_timer_alarm_active(void);
void page_timer_alarm_dismiss(void);
void page_settings_create(lv_obj_t *parent);
void page_settings_tick(void);

int ui_current_page(void);

// Shared helpers (ui_main.cpp)
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);
lv_obj_t *ui_round_button(lv_obj_t *parent, int size, bool primary, const char *symbol);
void ui_button_set_primary(lv_obj_t *btn, bool primary);
lv_obj_t *ui_page_title(lv_obj_t *parent, const char *text);
void ui_battery_symbol(char *out, int pct, bool charging);
