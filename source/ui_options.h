#ifndef KP_UI_OPTIONS_H
#define KP_UI_OPTIONS_H

static void track_label(bool subtitle, char *out, size_t n) {
  if (!player) {
    snprintf(out, n, "%s", subtitle ? tr("Desativada") : tr("Padrão"));
    return;
  }
  int id =
      subtitle ? libvlc_video_get_spu(player) : libvlc_audio_get_track(player);
  if (subtitle && id < 0) {
    snprintf(out, n, "%s", tr("Desativada"));
    return;
  }
  libvlc_track_description_t *list =
      subtitle ? libvlc_video_get_spu_description(player)
               : libvlc_audio_get_track_description(player);
  snprintf(out, n, "%s", tr("Padrão"));
  for (libvlc_track_description_t *t = list; t; t = t->p_next)
    if (t->i_id == id) {
      snprintf(out, n, "%s", t->psz_name ? t->psz_name : tr("Faixa"));
      break;
    }
  libvlc_track_description_list_release(list);
}
/* Virtual typing search keyboard for Vídeos & Gerenciador de Arquivos (v2.0.6) */
static const char *menu_kb_rows[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM. _"
};

static void menu_apply_search_now(void) {
  menu_search_kb = false;
  if (automatic_view) populate_automatic_from_cache();
  else scan();
}

static void draw_menu_search_keyboard(void) {
  backdrop();
  draw_header("PESQUISA");
  label("Pesquisar Vídeos e Arquivos", 24, 42, 23, textc, 580);
  label(ab_hint("Digite parte do nome • B digita • A apaga/fecha • X espaço"), 24, 72, 13, muted, 592);

  panel_card(24, 98, 592, 48, 12);
  char shown[80];
  snprintf(shown, sizeof(shown), "%.60s_", menu_search);
  label(shown[0] == '_' ? "Digite para filtrar..._" : shown, 40, 111, 18,
        menu_search[0] ? textc : muted, 560);

  const char *acts[3] = {"Buscar", "Limpar", tr("Voltar")};
  for (int i = 0; i < 3; i++) {
    bool focus = (menu_skb_row == 0 && menu_skb_col == i);
    card(24 + i * 200, 158, 192, 40, 10, focus, panel);
    centered(acts[i], 24 + i * 200, 169, 192, 15, focus ? accent : textc);
  }

  for (int r = 0; r < 4; r++) {
    int y = 212 + r * 58;
    for (int c = 0; c < 10; c++) {
      int x = 24 + c * 60;
      bool focus = (menu_skb_row == r + 1 && menu_skb_col == c);
      card(x, y, 54, 48, 10, focus, panel);
      char ch[4];
      char raw = menu_kb_rows[r][c];
      if (raw == ' ') snprintf(ch, sizeof(ch), "ESP");
      else { ch[0] = raw; ch[1] = 0; }
      centered(ch, x, y + 14, 54, raw == ' ' ? 12 : 17, focus ? accent : textc);
    }
  }
  const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Digitar"}, {"X", "Espaço"}, {"A", "Apagar"}, {"START", "Buscar"}};
  footer_hints(hints, 5);
}

static void menu_search_kb_key(SDL_Keycode k) {
  size_t len = strlen(menu_search);
  if (k == SDLK_UP) {
    menu_skb_row = (menu_skb_row + 4) % 5;
    if (menu_skb_row == 0 && menu_skb_col > 2) menu_skb_col = 2;
  } else if (k == SDLK_DOWN) {
    menu_skb_row = (menu_skb_row + 1) % 5;
    if (menu_skb_row == 0 && menu_skb_col > 2) menu_skb_col = 2;
  } else if (k == SDLK_LEFT) {
    int cols = menu_skb_row == 0 ? 3 : 10;
    menu_skb_col = (menu_skb_col + cols - 1) % cols;
  } else if (k == SDLK_RIGHT) {
    int cols = menu_skb_row == 0 ? 3 : 10;
    menu_skb_col = (menu_skb_col + 1) % cols;
  } else if (k == SDLK_BACKSPACE) {
    if (len > 0) menu_search[len - 1] = 0;
    else menu_apply_search_now();
  } else if (k == SDLK_SPACE) {
    if (len + 1 < sizeof(menu_search)) {
      menu_search[len] = ' ';
      menu_search[len + 1] = 0;
    }
  } else if (k == SDLK_RETURN) {
    if (menu_skb_row == 0) {
      if (menu_skb_col == 0) menu_apply_search_now();
      else if (menu_skb_col == 1) menu_search[0] = 0;
      else menu_apply_search_now();
    } else {
      char ch = menu_kb_rows[menu_skb_row - 1][menu_skb_col];
      if (len + 1 < sizeof(menu_search)) {
        menu_search[len] = ch;
        menu_search[len + 1] = 0;
      }
    }
  } else if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) ||
             k == SDLK_MINUS || k == SDLK_PERIOD) {
    if (len + 1 < sizeof(menu_search)) {
      menu_search[len] = (char)k;
      menu_search[len + 1] = 0;
    }
  }
  menu_dirty = true;
}

/* Contextual vertical Options menu (v2.0.6):
 * - General root (OPT_SEC_ROOT): strictly alphabetical (A-Z), no player/TV/radio clutter,
 *   penultimate [A] Verificar atualizacoes, last Sair.
 * - Video player (OPT_SEC_VIDEO), Music player (OPT_SEC_MUSIC),
 *   TV/IPTV (OPT_SEC_IPTV), Radio (OPT_SEC_RADIO): contextual options only! */
enum {
  OPT_SEC_ROOT = 0,
  OPT_SEC_WEATHER = 1,
  OPT_SEC_UPDATE = 2,
  OPT_SEC_VIDEO = 3,
  OPT_SEC_MUSIC = 4,
  OPT_SEC_IPTV = 5,
  OPT_SEC_RADIO = 6,
  OPT_SEC_SCREENSAVER = 7,
  OPT_SEC_HOME = 8,
  OPT_SEC_CAT_CONTROLS = 9,
  OPT_SEC_CAT_AUDIO = 10,
  OPT_SEC_CAT_DISPLAY = 11,
  OPT_SEC_CAT_HOME = 12,
  OPT_SEC_CAT_NETWORK = 13,
  OPT_SEC_CAT_SYSTEM = 14
};

static int opt_section = OPT_SEC_ROOT;
static int opt_entry_section = OPT_SEC_ROOT;
static int opt_parent_section = OPT_SEC_ROOT;
static int opt_cursor = 0;
static int opt_scroll = 0;

/* General Root order (strict A-Z, then penultimate [A] Verificar atualizacoes, then last Sair):
 * 80=Ação do timer de sono, 18=Adaptação de tela, 82=Backup e restauração,
 * 81=Brilho da tela, 22=Clima e Localização, 83=Diagnóstico do sistema,
 * 5=Idioma, 24=Layout da tela inicial, 27=Mini-Player no Sistema Inteiro,
 * 25=Protetor de tela, 20=Rever comandos, 26=Sons das teclas, 9=Tema,
 * 6=Termos de uso, 15=Timer de sono, 84=Transferir via Wi-Fi,
 * 19=[A] Verificar atualizações (penultimate), 8=Sair (last). */
enum {
  OPT_SWAP_AB = 90,
  OPT_ORGANIZE_HOME = 91,
  OPT_RESET_HOME = 92,
  OPT_YOUTUBE = 93,
  OPT_MINIMIZE = 94,
  OPT_CROSSFADE = 95,
  OPT_GAPLESS = 96,
  OPT_LOUDNESS = 97,
  OPT_AB_LOOP = 98,
  OPT_SLEEP_FADE = 99,
  OPT_SLEEP_EOT = 100,
  OPT_STATS = 101,
  OPT_GAME_DUCK = 102,
  OPT_GAME_MIX = 103,
  OPT_GAME_GENRE = 104,
  OPT_HOLD_LOCK = 105,
  OPT_HOLD_COMBO = 106,
  OPT_BATTERY_PROFILE = 107,
  OPT_AUTO_ECO = 108,
  OPT_LYRIC_OFFSET = 109,
  OPT_AUTO_LRC = 110,
  OPT_WEB_REMOTE = 111,
  OPT_PEER_R36S = 112,
  OPT_BACKUP_NOW = 113,
  OPT_REMAP_X = 114,
  OPT_REMAP_Y = 115,
  OPT_REMAP_L2 = 116,
  OPT_REMAP_R2 = 117,
  OPT_MINI_COMBO = 118,
  OPT_HOME_HIDE = 119,
  OPT_AUTO_COVER = 120,
  OPT_BLUETOOTH = 121,
  OPT_DYNAMIC_COVER = 122,
  OPT_HOME_STYLE = 123,
  OPT_GO_CAT_CONTROLS = 200,
  OPT_GO_CAT_AUDIO = 201,
  OPT_GO_CAT_DISPLAY = 202,
  OPT_GO_CAT_HOME = 203,
  OPT_GO_CAT_NETWORK = 204,
  OPT_GO_CAT_SYSTEM = 205
};
static bool kp_minimize_on_exit = false;
static bool kp_options_has_underlay = false;
static const int opt_home_ids[] = {OPT_ORGANIZE_HOME, OPT_HOME_STYLE, OPT_RESET_HOME, OPT_HOME_HIDE, OPT_SWAP_AB, OPT_WEB_REMOTE, 84, -98, 19, 8};
#define OPT_HOME_COUNT ((int)(sizeof(opt_home_ids) / sizeof(opt_home_ids[0])))
/* Master flat list preserved for reference/tests (no theme/home/adult clutter, penultimate 19, last 8) */
static const int opt_root_ids[] = {80, 18, 82, 81, OPT_BLUETOOTH, 22, 83, 5, OPT_DYNAMIC_COVER, OPT_ORGANIZE_HOME, OPT_HOME_STYLE, OPT_RESET_HOME, OPT_HOME_HIDE, 27, 25, 20, 26, 6, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_STATS, OPT_AUTO_COVER, OPT_AUTO_LRC, OPT_LYRIC_OFFSET, OPT_GAME_DUCK, OPT_GAME_MIX, OPT_GAME_GENRE, OPT_HOLD_LOCK, OPT_HOLD_COMBO, OPT_REMAP_X, OPT_REMAP_Y, OPT_REMAP_L2, OPT_REMAP_R2, OPT_MINI_COMBO, OPT_BATTERY_PROFILE, OPT_AUTO_ECO, OPT_WEB_REMOTE, OPT_PEER_R36S, OPT_BACKUP_NOW, 84, OPT_YOUTUBE, OPT_SWAP_AB, OPT_MINIMIZE, 19, 8};
#define OPT_ROOT_COUNT ((int)(sizeof(opt_root_ids) / sizeof(opt_root_ids[0])))
/* Full-screen Console Blade root grid (2x3 submenu cards + bottom Update & Exit tiles) */
static const int opt_root_grid_ids[] = {
    OPT_GO_CAT_CONTROLS, OPT_GO_CAT_AUDIO, OPT_GO_CAT_DISPLAY,
    OPT_GO_CAT_HOME, OPT_GO_CAT_NETWORK, OPT_GO_CAT_SYSTEM,
    19, 8};
