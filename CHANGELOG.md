# Changelog

## KPlayer v3.6.2 — Reprodução rápida de vídeos do YouTube no R36S

- **Resolução direta via InnerTube:** vídeos e músicas do YouTube agora tentam primeiro uma chamada HTTP direta à API `youtubei/v1/player` (clientes `ANDROID`/`IOS`), evitando abrir `yt-dlp` e `QuickJS` na maioria dos casos e reduzindo drasticamente o tempo até o play.
- **Fallback `yt-dlp` mais rápido:** quando necessário cair para o `yt-dlp`, o KPlayer agora tenta `android,tv` **sem** iniciar o QuickJS primeiro, e só aciona o cliente web completo + `qjs` se falhar (com `--socket-timeout 10` e `--retries 1`).
- **Arranque enxuto no `kp-ffmpeg`:** `-probesize` reduzido de `2 MB / 1 MB` para `256 KB / 128 KB` (vídeo/música) e `-analyzeduration` reduzido de `5 s / 3 s` para `1,5 s / 1 s`, acelerando a abertura do primeiro frame no R36S.
- **Buffer de áudio reforçado:** a leitura de PCM passou para blocos de `16 KB` com fila SDL de até `~1,5 s` (`264600` bytes) para resistir melhor a oscilações de Wi-Fi, mantendo sincronia A/V exata via `yd_clock()`.

## KPlayer v3.6.1 — Correção de Opções, Temas, botões de legenda e barra superior

- **Opções no R36S corrigido:** abrir **Opções** a partir da tela inicial agora entra direto na grade principal de categorias em vez da antiga lista plana de Menu Principal.
- **Configurações de Temas e menos ambiguidade:** a categoria **Menu Principal** foi renomeada para **Configurações de Temas** (reunindo cor dinâmica da capa, estilo do início e organização de blocos), e os títulos ambíguos **Opções e Configurações** / **Configurações gerais** foram simplificados para **Opções** e **Todas as Opções**.
- **Botões de legenda vetoriais e maiores:** a tela de comandos em **Controles e Botões › Rever comandos** e os rodapés agora usam ícones vetoriais SDF na proporção correta (sem esmagar `SELECT`, `START`, `L1`, `R1`, `L2`, `R2`, `FN` ou `DIR`).
- **Barra superior ampliada e mais nítida:** logotipo (`28×28`), título `K PLAYER`, ícones de áudio/Wi-Fi/bateria/relógio e fonte do cabeçalho foram ampliados para melhor leitura no R36S e na prévia Web.

## KPlayer v3.6.0 — Remaster vetorial HiDPI completo (R36S & consoles HD)

- **Pipeline 1:1 em pixel físico:** ícones vetoriais SDF, fontes adaptativas e logotipo dinâmico agora são gerados no tamanho físico exato da tela em **640×480 (R36S)**, **1280×720** e **1920×1080**, eliminando serrilhado e borramento.
- **Unificação total de ícones:** todos os ícones de **Início**, **Opções**, **Cabeçalho**, **IPTV**, **YouTube Music**, **Bluetooth** e **Notícias** usam o mesmo conjunto vetorial SDF no nativo.
- **Cards, bordas e brilho OLED em HD:** painéis, botões, halos de foco (`glow_rect`) e linhas divisórias (1 pixel físico real) agora alinham perfeitamente à grade de pixels em consoles 720p/1080p+, sem frestas internas escuras.
- **Prévia Web HiDPI:** ícones `KpSprite` usam SVGs vetoriais inline limpos (sem URLs de planilhas PNG) e seguem a cor dinâmica do tema/capa na Biblioteca.
- **Versão sincronizada:** atualizada para **v3.6.0** no app nativo, prévia Web, inicializador `KPlayer.sh`, metadados HTML e agentes do YouTube/Explorar.

## KPlayer v3.5.13 — Polimento vetorial HiDPI e linhas de 1px real

- Linhas divisórias e brilhos de borda passaram a usar exatamente 1 pixel físico em telas 720p/1080p+, preservando o caminho rápido nativo no R36S (`640×480`).
- Ícones de **Notícias** (Descobrir) e **Bluetooth** foram convertidos para o sistema vetorial unificado (SDF) com renderização nítida em qualquer escala.
- Círculos do controle de mídia passaram a usar o mesmo renderizador de alta definição das demais primitivas da interface.

## KPlayer v3.5.12 — Primitivas HD e ícones vetoriais em IPTV e YouTube

- Formas arredondadas, triângulos, círculos, anéis, gradientes e imagens com cantos arredondados passaram a ser renderizados na resolução física exata em consoles de alta densidade.
- Ícones de **IPTV** (busca, histórico, pasta, lista, globo e play) e **YouTube Music** (música, vídeo, busca, play e aleatório) foram unificados no gerador vetorial SDF.

## KPlayer v3.5.11 — Remaster de nitidez nativa e ícones vetoriais 1:1

- Sprites e ícones passaram a ser rasterizados diretamente no tamanho físico final da tela com supersampling adaptativo, eliminando o serrilhado e o desfoque causados pelo redimensionamento 3× da GPU.
- Fontes agora usam rasterização adaptativa por pixel físico com contraste calibrado para OLED e encaixe inteiro de pixels.
- Logotipo redimensionado dinamicamente a partir da arte original, sem distorção em resoluções maiores.
- Todos os ícones do **Início**, **Opções** e **Cabeçalho** foram unificados em vetores SDF no nativo e em SVGs embutidos na prévia Web.

## KPlayer v3.5.10 — Resolução automática no R36S

- O KPlayer detecta o tamanho da tela ao iniciar e ao mudar de resolução. O menu, a biblioteca, as opções, o rádio e os controles de reprodução aproveitam a largura ou altura extra sem deformar ícones e capas.
- Nas telas de formato fixo, o espaço disponível pode mostrar informações da reprodução ou da biblioteca e atalhos do controle.
- As abas saíram do topo. Para trocar entre Console e Desktop, abra Opções no início e selecione **Estilo do menu inicial**. Sua preferência anterior continua salva.
- Vídeos mantêm a proporção original. **Preencher (corte)** ocupa a tela recortando as bordas. A antiga opção de esticar foi desativada.
- Na música, **R2** adiciona ou remove a faixa dos favoritos. **L2** alterna entre repetir faixa, repetir fila e desligar. Na fila com várias músicas, os gatilhos continuam movendo a seleção. Remapeamentos personalizados são preservados.
- O analógico esquerdo navega. O direito percorre as listas mais rápido e, na música e no vídeo, avança ou volta 10 segundos na horizontal.
- Os controles, botões e ícones de categoria são gerados a partir de vetores na resolução detectada.
- A próxima versão prevista é a 3.6.0.

