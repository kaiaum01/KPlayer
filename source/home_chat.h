/* Private chat. Only the Python helper reads the device credential. */
static bool chat_open, chat_pairing, chat_symbols, chat_trial;
static int chat_row, chat_col, chat_fd = -1, chat_turns, chat_page;
static pid_t chat_pid;
static char chat_draft[241], chat_prompt[4][241], chat_reply[4][10000];
static const char *chat_status;

static void chat_cancel(void) {
  yt_kill(&chat_pid);
  if (chat_fd >= 0) close(chat_fd);
  chat_fd = -1;
}

static void chat_clear(void) {
  chat_cancel();
  chat_turns = chat_page = 0;
  memset(chat_draft, 0, sizeof(chat_draft));
  memset(chat_prompt, 0, sizeof(chat_prompt));
  memset(chat_reply, 0, sizeof(chat_reply));
  chat_status = NULL;
}

static void chat_request(const char *action) {
  if (chat_pid || preview_mode) return;
  int pair[2];
  chat_status = "Não foi possível iniciar o chat";
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair)) return;
  posix_spawn_file_actions_t files;
  posix_spawnattr_t attr;
  bool have_files = !posix_spawn_file_actions_init(&files);
  bool have_attr = !posix_spawnattr_init(&attr);
  char *args[] = {"python3", "ai_chat.py", NULL};
  int failed = !have_files || !have_attr ||
      posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) ||
      posix_spawnattr_setpgroup(&attr, 0) ||
      posix_spawn_file_actions_addclose(&files, pair[0]) ||
      posix_spawn_file_actions_adddup2(&files, pair[1], STDIN_FILENO) ||
      posix_spawn_file_actions_adddup2(&files, pair[1], STDOUT_FILENO) ||
      posix_spawn_file_actions_addclose(&files, pair[1]) ||
      posix_spawnp(&chat_pid, "python3", &files, &attr, args, environ);
  if (have_files) posix_spawn_file_actions_destroy(&files);
  if (have_attr) posix_spawnattr_destroy(&attr);
  close(pair[1]);
  if (failed) { close(pair[0]); chat_pid = 0; return; }
  chat_fd = pair[0];
  fcntl(chat_fd, F_SETFD, FD_CLOEXEC);
  char payload[45000];
  int n = snprintf(payload, sizeof(payload), "%s\n", action);
  if (!strcmp(action, "chat")) {
    for (int i=0; i<chat_turns; i++) {
      int start = n;
      n += snprintf(payload+n, sizeof(payload)-n, "%s\n%s\n", chat_prompt[i], chat_reply[i]);
      for (int j=start+(int)strlen(chat_prompt[i])+1; j<n-1; j++)
        if (payload[j]=='\n') payload[j]=' ';
    }
  }
  if (strcmp(action,"status")) n += snprintf(payload+n, sizeof(payload)-n, "%s\n", chat_draft);
  if (send(chat_fd, payload, n, MSG_NOSIGNAL | MSG_DONTWAIT) != n) { chat_cancel(); return; }
  shutdown(chat_fd, SHUT_WR);
  chat_status = !strcmp(action,"chat") ? "Pesquisando na internet..." : "Verificando acesso...";
}

static void chat_enter(void) {
  chat_open = true;
  chat_trial = true;
  chat_pairing = false;
  chat_row = chat_col = 0;
  chat_symbols = false;
  chat_request("status");
}

static void chat_poll(void) {
  bool ok = false;
  if (!online_finished(&chat_pid, &ok)) return;
  char buf[10006];
  ssize_t n = recv(chat_fd, buf, sizeof(buf)-1, MSG_DONTWAIT);
  close(chat_fd);
  chat_fd = -1;
  buf[n > 0 ? n : 0] = 0;
  if (ok && !strcmp(buf,"PAIR")) {
    chat_status = chat_pairing ? "Código inválido. Confira e tente novamente." : NULL;
    chat_pairing = true;
    memset(chat_draft,0,sizeof(chat_draft));
  } else if (ok && (!strcmp(buf,"OK") || !strcmp(buf,"TRIAL"))) {
    chat_trial = !strcmp(buf,"TRIAL");
    if (chat_pairing) memset(chat_draft,0,sizeof(chat_draft));
    chat_pairing = false;
    chat_status = NULL;
  } else if (ok && !strncmp(buf,"TEXT\n",5) && n > 5 && n-5 < (ssize_t)sizeof(chat_reply[0])) {
    if (chat_turns == 4) {
      memmove(chat_reply,chat_reply+1,3*sizeof(chat_reply[0]));
      memmove(chat_prompt,chat_prompt+1,3*sizeof(chat_prompt[0]));
      chat_turns--;
    }
    memcpy(chat_prompt[chat_turns],chat_draft,sizeof(chat_draft));
    memcpy(chat_reply[chat_turns++],buf+5,(size_t)n-4);
    chat_page = 0;
    chat_draft[0] = 0;
    chat_status = NULL;
  } else if (!strcmp(buf,"DAILY")) chat_status = "Limite diário do teste atingido. Tente amanhã.";
  else chat_status = !strcmp(buf,"LIMIT") ? "Aguarde um minuto e tente novamente." : "IA indisponível. Confira o Wi-Fi e tente novamente.";
}

static int chat_pages(void) {
  int lines = 1;
  if (chat_turns) for (char *p=chat_reply[chat_turns-1]; *p; p++) lines += *p=='\n';
  return (lines+6)/7;
}

