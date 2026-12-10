// Alarm beeps through the ES8311 codec and the on-board speaker.
// Tone generation runs in its own task so the UI never blocks on I2S.
#include <Arduino.h>
#include <ESP_I2S.h>
#include "config.h"
#include "hw_audio.h"
#include "es8311.h"

#define SAMPLE_RATE 16000
#define CHUNK_FRAMES 320          // 20 ms
#define TONE_HZ 2000              // 8 samples per period -> chunk holds whole periods

static I2SClass s_i2s;
static bool s_ok = false;
static volatile bool s_alarm = false;
static volatile bool s_chirp = false;
static int16_t s_tone[CHUNK_FRAMES * 2];
static int16_t s_silence[CHUNK_FRAMES * 2];

static bool codec_init(void) {
    es8311_handle_t es = es8311_create(0, ES8311_ADDRESS_0);
    if (!es) return false;
    const es8311_clock_config_t clk = {
        .mclk_inverted = false,
        .sclk_inverted = false,
        .mclk_from_mclk_pin = true,
        .mclk_frequency = SAMPLE_RATE * 256,
        .sample_frequency = SAMPLE_RATE,
    };
    if (es8311_init(es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
    es8311_sample_frequency_config(es, clk.mclk_frequency, clk.sample_frequency);
    es8311_microphone_config(es, false);
    es8311_voice_volume_set(es, 80, NULL);
    return true;
}

static void play_ms(const int16_t *buf, int ms) {
    for (int t = 0; t < ms; t += 20) s_i2s.write((const uint8_t *)buf, sizeof(s_tone));
}

static void audio_task(void *) {
    for (;;) {
        if (s_chirp) {
            s_chirp = false;
            digitalWrite(SPK_PA_EN, HIGH);
            play_ms(s_tone, 60);
            play_ms(s_silence, 60);
            digitalWrite(SPK_PA_EN, LOW);
        }
        if (s_alarm) {
            digitalWrite(SPK_PA_EN, HIGH);
            while (s_alarm) {
                for (int i = 0; i < 3 && s_alarm; i++) {   // beep-beep-beep ... pause
                    play_ms(s_tone, 120);
                    play_ms(s_silence, 100);
                }
                for (int i = 0; i < 30 && s_alarm; i++) play_ms(s_silence, 20);
            }
            play_ms(s_silence, 40);
            digitalWrite(SPK_PA_EN, LOW);
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}

bool audio_init(void) {
    pinMode(SPK_PA_EN, OUTPUT);
    digitalWrite(SPK_PA_EN, LOW);

    for (int i = 0; i < CHUNK_FRAMES; i++) {
        float ph = 2.0f * PI * TONE_HZ * i / SAMPLE_RATE;
        int16_t v = (int16_t)(sinf(ph) * 14000);
        s_tone[2 * i] = s_tone[2 * i + 1] = v;
    }
    memset(s_silence, 0, sizeof(s_silence));

    s_i2s.setPins(I2S_BCLK, I2S_WS, I2S_DOUT, I2S_DIN, I2S_MCLK);
    if (!s_i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH))
        return false;
    if (!codec_init()) return false;
    xTaskCreatePinnedToCore(audio_task, "audio", 3072, NULL, 2, NULL, 1);
    s_ok = true;
    return true;
}

void audio_alarm(bool on) { if (s_ok) s_alarm = on; }
void audio_chirp(void) { if (s_ok) s_chirp = true; }