#define OPT_ROOT_GRID_COUNT ((int)(sizeof(opt_root_grid_ids) / sizeof(opt_root_grid_ids[0])))
static const int opt_cat_controls_ids[] = {OPT_SWAP_AB, OPT_REMAP_X, OPT_REMAP_Y, OPT_REMAP_L2, OPT_REMAP_R2, OPT_MINI_COMBO, OPT_HOLD_LOCK, OPT_HOLD_COMBO, 20, -99};
static const int opt_cat_audio_ids[] = {OPT_MINIMIZE, 27, OPT_GAME_DUCK, OPT_GAME_MIX, OPT_GAME_GENRE, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_AUTO_COVER, OPT_AUTO_LRC, OPT_LYRIC_OFFSET, OPT_STATS, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, 80, OPT_YOUTUBE, -99};
static const int opt_cat_display_ids[] = {OPT_DYNAMIC_COVER, 81, 18, 25, 26, 5, -99};
static const int opt_cat_home_ids[] = {OPT_ORGANIZE_HOME, OPT_HOME_STYLE, OPT_RESET_HOME, OPT_HOME_HIDE, -99};
static const int opt_cat_network_ids[] = {OPT_BLUETOOTH, 84, OPT_WEB_REMOTE, OPT_PEER_R36S, 22, 82, OPT_BACKUP_NOW, -99};
static const int opt_cat_system_ids[] = {OPT_BATTERY_PROFILE, OPT_AUTO_ECO, 83, 6, -99};

static const int opt_weather_ids[] = {30, 31, 32, 11, 33, -99};
#define OPT_WEATHER_COUNT 6

static const int opt_update_ids[] = {40, 41, -99};
#define OPT_UPDATE_COUNT 3

static const int opt_screensaver_ids[] = {70, 71, 72, 73, 74, -99};
#define OPT_SCREENSAVER_COUNT 6

/* Video player contextual options ONLY */
static const int opt_video_ids[] = {0, 1, 2, 3, 81, 88, 4, 14, 15, -98};
#define OPT_VIDEO_COUNT ((int)(sizeof(opt_video_ids) / sizeof(opt_video_ids[0])))

/* Music player contextual options ONLY */
static const int opt_music_ids[] = {12, 89, OPT_DYNAMIC_COVER, OPT_AUTO_COVER, OPT_AUTO_LRC, 16, 7, 13, 85, 86, 87, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_LYRIC_OFFSET, OPT_STATS, 81, 4, 14, 0, 25, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, -98};
#define OPT_MUSIC_COUNT ((int)(sizeof(opt_music_ids) / sizeof(opt_music_ids[0])))

/* TV / IPTV contextual options ONLY (Seção +18 & PIN live strictly here) */
static const int opt_iptv_ids[] = {50, 51, 52, 53, 54, 28, 29, 6, -98};
#define OPT_IPTV_COUNT ((int)(sizeof(opt_iptv_ids) / sizeof(opt_iptv_ids[0])))

/* Radio contextual options ONLY */
static const int opt_radio_ids[] = {60, 61, 62, 87, 81, 25, 15, 6, -98};
#define OPT_RADIO_COUNT ((int)(sizeof(opt_radio_ids) / sizeof(opt_radio_ids[0])))

typedef struct {
  const char *btn;
  const char *action;
} CommandRow;

static const CommandRow opt_commands[] = {
    {"DIR", "Navegar menus, listas e avançar/voltar 10s"},
    {"B", "Confirmar, abrir item ou pausar/retomar"},
    {"A", "Voltar à tela anterior ou fechar menu"},
    {"X", "Clima (Início), trocar abas ou ocultar OSD"},
    {"Y", "Atualizar listas, trocar cidade ou opções"},
    {"L1 / R1", "Pesquisar (TV/Séries/Vídeos) ou trocar faixa"},
    {"L2 / FN", "Loop A-B rápido / Visualizador (em Músicas)"},
    {"START", "Pausar / retomar reprodução rapidamente"},
    {"SELECT", "Mover blocos (Início) ou opções da tela"},
};
#define OPT_COMMANDS_COUNT ((int)(sizeof(opt_commands) / sizeof(opt_commands[0])))

static void draw_tutorial(void) {
  backdrop();
  draw_header("COMANDOS");
  label(tutorial_from_options ? "Comandos do R36S" : "Bem-vindo! Conheça os Comandos",
        24, 42, 23, textc, 592);
  label(tutorial_from_options
            ? "Guia rápido dos botões • Pressione B ou A para voltar"
            : "Tutorial inicial • Você pode rever em Opções › Rever comandos",
        24, 72, 13, muted, 592);

  for (int i = 0; i < OPT_COMMANDS_COUNT; i++) {
    int y = 98 + i * 38;
    panel_card(20, y, 600, 34, 10);
    rounded(30, y + 5, 96, 24, 8, alpha(accent, 40));
    centered(ab_hint(opt_commands[i].btn), 30, y + 10, 96, 12, accent);
    label(opt_commands[i].action, 138, y + 9, 14, textc, 470);
  }

  rounded(20, 416, 600, 48, 12, accent);
  centered(tutorial_from_options
               ? "B ou A  •  Voltar às Opções"
               : ab_hint("B  •  Entendi, começar a usar o K PLAYER"),
           20, 430, 600, 16, bg);
  const FooterHint hints[] = {{"B", "Voltar"}, {"A", "Voltar"}};
  footer_hints(hints, 2);
}

static void opt_enter_section(int sec);

static void tutorial_key(SDL_Keycode k) {
  if (k == SDLK_RETURN || k == SDLK_BACKSPACE || k == SDLK_SPACE || k == SDLK_m) {
    if (tutorial_from_options) {
      tutorial_from_options = false;
      mode = 2;
      opt_enter_section((opt_section >= OPT_SEC_CAT_CONTROLS && opt_section <= OPT_SEC_CAT_SYSTEM)
                            ? opt_section
                            : OPT_SEC_ROOT);
    } else {
      tutorial_done = true;
      save_settings();
      mode = strcmp(seen_version, KPLAYER_VERSION) != 0 ? 14 : 3;
    }
    menu_dirty = true;
  }
}

/* One-time Post-Update Changelog Screen (mode 14) — shown once per new version. */
static char changelog_items[6][160];
static int changelog_count = 0;
static bool changelog_loaded = false;

static void changelog_ensure_loaded(void) {
  if (changelog_loaded) return;
  changelog_loaded = true;
  changelog_count = 0;
  FILE *f = fopen("changelog.txt", "r");
  if (f) {
    char line[256];
    while (changelog_count < 6 && fgets(line, sizeof(line), f)) {
      size_t len = strlen(line);
      while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
        line[--len] = 0;
      char *p = line;
      while (*p == ' ' || *p == '\t' || *p == '-') p++;
      if (*p)
        snprintf(changelog_items[changelog_count++], sizeof(changelog_items[0]), "%.159s", p);
    }
    fclose(f);
  }
  if (changelog_count == 0) {
    static const char *const builtin[] = {
        "Podcasts via RSS, com busca por nome, reprodução por streaming e episódios baixados para ouvir sem Wi-Fi.",
        "Busca opcional de letras sincronizadas no LRCLIB para faixas MP3 e FLAC, com gravação do .lrc ao lado da música.",
        "Crossfade de até três segundos na fila de músicas quando a saída de áudio permite dois players, e nivelamento por tags ReplayGain.",
        "Gravação de trechos de rádios com fluxo de áudio HTTP direto em musicas/Gravacoes.",
    };
    int n = (int)(sizeof(builtin) / sizeof(builtin[0]));
    for (int i = 0; i < n && changelog_count < 6; i++)
      snprintf(changelog_items[changelog_count++], sizeof(changelog_items[0]), "%.159s", builtin[i]);
  }
}

static int changelog_scroll = 0;

static void draw_changelog(void) {
  changelog_ensure_loaded();
  backdrop();
  draw_header("NOVIDADES");
  char heading[96];
  snprintf(heading, sizeof(heading), "Novidades da versão v%s", KPLAYER_VERSION);
  label(heading, 24, 42, 24, textc, 592);
  label("O que mudou nesta atualização • exibido apenas uma vez", 24, 71, 13, muted, 592);

  /* Single unified frame for the entire changelog (v2.1.3) */
  const int bx = 20, by = 94, bw = 600, bh = 312;
  panel_card(bx, by, bw, bh, 14);

  int count = changelog_count;
  int max_visible = 5;
  int max_scroll = count > max_visible ? count - max_visible : 0;
  if (changelog_scroll < 0) changelog_scroll = 0;
  if (changelog_scroll > max_scroll) changelog_scroll = max_scroll;

  int visible = count - changelog_scroll;
  if (visible > max_visible) visible = max_visible;
  int row_h = visible <= 4 ? 72 : 58;
  int y = by + 10;

  for (int i = 0; i < visible; i++) {
    int idx = changelog_scroll + i;
    if (i > 0)
      rect(bx + 18, y - 3, bw - 36, 1, hairline());
    fill_circle(bx + 24, y + 18, 4, accent);
    wrapped(changelog_items[idx], bx + 40, y + 8, bw - 62, 13, 17, 3, textc);
    y += row_h;
  }

  if (max_scroll > 0) {
    char pg[48];
    snprintf(pg, sizeof(pg), "D-Pad rolar (%d/%d)", changelog_scroll + 1, max_scroll + 1);
    int pw = (int)measure(pg, 11);
    label(pg, bx + bw - pw - 14, by + bh - 18, 11, muted, 160);
  }

  rounded(20, 418, 600, 46, 12, accent);
  centered(ab_hint("B  •  Continuar para o K PLAYER"), 20, 431, 600, 16, bg);
  const FooterHint hints[] = {{"DIR", "Rolar"}, {"B", "Continuar"}, {"A", "Fechar"}};
  footer_hints(hints, 3);
}

static void changelog_key(SDL_Keycode k) {
  int max_scroll = changelog_count > 5 ? changelog_count - 5 : 0;
  if (k == SDLK_UP && changelog_scroll > 0) {
    changelog_scroll--;
    return;
  }
  if (k == SDLK_DOWN && changelog_scroll < max_scroll) {
    changelog_scroll++;
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_BACKSPACE || k == SDLK_SPACE || k == SDLK_m) {
    snprintf(seen_version, sizeof(seen_version), "%s", KPLAYER_VERSION);
    save_settings();
    changelog_scroll = 0;
    mode = 3;
    menu_dirty = true;
  }
}

