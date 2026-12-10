// CO5300 AMOLED (QSPI) via Arduino_GFX, FT3168 touch, and the LVGL glue.
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include "config.h"
#include "hw_display.h"

static Arduino_DataBus *s_bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
// The public GFX Library 1.6.0 constructor has an extra `ips` argument after
// rotation; Waveshare's bundled copy does not. Passing the wrong form compiles
// silently (ints convert to bool) but sets width/height to garbage.
#ifdef CO5300_MAXWIDTH  // public library
static Arduino_CO5300 *s_gfx = new Arduino_CO5300(s_bus, LCD_RESET, 0 /* rotation */, false /* ips */,
                                                   LCD_WIDTH, LCD_HEIGHT, LCD_COL_OFFSET, 0, 0, 0);
#else                   // Waveshare's bundled copy
static Arduino_CO5300 *s_gfx = new Arduino_CO5300(s_bus, LCD_RESET, 0 /* rotation */,
                                                   LCD_WIDTH, LCD_HEIGHT, LCD_COL_OFFSET, 0, 0, 0);
#endif

#define DRAW_LINES 40   // even, see rounder below
static lv_display_t *s_disp;
static bool s_on = true;
static uint8_t s_brightness_pct = 70;
static bool s_block_touch = false;

// ----------------------------------------------------------------- touch
static bool ft3168_read(int16_t *x, int16_t *y) {
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x02);  // TD_STATUS, followed by P1 XH, XL, YH, YL
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)5) != 5) return false;
    uint8_t n = Wire.read() & 0x0F;
    uint8_t xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
    if (n == 0 || n > 2) return false;
    *x = ((xh & 0x0F) << 8) | xl;
    *y = ((yh & 0x0F) << 8) | yl;
    return *x < LCD_WIDTH && *y < LCD_HEIGHT;
}

static void ft3168_init(void) {
    pinMode(TP_INT, INPUT_PULLUP);
    pinMode(TP_RESET, OUTPUT);
    digitalWrite(TP_RESET, LOW);
    delay(20);
    digitalWrite(TP_RESET, HIGH);
    delay(60);
    // Power mode register 0xA5: 1 = monitor (auto low-rate scan when idle,
    // still interrupts on touch). Same mode Waveshare's examples use.
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0xA5);
    Wire.write(0x01);
    Wire.endTransmission();
}

// Used while the screen is off. Only the interrupt line is checked: the
// FT3168 in monitor mode may not answer I2C until a touch wakes it, and the
// failed reads spam "i2cWriteReadNonStop ... ESP_ERR_INVALID_STATE".
bool touch_is_pressed(void) {
    return digitalRead(TP_INT) == LOW;
}

void touch_block_until_release(void) { s_block_touch = true; }

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    static int16_t lx, ly;
    int16_t x, y;
    bool down = ft3168_read(&x, &y);
    if (s_block_touch) {
        if (!down) s_block_touch = false;
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    if (down) { lx = x; ly = y; }
    data->point.x = lx;
    data->point.y = ly;
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// ----------------------------------------------------------------- panel
static volatile uint32_t s_flushes = 0;
uint32_t display_flush_count(void) { return s_flushes; }

static void flush_cb(lv_display_t *disp, const lv_area_t *a, uint8_t *px) {
    s_flushes++;
    s_gfx->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t *)px, lv_area_get_width(a), lv_area_get_height(a));
    lv_display_flush_ready(disp);
}

// The CO5300 needs windows that start on an even pixel and have even size.
static void rounder_cb(lv_event_t *e) {
    lv_area_t *a = (lv_area_t *)lv_event_get_param(e);
    a->x1 &= ~1;
    a->y1 &= ~1;
    a->x2 |= 1;
    a->y2 |= 1;
}

static uint32_t tick_cb(void) { return millis(); }

static uint8_t pct_to_level(uint8_t pct) {
    if (pct > 100) pct = 100;
    return (uint8_t)(10 + (uint32_t)pct * 245 / 100);  // keep a visible floor
}

bool display_init(void) {
    if (!s_gfx->begin()) { Serial.println("[display] gfx begin failed"); return false; }
    s_gfx->fillScreen(0x0000);
    Serial.println("[display] panel ok, touch...");
    s_gfx->setBrightness(pct_to_level(s_brightness_pct));
    ft3168_init();

    lv_init();
    lv_tick_set_cb(tick_cb);
    s_disp = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    size_t bytes = LCD_WIDTH * DRAW_LINES * sizeof(uint16_t);
    void *b1 = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *b2 = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!b1 || !b2) { Serial.printf("[display] buffer alloc failed (%u bytes)\n", (unsigned)bytes); return false; }
    lv_display_set_flush_cb(s_disp, flush_cb);
    lv_display_set_buffers(s_disp, b1, b2, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(s_disp, rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_read_cb);
    return true;
}

void display_set_brightness(uint8_t pct) {
    s_brightness_pct = pct;
    if (s_on) s_gfx->setBrightness(pct_to_level(pct));
}

void display_sleep(void) {
    if (!s_on) return;
    s_gfx->setBrightness(0);
    s_gfx->displayOff();
    s_on = false;
}

void display_wake(void) {
    if (s_on) return;
    s_gfx->displayOn();
    s_on = true;
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(s_disp);  // paint fresh content before lighting the panel
    s_gfx->setBrightness(pct_to_level(s_brightness_pct));
    lv_display_trigger_activity(s_disp);
}

bool display_is_on(void) { return s_on; }
