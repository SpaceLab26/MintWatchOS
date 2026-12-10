#include <Arduino.h>
#include <Wire.h>
#include <time.h>
#include "config.h"
#include "hw_rtc.h"

static uint8_t bcd2bin(uint8_t v) { return (v & 0x0F) + (v >> 4) * 10; }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

// Days since 1970-01-01 for a proleptic Gregorian date (H. Hinnant's algorithm).
int64_t utc_from_civil(int y, int m, int d, int h, int mi, int s) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = era * 146097 + (int64_t)doe - 719468;
    return days * 86400 + h * 3600 + mi * 60 + s;
}

bool rtc_read_utc(int64_t *utc) {
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x04);  // Seconds register; time block is 0x04..0x0A
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)RTC_ADDR, (uint8_t)7) != 7) return false;
    uint8_t r[7];
    for (int i = 0; i < 7; i++) r[i] = Wire.read();
    if (r[0] & 0x80) return false;  // OS flag: oscillator stopped, time not trustworthy
    int year = 2000 + bcd2bin(r[6]);
    if (year < 2024) return false;
    *utc = utc_from_civil(year, bcd2bin(r[5] & 0x1F), bcd2bin(r[3] & 0x3F),
                          bcd2bin(r[2] & 0x3F), bcd2bin(r[1] & 0x7F), bcd2bin(r[0] & 0x7F));
    return true;
}

bool rtc_write_utc(int64_t utc) {
    time_t t = (time_t)utc;
    struct tm tm;
    gmtime_r(&t, &tm);

    // Control_1: make sure the clock runs (STOP=0) in 24 h mode (12_24=0)
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x00);
    if (Wire.endTransmission(false) != 0) return false;
    Wire.requestFrom((uint8_t)RTC_ADDR, (uint8_t)1);
    uint8_t ctrl = Wire.available() ? Wire.read() : 0;
    ctrl &= ~((1 << 5) | (1 << 1));
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x00);
    Wire.write(ctrl);
    Wire.endTransmission();

    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x04);
    Wire.write(bin2bcd(tm.tm_sec));          // writing seconds also clears OS
    Wire.write(bin2bcd(tm.tm_min));
    Wire.write(bin2bcd(tm.tm_hour));
    Wire.write(bin2bcd(tm.tm_mday));
    Wire.write(tm.tm_wday);
    Wire.write(bin2bcd(tm.tm_mon + 1));
    Wire.write(bin2bcd(tm.tm_year % 100));
    return Wire.endTransmission() == 0;
}