## KPlayer v3.5.9 — Dois menus iniciais no R36S

- **Console e Desktop** ficam no topo do início. No modo Console, suba pelo direcional até as abas. Escolha com esquerda ou direita e confirme. No Desktop, pressione esquerda na lista para voltar às abas. A escolha fica salva.
- **Desktop** traz a lista lateral dos 14 aplicativos, o banner, a K IA e o miniplayer inferior. Use cima e baixo na lista, direita para o banner e baixo para a K IA e o player. Esquerda retorna à lista.
- **Tela adaptável** mantém as proporções das imagens e dos ícones e ajusta a área útil à resolução. As telas internas continuam com os controles do console. A edição da ordem dos atalhos usa a grade compartilhada.

## K Player v3.5.8 — Menu de Opções em submenus e cor dinâmica da capa

- **Novo menu de Opções e Configurações no estilo do menu principal:** substituídas as abas com `L1`/`R1` por uma tela cheia Preto OLED com grade `3×2` de categorias (**Controles e Botões**, **Áudio e Música**, **Tela e Aparência**, **Menu Principal**, **Rede e Dispositivos** e **Sistema e Bateria**), além de atalhos diretos para **Verificar atualizações** e **Sair**.
- **Navegação por submenus como padrão:** agora você entra em cada categoria com confirmar (`B`) e volta para a tela anterior com voltar (`A`), mantendo o contexto em submenus mais profundos como Clima, Protetor de tela e Atualizações — sincronizado no R36S nativo e na prévia Web.
- **Cor da capa no tema (Etapa 7):** a cor de destaque e um brilho discreto no fundo preto OLED se adaptam suavemente à cor dominante da capa do álbum (ou da arte da rádio/podcast) tocando em segundo plano, com a opção **"Cor da capa no tema"** para ativar ou restaurar o verde fixo.
- **Navegação D-pad aprimorada:** grade `2D` no menu de Opções e ajuste direto com `←`/`→` em controles deslizantes e seletores de áudio, vídeo, remapeamento e economia de bateria.

## K Player v3.5.7 — Saimo TV, podcasts e Explorar

- O novo painel de IPTV reúne oito atalhos e mantém o Saimo TV separado do IPTV-Org.
- O guia do Saimo TV abre sem esperar pela rede. A lista brasileira inclui 355 entradas em 25 categorias. A reprodução requer internet e depende da disponibilidade de cada canal.
- Para importar vídeos, salve uma lista M3U como `ports/kplayer/iptv_usuario/Filmes e Series.m3u` e atualize o guia com Y. Os catálogos existentes continuam disponíveis.
- Podcasts ganha busca, downloads, fila para ouvir depois, controle de velocidade e retomada de episódios.
- O banner inicial passa a mostrar destaques do Explorar.

## K Player v3.5.6 — Remaster Preto OLED, fontes 2x PPX e sprites vetoriais 2x HD

- **Etapa 1 — Base Preto OLED & acabamento de superfície:** fundo preto puro (`#000000`), cartões obsidiana (`#050609`) com gradiente sutil, borda *hairline* com brilho especular superior de `1px` (`top_sheen`), pills brilhantes e halo duplo verde esmeralda (`#1dd760`) nos itens em foco — sincronizado no R36S nativo (`modern.h`, `kplayer.c`) e na Web (`src/themes.ts`, `src/components/R36SIcons.tsx`).
- **Etapa 2 — Fontes com mais definição (2× PPX):** `text_texture()` agora rasteriza com supersampling `2×`, filtro de nitidez de borda, curva perceptual de contraste para textos grandes e pequenos (`9px–16px`), filtro de escala SDL `2` e cache ampliado para `128` entradas; na Web foram ativados `optimizeLegibility`, suavização e compensação óptica.
- **Etapa 3 — Botões e ícones vetorizados em 2× HD:** novos atlases SDF anti-aliased gerados por `tools/generate_vector_sprites.c` (`controles.png` 96px/célula, `categorias.png` 152px/célula com bola de futebol em pentágono e `botoes.png` 128px/célula com D-pad de setas e keycaps do R36S), espelhados em `public/sprites/`; `sprites.h` agora aceita escala `1×–4×`, suporta tint dinâmico (`kp_sprite_tinted`) nos botões de transporte e faz downsampling suave `64×64` do ícone da marca; dock `R36SControls.tsx` na Web redesenhado com acabamento preto fosco e setas vetoriais SVG.

## K Player v3.5.5 — Correções de reprodução do YouTube (Web e R36S)

- Web (YouTube Music): o player deixa de ficar oculto fora da tela e passa a aparecer de forma compacta e clicável, evitando bloqueio de autoplay nos navegadores e permitindo iniciar o áudio manualmente quando necessário.
- Web (YouTube Music e Vídeo): adicionada política de referência `strict-origin-when-cross-origin`, fallback automático para `youtube-nocookie.com` em erros 150/152/153, remoção do conflito de `origin` em iframes aninhados e sincronização real de Play/Pause com o estado do player.
- Web: botões inline de **Tocar**, **Tentar novamente** e **Abrir no YouTube** quando o autoplay é bloqueado ou o vídeo restringe incorporação.
- R36S nativo: removido o corte de 35 segundos na inicialização do FFmpeg, ampliado o buffer de análise (`probesize`/`analyzeduration`) com reconexão automática HTTP e adicionado fallback de cliente (`android,tv`) e codecs no `yt-dlp`.

## K Player v3.5.4 — Explorar unificado e novos banners

- Notícias e Placar da Bola foram integrados dentro do Explorar e removidos do menu principal (R36S e Web), mantendo todos os recursos e o retorno direto ao Explorar.
- O banner inicial agora exibe todas as seções do Explorar (Notícias, Placar da Bola, Deezer, Last.fm, Séries, Animes, Fórmula 1, Jogos Grátis, Hoje/Wikipédia e Moedas) com o Clima sempre em primeiro lugar.
- Novos fundos temáticos escuros adicionados ao banner e sincronizados entre Web (`public/assets/banners/`) e R36S (`ports/kplayer/sprites/`).
- Inclui Bluetooth no menu principal, botões interativos nas telas internas, APIs do Explorar adaptadas ao idioma do player e remoção dos limites de tempo no carregamento do YouTube.

