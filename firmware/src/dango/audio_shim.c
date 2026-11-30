// ============================================================
//  上游 audio.h / pet_audio.h 的垫片
//
//  上游 19 款小游戏与旅行/RPG 会调 audio_play()/pet_audio_play() 放音效，
//  素材是他们自己那套 PCM（assets/*.pcm，几十 MB）。本机的音频通道被
//  ESP32-audioI2S + 小智全双工完全占用（48 kHz 立体声、Core0 单任务），
//  再插一路播放会把这个已经调好的链路搞乱。
//
//  所以这里全部做成静音桩：函数签名和状态都真实维护（enabled/volume 可读可写，
//  方便以后接），但不产生声音。想听声音就自己往 audio_play() 里塞提示音。
// ============================================================
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "audio.h"
#include "pet_audio.h"

static bool    s_enabled = true;
static uint8_t s_volume  = 70;

esp_err_t audio_init(bool enabled) {
  s_enabled = enabled;
  return ESP_OK;
}

void     audio_set_enabled(bool enabled) { s_enabled = enabled; }
bool     audio_enabled(void)             { return s_enabled; }
void     audio_set_volume(uint8_t percent) { s_volume = percent; }
uint8_t  audio_volume(void)              { return s_volume; }

void audio_play(audio_fx_t effect)       { (void)effect; }
void audio_play_pcm16le(const uint8_t *samples, size_t sample_count,
                        uint32_t sample_rate) {
  (void)samples; (void)sample_count; (void)sample_rate;
}
void audio_set_bgm(audio_bgm_t bgm)      { (void)bgm; }
void audio_stop_bgm(void)                {}
void audio_play_tone(uint16_t frequency_hz, uint16_t duration_ms) {
  (void)frequency_hz; (void)duration_ms;
}
void audio_shutdown(void)                {}

void pet_audio_reset(void)               {}
void pet_audio_play(pet_voice_t voice)   { (void)voice; }
void pet_audio_update_home(const pet_state_t *pet, uint32_t now_ms,
                           bool allowed, uint32_t *speech_until_ms) {
  (void)pet; (void)now_ms; (void)allowed;
  if (speech_until_ms) *speech_until_ms = 0;
}
