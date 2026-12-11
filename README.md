# MintWatchOS

Smartwatch firmware for the **Waveshare ESP32-S3-Touch-AMOLED-2.06**: mint on true black, with a minimal interface. The iPhone sets the time and sends weather over Bluetooth LE.

![Overview](docs/screenshots/overview.png)

## Features

| Page | What it does |
|---|---|
| **Watch face** | Large stacked hours and minutes, a seconds progress line, the date, battery and Bluetooth status, and the current weather. 12 h or 24 h. |
| **Weather** | Current temperature and condition, today's high and low, humidity, wind, a 4-day outlook, and how long ago it updated. |
| **Stopwatch** | Hundredths of a second, laps with split and total times. Keeps running while the screen is off. |
| **Timer** | Hour, minute and second rollers, plus 1, 5, 10 and 25 minute presets. Shows a countdown ring with pause and cancel. When it ends, a full-screen alarm beeps through the speaker until you tap it, or for at most 60 s. |
| **Settings** | Brightness, screen timeout (10 s, 15 s, 30 s, 1 m), 24-hour time, timer sound, Bluetooth and battery status. Saved to flash. |

Swipe left and right to move between pages.

**Buttons**
- **PWR**, short press: turn the screen on or off. A long press is the AXP2101's hardware power-off.
- **BOOT**: go back to the watch face, or stop the alarm.

**Waking the screen:** tap it, or press either button. The tap that wakes the screen does not count as a button press.

**Other behaviour**
- The time is kept in the PCF85063 RTC, so it survives reboots.
- The screen turns off after the timeout you set, and the CPU drops to 80 MHz while it is off.

## Flashing

### Esptool Via Firmware File  (recommended)
```bash
python3 -m venv venv        # Create virtual environment
source venv/bin/activate    # Activate virtual environment
pip install esptool         # install esptool
```
1. Put device into bootloader mode (hold boot while connecting)
2. Identify device file
```bash
ls /dev | grep -E 'ttyACM*|ttyUSB*'
```
3. Flash firmware file
```bash
esptool --chip esp32s3 --port /dev/[device] --baud 115200 write-flash 0x0 MintWatchOS.bin
```

### PlatformIO
```bash
pio run -t upload        # builds and flashes over USB-C
pio device monitor       # serial log (115200)
```
`platformio.ini` pins every library version and uses the pioarduino platform, which provides Arduino-ESP32 core 3.x.

### Arduino IDE
1. Install the **esp32 by Espressif** board package, version 3.x.
2. Install these libraries:
   - GFX Library for Arduino **1.6.0**
   - lvgl **9.3.0**
   - XPowersLib **0.3.0**
   - NimBLE-Arduino **2.x**
   - ArduinoJson **7.x**
3. Copy `MintWatch/lv_conf.h` into your Arduino `libraries/` folder, next to the `lvgl` folder.
4. Open `MintWatch/MintWatch.ino`.
5. Choose these board settings:
   - Board: **ESP32S3 Dev Module**
   - Flash: **16MB**
   - PSRAM: **OPI PSRAM**
   - Partition: **16M Flash (3MB APP/9.9MB FATFS)**
   - USB CDC On Boot: **Enabled**

If the board doesn't show up for flashing, hold **BOOT**, tap **RESET**, then release BOOT.

## Connecting your phone

Neither iOS nor Android has a built-in way to send weather to a third-party watch, so you need a companion. Pick one.

### Android: native app (recommended)
`companion/android/` is a small Kotlin app. It pairs with the watch, syncs the time and weather, and has a Find Watch button. It re-syncs in the background about every 30 minutes, even when the app is closed. It needs Android 8 or newer and does not need Google Play Services.

1. Put this project in a GitHub repository.
2. Open **Actions → Android companion → Run workflow**.
3. Download **MintCompanion-apk** from the run's Artifacts and unzip it to get `app-debug.apk`.
4. Copy the APK to your phone and open it. Allow installing from that source when asked.
5. In the app:
   - Tap **Pair watch** with the watch nearby.
   - Allow the Nearby devices (Bluetooth) permission.
   - Set a city, or tap **Use my location**.

With Android Studio you can also open `companion/android/` and press Run.

Some phone brands (Samsung, Xiaomi, OnePlus and others) aggressively stop background work. If syncs stop while the app is closed, set MintWatch's battery usage to **Unrestricted** in Android Settings.

### Web companion (Android Chrome or iPhone)
The same page works in **Chrome on Android**, with no install. See Option A below for hosting it.

### iPhone

#### Option A: Web companion (no Xcode)
`companion/web/index.html` is one self-contained page.

1. Host it anywhere that serves HTTPS, such as GitHub Pages.
2. Open it on the iPhone in **Bluefy** (free on the App Store). Safari does not support Web Bluetooth.
3. Tap **Connect** and choose `MintWatch-XXXX`.

The page sends the time, your UTC offset and the weather (from GPS or a city you type). It re-syncs every 15 minutes while it is open. It also works in desktop Chrome and Edge.