## K Player v3.5.3 — Início da reprodução no YouTube

- No R36S, a qualidade Auto (mínima) escolhe a menor resolução compatível disponível e a mantém durante o vídeo. Para priorizar a imagem, selecione 360p ou 480p.
- O player encaminha os dados assim que chegam e reaproveita as faixas de áudio e vídeo identificadas na primeira consulta.
- A capa e o histórico aguardam o início da reprodução. O SponsorBlock só inicia se estiver ativado e depois que o player estiver pronto.
- A busca pode consultar uma fonte alternativa quando o servidor demora. As miniaturas aparecem conforme ficam prontas.
- O diagnóstico local registra em milissegundos o tempo até o player ficar pronto (PLAY_MS) e o tempo de resolução de novos endereços (RESOLVE_MS).

## K Player v3.5.2 — Recomendações e painel IPTV

- Músicas mostra sugestões do Deezer e do Last.fm. Use as setas para navegar, B para buscar no YouTube Music e Y para atualizar.
- O painel IPTV reúne Cinema, Trakt, canais, filmes, séries e listas pessoais.
- Buscar em tudo procura nas fontes de IPTV e nos vídeos do cartão. Se uma fonte falhar, a busca pode mostrar resultados parciais.
- Em Cinema ou Trakt, B procura o título no catálogo. X abre a ficha de filmes no TMDB.
- Na biblioteca de vídeos, R2 abre a ficha do filme e L2 consulta o histórico do Trakt em modo de leitura.
- Last.fm e TMDB precisam de chaves próprias. O Trakt exige um cliente e um token de acesso. A reprodução local continua disponível sem essas credenciais.

## K Player v3.4.1 — Playlists inteligentes e Bluetooth

- Músicas abre uma grade com Favoritas, Mix do dia de até 25 faixas, biblioteca local e playlists salvas.
- Em Podcasts, X baixa o episódio manualmente e R2 ativa o download automático por programa ao abrir ou atualizar o feed.
- Em SELECT → Bluetooth, busque, pareie e reconecte fones pelo KPlayer. A barra superior mostra a saída ativa com um ícone.
- O site usa o ZIP da GitHub Release quando o pacote R36S não está armazenado no servidor.

## K Player v3.4.0 — Desinstalador de Ports e reprodução do YouTube

- Novo atalho Desinstalador de Ports no menu principal (R36S e Web) com lista de foto à esquerda e legenda à direita.
- Verifica a pasta ports/, o gamelist.xml, o script .sh, a pasta do port, capa, quantidade de arquivos e tamanho antes de remover.
- Desinstalação segura que apaga o .sh, a pasta correspondente e a entrada do gamelist.xml (com backup gamelist.xml.bak), protegendo KPlayer e PortMaster.
- Otimização na reprodução do YouTube e áudio com relay local persistente, cache curto de stream e abertura mais rápida no R36S e na Web.

## K Player v3.3.0 — Reprodução e integração com o R36S

- O miniplayer mantém a música atual mesmo quando a fila ultrapassa seu limite de faixas.
- A transferência para segundo plano usa o volume de reprodução e preserva a pausa.
- A abertura ficou mais curta e a biblioteca evita cópias desnecessárias durante a busca.
- O diagnóstico diferencia serviço ativo, reprodução, pausa e falha de áudio.
- O atualizador verifica espaço e backup e evita regravar arquivos idênticos nas próximas instalações.
- A fila, a retomada, as opções e a integração com o sistema agora ficam em módulos separados.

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

## K Player 3.2.6 — Menu de Opções em popup categorizado e melhorias de estabilidade

- Novo **Menu de Opções em popup compacto sobre o player** no R36S e na prévia Web: mantém a tela/player visível e escurecido ao fundo em vez de cobrir tudo.
- **Categorias com `L1`/`R1`** (ou clique na aba): **Todas**, **Comandos** (trocar A/B, rever comandos, sons das teclas, layout inicial, protetor, idioma), **Áudio** (minimizar em 2º plano, mini-player no sistema, timer de sono, brilho) e **Sistema** (Wi-Fi, clima, adaptação de tela, diagnóstico, backup, termos, verificar atualizações e sair).
- **Mais estabilidade no áudio em segundo plano** (`bg_audio_hw.h`): correção de condição de corrida na thread Bluetooth, parada automática se `pactl` não estiver instalado, detecção fallback de botões de mídia em fones Bluetooth sem `"AVRCP"` no nome e reconexão automática do sensor de fone P2 após `ENODEV`.
- **Launcher e atualizador mais seguros**: suporte a `--uid`/`--gid` no `systemd-run` (e fallback `$ESUDO` em `--bg-ctl QUIT`) para evitar bloqueio do socket IPC `0600`, redução de restarts desnecessários do EmulationStation ao minimizar, preservação de `bg-state.ini` e `bg_audio.cfg` nos updates e notas de lançamento sem corte no meio de palavras.

## K Player 3.2.5 — Player em segundo plano estilo DavMP3 e Console IA restaurado

- Novo **modo Minimizar (manter música)** em **Opções → Minimizar (manter música)** (código de saída `44`): fecha a tela do K Player e volta ao EmulationStation mantendo a música ativa via daemon desacoplado (`systemd-run --unit=kplayer-bg` ou `setsid`), silenciando e restaurando automaticamente o `audio.bgmusic` do ES.
- Novo **servidor IPC via Unix socket** (`/dev/shm/kplayer-bg.sock`, `chmod 0600`) com comando CLI `./kplayer --bg-ctl <COMANDO>` (`PING`, `STATUS`, `PLAY`, `PAUSE`, `TOGGLE`, `STOP`, `NEXT`, `PREV`, `SEEKREL`, `VOL`, `MUTE`, `SHUFFLE`, `REPEAT`, `SLEEP`, `QUIT`).
- **Recursos de hardware inspirados no DavMP3** em `source/bg_audio_hw.h`: detecção automática de fone (`SW_HEADPHONE_INSERT`) alternando `Playback Path` (`SPK_HP` / `HP`), suporte a botões de fone Bluetooth **AVRCP** (`Play/Pause`, `Próxima`, `Anterior`, `±10s`), monitoramento de saída Bluetooth via `pactl subscribe` e configuração opcional em `bg_audio.cfg`.
- **Áudio mais limpo e retomada fiel**: rampa suave de ~30 ms no pause/resume e início/seek no decodificador local (`miniaudio`), timer de sono com **fade-out de 5 segundos** e salvamento atômico de estado (`bg-state.ini`) preservando faixa e posição real ao voltar ao K Player.
- **Console IA reconectado**: registradas novamente as rotas `/api/ai/status` e `/api/ai/chat` em `server.ts` para o Console IA (NVIDIA Nemotron) funcionar em conjunto com o K IA.

