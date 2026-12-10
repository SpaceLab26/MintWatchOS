// BLE peripheral (NimBLE-Arduino 2.x) that receives time + weather from the
// iPhone companion. Callbacks run on the NimBLE task, so incoming writes are
// queued and applied on the main loop, where LVGL lives.
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <ArduinoJson.h>
#include <math.h>
#include "config.h"
#include "ble_link.h"
#include "app_state.h"
#include "watch.h"
#include "ui.h"
#include "hal.h"

typedef struct {
    uint16_t len;
    char data[512];
} ble_msg_t;

static QueueHandle_t s_queue;
static NimBLECharacteristic *s_tx;
static NimBLECharacteristic *s_bat;   // standard Battery Level (0x2A19)
static volatile bool s_connected = false;
static volatile bool s_send_status = false;

class ServerCb : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *server, NimBLEConnInfo &info) override {
        s_connected = true;
        // Relaxed connection interval (30-50 ms) to save power
        server->updateConnParams(info.getConnHandle(), 24, 40, 0, 400);
    }
    void onDisconnect(NimBLEServer *server, NimBLEConnInfo &info, int reason) override {
        s_connected = false;
        NimBLEDevice::startAdvertising();
    }
};

class RxCb : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic *chr, NimBLEConnInfo &info) override {
        NimBLEAttValue v = chr->getValue();
        ble_msg_t m;
        m.len = v.length() < sizeof(m.data) ? v.length() : sizeof(m.data) - 1;
        memcpy(m.data, v.data(), m.len);
        m.data[m.len] = 0;
        xQueueSend(s_queue, &m, 0);
    }
};

class TxCb : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic *chr, NimBLEConnInfo &info, uint16_t subValue) override {
        if (subValue) s_send_status = true;
    }
};

void ble_init(const char *name) {
    s_queue = xQueueCreate(4, sizeof(ble_msg_t));
    NimBLEDevice::init(name);

    NimBLEServer *server = NimBLEDevice::createServer();
    server->setCallbacks(new ServerCb());

    NimBLEService *svc = server->createService(MINT_SVC_UUID);
    NimBLECharacteristic *rx = svc->createCharacteristic(
        MINT_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR, 512);
    rx->setCallbacks(new RxCb());
    s_tx = svc->createCharacteristic(MINT_TX_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, 64);
    s_tx->setCallbacks(new TxCb());
    s_tx->setValue("{}");
    svc->start();

    // Standard Battery Service, readable by any BLE app (Android, iOS, nRF Connect)
    NimBLEService *bas = server->createService("180F");
    s_bat = bas->createCharacteristic("2A19", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, 1);
    uint8_t lvl = 0;
    s_bat->setValue(&lvl, 1);
    bas->start();

    // 128-bit service UUID in the advertisement, name in the scan response
    NimBLEAdvertisementData adv;
    adv.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    adv.addServiceUUID(NimBLEUUID(MINT_SVC_UUID));
    NimBLEAdvertisementData scan;
    scan.setName(name);
    NimBLEAdvertising *a = NimBLEDevice::getAdvertising();
    a->setAdvertisementData(adv);
    a->setScanResponseData(scan);
    a->enableScanResponse(true);
    a->start();
    ble_publish_status(hal_battery_pct(), hal_is_charging());
}

bool ble_is_connected(void) { return s_connected; }

static int num(JsonVariantConst v, int dflt) {
    if (v.isNull()) return dflt;
    return (int)lroundf(v.as<float>());
}

static void apply(const ble_msg_t &m) {
    JsonDocument doc;
    if (deserializeJson(doc, m.data, m.len)) {
        Serial.printf("[ble] bad JSON: %s\n", m.data);
        return;
    }

    if (!doc["t"].isNull()) {
        int64_t utc = doc["t"].as<int64_t>();
        if (utc > 1700000000LL) {
            g_settings.tz_offset_s = num(doc["tz"], g_settings.tz_offset_s);
            watch_set_time(utc);
            settings_save();
            Serial.printf("[ble] time synced %lld tz %ld\n", (long long)utc, (long)g_settings.tz_offset_s);
        }
    }

    JsonObjectConst w = doc["w"];
    if (!w.isNull()) {
        weather_t &x = g_weather;
        strlcpy(x.city, w["c"] | "", sizeof x.city);
        x.temp = num(w["t"], 0);
        x.hi = num(w["h"], x.temp);
        x.lo = num(w["l"], x.temp);
        x.code = num(w["k"], 3);
        x.is_day = num(w["d"], 1) != 0;
        x.humidity = num(w["hu"], 0);
        x.wind = num(w["ws"], 0);
        const char *u = w["u"] | "C";
        x.unit = (u[0] == 'F' || u[0] == 'f') ? 'F' : 'C';
        strlcpy(x.wind_unit, w["wu"] | (x.unit == 'F' ? "mph" : "km/h"), sizeof x.wind_unit);
        x.fc_count = 0;
        for (JsonVariantConst d : w["f"].as<JsonArrayConst>()) {
            if (x.fc_count >= WEATHER_FC_DAYS) break;
            forecast_day_t &f = x.fc[x.fc_count++];
            f.code = num(d[0], 3);
            f.hi = num(d[1], 0);
            f.lo = num(d[2], 0);
        }
        x.updated_utc = hal_utc_now();
        x.valid = true;
        ui_weather_updated();
        Serial.printf("[ble] weather %s %d%c\n", x.city, x.temp, x.unit);
    }

    if (num(doc["find"], 0)) {
        hal_wake_screen();
        watch_chirp();
    }
}

void ble_poll(void) {
    ble_msg_t m;
    while (xQueueReceive(s_queue, &m, 0) == pdTRUE) apply(m);
    if (s_send_status) {
        s_send_status = false;
        ble_publish_status(hal_battery_pct(), hal_is_charging());
    }
}

void ble_publish_status(int pct, bool charging) {
    if (!s_tx) return;
    char buf[64];
    int n = snprintf(buf, sizeof buf, "{\"bat\":%d,\"chg\":%s,\"fw\":\"%s\"}", pct, charging ? "true" : "false",
                     MINT_FW_VERSION);
    s_tx->setValue((const uint8_t *)buf, n);
    if (s_connected) s_tx->notify();
    if (s_bat && pct >= 0) {
        uint8_t lvl = (uint8_t)(pct > 100 ? 100 : pct);
        s_bat->setValue(&lvl, 1);
        if (s_connected) s_bat->notify();
    }
}
