#include "app_state.h"
#include "icons.h"

weather_t g_weather = {};
settings_t g_settings = {};

void settings_defaults(settings_t *s) {
    s->brightness = 70;
    s->timeout_s = 15;
    s->use24h = false;
    s->sound = true;
    s->tz_offset_s = 0;
}

// WMO weather interpretation codes (used by Open-Meteo).
const char *weather_icon(int code, bool is_day) {
    if (code == 0) return is_day ? ICON_SUN : ICON_MOON;
    if (code == 1 || code == 2) return is_day ? ICON_CLOUD_SUN : ICON_CLOUD_MOON;
    if (code == 3) return ICON_CLOUD;
    if (code == 45 || code == 48) return ICON_FOG;
    if (code >= 51 && code <= 57) return ICON_CLOUD_RAIN;
    if (code >= 61 && code <= 67) return ICON_SHOWERS;
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return ICON_SNOW;
    if (code >= 80 && code <= 82) return is_day ? ICON_SUN_RAIN : ICON_CLOUD_RAIN;
    if (code >= 95) return ICON_STORM;
    return ICON_CLOUD;
}

const char *weather_text(int code) {
    switch (code) {
        case 0: return "Clear";
        case 1: return "Mostly clear";
        case 2: return "Partly cloudy";
        case 3: return "Overcast";
        case 45: case 48: return "Fog";
        case 51: case 53: case 55: return "Drizzle";
        case 56: case 57: return "Freezing drizzle";
        case 61: return "Light rain";
        case 63: return "Rain";
        case 65: return "Heavy rain";
        case 66: case 67: return "Freezing rain";
        case 71: return "Light snow";
        case 73: return "Snow";
        case 75: return "Heavy snow";
        case 77: return "Snow grains";
        case 80: case 81: return "Showers";
        case 82: return "Heavy showers";
        case 85: case 86: return "Snow showers";
        case 95: return "Thunderstorm";
        case 96: case 99: return "Storm & hail";
        default: return "--";
    }
}
