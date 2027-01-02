/* One SDL owner. FFmpeg writes PCM to fd 1 and video to fd 3. Two bounded
 * pipes provide backpressure without blocking the UI or creating a window. */
#ifndef KP_YT_DECODER_H
#define KP_YT_DECODER_H
#ifndef KP_FFMPEG
#define KP_FFMPEG "./kp-ffmpeg"
#endif
#define YD_W 512
#define YD_H 288
#define YD_BYTES (YD_W * YD_H * 4)
static struct {
  pid_t pid;
  int audio, picture;
  pthread_t audio_thread, picture_thread;
  bool audio_started, picture_started, music, active, reaped, success;
  atomic_bool stop, hold, error, audio_done, picture_done;
  atomic_llong samples, frames;
  long long base, duration;
  char input[PATH_MAX], audio_input[160];
  bool reported, network;
  uint32_t started;
} yd;

static void yd_event(const char *name, long long value, bool reset) {
  FILE *f = fopen(".youtube-diagnostic", reset ? "w" : "a");
  if (!f) return;
  if (reset || (fseek(f, 0, SEEK_END) == 0 && ftell(f) < 16384))
    fprintf(f, "YT %s %lld\n", name, value);
  fclose(f);
}

static long long yd_clock(void) {
  long long n = atomic_load(&yd.samples);
  if (kp_amem_dev && SDL_GetQueuedAudioSize) n -= SDL_GetQueuedAudioSize(kp_amem_dev) / 4u;
  return yd.base + (n > 0 ? n * 1000 / 44100 : 0);
}

static int yd_read(int fd, unsigned char *buf, int size) {
  int have = 0;
  while (!yd.stop && have < size) {
    ssize_t n = read(fd, buf + have, (size_t)(size - have));
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) break;
    have += (int)n;
  }
  return have;
}

static void *yd_audio(void *unused) {
  (void)unused;
  unsigned char pcm[16384];
  while (!yd.stop) {
    int bytes = yd_read(yd.audio, pcm, sizeof(pcm));
    if (bytes < 4) break;
    /* Keep ~1.5s of PCM queued for Wi-Fi hiccup resilience; yd_clock() compensates dynamically. */
    while (!yd.stop && (yd.hold || SDL_GetQueuedAudioSize(kp_amem_dev) > 264600u))
      SDL_Delay(5);
    if (yd.stop) break;
    if (SDL_QueueAudio(kp_amem_dev, pcm, (Uint32)bytes) != 0) { yd.error = true; break; }
    yd.samples += bytes / 4;
  }
  yd.audio_done = true;
  return NULL;
}

static void *yd_video(void *unused) {
  (void)unused;
  unsigned char *buf = malloc(YD_BYTES);
  if (!buf) yd.error = true;
  while (buf && !yd.stop && yd_read(yd.picture, buf, YD_BYTES) == YD_BYTES) {
    long long target = yd.frames * 1000 / 24;
    /* Cap waits so demuxers with sparse audio can still reach the next packet. */
    int waited = 0;
    while (!yd.stop && (yd.hold || (yd.samples && !yd.audio_done &&
           target > yd_clock() - yd.base + 25 && waited < 25))) {
      SDL_Delay(4);
      if (!yd.hold) waited++;
    }
    if (yd.stop) break;
    yd.frames++;
    if (target + 140 < yd_clock() - yd.base && !yd.audio_done) continue;
    pthread_mutex_lock(&video.mutex);
    memcpy(video.pixels, buf, YD_BYTES);
    video.ready = true;
    pthread_mutex_unlock(&video.mutex);
  }
  free(buf);
  yd.picture_done = true;
  return NULL;
}