static int opt_current_list(const int **out_ids) {
  switch (opt_section) {
  case OPT_SEC_WEATHER:
    *out_ids = opt_weather_ids;
    return OPT_WEATHER_COUNT;
  case OPT_SEC_UPDATE:
    *out_ids = opt_update_ids;
    return OPT_UPDATE_COUNT;
  case OPT_SEC_VIDEO:
    *out_ids = opt_video_ids;
    return OPT_VIDEO_COUNT;
  case OPT_SEC_MUSIC:
    *out_ids = opt_music_ids;
    return OPT_MUSIC_COUNT;
  case OPT_SEC_IPTV:
    *out_ids = opt_iptv_ids;
    return OPT_IPTV_COUNT;
  case OPT_SEC_RADIO:
    *out_ids = opt_radio_ids;
    return OPT_RADIO_COUNT;
  case OPT_SEC_SCREENSAVER:
    *out_ids = opt_screensaver_ids;
    return OPT_SCREENSAVER_COUNT;
  case OPT_SEC_HOME:
    *out_ids = opt_home_ids;
    return OPT_HOME_COUNT;
  case OPT_SEC_CAT_CONTROLS:
    *out_ids = opt_cat_controls_ids;
    return (int)(sizeof(opt_cat_controls_ids) / sizeof(opt_cat_controls_ids[0]));
  case OPT_SEC_CAT_AUDIO:
    *out_ids = opt_cat_audio_ids;
    return (int)(sizeof(opt_cat_audio_ids) / sizeof(opt_cat_audio_ids[0]));
  case OPT_SEC_CAT_DISPLAY:
    *out_ids = opt_cat_display_ids;
    return (int)(sizeof(opt_cat_display_ids) / sizeof(opt_cat_display_ids[0]));
  case OPT_SEC_CAT_HOME:
    *out_ids = opt_cat_home_ids;
    return (int)(sizeof(opt_cat_home_ids) / sizeof(opt_cat_home_ids[0]));
  case OPT_SEC_CAT_NETWORK:
    *out_ids = opt_cat_network_ids;
    return (int)(sizeof(opt_cat_network_ids) / sizeof(opt_cat_network_ids[0]));
  case OPT_SEC_CAT_SYSTEM:
    *out_ids = opt_cat_system_ids;
    return (int)(sizeof(opt_cat_system_ids) / sizeof(opt_cat_system_ids[0]));
  default:
    *out_ids = opt_root_grid_ids;
    return OPT_ROOT_GRID_COUNT;
  }
}

static bool opt_is_cat_section(int sec) {
  return sec >= OPT_SEC_CAT_CONTROLS && sec <= OPT_SEC_CAT_SYSTEM;
}

static void opt_sync_option_id(void) {
  const int *ids = NULL;
  int cnt = opt_current_list(&ids);
  if (cnt <= 0) return;
  if (opt_cursor < 0) opt_cursor = 0;
  if (opt_cursor >= cnt) opt_cursor = cnt - 1;
  option = ids[opt_cursor];
}

static void opt_enter_section(int sec) {
  if (opt_section == OPT_SEC_UPDATE && sec != OPT_SEC_UPDATE)
    updater_disarm_reinstall();
  if ((sec == OPT_SEC_WEATHER || sec == OPT_SEC_UPDATE || sec == OPT_SEC_SCREENSAVER) &&
      (opt_is_cat_section(opt_section) || opt_section == OPT_SEC_ROOT ||
       opt_section == OPT_SEC_MUSIC || opt_section == OPT_SEC_RADIO)) {
    opt_parent_section = opt_section;
  }
  opt_section = sec;
  opt_cursor = 0;
  opt_scroll = 0;
  opt_sync_option_id();
}

static void opt_go_back(void) {
  if (opt_section == OPT_SEC_UPDATE)
    updater_disarm_reinstall();
  if (opt_section == opt_entry_section) {
    mode = return_mode;
    return;
  }
  if (opt_is_cat_section(opt_section)) {
    opt_enter_section(OPT_SEC_ROOT);
    return;
  }
  if (opt_section == OPT_SEC_WEATHER || opt_section == OPT_SEC_UPDATE ||
      opt_section == OPT_SEC_SCREENSAVER) {
    if (opt_is_cat_section(opt_parent_section) || opt_parent_section == OPT_SEC_MUSIC ||
        opt_parent_section == OPT_SEC_RADIO || opt_parent_section == OPT_SEC_ROOT) {
      opt_enter_section(opt_parent_section);
      return;
    }
    opt_enter_section(OPT_SEC_ROOT);
    return;
  }
  opt_enter_section(opt_entry_section);
}

static const char *opt_label_for(int id) {
  switch (id) {
  case 0: return tr("Velocidade");
  case 1: return tr("Formato da imagem");
  case 2: return tr("Faixa de áudio");
  case 3: return tr("Legendas");
  case 4: return tr("Modo de repetição");
  case 5: return tr("Idioma");
  case 6: return tr("Termos de uso");
  case 7: return tr("Favoritar faixa");
  case 8: return tr("Sair");
  case 11: return tr("Localização na barra");
  case 12: return tr("Aleatório");
  case 13: return tr("Minhas favoritas");
  case 14: return tr("Retomar mídia");
  case 15: return tr("Timer de sono");
  case 16: return tr("Equalizador");
  case 18: return tr("Adaptação de tela");
  case 19: return tr("Verificar atualizações");
  case 20: return tr("Rever comandos");
  case 22: return tr("Clima e Localização");
  case OPT_HOME_STYLE: return tr("Estilo do menu inicial");
  case OPT_ORGANIZE_HOME: return tr("Organizar blocos da tela inicial");
  case OPT_RESET_HOME: return tr("Restaurar ordem dos blocos");
  case 25: return tr("Protetor de tela");
  case OPT_SWAP_AB: return tr("Trocar A e B");
  case OPT_MINIMIZE: return tr("Minimizar (manter música)");
  case OPT_CROSSFADE: return tr("Crossfade entre faixas");
  case OPT_GAPLESS: return tr("Reprodução contínua (Gapless)");
  case OPT_LOUDNESS: return tr("Volume normalizado (ReplayGain)");
  case OPT_AB_LOOP: return tr("Loop A-B / Marcador");
  case OPT_SLEEP_FADE: return tr("Sono: Fade-out suave (30s)");
  case OPT_SLEEP_EOT: return tr("Sono: Parar no fim da faixa");
  case OPT_STATS: return tr("Retrospectiva K Player");
  case OPT_GAME_DUCK: return tr("Mixer Jogo + Música (reduzir)");
  case OPT_GAME_MIX: return tr("Volume da música no jogo");
  case OPT_GAME_GENRE: return tr("Playlist por jogo / gênero");
  case OPT_HOLD_LOCK: return tr("Modo Bolso / Trava de Botões");
  case OPT_HOLD_COMBO: return tr("Combo para destravar");
  case OPT_BATTERY_PROFILE: return tr("Perfil de economia de bateria");
  case OPT_AUTO_ECO: return tr("Economia automática (<20%)");
  case OPT_LYRIC_OFFSET: return tr("Ajuste de tempo da letra (.lrc)");
  case OPT_DYNAMIC_COVER: return tr("Cor da capa no tema");
  case OPT_AUTO_COVER: return tr("Baixar capa do álbum auto");
  case OPT_AUTO_LRC: return tr("Sincronizar letras (.lrc) auto");
  case OPT_WEB_REMOTE: return tr("Controle remoto pelo celular (QR)");
  case OPT_PEER_R36S: return tr("Transferir entre R36S (LAN)");
  case OPT_BACKUP_NOW: return tr("Salvar backup completo (.zip)");
  case OPT_REMAP_X: return tr("Remapear botão X");
  case OPT_REMAP_Y: return tr("Remapear botão Y");
  case OPT_REMAP_L2: return tr("Remapear gatilho L2");
  case OPT_REMAP_R2: return tr("Remapear gatilho R2");
  case OPT_MINI_COMBO: return tr("Combo do Mini-Player");
  case OPT_HOME_HIDE: return tr("Ocultar bloco focado da Home");
  case 26: return tr("Sons das teclas");
  case 27: return tr("Mini-Player no Sistema Inteiro");
  case 28: return tr("Seção +18");
  case 29: return tr("PIN da Seção +18 (4 direções)");
  case 30: return tr("Abrir aplicativo de Clima");
  case 31: return tr("Usar localização do meu IP");
  case 32: return tr("Pesquisar cidade manualmente");
  case 33: return tr("Limpar localização salva");
  case 40: return tr("Verificar nova versão agora");
  case 41: {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool armed = kp_upd_reinstall_armed;
    pthread_mutex_unlock(&kp_upd_mutex);
    if (avail) return tr("Baixar e atualizar (sem perder dados)");
    if (armed) return tr("CONFIRMAR: Reinstalar mesma versão agora");
    return tr("Reinstalar mesma versão (com aviso)");
  }
  case 50: return tr("Pesquisar canais / séries / filmes");
  case 51: return tr("Limpar pesquisa IPTV");
  case 52: return tr("Alternar aba IPTV");
  case 53: return tr("Atualizar listas e EPG");
  case 54: return tr("Adicionar URL M3U (Usuário)");
  case 60: return tr("Favoritar estação atual");
  case 61: return tr("Categoria de rádio");
  case 62: return tr("Atualizar estações");
  case 70: return tr("Tempo para ativar");
  case 71: return tr("Visualizador (WMP)");
  case 72: return tr("Relógio, data e clima");
  case 73: return tr("Letras sobre visualizador");
  case 74: return tr("Iniciar protetor agora");
  case 80: return tr("Ação do timer de sono");
  case 81: return tr("Brilho da tela");
  case 82: return tr("Backup e restauração (.zip)");
  case OPT_BLUETOOTH: return "Bluetooth";
  case 83: return tr("Diagnóstico do sistema");
  case OPT_YOUTUBE: return "YouTube";
  case 84: return tr("Transferir via Wi-Fi");
  case 85: return tr("Salvar fila como playlist (.m3u)");
  case 86: return tr("Carregar playlist salva (.m3u)");
  case 87: return tr("Apagar tela (modo bolso)");
  case 88: return tr("Travar controles do vídeo");
  case 89: return tr("Buscar letra e capa via Wi-Fi");
  case OPT_GO_CAT_CONTROLS: return tr("Controles e Botões");
  case OPT_GO_CAT_AUDIO: return tr("Áudio e Música");
  case OPT_GO_CAT_DISPLAY: return tr("Tela e Aparência");
  case OPT_GO_CAT_HOME: return tr("Menu Principal");
  case OPT_GO_CAT_NETWORK: return tr("Rede e Dispositivos");
  case OPT_GO_CAT_SYSTEM: return tr("Sistema e Bateria");
  case -98: return tr("Configurações gerais ›");
  case -99: return tr("← Voltar às Opções");
  default: return "";
  }
}

