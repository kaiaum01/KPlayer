# K Player 3.2.5 — Player em segundo plano estilo DavMP3 e Console IA restaurado

- Novo **modo Minimizar (manter música)** em **Opções**, mantendo a reprodução em segundo plano no EmulationStation (`systemd-run --unit=kplayer-bg` / `setsid`) com controle automático do `audio.bgmusic` do ES.
- **Controle via socket IPC** (`/dev/shm/kplayer-bg.sock`, `chmod 0600`) e CLI `./kplayer --bg-ctl <COMANDO>` (`STATUS`, `PLAY`, `PAUSE`, `TOGGLE`, `NEXT`, `PREV`, `SEEKREL`, `VOL`, `MUTE`, `SLEEP`, `QUIT`).
- **Recursos de hardware inspirados no DavMP3**: troca automática `Playback Path` (`SPK_HP`/`HP`) ao plugar fone (`SW_HEADPHONE_INSERT`), botões **AVRCP** de fone Bluetooth e monitoramento de saída Bluetooth via `pactl subscribe`.
- **Áudio mais suave e retomada real**: rampa de ~30 ms no pause/resume, fade-out de 5 s no timer de sono e salvamento atômico em `bg-state.ini` preservando faixa e posição exata.
- **Console IA restaurado**: rotas `/api/ai/status` e `/api/ai/chat` religadas em `server.ts`.

## K Player 3.2.4 — K IA com pesquisa na internet

- Abra **K IA** no menu Console Blade do R36S. Com Wi-Fi, pergunte sobre qualquer assunto no teste público sem código. Use **B** para digitar, **Y** para enviar e **L1/R1** para ler a resposta e as fontes.
- A pesquisa usa Bing, Google Notícias ou Wikipédia. O teste público usa Llama 3.1 na Cloudflare, com limite compartilhado de 200 consultas diárias. O modo privado pareado usa o NVIDIA Nemotron.
- Confira informações importantes nas fontes. Evite digitar dados pessoais. **SELECT** fecha a conversa e limpa o histórico local do console.

## Novidades da 3.2.3 — Busca única, opções próprias no SELECT e refinamento do YouTube

- O YouTube agora tem **apenas uma barra de busca** no R36S e na prévia Web, sem aba ou botão duplicado.
- Apertar **SELECT** no YouTube abre o menu próprio **Opções do YouTube** (conta Google, preferências, SponsorBlock, filtros, buscas recentes, canais bloqueados, QR Wi-Fi e atalho para as opções gerais do K Player).
- Visual refinado no R36S e na Web: cabeçalho mais enxuto, cards horizontais na segunda linha sem corte vertical e contraste aprimorado.
