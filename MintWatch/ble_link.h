#pragma once
#include <stdbool.h>

// GATT protocol (see README / companion apps):
//   Service  4d494e54-0001-4a8b-9c3e-574154434831
//   RX (write)        ...-0002-...  UTF-8 JSON commands, up to 512 bytes
//   TX (read/notify)  ...-0003-...  {"bat":82,"chg":false,"fw":"1.0.0"}
//
// Commands:
//   {"t":1765000000,"tz":-21600}                  set UTC time + UTC offset (s)
//   {"w":{"c":"Austin","t":72,"h":78,"l":61,"k":2,"d":1,"hu":48,"ws":9,
//         "u":"F","wu":"mph","f":[[61,70,58],[3,66,52],[0,74,55],[95,80,63]]}}
//        c city, t temp, h/l today's high/low, k WMO code, d is-day,
//        hu humidity %, ws wind, u temp unit, wu wind unit, f = next days [code,hi,lo]
//   {"find":1}                                     beep so you can find the watch

#define MINT_SVC_UUID "4d494e54-0001-4a8b-9c3e-574154434831"
#define MINT_RX_UUID  "4d494e54-0002-4a8b-9c3e-574154434831"
#define MINT_TX_UUID  "4d494e54-0003-4a8b-9c3e-574154434831"

void ble_init(const char *name);
bool ble_is_connected(void);
void ble_poll(void);                         // main loop: apply queued commands
void ble_publish_status(int battery_pct, bool charging);