## K Player 3.2.4 — K IA com pesquisa na internet

- Abra **K IA** no menu Console Blade do R36S. Com Wi-Fi, pergunte sobre qualquer assunto no teste público sem código. Use **B** para digitar, **Y** para enviar e **L1/R1** para ler a resposta e as fontes.
- A pesquisa usa Bing, Google Notícias ou Wikipédia. O teste público usa Llama 3.1 na Cloudflare, com limite compartilhado de 200 consultas diárias. O modo privado pareado usa o NVIDIA Nemotron.
- Confira informações importantes nas fontes. Evite digitar dados pessoais. **SELECT** fecha a conversa e limpa o histórico local do console.

## v3.2.3 — Busca única, opções próprias no SELECT e refinamento visual do YouTube

- Unificado o YouTube com **apenas uma barra de busca** (removida a aba "Buscar" duplicada no R36S e na prévia Web, além do botão repetido ao lado do campo).
- Novo menu **Opções do YouTube ao apertar SELECT** no R36S e na prévia Web, reunindo conta Google, preferências de reprodução, qualidade, SponsorBlock, filtros, buscas recentes, canais bloqueados, login via QR Wi-Fi e acesso às opções gerais do K Player.
- Refinamento do tema e da grade no R36S e na Web: barra superior mais limpa, segunda linha horizontal sem corte vertical, melhor contraste e espaçamento equilibrado.

## v3.2.2 — Login do YouTube por QR no R36S

- Abra YouTube → Entrar no YouTube, leia o QR no celular e confirme o código com sua conta Google. O serviço de ativação já vem configurado.
- A biblioteca mostra playlists, curtidas e inscrições da conta conectada. Use START → Trocar de conta para mudar de usuário.
- O serviço do K Player processa códigos e tokens em trânsito durante a ativação e a renovação. O console consulta a biblioteca diretamente no YouTube. Configurações de servidor ou cliente próprio continuam tendo prioridade.

## v3.2.1 — Login por código no R36S e página do YouTube logada

- Novo fluxo de configuração do login do YouTube (TV / código) pelo celular via **Opções → Transferir via Wi-Fi**, aceitando o JSON OAuth (`installed`) ou uma URL HTTPS publicada do K Player Web sem precisar remover o cartão SD.
- Endpoints relay stateless `/device/code` e `/token` no servidor Web (compatíveis com `yt_account.py` e `youtube-device.mjs`), suporte a `verification_uri` / `m.youtube.com` e normalização automática de credenciais invertidas no ambiente do servidor.
- Nova **página do YouTube logada** no R36S e na Web: cabeçalho com avatar, nome do canal e contadores (`playlists · curtidos · canais`), abas de navegação com destaque ativo, visão geral exibindo **playlists e vídeos/músicas curtidas juntos** e canais inscritos interativos.

## v3.2.0 — Recursos completos do YouTube na Web, OAuth e refinos de design

- A versão Web do YouTube agora traz favoritos, inscrições locais por RSS, histórico, retomada de reprodução, itens vistos, canais bloqueados, buscas recentes, sugestões em tempo real, SponsorBlock e painel de preferências.
- Revisão de código no decodificador nativo (`yt_decoder.h`), no Worker de autenticação (`youtube-device.mjs`), no helper `youtube_fetch.py`, no atualizador (`updater.h`) e no suporte ao formato `"installed"` do OAuth Google (sem segredos embutidos no código).
- Refinos visuais na interface Web e no catálogo R36S: hierarquia tipográfica mais limpa, metadados sem excesso de pílulas, foco equilibrado na barra superior e badges mais discretos sobre as miniaturas.

## v3.1.10 — Nova página do YouTube

- O banner K Player YouTube aparece acima das abas no R36S e na versão web.
- A ativação por QR aceita um serviço compartilhado quando configurado pelo distribuidor. Cada jogador autoriza sua própria conta e vê suas playlists.
- Sem serviço de ativação configurado, o login requer um cliente OAuth de TV próprio. O pacote não inclui segredos nem contas pessoais.

## v3.1.9 — Playlists da conta do YouTube

