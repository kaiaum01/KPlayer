#define KP_FFMPEG "../../output/test-ffmpeg"
#define main kplayer_application_main
#include "../source/kplayer.c"
#undef main
#undef NDEBUG
#include <assert.h>
static void test_video(unsigned iw, unsigned ih, unsigned ew, unsigned eh) {
  unsigned pitch = 0, lines = 0;
  char chroma[4];
  void *opaque = NULL, *planes[1];
  assert(format_video(&opaque, chroma, &iw, &ih, &pitch, &lines) == 1);
  assert(iw == ew && ih == eh && pitch >= iw * 4 && pitch % 32 == 0 &&
         lines == ih);
  assert(!memcmp(chroma, "RV32", 4));
  assert((uintptr_t)video.pixels % 32 == 0);
  void *p = lock_video(NULL, planes);
  assert(planes[0] == video.pixels);
  memset(planes[0], 0x55, (size_t)pitch * lines);
  unlock_video(NULL, p, planes);
  assert(video.ready);
  cleanup_video(NULL);
  assert(!video.ready);
}
int main(void) {
  /* Timestamp parsing, multiple timestamps, offset and folder-independent
   * queue. */
  FILE *fixture = fopen("sync.lrc", "w");
  assert(fixture);
  fputs("[ar:Artist]\n[offset:500]\n[00:02.50][00:04.00]Second\n[00:01.00]"
        "First\n",
        fixture);
  fclose(fixture);
  load_lyrics("sync.mp3");
  assert(lyric_count == 3 && lyrics[0].time == 1000 && lyrics[2].time == 4000);
  preview_mode = true;
  preview_now = 2100;
  assert(current_lyric() == 1);
  preview_now = 0;
  assert(current_lyric() == -1);
  preview_mode = false;
  remove("sync.lrc");
  char bytes[40];
  media_ui_format_filesize(0, false, bytes, sizeof(bytes));
  assert(!strcmp(bytes, "-- MB"));
  media_ui_format_filesize(0, true, bytes, sizeof(bytes));
  assert(!strcmp(bytes, "0 KB"));
  media_ui_format_filesize(1, true, bytes, sizeof(bytes));
  assert(!strcmp(bytes, "1 KB"));
  media_ui_format_filesize(512 * 1024, true, bytes, sizeof(bytes));
  assert(!strcmp(bytes, "512 KB"));
  media_ui_format_filesize(1024 * 1024, true, bytes, sizeof(bytes));
  assert(!strcmp(bytes, "1.0 MB"));
  char detected_location[96];
  int detected_offset = 0;
  assert(network_parse_location(
      "{\"status\":\"success\",\"city\":\"Umuarama\",\"region\":\"PR\","
      "\"countryCode\":\"BR\",\"offset\":-10800}",
      detected_location, sizeof(detected_location), &detected_offset));
  assert(!strcmp(detected_location, "Umuarama, PR") &&
         detected_offset == -10800);
  assert(!network_parse_location(
      "{\"status\":\"fail\",\"city\":\"\",\"region\":\"\","
      "\"countryCode\":\"\",\"offset\":0}",
      detected_location, sizeof(detected_location), &detected_offset));
  RadioStation parsed_radio[2];
  int parsed_count = radio_parse_stations(
      "[{\"stationuuid\":\"abc\",\"name\":\"Rádio Teste\","
      "\"url\":\"http://old\",\"url_resolved\":\"http://stream\","
      "\"tags\":\"pop,brasil\",\"country\":\"Brazil\","
      "\"codec\":\"MP3\",\"bitrate\":128,"
      "\"favicon\":\"https://example.org/radio.png\"}]",
      parsed_radio, 2);
  assert(parsed_count == 1 && !strcmp(parsed_radio[0].name, "Rádio Teste") &&
         !strcmp(parsed_radio[0].url, "http://stream") &&
         parsed_radio[0].bitrate == 128 &&
         !strcmp(parsed_radio[0].favicon, "https://example.org/radio.png"));
  char radio_dir[] = "/tmp/kplayer-user-radio-XXXXXX";
  assert(mkdtemp(radio_dir));
  char radio_file[512];
  snprintf(radio_file, sizeof(radio_file), "%s/Ilha.pls", radio_dir);
  FILE *rf = fopen(radio_file, "wb");
  assert(rf); fputs("[Playlist]\nFile1=http://cast.suaradionanet.net:13325/stream\n", rf); fclose(rf);
  char radio_asx[512];
  snprintf(radio_asx, sizeof(radio_asx), "%s/Teste.asx", radio_dir);
  rf = fopen(radio_asx, "wb"); assert(rf);
  fputs("<ASX><ENTRY><REF HREF=\"https://example.org/live?a=1&amp;b=2\"/></ENTRY></ASX>\n", rf); fclose(rf);
  char radio_m3u[512];
  snprintf(radio_m3u, sizeof(radio_m3u), "%s/Lista.m3u", radio_dir);
  rf = fopen(radio_m3u, "wb"); assert(rf);
  fputs("#EXTM3U\n#EXTINF:-1,Station\nhttps://example.org/audio\n", rf); fclose(rf);
  RadioStation user_radios[4];
  int user_count = radio_read_user_folder(radio_dir, user_radios, 4);
  assert(user_count == 3);
  int found_pls = 0, found_asx = 0, found_m3u = 0;
  for (int i = 0; i < user_count; i++) {
    found_pls |= !strcmp(user_radios[i].url, "http://cast.suaradionanet.net:13325/stream");
    found_asx |= !strcmp(user_radios[i].url, "https://example.org/live?a=1&b=2");
    found_m3u |= !strcmp(user_radios[i].url, "https://example.org/audio");
  }
  assert(found_pls && found_asx && found_m3u);
  char iptv_file[512];
  snprintf(iptv_file, sizeof(iptv_file), "%s/tv.m3u", radio_dir);
  rf = fopen(iptv_file, "wb"); assert(rf);
  fputs("#EXTM3U\n#EXTINF:-1 tvg-id=\"test\" tvg-logo=\"https://example.org/logo.png\" group-title=\"Notícias\",Canal Teste\nhttps://example.org/live.m3u8\n#EXTINF:-1,Outro\nhttp://example.org/tv\nlocal.mp4\n", rf);
  fclose(rf);
  IptvChannel channels[4] = {0};
  assert(iptv_read_list(iptv_file, channels, 0, 4) == 2);
  assert(!strcmp(channels[0].name, "Canal Teste") && !strcmp(channels[0].url, "https://example.org/live.m3u8"));
  assert(!strcmp(channels[0].id, "test") && !strcmp(channels[0].logo, "https://example.org/logo.png") && !strcmp(channels[0].group, "Notícias"));
  assert(!channels[1].logo[0] && !channels[1].group[0] && !channels[1].id[0]);
  assert(!strcmp(channels[1].name, "Outro"));
  assert(unlink(iptv_file) == 0);
  assert(unlink(radio_file) == 0 && unlink(radio_asx) == 0 && unlink(radio_m3u) == 0);
  assert(rmdir(radio_dir) == 0);
  /* Exercise unlimited category-by-category IPTV & series workers without network. */
  char test_cwd[PATH_MAX], fetch_dir[] = "/tmp/kplayer-iptv-XXXXXX";
  assert(getcwd(test_cwd, sizeof(test_cwd)) && mkdtemp(fetch_dir));
  assert(chdir(fetch_dir) == 0 && mkdir("iptv", 0755) == 0 && mkdir("iptv_usuario", 0755) == 0);
  rf = fopen("python3", "w"); assert(rf);
  fputs("#!/bin/sh\n"
        "if [ \"$KP_TEST_FAIL\" = 1 ]; then exit 1; fi\n"
        "cmd=$2\n"
        "if [ \"$cmd\" = categories ]; then\n"
        "  printf 'all\\tTodos os canais\\t2\\ngrp:ESPORTES\\tESPORTES\\t2\\n' > \"$4\"\n"
        "elif [ \"$cmd\" = list ]; then\n"
        "  printf '#EXTM3U\\n#EXTINF:-1 tvg-id=\"series:T:1:Série • 2025 • 18 eps\" group-title=\"Séries em alta\",Terra da Máfia\\nkplayer-series://T/1\\n#EXTINF:-1 tvg-id=\"Canal\" group-title=\"ESPORTES\",Canal Teste\\nhttps://example.org/live.m3u8\\n' > \"$5\"\n"
        "elif [ \"$cmd\" = episodes ]; then\n"
        "  printf '#EXTM3U\\n#EXTINF:-1 tvg-id=\"Série • T01E01 • DUB\" group-title=\"Temporada 1\",Terra da Máfia — T01E01\\nhttps://example.org/ep1.mp4\\n' > \"$6\"\n"
        "fi\n", rf);
  fclose(rf); assert(chmod("python3", 0755) == 0);
  const char *old_path = getenv("PATH");
  char *saved_path = old_path ? strdup(old_path) : NULL;
  assert(setenv("PATH", fetch_dir, 1) == 0);
  unsetenv("KP_TEST_FAIL");
  IptvJobSpec *sp = calloc(1, sizeof(*sp));
  assert(sp);
  sp->job = IPTV_JOB_CATS; sp->source = 0;
  snprintf(sp->out_path, sizeof(sp->out_path), "iptv/.cats-canais.tsv");
  iptv_job_worker(sp);
  assert(iptv_fetch_ok && iptv_read_categories_tsv("iptv/.cats-canais.tsv") == 2);
  assert(!strcmp(iptv_cats[1].id, "grp:ESPORTES") && iptv_cats[1].count == 2);
  sp = calloc(1, sizeof(*sp));
  assert(sp);
  sp->job = IPTV_JOB_ITEMS; sp->source = 2;
  snprintf(sp->arg1, sizeof(sp->arg1), "shelf:Séries em alta");
  snprintf(sp->out_path, sizeof(sp->out_path), "iptv/.items-current.m3u8");
  iptv_job_worker(sp);
  assert(iptv_fetch_ok);
  int dyn_n = iptv_read_list_dyn("iptv/.items-current.m3u8", &iptv_channels, &iptv_cap);
  assert(dyn_n == 2 && !strcmp(iptv_channels[0].name, "Terra da Máfia"));
  char sltr[16] = "", ssh[32] = "";
  assert(iptv_parse_series_id(&iptv_channels[0], sltr, sizeof(sltr), ssh, sizeof(ssh)));
  assert(!strcmp(sltr, "T") && !strcmp(ssh, "1"));
  sp = calloc(1, sizeof(*sp));
  assert(sp);
  sp->job = IPTV_JOB_EPISODES; sp->source = 2;
  snprintf(sp->arg1, sizeof(sp->arg1), "T");
  snprintf(sp->arg2, sizeof(sp->arg2), "1");
  snprintf(sp->arg3, sizeof(sp->arg3), "Terra da Máfia");
  snprintf(sp->out_path, sizeof(sp->out_path), "iptv/.episodes-current.m3u8");
  iptv_job_worker(sp);
  assert(iptv_fetch_ok);
  int ep_n = iptv_read_list_dyn("iptv/.episodes-current.m3u8", &iptv_episodes, &iptv_ep_cap);
  assert(ep_n == 1 && !strcmp(iptv_episodes[0].group, "Temporada 1"));
  snprintf(iptv_kb_url, sizeof(iptv_kb_url), "https://");
  iptv_kb_append("tv.m3u8");
  assert(!strcmp(iptv_kb_url, "https://tv.m3u8"));
  iptv_kb_backspace();
  assert(!strcmp(iptv_kb_url, "https://tv.m3u"));
  if (saved_path) { assert(setenv("PATH", saved_path, 1) == 0); free(saved_path); }
  else unsetenv("PATH");
  unlink("iptv/.cats-canais.tsv");
  unlink("iptv/.items-current.m3u8");
  unlink("iptv/.episodes-current.m3u8");
  assert(rmdir("iptv") == 0 && rmdir("iptv_usuario") == 0 && unlink("python3") == 0);
  assert(chdir(test_cwd) == 0 && rmdir(fetch_dir) == 0);
  char original_dir[PATH_MAX], theme_dir[] = "/tmp/kplayer-theme-XXXXXX";
  assert(getcwd(original_dir, sizeof(original_dir)) && mkdtemp(theme_dir));
  assert(chdir(theme_dir) == 0);
  {
    assert(mkdir("midias", 0700) == 0 && mkdir(PODCAST_DATA, 0700) == 0);
    PodcastRow first = {.name="Primeiro", .source="https://example.org/1", .id="0123456789abcdef01234567"};
    PodcastRow second = {.name="Segundo", .source="https://example.org/2", .id="abcdef0123456789abcdef01"};
    assert(!podcast_store_position("../fora", 5000));
    assert(podcast_store_position(first.id, 45000));
    assert(podcast_position(first.id) == 45000);
    assert(podcast_position(second.id) == 0);
    assert(podcast_index_update(&first, true) == 1);
    assert(podcast_index_update(&second, true) == 1);
    podcast_view = PODCAST_LATER;
    podcast_load();
    assert(podcast_count == 2 && !strcmp(podcast_rows[0].id, first.id));
    assert(strstr(podcast_rows[0].description, "Continuar"));
    podcast_select_queue(0);
    assert(podcast_index_update(&first, true) == 0);
    podcast_load();
    assert(podcast_count == 1 && !strcmp(podcast_rows[0].id, second.id));
    assert(podcast_index_update(&first, false) == 1);
    assert(podcast_index_update(&second, false) == 1);
    assert(podcast_index_update(&first, false) == 1);
    assert(podcast_store_position(first.id, -1));
    podcast_view = PODCAST_RECENT;
    podcast_load();
    assert(podcast_count == 2 && !strcmp(podcast_rows[0].description, "Concluído"));
    podcast_home();
    assert(!podcast_count && podcast_queue_count == 2 && !strcmp(podcast_queue[1].id, second.id));
    podcast_queue_count = 0;
    podcast_playing_idx = -1;
    assert(!unlink(PODCAST_DATA "recent.tsv") && !unlink(PODCAST_DATA "later.tsv"));
    assert(!unlink(PODCAST_DATA "pos-0123456789abcdef01234567"));
    assert(!rmdir(PODCAST_DATA) && !rmdir("midias"));
  }
  {
    StickMotion motion = {0};
    assert(!stick_step(&motion,4000,-500,0,false));
    assert(stick_step(&motion,-22000,200,1,false)==-1);
    assert(!stick_step(&motion,-21000,800,200,false));
    assert(stick_step(&motion,-18000,200,330,false)==-1);
    assert(!stick_step(&motion,0,0,340,false));
    assert(stick_step(&motion,0,23000,350,true)==2);
    assert(stick_step(&motion,0,-23000,360,true)==-2);
    assert(stick_step(&motion,30000,0,370,true)==1);
    assert(remap_l2==5 && remap_r2==3);
  }
  /* Home presentation is independent of the global Console Blade palette. */
  desktop_home = true;
  save_settings();
  desktop_home = false;
  load_settings();
  assert(desktop_home);
  desktop_home = false;
  apply_theme(2);
  assert(theme_index == THEME_CONSOLE_BLADE);
  save_settings();
  apply_theme(0);
  load_settings();
  assert(theme_index == THEME_CONSOLE_BLADE);
  assert(bg.r == 0 && bg.g == 0 && bg.b == 0 && bg.a == 255);
  assert(panel.r < elevated.r && elevated.r < hairline().r);
  assert(textc.r == 255 && textc.g == 255 && textc.b == 255);
  assert(!swap_ab && map_ab_key(SDLK_RETURN) == SDLK_RETURN);
  swap_ab = true;
  save_settings();
  swap_ab = false;
  load_settings();
  assert(swap_ab && map_ab_key(SDLK_BACKSPACE) == SDLK_RETURN);
  assert(map_ab_key(SDLK_RETURN) == SDLK_BACKSPACE && map_ab_key(SDLK_TAB) == SDLK_TAB);
  assert(!strcmp(ab_hint("B Abrir • A Voltar"), "A Abrir • B Voltar"));
  swap_ab = false;
  bg_read_buttons(".");
  assert(swap_ab);
  swap_ab = false;
  save_settings();
  for (int i = 0; i < OPT_ROOT_COUNT; i++) {
    assert(opt_root_ids[i] != 9);
    assert(opt_root_ids[i] != 24);
  }
  opt_section = OPT_SEC_ROOT;
  FILE *old_settings = fopen("settings.cfg", "w");
  assert(old_settings);
  fputs("KPLAYER_SETTINGS 2\nfit 0\nloop 0\nrate 1.00\ntheme 5\nhome_inv 1\n", old_settings);
  fclose(old_settings);
  load_settings();
  assert(theme_index == THEME_CONSOLE_BLADE);
  /* Arch R detection remains active while keeping Console Blade locked in v3.0.3. */
  assert(kp_str_matches_archr("ArchR"));
  assert(kp_str_matches_archr("archr"));
  assert(kp_str_matches_archr("Arch R"));
  assert(kp_str_matches_archr("Arch-R"));
  assert(kp_str_matches_archr("PRETTY_NAME=\"Arch R 2026\""));
  assert(!kp_str_matches_archr("Arch Linux"));
  assert(!kp_str_matches_archr("dArkOS"));
  assert(!kp_str_matches_archr("archrepo"));
  assert(unlink("settings.cfg") == 0);
  apply_theme(0);
  assert(setenv("KPLAYER_CFW", "archr", 1) == 0);
  assert(kp_detect_archr());
  load_settings();
  assert(is_archr_system);
  assert(theme_index == THEME_CONSOLE_BLADE);
  assert(!strcmp(themes[theme_index].name, "Console Blade"));
  apply_theme(4);
  save_settings();
  apply_theme(0);
  load_settings();
  assert(is_archr_system && theme_index == THEME_CONSOLE_BLADE);
  assert(unlink("settings.cfg") == 0);
  /* Verify /etc/os-release detection path and non-ArchR rejection */
  unsetenv("KPLAYER_CFW");
  unsetenv("CFW_NAME");
  FILE *osr = fopen("fake-os-release", "w");
  assert(osr);
  fputs("NAME=\"Arch R\"\nID=archr\nPRETTY_NAME=\"Arch R ARM64\"\n", osr);
  fclose(osr);
  assert(setenv("KPLAYER_OS_RELEASE_PATH", "fake-os-release", 1) == 0);
  apply_theme(0);
  load_settings();
  assert(is_archr_system && theme_index == THEME_CONSOLE_BLADE);
  osr = fopen("fake-os-release", "w");
  assert(osr);
  fputs("NAME=\"Arch Linux\"\nID=arch\nPRETTY_NAME=\"Arch Linux ARM\"\n", osr);
  fclose(osr);
  apply_theme(0);
  load_settings();
  assert(!is_archr_system && theme_index == THEME_CONSOLE_BLADE);
  assert(unlink("fake-os-release") == 0);
  unsetenv("KPLAYER_OS_RELEASE_PATH");
  assert(setenv("KPLAYER_CFW", "darkos", 1) == 0);
  apply_theme(0);
  load_settings();
  assert(!is_archr_system && theme_index == THEME_CONSOLE_BLADE);
  unsetenv("KPLAYER_CFW");
  RadioStation favorite_station = {0}, saved_stations[2];
  snprintf(favorite_station.name, sizeof(favorite_station.name), "%s", "Rádio teste");
  snprintf(favorite_station.url, sizeof(favorite_station.url), "%s", "https://example.org/stream");
  assert(radio_toggle_favorite(&favorite_station));
  assert(radio_load_favorites(saved_stations, 2) == 1);
  assert(!strcmp(saved_stations[0].url, favorite_station.url));
  assert(radio_toggle_favorite(&favorite_station));
  assert(radio_load_favorites(saved_stations, 2) == 0);
  assert(unlink("radio-favorites.tsv") == 0);
  assert(chdir(original_dir) == 0 && rmdir(theme_dir) == 0);
  char t[32];
  time_string(-1, t, sizeof(t));
  assert(!strcmp(t, "00:00"));
  time_string(3661000, t, sizeof(t));
  assert(!strcmp(t, "1:01:01"));
  assert(supported("TEST.MP4") && !supported("movie.txt") &&
         audio_file("music.FLAC"));
  test_video(1920, 1080, 640, 360);
  test_video(1080, 1920, 270, 480);
  test_video(640, 480, 640, 480);
  test_video(0, 0, 640, 480);
  if (!load_sdl())
    return 1;
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
  assert(SDL_Init(SDL_INIT_VIDEO) == 0);
  /* Exercise the same callback path as the bundled amem-only VLC build. */
  assert(bg_mp_needs_bridge(NULL, "amem"));
  assert(!bg_mp_needs_bridge("/nonexistent/kplayer/plugins", "alsa"));
  if (getenv("SDL_AUDIODRIVER") && !strcmp(getenv("SDL_AUDIODRIVER"), "dummy")) {
    int16_t pcm[4096] = {16000, -16000};
    kp_amem_play(NULL, pcm, 2048, 0);
    assert(kp_amem_dev && kp_amem_packets == 1);
    kp_amem_pause(NULL, 0);
    kp_amem_flush(NULL, 0);
    kp_amem_gain = 50;
    kp_amem_play(NULL, pcm, 2048, 0);
    assert(SDL_GetQueuedAudioSize(kp_amem_dev) == sizeof(pcm));
    kp_amem_resume(NULL, 0);
    kp_amem_shutdown();
    assert(!kp_amem_dev);
    kp_amem_gain = 100;
    /* Original 440 Hz mono tone at 22050 Hz. Exercise real MP3 decoding and SDL. */
    assert(bg_local_open("../../tests/tone.mp3", 0));
    assert(bg_local_pump() == libvlc_Playing);
    assert(bg_local_queued() > 0);
    libvlc_state_t state = libvlc_Playing;
    for (int n = 0; n < 200 && state == libvlc_Playing; ++n) {
      SDL_Delay(10);
      state = bg_local_pump();
    }
    assert(state == libvlc_Ended && bg_local_frames >= 22050);
    bg_local_close();
    kp_amem_shutdown();
  }
  assert(kp_ov_text_width("Música", 1) > 0);
  assert(kp_ov_text_width("WWW", 1) > kp_ov_text_width("iii", 1));
  window = SDL_CreateWindow("test", 0, 0, W, H, 0);
  assert(window);
  renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  assert(renderer);
  assert(load_font());
  {
    for (int kind=0;kind<3;kind++)
      for (int id=0;id<kp_sprite_cols[kind];id++)
        assert(kp_sprite(kind,id,0,0,24,24));
    kp_sprites_free();
  }
  if (getenv("KP_TEST_DECODE")) {
    const char *input = getenv("KP_TEST_DECODE");
    for (int music = 0; music <= 1; music++) {
      const char *audio = getenv("KP_TEST_AUDIO");
      if (audio && *audio) {
        if (music) assert(yd_start(audio, true, 500, 2000));
        else assert(yd_start_pair(input, audio, false, 0, 2000));
      } else assert(yd_start(input, music, music ? 500 : 0, 2000));
      for (int i = 0; i < 1200 && yd.samples < 4096; i++) SDL_Delay(10);
      assert(yd.samples >= 4096);
      yd_pause(true);
      SDL_Delay(50);
      long long t = yd_clock();
      SDL_Delay(80);
      assert(t == yd_clock());
      yd_pause(false);
      libvlc_state_t state = libvlc_Playing;
      for (int i = 0; i < 1500 && state == libvlc_Playing; i++) {
        SDL_Delay(10);
        state = yd_state();
      }
      assert(state == libvlc_Ended && yd.samples > 50000);
      if (!music) {
        assert(yd.frames >= 40 && video.ready);
        refresh_video_texture();
        assert(video_texture && texture_w == 512 && texture_h == 288);
        SDL_DestroyTexture(video_texture);
        video_texture = NULL;
      } else assert(!yd.frames);
      yd_close();
    }
  }
  snprintf(radio_current_station.url, sizeof(radio_current_station.url), "%s", "http://example.invalid/stream");
  radio_cancel_retries();
  for (int i = 1; i <= 3; i++) {
    radio_schedule_retry();
    assert(radio_retry_waiting && radio_retry_count == i);
  }
  radio_schedule_retry();
  assert(!radio_retry_waiting && radio_retry_count == 3);
  radio_cancel_retries();
  assert(!radio_retry_waiting && radio_retry_count == 0);
  radio_current_station.url[0] = 0;
  /* The uploaded MP3 is external test data, never bundled with the release. */
  const char *sample = getenv("KPLAYER_TEST_MP3");
  if (sample) {
    LocalTags tags;
    read_local_tags(sample, &tags);
    assert(!strcmp(tags.title,
                   "Get Lucky (feat. Pharrell Williams and Nile Rodgers)"));
    assert(!strcmp(tags.artist, "Daft Punk, Pharrell Williams, Nile Rodgers"));
    assert(!strcmp(tags.album, "Random Access Memories"));
    assert(tags.picture && tags.picture_size == 98617 && tags.lyrics);
    free_local_tags(&tags);
    load_lyrics(sample);
    load_cover(sample);
    apply_local_metadata(sample);
    assert(local_title && local_artist && local_album && cover_texture &&
           cover_w > 0 && cover_h > 0);
    assert(lyric_count == 77 && embedded_lyrics && plain_count == 0);
    preview_mode = true;
    preview_now = 35000;
    assert(current_lyric() >= 0);
    preview_mode = false;
  }
  char decoded[512];
  const unsigned char utf16[] = {255, 254,  'C',  0, 0xe9,
                                 0,   0x3d, 0xd8, 0, 0xde};
  tag_text(utf16, sizeof(utf16), 1, decoded, sizeof(decoded));
  assert(!strcmp(decoded, "Cé😀"));
  const unsigned char latin[] = {'C', 0xe9};
  tag_text(latin, sizeof(latin), 0, decoded, sizeof(decoded));
  assert(!strcmp(decoded, "Cé"));
  lyric_count = 0;
  plain_count = 0;
  load_embedded_lyrics("First line\nSecond line");
  assert(plain_count == 2 && lyric_count == 0);
  plain_count = 0;
  load_lyrics("no-file.mp3");
  /* First-run completion must survive restart; exit/terms must not complete it.
   */
  char prefdir[] = "/tmp/kplayer-preferences-XXXXXX";
  assert(mkdtemp(prefdir));
  char prefpath[256];
  snprintf(prefpath, sizeof(prefpath), "%s/preferences.cfg", prefdir);
  const char *saved_preferences_path = preferences_path;
  preferences_path = prefpath;
  load_preferences();
  assert(!onboarding_done && language == 0);
  mode = 5;
  key(SDLK_RIGHT, false);
  assert(language == 1);
  key(SDLK_m, false);
  assert(mode == 6 && terms_return == 5);
  key(SDLK_RIGHT, false);
  assert(terms_page == 1);
  key(SDLK_RETURN, false);
  assert(!onboarding_done && access(prefpath, F_OK) != 0);
  key(SDLK_BACKSPACE, false);
  assert(mode == 5 && language == 1);
  key(SDLK_TAB, false);
  key(SDLK_F1, false);
  assert(mode == 2 && return_mode == 5 && !onboarding_done);
  key(SDLK_F1, false);
  assert(mode == 5 && !onboarding_done);
  key(SDLK_ESCAPE, false);
  assert(!running && access(prefpath, F_OK) != 0);
  running = 1;
  key(SDLK_RETURN, true);
  assert(!onboarding_done);
  preferences_path = "/no-such-kplayer-directory/preferences.cfg";
  key(SDLK_RETURN, false);
  assert(mode == 5 && !onboarding_done);
  preferences_path = prefpath;
  tutorial_done = false;
  key(SDLK_RETURN, false);
  /* First run opens Comandos tutorial (mode 12), then one-time Changelog (mode 14) before Home */
  assert(mode == 12 && onboarding_done && !tutorial_done);
  draw_tutorial();
  key(SDLK_RETURN, false);
  assert(mode == 14 && tutorial_done);
  draw_changelog();
  key(SDLK_RETURN, false);
  assert(mode == 3 && !strcmp(seen_version, KPLAYER_VERSION));
  /* Second startup for same version skips changelog straight to Home */
  assert(strcmp(seen_version, KPLAYER_VERSION) == 0);
  /* Screensaver default timeout is 30 seconds (index 1) */
  assert(ss_timeout_idx == 1 && ss_timeout_secs[ss_timeout_idx] == 30);
  /* Weather-reactive Home hero copy: OFF -> false; ON -> true with climate & fun text */
  {
    char hbuf[96] = "", sbuf[160] = "";
    weather_data.valid = false;
    assert(!weather_home_hero_copy(hbuf, sizeof(hbuf), sbuf, sizeof(sbuf)));
    weather_data.valid = true;
    snprintf(weather_data.temp, sizeof(weather_data.temp), "19");
    weather_data.code = 61; /* chuva */
    weather_data.is_day = true;
    assert(weather_home_hero_copy(hbuf, sizeof(hbuf), sbuf, sizeof(sbuf)));
    assert(strstr(hbuf, "19") != NULL && sbuf[0] != 0);
    draw_home();
    weather_data.valid = false;
  }
  language = 0;
  onboarding_done = false;
  load_preferences();
  assert(language == 1 && onboarding_done);
  open_options();
  option = 5;
  key(SDLK_RIGHT, false);
  assert(language == 2);
  language = 0;
  load_preferences();
  assert(language == 2 && onboarding_done);
  option = 6;
  key(SDLK_RETURN, false);
  assert(mode == 6 && terms_return == 2);
  key(SDLK_BACKSPACE, false);
  assert(mode == 2);
  FILE *broken = fopen(prefpath, "w");
  assert(broken);
  fputs("KPLAYER_PREFS 1\nlanguage 9\nonboarding 1\n", broken);
  fclose(broken);
  load_preferences();
  assert(!onboarding_done && language == 0);
  unlink(prefpath);
  rmdir(prefdir);
  preferences_path = saved_preferences_path;
  for (int lang = 0; lang < LANGUAGE_COUNT; lang++) {
    language = lang;
    draw_welcome();
    assert(measure(tr("Y  Termos de uso"), 11) <= 168);
    for (int page = 0; page < TERMS_COUNT; page++) {
      terms_page = page;
      assert(wrapped(tr(terms_text[page]), 38, 169, 560, 16, 26, 8, textc) > 0);
      draw_terms();
    }
    draw_home();
    radio_count = 0;
    radio_loading = false;
    draw_radio();
    draw_music();
    draw_options();
  }
  language = 0;
  onboarding_done = false;
  mode = 3;
  note_until = 0;
  assert(stbtt_FindGlyphIndex(&font, 0xe7));
  assert(measure("Vídeo", 20) > 0);
  {
    char clip[32];
    clip_label(clip, sizeof(clip), "Rádio", 14, 400);
    assert(!strcmp(clip, "Rádio"));
    clip_label(clip, sizeof(clip), "Música brasileira", 14, (int)ceilf(measure("Mú…", 14)));
    assert(!strcmp(clip, "Mú…"));
    clip_label(clip, sizeof(clip), "Áudio", 14, 1);
    assert(!clip[0]);
    assert(bg_retry_delay_ms(false, 3) == 1500);
    assert(bg_retry_delay_ms(true, 0) == 1500);
    assert(bg_retry_delay_ms(true, 2) == 6000);
    assert(bg_retry_delay_ms(true, 100) == 24000);
    uint16_t slots[SCAN_SLOTS] = {0};
    Item tracks[2] = {{.path = "a.mp3"}, {.path = "b.mp3"}};
    unsigned slot = scan_slot(tracks, slots, "a.mp3");
    slots[slot] = 2; /* collision */
    unsigned second = scan_slot(tracks, slots, "a.mp3");
    assert(second != slot && !slots[second]);
    slots[second] = 1;
    assert(scan_slot(tracks, slots, "a.mp3") == second);
  }
  snprintf(folder, sizeof(folder), "midias");
  apply_theme(THEME_CONSOLE_BLADE);
  const int saved_weather_mode = weather_mode;
  weather_mode = WEATHER_MODE_UNSET;
  dash_focus = 0;
  key(SDLK_DOWN, false);
  key(SDLK_RIGHT, false);
  key(SDLK_RIGHT, false);
  key(SDLK_RIGHT, false);
  assert(dash_focus == 7);
  key(SDLK_RETURN, false);
  assert(mode == 11 && weather_return_mode == 3 && weather_view == WEATHER_VIEW_SETUP);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3);
  weather_mode = saved_weather_mode;
  wd_wifi_running = true;
  dash_focus = 0;
  key(SDLK_DOWN, false);
  key(SDLK_DOWN, false);
  assert(dash_focus == 8);
  key(SDLK_RETURN, false);
  assert(mode == 17 && wd_wifi_return_mode == 3);
  wd_wifi_running = false;
  mode = 3;
  dash_focus = 3;
  key(SDLK_RETURN, false);
  assert(mode == PODCAST_MODE && podcast_return_mode == 3);
  assert(podcast_view == PODCAST_HOME);
  key(SDLK_m, false);
  assert(pc_layer == PC_MENU && pc_choice == 0);
  key(SDLK_DOWN, false);
  assert(pc_choice == 1);
  key(SDLK_BACKSPACE, false);
  assert(pc_layer == PC_CLOSED);
  pc_elapsed = pc_tick = 0;
  pc_last_pos = -1;
  pc_clock_update(500, 0, true);
  pc_clock_update(1500, 1000, true);
  pc_clock_update(2500, 31000, true);
  pc_clock_update(3500, 31000, false);
  assert(pc_elapsed == 1000);
  key(SDLK_DOWN, false);
  key(SDLK_RIGHT, false);
  key(SDLK_RETURN, false);
  assert(podcast_view == PODCAST_LATER);
  key(SDLK_BACKSPACE, false);
  assert(podcast_view == PODCAST_HOME);
  key(SDLK_SPACE, false);
  assert(podcast_typing);
  key(SDLK_BACKSPACE, false);
  assert(!podcast_typing);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3);
  /* v3.5.4: Verify all 14 Console Blade tiles are unique (Notícias & Placar moved into Explorar) */
  {
    assert(HOME_BLADE_COUNT == 14);
    int seen[HOME_BLADE_COUNT] = {0};
    for (int t = 0; t < HOME_BLADE_COUNT; t++) {
      int item = blade_hub_item(t);
      assert(item >= 0 && item < HOME_BLADE_COUNT);
      assert(!seen[item]);
      seen[item] = 1;
    }
    assert(blade_hub_item(3) == HOME_PODCAST_ITEM);
    assert(blade_hub_item(10) == HOME_YOUTUBE_ITEM);
    assert(blade_hub_item(11) == HOME_PORTS_ITEM);
    assert(blade_hub_item(12) == HOME_DISCOVER_ITEM);
    assert(blade_hub_item(13) == HOME_BLUETOOTH_ITEM);
    /* Verify Explorar -> Notícias & Placar return straight back to Explorar */
    discover_open_tab(3, DISCOVER_NEWS_TAB);
    assert(mode == DISCOVER_MODE && discover_tab == DISCOVER_NEWS_TAB);
    draw_discover_hub();
    news_open_from(DISCOVER_MODE);
    assert(mode == 15 && news_return_mode == DISCOVER_MODE);
    key(SDLK_BACKSPACE, false);
    assert(mode == DISCOVER_MODE);
    discover_open_tab(3, DISCOVER_FOOTBALL_TAB);
    assert(mode == DISCOVER_MODE && discover_tab == DISCOVER_FOOTBALL_TAB);
    draw_discover_hub();
    football_open_from(DISCOVER_MODE);
    assert(mode == 9 && football_return_mode == DISCOVER_MODE);
    key(SDLK_BACKSPACE, false);
    assert(mode == DISCOVER_MODE);
    mode = 3;
    dash_focus = 13;
    key(SDLK_RETURN, false);
    assert(mode == BLUETOOTH_MODE && bluetooth_return_mode == 3);
    draw_bluetooth();
    key(SDLK_BACKSPACE, false);
    assert(mode == 3);
    assert(youtube_valid_id("aZ-_3456789") && !youtube_valid_id("invalid"));
    int old_mode = mode;
    bool old_preview = preview_mode;
    preview_mode = true;
    youtube_open(3);
    draw_youtube();
    yt_setup = true;
    draw_youtube();
    youtube_key(SDLK_BACKSPACE, false);
    assert(!yt_setup);
    yt_job = YT_LOGIN;
    snprintf(yt_verify, sizeof(yt_verify), "https://www.google.com/device");
    snprintf(yt_code, sizeof(yt_code), "WWWWWWWWWWWWWWW");
    yt_expires = SDL_GetTicks() + 120000;
    yt_qr_size = 25;
    draw_youtube();
    youtube_key(SDLK_BACKSPACE, false);
    assert(yt_job == YT_IDLE && !yt_code[0] && !yt_qr_size);
    youtube_key(SDLK_e, false);
    assert(yt_tab == YT_LIBRARY && !yt_typing);
    youtube_key(SDLK_q, false);
    assert(yt_tab == YT_HOME && !yt_typing);
    youtube_key(SDLK_m, false);
    assert(yt_tab == YT_SEARCH && yt_typing);
    youtube_key(SDLK_RETURN, false);
    assert(yt_query[0] == '1');
    draw_youtube();
    youtube_key(SDLK_BACKSPACE, false);
    youtube_key(SDLK_BACKSPACE, false);
    assert(!yt_typing && !yt_query[0]);
    youtube_key(SDLK_e, false);
    assert(yt_tab == YT_LIBRARY);
    youtube_key(SDLK_m, false);
    assert(yt_library == YT_FAVORITES);
    youtube_key(SDLK_m, false);
    assert(yt_library == YT_SUBS);
    yt_menu = 1;
    yt_choice = 0;
    yt_action_count = 2;
    youtube_key(SDLK_DOWN, false);
    assert(yt_choice == 1);
    draw_youtube();
    youtube_key(SDLK_BACKSPACE, false);
    assert(!yt_menu);
    yt_connected = true;
    yt_view(YT_LIBRARY, YT_GROUPS);
    assert(yt_collections());
    youtube_count = 4;
    youtube_selection = 3;
    draw_youtube();
    youtube_key(SDLK_RETURN, false);
    assert(yt_parent_selection == 3 && yt_parent == YT_GROUPS);
    youtube_key(SDLK_m, false);
    assert(yt_library == YT_LIKED);
    youtube_key(SDLK_m, false);
    assert(yt_library == YT_CHANNELS && yt_collections());
    draw_youtube();
    assert(yt_banner != NULL);
    youtube_key(SDLK_UP, false);
    assert(yt_bar == 1);
    youtube_key(SDLK_RETURN, false);
    assert(yt_library == YT_GROUPS);
    yt_connected = false;
    yt_view(YT_LIBRARY, YT_RECENT);
    youtube_count = 5;
    youtube_key(SDLK_RIGHT, false);
    youtube_key(SDLK_DOWN, false);
    assert(youtube_selection == 4);
    youtube_key(SDLK_UP, false);
    assert(youtube_selection == 1);
    draw_youtube();
    youtube_key(SDLK_BACKSPACE, false);
    assert(mode == 3);
    preview_mode = old_preview;
    mode = old_mode;
  }
  /* v3.0.4: Verify clickable/focusable Banner cycling and Mini-player returning to Podcast Episode Player */
  {
    const Uint8 logo[] = {240, 20, 30, 255, 0, 0, 255, 0};
    SDL_Color tint = artwork_color(logo, 2, 1);
    assert(tint.r == 240 && tint.g == 20 && tint.b == 30);
    assert(!artwork_color(logo + 4, 1, 1).a);
    const int codes[] = {0, 0, 3, 61, 95, 85, 48, -1};
    const char *scenes[] = {"sun", "night", "cloud", "rain", "storm", "snow", "fog", "sunset"};
    for (int i = 0; i < 8; i++) {
      const char *file = weather_banner(codes[i], i != 1, i == 7 ? 18 : 12);
      int w, h, n;
      assert(strstr(file, scenes[i]) && stbi_info(file, &w, &h, &n) && w > h);
    }
    WeatherState saved_weather = weather_data;
    bool saved_preview = preview_mode;
    preview_mode = true;
    weather_data = (WeatherState){.valid=true, .temp="22", .tmin="15", .tmax="26",
                                  .humidity=63, .day_count=1, .days={{.rain_prob=35}}};
    HomePoster daily = {0};
    home_poster_manual_offset = 1;
    home_poster_data(&daily);
    assert(strstr(daily.heading, "15") && strstr(daily.heading, "26"));
    assert(strstr(daily.subtitle, "63%") && strstr(daily.subtitle, "35%"));
    FILE *highlight = tmpfile();
    assert(highlight);
    fputs("deezer\tDemo\tArtist\n", highlight);
    rewind(highlight);
    assert(!banner_read(highlight, 2, &banner_items[2]));
    rewind(highlight);
    assert(banner_read(highlight, 0, &banner_items[0]));
    fclose(highlight);
    banner_items[0].lang = language;
    banner_items[0].requested = banner_items[0].stale = true;
    for (int i = 0; i < DISCOVER_TABS; ++i) {
      home_poster_manual_offset = 2 + i;
      home_poster_data(&daily);
      assert(daily.explore && banner_visible_tab == (i + 8) % DISCOVER_TABS);
      if (i == 2) {
        assert(!strcmp(daily.heading, "Demo"));
        assert(strstr(daily.subtitle, "Cache") && strstr(daily.subtitle, "Artist"));
      }
    }
    assert(!banner_pid);
    memset(banner_items, 0, sizeof(banner_items));
    home_poster_manual_offset = 2 + DISCOVER_TABS;
    home_poster_data(&daily);
    assert(!daily.explore && banner_visible_tab == -1);
    weather_data = saved_weather;
    preview_mode = saved_preview;
    HomePoster p1 = {0}, p2 = {0};
    home_poster_manual_offset = 0;
    home_poster_data(&p1);
    assert(p1.slide_count >= 4);
    home_poster_next_slide();
    home_poster_data(&p2);
    assert(p2.slide != p1.slide);

    mode = 3;
    dash_focus = 0;
    home_top_focus = 0;
    key(SDLK_UP, false);
    assert(home_top_focus == 3);
    bool was_preview = preview_mode;
    preview_mode = true;
    key(SDLK_RETURN, false);
    assert(chat_open);
    draw_chat();
    key(SDLK_RETURN, false);
    assert(!strcmp(chat_draft, "1"));
    key(SDLK_F1, false);
    assert(!chat_open && !chat_draft[0] && !chat_turns);
    preview_mode = was_preview;
    key(SDLK_UP, false);
    assert(home_top_focus == 1);
    key(SDLK_RIGHT, false);
    assert(home_top_focus == 2);
    {
    int prev_mode=mode, prev_repeat=repeat_mode, prev_loop=loop_video;
    mode=4;
    key(SDLK_PAGEUP,false);
    assert(repeat_mode==(prev_repeat+1)%3);
    repeat_mode=prev_repeat; loop_video=prev_loop; mode=prev_mode;
    }
    option = OPT_HOME_STYLE;
    change_option(1);
    assert(desktop_home && !home_top_focus && mode == 3);
    int sizes[][2]={{640,480},{720,720},{1280,720},{320,240},{480,800},{1920,1080}};
    for (unsigned j=0; j<sizeof sizes/sizeof *sizes; j++) {
      for (int i=0;i<HOME_BLADE_COUNT;i++) {
        int width=sizes[j][0], height=sizes[j][1];
        UiLayout layout=ui_geometry(width,height);
        assert(fabs(layout.width*layout.scale-width)<=layout.scale);
        assert(fabs(layout.height*layout.scale-height)<=layout.scale);
        SDL_Rect frame=video_bounds(width,height,1920,1080,false);
        assert(frame.w<=width && frame.h<=height && abs(frame.w*9-frame.h*16)<=8);
        frame=video_bounds(width,height,1920,1080,true);
        assert(frame.w>=width && frame.h>=height && abs(frame.w*9-frame.h*16)<=8);
        DesktopHome d=desktop_geometry(width,height,i);
        assert(fabs(d.width*d.scale-sizes[j][0])<=d.scale);
        assert(fabs(d.height*d.scale-sizes[j][1])<=d.scale);
        assert(i>=d.first && i<d.first+d.rows);
        assert(76+d.rows*d.step<=d.footer && d.footer-d.hero-137>=80);
      }
    }
    for (int i=0;i<HOME_BLADE_COUNT;i++) {
      assert(dash_focus==i);
      draw_home();
      key(SDLK_DOWN,false);
    }
    assert(!dash_focus);
    key(SDLK_RIGHT,false);
    assert(home_top_focus==1);
    key(SDLK_DOWN,false);
    assert(home_top_focus==3);
    key(SDLK_DOWN,false);
    assert(home_top_focus==2);
    key(SDLK_LEFT,false);
    key(SDLK_LEFT,false);
    assert(home_top_focus==2);
    option = OPT_HOME_STYLE;
    change_option(-1);
    assert(!desktop_home && !home_top_focus && mode==3);
    home_top_focus=2;
    key(SDLK_DOWN, false);
    assert(home_top_focus == 3);
    key(SDLK_DOWN, false);
    assert(home_top_focus == 0);

    active = true;
    playing_podcast = true;
    playing_radio = false;
    playing_audio = true;
    podcast_player_open = false;
    home_top_focus = 2;
    key(SDLK_RETURN, false);
    assert(mode == PODCAST_MODE && podcast_player_open);
    active = false;
    playing_podcast = false;
    playing_audio = false;
    podcast_player_open = false;
    home_top_focus = 0;
    home_poster_manual_offset = 0;
  }
  mode = 1;
  active = true;
  playing_iptv = true;
  key(SDLK_BACKSPACE, false);
  assert(mode == 3 && active && playing_iptv);
  active = false;
  playing_iptv = false;
  apply_theme(THEME_CONSOLE_BLADE);
  mode = 3;
  dash_focus = 0;
  {
    mode = DISCOVER_MODE;
    discover_tab = 0;
    discover_key(SDLK_PAGEDOWN, false);
    assert(discover_tab == DISCOVER_LASTFM && !discover_count && !discover_loading);
    discover_on_done(3);
    assert(strstr(discover_error, "LASTFM_API_KEY"));
    draw_discover_hub();
    discover_pending = true;
    discover_on_done(0);
    assert(!discover_count && strstr(discover_error, "LASTFM_API_KEY"));
    discover_pending = false;
    discover_tab = 0;
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == 3);
    bool saved_preview = preview_mode;
    preview_mode = true;
    artist_profile_open("Banda X", MUSIC_HUB_MODE);
    artist_profile_key(SDLK_RETURN, false);
    assert(mode == DISCOVER_MODE && !strcmp(discover_artist_name, "Banda X"));
    discover_key(SDLK_e, false);
    assert(discover_tab == DISCOVER_LASTFM);
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == ARTIST_PROFILE_MODE);
    discover_video(true);
    assert(discover_tab == DISCOVER_HISTORY && mode == DISCOVER_MODE);
    discover_private = tmpfile();
    assert(discover_private);
    fputs("#DISCOVER\ttrakt\tonline\t1\nFilme\t2026-01-01\tFilme\t2020\n", discover_private);
    discover_on_done(0);
    assert(discover_count == 1 && !discover_private);
    draw_discover_hub();
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == 0 && !discover_count && !discover_items[0].title[0]);
    discover_tab = DISCOVER_MOVIE;
    discover_open(0);
    discover_on_done(3);
    assert(strstr(discover_error, "TMDB_API_KEY"));
    draw_discover_hub();
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == 0);
    iptv_open();
    assert(mode == 8 && iptv_view == IPTV_VIEW_HOME);
    draw_iptv_home();
    iptv_key(SDLK_q);
    assert(iptv_view == IPTV_VIEW_SEARCH_KB && iptv_search_return_view == IPTV_VIEW_HOME);
    iptv_key(SDLK_BACKSPACE);
    assert(iptv_view == IPTV_VIEW_HOME);
    assert(iptv_home_focus == 0);
    iptv_key(SDLK_LEFT);
    assert(iptv_home_focus == 3);
    iptv_key(SDLK_RIGHT);
    iptv_key(SDLK_DOWN);
    iptv_key(SDLK_RIGHT);
    assert(iptv_home_focus == 5);
    iptv_key(SDLK_RETURN);
    assert(mode == DISCOVER_MODE && discover_tab == DISCOVER_CINEMA);
    draw_discover_hub();
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == 8 && iptv_view == IPTV_VIEW_HOME);
    iptv_key(SDLK_RIGHT);
    assert(iptv_home_focus == 6);
    iptv_key(SDLK_RETURN);
    assert(mode == DISCOVER_MODE && discover_tab == DISCOVER_HISTORY);
    discover_key(SDLK_BACKSPACE, false);
    assert(mode == 8 && iptv_view == IPTV_VIEW_HOME);
    iptv_key(SDLK_UP);
    iptv_key(SDLK_LEFT);
    iptv_key(SDLK_LEFT);
    iptv_key(SDLK_BACKSPACE);
    assert(mode == 3);
    preview_mode = saved_preview;
    discover_tab = 0;
    mode = 3;
  }
  key(SDLK_RETURN, false);
  assert(mode == MUSIC_HUB_MODE);
  draw_music_hub();
  music_pick_count = 4;
  key(SDLK_DOWN, false);
  key(SDLK_DOWN, false);
  assert(music_hub_focus == 5);
  key(SDLK_LEFT, false);
  assert(music_pick == 3);
  draw_music_hub();
  key(SDLK_RIGHT, false);
  assert(music_pick == 0);
  music_pick_count = 0;
  key(SDLK_UP, false);
  key(SDLK_UP, false);
  assert(music_hub_focus == 0);
  key(SDLK_RIGHT, false);
  key(SDLK_RETURN, false);
  assert(mode == 0 && category == 1 && automatic_view);
  assert(music_daily_mix && total <= 25);
  key(SDLK_BACKSPACE, false);
  assert(mode == MUSIC_HUB_MODE && !automatic_view);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3 && !automatic_view);
  key(SDLK_RIGHT, false);
  assert(dash_focus == 1);
  key(SDLK_RETURN, false);
  assert(mode == 0 && category == 2 && automatic_view);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3 && !automatic_view);
  show_locations();
  assert(mode == 0 && locations_view);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3);
  /* Verify Notícias (now inside Explorar) & renderer */
  news_return_mode = DISCOVER_MODE;
  mode = 15;
  news_count = 1;
  news_filter = 0;
  snprintf(news_articles[0].category, sizeof(news_articles[0].category), "breaking");
  snprintf(news_articles[0].cat_label, sizeof(news_articles[0].cat_label), "Urgente");
  snprintf(news_articles[0].title, sizeof(news_articles[0].title), "Teste de manchete nacional");
  snprintf(news_articles[0].source, sizeof(news_articles[0].source), "G1 Brasil");
  snprintf(news_articles[0].date, sizeof(news_articles[0].date), "23/11 08:30");
  snprintf(news_articles[0].summary, sizeof(news_articles[0].summary), "Resumo de teste sem listras.");
  snprintf(news_articles[0].body, sizeof(news_articles[0].body), "Corpo completo da notícia de teste.");
  snprintf(news_articles[0].image_path, sizeof(news_articles[0].image_path), ".news-thumbs/nonexistent.jpg");
  snprintf(news_articles[0].video_url, sizeof(news_articles[0].video_url), "https://cdn.example.com/news.mp4");
  assert(news_valid_thumb_path(".news-thumbs/abc12345.jpg"));
  assert(!news_valid_thumb_path("../etc/passwd"));
  assert(!news_valid_thumb_path(".news-thumbs/../secret.jpg"));
  assert(news_valid_http_url("https://cdn.example.com/news.mp4"));
  assert(!news_valid_http_url("file:///tmp/x.mp4"));
  news_selected = 0;
  news_offset = 0;
  news_detail_open = false;
  news_busy = false;
  draw_news();
  key(SDLK_RETURN, false);
  assert(news_detail_open);
  draw_news();
  key(SDLK_BACKSPACE, false);
  assert(!news_detail_open);
  key(SDLK_BACKSPACE, false);
  assert(mode == DISCOVER_MODE);
  news_clear_textures();
  /* Storage navigation uses actual temporary folders, never /roms on the host.
   */
  char temp[] = "/tmp/kplayer-storage-XXXXXX";
  assert(mkdtemp(temp));
  char card1[256], card2[256], nested[300], linkdir[300], track[340],
      movie[340], automatic_track[340];
  snprintf(card1, sizeof(card1), "%s/roms", temp);
  snprintf(card2, sizeof(card2), "%s/roms2", temp);
  snprintf(nested, sizeof(nested), "%s/Musicas", card2);
  snprintf(linkdir, sizeof(linkdir), "%s/Atalho", card1);
  snprintf(track, sizeof(track), "%s/Teste.mp3", nested);
  snprintf(movie, sizeof(movie), "%s/Teste.mp4", nested);
  snprintf(automatic_track, sizeof(automatic_track), "%s/Grande.flac", nested);
  assert(!mkdir(card1, 0700) && !mkdir(card2, 0700) && !mkdir(nested, 0700));
  FILE *media = fopen(track, "w");
  assert(media);
  assert(fputs("testdata", media) >= 0);
  fclose(media);
  media = fopen(movie, "w");
  assert(media);
  fclose(media);
  assert(!symlink(nested, linkdir));
  const char *old1 = location_paths[1], *old2 = location_paths[2];
  location_paths[1] = card1;
  location_paths[2] = card2;
  category = 1;
  show_locations();
  assert(location_available[1] && location_available[2]);
  location_selected = 2;
  key(SDLK_RETURN, false);
  assert(!locations_view && !strcmp(folder, card2) && total == 1 &&
         items[0].dir);
  key(SDLK_RETURN, false);
  assert(!strcmp(folder, nested) && total == 1 && audio_file(items[0].name));
  key(SDLK_RIGHT, false);
  assert(category == 2 && total == 1 && !audio_file(items[0].name));
  key(SDLK_BACKSPACE, false);
  assert(!strcmp(folder, card2));
  key(SDLK_BACKSPACE, false);
  assert(locations_view && mode == 0);
  location_selected = 1;
  key(SDLK_RETURN, false);
  assert(total == 1 && items[0].dir);
  key(SDLK_RETURN, false);
  assert(!strcmp(folder, nested));
  show_locations();
  location_selected = 3;
  const char *old3 = location_paths[3];
  location_paths[3] = "/";
  show_locations();
  location_selected = 3;
  key(SDLK_RETURN, false);
  assert(!strcmp(folder, "/"));
  key(SDLK_BACKSPACE, false);
  assert(locations_view);
  location_paths[3] = old3;
  location_paths[2] = "/this-path-does-not-exist-kplayer";
  location_selected = 2;
  key(SDLK_RETURN, false);
  assert(locations_view && !location_available[2]);
  location_paths[1] = old1;
  location_paths[2] = old2;

  /* Automatic media search uses dedicated audio/video folders and excludes files below 50 KB. */
  FILE *large = fopen(automatic_track, "wb");
  assert(large);
  assert(!fseek(large, 60 * 1024 - 1, SEEK_SET) && fputc(0, large) != EOF);
  fclose(large);
  const char *auto0 = automatic_roots[0].path, *auto1 = automatic_roots[1].path,
             *auto2 = automatic_roots[2].path, *auto3 = automatic_roots[3].path;
  automatic_roots[0].path = card2;
  automatic_roots[1].path = "/this-path-does-not-exist-kplayer";
  automatic_roots[2].path = "/this-path-does-not-exist-kplayer";
  automatic_roots[3].path = "/this-path-does-not-exist-kplayer";
  category = 1;
  favorites_view = false;
  clear_cached_media();
  media_preloaded = false;
  running = 1;
  scan_automatic_media();
  for (int wait_ms = 0; wait_ms < 2000; wait_ms += 10) {
    pthread_mutex_lock(&media_cache_mutex);
    bool still_scanning = media_scan_running;
    pthread_mutex_unlock(&media_cache_mutex);
    if (!still_scanning) break;
    SDL_Delay(10);
  }
  media_library_poll();
  assert(automatic_view && total == 1 &&
         !strcmp(items[0].name, "Grande.flac") && items[0].size >= 60 * 1024 &&
         !strcmp(items[0].path, automatic_track));
  favorites[0] = media_hash_path(automatic_track);
  favorite_count = 1;
  option = 13;
  change_option(1);
  assert(favorites_view && mode == 0 && total == 1 &&
         !strcmp(items[0].path, automatic_track));
  favorites[0] = media_hash_path("/unrelated.mp3");
  scan_automatic_media();
  assert(favorites_view && total == 0);
  favorites_view = false;
  favorite_count = 0;
  char playlist[340];
  snprintf(playlist, sizeof(playlist), "%s/lista.m3u", nested);
  FILE *pl = fopen(playlist, "wb");
  assert(pl);
  fputs("#EXTM3U\nGrande.flac\nhttps://example.org/stream\nmissing.mp3\n", pl);
  fclose(pl);
  assert(load_local_playlist(playlist));
  assert(queue_count == 1 && !strcmp(queue_paths[0], automatic_track));
  clear_queue();
  assert(!unlink(playlist));
  automatic_roots[0].path = auto0;
  automatic_roots[1].path = auto1;
  automatic_roots[2].path = auto2;
  automatic_roots[3].path = auto3;
  FmBgTrack cached_tracks[BG_MP_MAX_TRACKS];
  char cached_titles[BG_MP_MAX_TRACKS][128];
  char *owned_uris[BG_MP_MAX_TRACKS];
  int owned_count = 0;
  assert(append_cached_audio_tracks(cached_tracks, cached_titles, 0, owned_uris,
                                    &owned_count) == 1);
  assert(owned_count == 1);
  clear_cached_media();
  assert(!strcmp(cached_tracks[0].uri, automatic_track));
  assert(!strcmp(cached_tracks[0].title, "Grande.flac"));
  free(owned_uris[0]);
  clear_items();
  unlink(automatic_track);
  assert(scan_music_folder(card2));
  audio_panel = 2;
  mode = 4;
  assert(music_total == 1 && music_entries[0].dir);
  key(SDLK_RETURN, false);
  assert(!strcmp(music_folder, nested) && music_total == 1 &&
         !music_entries[0].dir);
  assert(music_entries[0].size_bytes == 8);
  media_ui_read_file_info(track);
  assert(media_size_known && media_size_bytes == 8 &&
         !strcmp(media_format, "MP3"));
  media_ui_read_file_info("/no-kplayer-such-file.flac");
  assert(!media_size_known && !media_size_bytes &&
         !strcmp(media_format, "FLAC"));
  build_music_queue();
  assert(queue_count == 1 && strstr(queue_paths[0], "Teste.mp3"));
  key(SDLK_BACKSPACE, false);
  assert(!strcmp(music_folder, card2) && mode == 4 && queue_count == 1);
  key(SDLK_SPACE, false);
  assert(audio_panel == 1 && queue_selected == queue_index);
  key(SDLK_SPACE, false);
  assert(audio_panel == 2);
  key(SDLK_m, false);
  assert(audio_panel == 0);
  key(SDLK_SPACE, false);
  assert(audio_panel == 1);
  /* Contextual Options: Music (mode 4) opens OPT_SEC_MUSIC */
  open_options();
  assert(opt_section == OPT_SEC_MUSIC && option == 12);
  int previous_language = language;
  language = 1;
  assert(!strcmp(opt_label_for(89), "Find lyrics and cover art over Wi-Fi"));
  assert(!strcmp(opt_label_for(19), "Check for updates"));
  language = previous_language;
  draw_options();
  key(SDLK_BACKSPACE, false);
  assert(mode == 4);
  /* Contextual Options: Video (mode 1) opens OPT_SEC_VIDEO */
  mode = 1;
  open_options();
  assert(opt_section == OPT_SEC_VIDEO && option == 0);
  key(SDLK_BACKSPACE, false);
  assert(mode == 1);
  /* Contextual Options: IPTV (mode 8) opens OPT_SEC_IPTV */
  mode = 8;
  open_options();
  assert(opt_section == OPT_SEC_IPTV && option == 50);
  key(SDLK_BACKSPACE, false);
  assert(mode == 8);
  /* Contextual Options: Radio (mode 7) opens OPT_SEC_RADIO */
  mode = 7;
  open_options();
  assert(opt_section == OPT_SEC_RADIO && option == 60);
  key(SDLK_BACKSPACE, false);
  assert(mode == 7);
  /* Contextual Options: Home (mode 3) opens OPT_SEC_HOME with Organizar blocos first */
  mode = 3;
  open_options();
  assert(opt_section == OPT_SEC_HOME && option == OPT_ORGANIZE_HOME);
  draw_options();
  /* General Options opened from OPT_SEC_HOME enters OPT_SEC_ROOT submenu grid */
  opt_enter_section(OPT_SEC_ROOT);
  assert(opt_section == OPT_SEC_ROOT && option == OPT_GO_CAT_CONTROLS);
  draw_options();
  /* Helper: verify master flat list still contains key items without clutter */
  int idx_sys_mp = -1, idx_ss = -1, idx_cmd = -1;
  for (int i = 0; i < OPT_ROOT_COUNT; i++) {
    if (opt_root_ids[i] == 27) idx_sys_mp = i;
    if (opt_root_ids[i] == 25) idx_ss = i;
    if (opt_root_ids[i] == 20) idx_cmd = i;
  }
  assert(idx_sys_mp >= 0 && idx_ss >= 0 && idx_cmd >= 0);
  /* Test entering and exiting every category submenu */
  for (int ci = 0; ci < 6; ci++) {
    opt_enter_section(OPT_SEC_ROOT);
    opt_cursor = ci;
    opt_sync_option_id();
    key(SDLK_RETURN, false);
    assert(opt_is_cat_section(opt_section));
    draw_options();
    key(SDLK_BACKSPACE, false);
    assert(opt_section == OPT_SEC_ROOT);
  }
  /* Enter Controles submenu and toggle OPT_SWAP_AB */
  opt_enter_section(OPT_SEC_CAT_CONTROLS);
  assert(opt_section == OPT_SEC_CAT_CONTROLS && option == OPT_SWAP_AB && !swap_ab);
  key(SDLK_RIGHT, false);
  assert(swap_ab);
  key(SDLK_RIGHT, true);
  assert(swap_ab);
  /* A/Return returns to OPT_SEC_ROOT, then OPT_SEC_HOME, then Home */
  key(SDLK_RETURN, false);
  assert(mode == 2 && opt_section == OPT_SEC_ROOT);
  key(SDLK_RETURN, false);
  assert(mode == 2 && opt_section == OPT_SEC_HOME);
  key(SDLK_RETURN, false);
  assert(mode == 3);
  open_options();
  opt_enter_section(OPT_SEC_CAT_CONTROLS);
  assert(option == OPT_SWAP_AB);
  key(SDLK_BACKSPACE, false);
  assert(!swap_ab && mode == 2);
  draw_home();
  /* Enter Áudio submenu and select Mini-Player no Sistema Inteiro (27) */
  setenv("KPLAYER_TEST_SYS_INJECT", "ok", 1);
  setenv("KPLAYER_NO_REBOOT", "1", 1);
  opt_enter_section(OPT_SEC_CAT_AUDIO);
  int cnt_audio = 0;
  const int *audio_list = NULL;
  cnt_audio = opt_current_list(&audio_list);
  for (int i = 0; i < cnt_audio; i++)
    if (audio_list[i] == 27) opt_cursor = i;
  opt_sync_option_id();
  assert(option == 27);
  bool prev_sys_mp = system_miniplayer_installed;
  /* First press opens experimental risk/backup warning without modifying state yet */
  key(SDLK_RIGHT, false);
  assert(mode == 10 && stream_notice_target == (prev_sys_mp ? 28 : 27));
  draw_stream_notice();
  /* Cancel keeps state unchanged */
  key(SDLK_BACKSPACE, false);
  assert(mode == 2);
  assert(system_miniplayer_installed == prev_sys_mp);
  /* Open again and confirm -> installs and sets kp_reboot_on_exit */
  key(SDLK_RIGHT, false);
  assert(mode == 10 && stream_notice_target == (prev_sys_mp ? 28 : 27));
  kp_reboot_on_exit = false;
  key(SDLK_RETURN, false);
  assert(mode == 2);
  assert(system_miniplayer_installed != prev_sys_mp);
  assert(bg_audio_preview == system_miniplayer_installed);
  assert(kp_reboot_on_exit == true);
  save_settings();
  bg_audio_preview = prev_sys_mp;
  load_settings();
  assert(bg_audio_preview != prev_sys_mp);
  /* Toggle again -> opens uninstall/reboot confirmation (28) */
  kp_reboot_on_exit = false;
  key(SDLK_RIGHT, false);
  assert(mode == 10 && stream_notice_target == (prev_sys_mp ? 27 : 28));
  draw_stream_notice();
  key(SDLK_RETURN, false);
  assert(mode == 2);
  assert(system_miniplayer_installed == prev_sys_mp);
  assert(kp_reboot_on_exit == true);
  kp_reboot_on_exit = false;
  unsetenv("KPLAYER_TEST_SYS_INJECT");
  unsetenv("KPLAYER_NO_REBOOT");
  unlink("system-audio.json");
  save_settings();
  /* Enter Tela e Aparência submenu -> Protetor de tela (25) -> opens OPT_SEC_SCREENSAVER */
  opt_enter_section(OPT_SEC_CAT_DISPLAY);
  const int *disp_list = NULL;
  int cnt_disp = opt_current_list(&disp_list);
  for (int i = 0; i < cnt_disp; i++)
    if (disp_list[i] == 25) opt_cursor = i;
  opt_sync_option_id();
  assert(option == 25);
  key(SDLK_RETURN, false);
  assert(opt_section == OPT_SEC_SCREENSAVER && option == 70);
  draw_options();
  int prev_ss = ss_timeout_idx;
  key(SDLK_RIGHT, false);
  assert(ss_timeout_idx != prev_ss);
  /* Back from screensaver returns to parent submenu (OPT_SEC_CAT_DISPLAY) */
  key(SDLK_BACKSPACE, false);
  assert(opt_section == OPT_SEC_CAT_DISPLAY);
  /* Test all 5 WMP visualizer styles + clock/weather + lyrics in mode 13 */
  ss_open(4);
  assert(mode == 13);
  for (int v = 0; v < SS_VIZ_COUNT; v++) {
    ss_viz_style = v;
    draw_screensaver();
  }
  key(SDLK_e, false);
  assert(mode == 13);
  key(SDLK_x, false);
  assert(mode == 13);
  key(SDLK_y, false);
  assert(mode == 13);
  key(SDLK_BACKSPACE, false);
  assert(mode == 4);
  mode = 2;
  /* Enter Controles submenu -> Rever comandos (20) -> opens mode 12 tutorial */
  opt_enter_section(OPT_SEC_CAT_CONTROLS);
  const int *ctrl_list = NULL;
  int cnt_ctrl = opt_current_list(&ctrl_list);
  for (int i = 0; i < cnt_ctrl; i++)
    if (ctrl_list[i] == 20) opt_cursor = i;
  opt_sync_option_id();
  assert(option == 20);
  key(SDLK_RETURN, false);
  assert(mode == 12 && tutorial_from_options);
  draw_tutorial();
  key(SDLK_BACKSPACE, false);
  assert(mode == 2 && opt_section == OPT_SEC_CAT_CONTROLS);
  /* Verify Seção +18 (28) and PIN +18 (29) are NOT in General Options (opt_root_ids), ONLY in IPTV Options */
  for (int i = 0; i < OPT_ROOT_COUNT; i++) {
    assert(opt_root_ids[i] != 28 && opt_root_ids[i] != 29);
  }
  int idx_28_in_iptv = -1;
  for (int i = 0; i < OPT_IPTV_COUNT; i++) {
    if (opt_iptv_ids[i] == 28) idx_28_in_iptv = i;
  }
  assert(idx_28_in_iptv >= 0);
  assert(!strcmp(iptv_source_slug(0), "saimo"));
  assert(!strcmp(iptv_source_slug(IPTV_SOURCE_SAIMO), "saimo"));
  assert(!strcmp(iptv_source_slug(1), "org"));
  assert(!strcmp(iptv_source_slug(IPTV_SOURCE_ORG), "org"));
  /* Verify that the adult tab stays locked until the notice is accepted. */
  assert(!adult_section_unlocked && iptv_source_count() == IPTV_SOURCE_ADULT);
  opt_enter_section(OPT_SEC_IPTV);
  assert(opt_section == OPT_SEC_IPTV);
  draw_options();
  opt_cursor = idx_28_in_iptv;
  opt_sync_option_id();
  assert(option == 28);
  key(SDLK_RETURN, false);
  assert(mode == 10 && stream_notice_target == 18 && !adult_section_unlocked);
  draw_stream_notice();
  /* A cancels and keeps +18 locked */
  key(SDLK_BACKSPACE, false);
  assert(mode == 2 && opt_section == OPT_SEC_IPTV && !adult_section_unlocked && iptv_source_count() == IPTV_SOURCE_ADULT);
  /* Open again, Y opens Terms page 5 (+18), A returns to notice, B confirms & unlocks */
  key(SDLK_RIGHT, false);
  assert(mode == 10 && stream_notice_target == 18);
  key(SDLK_m, false);
  assert(mode == 6 && terms_page == TERMS_COUNT - 1 && terms_return == 10);
  draw_terms();
  key(SDLK_BACKSPACE, false);
  assert(mode == 10 && stream_notice_target == 18);
  key(SDLK_RETURN, false);
  assert(mode == 2 && opt_section == OPT_SEC_IPTV && adult_section_unlocked && iptv_source_count() == IPTV_SOURCE_ADULT + 1);
  /* Verify +18 tab opens PornHub / XVideos chooser and maps slugs accurately */
  mode = 8;
  iptv_source = IPTV_SOURCE_ADULT;
  iptv_view = IPTV_VIEW_CATS;
  iptv_adult_provider = 0;
  iptv_adult_prov_sel = 0;
  draw_iptv();
  iptv_key(SDLK_DOWN);
  assert(iptv_adult_prov_sel == 1 && iptv_adult_provider == 0);
  iptv_key(SDLK_UP);
  assert(iptv_adult_prov_sel == 0 && iptv_adult_provider == 0);
  iptv_adult_provider = 1;
  assert(!strcmp(iptv_source_slug(IPTV_SOURCE_ADULT), "adult18"));
  iptv_key(SDLK_BACKSPACE);
  assert(iptv_adult_provider == 0 && mode == 8);
  iptv_adult_provider = 2;
  assert(!strcmp(iptv_source_slug(IPTV_SOURCE_ADULT), "xvideos"));
  iptv_key(SDLK_BACKSPACE);
  assert(iptv_adult_provider == 0 && mode == 8);
  mode = 2;
  opt_enter_section(OPT_SEC_IPTV);
  opt_cursor = idx_28_in_iptv;
  opt_sync_option_id();
  assert(option == 28);
  /* Toggling again immediately locks and hides the adult tab. */
  key(SDLK_RIGHT, false);
  assert(mode == 2 && !adult_section_unlocked && iptv_source_count() == IPTV_SOURCE_ADULT);
  /* Return to General Options root grid and verify penultimate is Verificar atualizacoes (19) and last is Sair (8) */
  opt_enter_section(OPT_SEC_ROOT);
  assert(opt_root_ids[OPT_ROOT_COUNT - 2] == 19);
  assert(opt_root_ids[OPT_ROOT_COUNT - 1] == 8);
  assert(opt_root_grid_ids[OPT_ROOT_GRID_COUNT - 2] == 19);
  assert(opt_root_grid_ids[OPT_ROOT_GRID_COUNT - 1] == 8);
  opt_cursor = OPT_ROOT_GRID_COUNT - 2;
  opt_sync_option_id();
  assert(option == 19);
  key(SDLK_RETURN, false);
  assert(opt_section == OPT_SEC_UPDATE);
  kp_upd_progress = 64;
  kp_upd_applying = true;
  draw_options();
  kp_upd_applying = false;
  kp_upd_progress = 0;
  key(SDLK_BACKSPACE, false);
  assert(opt_section == OPT_SEC_ROOT);
  opt_cursor = OPT_ROOT_GRID_COUNT - 1;
  opt_sync_option_id();
  assert(option == 8);
  running = 1;
  key(SDLK_RETURN, false);
  assert(!running);
  running = 1;
  mode = 4;
  clear_queue();
  {
    FmBgTrack batch[2];
    char captions[2][128];
    int selected = -1;
    queue_paths[0] = strdup("/music/first.mp3");
    queue_paths[1] = strdup("/music/second.mp3");
    queue_paths[2] = strdup("/music/third.mp3");
    queue_count = 3;
    queue_index = 2;
    assert(export_music_queue(batch, captions, 2, NULL, NULL, &selected) == 2);
    assert(selected == 0 && !strcmp(batch[1].title, "second.mp3"));
    assert(export_music_queue(batch, captions, 2, queue_paths[2], "Third", &selected) == 2);
    assert(selected == 1 && !strcmp(batch[1].title, "Third"));
    assert(!strcmp(batch[1].uri, queue_paths[2]) && !batch[1].is_radio);
    assert(export_music_queue(batch, captions, 0, queue_paths[2], "Third", &selected) == 0);
    clear_queue();
  }
  queue_count = 3;
  queue_index = 2;
  playing_audio = true;
  repeat_mode = 0;
  shuffle_enabled = false;
  assert(!queue_advance(1, true));
  repeat_mode = 2;
  assert(queue_advance(1, true) && queue_index == 0);
  repeat_mode = 1;
  assert(queue_advance(1, true) && queue_index == 0);
  repeat_mode = 0;
  shuffle_enabled = true;
  memset(shuffle_seen, 0, sizeof(shuffle_seen));
  shuffle_seen_count = 0;
  assert(queue_advance(1, true));
  assert(queue_advance(1, true));
  assert(!queue_advance(1, true));
  queue_count = 0;
  queue_index = 0;
  shuffle_enabled = false;
  repeat_mode = 0;
  clear_music_entries();
  music_folder[0] = 0;
  audio_panel = 0;
  mode = 0;
  locations_view = true;
  unlink(track);
  unlink(movie);
  unlink(linkdir);
  rmdir(nested);
  rmdir(card1);
  rmdir(card2);
  rmdir(temp);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3);
  locations_view = false;
  category = 0;
  snprintf(folder, sizeof(folder), "midias");
  note_until = 0;
  active = true;
  playing_audio = true;
  /* Button X on Home opens the Open-Meteo Weather App (asking IP vs Manual first) */
  weather_mode = WEATHER_MODE_UNSET;
  key(SDLK_SPACE, false);
  assert(mode == 11 && weather_view == WEATHER_VIEW_SETUP);
  draw_weather();
  key(SDLK_BACKSPACE, false);
  assert(mode == 3 && active);
  /* L1/R1 on Home jumps to active media player */
  key(SDLK_e, false);
  assert(mode == 4);
  key(SDLK_BACKSPACE, false);
  assert(mode == 3 && active);
  active = false;
  clear_items();
  items[0] = (Item){strdup("a.mp3"), strdup("midias/a.mp3"), false, 1};
  items[1] = (Item){strdup("b.mp4"), strdup("midias/b.mp4"), false, 1};
  items[2] = (Item){strdup("c.flac"), strdup("midias/c.flac"), false, 1};
  total = 3;
  selected = 2;
  build_queue();
  assert(queue_count == 2 && queue_index == 1);
  clear_items();
  assert(strstr(queue_paths[1], "c.flac"));
  clear_queue();
  draw_home();
  assert(screenshot("../../home-test.bmp"));
  draw_menu();
  assert(screenshot("../../empty-native.bmp"));
  draw_options();
  assert(screenshot("../../options-native.bmp"));
  /* RGB colour order and aspect render: 16:9 frame, no mocked decoder claims.
   */
  unsigned w = 1920, h = 1080, pitch, lines;
  char chroma[4];
  void *opaque = NULL;
  assert(format_video(&opaque, chroma, &w, &h, &pitch, &lines));
  for (unsigned y = 0; y < h; y++)
    for (unsigned x = 0; x < w; x++) {
      unsigned char *p = video.pixels + y * pitch + x * 4;
      p[0] = x < w / 3 ? 0 : x < 2 * w / 3 ? 0 : 255;
      p[1] = x >= w / 3 && x < 2 * w / 3 ? 255 : 0;
      p[2] = x < w / 3 ? 255 : 0;
      p[3] = 0;
    }
  video.ready = true;
  show_osd = false;
  draw_video();
  assert(screenshot("../../video-native.bmp"));
  /* Verify v2.1.2 + v2.1.3 + v2.1.4 standalone File Manager helpers, editor, PDF, bg-audio handoff & rendering */
  assert(fm_is_archive_name("roms.zip"));
  assert(fm_is_archive_name("BACKUP.7Z"));
  assert(fm_is_archive_name("pacote.tar.gz"));
  assert(!fm_is_archive_name("musica.mp3"));
  assert(fm_is_pdf_name("Manual-R36S.pdf"));
  assert(fm_is_pdf_name("GUIDE.PDF"));
  assert(!fm_is_pdf_name("manual.txt"));
  assert(fm_is_text_name("gamelist.xml"));
  assert(fm_is_text_name("guia.html"));
  assert(fm_is_text_name("notas.txt"));
  assert(fm_is_script_name("IniciarJogo.sh"));
  assert(!fm_is_script_name("musica.mp3"));
  assert(fm_is_playlist_name("canais.m3u8"));
  assert(fm_is_playlist_name("lista.m3u"));
  assert(fm_is_radio_file("estacoes.pls", "/roms/radios/estacoes.pls"));
  assert(fm_is_protected_path("/"));
  assert(fm_is_protected_path("/roms"));
  assert(!fm_is_protected_path("/roms/bgmusic/album"));
  char fm_spd[32], fm_eta[32];
  fm_format_speed(2.5 * 1024.0 * 1024.0, fm_spd, sizeof(fm_spd));
  assert(strstr(fm_spd, "MB/s") != NULL);
  fm_format_eta(85, fm_eta, sizeof(fm_eta));
  assert(strcmp(fm_eta, "1m 25s") == 0);
  {
    char fm_tmp[] = "/tmp/kplayer-fm214-XXXXXX";
    assert(mkdtemp(fm_tmp));
    char f_txt[512], f_m3u8[512], f_pls[512], f_elf[512], f_bg[512];
    snprintf(f_txt, sizeof(f_txt), "%s/guia.html", fm_tmp);
    snprintf(f_m3u8, sizeof(f_m3u8), "%s/canais.m3u8", fm_tmp);
    snprintf(f_pls, sizeof(f_pls), "%s/radios.pls", fm_tmp);
    snprintf(f_elf, sizeof(f_elf), "%s/emulationstation", fm_tmp);
    snprintf(f_bg, sizeof(f_bg), "%s/bg-launch.json", fm_tmp);
    FILE *ff = fopen(f_txt, "wb");
    assert(ff);
    fputs("<html>\n<body>KPlayer</body>\n</html>\n", ff);
    fclose(ff);
    ff = fopen(f_m3u8, "wb");
    assert(ff);
    fputs("#EXTM3U\n#EXTINF:-1,Canal Teste\nhttps://example.org/stream.m3u8\n", ff);
    fclose(ff);
    ff = fopen(f_pls, "wb");
    assert(ff);
    fputs("[playlist]\nNumberOfEntries=1\nFile1=https://example.org/radio.mp3\nTitle1=Radio Teste\n", ff);
    fclose(ff);
    ff = fopen(f_elf, "wb");
    assert(ff);
    const unsigned char elf_hdr[8] = {0x7f, 'E', 'L', 'F', 2, 1, 1, 0};
    assert(fwrite(elf_hdr, 1, sizeof(elf_hdr), ff) == sizeof(elf_hdr));
    fclose(ff);
    assert(chmod(f_elf, 0755) == 0);
    assert(fm_is_executable_file(f_elf, S_IFREG | 0755));
    assert(!fm_is_executable_file(f_txt, S_IFREG | 0644));
    fm_ensure_buffers();

    /* v2.1.4 Background audio handoff JSON writer */
    assert(fm_write_bg_launch_json(f_bg, "/roms/ports/Celeste.sh", true, true,
                                   "radio", "https://example.org/radio.mp3",
                                   12000, 50, "Radio Teste"));
    FILE *fbg = fopen(f_bg, "rb");
    assert(fbg);
    char bg_buf[1024] = {0};
    size_t bg_n = fread(bg_buf, 1, sizeof(bg_buf) - 1, fbg);
    fclose(fbg);
    assert(bg_n > 20);
    assert(strstr(bg_buf, "\"bg_audio_enabled\": true") != NULL);
    assert(strstr(bg_buf, "\"media_type\": \"radio\"") != NULL);

    /* Native Text Editor open -> replace -> insert -> save -> render */
    assert(fm_ed_open(f_txt, "guia.html"));
    assert(fm_ed_count == 3 && strcmp(fm_ed_lines[1], "<body>KPlayer</body>") == 0);
    assert(fm_ed_replace_line(1, "<body>KPlayer v2.1.4</body>"));
    assert(fm_ed_insert_line(2, "<!-- ok -->"));
    assert(fm_ed_dirty && fm_ed_count == 4);
    assert(fm_ed_save());
    assert(!fm_ed_dirty);
    fm_view = FM_VIEW_EDITOR;
    draw_file_manager();
    fm_ed_free();

    /* Native Playlist & Radio parser -> render */
    assert(fm_parse_media_list(f_m3u8, "canais.m3u8", false));
    assert(fm_ml_count == 1 && strcmp(fm_ml_items[0].title, "Canal Teste") == 0);
    fm_view = FM_VIEW_MEDIA_LIST;
    draw_file_manager();
    assert(fm_parse_media_list(f_pls, "radios.pls", true));
    assert(fm_ml_count == 1 && strcmp(fm_ml_items[0].title, "Radio Teste") == 0);
    draw_file_manager();

    /* v2.1.4 Native PDF Viewer render smoke test */
    snprintf(fm_pdf_name, sizeof(fm_pdf_name), "Manual.pdf");
    snprintf(fm_pdf_title, sizeof(fm_pdf_title), "Manual KPlayer v2.1.4");
    snprintf(fm_pdf_engine, sizeof(fm_pdf_engine), "pdfcraft");
    fm_pdf_total_pages = 2;
    fm_pdf_page = 1;
    fm_pdf_text_mode = true;
    fm_pdf_text_buf = strdup("KPlayer PDF Reader\nPdfCraft R36S Compatible");
    fm_view = FM_VIEW_PDF;
    draw_file_manager();
    fm_pdf_clear_render();
    fm_view = FM_VIEW_BROWSE;

    /* v2.1.6 Native --bg-audio JSON queue + L3+R3 KPlayer Mini-Player state machine */
    FmBgTrack mp_tracks[3] = {
        {"/roms/bgmusic/track1.mp3", "Faixa Um", false},
        {"/roms/bgmusic/track2.mp3", "Faixa Dois", false},
        {"https://stream.example.org/radio.mp3", "Radio Ilha", true},
    };
    BgJackWatcher jack_test;
    bg_jack_init(&jack_test);
    assert(!bg_jack_poll_with_reopen(&jack_test, 100, "/nonexistent/kplayer-input"));
    assert(jack_test.next_reopen_ms == 5100);
    assert(!bg_jack_poll_with_reopen(&jack_test, 120, "/nonexistent/kplayer-input"));
    assert(jack_test.next_reopen_ms == 5100);
    BgMpState mp_st;
    bool prior_shuffle = shuffle_enabled;
    int prior_repeat = repeat_mode;
    shuffle_enabled = true;
    repeat_mode = 2;
    assert(fm_write_bg_launch_json_ext(f_bg, "", false, true, true, "radio",
        mp_tracks[2].uri, 0, 0, mp_tracks[2].title, "#22d3ee", mp_tracks, 3, 2));
    assert(bg_mp_load_json_file(f_bg, &mp_st));
    assert(mp_st.volume_pct == 0 && mp_st.current_index == 2 && mp_st.auto_play);
    assert(mp_st.shuffle && mp_st.repeat_mode == 2);
    char ready_reply[64];
    long long ready_seek = 0;
    mp_st.started = true;
    bg_mp_handle_ipc_line(&mp_st, "READY", 0, &ready_seek, ready_reply, sizeof(ready_reply));
    assert(!strcmp(ready_reply, "OK\twaiting\n"));
    mp_st.output_ready = true;
    bg_mp_handle_ipc_line(&mp_st, "READY", 0, &ready_seek, ready_reply, sizeof(ready_reply));
    assert(!strcmp(ready_reply, "OK\tplaying\n"));
    bg_mp_handle_ipc_line(&mp_st, "DIAG", 0, &ready_seek, ready_reply, sizeof(ready_reply));
    assert(!strcmp(ready_reply, "OK\tplaying\n"));
    mp_st.output_failed = true;
    bg_mp_handle_ipc_line(&mp_st, "DIAG", 0, &ready_seek, ready_reply, sizeof(ready_reply));
    assert(!strcmp(ready_reply, "OK\toutput_error\n"));
    mp_st.output_failed = false;
    shuffle_enabled = prior_shuffle;
    repeat_mode = prior_repeat;
    assert(fm_write_bg_launch_json_ext(
        f_bg, f_elf, true, true, true, "music", mp_tracks[1].uri, 12000, 55,
        mp_tracks[1].title, "#22d3ee", mp_tracks, 3, 1));
    assert(bg_mp_load_json_file(f_bg, &mp_st));
    assert(mp_st.track_count == 3 && mp_st.current_index == 1);
    assert(mp_st.volume_pct == 55 && mp_st.auto_play && !mp_st.overlay_open);
    assert(mp_st.selected_row == 0);
    assert(mp_st.accent_r == 0x22 && mp_st.accent_g == 0xd3 && mp_st.accent_b == 0xee);
    assert(mp_st.tracks[2].is_radio && !strcmp(mp_st.tracks[2].title, "Radio Ilha"));
    /* While Mini-Player is closed, normal gameplay/ES inputs must be completely ignored */
    assert(bg_mp_handle_action(&mp_st, BG_ACT_R2) == BG_RES_NONE);
    assert(bg_mp_handle_action(&mp_st, BG_ACT_L2) == BG_RES_NONE);
    assert(bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) == BG_RES_NONE);
    assert(bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) == BG_RES_NONE);
    assert(mp_st.current_index == 1 && !mp_st.overlay_open);
    /* L3+R3 opens KPlayer Mini-Player menu at row 0 */
    unsigned int r_open = bg_mp_handle_action(&mp_st, BG_ACT_L3_R3);
    assert((r_open & BG_RES_OPEN_OVERLAY) && mp_st.overlay_open && mp_st.selected_row == 0);
    /* Confirm on row 0 toggles play/pause */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_PAUSE_TOGGLED) &&
           mp_st.paused);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_PAUSE_TOGGLED) &&
           !mp_st.paused);
    /* D-Pad RIGHT moves to row 1 (PROXIMA MUSICA) and CONFIRM skips track (1 -> 2) */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_REDRAW) &&
           mp_st.selected_row == 1);
    unsigned int r_next = bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM);
    assert((r_next & BG_RES_TRACK_CHANGED) && mp_st.current_index == 2);
    /* Direct R2 shortcut wraps (2 -> 0) and highlights row 1 */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_R2) & BG_RES_TRACK_CHANGED) &&
           mp_st.current_index == 0 && mp_st.selected_row == 1);
    /* Direct L2 shortcut goes back (0 -> 2) and highlights row 2 */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_L2) & BG_RES_TRACK_CHANGED) &&
           mp_st.current_index == 2 && mp_st.selected_row == 2);
    /* Navigate to row 3 (VOLUME DO PLAYER) and adjust with RIGHT/LEFT down to 0% mute */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
           mp_st.selected_row == 3);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_VOLUME_CHANGED) &&
           mp_st.volume_pct == 65);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_LEFT) & BG_RES_VOLUME_CHANGED) &&
           mp_st.volume_pct == 55);
    mp_st.volume_pct = 10;
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_LEFT) & BG_RES_VOLUME_CHANGED) &&
           mp_st.volume_pct == 0);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_VOLUME_CHANGED) &&
           mp_st.volume_pct == 10);
    mp_st.volume_pct = 55;
    /* Volume -> repeat, left -> shuffle, right -> repeat -> radio. */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) && mp_st.selected_row == 5);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_LEFT) & BG_RES_REDRAW) && mp_st.selected_row == 4);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) && mp_st.shuffle);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_REDRAW) && mp_st.selected_row == 5);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) && mp_st.repeat_mode == 1);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_REDRAW) && mp_st.selected_row == 6);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
           mp_st.selected_row == 7);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
           mp_st.selected_row == 8);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_CLOSE_OVERLAY) &&
           !mp_st.overlay_open);
    /* Reopen with L3+R3 and close with L3+R3 toggle */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_L3_R3) & BG_RES_OPEN_OVERLAY) &&
           mp_st.overlay_open);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_L3_R3) & BG_RES_CLOSE_OVERLAY) &&
           !mp_st.overlay_open);
    /* Reopen with L3+R3 and close with A */
    assert((bg_mp_handle_action(&mp_st, BG_ACT_L3_R3) & BG_RES_OPEN_OVERLAY) &&
           mp_st.overlay_open);
    assert((bg_mp_handle_action(&mp_st, BG_ACT_CLOSE) & BG_RES_CLOSE_OVERLAY) &&
           !mp_st.overlay_open);

    /* R36S SDL_GAMECONTROLLERCONFIG parser (no L1/R1/Y hardware shortcuts), menu-only Radio & Tuya Smart */
    {
      const char *r36s_cfg =
          "190000004b4800000010000000010000,GO-Super Gamepad,a:b0,b:b1,x:b2,y:b3,"
          "leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,"
          "dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftstick:b12,rightstick:b13,"
          "back:b14,start:b15,guide:b16,platform:Linux,\n";
      BgSdlMap sm;
      assert(bg_mp_parse_sdl_mapping(r36s_cfg, "GO-Super Gamepad", &sm));
      assert(sm.valid && sm.l3_btn == 12 && sm.r3_btn == 13);
      assert(sm.back_btn == 14 && sm.start_btn == 15 && sm.guide_btn == 16);
      assert(sm.l2_btn == 6 && sm.r2_btn == 7 && sm.a_btn == 0 && sm.b_btn == 1);
      assert(sm.dpup_btn == 8 && sm.dpdown_btn == 9 && sm.dpleft_btn == 10 && sm.dpright_btn == 11);

      /* 0-track Mini-Player JSON must still succeed when bg_audio_enabled is true */
      BgMpState empty_mp;
      assert(bg_mp_parse_json_buf(
          "{\"bg_audio_enabled\":true,\"auto_play\":false,\"media_type\":\"none\",\"tracks\":[]}",
          &empty_mp));
      assert(empty_mp.track_count == 0 && !empty_mp.auto_play && empty_mp.tuya_window_open);
      assert((bg_mp_handle_action(&empty_mp, BG_ACT_L3_R3) & BG_RES_OPEN_OVERLAY) &&
             empty_mp.overlay_open);
      /* Disabled 0-track JSON and invalid JSON must fail */
      assert(!bg_mp_parse_json_buf("{\"bg_audio_enabled\":false,\"tracks\":[]}", &empty_mp));
      assert(!bg_mp_parse_json_buf("not-json", &empty_mp));

      /* SDL_GAMECONTROLLERCONFIG_FILE loader must require name match so DB line 1 isn't misapplied */
      char db_path[PATH_MAX];
      snprintf(db_path, sizeof(db_path), "%s/gamecontrollerdb.txt", fm_tmp);
      FILE *dbf = fopen(db_path, "wb");
      assert(dbf != NULL);
      fprintf(dbf,
              "030000005e0400008e02000010010000,Xbox 360 Controller,a:b0,b:b1,leftstick:b9,rightstick:b10,platform:Linux,\n"
              "%s",
              r36s_cfg);
      fclose(dbf);
      BgSdlMap sm_file;
      assert(bg_mp_load_sdl_mapping_file(db_path, "GO-Super Gamepad", &sm_file));
      assert(sm_file.valid && sm_file.l3_btn == 12 && sm_file.r3_btn == 13);
      assert(!bg_mp_load_sdl_mapping_file(db_path, "Unknown Unlisted Pad", &sm_file));
      unlink(db_path);

      /* Mini-Player Radio Menu + Tuya Smart Side Window (menu-only navigation & separate Tuya hide) */
      char r_fav[PATH_MAX], r_cache[PATH_MAX], r_udir[PATH_MAX], r_upls[PATH_MAX];
      char t_stat[PATH_MAX], t_tsv[PATH_MAX], t_cfg[PATH_MAX], t_panel_cfg[PATH_MAX];
      snprintf(r_fav, sizeof(r_fav), "%s/radio-favorites.tsv", fm_tmp);
      snprintf(r_cache, sizeof(r_cache), "%s/radio-cache.tsv", fm_tmp);
      snprintf(r_udir, sizeof(r_udir), "%s/radios_usuario", fm_tmp);
      snprintf(r_upls, sizeof(r_upls), "%s/radios_usuario/MinhaRadio.pls", fm_tmp);
      snprintf(t_stat, sizeof(t_stat), "%s/tuya_status.txt", fm_tmp);
      snprintf(t_tsv, sizeof(t_tsv), "%s/tuya_cache.tsv", fm_tmp);
      snprintf(t_cfg, sizeof(t_cfg), "%s/tuya_miniplayer.cfg", fm_tmp);
      snprintf(t_panel_cfg, sizeof(t_panel_cfg), "%s/miniplayer_tuya_panel.cfg", fm_tmp);
      assert(mkdir(r_udir, 0755) == 0);

      FILE *tf = fopen(r_fav, "wb");
      assert(tf);
      fputs("Antena 1\thttps://stream.example.org/antena1\n", tf);
      fclose(tf);
      tf = fopen(r_upls, "wb");
      assert(tf);
      fputs("[playlist]\nTitle1=Radio Casa\nFile1=https://stream.example.org/casa\n", tf);
      fclose(tf);
      tf = fopen(r_cache, "wb");
      assert(tf);
      fputs("Jovem Pan\thttps://stream.example.org/jp\tMP3\n", tf);
      fclose(tf);
      tf = fopen(t_stat, "wb");
      assert(tf);
      fputs("1\tUSR123\tdemo@example.com\tOK\n", tf);
      fclose(tf);
      tf = fopen(t_tsv, "wb");
      assert(tf);
      fputs("dev_sala\tLuz Sala\tSala\tlight\t\t1\t1\tswitch_led\t800\t1000\tsmartlife\n"
            "dev_hidden\tTomada Oculta\tQuarto\tplug\t\t1\t0\tswitch_1\t0\t1000\tsmartlife\n"
            "dev_fan\tVentilador\tQuarto\tplug\t\t1\t0\tswitch_1\t0\t1000\tsmartlife\n",
            tf);
      fclose(tf);
      tf = fopen(t_cfg, "wb");
      assert(tf);
      fputs("hide:dev_hidden\n", tf);
      fclose(tf);

      bg_mp_load_radios_from_dir(&mp_st, fm_tmp);
      bg_mp_load_tuya_from_dir(&mp_st, fm_tmp);
      assert(mp_st.radio_count == 4); /* Fav + User + Cache + track[2] Radio Ilha */
      assert(mp_st.tuya_linked && mp_st.tuya_count == 2); /* dev_hidden filtered out */
      assert(mp_st.tuya_window_open);
      assert(!strcmp(mp_st.tuya_devs[0].id, "dev_sala") && mp_st.tuya_devs[0].power_on);
      assert(!strcmp(mp_st.tuya_devs[1].id, "dev_fan") && !mp_st.tuya_devs[1].power_on);

      /* Open overlay -> enter Radio Menu ONLY via Player menu row 6 (no hardware button shortcuts) */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_L3_R3) & BG_RES_OPEN_OVERLAY) && mp_st.overlay_open);
      mp_st.active_pane = (int)KP_OV_PANE_PLAYER;
      mp_st.selected_row = 6;
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) &&
             mp_st.active_pane == (int)KP_OV_PANE_RADIO);
      /* Filter 1 = FAVORITAS -> only Antena 1 */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_REDRAW) &&
             mp_st.radio_filter == 1 && bg_mp_radio_filtered_count(&mp_st) == 1);
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_TRACK_CHANGED) &&
             mp_st.playing_radio_menu);
      const char *cur_uri = NULL, *cur_ttl = NULL;
      bool cur_rad = false;
      assert(bg_mp_current_media(&mp_st, &cur_uri, &cur_ttl, &cur_rad, NULL, NULL));
      assert(cur_rad && !strcmp(cur_ttl, "Antena 1"));
      /* Navigate inside Radio Menu to Refresh row (index == 1) and Back to Player row (index == 2) */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
             mp_st.radio_selected == 1);
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_RADIO_REFRESH) != 0);
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
             mp_st.radio_selected == 2);
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) &&
             mp_st.active_pane == (int)KP_OV_PANE_PLAYER && mp_st.overlay_open);

      /* Enter Tuya Smart Side Window ONLY via Player menu row 7 */
      mp_st.selected_row = 7;
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) &&
             mp_st.active_pane == (int)KP_OV_PANE_TUYA && mp_st.tuya_window_open);
      mp_st.tuya_selected = 1; /* Ventilador */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_TUYA_TOGGLE) &&
             mp_st.tuya_req_idx == 1);
      /* Move down to Refresh row (index == tuya_count == 2) and trigger scan */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_DOWN) & BG_RES_REDRAW) &&
             mp_st.tuya_selected == 2);
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_TUYA_SCAN) != 0);
      /* A in Tuya pane returns focus to Player menu WITHOUT hiding Tuya side window */
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CLOSE) & BG_RES_REDRAW) &&
             mp_st.active_pane == (int)KP_OV_PANE_PLAYER && mp_st.overlay_open && mp_st.tuya_window_open);

      /* Re-enter Tuya pane via row 7, move to OCULTAR TUYA SMART (index == tuya_count + 1 == 3) */
      mp_st.selected_row = 7;
      assert((bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM) & BG_RES_REDRAW) &&
             mp_st.active_pane == (int)KP_OV_PANE_TUYA);
      mp_st.tuya_selected = 3;
      unsigned int hide_res = bg_mp_handle_action(&mp_st, BG_ACT_CONFIRM);
      assert((hide_res & BG_RES_TUYA_VIS_CHANGED) && !mp_st.tuya_window_open &&
             mp_st.overlay_open && mp_st.active_pane == (int)KP_OV_PANE_PLAYER);
      /* Persist hidden preference to miniplayer_tuya_panel.cfg and reload */
      bg_mp_save_tuya_panel_pref(&mp_st, fm_tmp);
      mp_st.tuya_window_open = true;
      bg_mp_load_tuya_from_dir(&mp_st, fm_tmp);
      assert(!mp_st.tuya_window_open);

      /* Row 6 NAV_RIGHT switches back to Music queue */
      mp_st.selected_row = 6;
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_RIGHT) & BG_RES_TRACK_CHANGED) &&
             !mp_st.playing_radio_menu);

      /* Verify SHM fill + dual-window AND centered single-window RGBA rendering */
      KpOverlayShared ov;
      memset(&ov, 0, sizeof(ov));
      assert(KP_OV_VERSION == 7u && KP_OV_ROW_COUNT == 9);
      mp_st.selected_row = 1;
      mp_st.active_pane = (int)KP_OV_PANE_PLAYER;
      mp_st.battery_pct = 82;
      mp_st.pos_sec = 42;
      mp_st.dur_sec = 180;
      snprintf(mp_st.clock_hhmm, sizeof(mp_st.clock_hhmm), "21:45");
      mp_st.radio_filter = 0; /* TODAS */
      uint32_t *rgba = (uint32_t *)calloc((size_t)KP_OV_CARD_W * KP_OV_CARD_H, sizeof(uint32_t));
      assert(rgba != NULL);

      /* Case A: Tuya hidden -> Mini-Player centered at KP_OV_CENTER_LEFT_X, sides transparent */
      bg_mp_fill_shared(&ov, &mp_st);
      assert(ov.version == 7u && ov.tuya_window_open == 0u && ov.radio_total == 4);
      kp_ov_render_rgba(&ov, rgba);
      assert(rgba[1 * KP_OV_CARD_W + 20] == 0);
      assert(rgba[1 * KP_OV_CARD_W + KP_OV_CENTER_LEFT_X + 20] == kp_ov_rgba(0x22, 0xd3, 0xee, 255));
      assert(rgba[1 * KP_OV_CARD_W + KP_OV_CARD_W - 20] == 0);

      /* Row 7 NAV_LEFT toggles Tuya Smart side window back ON */
      mp_st.selected_row = 7;
      assert((bg_mp_handle_action(&mp_st, BG_ACT_NAV_LEFT) & BG_RES_TUYA_VIS_CHANGED) &&
             mp_st.tuya_window_open);
      mp_st.selected_row = 1;
      bg_mp_fill_shared(&ov, &mp_st);
      assert(ov.tuya_window_open == 1u && ov.tuya_visible_count == 2 && ov.radio_visible_count == 4);
      kp_ov_render_rgba(&ov, rgba);
      /* Case B: Dual window open -> rounded corner & gap transparent, left accent & row 1 bar lit */
      assert(rgba[0] == 0);
      assert(rgba[20 * KP_OV_CARD_W + (KP_OV_PANEL_W + 4)] == 0);
      assert(rgba[1 * KP_OV_CARD_W + 20] == kp_ov_rgba(0x22, 0xd3, 0xee, 255));
      int sel_y = 94 + 6;
      assert(rgba[sel_y * KP_OV_CARD_W + 212] == kp_ov_rgba(0x22, 0xd3, 0xee, 255));
      /* Focus Tuya side window and verify right window top accent bar lights up */
      mp_st.active_pane = (int)KP_OV_PANE_TUYA;
      bg_mp_fill_shared(&ov, &mp_st);
      kp_ov_render_rgba(&ov, rgba);
      assert(rgba[1 * KP_OV_CARD_W + (KP_OV_RIGHT_X + 20)] == kp_ov_rgba(0x22, 0xd3, 0xee, 255));
      /* Focus Radio Menu submenu and smoke-render */
      mp_st.active_pane = (int)KP_OV_PANE_RADIO;
      bg_mp_fill_shared(&ov, &mp_st);
      kp_ov_render_rgba(&ov, rgba);
      assert(rgba[1 * KP_OV_CARD_W + 20] == kp_ov_rgba(0x22, 0xd3, 0xee, 255));
      free(rgba);

      unlink(r_fav);
      unlink(r_cache);
      unlink(r_upls);
      rmdir(r_udir);
      unlink(t_stat);
      unlink(t_tsv);
      unlink(t_cfg);
      unlink(t_panel_cfg);
    }

    /* v2.1.7 Native upgrades: 4-direction Gamepad PIN, Watch History, Playlists, IPTV Favorites & New Screens */
    {
      /* 1. Salted 4-direction Gamepad PIN hash & verification */
      int def_code[4] = {1, 1, 2, 2};
      int alt_code[4] = {1, 4, 2, 3};
      uint64_t h1 = kp_pin_hash_seq(def_code);
      uint64_t h2 = kp_pin_hash_seq(alt_code);
      assert(h1 != 0 && h1 == kp_pin_default_hash() && h1 != h2);
      adult_pin_hash = h2;
      assert(kp_pin_hash_seq(alt_code) == adult_pin_hash);
      assert(kp_pin_hash_seq(def_code) != adult_pin_hash);

      /* 2. Multi-video Watch History persistence */
      char wh_tmp[] = "/tmp/kplayer-wh-XXXXXX";
      assert(mkdtemp(wh_tmp));
      char saved_wd[PATH_MAX];
      assert(getcwd(saved_wd, sizeof(saved_wd)) != NULL);
      assert(chdir(wh_tmp) == 0);
      kp_wh_loaded = false;
      kp_wh_count = 0;
      kp_wh_record("/roms/movies/filme_a.mp4", 125000, 3600000);
      kp_wh_record("/roms/movies/filme_b.mkv", 48000, 120000);
      long long out_dur = 0;
      assert(kp_wh_find_ms("/roms/movies/filme_a.mp4", &out_dur) == 125000 && out_dur == 3600000);
      kp_wh_loaded = false;
      kp_wh_count = 0;
      kp_wh_load();
      assert(kp_wh_find_ms("/roms/movies/filme_a.mp4", NULL) == 125000);
      assert(kp_wh_find_ms("/roms/movies/filme_b.mkv", NULL) == 48000);
      /* Near-end (>=95%) automatically clears resume entry */
      kp_wh_record("/roms/movies/filme_b.mkv", 118000, 120000);
      assert(kp_wh_find_ms("/roms/movies/filme_b.mkv", NULL) == 0);

      /* 3. Queue remove/reorder & custom .m3u playlist save/scan */
      clear_queue();
      queue_paths[0] = strdup("/roms/bgmusic/a.mp3");
      queue_paths[1] = strdup("/roms/bgmusic/b.mp3");
      queue_paths[2] = strdup("/roms/bgmusic/c.mp3");
      queue_count = 3;
      queue_index = 1;
      assert(kp_queue_move_at(1, -1));
      assert(!strcmp(queue_paths[0], "/roms/bgmusic/b.mp3") && queue_index == 0);
      char saved_pl[128] = "";
      assert(kp_queue_save_m3u("MinhaLista", saved_pl, sizeof(saved_pl)));
      assert(kp_playlists_scan() == 1);
      assert(kp_saved_playlist_count == 1 && strstr(kp_saved_playlists[0].name, "MinhaLista") != NULL);
      assert(kp_queue_remove_at(1));
      assert(queue_count == 2);
      clear_queue();
      unlink(kp_saved_playlists[0].path);
      rmdir("playlists");

      /* 4. IPTV Favorites persistence & top-pinning */
      iptv_fav_loaded = false;
      iptv_fav_count = 0;
      IptvChannel chs[2];
      memset(chs, 0, sizeof(chs));
      snprintf(chs[0].name, sizeof(chs[0].name), "Canal A");
      snprintf(chs[0].url, sizeof(chs[0].url), "https://example.org/a.m3u8");
      snprintf(chs[1].name, sizeof(chs[1].name), "Canal B");
      snprintf(chs[1].url, sizeof(chs[1].url), "https://example.org/b.m3u8");
      assert(iptv_fav_toggle_url(chs[1].url));
      assert(iptv_fav_is(chs[1].url) && !iptv_fav_is(chs[0].url));
      iptv_pin_favorites_first(chs, 2);
      assert(!strcmp(chs[0].name, "Canal B"));
      iptv_fav_loaded = false;
      iptv_fav_count = 0;
      iptv_fav_load();
      assert(iptv_fav_count == 1 && iptv_fav_is(chs[0].url));
      unlink("iptv_favorites.cfg");
      unlink("watch_history.cfg");
      assert(chdir(saved_wd) == 0 && rmdir(wh_tmp) == 0);

      /* 5. Smoke-render upgraded Video HUD (dock + A-B loop + lock), Wi-Fi, Diagnostics, Playlists & PIN modal */
      show_osd = true;
      video_dock_idx = 2;
      video_ab_a = 10000;
      video_ab_b = 45000;
      video_locked = false;
      draw_video();
      video_locked = true;
      draw_video();
      video_locked = false;
      video_dock_idx = 0;
      video_ab_a = -1;
      video_ab_b = -1;
      draw_wifi_transfer();
      draw_diagnostics();
      draw_playlists_picker();
      kp_pin_open_unlock(mode);
      kp_pin_draw_modal();
      kp_pin_modal_mode = KP_PIN_MODE_NONE;

      /* 6. Unified Notícias & Placar L1/R1 switching + Casa Smart (Tuya IoT) smoke test */
      mode = 15;
      news_detail_open = false;
      news_key(SDLK_e);
      assert(mode == 9);
      football_detail_open = false;
      football_key(SDLK_q);
      assert(mode == 15);

      tuya_count = 1;
      memset(&tuya_devices[0], 0, sizeof(tuya_devices[0]));
      snprintf(tuya_devices[0].id, sizeof(tuya_devices[0].id), "eb92a4c012345678");
      snprintf(tuya_devices[0].name, sizeof(tuya_devices[0].name), "Luz da Sala");
      snprintf(tuya_devices[0].room, sizeof(tuya_devices[0].room), "Sala");
      snprintf(tuya_devices[0].kind, sizeof(tuya_devices[0].kind), "light");
      snprintf(tuya_devices[0].ip, sizeof(tuya_devices[0].ip), "192.168.1.44");
      snprintf(tuya_devices[0].power_code, sizeof(tuya_devices[0].power_code), "switch_led");
      tuya_devices[0].online = true;
      tuya_devices[0].power_on = true;
      tuya_devices[0].brightness = 800;
      tuya_config_open = false;
      draw_tuya();
      tuya_config_open = true;
      draw_tuya();
      tuya_config_open = false;
      tuya_qr_open = true;
      tuya_qr_dim = 21;
      snprintf(tuya_qr_user_code, sizeof(tuya_qr_user_code), "TEST123");
      for (int qr_r = 0; qr_r < 21; qr_r++) {
        memset(tuya_qr_matrix[qr_r], (qr_r & 1) ? '#' : '.', 21);
        tuya_qr_matrix[qr_r][21] = 0;
      }
      draw_tuya();
      tuya_qr_open = false;
      tuya_qr_dim = 0;
      /* In-app Smart Life User Code virtual keyboard smoke test */
      tuya_open_kbd();
      assert(tuya_kbd_open);
      snprintf(tuya_qr_user_code, sizeof(tuya_qr_user_code), "AB12");
      tuya_kbd_row = 0;
      tuya_kbd_col = 0;
      draw_tuya();
      tuya_kbd_key(SDLK_SPACE);
      assert(strcmp(tuya_qr_user_code, "AB1") == 0);
      tuya_kbd_key(SDLK_RETURN);
      assert(strlen(tuya_qr_user_code) == 4);
      tuya_kbd_key(SDLK_BACKSPACE);
      assert(!tuya_kbd_open);
      tuya_qr_user_code[0] = 0;
      tuya_count = 0;
    }

    unlink(f_txt);
    unlink(f_m3u8);
    unlink(f_pls);
    unlink(f_elf);
    unlink(f_bg);
    rmdir(fm_tmp);
  }
  fm_open();
  draw_file_manager();
  fm_free_buffers();
  /* Unified single-frame changelog render */
  mode = 14;
  draw_changelog();
  mode = 3;

  SDL_DestroyTexture(video_texture);
  video_texture = NULL;
  for (int i = 0; i < CACHE; i++) {
    free(cache[i].s);
    if (cache[i].texture)
      SDL_DestroyTexture(cache[i].texture);
  }
  free(fontdata);
  free(bolddata);
  if (cover_texture)
    SDL_DestroyTexture(cover_texture);
  /* Verify v2.1.1 ALSA SFX release lifecycle & same-version reinstall disarm */
  sfx_set_boot_ready(false);
  sfx_play(SFX_CONFIRM);
  assert(sfx_device == 0);
  sfx_set_boot_ready(true);
  sfx_poll(1000u, true);
  sfx_release_device();
  assert(sfx_device == 0);
  pthread_mutex_lock(&kp_upd_mutex);
  kp_upd_reinstall_armed = true;
  pthread_mutex_unlock(&kp_upd_mutex);
  updater_disarm_reinstall();
  pthread_mutex_lock(&kp_upd_mutex);
  assert(!kp_upd_reinstall_armed);
  pthread_mutex_unlock(&kp_upd_mutex);

  media_library_join();
  clear_cached_media();
  clear_music_entries();
  free(video.pixels);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  puts(
      "PASS: IP location parsing and clock fallback, recursive 50 KB media "
      "discovery, swapped A/B and SELECT settings, "
      "settings exit, file size, format badge, progress bounds, audio "
      "shortcuts, local "
      "ID3 metadata/art/lyrics, Unicode, audio panels/browser, "
      "first run persistence, language changes, terms navigation and "
      "layout, storage roots, folders, filters, symlinks, missing storage, LRC "
      "sync, navigation, persistent queue, time, extensions, video "
      "buffers, UTF-8 font, empty/options/video/filemanager "
      "rendering");
  return 0;
}