static void opt_value_for(int id, char *value, size_t cap) {
  value[0] = 0;
  switch (id) {
  case 0:
    snprintf(value, cap, "%.2fx", rate);
    break;
  case 1:
    snprintf(value, cap, "%s", fit ? tr("Preencher (corte)") : tr("Proporção original"));
    break;
  case 2:
  case 3:
    if (options_from_video && !preview_mode)
      track_label(id == 3, value, cap);
    else
      snprintf(value, cap, "%s", tr("Abra uma mídia"));
    break;
  case 4:
    snprintf(value, cap, "%s",
             repeat_mode == 1   ? tr("Repetir faixa")
             : repeat_mode == 2 ? tr("Repetir fila")
                                : tr("Desativada"));
    break;
  case 5:
    snprintf(value, cap, "%s", language_names[language]);
    break;
  case 6:
    snprintf(value, cap, "%s", tr("Abrir"));
    break;
  case 7:
    snprintf(value, cap, "%s",
             active && playing_audio
                 ? (is_favorite() ? tr("Ativada") : tr("Desativada"))
                 : tr("Abra uma mídia"));
    break;
  case 8:
    value[0] = 0; /* Only "Sair", nothing extra */
    break;
  case 11:
    snprintf(value, cap, "%s", tr(network_location_enabled ? "Ativada" : "Desativada"));
    break;
  case 12:
    snprintf(value, cap, "%s", tr(shuffle_enabled ? "Ativada" : "Desativada"));
    break;
  case 15: {
    const int minutes[] = {0, 15, 30, 45, 60, 90, 120};
    if (sleep_choice > 0 && sleep_choice < 7) snprintf(value, cap, "%d min", minutes[sleep_choice]);
    else snprintf(value, cap, "%s", tr("Desativada"));
    break;
  }
  case 16:
    if (eq_choice && eq_name_fn) {
      const char *name = eq_name_fn((unsigned)eq_choice - 1);
      snprintf(value, cap, "%s", name ? name : "-");
    } else snprintf(value, cap, "%s", tr("Desativada"));
    break;
  case 18:
    snprintf(value, cap, "Auto (%dx%d)", dev_w, dev_h);
    break;
  case 19: {
    char lat[32] = "";
    if (updater_managed_by_system())
      snprintf(value, cap, "%s", tr("Atualizado pelo sistema"));
    else if (updater_is_available(lat, sizeof(lat)))
      snprintf(value, cap, "v%.31s disponível", lat);
    else
      snprintf(value, cap, "v%s", KPLAYER_VERSION);
    break;
  }
  case 20:
    snprintf(value, cap, "%d comandos ›", OPT_COMMANDS_COUNT);
    break;
  case 22: {
    pthread_mutex_lock(&weather_mutex);
    int wm = weather_mode;
    char cname[64];
    snprintf(cname, sizeof(cname), "%.63s", weather_saved_city.name);
    pthread_mutex_unlock(&weather_mutex);
    if (wm == WEATHER_MODE_IP) snprintf(value, cap, "IP: %.48s", cname[0] ? cname : "Auto");
    else if (wm == WEATHER_MODE_MANUAL && cname[0]) snprintf(value, cap, "%.56s", cname);
    else snprintf(value, cap, "Configurar ›");
    break;
  }
  case OPT_ORGANIZE_HOME:
    snprintf(value, cap, "%s", tr("Mover blocos ›"));
    break;
  case OPT_RESET_HOME:
    snprintf(value, cap, "%s", tr("Padrão"));
    break;
  case 25:
    snprintf(value, cap, "%s ›", ss_timeout_labels[ss_timeout_idx % SS_TIMEOUT_COUNT]);
    break;
  case OPT_SWAP_AB:
    snprintf(value, cap, "%s", tr(swap_ab ? "A confirma • B volta" : "B confirma • A volta"));
    break;
  case OPT_MINIMIZE:
    snprintf(value, cap, "%s", tr("Segundo plano"));
    break;
  case OPT_CROSSFADE:
    if (audio_crossfade_sec > 0) snprintf(value, cap, "%ds", audio_crossfade_sec);
    else snprintf(value, cap, "%s", tr("Desativado"));
    break;
  case OPT_GAPLESS:
    snprintf(value, cap, "%s", tr(audio_gapless ? "Ativada" : "Desativada"));
    break;
  case OPT_LOUDNESS:
    snprintf(value, cap, "%s", tr(audio_loudness_norm ? "Ativado" : "Desativado"));
    break;
  case OPT_AB_LOOP:
    if (audio_ab_a >= 0 && audio_ab_b > audio_ab_a)
      snprintf(value, cap, "%llds → %llds", audio_ab_a / 1000, audio_ab_b / 1000);
    else if (audio_ab_a >= 0)
      snprintf(value, cap, "A: %llds (falta B)", audio_ab_a / 1000);
    else
      snprintf(value, cap, "%s", tr("Marcar A"));
    break;
  case OPT_SLEEP_FADE:
    snprintf(value, cap, "%s", tr(sleep_fade_out ? "Ativo" : "Desativado"));
    break;
  case OPT_SLEEP_EOT:
    snprintf(value, cap, "%s", tr(sleep_end_of_track ? "Ativo" : "Desativado"));
    break;
  case OPT_STATS: {
    unsigned long mins = (unsigned long)(audio_stats_sec / 60ULL);
    snprintf(value, cap, "%lu min · %lux", mins, audio_stats_plays);
    break;
  }
  case OPT_GAME_DUCK:
    snprintf(value, cap, "%s", tr(game_duck_enabled ? "Ativo" : "100% música"));
    break;
  case OPT_GAME_MIX:
    snprintf(value, cap, "%d%%", game_mix_pct);
    break;
  case OPT_GAME_GENRE: {
    static const char *const g_names[] = {"RPG / Lo-Fi", "Corrida / Synth", "Ação / Rock", "Luta / Hip-Hop"};
    snprintf(value, cap, "%s", g_names[game_genre_idx % 4]);
    break;
  }
  case OPT_HOLD_LOCK:
    snprintf(value, cap, "%s", tr(hold_locked ? "Travado" : "Destravado"));
    break;
  case OPT_HOLD_COMBO:
    snprintf(value, cap, "%s", hold_combo_mode ? "FN+SELECT" : "L2+R2");
    break;
  case OPT_BATTERY_PROFILE: {
    static const char *const b_names[] = {"Desempenho", "Equilibrado", "Economia"};
    snprintf(value, cap, "%s", tr(b_names[battery_profile % 3]));
    break;
  }
  case OPT_AUTO_ECO:
    snprintf(value, cap, "%s", tr(auto_eco_below20 ? "Ativada" : "Desativada"));
    break;
  case OPT_LYRIC_OFFSET:
    if (lyric_offset_ms == 0) snprintf(value, cap, "0.0s");
    else snprintf(value, cap, "%+.1fs", lyric_offset_ms / 1000.0);
    break;
  case OPT_HOME_STYLE:
    snprintf(value, cap, "%s", desktop_home ? "Desktop" : "Console");
    break;
  case OPT_DYNAMIC_COVER:
    snprintf(value, cap, "%s", tr(dynamic_cover_theme ? "Ativada" : "Desativada"));
    break;
  case OPT_AUTO_COVER:
    snprintf(value, cap, "%s", tr(auto_fetch_cover ? "Ativada" : "Desativada"));
    break;
  case OPT_AUTO_LRC:
    snprintf(value, cap, "%s", tr(auto_fetch_lrc ? "Ativada" : "Desativada"));
    break;
  case OPT_WEB_REMOTE:
    snprintf(value, cap, "%s", tr(web_remote_enabled ? "Abrir QR :8088/remote ›" : "Desativado"));
    break;
  case OPT_PEER_R36S: {
    static const char *const pm[] = {"Desativado", "Enviando", "Recebendo"};
    snprintf(value, cap, "%s", tr(pm[r36s_peer_mode % 3]));
    break;
  }
  case OPT_BACKUP_NOW:
    snprintf(value, cap, "%s", "backups/*.zip");
    break;
  case OPT_REMAP_X: {
    static const char *const rx[] = {"Padrão", "Loop A-B", "Visualizador", "Favorito", "Sem som"};
    snprintf(value, cap, "%s", tr(rx[remap_x % 5]));
    break;
  }
  case OPT_REMAP_Y: {
    static const char *const ry[] = {"Padrão", "Loop A-B", "Visualizador", "Favorito", "Sem som"};
    snprintf(value, cap, "%s", tr(ry[remap_y % 5]));
    break;
  }
  case OPT_REMAP_L2: {
    static const char *const rl[] = {"Loop A-B", "Vol -10%", "Visualizador", "Retrospectiva", "Brilho -10%", "Repetir"};
    snprintf(value, cap, "%s", tr(rl[remap_l2 % 6]));
    break;
  }
  case OPT_REMAP_R2: {
    static const char *const rr[] = {"+30s", "Vol +10%", "Visualizador", "Favorito", "Brilho +10%", "Repetir"};
    snprintf(value, cap, "%s", tr(rr[remap_r2 % 6]));
    break;
  }
  case OPT_MINI_COMBO: {
    static const char *const mc[] = {"L2+R2", "FN+START", "SELECT+START"};
    snprintf(value, cap, "%s", mc[mini_combo_mode % 3]);
    break;
  }
  case OPT_HOME_HIDE: {
    int item = blade_hub_item(dash_focus % HOME_BLADE_COUNT);
    bool hid = (item >= 0 && item < 32 && (home_hidden_mask & (1u << item)));
    snprintf(value, cap, "%s", tr(hid ? "Oculto (mostrar)" : "Visível (ocultar)"));
    break;
  }
  case 26:
    snprintf(value, cap, "%s", tr(ui_sfx_enabled ? "Ativada" : "Desativada"));
    break;
  case 27:
    snprintf(value, cap, "%s",
             tr(is_archr_system ? "Indisponível no Arch R" :
                system_miniplayer_installed ? "Injetado (R36S)" : "Desativado"));
    break;
  case 28:
    snprintf(value, cap, "%s",
             adult_section_unlocked ? "Desbloqueado" : "Bloqueado");
    break;
  case 29:
    snprintf(value, cap, "%s",
             adult_pin_enabled ? ab_hint("Ativo (B alterar)") : ab_hint("Desativado (B ativar)"));
    break;
  case 80:
    snprintf(value, cap, "%s",
             sleep_action == 1 ? "Desligar console" : "Pausar reprodução");
    break;
  case 81:
    snprintf(value, cap, "%d%%", kp_hw_brightness_pct);
    break;
  case 82:
    snprintf(value, cap, "Abrir ›");
    break;
  case 83:
    snprintf(value, cap, "Hardware & Som ›");
    break;
  case OPT_YOUTUBE:
    snprintf(value, cap, "Música e vídeo ›");
    break;
  case 84:
    snprintf(value, cap, "QR + PIN ›");
    break;
  case 85:
    snprintf(value, cap, "%d faixas", queue_count);
    break;
  case 86:
    snprintf(value, cap, "Abrir ›");
    break;
  case 87:
    snprintf(value, cap, "Economizar bateria");
    break;
  case 88:
    snprintf(value, cap, "%s", video_locked ? "Travados" : "Destravados");
    break;
  case 30:
    snprintf(value, cap, "Open-Meteo ›");
    break;
  case 31:
    snprintf(value, cap, weather_mode == WEATHER_MODE_IP ? "Ativo" : "Detectar");
    break;
  case 32:
    snprintf(value, cap, "Buscar ›");
    break;
  case 33:
    snprintf(value, cap, weather_mode == WEATHER_MODE_UNSET ? "Sem local" : "Remover");
    break;
  case 40:
    snprintf(value, cap, "GitHub updates/");
    break;
  case 41: {
    char lat[32] = "";
    if (updater_is_available(lat, sizeof(lat)))
      snprintf(value, cap, "Instalar v%.31s", lat);
    else
      snprintf(value, cap, "Preserva dados");
    break;
  }
  case 50:
    if (iptv_search_query[0]) snprintf(value, cap, "Filtro: %.40s", iptv_search_query);
    else snprintf(value, cap, "Teclado ›");
    break;
  case 51:
    snprintf(value, cap, iptv_search_query[0] ? "Limpar filtro" : "Sem filtro");
    break;
  case 52:
    snprintf(value, cap, "%s",
             iptv_source == 0 ? "Canais"
             : iptv_source == 1 ? "Filmes"
             : iptv_source == 2 ? "Séries"
                                : "Usuário");
    break;
  case 53:
    snprintf(value, cap, "Atualizar");
    break;
  case 54:
    snprintf(value, cap, "Inserir link ›");
    break;
  case 60:
    snprintf(value, cap, radio_count > 0 ? "Alternar" : "Sem estação");
    break;
  case 61:
    snprintf(value, cap, "%s", tr(radio_filter_names[radio_filter % 7]));
    break;
  case 62:
    snprintf(value, cap, "Recarregar");
    break;
  case 70:
    snprintf(value, cap, "%s", ss_timeout_labels[ss_timeout_idx % SS_TIMEOUT_COUNT]);
    break;
  case 71:
    snprintf(value, cap, "%s", ss_viz_labels[ss_viz_style % SS_VIZ_COUNT]);
    break;
  case 72:
    snprintf(value, cap, "%s", tr(ss_show_clock ? "Ativada" : "Desativada"));
    break;
  case 73:
    snprintf(value, cap, "%s", tr(ss_show_lyrics ? "Ativada" : "Desativada"));
    break;
  case 74:
    snprintf(value, cap, "Testar ›");
    break;
  case OPT_GO_CAT_CONTROLS:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_controls_ids) / sizeof(opt_cat_controls_ids[0])) - 1);
    break;
  case OPT_GO_CAT_AUDIO:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_audio_ids) / sizeof(opt_cat_audio_ids[0])) - 1);
    break;
  case OPT_GO_CAT_DISPLAY:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_display_ids) / sizeof(opt_cat_display_ids[0])) - 1);
    break;
  case OPT_GO_CAT_HOME:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_home_ids) / sizeof(opt_cat_home_ids[0])) - 1);
    break;
  case OPT_GO_CAT_NETWORK:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_network_ids) / sizeof(opt_cat_network_ids[0])) - 1);
    break;
  case OPT_GO_CAT_SYSTEM:
    snprintf(value, cap, "%d itens", (int)(sizeof(opt_cat_system_ids) / sizeof(opt_cat_system_ids[0])) - 1);
    break;
  case -98:
    snprintf(value, cap, "Categorias ›");
    break;
  case -99:
    value[0] = 0;
    break;
  default:
    snprintf(value, cap, "%s", tr("Abrir"));
  }
}