- Ao entrar no YouTube, o K Player abre as playlists da conta conectada. A grade mostra capas, nomes e quantidade de faixas quando disponíveis.
- Escolha uma playlist com B, use Tocar tudo ou embaralhe a fila. A retorna à seleção anterior. Y alterna entre playlists, curtidas, canais e itens locais.
- Em START → Trocar de conta, o console encerra a sessão anterior e pede um novo código. Favoritos e histórico locais continuam no aparelho.
- O pacote público não inclui contas nem credenciais. Para entrar, siga o [guia de configuração do Google](https://github.com/kaiaum01/KPlayer/blob/main/docs/YOUTUBE.md#entrar-no-youtube).

## v3.1.8 — Entrar no YouTube pelo R36S

- Selecione **Entrar no YouTube** na barra do catálogo ou pelo botão START. A tela mostra o endereço do Google, QR, código e tempo restante.
- O login direto dispensa servidor. Configure uma vez o cliente OAuth de TV do Google em `ports/kplayer/youtube-client.json`. Veja o [guia do R36S](https://github.com/kaiaum01/KPlayer/blob/main/docs/YOUTUBE.md#entrar-no-youtube).
- A conta permite consultar curtidas, playlists e inscrições. O K Player renova a sessão quando possível. A reprodução pública continua disponível sem login.

## v3.1.7 — YouTube no R36S

- O R36S usa primeiro o mesmo yt-dlp ARM64 do PilasTube (2026.08.19). O K Player consulta os formatos disponíveis, prioriza H.264 e combina som e vídeo quando chegam separados. A versão Python de 2026.12.12 fica de reserva nos sistemas compatíveis.
- Pressione START no catálogo para favoritar, inscrever-se em canais, bloquear canais, rever buscas ou ajustar qualidade, retomada, avanço automático e SponsorBlock.
- Na Biblioteca, pressione Y para alternar entre recentes, favoritos e inscrições locais. A conta do K Player Web continua opcional, com restauração da sessão enquanto ela for válida.
- O diagnóstico via Wi-Fi mostra qual extrator iniciou, as faixas escolhidas e se o decodificador começou a reprodução.

## v3.1.6 — Carregamento do YouTube no R36S

- Se a busca pelo link de uma música ou vídeo demorar 45 segundos, o K Player tenta o executável ARM64 por até mais 75 segundos. Essa troca ocorre quando os dois métodos estão disponíveis.
- O diagnóstico do YouTube via Wi-Fi distingue o limite de espera (TIMEOUT) de uma abertura interrompida (INTERRUPTED) e mostra o tempo em segundos.

## v3.1.5 — YouTube no R36S

- O YouTube usa as telas de música e vídeo do K Player. A abertura mostra capa, título e tempo de espera. O botão Voltar saiu da barra. A tecla física continua funcionando.
- O player aceita áudio AAC ou Opus e combina faixas separadas de vídeo e som. No R36S, dá preferência a H.264 até 480p e aceita VP9 até 360p.
- A transferência por Wi-Fi ganhou a seção Diagnóstico do YouTube. Após uma falha, entre com o PIN e baixe KPlayer-YouTube.txt para compartilhar manualmente.

## v3.1.4 — Reprodução nativa do YouTube

- Novo player do YouTube com FFmpeg integrado. O K Player cuida do áudio e da imagem na mesma janela SDL2, sem abrir o PilasTube.
- Página inspirada no K Player Web com cartões de três colunas, miniaturas, pesquisa, Tocar tudo e reprodução aleatória.
- L1 e R1 trocam as abas. X alterna música e vídeo. Y abre a busca ou a conta. Suba com o direcional para acessar os botões da tela.
- O player também tenta abrir vídeos locais compatíveis no FFmpeg quando o VLC retorna erro.

## v3.1.3 — YouTube no R36S

- YouTube nativo no R36S com Início, Buscar e Biblioteca. Acesse pelo menu principal ou por Opções → YouTube.
- Use ← e → para trocar de aba, X para alternar música e vídeo e Y para buscar. O histórico de reprodução fica no console.
- O pacote inclui yt-dlp, QuickJS e decodificadores H.264 e AAC. Não requer PilasTube.
- Para usar QR, curtidas, playlists e inscrições, configure o endereço HTTPS do seu servidor K Player Web em ports/kplayer/youtube-server.txt. A busca pública funciona sem conta.

## v3.1.0 — Áudio e inicialização do miniplayer

- O miniplayer decodifica MP3, FLAC e WAV locais e envia o áudio ao SDL2 quando o VLC do pacote não tem saída nativa. A rádio continua usando VLC.
- Na inicialização, o miniplayer procura o áudio imediatamente no ALSA. Com PulseAudio ou PipeWire, a espera pelos sockets caiu de até 20 segundos para até 1 segundo.
- Se o miniplayer já estiver ativo, reinicie o R36S após atualizar. O serviço padrão da 3.0.9 recebe os novos tempos quando sincroniza ou inicia com permissão de escrita. A primeira partida ainda pode usar o tempo antigo.

## v3.0.10 — Atualização intermediária

- A 3.0.9 recebe a 3.0.10 e a próxima verificação oferece a 3.1.0 com o pacote e a soma SHA-256 correspondentes.

## v3.0.9 — Botões A/B e miniplayer

- Em Opções → Trocar A e B, escolha qual botão confirma e qual volta. A preferência fica salva e vale também no miniplayer.
- Miniplayer com ícones de reprodução, fonte Manrope e navegação pelo direcional. L2 e R2 continuam trocando de faixa.
- Correção de áudio do miniplayer para o VLC que acompanha o R36S. A saída usa SDL2 quando os módulos de áudio nativos estão ausentes.
- Reinicie o console após a atualização para recarregar o miniplayer do sistema, se estiver ativado.

## v3.0.8 — Console Blade em preto AMOLED

- Console Blade com fundo e barra superior em preto puro, texto branco e seleção em verde. A cor das capas fica mais discreta nos players.
- Ícones no menu inicial e fonte regular nos botões pequenos e nas legendas.
- Mais espaço para a capa, o visualizador e os controles de música e rádio. Capa maior nos podcasts.
- Novo banner de clima com mínima, máxima, umidade e chance de chuva quando há previsão.
- Placar da Bola mostra o resultado anterior de cada time nos detalhes da partida quando há histórico.

## v3.0.7 — Capas e clima

- Fundo liso no Console Blade e sem linhas no HiFi Deck.
- Música, rádio e podcasts usam a cor da capa ou do logotipo no fundo do player.
- Capas e fotos com cantos arredondados. O banner mantém o enquadramento e as quebras de linha durante a transição.
- Oito paisagens para o clima e o horário. Sem previsão, o banner usa o relógio do aparelho.

## v3.0.6 — Podcasts e navegação

- Catálogo inicial com 18 podcasts e abertura da lista de episódios ao selecionar um programa.
- Correção da transmissão de áudio de podcasts na web e consulta ao feed RSS quando a lista do catálogo externo falha.
- Remoção dos nomes das seções na barra superior e dos números nos ícones do início.
- Transição vertical rápida entre telas.

## v3.0.5 — Banner e miniplayer interativos

- Acione o banner do Console Blade para avançar para o próximo destaque.
- Abra o player completo da mídia em reprodução pelo miniplayer, incluindo episódios de podcast.
- Use o mouse para avançar na barra de progresso e acionar os controles do player de podcasts no R36S.
- O atalho do YouTube foi ocultado no menu inicial.

## v3.0.4 — Console Blade Polido, Saimo TV Primeiro, Player de Podcasts Completo & Menu Sem Duplicata

- **Interface mais limpa sem barra de atalhos inferior:** barra de botões/atalhos removida de todas as telas e menus do R36S e da Preview Web, mantendo apenas notificações flutuantes (toasts) e liberando mais espaço para listas e players.
- **Player de Vídeos e IPTV modernizados para o v3:** controles de vídeo em cartão escuro translúcido com borda de destaque; IPTV com abas segmentadas, barras laterais de foco, cartão de detalhes com botão **Assistir** em destaque e grade EPG mais clara.
- **Saimo TV em primeiro no IPTV:** a aba **Saimo TV** passa a ser a primeira aba e padrão ao abrir o IPTV tanto no R36S quanto na Preview Web, seguida por IPTV-Org, Filmes, Séries e Usuário.
- **Podcasts ampliados + player igual ao de música:** catálogo expandido para 14 podcasts brasileiros verificados (com `feedUrl` de fallback) e novo **Player de Episódios** dedicado em tela cheia ao escolher um episódio, com capa grande, visualizador, barra de progresso, tempo decorrido/total e controles Prev / `-10s` / Play-Pause / `+10s` / Próximo.
- **Ícones do Console Blade alinhados à interface Web:** ícones vetoriais da tela inicial do R36S redesenhados para espelhar fielmente os ícones da interface Web.
- **Correção da duplicata de Podcasts no menu:** o Console Blade mostra **Podcasts** na posição 4 e **Placar da Bola** na posição 12.

## v3.0.3 — Console Blade Único, Legendas com Botões, Podcasts Corrigidos, Player de Vídeos & Tipografia Mais Densa

- **Console Blade único por enquanto:** o KPlayer passa a usar exclusivamente o tema **Console Blade** (padrão original a partir da versão 3) no R36S e na Preview Web, ocultando o seletor de temas nas telas de Boas-vindas e Opções.
- **Legendas com botões do controle em todas as telas:** barra de rodapé atualizada com badges dos botões (`[DIR]`, `[A]`, `[B]`, `[X]`, `[Y]`, `[L1]`, `[R1]`, `[L2]`, `[R2]`, `[SELECT]`, `[START]`) em todos os menus, players e utilitários, incluindo as telas do Console Blade.
- **Podcasts corrigidos e na tela inicial:** atalho **Podcasts** diretamente na tela inicial do Console Blade, correção da reprodução/pausa e retorno de erro, busca mais resiliente, fallback direto na Web e controles de progresso/busca (`±10s` / `±30s`) no painel lateral.
- **Player de Vídeos alinhado ao Player de Música:** controles de transporte simétricos em 3 colunas (Voltar / Play-Pause em destaque / Avançar) com barra de progresso e badges dos botões.
- **Mais densidade nas letras no R36S:** reforço perceptual de gama, composição max-alpha e leve espessamento horizontal dos glifos para leitura mais nítida na tela IPS 640×480.

## v2.2.2 — Podcasts, letras, transições e gravação

- Aba Podcasts em Rádio Online, acessível com L2, com busca por nome, reprodução por streaming e episódios baixados para ouvir sem Wi-Fi.
- Busca opcional de letras sincronizadas no LRCLIB e de capas via MusicBrainz e Cover Art Archive para faixas MP3 e FLAC. Os arquivos ficam ao lado da música.
- Crossfade de até três segundos na fila de músicas quando a saída de áudio permite dois players, e nivelamento por tags ReplayGain.
- Gravação de trechos de rádios com fluxo de áudio HTTP direto em musicas/Gravacoes.

## v2.2.1 — Suporte Nativo ao Arch R & Tema Automático Oceano Profundo

- **Detecção Automática do Arch R e Tema Inicial `Oceano Profundo` (`ports/KPlayer.sh`, `source/kplayer.c`, `source/onboarding.h`):**
  - Detecção confiável do **Arch R** via `CFW_NAME`, `mod_ArchR.txt`, `/etc/os-release` e `archr-launcher` (sem falsos positivos em outras distros).
  - Na primeira inicialização em sistemas Arch R (sem `settings.cfg` prévio), ativa automaticamente o tema **Oceano Profundo**, mantendo total liberdade para o usuário escolher e salvar qualquer outro tema depois.
- **Compatibilidade Técnica com Arch R (`ports/KPlayer.sh`, `source/kplayer.c`, `source/storage.h`, `source/music_browser.h`, `source/file_manager.h`, `source/bg_miniplayer.h`):**
  - Descoberta automática do PortMaster em `/storage/roms/ports/PortMaster`, carregamento de `mod_ArchR.txt`, camada `/usr/lib/compat` no `LD_LIBRARY_PATH` e resolução dinâmica de `VLC_PLUGIN_PATH` (`/usr/lib/vlc/plugins` no Arch Linux ARM vs `/usr/lib/aarch64-linux-gnu/vlc/plugins` no Debian/dArkOS).
  - Saída de áudio do motor libVLC dinâmica (`pulse` via PipeWire/`pipewire-pulse` no Arch R com fallback seguro para `alsa`), preservando `SDL_VIDEODRIVER=wayland` e limpeza de saída segura sob Sway/Wayland.
  - Suporte nativo ao armazenamento `/storage/roms` (músicas, vídeos, ports, PdfCraft, diagnóstico de disco e atalhos rápidos do Gerenciador de Arquivos) e reconhecimento de `archr-launcher` no daemon do Mini-Player (`ports/kplayer/system_inject.py` e `ports/kplayer/bg_audio.py`).

## v2.2.0 — 6 Idiomas (PT-BR, EN, ES, RU, FR, DE), Correções Regionais & IPTV-Org Multi-Idiomas

- **Suporte Completo a 6 Idiomas (`source/i18n.h`, `source/onboarding.h`, `source/kplayer.c`, `src/i18n.ts`, `src/App.tsx`, `src/components/OptionsMenu.tsx`):**
  - Adicionados os idiomas **Русский (Russo)**, **Français (Francês)** e **Deutsch (Alemão)** completos no app nativo R36S e na Preview Web, com seletor 2×3 na tela inicial e menu dedicado nas Opções.
  - Revisão completa e correções de tradução em **English (Inglês)** e **Español (Espanhol)** em telas de navegação, Placar ao Vivo, Rádio, IPTV, Opções e Termos de Uso.
- **Adaptação Automática do Idioma para a sua Região (`source/i18n.h`, `source/radio.h`, `source/iptv.h`, `ports/kplayer/iptv_fetch.py`, `server.ts`, `src/i18n.ts`):**
  - Detecção automática do idioma inicial de acordo com a região do navegador/sistema (`navigator.languages` na Web e `LC_ALL`/`LANG` no R36S na primeira abertura), mantendo escolha manual salva.
  - **Rádio Online regional:** a primeira aba adapta país e estações ao idioma ativo (`Brasil`, `USA`, `España`, `Россия`, `France`, `Deutschland`).
  - **IPTV-Org (`index.m3u`) multi-idiomas + Brasil (Saimo):** prioriza os canais no idioma da sua região no topo da lista de `Idiomas de TV`, mantendo todos os idiomas de TV suportados e a lista brasileira **Saimo** preservada na categoria Brasil.

## v2.1.9 — Smart Life QR Code (Região US) no Próprio App & Correção Definitiva do Mini-Player (`L3 + R3`)

- **Casa Smart Exclusiva por QR Code Smart Life — Região US (`source/tuya.h`, `ports/kplayer/tuya_ctl.py`, `src/components/SmartHomeScreen.tsx`, `server.ts`):**
  - Removido completamente todo o código legado de API Tuya Cloud OpenAPI (`TUYA_CLIENT_ID`/`SECRET`/`UID`), `tuya.cfg`, descoberta UDP 6666/6667, TCP 6668 e cadastro manual por IP/LAN.
  - Login oficial **somente por QR Code do Smart Life** fixado na **região US (`apigw.tuyaus.com`)**, com o **Código do Usuário** digitado diretamente dentro do app (teclado virtual nativo no R36S e campo integrado na Preview Web) e salvo automaticamente em `tuya_user.txt` (`0600`).
  - Corrigida a derivação de chave AES-128-GCM / HMAC-SHA256 (`tuya_sharing_secret`), cabeçalhos `GET` sem `Content-Type`, renovação automática de token expirado e fallback `/v1.0/m/life/ha/access/devices` para listar todos os dispositivos da conta após o login.
- **Correção Definitiva do Mini-Player Nativo (`L3 + R3`) no R36S (`source/kp_overlay.c`, `source/bg_miniplayer.h`, `source/onboarding.h`, `source/kplayer.c`, `ports/kplayer/bg_audio.py`, `ports/kplayer/system_inject.py`, `ports/kplayer/updater.py`):**
  - **Áudio restaurado com o motor estável da v2.1.7:** removido `--aout=alsa,pulse,any` (que fazia a libVLC 3.x cair em `adummy` mudo) em favor de `--aout=pulse` / `--aout=alsa` direto com fallback automático para `alsa`, `ipc_key_add_uid false` no `dmix` (evitando erro `EBUSY` entre `root` e `ark`), detecção correta de PulseAudio/PipeWire sob `sudo` e queda condicional de privilégios apenas quando há servidor Pulse/PipeWire.
  - **Aviso Experimental Obrigatório antes de abrir/injetar:** alerta explícito informando que o recurso está em teste, pode causar erros no aparelho e que quem não puder fazer backup do SD não deve prosseguir (uso por conta e risco).
  - **Reinicialização Automática ao Injetar e ao Desativar:** ao confirmar a injeção do Mini-Player no sistema inteiro, o R36S reinicia automaticamente para já iniciar com o Mini-Player ativo; ao desativar, reinicia novamente para restaurar o sistema limpo.
  - Mini-Player não fecha mais quando a fila tem 0 faixas (busca automática em `/roms/bgmusic`, `/roms/music`, `/roms/musicas`, `/roms/midias` e SD2), lê `SDL_GAMECONTROLLERCONFIG_FILE`/`gamecontrollerdb.txt` e mantém `/usr/local/lib/libkp_overlay.so` sempre sincronizado.

## v2.1.8 — Casa Smart (Tuya / Smart Life QR Code), Notícias & Placar Unificados, IPTV +18 & Players Aprimorados

- **Nova Utilidade Casa Smart — Tuya Smart / Smart Life (`source/tuya.h`, `ports/kplayer/tuya_ctl.py`, `src/components/SmartHomeScreen.tsx`, `server.ts`):**
  - Login oficial via **QR Code** com o **Código do Usuário** do app Smart Life / Tuya Smart (`Conta e Segurança → Código do Usuário`), exibindo QR Code ISO-18004 escaneável e polling automático de confirmação (tokens armazenados apenas no servidor/console com permissão `0600`).
  - Descoberta local via Wi-Fi LAN (`UDP 6666/6667`) + suporte a Tuya Cloud OpenAPI v2.0 e controle completo de dispositivos (ligar/desligar, brilho, temperatura de cor, cores RGB, temperatura alvo do ar-condicionado, canais individuais e timer de desligamento).
- **Notícias & Placar da Bola Unificados (`source/news.h`, `source/football.h`, `src/components/NewsScreen.tsx`, `src/components/PlacarDaBolaScreen.tsx`):**
  - Unificados em um único acesso no menu principal (`Notícias & Placar`), alternando instantaneamente entre manchetes e placar ao vivo com **`L1`/`R1`**, abrindo espaço no grid principal para a nova utilidade **Casa Smart**.
- **Seção +18 nas Opções do IPTV com PornHub & XVideos (`ports/kplayer/iptv_fetch.py`, `source/iptv.h`, `src/components/IptvScreen.tsx`):**
  - Movida exclusivamente para as **Opções do IPTV** (fora das Opções Gerais), com aviso prévio + PIN de 4 direções no gamepad e seletor dedicado entre **PornHub** e **XVideos**.
- **Mini-Player (`L3 + R3`) Estabilizado & Players de Vídeo Aprimorados (`source/kp_overlay.c`, `source/bg_miniplayer.h`, `source/kplayer.c`, `src/components/VideoPlayer.tsx`):**
  - Eliminados piscadas e conflitos com o EmulationStation preservando o áudio contínuo no player, além de barra de controles rápida, loop A-B, bloqueio de tela, velocidade, zoom, histórico de exibição, favoritos no topo, Transferência Wi-Fi por QR Code, Playlists `.m3u` e Diagnóstico do sistema.

## v2.1.7 — Mini-Player Nativo nos Ports & Injeção no Sistema Inteiro do R36S (`L3 + R3`)

- **Mini-Player KPlayer Nativo Sempre Disponível nos Ports (`source/file_manager.h`, `source/kplayer.c`, `ports/kplayer/bg_audio.py`):**
  - Ao abrir qualquer script `.sh` ou executável pelo **Gerenciador de Arquivos (`Arquivos`)**, escolha diretamente entre **`Executar com Mini-Player KPlayer (L3 + R3)`** (opção padrão, sempre pronta) ou **`Executar sem Mini-Player (padrão)`** (define `KPLAYER_DISABLE_OVERLAY=1` e executa limpo sem o Mini-Player), mantendo **`Abrir no Editor de Texto`** para scripts `.sh`.
- **Injeção Persistente no Sistema Inteiro (`SELECT → Opções → Mini-Player no Sistema Inteiro`, `ports/kplayer/system_inject.py`, `source/kp_overlay.c`, `source/bg_miniplayer.h`):**
  - Novo script seguro e 100% reversível **`system_inject.py`** controlado exclusivamente pelas opções do KPlayer:
    - Desativa a música de fundo do EmulationStation com backup prévio (`es_settings.cfg`, serviços BGM e silenciamento de áudio do ES), sem jamais alterar `gamelist.xml`.
    - Instala `libkp_overlay.so` (validado ELF e seguro para boot/preload) em `/usr/local/lib/libkp_overlay.so` + `/etc/ld.so.preload` + `/etc/profile.d/kplayer-miniplayer.sh` e serviço persistente `kplayer-miniplayer.service` (com fallback em `/etc/rc.local`), mantendo o Mini-Player KPlayer nativo no console inteiro mesmo após reiniciar o R36S.
    - Coordena automaticamente com a interface principal do KPlayer via `/dev/shm/kplayer-main.lock` e sincroniza a playlist/tema ao sair.
    - Só pode ser desativado dentro do próprio **KPlayer → `SELECT → Opções → Mini-Player no Sistema Inteiro`**, removendo completamente a injeção e restaurando a música original do EmulationStation.
- **Preview Web Atualizada para v2.1.7 (`src/App.tsx`, `src/components/FileManagerScreen.tsx`, `src/components/OptionsMenu.tsx`, `src/components/GameTrainerOverlay.tsx`, `server.ts`):**
  - Escolha direta com/sem Mini-Player no Gerenciador de Arquivos, opção **`Mini-Player no Sistema Inteiro`** integrada a `/api/system-miniplayer` e demonstração interativa alternando entre **Port / Jogo** e **EmulationStation (Sistema Injetado)**.

## v2.1.6 — Mini-Player Visual KPlayer no Jogo (`L3 + R3`) & Fluxo Estável de Áudio em Jogos

- **Mini-Player no Jogo (`L3 + R3`) Redesenhado com a Identidade Visual do KPlayer (`source/kp_overlay_shared.h`):**
  - Visual fiel ao KPlayer: painel arredondado com gradiente escuro tingido pelo tema ativo, linha superior de destaque, emblema de disco de vinil **`K`**, cabeçalho **`K PLAYER · MINI-PLAYER`**, card arredondado **`TOCANDO AGORA`** com mini-equalizador animado e 5 cards de ação com borda e barra lateral de foco na cor do tema (`TOCAR / PAUSAR`, `PRÓXIMA MÚSICA/RÁDIO`, `VOLTAR MÚSICA/RÁDIO`, `VOLUME DO ÁUDIO`, `OCULTAR MENU`).
- **Fluxo Estável de Áudio em Jogos Restaurado (`source/kplayer.c`, `ports/KPlayer.sh`, `ports/kplayer/bg_audio.py`, `source/bg_miniplayer.h`):**
  - Ative em **`SELECT → Opções → Áudio em jogos (Teste prévio)`** e abra seus jogos ou scripts `.sh` diretamente pelo **Gerenciador de Arquivos (`Arquivos`)** com sua música ou rádio online tocando em segundo plano (`./kplayer --bg-audio` + `libkp_overlay.so` via código de saída `43`).
  - Ao fechar o jogo, o áudio em segundo plano encerra limpo e o KPlayer retorna automaticamente.
  - **Demonstração Interativa na Preview Web (`Demo Mini-Player (L3+R3)`):** Exibe o novo Mini-Player visual KPlayer diretamente sobre o jogo em execução com botões virtuais `L3`/`R3`.

## v2.1.5 — Mini-Player Flutuante (`L3 + R3`) & Preview Interativo

- **Novo Combo de Ativação (`L3 + R3`) e Menu em 5 Ações (`source/bg_miniplayer.h`, `source/kp_overlay.c`):**
  - Clique nos dois analógicos ao mesmo tempo (`leftstick` + `rightstick` via `SDL_GAMECONTROLLERCONFIG` ou `BTN_THUMBL` + `BTN_THUMBR` via `EVIOCGKEY`, além de `F8` no teclado) para abrir ou ocultar o Mini-Player sobre jogos KMS/DRM, OpenGL ES 2.0 ou SDL2 sem interferir nos controles da partida.
  - Navegação completa: **`↑`/`↓`** move o cursor entre as 5 ações, **`←`/`→`** ajusta o volume (`10%–100%`) ou troca faixa, **`B`/`START`** confirma, **`R2`/`L2`** troca de faixa instantaneamente de qualquer linha e **`A`** ou **`L3 + R3`** oculta o menu.
  - Demonstração interativa na Preview Web com botões virtuais `L3`/`R3`.

## v2.1.4 — Base Estável R36S: Mini-Player no Jogo (`SELECT + R2`), Áudio em Jogos & Leitor de PDF Compatível com PdfCraft R36S

- **Mini-Player no Jogo Aprimorado (`libkp_overlay.so` + `EVIOCGKEY`):**
  - **Overlay Real Sobre Jogos KMS/DRM, OpenGL ES 2.0 e SDL2 (`source/kp_overlay.c` → `ports/kplayer/libkp_overlay.so`):** Preload ultraleve sem dependências extras que intercepta `SDL_RenderPresent`, `SDL_GL_SwapWindow` e `eglSwapBuffers` com preservação completa de estado GLES2/SDL2 (com fallback automático para `/dev/fb0`).
  - **Controles R36S Imunes ao `gptokeyb` (`source/bg_miniplayer.h`):** Leitura direta do estado de hardware via `EVIOCGKEY`/`EVIOCGABS` + mapeamento exato por `SDL_GAMECONTROLLERCONFIG` e `EVIOCGBIT` (`odroidgo3_joypad` / `GO-Super Gamepad`), reconexão automática e debounce anti-repique.
  - **Fila Completa de Músicas (`source/kplayer.c`):** Carrega automaticamente todas as músicas da pasta e da biblioteca em cache para que `R2` (próxima), `L2` (anterior) e avanço automático funcionem em toda a playlist.
- **Leitor de PDF Compatível com `PdfCraft R36S` (`kaiaum01/PdfReader-R36s`):** Suporte nativo a `.pdf` no Gerenciador de Arquivos com protocolo `serve` JSON IPC (`pdfcraft-core.aarch64`), integração com `PdfCraft.sh`, PDFs com senha, zoom (`X`), páginas (`L1`/`R1`) e modo texto (`Y`).
- **Base Completa Mantida:** Músicas e Vídeos com `.LRC` e 10 visualizadores, Gerenciador de Arquivos completo (raiz `/`, 7-Zip oficial ARM64 com senha, Editor de Texto, execução `.sh`/ELF, playlists `.m3u8` e rádios), Rádio Online, IPTV, Notícias, Placar da Bola, Clima Open-Meteo, 14 Temas, Sons das Teclas e Auto-Update R36S.