static void yd_close(void) {
  if (!yd.active) return;
  yd.stop = true;
  if (yd.pid > 0 && !yd.reaped) {
    kill(yd.pid, SIGKILL);
    while (waitpid(yd.pid, NULL, 0) < 0 && errno == EINTR) {}
  }
  if (yd.audio_started) pthread_join(yd.audio_thread, NULL);
  if (yd.picture_started) pthread_join(yd.picture_thread, NULL);
  if (yd.audio >= 0) close(yd.audio);
  if (yd.picture >= 0) close(yd.picture);
  bool bridge = kp_amem_active;
  kp_amem_shutdown();
  kp_amem_active = bridge;
  if (yd.network) {
    yd_event("PCM", yd.samples, false);
    if (!yd.music) yd_event("FRAMES", yd.frames, false);
  }
  yd.active = false;
}

static void yd_pause(bool hold) {
  if (!yd.active) return;
  if (!hold && (!yd.samples || !yd.frames)) yd.started = SDL_GetTicks();
  yd.hold = hold;
  SDL_PauseAudioDevice(kp_amem_dev, hold ? 1 : 0);
}

static bool yd_start_pair(const char *input, const char *audio_input, bool music, long long offset, long long length) {
  char saved[PATH_MAX], second[160];
  snprintf(second, sizeof(second), "%s", audio_input);
  snprintf(saved, sizeof(saved), "%s", input);
  yd_close();
  memset(&yd, 0, sizeof(yd));
  yd.active = true;
  yd.audio = yd.picture = -1;
  yd.music = music;
  yd.network = !strncmp(saved, "http://127.0.0.1:", 17);
  if (yd.network) yd_event("OPEN", offset, false);
  snprintf(yd.audio_input, sizeof(yd.audio_input), "%s", second);
  if (offset < 0) offset = 0;
  yd.base = offset;
  yd.duration = length;
  snprintf(yd.input, sizeof(yd.input), "%s", saved);
  int a[2] = {-1,-1}, v[2] = {-1,-1};
  if (!SDL_GetQueuedAudioSize || !SDL_ClearQueuedAudio) goto fail;
  pthread_mutex_lock(&kp_amem_mutex);
  kp_amem_open_locked();
  pthread_mutex_unlock(&kp_amem_mutex);
  if (!kp_amem_dev) {
    if (yd.network) yd_event("AUDIO_ERROR", 0, false);
    fprintf(stderr,"YouTube SDL audio: %s\n", SDL_GetError());
    goto fail;
  }
  SDL_ClearQueuedAudio(kp_amem_dev);
  SDL_PauseAudioDevice(kp_amem_dev, 0);
  if (pipe(a) || (!music && pipe(v))) goto fail;
  if (!music) {
    unsigned char *pixels = calloc(1, YD_BYTES);
    if (!pixels) goto fail;
    pthread_mutex_lock(&video.mutex);
    free(video.pixels);
    video.pixels = pixels;
    video.width = YD_W;
    video.height = YD_H;
    video.pitch = YD_W * 4;
    video.ready = false;
    pthread_mutex_unlock(&video.mutex);
  }
  char start[48];
  snprintf(start,sizeof(start),"%lld.%03lld",offset/1000,offset%1000);
  char *args[80] = {KP_FFMPEG, "-hide_banner", "-loglevel", "error", "-nostdin",
                    "-threads", "2"};
  int n = 7;
  for (int i = 0; i < (yd.audio_input[0] ? 2 : 1); i++) {
    if (yd.network) {
      args[n++] = "-reconnect";
      args[n++] = "1";
      args[n++] = "-reconnect_streamed";
      args[n++] = "1";
      args[n++] = "-reconnect_delay_max";
      args[n++] = "2";
      args[n++] = "-probesize";
      args[n++] = music ? "131072" : "262144";
      args[n++] = "-analyzeduration";
      args[n++] = music ? "1000000" : "1500000";
      args[n++] = "-fflags";
      args[n++] = "+discardcorrupt";
    }
    if (!music && i == 0) {
      args[n++] = "-skip_loop_filter";
      args[n++] = "all";
    }
    if (offset > 0) {
      args[n++] = "-ss";
      args[n++] = start;
    }
    args[n++] = "-i";
    args[n++] = i ? yd.audio_input : yd.input;
  }
  if (music) {
    char *outputs[] = {
      "-map",yd.audio_input[0] ? "1:a:0" : "0:a:0", "-vn",
      "-ac","2", "-ar","44100", "-c:a","pcm_s16le", "-f","s16le","pipe:1",NULL};
    for (int i = 0; outputs[i]; i++) args[n++] = outputs[i];
  } else {
    char *outputs[] = {
      "-map",yd.audio_input[0] ? "1:a:0" : "0:a:0",
      "-ac","2", "-ar","44100", "-c:a","pcm_s16le", "-f","s16le","pipe:1",
      "-map","0:v:0", "-vf","fps=24,scale=512:288:force_original_aspect_ratio=decrease:flags=fast_bilinear,pad=512:288:(ow-iw)/2:(oh-ih)/2",
      "-threads","1","-pix_fmt","bgra","-c:v","rawvideo","-f","rawvideo","pipe:3",NULL};
    for (int i = 0; outputs[i]; i++) args[n++] = outputs[i];
  }
  posix_spawn_file_actions_t actions;
  if (posix_spawn_file_actions_init(&actions)) goto fail;
  int err = 0;
  for (int i=0; i<2; i++) {
    if (fcntl(a[i], F_SETFD, FD_CLOEXEC) < 0 ||
        (!music && fcntl(v[i], F_SETFD, FD_CLOEXEC) < 0)) err = errno;
  }
  if (!err) err = posix_spawn_file_actions_adddup2(&actions,a[1],1);
  if (!err && !music) err = posix_spawn_file_actions_adddup2(&actions,v[1],3);
  if (!err) err = posix_spawn(&yd.pid,args[0],&actions,NULL,args,environ);
  posix_spawn_file_actions_destroy(&actions);
  if (err) {
    fprintf(stderr, "YouTube FFmpeg: %s\n",strerror(err));
    if (yd.network) yd_event("SPAWN", err, false);
    yd.pid = 0;
    goto fail;
  }
  yd.audio = a[0]; a[0] = -1; close(a[1]); a[1] = -1;
  if (!music) { yd.picture = v[0]; v[0] = -1; close(v[1]); v[1] = -1; }
  if (pthread_create(&yd.audio_thread,NULL,yd_audio,NULL)) goto fail;
  yd.audio_started = true;
  if (!music) {
    if (pthread_create(&yd.picture_thread,NULL,yd_video,NULL)) goto fail;
    yd.picture_started = true;
  }
  yd.started = SDL_GetTicks();
  return true;
fail:
  for (int i=0;i<2;i++) {
    if (a[i]>=0) close(a[i]);
    if (v[i]>=0) close(v[i]);
  }
  yd_close();
  return false;
}