static void draw_opt_tile_icon(int id, int cx, int cy, SDL_Color ic) {
  int ix = cx - 16, iy = cy - 16;
  if (id == OPT_GO_CAT_CONTROLS) {
    /* Gamepad / D-pad */
    rounded_outline(ix + 2, iy + 8, 28, 16, 7, ic);
    rect(ix + 8, iy + 15, 8, 2, ic);
    rect(ix + 11, iy + 12, 2, 8, ic);
    fill_circle(ix + 23, iy + 13, 2, ic);
    fill_circle(ix + 26, iy + 16, 2, ic);
    fill_circle(ix + 20, iy + 16, 2, ic);
    fill_circle(ix + 23, iy + 19, 2, ic);
  } else if (id == OPT_GO_CAT_AUDIO) {
    /* Equalizer / Music bars */
    rect(ix + 5, iy + 13, 4, 13, ic);
    rect(ix + 11, iy + 6, 4, 20, ic);
    rect(ix + 17, iy + 10, 4, 16, ic);
    rect(ix + 23, iy + 15, 4, 11, ic);
  } else if (id == OPT_GO_CAT_DISPLAY) {
    /* Screen + brightness sun */
    rounded_outline(ix + 3, iy + 6, 26, 18, 4, ic);
    rect(ix + 11, iy + 26, 10, 2, ic);
    rect(ix + 15, iy + 24, 2, 3, ic);
    fill_circle(ix + 16, iy + 15, 4, ic);
  } else if (id == OPT_GO_CAT_HOME) {
    /* 2x2 Layout grid */
    rounded_outline(ix + 4, iy + 4, 11, 11, 3, ic);
    rounded_outline(ix + 17, iy + 4, 11, 11, 3, ic);
    rounded_outline(ix + 4, iy + 17, 11, 11, 3, ic);
    rounded(ix + 17, iy + 17, 11, 11, 3, ic);
  } else if (id == OPT_GO_CAT_NETWORK) {
    /* Wi-Fi arcs */
    for (int b = 0; b < 3; b++) {
      int rad = 18 - b * 5;
      for (int deg = -132; deg <= -48; deg++) {
        double ang = (double)deg * 3.14159265358979 / 180.0;
        int px = cx + (int)lround(cos(ang) * rad);
        int py = cy + 9 + (int)lround(sin(ang) * rad);
        rect(px, py, 2, 2, ic);
      }
    }
    fill_circle(cx, cy + 10, 2, ic);
  } else if (id == OPT_GO_CAT_SYSTEM) {
    /* Chip / Battery */
    rounded_outline(ix + 7, iy + 7, 18, 18, 4, ic);
    rect(ix + 12, iy + 12, 8, 8, ic);
    for (int k = 0; k < 3; k++) {
      int p = ix + 10 + k * 5;
      rect(p, iy + 3, 2, 4, ic);
      rect(p, iy + 25, 2, 4, ic);
      rect(ix + 3, iy + 10 + k * 5, 4, 2, ic);
      rect(ix + 25, iy + 10 + k * 5, 4, 2, ic);
    }
  } else if (id == 19) {
    /* Update download arrow */
    rect(ix + 15, iy + 4, 2, 16, ic);
    for (int s = 0; s < 6; s++) {
      rect(ix + 10 + s, iy + 14 + s, 2, 2, ic);
      rect(ix + 20 - s, iy + 14 + s, 2, 2, ic);
    }
    rect(ix + 6, iy + 24, 20, 3, ic);
  } else if (id == 8) {
    /* Power icon */
    ring(cx, cy + 1, 10, 7, ic);
    rounded(cx - 4, iy + 2, 8, 10, 2, panel);
    rect(cx - 1, iy + 3, 2, 11, ic);
  }
}

static const char *opt_cat_sub_for(int id) {
  switch (id) {
  case OPT_GO_CAT_CONTROLS: return tr("A/B, remapeamento e bolso");
  case OPT_GO_CAT_AUDIO: return tr("Crossfade, letras e mixer");
  case OPT_GO_CAT_DISPLAY: return tr("Cor da capa, brilho e idioma");
  case OPT_GO_CAT_HOME: return tr("Blocos e ordem da Home");
  case OPT_GO_CAT_NETWORK: return tr("Bluetooth, Wi-Fi e clima");
  case OPT_GO_CAT_SYSTEM: return tr("Bateria, diag. e termos");
  case 19: return tr("Auto-update seguro");
  case 8: return tr("Encerrar K Player");
  default: return "";
  }
}

