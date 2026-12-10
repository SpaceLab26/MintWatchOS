#pragma once
// ---------------------------------------------------------------------------
// MintOS — firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.06
// Board pin map (from Waveshare's board_config/pin_config.h and examples)
// ---------------------------------------------------------------------------

#define MINT_FW_VERSION "1.0.0"
#define MINT_DEVICE_PREFIX "MintWatch"

// Display: CO5300 AMOLED over QSPI, 410 x 502
#define LCD_SDIO0 4
#define LCD_SDIO1 5
#define LCD_SDIO2 6
#define LCD_SDIO3 7
#define LCD_SCLK 11
#define LCD_CS 12
#define LCD_RESET 8
#define LCD_WIDTH 410
#define LCD_HEIGHT 502
#define LCD_COL_OFFSET 22

// Shared I2C bus: FT3168 touch (0x38), PCF85063 RTC (0x51),
// AXP2101 PMU (0x34), ES8311 codec (0x18), QMI8658 IMU (0x6B)
#define IIC_SDA 15
#define IIC_SCL 14
#define TP_INT 38
#define TP_RESET 9
#define TOUCH_ADDR 0x38
#define RTC_ADDR 0x51

// Audio: ES8311 codec + speaker amplifier
#define I2S_BCLK 41
#define I2S_WS 45
#define I2S_DOUT 40
#define I2S_DIN 42
#define I2S_MCLK 16
#define SPK_PA_EN 46

// BOOT button (active low)
#define BTN_BOOT 0
