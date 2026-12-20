(function () {
  "use strict";

  const REPO_URL = "https://github.com/kaiaum01/KPlayer";
  const RAW_LATEST_URL = "https://raw.githubusercontent.com/kaiaum01/KPlayer/main/updates/latest.json";
  const RAW_HISTORY_URL = "https://raw.githubusercontent.com/kaiaum01/KPlayer/main/updates/history.json";

  const FALLBACK_LATEST = {
    version: "3.2.2",
    releaseTag: "v3.2.2",
    releasedAt: "2026-12-14T17:39:06Z",
    releasePageUrl: REPO_URL + "/releases/tag/v3.2.2",
    filename: "KPlayer-v3.2.2-R36S.zip",
    url: REPO_URL + "/releases/download/v3.2.2/KPlayer-v3.2.2-R36S.zip",
    sha256Url: REPO_URL + "/releases/download/v3.2.2/KPlayer-v3.2.2-R36S.zip.sha256",
    sha256: "47d2f529cc41506c54e56ac2023246c88953431251331cacb8f91153ab5e025b",
    sizeBytes: 70259495
  };

  const COMPLETE_NOTES_PT = {
    "3.2.2": [
      "Abra YouTube → Entrar no YouTube, leia o QR no celular e confirme o código com sua conta Google. O serviço de ativação já vem configurado.",
      "A biblioteca mostra playlists, curtidas e inscrições da conta conectada. Use START → Trocar de conta para mudar de usuário.",
      "O serviço do K Player processa códigos e tokens em trânsito apenas durante a ativação e a renovação; o console consulta a biblioteca diretamente no YouTube."
    ],
    "3.2.1": [
      "Configuração do login do YouTube (TV / código) direto pelo celular via Opções → Transferir via Wi-Fi no R36S, sem remover o cartão SD.",
      "Nova página logada exibindo avatar do canal, contadores, suas playlists, curtidas e inscrições interativas.",
      "Endpoints relay /device/code e /token para pareamento seguro do R36S sem segredos embutidos no pacote."
    ],
    "3.2.0": [
      "Biblioteca local completa com Recentes, Favoritos, Inscrições via RSS, buscas recentes e retomada automática de reprodução.",
      "Suporte ao JSON OAuth do tipo TV/installed do Google fora do controle de versão para manter credenciais privadas.",
      "Revisão geral do código e refinamentos visuais na interface do YouTube no R36S e na prévia web."
    ]
  };

  const COMPLETE_NOTES_EN = {
    "3.2.2": [
      "Open YouTube → Entrar no YouTube, scan the QR code on your phone and confirm with your Google account. The activation service comes preconfigured.",
      "The library shows playlists, likes and subscriptions for the connected account. Use START → Trocar de conta to switch users.",
      "The K Player activation service handles codes and tokens in transit only during sign-in and renewal; the console reads your library directly from YouTube."
    ],
    "3.2.1": [
      "Configure YouTube TV sign-in directly from your phone via Options → Transferir via Wi-Fi without removing the SD card.",
      "Signed-in YouTube page showing channel avatar, counters, playlists, liked items and interactive subscriptions.",
      "Relay endpoints /device/code and /token for R36S pairing without embedding client secrets in the package."
    ],
    "3.2.0": [
      "Full local library with Recents, Favorites, RSS Subscriptions, recent searches and automatic playback resume.",
      "Improved support for Google TV/installed OAuth JSON files kept outside git for private credentials.",
      "General code review and visual refinements on the R36S YouTube interface and web preview."
    ]
  };

  const FALLBACK_RELEASES = [
    { version: "3.2.2", releaseTag: "v3.2.2", releasedAt: "2026-12-14T17:39:06Z", notes: COMPLETE_NOTES_PT["3.2.2"] },
    { version: "3.2.1", releaseTag: "v3.2.1", releasedAt: "2026-12-14T13:50:17Z", notes: COMPLETE_NOTES_PT["3.2.1"] },
    { version: "3.2.0", releaseTag: "v3.2.0", releasedAt: "2026-12-14T13:12:12Z", notes: COMPLETE_NOTES_PT["3.2.0"] }
  ];

  const QR_SVG = '<svg viewBox="0 0 29 29" width="100%" height="100%" shape-rendering="crispEdges" aria-hidden="true">' +
    '<rect width="29" height="29" fill="#ffffff"/>' +
    '<path d="M1 1h7v7H1zM2 2v5h5V2zM3 3h3v3H3zM21 1h7v7h-7zM22 2v5h5V2zM23 3h3v3h-3zM1 21h7v7H1zM2 22v5h5v-5zM3 23h3v3H3zM10 2h2v2h-2zM14 2h3v2h-3zM10 6h4v2h-4zM16 6h2v2h-2zM2 10h3v2H2zM7 10h2v4H7zM11 10h4v2h-4zM17 10h3v2h-3zM22 10h2v3h-2zM26 10h2v4h-2zM3 14h2v3H3zM10 14h3v4h-3zM15 14h4v2h-4zM20 15h3v3h-3zM12 20h2v3h-2zM16 19h2v4h-2zM20 20h3v2h-3zM25 19h3v3h-3zM10 25h4v3h-4zM16 25h3v2h-3zM21 24h3v4h-3zM26 25h2v3h-2z" fill="#080a0d"/>' +
    '</svg>';

  const EXPLORER_DATA = {
    pt: {
      youtube: {
        title: "YouTube integrado ao player do console",
        desc: "Pesquise e assista diretamente no K Player com H.264 até 480p ou VP9 até 360p, áudio AAC/Opus e histórico local salvo no aparelho.",
        items: [
          "Login opcional via QR Code com acesso somente de leitura às suas playlists, curtidas e inscrições.",
          "Preferências próprias com qualidade, avanço automático, retomada aos 95% e SponsorBlock opcional.",
          "Diagnóstico exportável pelo Wi-Fi (KPlayer-YouTube.txt) caso algum vídeo falhe."
        ],
        hint: "Atalho: X alterna música e vídeo · Y busca · START abre ações do item"
      },
      music: {
        title: "Músicas com letras sincronizadas e vídeos locais",
        desc: "Reprodução fluida de MP3, FLAC, WAV e vídeos usando libVLC e FFmpeg em ARM64, com fila persistente e miniplayer no início.",
        items: [
          "Suporte a arquivos .lrc com destaque da linha atual, crossfade de até 3s e tags ReplayGain.",
          "Visualizador de espectro no tema Console Blade e capa oficial do K Player.",
          "Busca opcional de letras no LRCLIB e capas no MusicBrainz / Cover Art Archive."
        ],
        hint: "Atalho: ←/→ avançam 10 segundos · L1/R1 trocam faixa · X alterna painéis"
      },
      podcasts: {
        title: "Podcasts para ouvir sem Wi-Fi e rádios online",
        desc: "Catálogo com 18 programas em destaque, suporte a feeds RSS personalizados e gravação direta de trechos de rádio HTTP.",
        items: [
          "Baixe episódios diretamente no cartão SD para ouvir em viagens ou fora de casa.",
          "Player dedicado com capa grande, barra de progresso e saltos de ±10s e ±30s.",
          "Organize estações favoritas e adicione rádios próprias em radios_usuario/."
        ],
        hint: "Atalho: L2 abre Podcasts no Rádio · X baixa episódio · Y atualiza ou grava"
      },
      iptv: {
        title: "IPTV organizado com EPG e listas M3U",
        desc: "Canais separados em abas próprias para Saimo TV e IPTV-Org, além de suporte completo às suas listas M3U pessoais.",
        items: [
          "Consulta à programação atual quando o feed oferece guia EPG compatível.",
          "Suas listas em iptv_usuario/ permanecem intactas após cada atualização automática.",
          "Controle simples pelo direcional com prévia na mini tela do Console Blade."
        ],
        hint: "Atalho: ←/→ trocam categorias · B abre o canal · A retorna um nível"
      },
      wifi: {
        title: "Transferência Wi-Fi sem tirar o cartão SD",
        desc: "Envie músicas, vídeos, listas M3U ou PDFs direto pelo navegador do celular ou computador usando QR Code e PIN temporário.",
        items: [
          "Gerenciador de arquivos completo no console com extração de compactados, editor de texto e leitor de PDF.",
          "Banners dinâmicos na tela inicial que mudam conforme o clima e horário do dia.",
          "Proteção automática que bloqueia o acesso remoto a arquivos privados de credenciais."
        ],
        hint: "Atalho: Abra Transferir via Wi-Fi no início e confirme o PIN exibido na tela"
      }
    },
    en: {
      youtube: {
        title: "YouTube built straight into the player",
        desc: "Search and play directly in K Player with H.264 up to 480p or VP9 up to 360p, AAC/Opus audio and local history stored on the device.",
        items: [
          "Optional QR code sign-in with read-only access to your playlists, likes and subscriptions.",
          "Dedicated options for quality, auto-advance, 95% resume tracking and optional SponsorBlock.",
          "Exportable diagnostics over Wi-Fi (KPlayer-YouTube.txt) when troubleshooting streams."
        ],
        hint: "Shortcut: X switches music/video · Y searches · START opens item actions"
      },
      music: {
        title: "Local music with synced lyrics and video playback",
        desc: "Smooth MP3, FLAC, WAV and video playback powered by libVLC and FFmpeg on ARM64, with persistent queues and a home mini-player.",
        items: [
          "Supports .lrc synced lyrics, up to 3s crossfade and ReplayGain loudness tags.",
          "Clean Console Blade spectrum visualizer and official K Player artwork.",
          "Optional lyrics lookup via LRCLIB and covers via MusicBrainz / Cover Art Archive."
        ],
        hint: "Shortcut: ←/→ seek 10 seconds · L1/R1 change track · X switches panes"
      },
      podcasts: {
        title: "Offline podcasts and live internet radio",
        desc: "Start with 18 featured shows, subscribe via custom RSS feeds and record clips from direct HTTP radio streams.",
        items: [
          "Download episodes straight to your SD card for listening away from Wi-Fi.",
          "Full-screen episode player with large artwork, progress bar and ±10s / ±30s jumps.",
          "Save favorite stations and drop custom playlists in radios_usuario/."
        ],
        hint: "Shortcut: L2 opens Podcasts from Radio · X downloads · Y refreshes or records"
      },
      iptv: {
        title: "Organized IPTV with EPG and custom M3U lists",
        desc: "Dedicated tabs for Saimo TV and IPTV-Org plus full support for your own personal M3U playlists.",
        items: [
          "Displays program guide info when an EPG source is available.",
          "User playlists in iptv_usuario/ stay untouched across automatic updates.",
          "Fast D-pad browsing paired with the Console Blade live mini preview."
        ],
        hint: "Shortcut: ←/→ switch categories · B opens channel · A goes back"
      },
      wifi: {
        title: "Wi-Fi file transfer without pulling the SD card",
        desc: "Upload music, videos, M3U playlists or PDFs from your phone or computer browser using the console QR code and PIN.",
        items: [
          "Built-in file manager with archive extraction, text editor and PDF reader.",
          "Dynamic home screen banners that adapt to weather conditions and time of day.",
          "Private credential files are blocked automatically from remote Wi-Fi access."
        ],
        hint: "Shortcut: Open Wi-Fi Transfer from Home and confirm the on-screen PIN"
      }
    }
  };

  const I18N = {
    pt: {
      pageTitle: "K Player — Central de mídia nativa para R36S",
      skip: "Ir para o conteúdo principal",
      "nav.features": "Recursos",
      "nav.install": "Instalação",
      "nav.controls": "Controles",
      "nav.releases": "Novidades",
      "nav.cta": "Baixar R36S",
      "hero.kicker": "Central de mídia nativa para R36S",
      "hero.title": "Música, vídeo, rádio, IPTV e YouTube no seu portátil",
      "hero.subtitle": "Desenvolvido em C, SDL2 e libVLC para ARM64. Roda direto no dArkOS e no Arch R com interface Console Blade, controle completo pelos botões físicos e atualização automática verificada por SHA-256.",
      "hero.secondary": "Ver código no GitHub",
      "hero.meta1": "dArkOS e Arch R",
      "hero.artCaption": "Artes oficiais e prévia fiel da interface Console Blade 640×480 que roda no seu R36S.",
      "screen.home": "Início",
      "screen.music": "Música",
      "mock.ytSearch": "Buscar vídeos ou músicas...",
      "features.title": "Tudo o que o R36S precisa fora dos jogos",
      "features.lead": "Uma única instalação reúne reprodutores locais, streaming, podcasts offline e ferramentas de gerenciamento direto no console.",
      "bento.yt.title": "YouTube nativo com login por QR Code",
      "bento.yt.desc": "Reprodução na própria janela SDL2 com FFmpeg e yt-dlp ARM64 integrados, sem precisar do PilasTube. Leia o QR no celular para conectar sua conta e acessar playlists, curtidas e inscrições, ou assista vídeos públicos sem login.",
      "bento.music.title": "Músicas e vídeos locais",
      "bento.music.desc": "Toque MP3, FLAC, WAV e vídeos com letras sincronizadas .lrc, fila organizada, visualizador e retomada pelo miniplayer.",
      "bento.podcasts.title": "Podcasts e rádio online",
      "bento.podcasts.desc": "Explore 18 podcasts em destaque, adicione feeds RSS, baixe episódios para ouvir sem Wi-Fi e grave trechos de rádios ao vivo.",
      "bento.iptv.title": "IPTV com EPG e listas M3U próprias",
      "bento.iptv.desc": "Abas separadas para Saimo TV e IPTV-Org, programação EPG quando disponível e suporte completo às suas próprias listas M3U preservadas em cada atualização.",
      "bento.files.title": "Arquivos e Transferir via Wi-Fi",
      "bento.files.desc": "Gerencie os cartões SD pelo navegador com QR Code e PIN, envie múltiplos arquivos, extraia compactados, edite texto e leia PDFs.",
      "bento.home.title": "Console Blade, clima, notícias e Placar da Bola",
      "bento.home.desc": "Tela inicial limpa com alto contraste para 640×480, banners dinâmicos conforme o clima e horário, resultados de futebol, manchetes e miniplayer integrado.",
      "explorer.title": "Explore cada tela antes de instalar",
      "explorer.lead": "Escolha um módulo abaixo para visualizar a tela do K Player, recursos offline e atalhos rápidos no R36S.",
      "tab.music": "Música e Vídeo",
      "tab.podcasts": "Podcasts e Rádio",
      "tab.wifi": "Wi-Fi e Arquivos",
      "download.title": "Baixar para R36S",
      "download.lead": "Esta página consulta automaticamente o manifesto oficial do repositório no GitHub para sempre apontar para a release estável mais recente.",
      "download.btnZip": "Baixar pacote ZIP",
      "download.btnSha": "Arquivo .sha256",
      "download.note": "Baixe sempre o arquivo KPlayer-vX.Y.Z-R36S.zip. O ZIP de código-fonte gerado pelo GitHub serve apenas para compilação.",
      "integrity.title": "Verificação SHA-256",
      "integrity.desc": "O mesmo hash usado pelo atualizador interno do R36S para validar o pacote antes da instalação.",
      "integrity.cmdLabel": "Conferir no terminal",
      "integrity.preserved": "Ao atualizar pelo console, o K Player preserva suas pastas iptv_usuario/, radios_usuario/, midias/, configurações, favoritos, histórico e retomadas.",
      "btn.copy": "Copiar",
      "btn.copied": "Copiado",
      "install.title": "Como instalar no R36S",
      "install.lead": "Três passos rápidos para colocar o K Player na lista de Ports do seu sistema, seja em dArkOS ou Arch R.",
      "step1.title": "Baixe o ZIP estável para R36S",
      "step1.body": "Use o botão de download acima para obter o pacote ARM64 já compilado com o binário, scripts e bibliotecas necessárias.",
      "step2.title": "Extraia KPlayer.sh e kplayer/ lado a lado",
      "step2.body": "Copie ambos para o diretório ports/ correspondente ao seu firmware ou cartão SD. Mantenha o nome original do lançador KPlayer.sh.",
      "step3.title": "Abra em Ports → KPlayer",
      "step3.body": "Se necessário, atualize a lista de jogos no EmulationStation. Se o port retornar ao menu, consulte ports/kplayer/log.txt.",
      "table.fw": "Firmware ou cartão",
      "table.dir": "Pasta de instalação",
      "fw.darkos1": "dArkOS, cartão principal",
      "fw.darkos2": "dArkOS, segundo cartão",
      "ota.title": "Atualização automática pelo console",
      "ota.body": "Depois da primeira instalação, conecte o R36S ao Wi-Fi e acesse SELECT → Verificar atualizações → Baixar e atualizar. O processo valida o SHA-256 antes de substituir os arquivos e reinicia o aplicativo automaticamente.",
      "controls.title": "Controles no R36S",
      "controls.lead": "Mapeamento padrão dos botões físicos. Você pode inverter A e B em Início → Opções → Trocar A e B.",
      "ctrl.colScreen": "Tela",
      "ctrl.colKeys": "Comandos principais",
      "ctrl.home": "Início",
      "ctrl.music": "Música",
      "ctrl.video": "Vídeo",
      "ctrl.radio": "Rádio e Podcasts",
      "ctrl.files": "Arquivos",
      "ctrl.system": "Sistema",
      "ctrl.homeDesc": "<span class=\"keycap\">B</span> abre o atalho, avança o banner ou abre o player ativo. <span class=\"keycap\">X</span> abre Clima.",
      "ctrl.ytDesc": "<span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> trocam abas. <span class=\"keycap\">X</span> alterna música e vídeo. <span class=\"keycap\">Y</span> busca ou troca seção. <span class=\"keycap\">START</span> abre ações e preferências.",
      "ctrl.musicDesc": "<span class=\"keycap\">X</span> alterna painéis. <span class=\"keycap\">B</span> toca ou pausa. <span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> avançam 10s. <span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> trocam faixa.",
      "ctrl.videoDesc": "<span class=\"keycap\">B</span> pausa ou retoma. <span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> avançam 10s. <span class=\"keycap\">SELECT</span> abre velocidade e proporção.",
      "ctrl.radioDesc": "<span class=\"keycap\">B</span> sintoniza ou reproduz. <span class=\"keycap\">X</span> favorita ou baixa episódio. <span class=\"keycap\">L2</span> abre Podcasts a partir do Rádio. <span class=\"keycap\">Y</span> atualiza ou grava.",
      "ctrl.iptvDesc": "<span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> alternam categorias. <span class=\"keycap\">B</span> abre o canal. <span class=\"keycap\">A</span> retorna um nível.",
      "ctrl.filesDesc": "<span class=\"keycap\">B</span> abre. <span class=\"keycap\">X</span> mostra ações. <span class=\"keycap\">Y</span> seleciona. No PDF, <span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> mudam a página. No editor, <span class=\"keycap\">START</span> salva.",
      "ctrl.systemDesc": "<span class=\"keycap\">A</span> volta. <span class=\"keycap\">SELECT</span> abre opções da tela e atualização. <span class=\"keycap\">START</span> pausa ou retoma mídia ativa.",
      "ctrl.note": "Use os botões físicos de volume do console. No modo de miniplayer sobre ports compatíveis, L3 + R3 mostra ou oculta o painel.",
      "releases.title": "Últimas versões",
      "releases.lead": "Histórico das releases estáveis publicadas no GitHub para R36S.",
      "releases.all": "Ver todas as releases no GitHub",
      "releases.changelog": "Abrir CHANGELOG.md",
      "footer.desc": "Central de mídia de código aberto para R36S (dArkOS e Arch R). Reproduz arquivos locais e transmissões de serviços externos, sujeitas à disponibilidade de cada fonte.",
      "footer.ytDocs": "Guia YouTube",
      "footer.mediaDocs": "Pastas e mídias",
      "footer.thirdParty": "Terceiros",
      "footer.license": "Licença GPL",
      "footer.copy": "K Player · Projeto aberto para R36S"
    },
    en: {
      pageTitle: "K Player — Native media center for R36S",
      skip: "Skip to main content",
      "nav.features": "Features",
      "nav.install": "Install",
      "nav.controls": "Controls",
      "nav.releases": "Releases",
      "nav.cta": "Download R36S",
      "hero.kicker": "Native media center for R36S",
      "hero.title": "Music, video, radio, IPTV and YouTube on your handheld",
      "hero.subtitle": "Built in C, SDL2 and libVLC for ARM64. Runs natively on dArkOS and Arch R with the Console Blade interface, full physical button navigation and SHA-256 verified auto-updates.",
      "hero.secondary": "View source on GitHub",
      "hero.meta1": "dArkOS & Arch R",
      "hero.artCaption": "Official artwork and faithful Console Blade 640×480 interface preview from K Player on R36S.",
      "screen.home": "Home",
      "screen.music": "Music",
      "mock.ytSearch": "Search videos or music...",
      "features.title": "Everything the R36S needs beyond games",
      "features.lead": "A single install brings local players, streaming, offline podcasts and SD card tools directly to the handheld.",
      "bento.yt.title": "Native YouTube with QR code sign-in",
      "bento.yt.desc": "Plays inside the SDL2 window via bundled FFmpeg and ARM64 yt-dlp with no PilasTube required. Scan the QR code on your phone to access playlists, likes and subscriptions, or watch public videos signed out.",
      "bento.music.title": "Local music & video",
      "bento.music.desc": "Play MP3, FLAC, WAV and videos with synced .lrc lyrics, persistent queues, visualizer and home mini-player resume.",
      "bento.podcasts.title": "Podcasts & internet radio",
      "bento.podcasts.desc": "Browse 18 featured podcasts, add RSS feeds, download episodes for offline listening and record live radio clips.",
      "bento.iptv.title": "IPTV with EPG and custom M3U lists",
      "bento.iptv.desc": "Separate tabs for Saimo TV and IPTV-Org, EPG schedule info when provided and full support for personal M3U playlists preserved on update.",
      "bento.files.title": "Files & Wi-Fi transfer",
      "bento.files.desc": "Manage SD cards from your browser with QR code and PIN, upload multiple files, extract archives, edit text and read PDFs.",
      "bento.home.title": "Console Blade, weather, news & live football",
      "bento.home.desc": "High-contrast 640×480 home screen with dynamic weather and time banners, match scores, headlines and an integrated mini-player.",
      "explorer.title": "Preview each screen before installing",
      "explorer.lead": "Select a module below to preview the K Player screen, offline features and quick R36S shortcuts.",
      "tab.music": "Music & Video",
      "tab.podcasts": "Podcasts & Radio",
      "tab.wifi": "Wi-Fi & Files",
      "download.title": "Download for R36S",
      "download.lead": "This page automatically checks the official GitHub manifest so it always links to the latest stable release.",
      "download.btnZip": "Download ZIP package",
      "download.btnSha": ".sha256 file",
      "download.note": "Always download KPlayer-vX.Y.Z-R36S.zip. GitHub's auto-generated source code archive is for building from source.",
      "integrity.title": "SHA-256 verification",
      "integrity.desc": "The same checksum verified by the R36S built-in updater before installing.",
      "integrity.cmdLabel": "Verify in terminal",
      "integrity.preserved": "When updating on the console, K Player keeps iptv_usuario/, radios_usuario/, midias/, settings, favorites, history and resume data.",
      "btn.copy": "Copy",
      "btn.copied": "Copied",
      "install.title": "How to install on R36S",
      "install.lead": "Three quick steps to add K Player under Ports on dArkOS or Arch R.",
      "step1.title": "Download the stable R36S ZIP",
      "step1.body": "Use the download button above to get the prebuilt ARM64 package with the binary, launcher script and required libraries.",
      "step2.title": "Extract KPlayer.sh and kplayer/ side by side",
      "step2.body": "Copy both into the ports/ folder for your firmware or SD card. Keep the KPlayer.sh launcher filename unchanged.",
      "step3.title": "Open Ports → KPlayer",
      "step3.body": "Refresh the EmulationStation game list if needed. If it returns to the menu, check ports/kplayer/log.txt.",
      "table.fw": "Firmware or SD slot",
      "table.dir": "Install directory",
      "fw.darkos1": "dArkOS, primary card",
      "fw.darkos2": "dArkOS, second card",
      "ota.title": "Over-the-air updates on console",
      "ota.body": "After the first install, connect to Wi-Fi and open SELECT → Verificar atualizações → Baixar e atualizar. The updater verifies SHA-256 before replacing files and restarts the app.",
      "controls.title": "R36S controls",
      "controls.lead": "Default physical button mapping. Swap A and B anytime in Home → Settings → Swap A and B.",
      "ctrl.colScreen": "Screen",
      "ctrl.colKeys": "Main controls",
      "ctrl.home": "Home",
      "ctrl.music": "Music",
      "ctrl.video": "Video",
      "ctrl.radio": "Radio & Podcasts",
      "ctrl.files": "Files",
      "ctrl.system": "System",
      "ctrl.homeDesc": "<span class=\"keycap\">B</span> opens the tile, advances the banner or jumps to the active player. <span class=\"keycap\">X</span> opens Weather.",
      "ctrl.ytDesc": "<span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> switch tabs. <span class=\"keycap\">X</span> toggles music/video. <span class=\"keycap\">Y</span> searches or cycles sections. <span class=\"keycap\">START</span> opens actions & settings.",
      "ctrl.musicDesc": "<span class=\"keycap\">X</span> switches panes. <span class=\"keycap\">B</span> plays or pauses. <span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> seek 10s. <span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> change track.",
      "ctrl.videoDesc": "<span class=\"keycap\">B</span> toggles pause. <span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> seek 10s. <span class=\"keycap\">SELECT</span> opens speed & aspect ratio.",
      "ctrl.radioDesc": "<span class=\"keycap\">B</span> tunes or plays. <span class=\"keycap\">X</span> favorites or downloads episode. <span class=\"keycap\">L2</span> opens Podcasts from Radio. <span class=\"keycap\">Y</span> refreshes or records.",
      "ctrl.iptvDesc": "<span class=\"keycap\">←</span>/<span class=\"keycap\">→</span> switch categories. <span class=\"keycap\">B</span> opens channel. <span class=\"keycap\">A</span> goes back one level.",
      "ctrl.filesDesc": "<span class=\"keycap\">B</span> opens. <span class=\"keycap\">X</span> shows actions. <span class=\"keycap\">Y</span> toggles selection. On PDF, <span class=\"keycap\">L1</span>/<span class=\"keycap\">R1</span> turn pages. In editor, <span class=\"keycap\">START</span> saves.",
      "ctrl.systemDesc": "<span class=\"keycap\">A</span> goes back. <span class=\"keycap\">SELECT</span> opens screen options & updater. <span class=\"keycap\">START</span> toggles active media.",
      "ctrl.note": "Use the console hardware volume buttons. In compatible port mini-player mode, press L3 + R3 to toggle the overlay.",
      "releases.title": "Recent releases",
      "releases.lead": "History of stable R36S releases published on GitHub.",
      "releases.all": "View all releases on GitHub",
      "releases.changelog": "Open CHANGELOG.md",
      "footer.desc": "Open-source media center for R36S (dArkOS and Arch R). Plays local files and external streams subject to each source's availability.",
      "footer.ytDocs": "YouTube guide",
      "footer.mediaDocs": "Media folders",
      "footer.thirdParty": "Third-party notices",
      "footer.license": "GPL License",
      "footer.copy": "K Player · Open project for R36S"
    }
  };

  let currentLang = loadPreferredLang();
  let currentHeroScreen = "home";
  let currentTab = "youtube";
  let currentLatest = FALLBACK_LATEST;
  let currentReleases = FALLBACK_RELEASES;

  function renderKpTopbar(tag) {
    return '<div class="kp-topbar">' +
      '<div class="kp-topbar-left">' +
        '<img src="./assets/kplayer-icon.png" alt="K Player" referrerpolicy="no-referrer">' +
        '<span>KPLAYER</span>' +
      '</div>' +
      '<div class="kp-topbar-right">' +
        '<span class="kp-ver-tag">' + tag + '</span>' +
        '<span>Wi-Fi</span>' +
        '<span>84%</span>' +
        '<span>21:40</span>' +
      '</div>' +
    '</div>';
  }

  function buildConsoleScreenHtml(kind, lang, tag) {
    const isEn = lang === "en";

    if (kind === "home") {
      const tiles = isEn
        ? [
            { n: "Music", s: "FLAC · .LRC", f: true },
            { n: "Videos", s: "MP4 · MKV", f: false },
            { n: "Radio", s: "Live FM", f: false },
            { n: "Podcasts", s: "18 shows", f: false },
            { n: "IPTV", s: "Saimo · Org", f: false },
            { n: "YouTube", s: "QR · 480p", f: false },
            { n: "Files", s: "PDF · Edit", f: false },
            { n: "Wi-Fi", s: "QR · PIN", f: false }
          ]
        : [
            { n: "Músicas", s: "FLAC · .LRC", f: true },
            { n: "Vídeos", s: "MP4 · MKV", f: false },
            { n: "Rádio", s: "Ao vivo", f: false },
            { n: "Podcasts", s: "18 programas", f: false },
            { n: "IPTV", s: "Saimo · Org", f: false },
            { n: "YouTube", s: "QR · 480p", f: false },
            { n: "Arquivos", s: "PDF · Editor", f: false },
            { n: "Wi-Fi", s: "QR · PIN", f: false }
          ];

      return renderKpTopbar(tag) +
        '<div class="kp-screen-body">' +
          '<div class="kp-blade-banner">' +
            '<img src="./assets/weather-sunset.jpg" alt="" referrerpolicy="no-referrer">' +
            '<div class="kp-blade-banner-text">' +
              '<div>' +
                '<div class="kp-banner-title">' + (isEn ? "Good evening · K Player" : "Boa noite · K Player") + '</div>' +
                '<div class="kp-banner-sub">' + (isEn ? "Console Blade · Dynamic weather & news" : "Console Blade · Clima e manchetes dinâmicas") + '</div>' +
              '</div>' +
              '<div class="kp-banner-temp">24°C</div>' +
            '</div>' +
          '</div>' +
          '<div class="kp-blade-grid">' +
            tiles.map(function (t) {
              return '<div class="kp-tile' + (t.f ? ' is-focused' : '') + '">' +
                '<div class="kp-tile-name">' + t.n + '</div>' +
                '<div class="kp-tile-sub">' + t.s + '</div>' +
              '</div>';
            }).join("") +
          '</div>' +
          '<div class="kp-miniplayer">' +
            '<div class="kp-miniplayer-left">' +
              '<img src="./assets/kplayer-icon.png" alt="K Player" referrerpolicy="no-referrer">' +
              '<div style="min-width:0">' +
                '<div class="kp-mini-title">' + (isEn ? "Now playing · Local Queue" : "Tocando agora · Fila local") + '</div>' +
              '</div>' +
            '</div>' +
            '<span class="kp-mini-sub">FLAC · 02:14</span>' +
          '</div>' +
        '</div>';
    }

    if (kind === "youtube") {
      return renderKpTopbar(tag) +
        '<div class="kp-screen-body">' +
          '<div class="kp-yt-banner-row">' +
            '<img class="kp-yt-banner-img" src="./assets/kplayer-youtube-banner.png" alt="K Player YouTube" referrerpolicy="no-referrer">' +
            '<div class="kp-yt-search">' + (isEn ? "Search YouTube..." : "Buscar no YouTube...") + '</div>' +
          '</div>' +
          '<div class="kp-yt-tabs">' +
            '<span class="kp-yt-tab is-active">' + (isEn ? "Home" : "Início") + '</span>' +
            '<span class="kp-yt-tab">' + (isEn ? "Library" : "Biblioteca") + '</span>' +
            '<span class="kp-yt-tab">' + (isEn ? "Sign in QR" : "Entrar QR") + '</span>' +
          '</div>' +
          '<div class="kp-yt-grid">' +
            '<div class="kp-yt-card is-focused">' +
              '<div class="kp-yt-thumb"><img src="./assets/kplayer-fanart.jpg" alt="" referrerpolicy="no-referrer"><span class="kp-yt-dur">04:12</span></div>' +
              '<div class="kp-yt-meta"><div class="kp-yt-card-title">' + (isEn ? "Your playlists" : "Suas playlists") + '</div><div class="kp-yt-card-ch">YouTube Account</div></div>' +
            '</div>' +
            '<div class="kp-yt-card">' +
              '<div class="kp-yt-thumb"><img src="./assets/kplayer-thumb.jpg" alt="" referrerpolicy="no-referrer"><span class="kp-yt-dur">11:08</span></div>' +
              '<div class="kp-yt-meta"><div class="kp-yt-card-title">' + (isEn ? "Liked videos" : "Curtidas") + '</div><div class="kp-yt-card-ch">H.264 · 480p</div></div>' +
            '</div>' +
            '<div class="kp-yt-card">' +
              '<div class="kp-yt-thumb"><img src="./assets/weather-sunset.jpg" alt="" referrerpolicy="no-referrer"><span class="kp-yt-dur">08:45</span></div>' +
              '<div class="kp-yt-meta"><div class="kp-yt-card-title">' + (isEn ? "Subscriptions" : "Inscrições") + '</div><div class="kp-yt-card-ch">RSS · Local</div></div>' +
            '</div>' +
          '</div>' +
          '<div class="kp-yt-foot">' +
            '<span>' + (isEn ? "X Music/Video · Y Search" : "X Música/Vídeo · Y Buscar") + '</span>' +
            '<span>' + (isEn ? "SELECT YouTube Options" : "SELECT Opções do YouTube") + '</span>' +
          '</div>' +
        '</div>';
    }

    if (kind === "music") {
      const bars = [35, 65, 92, 54, 78, 100, 60, 42, 85, 70, 48, 88, 62, 38, 76, 52];
      return renderKpTopbar(tag) +
        '<div class="kp-screen-body">' +
          '<div class="kp-music-layout">' +
            '<div class="kp-vinyl-wrap">' +
              '<img src="./assets/kplayer-icon.png" alt="Capa oficial K Player" referrerpolicy="no-referrer">' +
            '</div>' +
            '<div class="kp-track-info">' +
              '<h4>K Player · R36S Audio</h4>' +
              '<p>FLAC · 44.1 kHz · ReplayGain</p>' +
              '<div class="kp-lyrics">' +
                '<span>' + (isEn ? "Previous lyric line" : "Linha anterior da letra") + '</span>' +
                '<span class="is-current">' + (isEn ? "Synced .lrc line highlighted" : "Letra .lrc sincronizada") + '</span>' +
                '<span>' + (isEn ? "Next lyric line" : "Próxima linha sincronizada") + '</span>' +
              '</div>' +
              '<div class="kp-eq">' + bars.map(function (h) { return '<span style="height:' + h + '%"></span>'; }).join("") + '</div>' +
              '<div class="kp-progress"><span></span></div>' +
              '<div class="kp-time-row"><span>02:14</span><span>03:52</span></div>' +
            '</div>' +
          '</div>' +
        '</div>';
    }

    if (kind === "podcasts") {
      return renderKpTopbar(tag) +
        '<div class="kp-screen-body">' +
          '<div class="mini-tabs">' +
            '<span class="mini-tab is-active">Podcasts (18)</span>' +
            '<span class="mini-tab">' + (isEn ? "Downloaded" : "Baixados") + '</span>' +
            '<span class="mini-tab">' + (isEn ? "Radio" : "Rádio") + '</span>' +
          '</div>' +
          '<div class="mini-list" style="flex:1;justify-content:center;">' +
            '<div class="mini-list-row is-active"><span>' + (isEn ? "Featured Portuguese & BR shows" : "18 programas em destaque") + '</span><span class="sub">RSS</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "Offline SD card episodes" : "Episódios salvos para ouvir offline") + '</span><span class="sub">MP3</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "Skip ±10s / ±30s controls" : "Saltos rápidos de ±10s e ±30s") + '</span><span class="sub">L1 / R1</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "HTTP radio clip recording" : "Gravação de rádios ao vivo") + '</span><span class="sub">Y</span></div>' +
          '</div>' +
          '<div class="kp-yt-foot"><span>' + (isEn ? "B Play · X Download" : "B Tocar · X Baixar") + '</span><span>L2 Podcasts</span></div>' +
        '</div>';
    }

    if (kind === "iptv") {
      return renderKpTopbar(tag) +
        '<div class="kp-screen-body">' +
          '<div class="mini-tabs">' +
            '<span class="mini-tab is-active">Saimo TV</span>' +
            '<span class="mini-tab">IPTV-Org</span>' +
            '<span class="mini-tab">iptv_usuario/</span>' +
          '</div>' +
          '<div class="mini-epg-grid" style="flex:1;align-content:center;">' +
            '<div class="mini-list-row is-active"><span>' + (isEn ? "Live TV channels" : "Canais ao vivo") + '</span><span class="sub">HLS</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "EPG program schedule" : "Guia EPG") + '</span><span class="sub">Now</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "Custom M3U playlists" : "Listas M3U próprias") + '</span><span class="sub">Saved</span></div>' +
            '<div class="mini-list-row"><span>' + (isEn ? "Mini preview player" : "Mini tela no início") + '</span><span class="sub">libVLC</span></div>' +
          '</div>' +
          '<div class="kp-yt-foot"><span>' + (isEn ? "←/→ Categories" : "←/→ Categorias") + '</span><span>B Open · A Back</span></div>' +
        '</div>';
    }

    // wifi
    return renderKpTopbar(tag) +
      '<div class="kp-screen-body">' +
        '<div class="kp-wifi-layout">' +
          '<div class="kp-qr-box">' + QR_SVG + '</div>' +
          '<div class="kp-wifi-info">' +
            '<h4>' + (isEn ? "Wi-Fi File Transfer" : "Transferir via Wi-Fi") + '</h4>' +
            '<div class="kp-wifi-url">http://192.168.0.25:8080</div>' +
            '<div class="kp-wifi-pin">PIN 4829</div>' +
            '<p class="kp-wifi-note">' + (isEn
              ? "Scan the QR code on your phone to browse SD cards, upload media, M3U lists or export YouTube diagnostics."
              : "Leia o QR no celular para gerenciar os cartões SD, enviar mídias, listas M3U ou baixar o diagnóstico do YouTube.") + '</p>' +
          '</div>' +
        '</div>' +
        '<div class="kp-yt-foot"><span>/roms/ports/kplayer/</span><span>' + (isEn ? "Private files protected" : "Credenciais protegidas") + '</span></div>' +
      '</div>';
  }

  function renderHeroScreen(kind) {
    currentHeroScreen = kind;
    document.querySelectorAll("[data-hero-screen]").forEach(function (btn) {
      const active = btn.getAttribute("data-hero-screen") === kind;
      btn.classList.toggle("is-active", active);
      btn.setAttribute("aria-selected", active ? "true" : "false");
    });
    const host = document.getElementById("heroConsoleScreen");
    if (host) {
      const tag = "v" + String(currentLatest.version || FALLBACK_LATEST.version);
      host.innerHTML = buildConsoleScreenHtml(kind, currentLang, tag);
    }
  }

  function loadPreferredLang() {
    try {
      const saved = window.localStorage.getItem("kplayer_site_lang");
      if (saved === "pt" || saved === "en") return saved;
    } catch (_) {
      // Ignore storage errors
    }
    return "pt";
  }

  function savePreferredLang(lang) {
    try {
      window.localStorage.setItem("kplayer_site_lang", lang);
    } catch (_) {
      // Ignore storage errors
    }
  }

  function isSafeGitHubUrl(raw) {
    if (typeof raw !== "string") return false;
    try {
      const parsed = new URL(raw);
      return parsed.protocol === "https:" &&
        parsed.hostname === "github.com" &&
        parsed.pathname.startsWith("/kaiaum01/KPlayer/");
    } catch (_) {
      return false;
    }
  }

  function formatDate(iso, lang) {
    const date = new Date(iso);
    if (Number.isNaN(date.getTime())) return iso || "";
    try {
      return new Intl.DateTimeFormat(lang === "en" ? "en-US" : "pt-BR", {
        day: "numeric",
        month: "short",
        year: "numeric"
      }).format(date).replace(/\.$/, "");
    } catch (_) {
      return String(iso).slice(0, 10);
    }
  }

  function formatMB(bytes, lang) {
    const mb = bytes / (1024 * 1024);
    if (!Number.isFinite(mb) || mb <= 0) return "";
    const formatted = lang === "en" ? mb.toFixed(1) : mb.toFixed(1).replace(".", ",");
    return formatted + " MB";
  }

  function formatBytesExact(bytes, lang) {
    if (!Number.isFinite(bytes) || bytes <= 0) return "";
    return new Intl.NumberFormat(lang === "en" ? "en-US" : "pt-BR").format(bytes) + " bytes";
  }

  function announce(msg) {
    const el = document.getElementById("liveAnnouncer");
    if (el) el.textContent = msg;
  }

  function renderLatest(data) {
    const version = String(data.version || FALLBACK_LATEST.version);
    const tag = String(data.releaseTag || ("v" + version));
    const filename = String(data.filename || ("KPlayer-" + tag + "-R36S.zip"));
    const zipUrl = isSafeGitHubUrl(data.url) ? data.url : FALLBACK_LATEST.url;
    const shaUrl = isSafeGitHubUrl(data.sha256Url) ? data.sha256Url : FALLBACK_LATEST.sha256Url;
    const sha = typeof data.sha256 === "string" && /^[a-f0-9]{64}$/i.test(data.sha256)
      ? data.sha256.toLowerCase()
      : FALLBACK_LATEST.sha256;
    const sizeBytes = Number(data.sizeBytes) || FALLBACK_LATEST.sizeBytes;
    const sizeShort = formatMB(sizeBytes, currentLang);
    const sizeFull = sizeShort + " (" + formatBytesExact(sizeBytes, currentLang) + ")";
    const dateLabel = formatDate(data.releasedAt, currentLang);

    const heroBtn = document.getElementById("heroDownloadBtn");
    const heroLabel = document.getElementById("heroDownloadLabel");
    const heroSize = document.getElementById("heroSizeMeta");
    const heroLine = document.getElementById("heroReleaseLine");
    const dlStatus = document.getElementById("dlStatusLine");
    const dlFilename = document.getElementById("dlFilename");
    const dlDate = document.getElementById("dlDate");
    const dlSize = document.getElementById("dlSize");
    const dlZipBtn = document.getElementById("dlZipBtn");
    const dlShaBtn = document.getElementById("dlShaBtn");
    const shaValue = document.getElementById("shaValue");
    const shaCmd = document.getElementById("shaCmd");

    if (heroBtn) heroBtn.href = zipUrl;
    if (heroLabel) {
      heroLabel.textContent = (currentLang === "en" ? "Download K Player " : "Baixar K Player ") + tag;
    }
    if (heroSize) heroSize.textContent = sizeShort;
    if (heroLine) {
      heroLine.textContent = currentLang === "en"
        ? "Latest published release: " + tag + " (" + dateLabel + ") · Ready to extract into ports/"
        : "Release estável publicada: " + tag + " (" + dateLabel + ") · Pacote pronto para extrair em ports/";
    }
    if (dlStatus) {
      dlStatus.textContent = (currentLang === "en" ? "Official stable release · " : "Release estável oficial · ") + tag;
    }
    if (dlFilename) dlFilename.textContent = filename;
    if (dlDate) {
      dlDate.textContent = (currentLang === "en" ? "Released " : "Publicado em ") + dateLabel;
    }
    if (dlSize) dlSize.textContent = sizeFull;
    if (dlZipBtn) dlZipBtn.href = zipUrl;
    if (dlShaBtn) dlShaBtn.href = shaUrl;
    if (shaValue) shaValue.textContent = sha;
    if (shaCmd) shaCmd.textContent = "sha256sum -c " + filename + ".sha256";

    renderHeroScreen(currentHeroScreen);
    renderExplorer(currentTab);
  }

  function resolveNotes(entry) {
    const version = String(entry.version || "");
    if (currentLang === "en" && COMPLETE_NOTES_EN[version]) {
      return COMPLETE_NOTES_EN[version];
    }
    if (currentLang === "pt" && COMPLETE_NOTES_PT[version]) {
      return COMPLETE_NOTES_PT[version];
    }
    const raw = Array.isArray(entry.notes) ? entry.notes : [];
    return raw
      .filter(function (line) { return typeof line === "string" && line.trim().length > 0; })
      .map(function (line) {
        const clean = line.trim();
        if (clean.length >= 170 && !/[.!?)]$/.test(clean)) {
          return clean.replace(/\s+\S*$/, "") + "…";
        }
        return clean;
      });
  }

  function renderReleases(list) {
    const container = document.getElementById("releasesList");
    if (!container) return;
    container.textContent = "";

    list.slice(0, 4).forEach(function (rel) {
      const version = String(rel.version || "");
      const tag = String(rel.releaseTag || ("v" + version));
      const releaseUrl = REPO_URL + "/releases/tag/" + encodeURIComponent(tag);

      const article = document.createElement("article");
      article.className = "release-row";

      const head = document.createElement("div");
      head.className = "release-head";

      const ver = document.createElement("span");
      ver.className = "release-ver";
      ver.textContent = tag;

      const date = document.createElement("span");
      date.className = "release-date";
      date.textContent = formatDate(rel.releasedAt, currentLang);

      const link = document.createElement("a");
      link.className = "release-link";
      link.href = releaseUrl;
      link.rel = "noopener noreferrer";
      link.textContent = "GitHub Release";

      head.appendChild(ver);
      head.appendChild(date);
      head.appendChild(link);

      const ul = document.createElement("ul");
      ul.className = "release-notes";
      resolveNotes(rel).forEach(function (noteText) {
        const li = document.createElement("li");
        li.textContent = noteText;
        ul.appendChild(li);
      });

      article.appendChild(head);
      article.appendChild(ul);
      container.appendChild(article);
    });
  }

  function renderExplorer(tabKey) {
    const langSet = EXPLORER_DATA[currentLang] || EXPLORER_DATA.pt;
    const data = langSet[tabKey] || langSet.youtube;
    currentTab = tabKey;

    document.querySelectorAll(".explorer-tab").forEach(function (btn) {
      const active = btn.getAttribute("data-tab") === tabKey;
      btn.classList.toggle("is-active", active);
      btn.setAttribute("aria-selected", active ? "true" : "false");
    });

    const screen = document.getElementById("explorerConsoleScreen");
    const title = document.getElementById("explorerTitle");
    const desc = document.getElementById("explorerDesc");
    const list = document.getElementById("explorerList");
    const hint = document.getElementById("explorerHint");

    if (screen) {
      const tag = "v" + String(currentLatest.version || FALLBACK_LATEST.version);
      screen.innerHTML = buildConsoleScreenHtml(tabKey, currentLang, tag);
    }
    if (title) title.textContent = data.title;
    if (desc) desc.textContent = data.desc;
    if (hint) hint.textContent = data.hint;

    if (list) {
      list.textContent = "";
      data.items.forEach(function (item) {
        const li = document.createElement("li");
        li.textContent = item;
        list.appendChild(li);
      });
    }
  }

  function applyLanguage(lang) {
    currentLang = lang === "en" ? "en" : "pt";
    savePreferredLang(currentLang);
    document.documentElement.lang = currentLang === "en" ? "en" : "pt-BR";

    const dict = I18N[currentLang];
    document.title = dict.pageTitle;

    document.querySelectorAll("[data-i18n]").forEach(function (el) {
      const key = el.getAttribute("data-i18n");
      if (!key || !(key in dict)) return;
      if (key.startsWith("ctrl.") && key.endsWith("Desc")) {
        el.innerHTML = dict[key];
      } else {
        el.textContent = dict[key];
      }
    });

    document.querySelectorAll(".lang-btn").forEach(function (btn) {
      const active = btn.getAttribute("data-lang") === currentLang;
      btn.classList.toggle("is-active", active);
      btn.setAttribute("aria-pressed", active ? "true" : "false");
    });

    renderLatest(currentLatest);
    renderReleases(currentReleases);
  }

  async function fetchJsonWithTimeout(url, timeoutMs) {
    const controller = new AbortController();
    const timer = window.setTimeout(function () { controller.abort(); }, timeoutMs);
    try {
      const response = await fetch(url, { signal: controller.signal, cache: "no-store" });
      if (!response.ok) return null;
      return await response.json();
    } catch (_) {
      return null;
    } finally {
      window.clearTimeout(timer);
    }
  }

  async function hydrateFromGitHub() {
    const results = await Promise.all([
      fetchJsonWithTimeout(RAW_LATEST_URL, 4500),
      fetchJsonWithTimeout(RAW_HISTORY_URL, 4500)
    ]);
    const latest = results[0];
    const history = results[1];

    if (latest && latest.r36s && typeof latest.version === "string") {
      currentLatest = {
        version: latest.version,
        releaseTag: latest.releaseTag || ("v" + latest.version),
        releasedAt: latest.releasedAt || FALLBACK_LATEST.releasedAt,
        releasePageUrl: latest.releasePageUrl || FALLBACK_LATEST.releasePageUrl,
        filename: latest.r36s.filename || FALLBACK_LATEST.filename,
        url: latest.r36s.url || FALLBACK_LATEST.url,
        sha256Url: latest.r36s.sha256Url || FALLBACK_LATEST.sha256Url,
        sha256: latest.r36s.sha256 || FALLBACK_LATEST.sha256,
        sizeBytes: latest.r36s.sizeBytes || FALLBACK_LATEST.sizeBytes
      };
      renderLatest(currentLatest);
    }

    if (history && Array.isArray(history.releases) && history.releases.length > 0) {
      currentReleases = history.releases;
      renderReleases(currentReleases);
    }
  }

  function setupCopyButtons() {
    document.querySelectorAll(".copy-btn").forEach(function (btn) {
      btn.addEventListener("click", async function () {
        const targetId = btn.getAttribute("data-copy-target");
        const target = targetId ? document.getElementById(targetId) : null;
        if (!target) return;
        const text = target.textContent || "";

        let ok = false;
        if (navigator.clipboard && navigator.clipboard.writeText) {
          try {
            await navigator.clipboard.writeText(text);
            ok = true;
          } catch (_) {
            ok = false;
          }
        }
        if (!ok) {
          const area = document.createElement("textarea");
          area.value = text;
          area.setAttribute("readonly", "");
          area.style.position = "fixed";
          area.style.opacity = "0";
          document.body.appendChild(area);
          area.select();
          try {
            ok = document.execCommand("copy");
          } catch (_) {
            ok = false;
          }
          document.body.removeChild(area);
        }

        if (ok) {
          btn.classList.add("is-copied");
          btn.textContent = I18N[currentLang]["btn.copied"];
          announce(I18N[currentLang]["btn.copied"]);
          window.setTimeout(function () {
            btn.classList.remove("is-copied");
            btn.textContent = I18N[currentLang]["btn.copy"];
          }, 1800);
        }
      });
    });
  }

  function setupTabs() {
    const heroTabs = Array.from(document.querySelectorAll("[data-hero-screen]"));
    heroTabs.forEach(function (tab, index) {
      tab.addEventListener("click", function () {
        const key = tab.getAttribute("data-hero-screen");
        if (key) renderHeroScreen(key);
      });
      tab.addEventListener("keydown", function (event) {
        let nextIndex = -1;
        if (event.key === "ArrowRight") nextIndex = (index + 1) % heroTabs.length;
        if (event.key === "ArrowLeft") nextIndex = (index - 1 + heroTabs.length) % heroTabs.length;
        if (nextIndex >= 0) {
          event.preventDefault();
          const nextTab = heroTabs[nextIndex];
          nextTab.focus();
          const key = nextTab.getAttribute("data-hero-screen");
          if (key) renderHeroScreen(key);
        }
      });
    });

    const tabs = Array.from(document.querySelectorAll(".explorer-tab"));
    tabs.forEach(function (tab, index) {
      tab.addEventListener("click", function () {
        const key = tab.getAttribute("data-tab");
        if (key) renderExplorer(key);
      });
      tab.addEventListener("keydown", function (event) {
        let nextIndex = -1;
        if (event.key === "ArrowRight") nextIndex = (index + 1) % tabs.length;
        if (event.key === "ArrowLeft") nextIndex = (index - 1 + tabs.length) % tabs.length;
        if (event.key === "Home") nextIndex = 0;
        if (event.key === "End") nextIndex = tabs.length - 1;
        if (nextIndex >= 0) {
          event.preventDefault();
          const nextTab = tabs[nextIndex];
          nextTab.focus();
          const key = nextTab.getAttribute("data-tab");
          if (key) renderExplorer(key);
        }
      });
    });
  }

  function setupMobileMenu() {
    const toggle = document.getElementById("menuToggle");
    const drawer = document.getElementById("mobileDrawer");
    if (!toggle || !drawer) return;

    function closeDrawer() {
      drawer.classList.remove("is-open");
      drawer.setAttribute("aria-hidden", "true");
      toggle.setAttribute("aria-expanded", "false");
    }

    toggle.addEventListener("click", function () {
      const open = drawer.classList.toggle("is-open");
      drawer.setAttribute("aria-hidden", open ? "false" : "true");
      toggle.setAttribute("aria-expanded", open ? "true" : "false");
    });

    drawer.querySelectorAll("a").forEach(function (link) {
      link.addEventListener("click", closeDrawer);
    });

    document.addEventListener("keydown", function (event) {
      if (event.key === "Escape") closeDrawer();
    });

    document.addEventListener("click", function (event) {
      if (!drawer.classList.contains("is-open")) return;
      if (!drawer.contains(event.target) && !toggle.contains(event.target)) {
        closeDrawer();
      }
    });
  }

  function setupActiveNavHighlight() {
    const links = Array.from(document.querySelectorAll(".site-nav .nav-link"));
    const sections = links
      .map(function (link) { return document.querySelector(link.getAttribute("href")); })
      .filter(Boolean);

    if (!("IntersectionObserver" in window) || sections.length === 0) return;

    const observer = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) return;
        const id = "#" + entry.target.id;
        links.forEach(function (link) {
          link.classList.toggle("is-active", link.getAttribute("href") === id);
        });
      });
    }, { rootMargin: "-35% 0px -55% 0px" });

    sections.forEach(function (sec) { observer.observe(sec); });
  }

  function init() {
    document.querySelectorAll(".lang-btn").forEach(function (btn) {
      btn.addEventListener("click", function () {
        const lang = btn.getAttribute("data-lang");
        if (lang) applyLanguage(lang);
      });
    });

    setupCopyButtons();
    setupTabs();
    setupMobileMenu();
    setupActiveNavHighlight();

    applyLanguage(currentLang);
    hydrateFromGitHub();
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