static void draw_options(void) {
  const bool is_root = (opt_section == OPT_SEC_ROOT);
  const bool is_update = (opt_section == OPT_SEC_UPDATE);

  /* Full-screen OLED Console Blade style matching the Main Menu */
  backdrop();
  (void)kp_options_has_underlay;

  const char *sec_title = tr("Opções");
  const char *sec_sub = tr("Entre em uma categoria para ajustar");
  const char *hdr_name = tr("Opções");
  if (opt_section == OPT_SEC_WEATHER) {
    hdr_name = tr("Clima");
    sec_title = tr("Clima e Localização");
    sec_sub = tr("Open-Meteo • IP automático ou cidade manual");
  } else if (opt_section == OPT_SEC_UPDATE) {
    hdr_name = tr("Atualizações");
    sec_title = tr("Verificar atualizações");
    sec_sub = tr("Auto-update seguro sem perda de dados");
  } else if (opt_section == OPT_SEC_VIDEO) {
    hdr_name = tr("Vídeo");
    sec_title = tr("Opções do Vídeo");
    sec_sub = tr("Controles da reprodução de vídeo");
  } else if (opt_section == OPT_SEC_MUSIC) {
    hdr_name = tr("Música");
    sec_title = tr("Opções de Música");
    sec_sub = tr("Aleatório, equalizador, favoritas e sono");
  } else if (opt_section == OPT_SEC_IPTV) {
    hdr_name = "IPTV";
    sec_title = tr("Opções de TV / IPTV");
    sec_sub = tr("Pesquisa, abas, atualização e links M3U");
  } else if (opt_section == OPT_SEC_RADIO) {
    hdr_name = tr("Rádio");
    sec_title = tr("Opções de Rádio");
    sec_sub = tr("Favoritas, categorias, protetor e sono");
  } else if (opt_section == OPT_SEC_SCREENSAVER) {
    hdr_name = tr("Protetor");
    sec_title = tr("Protetor de Tela");
    sec_sub = tr("Visualizadores WMP, relógio e letras (.LRC)");
  } else if (opt_section == OPT_SEC_HOME) {
    hdr_name = tr("Início");
    sec_title = tr("Menu Principal");
    sec_sub = tr("Organize os blocos ou abra as categorias");
  } else if (opt_section == OPT_SEC_CAT_CONTROLS) {
    hdr_name = tr("Controles");
    sec_title = tr("Opções › Controles e Botões");
    sec_sub = tr("Troca A/B, remapeamento, modo bolso e guia");
  } else if (opt_section == OPT_SEC_CAT_AUDIO) {
    hdr_name = tr("Áudio");
    sec_title = tr("Opções › Áudio e Música");
    sec_sub = tr("Crossfade, capas, letras, sono e YouTube");
  } else if (opt_section == OPT_SEC_CAT_DISPLAY) {
    hdr_name = tr("Tela");
    sec_title = tr("Opções › Tela e Aparência");
    sec_sub = tr("Cor dinâmica da capa, brilho, protetor e idioma");
  } else if (opt_section == OPT_SEC_CAT_HOME) {
    hdr_name = tr("Início");
    sec_title = tr("Opções › Menu Principal");
    sec_sub = tr("Organize, oculte ou restaure os blocos da Home");
  } else if (opt_section == OPT_SEC_CAT_NETWORK) {
    hdr_name = tr("Rede");
    sec_title = tr("Opções › Rede e Dispositivos");
    sec_sub = tr("Bluetooth, Wi-Fi, controle QR, clima e backup");
  } else if (opt_section == OPT_SEC_CAT_SYSTEM) {
    hdr_name = tr("Sistema");
    sec_title = tr("Opções › Sistema e Bateria");
    sec_sub = tr("Energia, diagnóstico e termos de uso");
  }

  ui_expand();
  draw_header(hdr_name);

  if (is_root) {
    /* Sub-header matching home blade typography */
    label(tr("Opções e Configurações"), 22, 42, 18, textc, 420);
    label("v" KPLAYER_VERSION, ui.width-80, 46, 11, accent, 60);
    label(sec_sub, 22, 65, 11, muted, 596);

    /* 3 x 2 OLED Category Tile Grid (Main Menu Style) */
    const int gx = 20, gy = 90, gap = 12;
    const int cw = (ui.width - gx * 2 - gap * 2) / 3; /* 192 */
    const int ch = 108 + (ui.height-H)/2;
    for (int i = 0; i < 6; i++) {
      int id = opt_root_grid_ids[i];
      int col = i % 3;
      int row = i / 3;
      int x = gx + col * (cw + gap);
      int y = gy + row * (ch + gap);
      bool focus = (opt_cursor == i);
      card(x, y, cw, ch, 12, focus, panel);
      if (focus) {
        top_sheen(x + 2, y + 1, cw - 4, 24, alpha(accent, 28));
      } else {
        top_sheen(x + 2, y + 1, cw - 4, 18, alpha(hairline_top(), 22));
      }
      /* Rounded icon badge matching home tiles */
      int bx = x + 14, by = y + 14;
      rounded(bx, by, 40, 40, 10, focus ? alpha(accent, 42) : alpha(elevated, 230));
      rounded_outline(bx, by, 40, 40, 10, focus ? alpha(accent, 195) : hairline());
      draw_opt_tile_icon(id, bx + 20, by + 20, focus ? accent : textc);

      /* Item count badge top-right */
      char cnt_txt[24];
      opt_value_for(id, cnt_txt, sizeof(cnt_txt));
      label(cnt_txt, x + cw - 66, y + 18, 10, focus ? accent : dim, 54);

      /* Title & subtitle */
      label(opt_label_for(id), x + 14, y + ch-46, 13, focus ? accent : textc, cw - 28);
      label(opt_cat_sub_for(id), x + 14, y + ch-27, 10, muted, cw - 28);
    }

    /* Bottom row of 2 action tiles: Update (6) and Exit (7) */
    const int by_row = gy + 2 * (ch + gap) + 4;
    const int bw = (ui.width - gx * 2 - gap) / 2; /* 294 */
    const int bh = 74;
    for (int j = 0; j < 2; j++) {
      int idx = 6 + j;
      int id = opt_root_grid_ids[idx];
      int x = gx + j * (bw + gap);
      bool focus = (opt_cursor == idx);
      bool is_exit = (id == 8);
      if (is_exit && focus) {
        glow_rect(x, by_row, bw, bh, 12, (SDL_Color){244, 102, 118, 110}, 4);
        rounded_gradient(x, by_row, bw, bh, 12, (SDL_Color){68, 22, 28, 240}, (SDL_Color){30, 10, 14, 245});
        rounded_outline(x, by_row, bw, bh, 12, (SDL_Color){244, 102, 118, 230});
      } else {
        card(x, by_row, bw, bh, 12, focus, panel);
        if (focus) top_sheen(x + 2, by_row + 1, bw - 4, 20, alpha(accent, 28));
      }
      rounded(x + 14, by_row + 17, 40, 40, 10,
              is_exit ? (focus ? (SDL_Color){190, 56, 72, 90} : (SDL_Color){40, 18, 22, 220})
                      : (focus ? alpha(accent, 42) : alpha(elevated, 230)));
      rounded_outline(x + 14, by_row + 17, 40, 40, 10,
                      is_exit ? (SDL_Color){244, 102, 118, focus ? 210 : 85}
                              : (focus ? alpha(accent, 195) : hairline()));
      draw_opt_tile_icon(id, x + 34, by_row + 37,
                         is_exit ? (SDL_Color){248, 128, 140, 255} : (focus ? accent : textc));
      label(opt_label_for(id), x + 66, by_row + 18, 14,
            is_exit ? (SDL_Color){250, 150, 160, 255} : (focus ? accent : textc), bw - 140);
      label(opt_cat_sub_for(id), x + 66, by_row + 40, 10, muted, bw - 135);
      if (id == 19) {
        char uval[64];
        opt_value_for(19, uval, sizeof(uval));
        label(uval, x + bw - 92, by_row + 41, 10, focus ? accent : muted, 78);
      }
    }

    /* Clean OLED footer command bar (no L1/R1 tabs) */
    rounded(20, ui.height-50, ui.width - 40, 1, 0, hairline());
    int hx = 104+(ui.width-W)/2, hy = ui.height-38;
    media_ui_button_pill("DIR", hx, hy, 30);
    label(tr("Navegar"), hx + 35, hy + 4, 10, muted, 58);
    hx += 116;
    media_ui_button_circle("B", hx + 9, hy + 9);
    label(tr("Entrar"), hx + 24, hy + 4, 10, muted, 52);
    hx += 98;
    media_ui_button_circle("A", hx + 9, hy + 9);
    label(tr("Voltar"), hx + 24, hy + 4, 10, muted, 52);
    hx += 98;
    media_ui_button_pill("SELECT", hx, hy, 44);
    label(tr("Fechar"), hx + 49, hy + 4, 10, muted, 54);
    return;
  }

  /* Full-screen Console Blade Submenu View */
  const int px = 20, py = 42, pw = ui.width - 40, ph = ui.height-98;
  label(sec_title, px + 2, py, 18, textc, pw - 96);
  label("v" KPLAYER_VERSION, px + pw - 62, py + 4, 11, accent, 60);
  label(sec_sub, px + 2, py + 23, 11, muted, pw - 16);

  int list_top = py + 44;
  int row_h = 39;
  int row_step = 44;
  int visible_rows = 7+(ui.height-H)/row_step;

  if (is_update) {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool checking = kp_upd_checking;
    bool applying = kp_upd_applying;
    bool armed = kp_upd_reinstall_armed;
    int prog = kp_upd_progress;
    char cur[32], lat[32], nxt[32], src[32], msg[192], repo[128];
    char stage[96], detail[128];
    int ncnt = kp_upd_note_count;
    if (ncnt < 0) ncnt = 0;
    if (ncnt > 4) ncnt = 4;
    char notes[4][160];
    snprintf(cur, sizeof(cur), "%.31s", kp_upd_current);
    snprintf(lat, sizeof(lat), "%.31s", kp_upd_latest);
    snprintf(nxt, sizeof(nxt), "%.31s", kp_upd_next);
    snprintf(src, sizeof(src), "%.31s", kp_upd_source);
    snprintf(msg, sizeof(msg), "%.191s", kp_upd_message);
    snprintf(repo, sizeof(repo), "%.127s", kp_upd_repo);
    snprintf(stage, sizeof(stage), "%.95s", kp_upd_stage);
    snprintf(detail, sizeof(detail), "%.127s", kp_upd_detail);
    for (int i = 0; i < ncnt; i++)
      snprintf(notes[i], sizeof(notes[i]), "%.159s", kp_upd_notes[i]);
    pthread_mutex_unlock(&kp_upd_mutex);

    int ux = px, uy = py + 44, uw = pw;
    panel_card(ux, uy, uw, 182, 12);
    char hdr[128];
    if (avail) snprintf(hdr, sizeof(hdr), "Nova versão disponível: v%.31s", lat);
    else snprintf(hdr, sizeof(hdr), "Versão instalada: v%.31s (atualizada)", cur);
    label(hdr, ux + 14, uy + 8, 14, avail ? accent : textc, uw - 125);
    label(!strcmp(src, "github") || !strcmp(src, "github-release") ? "GitHub Online" : "Canal Local",
          ux + uw - 106, uy + 10, 10, avail ? accent : muted, 94);

    if (repo[0]) {
      char rline[192];
      snprintf(rline, sizeof(rline), "Repo: %.127s", repo);
      label(rline, ux + 14, uy + 28, 10, muted, uw - 28);
    } else {
      label("Repo: configurado na build do GitHub (update-repo.txt)",
            ux + 14, uy + 28, 10, muted, uw - 28);
    }

    int bx = ux + 14, by = uy + 48, bw = uw - 28, bh = 14;
    if (prog < 0) prog = 0;
    if (prog > 100) prog = 100;
    const char *bar_stage = stage[0]
                                ? stage
                                : (applying ? "Atualizando KPlayer..."
                                   : checking ? "Verificando atualizações..."
                                   : avail ? "Atualização pronta para baixar"
                                           : "Mesma versão instalada");
    char pct_txt[16];
    snprintf(pct_txt, sizeof(pct_txt), "%d%%", prog);
    label(bar_stage, bx, by, 11, (checking || applying || avail || armed) ? accent : textc, bw - 50);
    label(pct_txt, bx + bw - 44, by, 11, (checking || applying || prog == 100) ? accent : muted, 44);

    int ty = by + 17;
    rounded(bx, ty, bw, bh, 7, track_color());
    int fill_w = (bw * prog) / 100;
    if ((checking || applying) && fill_w < 22) fill_w = 22;
    if (fill_w > bw) fill_w = bw;
    if (fill_w > 0) {
      rounded(bx, ty, fill_w, bh, 7, accent);
      if (checking || applying) {
        uint32_t tk = SDL_GetTicks();
        int sw = 44;
        int sx = bx + (int)((tk / 8u) % (uint32_t)(fill_w + sw)) - sw;
        int clip_x = sx < bx ? bx : sx;
        int clip_r = (sx + sw) > (bx + fill_w) ? (bx + fill_w) : (sx + sw);
        if (clip_r > clip_x + 4)
          rounded(clip_x, ty + 2, clip_r - clip_x, bh - 4, 5, alpha(textc, 95));
      }
    }
    const char *bar_detail = detail[0] ? detail : (msg[0] ? msg : "Preserva favoritos, histórico, listas e ajustes.");
    label(bar_detail, bx, ty + 19, 10, (checking || applying) ? textc : muted, bw);

    if (!avail && !checking && !applying) {
      SDL_Color warn_c = {245, 190, 66, 255};
      rounded_gradient(bx, uy + 106, bw, 44, 8, alpha(warn_c, armed ? 68 : 34), alpha(warn_c, armed ? 36 : 16));
      rounded_outline(bx, uy + 106, bw, 44, 8, alpha(warn_c, armed ? 220 : 135));
      if (armed) {
        char w1[160];
        snprintf(w1, sizeof(w1), "AVISO: Mesma versão (v%.31s)! Pressione %s para confirmar.", cur, ab_hint("B"));
        label(w1, bx + 10, uy + 112, 10, warn_c, bw - 20);
        label("Favoritos, histórico, listas e ajustes serão preservados.",
              bx + 10, uy + 129, 10, textc, bw - 20);
      } else {
        char w1[160];
        snprintf(w1, sizeof(w1), "Você já está na v%.31s (monitorando v%.31s+).", cur, nxt);
        label(w1, bx + 10, uy + 112, 10, warn_c, bw - 20);
        label("Atualizar novamente reinstala esta versão mantendo dados.",
              bx + 10, uy + 129, 10, muted, bw - 20);
      }
    } else {
      for (int i = 0; i < ncnt && i < 2; i++) {
        char nb[176];
        snprintf(nb, sizeof(nb), "• %.159s", notes[i]);
        label(nb, bx, uy + 108 + i * 17, 10, muted, bw);
      }
    }
    label("Preservados: favoritos, histórico, listas, clima, bg-state e ajustes.",
          bx, uy + 158, 9, dim, bw);

    list_top = uy + 194;
    row_h = 38;
    row_step = 44;
    visible_rows = 3+(ui.height-H)/row_step;
  }

  const int *ids = NULL;
  int cnt = opt_current_list(&ids);
  if (opt_cursor >= cnt && cnt > 0) opt_cursor = cnt - 1;
  if (opt_cursor < opt_scroll) opt_scroll = opt_cursor;
  if (opt_cursor >= opt_scroll + visible_rows) opt_scroll = opt_cursor - visible_rows + 1;
  if (opt_scroll < 0) opt_scroll = 0;

  int list_x = px;
  int list_w = pw - (cnt > visible_rows ? 12 : 0);
  for (int row = 0; row < visible_rows && opt_scroll + row < cnt; row++) {
    int idx = opt_scroll + row;
    int id = ids[idx];
    int y = list_top + row * row_step;
    bool focus = (idx == opt_cursor);
    bool is_exit = (id == 8);
    if (is_exit && focus) {
      rounded(list_x, y, list_w, row_h, 10, (SDL_Color){190, 56, 72, 68});
      rounded_outline(list_x, y, list_w, row_h, 10, (SDL_Color){244, 102, 118, 220});
    } else {
      card(list_x, y, list_w, row_h, 10, focus, panel);
      if (focus) top_sheen(list_x + 2, y + 1, list_w - 4, 14, alpha(accent, 22));
    }

    int text_x = list_x + 14;
    if (id == 19) {
      rounded(list_x + 12, y + 8, 22, 22, 6, focus ? accent : alpha(accent, 42));
      centered(swap_ab ? "A" : "B", list_x + 12, y + 11, 22, 12, focus ? bg : accent);
      text_x = list_x + 42;
    }

    SDL_Color lbl_c = is_exit ? (focus ? (SDL_Color){255, 165, 175, 255} : (SDL_Color){236, 132, 144, 255})
                              : (focus ? accent : textc);
    label(opt_label_for(id), text_x, y + 10, 14, lbl_c, list_w - 220);

    char val[160];
    opt_value_for(id, val, sizeof(val));
    if (val[0]) {
      label(val, list_x + list_w - 200, y + 11, 12, focus ? accent : muted, 180);
    }
    if (id != -99 && !is_exit) {
      label("›", list_x + list_w - 18, y + 9, 14, focus ? accent : dim, 14);
    }
  }

  /* Sleek vertical scrollbar */
  if (cnt > visible_rows) {
    int sb_h = visible_rows * row_step - (row_step - row_h);
    draw_scrollbar(px + pw - 6, list_top, sb_h, opt_scroll, visible_rows, cnt);
  }

  /* Clean OLED bottom command bar */
  (void)ph;
  rounded(20, ui.height-50, ui.width - 40, 1, 0, hairline());
  int hy = ui.height-38;
  int hx = 88+(ui.width-W)/2;
  media_ui_button_pill("DIR", hx, hy, 30);
  label(tr("Navegar"), hx + 35, hy + 4, 10, muted, 58);
  hx += 118;
  media_ui_button_circle("B", hx + 9, hy + 9);
  label(tr("Alterar"), hx + 24, hy + 4, 10, muted, 52);
  hx += 102;
  media_ui_button_circle("A", hx + 9, hy + 9);
  label(tr("Voltar"), hx + 24, hy + 4, 10, muted, 52);
  hx += 98;
  media_ui_button_pill("SELECT", hx, hy, 44);
  label(tr("Fechar"), hx + 49, hy + 4, 10, muted, 54);
}

