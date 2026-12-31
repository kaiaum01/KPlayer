# KPlayer para Windows • Beta 1

[Baixar para Windows x64](https://github.com/kaiaum01/KPlayer/releases/download/windows-v3.5.8-beta.1/KPlayer-3.5.8-Windows-x64-Beta1.zip) · [Como usar e compilar](windows/README.md)

Edição portátil para **Windows 10 (1903+) e 11 x64**. Feche a versão anterior, extraia o ZIP em uma pasta nova e abra **KPlayer.exe**. A biblioteca usa as pastas Música e Vídeos da sua conta.

| Atalho | Recurso |
| --- | --- |
| Ctrl + L | Adicionar pastas à biblioteca |
| Ctrl + J | Editar a fila e abrir ou salvar playlists locais |
| F4 | Ajustar equalizador, transições e saída de áudio |
| F6 | Configurar teclas multimídia e temporizador |
| Ctrl + B | Reproduzir na bandeja do Windows |

A Beta 1 é voltada a arquivos locais. O controle XInput é experimental. Serviços que dependem de Linux e o atualizador do console ficam fora desta edição.

## Documentação do console

O restante desta página descreve o console. Consulte a [versão atual do R36S](https://github.com/kaiaum01/KPlayer/tree/main).

---

<div align="center">

![K Player para R36S — Central de Mídia Portátil](docs/images/banner.svg)

# K Player para R36S

**Central de mídia nativa para dArkOS e Arch R — música, vídeo, podcasts, rádio, IPTV, YouTube e visualizadores hipnóticos no seu console portátil.**

[![Versão Estável](https://img.shields.io/badge/release-v3.3.0-1db954?style=for-the-badge)](https://github.com/kaiaum01/KPlayer/releases/tag/v3.3.0)
[![Plataforma](https://img.shields.io/badge/R36S-ARM64%20%7C%20dArkOS%20%7C%20Arch%20R-22d3ee?style=for-the-badge)](#instalação-rápida)
[![Stack](https://img.shields.io/badge/C%20%2B%20SDL2-libVLC-8b5cf6?style=for-the-badge)](docs/BUILD.md)
[![Licença](https://img.shields.io/badge/licença-GPL-lightgrey?style=for-the-badge)](LICENSE)

[**Baixar v3.3.0 (R36S · ZIP)**](https://github.com/kaiaum01/KPlayer/releases/download/v3.3.0/KPlayer-v3.3.0-R36S.zip) · [Primeiros passos](README.pt-BR.md) · [Controles](docs/CONTROLS.md#português) · [Mídias](docs/MEDIA.md#português) · [YouTube](docs/YOUTUBE.md) · [English](README.en.md)

</div>

---

## Sumário

- [Visão geral](#visão-geral)
- [Principais recursos](#principais-recursos)
- [Visualizadores MilkDrop / WMP](#visualizadores-milkdrop--wmp)
- [Capas e letras online e offline](#capas-e-letras-online-e-offline)
- [Conheça as telas](#conheça-as-telas)
- [Instalação rápida](#instalação-rápida)
- [Atalhos essenciais](#atalhos-essenciais)
- [Guias e documentação](#guias-e-documentação)
- [Comunidade e projeto](#comunidade-e-projeto)

---

## Visão geral

O **K Player** transforma o **R36S** em uma central multimídia completa em **C + SDL2 + libVLC (ARM64)**. Você pode ouvir músicas e assistir a vídeos direto do cartão SD, baixar episódios de podcasts para ouvir offline e, quando estiver no Wi-Fi, acessar **Rádio Online**, **IPTV com guia**, **YouTube com login por QR Code**, **Clima**, **Futebol** e **Transferência / Controle Remoto pelo celular**.

> [!TIP]
> **Já tem o K Player instalado?** Conecte ao Wi-Fi e use **SELECT → Verificar atualizações → Baixar e atualizar**. O atualizador valida o checksum **SHA-256** e preserva suas mídias, playlists, favoritos e configurações.

---

## Principais recursos

| Categoria | O que o K Player faz |
| --- | --- |
| **Início · Console Blade** | Painel personalizável com banner rotativo, miniplayer ativo, clima, notícias e futebol. Pressione **SELECT** no início para **organizar, mover ou ocultar blocos**. |
| **Músicas & Vídeos** | Suporte a MP3, FLAC, OGG, WAV, M4A, AAC, OPUS, MP4, MKV, AVI, MOV e WEBM; fila inteligente, playlists `.m3u/.m3u8`, equalizador libVLC, velocidade, timer de sono e **Loop A–B rápido (`L2`)**. |
| **Visualizadores MilkDrop / WMP** | 10 efeitos hipnóticos reativos ao som (além do modo automático) acessíveis na hora pelo botão **FN** (`F12`). |
| **Capas & Letras Offline** | Busca automática via **iTunes**, **Cover Art Archive** e **LRCLIB**, salvando arquivos auxiliares (`.jpg`/`.lrc`) **e embutindo direto dentro da música** (MP3 ID3v2.3 e FLAC). |
| **Podcasts & Rádio Online** | Catálogo em destaque, busca RSS, download de episódios para ouvir sem internet, gravação de rádio e suporte a listas próprias. |
| **IPTV + EPG** | Abas separadas para **Saimo TV**, **IPTV-Org**, filmes, séries e suas próprias listas M3U, com programação quando disponível. |
| **YouTube + Busca com IA** | Pesquisa e reprodução pública via `yt-dlp`, SponsorBlock opcional, retomada automática e login opcional via **QR Code** no celular. |
| **Arquivos, Wi-Fi & QR Remoto** | Navegador completo da raiz `/`, editor de texto, leitor de PDF, extração **7-Zip** (com senha), envio de arquivos pelo celular com PIN, **QR Code do Controle Remoto (`:8088/remote`)** e descoberta de outros R36S na LAN. |
| **Sistema, Bateria & Backup** | Remapeamento dos botões **X / Y / L2 / R2**, modo **Economia automático abaixo de 20%**, diagnóstico com **RAM livre/total** e **voltagem da bateria**, além de backup completo `.zip` (incluindo `bg_audio.cfg`). |
| **Miniplayer em segundo plano** | Continue ouvindo música durante jogos em ports compatíveis; mostre ou esconda o painel com **L3 + R3**. |

---

## Visualizadores MilkDrop / WMP

![Arte visual do K Player com disco de vinil e ondas luminosas estilo MilkDrop](docs/images/banner-art.jpg)

Pressione **FN** (`F12` no teclado) dentro da tela de **Músicas** — ou ative o **Protetor de tela** automaticamente após inatividade — para abrir os 10 visualizadores reativos à música (com relógio, clima e letra sincronizada opcionais):

| # | Visualizador | Estilo visual |
| :---: | --- | --- |
| `1` | **MilkDrop Plasma** | Anéis harmônicos entrelaçados, curva Lissajous cromática e trilhas de zoom/rotação |
| `2` | **Alquimia Fractal** | Caleidoscópio espelhado de 12 dobras com curvas fluidas e lótus pulsante |
| `3` | **Túnel Hiperespaço** | Túnel torcido em perspectiva com anéis neon e rastros de estrelas |
| `4` | **Nebulosa Líquida** | Poços de plasma orbitais e cortinas de aurora em movimento contínuo |
| `5` | **Espirógrafo Áureo** | Curvas hipotrocoides e rosáceas harmônicas com persistência luminosa |
| `6` | **Vórtice Caleid.** | Explosão fractal simétrica de 8 setores com eco rotacional |
| `7` | **Supernova 3D** | Esfera geodésica 3D giratória com anéis de latitude, meridianos e núcleo brilhante |
| `8` | **Ondas de Seda** | Grade 3D ondulante estilo synthwave com sol luminoso no horizonte |
| `9` | **Rede Sináptica** | Constelação neural animada com arcos elétricos disparados pela batida |
| `10` | **Corona Solar** | Esfera incandescente com loops magnéticos de plasma e poeira solar |

> No visualizador: **L1/R1** troca o efeito · **X** mostra/oculta a letra · **Y** mostra/oculta relógio e clima · **Qualquer botão** sai.

---

## Capas e letras online e offline

O K Player baixa automaticamente a **capa do álbum** e a **letra sincronizada (`.lrc`)** ou simples quando a faixa ainda não possui esses dados (ou sob demanda pelas opções da música):

- **Fontes usadas:** **iTunes Search API** (capa 600×600), **Cover Art Archive** (fallback) e **LRCLIB** (letra sincronizada com fallback para texto simples).
- **Funciona online e offline:** além de salvar os arquivos auxiliares ao lado da música (`.jpg`/`.png` e `.lrc`), o K Player **grava os dados direto dentro da faixa** — **ID3v2.3 (`APIC` + `USLT`)** em arquivos **MP3** e **`PICTURE` + `LYRICS`** em arquivos **FLAC**.
- **Ajuste fino de letra:** use o ajuste de atraso (`lyric_offset_ms`) para sincronizar perfeitamente o `.lrc` com o áudio.

---

## Conheça as telas

| Início · Console Blade | Música · Letras, fila e pasta |
| :---: | :---: |
| [![Início com banner, miniplayer e atalhos para músicas, vídeos, rádio e podcasts](docs/images/v3.3.0/home.png)](docs/images/v3.3.0/home.png) | [![Player com capa, visualizador, progresso e botões de reprodução](docs/images/v3.3.0/audio.png)](docs/images/v3.3.0/audio.png) |
| **B** abre · **↓** mais atalhos · **SELECT** organizar blocos | **X** troca painel · **L1/R1** faixa · **L2** Loop A–B · **FN** visualizador |
| **Biblioteca** | **Opções & Diagnóstico** |
| [![Biblioteca com pastas, arquivos de áudio e vídeo e filtros](docs/images/v3.3.0/library.png)](docs/images/v3.3.0/library.png) | [![Opções da versão 3.3.0 com backup, brilho, clima e diagnóstico](docs/images/v3.3.0/options.png)](docs/images/v3.3.0/options.png) |
| **B** abre · **A** volta · [Organize capas, letras e playlists](docs/MEDIA.md#português) | **SELECT** abre opções · Backup `.zip`, bateria, RAM e voltagem |
| **Rádio Online** | **IPTV + EPG** |
| [![Estações de exemplo, categorias e controles de rádio](docs/images/v3.3.0/radio.png)](docs/images/v3.3.0/radio.png) | [![IPTV com abas separadas para Saimo TV, IPTV-Org, filmes, séries e listas próprias](docs/images/v3.3.0/iptv.png)](docs/images/v3.3.0/iptv.png) |
| **L1** busca · **B** ouvir · **X** favoritar · **L2** Podcasts | **←/→** troca fonte · **B** abre categoria/canal |

<p align="center"><em>Capturas da interface nativa em 640 × 480 com dados de demonstração. Clique em qualquer imagem para ampliar.</em></p>

---

## Instalação rápida

1. **[Baixe o ZIP para R36S](https://github.com/kaiaum01/KPlayer/releases/download/v3.3.0/KPlayer-v3.3.0-R36S.zip)** (escolha o arquivo que termina em `R36S.zip`).
2. Extraia **`KPlayer.sh`** e a pasta **`kplayer/`** lado a lado dentro de **`ports/`**.
3. Recoloque o cartão no R36S e abra **Ports → KPlayer**. Se não aparecer, atualize a lista de jogos do EmulationStation.

| Sistema / Cartão | Instalação | Músicas | Vídeos |
| --- | --- | --- | --- |
| **dArkOS · SD1** | `/roms/ports/` | `/roms/bgmusic/` | `/roms/videos/` |
| **dArkOS · SD2** | `/roms2/ports/` | `/roms2/bgmusic/` | `/roms2/videos/` |
| **Arch R** | `/storage/roms/ports/` | `/storage/roms/music/` | `/storage/roms/videos/` |

> **Dica de pasta:** não deixe uma pasta extra `KPlayer-v3.3.0-R36S/` entre `ports/` e `KPlayer.sh`. Veja o [guia completo de instalação e recuperação](docs/INSTALL.md#português).

---

## Atalhos essenciais

| Botão | Ação principal |
| :---: | --- |
| **Direcional** | Navegar menus e listas |
| **B** / **A** | Confirmar / Voltar *(inversível em Opções → Trocar A e B)* |
| **SELECT** | **No Início:** organizar blocos e opções · **Nas demais telas:** menu de opções |
| **START** | Pausar ou retomar a reprodução |
| **FN** (`F12`) | Abrir/fechar visualizadores **MilkDrop / WMP** nas músicas |
| **L1 / R1** | Faixa anterior / próxima *(ou trocar visualizador no modo tela cheia)* |
| **L2** | Loop A–B rápido *(Marcar A → Marcar B → Limpar)* ou função remapeada |
| **X / Y** | Ações rápidas de cada tela *(remapeáveis em Opções → Controles)* |
| **L3 + R3** | Mostrar/esconder o miniplayer durante jogos compatíveis |

[Ver mapa completo de controles e teclado →](docs/CONTROLS.md#português)

---

## Guias e documentação

| Guia | O que você encontra |
| --- | --- |
| [Primeiros passos](README.pt-BR.md) | Primeira música, envio pelo celular, podcasts offline e soluções rápidas |
| [Instalação e atualização](docs/INSTALL.md#português) | Instalação manual, caminhos por firmware e recuperação de falha |
| [Controles completos](docs/CONTROLS.md#português) | Todas as telas, visualizadores, miniplayers, remapeamento e teclado |
| [Mídias, capas e letras](docs/MEDIA.md#português) | Formatos, tags ID3/FLAC embutidas, busca online/offline e artes de scraper |
| [YouTube e K IA](docs/YOUTUBE.md) | Reprodução, busca com IA, SponsorBlock, login por QR Code e diagnóstico |
| [Compilação e prévia web](docs/BUILD.md) | Build ARM64, suíte de testes, empacotamento e prévia local |
| [App Android](docs/ANDROID.md#português) | Aplicativo separado em Kotlin / Jetpack Compose / Media3 |
| [Roadmap](docs/ROADMAP.md) | Organização modular da 3.3.0 e próximos marcos |
| [Auto-update](updates/README.md) · [Histórico](CHANGELOG.md) | Manifesto estável, SHA-256 e notas por versão |

---

## Comunidade e projeto

[Como contribuir](CONTRIBUTING.md) · [Código de conduta](CODE_OF_CONDUCT.md) · [Reportar vulnerabilidade](SECURITY.md) · [Abrir issue](https://github.com/kaiaum01/KPlayer/issues/new) · [Notas da v3.3.0](https://github.com/kaiaum01/KPlayer/releases/tag/v3.3.0)

<sub>A disponibilidade de transmissões e serviços externos (rádio, IPTV, YouTube, clima, capas e letras) depende dos provedores de origem. Consulte os <a href="TERMS.md">termos de uso</a>, a <a href="LICENSE">licença GPL</a> e os <a href="THIRD_PARTY.md">avisos de terceiros</a>.</sub>
