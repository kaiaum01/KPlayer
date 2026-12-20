/* Decode local files without depending on the firmware's VLC codec plugins.
 * Only the miniplayer loop owns the decoder, after stopping VLC callbacks. */
#define MA_NO_DEVICE_IO
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MA_NO_THREADING
#define MINIAUDIO_IMPLEMENTATION
#include "vendor/miniaudio.h"

static ma_decoder bg_decoder;
static bool bg_local_active;
static bool bg_local_eof;
static ma_uint64 bg_local_frames;
static float bg_local_cur_gain = 1.0f;
static float bg_local_tgt_gain = 1.0f;
static float bg_local_fade_gain = 1.0f;
static bool bg_local_soft_paused;

static void bg_local_set_soft_paused(bool paused) {
  bg_local_soft_paused = paused;
  bg_local_tgt_gain = paused ? 0.0f : 1.0f;
}

static void bg_local_set_fade_gain(float g) {
  if (g < 0.0f) g = 0.0f;
  if (g > 1.0f) g = 1.0f;
  bg_local_fade_gain = g;
}

static void bg_local_close(void) {
  if (bg_local_active) ma_decoder_uninit(&bg_decoder);
  bg_local_active = false;
  bg_local_soft_paused = false;
  bg_local_cur_gain = 1.0f;
  bg_local_tgt_gain = 1.0f;
  bg_local_fade_gain = 1.0f;
}

static bool bg_local_open(const char *path, long long seek_ms) {
  ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 2, 44100);
  if (ma_decoder_init_file(path, &config, &bg_decoder) != MA_SUCCESS) return false;
  bg_local_active = true;
  bg_local_eof = false;
  bg_local_frames = 0;
  bg_local_soft_paused = false;
  bg_local_cur_gain = 0.0f; /* smooth 30ms fade-in on start */
  bg_local_tgt_gain = 1.0f;
  bg_local_fade_gain = 1.0f;
  if (seek_ms > 0) {
    ma_uint64 frame = (ma_uint64)seek_ms * 441 / 10;
    if (ma_decoder_seek_to_pcm_frame(&bg_decoder, frame) == MA_SUCCESS)
      bg_local_frames = frame;
    else
      ma_decoder_seek_to_pcm_frame(&bg_decoder, 0);
  }
  return true;
}

static unsigned bg_local_queued(void) {
  return kp_amem_dev ? SDL_GetQueuedAudioSize(kp_amem_dev) / 4u : 0;
}

static uint32_t bg_local_seconds(void) {
  unsigned queued = bg_local_queued();
  return bg_local_frames > queued ? (uint32_t)((bg_local_frames - queued) / 44100) : 0;
}

static long long bg_local_pos_ms(void) {
  unsigned queued = bg_local_queued();
  if (bg_local_frames <= queued) return 0;
  return (long long)((bg_local_frames - queued) * 1000ULL / 44100ULL);
}

static bool bg_local_seek_rel(long long delta_ms) {
  if (!bg_local_active) return false;
  long long target_ms = bg_local_pos_ms() + delta_ms;
  if (target_ms < 0) target_ms = 0;
  ma_uint64 frame = (ma_uint64)target_ms * 441 / 10;
  if (ma_decoder_seek_to_pcm_frame(&bg_decoder, frame) != MA_SUCCESS) return false;
  bg_local_frames = frame;
  bg_local_eof = false;
  bg_local_cur_gain = 0.0f; /* avoid click after seek */
  kp_amem_flush(NULL, 0);
  return true;
}

/* Keep about 140 ms buffered. Smooth ~30 ms pause/resume & sleep-fade ramp prevents clicks. */
static libvlc_state_t bg_local_pump(void) {
  if (kp_amem_error[0]) return libvlc_Error;
  if (bg_local_soft_paused && bg_local_cur_gain <= 0.0005f) {
    return libvlc_Paused;
  }
  const float ramp_step = 1.0f / 1323.0f; /* ~30 ms at 44.1 kHz */
  int16_t pcm[2048];
  for (int i = 0; i < 6 && !bg_local_eof && bg_local_queued() < 6144; ++i) {
    ma_uint64 frames = 0;
    ma_result rc = ma_decoder_read_pcm_frames(&bg_decoder, pcm, 1024, &frames);
    if (rc != MA_SUCCESS && rc != MA_AT_END) return libvlc_Error;
    if (frames) {
      if (bg_local_cur_gain != bg_local_tgt_gain || bg_local_fade_gain < 0.9995f) {
        for (ma_uint64 f = 0; f < frames; ++f) {
          if (bg_local_cur_gain < bg_local_tgt_gain) {
            bg_local_cur_gain += ramp_step;
            if (bg_local_cur_gain > bg_local_tgt_gain) bg_local_cur_gain = bg_local_tgt_gain;
          } else if (bg_local_cur_gain > bg_local_tgt_gain) {
            bg_local_cur_gain -= ramp_step;
            if (bg_local_cur_gain < bg_local_tgt_gain) bg_local_cur_gain = bg_local_tgt_gain;
          }
          float g = bg_local_cur_gain * bg_local_fade_gain;
          pcm[f * 2] = (int16_t)((float)pcm[f * 2] * g);
          pcm[f * 2 + 1] = (int16_t)((float)pcm[f * 2 + 1] * g);
        }
      }
      unsigned before = kp_amem_packets;
      kp_amem_play(NULL, pcm, (unsigned)frames, 0);
      if (kp_amem_packets == before) return libvlc_Error;
      bg_local_frames += frames;
    }
    bg_local_eof = rc == MA_AT_END || !frames;
    if (bg_local_soft_paused && bg_local_cur_gain <= 0.0005f) break;
  }
  if (bg_local_eof && !bg_local_queued())
    return bg_local_frames ? libvlc_Ended : libvlc_Error;
  return libvlc_Playing;
}