static void chat_key(SDL_Keycode k, bool repeat) {
  if (repeat && k != SDLK_UP && k != SDLK_DOWN && k != SDLK_LEFT && k != SDLK_RIGHT) return;
  size_t len = strlen(chat_draft);
  if (k == SDLK_ESCAPE || k == SDLK_F1 || (k == SDLK_BACKSPACE && !len && !chat_pid)) {
    chat_clear(); chat_open = false; return;
  }
  if (chat_pid) {
    if (k == SDLK_BACKSPACE) { chat_cancel(); chat_status = "Cancelado"; }
    return;
  }
  if (k == SDLK_BACKSPACE) chat_draft[len-1] = 0;
  else if (k == SDLK_TAB) {
    if (chat_trial && !chat_turns && !len) chat_pairing = !chat_pairing;
    chat_clear();
  }
  else if (k == SDLK_UP || k == SDLK_DOWN) chat_row=(chat_row+(k==SDLK_UP?3:1))%4;
  else if (k == SDLK_LEFT || k == SDLK_RIGHT) chat_col=(chat_col+(k==SDLK_LEFT?9:1))%10;
  else if (k == SDLK_q && chat_page>0) chat_page--;
  else if (k == SDLK_e && chat_page+1<chat_pages()) chat_page++;
  else if (k == SDLK_SPACE) chat_symbols = !chat_symbols;
  else if (k == SDLK_RETURN && len < (chat_pairing ? 20u : sizeof(chat_draft)-1)) {
    char ch = podcast_keys[chat_row+(chat_symbols?4:0)][chat_col];
    if (chat_pairing && !isxdigit((unsigned char)ch)) return;
    chat_draft[len] = chat_pairing ? (char)tolower((unsigned char)ch) : ch;
    chat_draft[len+1] = 0;
  } else if (k == SDLK_m && len) {
    if (chat_pairing && len != 20) chat_status="Digite os 20 caracteres do código.";
    else chat_request(chat_pairing ? "pair" : "chat");
  }
}

static void draw_chat(void) {
  rect(0,0,640,480,bg);
  label("K IA",16,12,21,accent,75);
  label(chat_trial ? "Pesquisa online · Teste" : "Nemotron · Pesquisa online",90,17,14,muted,300);
  media_ui_button_pill("SELECT",510,13,44);
  label("Fechar",559,17,13,textc,70);
  rounded(14,46,612,177,12,panel);
  if (chat_pairing) {
    label("Parear este R36S",30,65,20,textc,550);
    wrapped("No computador, abra Codigo-K-IA e digite abaixo o código privado de 20 caracteres. Confirme com Y.",30,102,16,575,23,4,muted);
  } else if (chat_turns) {
    label(chat_prompt[chat_turns-1],28,56,15,accent,475);
    char page[32];
    media_ui_button_pill("L1",492,53,24);
    media_ui_button_pill("R1",519,53,24);
    snprintf(page,sizeof(page),"%d/%d",chat_page+1,chat_pages());
    label(page,548,56,13,muted,68);
    char copy[10000], *save=NULL;
    memcpy(copy,chat_reply[chat_turns-1],sizeof(copy));
    int i=0;
    for (char *line=strtok_r(copy,"\n",&save); line; line=strtok_r(NULL,"\n",&save), i++)
      if (i/7==chat_page) label(line,28,81+(i%7)*19,15,textc,580);
  } else {
    label("O que você quer descobrir?",30,69,22,textc,565);
    wrapped(chat_trial ? "Pergunte sobre qualquer assunto. A Cloudflare recebe até duas trocas anteriores. Bing, Google Notícias ou Wikipédia recebem a busca. Evite dados pessoais." : "A NVIDIA recebe a pergunta e até quatro trocas anteriores. Bing, Google Notícias ou Wikipédia recebem a busca. Evite dados pessoais.",30,111,15,565,21,4,muted);
  }
  rounded(14,232,612,45,9,elevated);
  size_t len=strlen(chat_draft);
  char mask[21]="";
  if (chat_pairing) memset(mask,'*',len<20?len:20);
  label(len ? (chat_pairing ? mask : chat_draft+(len>50?len-50:0)) :
        (chat_pairing ? "Código de acesso" : "Escreva sua pergunta..."),26,245,15,len?textc:muted,468);
  media_ui_button_circle("Y",529,254);
  label(chat_pairing ? "Parear" : "Enviar",544,245,15,accent,76);
  if (chat_status) {
    centered(chat_status,10,283,620,13,muted);
  } else if (chat_trial && !chat_turns && !len && chat_pairing) {
    media_ui_button_pill("START",232,281,44);
    label("Voltar ao teste",282,283,13,muted,150);
  } else {
    media_ui_button_circle("X",178,290);
    label("Símbolos",192,283,13,muted,90);
    media_ui_button_pill("START",302,281,44);
    label(chat_trial && !chat_turns && !len ? "Parear Nemotron" : "Limpar",352,283,13,muted,150);
  }
  for (int row=0;row<4;row++) for (int col=0;col<10;col++) {
    int x=16+61*col, y=306+36*row;
    bool focus=row==chat_row && col==chat_col;
    char ch[2]={podcast_keys[row+(chat_symbols?4:0)][col],0};
    rounded(x,y,57,32,6,focus?accent:panel);
    centered(ch[0]==' '?"_":ch,x,y+7,57,16,focus?accent_fg:textc);
  }
  centered(ab_hint("B Digitar     A Apagar ou cancelar     Y Enviar"),10,453,620,14,muted);
}
