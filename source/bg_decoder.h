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

static void bg_local_close(void) {
  if (bg_local_active) ma_decoder_uninit(&bg_decoder);
  bg_local_active = false;
}

static bool bg_local_open(const char *path, long long seek_ms) {
  ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 2, 44100);
  if (ma_decoder_init_file(path, &config, &bg_decoder) != MA_SUCCESS) return false;
  bg_local_active = true;
  bg_local_eof = false;
  bg_local_frames = 0;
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

/* Keep about 140 ms buffered. Never scan an entire MP3 for duration on boot. */
static libvlc_state_t bg_local_pump(void) {
  if (kp_amem_error[0]) return libvlc_Error;
  int16_t pcm[2048];
  for (int i = 0; i < 6 && !bg_local_eof && bg_local_queued() < 6144; ++i) {
    ma_uint64 frames = 0;
    ma_result rc = ma_decoder_read_pcm_frames(&bg_decoder, pcm, 1024, &frames);
    if (rc != MA_SUCCESS && rc != MA_AT_END) return libvlc_Error;
    if (frames) {
      unsigned before = kp_amem_packets;
      kp_amem_play(NULL, pcm, (unsigned)frames, 0);
      if (kp_amem_packets == before) return libvlc_Error;
      bg_local_frames += frames;
    }
    bg_local_eof = rc == MA_AT_END || !frames;
  }
  if (bg_local_eof && !bg_local_queued())
    return bg_local_frames ? libvlc_Ended : libvlc_Error;
  return libvlc_Playing;
}
