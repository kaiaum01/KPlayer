## K Player v3.2.9 — Diagnóstico e interface

- O diagnóstico consulta o miniplayer e diferencia serviço ativo, pausa, carregamento, reprodução e falhas de áudio.
- Ações de teste e backup ganharam fontes maiores e uma marca lateral de seleção.
- O atualizador registra a instalação, a recuperação ou a orientação para repetir uma tentativa com falha.
- Use Atualizar status no diagnóstico para consultar novamente o console.

## K Player v3.2.8 — Recuperação, desempenho e estabilidade

- A animação de abertura ficou mais curta.
- A biblioteca usa um índice de caminhos e evita cópias completas durante a varredura.
- O atualizador preserva arquivos idênticos e verifica o espaço para restauração.
- Antes de restaurar, o K Player confere se a cópia de segurança está completa. Se a instalação for interrompida, abra o aplicativo novamente.
- O miniplayer reduz o processamento em pausa e tenta reconectar a mesma rádio com intervalos progressivos.
- Os logs registram tempo de abertura, pico de memória e uso de CPU do miniplayer.

## K Player v3.2.7 — Áudio em segundo plano e recuperação de atualizações

- Minimizar agora permite salvar a fila sem abrir um jogo.
- O launcher reutiliza o serviço instalado e aguarda a confirmação de reprodução ou de pausa.
- A transferência preserva posição, volume, reprodução aleatória e repetição.
- A barra superior indica a saída detectada. O diagnóstico mostra também a presença do canal de controle.
- O miniplayer tenta recuperar a reprodução ao desconectar o Bluetooth e reduz as consultas ao fone P2.
- O atualizador grava uma cópia de recuperação. Se uma instalação iniciada pela 3.2.7 for interrompida, abra o K Player novamente para restaurar os arquivos.

## K Player v3.2.6 — Popup de Opções categorizado e estabilidade no 2º plano

- Novo menu de Opções em popup compacto sobre o player (R36S e prévia Web), mantendo a mídia visível e escurecida ao fundo.
- Categorias rápidas com L1/R1 (ou clique): Todas, Comandos (trocar A/B, comandos, sons, layout, protetor, idioma), Áudio (minimizar, mini-player do sistema, sono, brilho) e Sistema (Wi-Fi, clima, tela, diagnóstico, backup, termos, atualizações e sair).
- Estabilidade reforçada no áudio em segundo plano: thread Bluetooth sem race condition e encerramento limpo sem pactl, fallback de botões de mídia para fones Bluetooth sem "AVRCP" no nome e reconexão automática do fone P2 após ENODEV.
- Launcher KPlayer.sh com --uid/--gid no systemd-run e fallback no --bg-ctl QUIT para evitar erro de permissão no socket IPC, além de menos restarts desnecessários do EmulationStation ao minimizar.
- Atualizador agora preserva bg-state.ini e bg_audio.cfg entre versões e corta notas longas apenas em fim de palavra.

## K Player v3.2.5 — Player em segundo plano estilo DavMP3 e Console IA restaurado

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
