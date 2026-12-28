/* Music landing page using the existing library and queue. */
static int music_hub_focus;

static void draw_music_hub(void) {
  static const char *names[] = {"Favoritas", "Mix do dia", "Músicas", "Playlists salvas"};
  static const char *details[] = {"Faixas que você curtiu", "Até 25 faixas da biblioteca",
                                  "Todas as faixas locais", "Suas listas M3U"};
  const SDL_Color colors[] = {{140, 78, 126, 255}, {38, 128, 118, 255},
                              {69, 102, 156, 255}, {154, 98, 58, 255}};
  bool has_now = active && playing_audio && !playing_radio && !playing_podcast;
  if (!has_now && music_hub_focus == 4) music_hub_focus = 2;
  backdrop();
  draw_header(tr("Músicas"));
  label(tr("Playlists inteligentes"), 24, 59, 25, textc, 592);
  for (int i = 0; i < 4; i++) {
    int x = 24 + (i % 2) * 302, y = 113 + (i / 2) * 90;
    bool focused = i == music_hub_focus;
    card(x, y, 290, 76, 12, focused, panel);
    rounded(x + 10, y + 10, 56, 56, 8, colors[i]);
    vinyl(x + 38, y + 38, 18, false);
    label(tr(names[i]), x + 78, y + 13, 17, focused ? accent : textc, 202);
    label(tr(details[i]), x + 78, y + 44, 12, muted, 202);
  }
  if (has_now) {
    bool np_focus = music_hub_focus == 4;
    card(24, 304, 592, 82, 12, np_focus, panel);
    label(tr("Tocando agora"), 39, 313, 12, accent, 380);
    label(title, 39, 334, 17, np_focus ? accent : textc, 420);
    if (artist[0]) label(artist, 39, 359, 12, muted, 420);
    rounded(466, 332, 134, 26, 7, np_focus ? accent : elevated);
    centered(tr("Ver artista"), 466, 338, 134, 11, np_focus ? accent_fg : textc);
  }
  label(ab_hint(music_hub_focus == 4 ? tr("B Perfil do artista  •  A Voltar")
                                     : tr("B Abrir  •  A Voltar")),
        24, 403, 13, muted, 592);
  footer_hints(NULL, 0);
}

static void music_hub_key(SDL_Keycode keycode, bool repeat) {
  bool has_now = active && playing_audio && !playing_radio && !playing_podcast;
  if (!has_now && music_hub_focus == 4) music_hub_focus = 2;
  if (keycode == SDLK_LEFT || keycode == SDLK_RIGHT) {
    if (music_hub_focus < 4) music_hub_focus ^= 1;
  } else if (keycode == SDLK_UP) {
    if (music_hub_focus == 4) music_hub_focus = 2;
    else if (music_hub_focus >= 2) music_hub_focus -= 2;
  } else if (keycode == SDLK_DOWN) {
    if (music_hub_focus < 2) music_hub_focus += 2;
    else if (has_now) music_hub_focus = 4;
  } else if (keycode == SDLK_BACKSPACE && !repeat) {
    music_hub_library = music_daily_mix = false;
    mode = 3;
  } else if (keycode == SDLK_RETURN && !repeat) {
    if (music_hub_focus == 4 && has_now) {
      artist_profile_open(artist, MUSIC_HUB_MODE);
      return;
    }
    music_hub_library = true;
    if (music_hub_focus == 3) {
      playlists_picker_open(MUSIC_HUB_MODE);
      return;
    }
    category = 1;
    favorites_view = music_hub_focus == 0;
    music_daily_mix = music_hub_focus == 1;
    menu_search[0] = 0;
    menu_search_kb = false;
    scan_automatic_media();
  }
}
