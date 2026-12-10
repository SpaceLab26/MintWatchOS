#pragma once
#include <stdbool.h>

bool audio_init(void);          // ES8311 codec + I2S + speaker amp
void audio_alarm(bool on);      // start/stop the repeating alarm pattern
void audio_chirp(void);         // short confirmation beep