#### Option B: Native iOS app (automatic background sync)
The Swift sources are in `companion/ios/`. `project.yml` (an XcodeGen spec) describes the Xcode project: permissions, background Bluetooth, and the app icon.

**Without a Mac (GitHub Actions + sideloading):**
1. Put this project in a GitHub repository.
2. On GitHub, open **Actions → iOS companion → Run workflow**. A free macOS build machine compiles the app.
3. When the run finishes, download **MintCompanion-ipa** from its Artifacts and unzip it to get `MintCompanion.ipa`.
4. On a Windows PC, install [Sideloadly](https://sideloadly.io). Plug in the iPhone, drop in the `.ipa`, and sign in with your Apple ID.
5. On the iPhone:
   - Turn on **Settings → Privacy & Security → Developer Mode**.
   - Trust the profile under **Settings → General → VPN & Device Management**.
6. With a free Apple ID the app stops working after 7 days. Re-run Sideloadly to refresh it.

**With a Mac:** run `brew install xcodegen && cd companion/ios && xcodegen generate`, open `MintCompanion.xcodeproj`, choose your team under Signing, and press Run.

After the first connection, iOS reconnects to the watch whenever it is in range, even with the app in the background. The app syncs on every reconnect and every 30 minutes while it is open.

Weather comes from [Open-Meteo](https://open-meteo.com), which is free and needs no API key.

## Bluetooth protocol

The watch advertises as `MintWatch-XXXX` with service `4d494e54-0001-4a8b-9c3e-574154434831`.

| Characteristic | UUID | |
|---|---|---|
| RX | `4d494e54-0002-…` | write, UTF-8 JSON, ≤ 512 bytes |
| TX | `4d494e54-0003-…` | read/notify, `{"bat":82,"chg":false,"fw":"1.0.0"}` |
| Battery Level | standard `0x180F` / `0x2A19` | read/notify, 0–100 (works with any BLE app) |

```jsonc
{"t": 1796573370, "tz": -21600}           // UTC epoch seconds + UTC offset in seconds
{"w": {"c":"Austin","t":72,"h":78,"l":61,"k":2,"d":1,"hu":48,"ws":9,
       "u":"F","wu":"mph","f":[[61,70,58],[3,66,52],[0,74,55],[95,80,63]]}}
{"find": 1}                               // wake the watch and beep
```

Field meanings in the weather message:
- `k`: the [WMO weather code](https://open-meteo.com/en/docs#weathervariables)
- `d`: 1 for day, 0 for night
- `f`: tomorrow onwards, each day as `[code, high, low]`

You can test it with any BLE app such as nRF Connect or LightBlue by writing these strings to RX.

## Project layout

```
MintWatch/            Arduino sketch (also PlatformIO's src_dir)
  MintWatch.ino         setup/loop
  ui_*.cpp              LVGL pages, hardware-independent (they only use hal.h)
  hal_esp32.cpp         hal.h for the watch: PMU, buttons, sleep, settings, time
  hw_display.cpp        CO5300 AMOLED (QSPI), FT3168 touch, LVGL glue
  hw_rtc.cpp            PCF85063 RTC (stores UTC)
  hw_audio.cpp          ES8311 codec + speaker alarm
  ble_link.cpp          NimBLE GATT server + JSON commands
  font_*.c              generated fonts: Montserrat Light 170/72 px, Font Awesome weather icons
companion/web/        Web Bluetooth companion page
companion/android/    Kotlin Android companion app (Gradle project)
companion/ios/        SwiftUI companion app + XcodeGen spec
.github/workflows/    cloud builds: Android APK and unsigned iOS .ipa
tools/sim/            desktop preview: builds the real UI against LVGL and renders PNGs
```

**Desktop preview:** `make -C tools/sim LVGL_DIR=/path/to/lvgl-9.3 && cd tools/sim && ./sim`. It drives the UI through simulated taps and swipes and writes screenshots to `tools/sim/out/`. The screenshots above come from it.

## Status

- **UI:** compiled against LVGL 9.3 and exercised end to end in the desktop preview. Swipes, stopwatch laps, timer presets, the countdown, and alarm dismissal all work there.
- **Hardware layer:** written against the same library versions as Waveshare's own examples, with pins taken from Waveshare's `pin_config.h`. It has **not** been compiled for the ESP32 or run on a real watch yet. Expect to fix small things on the first flash. The serial log reports each subsystem as it starts.
- **Ideas for later:** raise-to-wake using the QMI8658 IMU, a step counter, iPhone notifications over ANCS, and deep sleep.

## Credits and licences

- Fonts: Montserrat (SIL OFL 1.1) and Font Awesome 6 Free Solid (SIL OFL 1.1), converted with `lv_font_conv`.
- `es8311.*`: Espressif Systems, Apache-2.0, taken from Waveshare's example code.
- Weather: Open-Meteo.com (CC BY 4.0).
