#pragma once
// Plain data shared between the UI, the BLE link and the hardware layer.
// Everything here is only touched from the main loop task.
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WEATHER_FC_DAYS 4

typedef struct {
    int8_t code;   // WMO weather code
    int16_t hi;
    int16_t lo;
} forecast_day_t;

typedef struct {
    bool valid;
    int64_t updated_utc;      // when the watch received it
    char city[32];
    int16_t temp;             // already in the phone's unit
    int16_t hi;
    int16_t lo;
    int8_t code;              // WMO weather code (Open-Meteo / WeatherKit mapped)
    bool is_day;
    uint8_t humidity;         // %
    int16_t wind;             // in wind_unit
    char unit;                // 'C' or 'F'
    char wind_unit[6];        // "km/h", "mph"
    uint8_t fc_count;
    forecast_day_t fc[WEATHER_FC_DAYS];  // fc[0] = tomorrow
} weather_t;

typedef struct {
    uint8_t brightness;   // 5..100 %
    uint16_t timeout_s;   // screen-off timeout
    bool use24h;
    bool sound;
    int32_t tz_offset_s;  // local offset from UTC, pushed by the phone
} settings_t;

extern weather_t g_weather;
extern settings_t g_settings;

void settings_defaults(settings_t *s);

// Weather helpers (shared by watch face + weather page)
const char *weather_icon(int code, bool is_day);
const char *weather_text(int code);

#ifdef __cplusplus
}
#endif