static void cycle_track(bool subtitle, int dir) {
  if (!player) return;
  libvlc_track_description_t *list =
      subtitle ? libvlc_video_get_spu_description(player)
               : libvlc_audio_get_track_description(player);
  int ids[128], count = 0, index = 0,
                current = subtitle ? libvlc_video_get_spu(player)
                                   : libvlc_audio_get_track(player);
  for (libvlc_track_description_t *t = list; t && count < 128; t = t->p_next) {
    if (t->i_id == current)
      index = count;
    ids[count++] = t->i_id;
  }
  if (count) {
    int id = ids[(index + dir + count) % count];
    if (subtitle)
      libvlc_video_set_spu(player, id);
    else
      libvlc_audio_set_track(player, id);
  }
  libvlc_track_description_list_release(list);
}
static void change_option(int dir) {
  switch (option) {
  case OPT_SWAP_AB:
    swap_ab = !swap_ab;
    save_settings();
    notify(tr(swap_ab ? "A confirma • B volta" : "B confirma • A volta"));
    break;
  case OPT_MINIMIZE:
    kp_minimize_on_exit = true;
    running = false;
    break;
  case OPT_CROSSFADE: {
    static const int cf_steps[] = {0, 2, 3, 4, 6};
    int cur = 0;
    for (int i = 0; i < 5; i++) if (cf_steps[i] == audio_crossfade_sec) cur = i;
    cur = (cur + (dir < 0 ? 4 : 1)) % 5;
    audio_crossfade_sec = cf_steps[cur];
    save_settings();
    if (audio_crossfade_sec > 0) {
      char msg[64];
      snprintf(msg, sizeof(msg), "Crossfade: %ds", audio_crossfade_sec);
      notify(msg);
    } else {
      notify(tr("Crossfade desativado"));
    }
    break;
  }
  case OPT_GAPLESS:
    audio_gapless = !audio_gapless;
    save_settings();
    notify(tr(audio_gapless ? "Gapless ativado" : "Gapless desativado"));
    break;
  case OPT_LOUDNESS:
    audio_loudness_norm = !audio_loudness_norm;
    save_settings();
    notify(tr(audio_loudness_norm ? "Volume normalizado ativado" : "Volume normalizado desativado"));
    break;
  case OPT_AB_LOOP:
    if (!active || !playing_audio) {
      notify(tr("Abra uma música para usar o Loop A-B"));
    } else if (audio_ab_a < 0) {
      audio_ab_a = now_ms();
      audio_ab_b = -1;
      notify(tr("Loop A-B: ponto A marcado"));
    } else if (audio_ab_b < 0) {
      long long cur = now_ms();
      if (cur > audio_ab_a + 500) {
        audio_ab_b = cur;
        notify(tr("Loop A-B ativo"));
      } else {
        notify(tr("Ponto B precisa estar depois de A"));
      }
    } else {
      audio_ab_a = -1;
      audio_ab_b = -1;
      notify(tr("Loop A-B limpo"));
    }
    break;
  case OPT_SLEEP_FADE:
    sleep_fade_out = !sleep_fade_out;
    save_settings();
    notify(tr(sleep_fade_out ? "Fade-out de 30s ativado" : "Fade-out desativado"));
    break;
  case OPT_SLEEP_EOT:
    sleep_end_of_track = !sleep_end_of_track;
    save_settings();
    notify(tr(sleep_end_of_track ? "Sono: parar no fim da faixa" : "Sono: parar no tempo exato"));
    break;
  case OPT_STATS: {
    char msg[96];
    unsigned long hrs = (unsigned long)(audio_stats_sec / 3600ULL);
    unsigned long mins = (unsigned long)((audio_stats_sec % 3600ULL) / 60ULL);
    snprintf(msg, sizeof(msg), "Retrospectiva: %luh %lum ouvidos • %lu faixas", hrs, mins, audio_stats_plays);
    notify(msg);
    break;
  }
  case OPT_GAME_DUCK:
    game_duck_enabled = !game_duck_enabled;
    if (player && p_libvlc_audio_set_volume) {
      libvlc_audio_set_volume(player, game_duck_enabled ? game_mix_pct : crossfade_volume);
    }
    save_settings();
    notify(tr(game_duck_enabled ? "Mixer Jogo+Música reduzido" : "Mixer Jogo+Música 100%"));
    break;
  case OPT_GAME_MIX:
    game_mix_pct += (dir < 0 ? -10 : 10);
    if (game_mix_pct > 100) game_mix_pct = 10;
    if (game_mix_pct < 10) game_mix_pct = 100;
    if (game_duck_enabled && player && p_libvlc_audio_set_volume) {
      libvlc_audio_set_volume(player, game_mix_pct);
    }
    save_settings();
    {
      char msg[64];
      snprintf(msg, sizeof(msg), "Mix música no jogo: %d%%", game_mix_pct);
      notify(msg);
    }
    break;
  case OPT_GAME_GENRE: {
    static const int g_mix[] = {45, 60, 50, 55};
    static const char *const g_names[] = {"RPG / Lo-Fi", "Corrida / Synth", "Ação / Rock", "Luta / Hip-Hop"};
    game_genre_idx = (game_genre_idx + (dir < 0 ? 3 : 1)) % 4;
    game_mix_pct = g_mix[game_genre_idx];
    save_settings();
    char msg[72];
    snprintf(msg, sizeof(msg), "Perfil %s (mix %d%%)", g_names[game_genre_idx], game_mix_pct);
    notify(msg);
    break;
  }
  case OPT_HOLD_LOCK:
    hold_locked = !hold_locked;
    notify(tr(hold_locked ? "Modo Bolso: botões travados" : "Modo Bolso: destravado"));
    break;
  case OPT_HOLD_COMBO:
    hold_combo_mode = hold_combo_mode ? 0 : 1;
    save_settings();
    notify(hold_combo_mode ? "Combo HOLD: FN+SELECT" : "Combo HOLD: L2+R2");
    break;
  case OPT_BATTERY_PROFILE: {
    static const int b_caps[] = {100, 85, 45};
    static const char *const b_names[] = {"Desempenho", "Equilibrado", "Economia"};
    battery_profile = (battery_profile + (dir < 0 ? 2 : 1)) % 3;
    if (kp_hw_brightness_pct > b_caps[battery_profile]) {
      kp_hw_set_brightness_pct(b_caps[battery_profile]);
    }
    save_settings();
    char msg[72];
    snprintf(msg, sizeof(msg), "Bateria: %s (brilho ≤%d%%)", b_names[battery_profile], b_caps[battery_profile]);
    notify(msg);
    break;
  }
  case OPT_AUTO_ECO:
    auto_eco_below20 = !auto_eco_below20;
    save_settings();
    notify(tr(auto_eco_below20 ? "Economia automática <20% ativada" : "Economia automática desativada"));
    break;
  case OPT_LYRIC_OFFSET:
    lyric_offset_ms += (dir < 0 ? -500 : 500);
    if (lyric_offset_ms > 5000) lyric_offset_ms = -5000;
    if (lyric_offset_ms < -5000) lyric_offset_ms = 5000;
    save_settings();
    {
      char msg[64];
      snprintf(msg, sizeof(msg), "Offset da letra: %+.1fs", lyric_offset_ms / 1000.0);
      notify(msg);
    }
    break;
  case OPT_HOME_STYLE:
    desktop_home = !desktop_home;
    home_top_focus = 0;
    save_settings();
    break;
  case OPT_DYNAMIC_COVER:
    dynamic_cover_theme = !dynamic_cover_theme;
    kp_sync_cover_accent();
    save_settings();
    notify(tr(dynamic_cover_theme ? "Cor dinâmica da capa ativada" : "Cor fixa verde restaurada"));
    break;
  case OPT_AUTO_COVER:
    auto_fetch_cover = !auto_fetch_cover;
    save_settings();
    notify(tr(auto_fetch_cover ? "Download automático de capa ativado" : "Download automático de capa desativado"));
    break;
  case OPT_AUTO_LRC:
    auto_fetch_lrc = !auto_fetch_lrc;
    save_settings();
    notify(tr(auto_fetch_lrc ? "Busca automática de .lrc ativada" : "Busca automática de .lrc desativada"));
    break;
  case OPT_WEB_REMOTE:
    web_remote_enabled = true;
    save_settings();
    wifi_transfer_open_remote(2);
    break;
  case OPT_PEER_R36S: {
    static const char *const pm[] = {"Desativado", "Enviando", "Recebendo"};
    r36s_peer_mode = (r36s_peer_mode + (dir < 0 ? 2 : 1)) % 3;
    save_settings();
    char msg[80];
    snprintf(msg, sizeof(msg), "R36S ↔ R36S: %s (/api/peer/info)", pm[r36s_peer_mode]);
    notify(msg);
    if (r36s_peer_mode != 0) wifi_transfer_open(2);
    break;
  }
  case OPT_BACKUP_NOW: {
    save_settings();
    diag_open(2, 2);
    wd_diag_start_job(1);
    notify(tr("Gerando backup completo .zip em backups/..."));
    break;
  }
  case OPT_REMAP_X:
    remap_x = (remap_x + (dir < 0 ? 4 : 1)) % 5;
    save_settings();
    notify("Botão X remapeado");
    break;
  case OPT_REMAP_Y:
    remap_y = (remap_y + (dir < 0 ? 4 : 1)) % 5;
    save_settings();
    notify("Botão Y remapeado");
    break;
  case OPT_REMAP_L2:
    remap_l2 = (remap_l2 + (dir < 0 ? 5 : 1)) % 6;
    save_settings();
    notify("Gatilho L2 remapeado");
    break;
  case OPT_REMAP_R2:
    remap_r2 = (remap_r2 + (dir < 0 ? 5 : 1)) % 6;
    save_settings();
    notify("Gatilho R2 remapeado");
    break;
  case OPT_MINI_COMBO:
    mini_combo_mode = (mini_combo_mode + (dir < 0 ? 2 : 1)) % 3;
    save_settings();
    notify(mini_combo_mode == 0 ? "Combo Mini-Player: L2+R2"
           : mini_combo_mode == 1 ? "Combo Mini-Player: FN+START"
           : "Combo Mini-Player: SELECT+START");
    break;
  case OPT_HOME_HIDE: {
    int item = blade_hub_item(dash_focus % HOME_BLADE_COUNT);
    if (item == 9) {
      notify(tr("Opções não pode ser ocultado"));
    } else if (item >= 0 && item < 32) {
      home_hidden_mask ^= (1u << item);
      save_settings();
      notify((home_hidden_mask & (1u << item)) ? tr("Bloco oculto da Home") : tr("Bloco visível na Home"));
    }
    break;
  }
  case 0: {
    float newrate = rate + dir * .25f;
    if (newrate < .5f)
      newrate = 2;
    if (newrate > 2)
      newrate = .5f;
    if (!options_from_video || playing_audio || !player ||
        libvlc_media_player_set_rate(player, newrate) == 0)
      rate = newrate;
    break;
  }
  case 1:
    fit = !fit;
    break;
  case 2:
  case 3:
    if (options_from_video)
      cycle_track(option == 3, dir);
    break;
  case 4:
    repeat_mode = (repeat_mode + dir + 3) % 3;
    loop_video = repeat_mode == 1;
    save_settings();
    break;
  case 5: {
    int old = language;
    language = (language + dir + LANGUAGE_COUNT) % LANGUAGE_COUNT;
    if (!save_preferences(onboarding_done)) {
      language = old;
      notify(tr("Não foi possível salvar. Verifique o cartão."));
    }
    status_next = 0;
    break;
  }
  case 6:
    open_terms(2);
    break;
  case 7:
    if (active && playing_audio)
      toggle_favorite();
    else
      notify(tr("Abra uma mídia"));
    break;
  case 8:
    running = 0;
    break;
  case 11:
    network_location_enabled = !network_location_enabled;
    if (network_location_enabled) network_location_start();
    save_settings();
    break;
  case 12:
    shuffle_enabled = !shuffle_enabled;
    memset(shuffle_seen, 0, sizeof(shuffle_seen));
    shuffle_seen_count = 0;
    save_settings();
    break;
  case 13:
    favorites_view = true;
    category = 1;
    scan_automatic_media();
    break;
  case 14:
    resume_last();
    break;
  case 15: {
    const int minutes[] = {0, 15, 30, 45, 60, 90, 120};
    sleep_choice = (sleep_choice + dir + 7) % 7;
    sleep_end = sleep_choice ? SDL_GetTicks() + (uint32_t)minutes[sleep_choice] * 60000u : 0;
    break;
  }
  case 16:
    if (eq_count_fn && eq_new_fn && eq_release_fn && eq_apply_fn && eq_name_fn) {
      unsigned count = eq_count_fn();
      if (count > 100) count = 100;
      int previous = eq_choice;
      eq_choice = (eq_choice + dir + (int)count + 1) % ((int)count + 1);
      if (!apply_equalizer()) { eq_choice = previous; notify(tr("Equalizador indisponível")); }
    } else notify(tr("Equalizador indisponível"));
    break;
  case 18:
    refresh_device_display();
    notify(tr("Resolução detectada automaticamente"));
    break;
  case 19:
    if (updater_managed_by_system()) notify(tr("Atualizado pelo sistema"));
    else opt_enter_section(OPT_SEC_UPDATE);
    break;
  case 20:
    tutorial_from_options = true;
    mode = 12;
    break;
  case 22:
    opt_enter_section(OPT_SEC_WEATHER);
    break;
  case OPT_ORGANIZE_HOME:
    home_edit_mode = true;
    home_edit_grabbed = false;
    home_top_focus = 0;
    mode = 3;
    notify(ab_hint("Organizar blocos: B segura, DIR move, A conclui"));
    break;
  case OPT_RESET_HOME:
    home_tile_order_reset();
    save_settings();
    notify(tr("Ordem dos blocos restaurada"));
    break;
  case 25:
    opt_enter_section(OPT_SEC_SCREENSAVER);
    break;
  case 26:
    ui_sfx_enabled = !ui_sfx_enabled;
    save_settings();
    if (ui_sfx_enabled) sfx_play(SFX_CONFIRM);
    else sfx_release_device();
    notify(ui_sfx_enabled ? "Sons das teclas ativados" : "Sons das teclas desativados");
    break;
  case 27:
    if (is_archr_system) notify(tr("Indisponível no Arch R"));
    else open_stream_notice(system_miniplayer_installed ? 28 : 27, 2);
    break;
  case 28:
    if (!adult_section_unlocked) {
      open_stream_notice(18, 2);
    } else {
      adult_section_unlocked = false;
      iptv_adult_provider = 0;
      if (iptv_source == IPTV_SOURCE_ADULT) iptv_source = 0;
      save_settings();
      notify("Seção +18 bloqueada e oculta do IPTV");
    }
    break;
  case 29:
    if (dir < 0 && adult_pin_enabled) {
      adult_pin_enabled = false;
      save_settings();
      notify("PIN da Seção +18 desativado");
    } else {
      kp_pin_open_set(2);
    }
    break;
  case 80:
    sleep_action = (sleep_action + 1) % 2;
    save_settings();
    notify(sleep_action == 1 ? "Timer de sono: Desligar console"
                             : "Timer de sono: Pausar reprodução");
    break;
  case 81: {
    int pct = kp_hw_step_brightness(dir >= 0 ? 10 : -10);
    save_settings();
    char bmsg[48];
    snprintf(bmsg, sizeof(bmsg), "Brilho da tela: %d%%", pct);
    notify(bmsg);
    break;
  }
  case 82:
    diag_open(2, 2);
    break;
  case OPT_BLUETOOTH:
    bluetooth_open();
    break;
  case 83:
    diag_open(2, 0);
    break;
  case OPT_YOUTUBE:
    youtube_open(2);
    break;
  case 84:
    wifi_transfer_open(2);
    break;
  case 85: {
    char pname[128] = "";
    if (kp_queue_save_m3u(NULL, pname, sizeof(pname))) {
      char pmsg[192];
      snprintf(pmsg, sizeof(pmsg), "Playlist salva: playlists/%.120s", pname);
      notify(pmsg);
    } else {
      notify("Fila vazia ou erro ao salvar playlist");
    }
    break;
  }
  case 86:
    playlists_picker_open(2);
    break;
  case 87:
    mode = return_mode;
    kp_hw_set_screen_off(true);
    break;
  case 88:
    video_locked = !video_locked;
    mode = return_mode;
    osd_until = SDL_GetTicks() + 2600;
    video_show_toast(video_locked ? "Controles travados" : "Controles destravados");
    break;
  case 89:
    music_metadata_lookup();
    break;
  case 30:
    weather_open(2);
    break;
  case 31:
    weather_start_ip(true);
    weather_open(2);
    break;
  case 32:
    weather_open_manual_search(2);
    break;
  case 33:
    weather_clear_location();
    notify("Localização do clima removida");
    break;
  case 40:
    updater_start_check(true);
    break;
  case 41: {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool armed = kp_upd_reinstall_armed;
    bool busy = kp_upd_applying || kp_upd_checking;
    char cur[32];
    snprintf(cur, sizeof(cur), "%.31s", kp_upd_current);
    if (!avail && !busy && !armed) {
      kp_upd_reinstall_armed = true;
    }
    pthread_mutex_unlock(&kp_upd_mutex);
    if (busy) break;
    if (avail) {
      updater_start_apply(false);
    } else if (!armed) {
      char warn_msg[160];
      snprintf(warn_msg, sizeof(warn_msg),
               "Aviso: já está na v%.31s! Pressione %s de novo para reinstalar.", cur, ab_hint("B"));
      notify(warn_msg);
    } else {
      updater_start_apply(true);
    }
    break;
  }
  case 50:
    mode = 8;
    iptv_open_search_kb();
    break;
  case 51:
    iptv_clear_search();
    mode = 8;
    break;
  case 52:
    iptv_search_query[0] = 0;
    iptv_switch_source(dir >= 0 ? 1 : -1);
    break;
  case 53:
    iptv_refresh_current();
    mode = 8;
    break;
  case 54:
    mode = 8;
    iptv_open_add_url_kb();
    break;
  case 60:
    radio_toggle_current_favorite();
    break;
  case 61:
    radio_cycle_filter(dir >= 0 ? 1 : -1);
    break;
  case 62:
    radio_refresh();
    notify("Estações de rádio atualizadas");
    mode = 7;
    break;
  case 70:
    ss_timeout_idx = (ss_timeout_idx + dir + SS_TIMEOUT_COUNT) % SS_TIMEOUT_COUNT;
    ss_touch_activity();
    save_settings();
    break;
  case 71:
    ss_viz_style = (ss_viz_style + dir + SS_VIZ_COUNT) % SS_VIZ_COUNT;
    save_settings();
    break;
  case 72:
    ss_show_clock = !ss_show_clock;
    save_settings();
    break;
  case 73:
    ss_show_lyrics = !ss_show_lyrics;
    save_settings();
    break;
  case 74:
    ss_open(return_mode);
    break;
  case OPT_GO_CAT_CONTROLS:
    opt_enter_section(OPT_SEC_CAT_CONTROLS);
    break;
  case OPT_GO_CAT_AUDIO:
    opt_enter_section(OPT_SEC_CAT_AUDIO);
    break;
  case OPT_GO_CAT_DISPLAY:
    opt_enter_section(OPT_SEC_CAT_DISPLAY);
    break;
  case OPT_GO_CAT_HOME:
    opt_enter_section(OPT_SEC_CAT_HOME);
    break;
  case OPT_GO_CAT_NETWORK:
    opt_enter_section(OPT_SEC_CAT_NETWORK);
    break;
  case OPT_GO_CAT_SYSTEM:
    opt_enter_section(OPT_SEC_CAT_SYSTEM);
    break;
  case -98:
    opt_enter_section(OPT_SEC_ROOT);
    break;
  case -99:
    opt_go_back();
    break;
  }
  menu_dirty = true;
}

#endif /* KP_UI_OPTIONS_H */