static bool yd_start(const char *input, bool music, long long offset, long long length) {
  return yd_start_pair(input, "", music, offset, length);
}

static libvlc_state_t yd_state(void) {
  if (yd.network && !yd.reported && yd.samples && (yd.music || yd.frames)) {
    yd_event("READY", SDL_GetTicks() - yd.started, false);
    yd.reported = true;
  }
  if (yd.error) return libvlc_Error;
  if (yd.hold) return libvlc_Paused;
  if (!yd.reaped && yd.pid > 0) {
    int status = 0;
    pid_t r = waitpid(yd.pid,&status,WNOHANG);
    if (r > 0 || (r < 0 && errno != EINTR)) {
      yd.reaped = true;
      if (yd.network) yd_event("EXIT", r > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : -1, false);
      yd.success = r > 0 && WIFEXITED(status) && !WEXITSTATUS(status);
    }
  }
  if (!yd.reaped || !yd.audio_done || (!yd.music && !yd.picture_done) ||
      SDL_GetQueuedAudioSize(kp_amem_dev)) return libvlc_Playing;
  fprintf(stderr,"YouTube FFmpeg: %lld samples, %lld frames, exit=%d\n",
          (long long)yd.samples,(long long)yd.frames,yd.success);
  return yd.success && yd.samples && (yd.music || yd.frames) ? libvlc_Ended : libvlc_Error;
}
#endif
