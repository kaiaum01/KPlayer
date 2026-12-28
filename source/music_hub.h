/* Music landing page using the existing library and queue. */
static int music_hub_focus;

static void draw_music_hub(void) {
  static const char *names[] = {"Favoritas", "Mix do dia", "Músicas", "Playlists salvas"};
  static const char *details[] = {"Faixas que você curtiu", "Até 25 faixas da biblioteca",
                                  "Todas as faixas locais", "Suas listas M3U"};
  const SDL_Color colors[] = {{140, 78, 126, 255}, {38, 128, 118, 255},
                              {69, 102, 156, 255}, {154, 98, 58, 255}};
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
  if (active && playing_audio && !playing_radio && !playing_podcast) {
    panel_card(24, 308, 592, 73, 12);
    label(tr("Tocando agora"), 39, 317, 12, accent, 548);
    label(title, 39, 342, 17, textc, 548);
  }
  label(ab_hint(tr("B Abrir  •  A Voltar")), 24, 403, 13, muted, 592);
  footer_hints(NULL, 0);
}

static void music_hub_key(SDL_Keycode keycode, bool repeat) {
  if (keycode == SDLK_LEFT || keycode == SDLK_RIGHT)
    music_hub_focus ^= 1;
  else if (keycode == SDLK_UP || keycode == SDLK_DOWN)
    music_hub_focus ^= 2;
  else if (keycode == SDLK_BACKSPACE && !repeat) {
    music_hub_library = music_daily_mix = false;
    mode = 3;
  } else if (keycode == SDLK_RETURN && !repeat) {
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
