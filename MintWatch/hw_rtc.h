#pragma once
#include <stdint.h>
#include <stdbool.h>

// PCF85063 real-time clock. The RTC always holds UTC.
bool rtc_read_utc(int64_t *utc);   // false if the clock lost power / is unset
bool rtc_write_utc(int64_t utc);
int64_t utc_from_civil(int y, int mon, int d, int h, int mi, int s);  // mon 1..12
