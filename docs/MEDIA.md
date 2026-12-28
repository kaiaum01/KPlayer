# Mídias, Capas, Letras e Visualizadores — K Player R36S

[English](#english) · [Voltar ao README](../README.md) · [Controles](CONTROLS.md#português)

## Português

### Recomendações na entrada de Músicas

Abaixo dos quatro atalhos, use **↓** para chegar às sugestões e **←/→** para percorrer até 12 faixas. **B** abre a pesquisa da faixa no YouTube Music. Escolha um resultado para ouvir. **Y** atualiza as sugestões.

Com uma faixa identificada, o KPlayer pesquisa o artista no Deezer e, se houver `LASTFM_API_KEY`, consulta músicas parecidas pelo artista e título no Last.fm. Sem artista, a seleção inicial usa rock brasileiro. As listas ficam em `midias/.discover/` para consulta offline. A pesquisa no YouTube precisa de internet.

### Painel IPTV no R36S

**Buscar em tudo** ou **L1** abre o teclado. A pesquisa reúne filmes, séries, Saimo TV, IPTV-Org, listas pessoais e vídeos indexados no cartão. Os resultados mostram a origem de cada item. Uma fonte indisponível pode deixar a lista incompleta. **Y** tenta atualizar.

Em **Cinema**, veja os destaques do catálogo e, quando houver espaço, filmes das suas listas e do cartão. Em **Trakt**, consulte seu histórico autorizado. Nas duas telas, pressione **B** sobre um título para procurar correspondências pelo nome no catálogo. Selecione um resultado para abrir os episódios ou reproduzir o vídeo. A existência de uma ficha ou de um registro no histórico não garante que a mídia esteja disponível. Tente também **Buscar em tudo** com o título traduzido ou parte do nome.

**X** abre a ficha do TMDB para filmes. **B** nessa ficha procura o título na IPTV. O botão de voltar retorna ao painel. Os atalhos em **Vídeos** continuam disponíveis para a biblioteca local.

### Descobrir pelo artista no R36S

Durante uma música, abra **Músicas → Tocando agora → Ver artista**. O perfil do TheAudioDB mostra a foto, a biografia e a discografia disponíveis. Use **X** para alternar as abas. Pressione **B** para consultar o catálogo do Deezer pelo nome desse artista. Use **L1/R1** para alternar entre o catálogo e as sugestões do Last.fm. Esse atalho consulta metadados. O áudio em reprodução continua sendo o da sua faixa.

### Cinema e histórico no R36S

Na biblioteca **Vídeos**, selecione um filme e pressione **R2**. O KPlayer extrai o título e, quando disponível, o ano do nome do arquivo. O TMDB recebe esses dados para a busca em português. O vídeo permanece local. A ficha mostra o primeiro resultado, que pode corresponder a outro filme se o nome for ambíguo. Para melhorar a identificação, use nomes como `Título do filme (2020).mp4`.

- **B** reproduz o arquivo local mesmo se a consulta falhar.
- **Y** atualiza a ficha. O KPlayer guarda o resultado e o pôster pequeno em `midias/.discover/` para consultas offline.
- **L2** na biblioteca abre os 24 registros mais recentes do Trakt, incluindo filmes e episódios. A consulta é somente leitura. O KPlayer não marca itens como assistidos e não grava esse histórico no cache compartilhado.
- **A** retorna à biblioteca. Os botões indicados seguem o mapeamento padrão.

Para usar os serviços, configure as variáveis no ambiente que inicia o KPlayer no R36S. A ficha exige `TMDB_API_KEY`. O histórico exige `TRAKT_CLIENT_ID` e `TRAKT_ACCESS_TOKEN` da conta autorizada. O app ainda não faz login nem renova o token do Trakt. Evite salvar credenciais na pasta compartilhada pelo Wi-Fi. A reprodução local funciona sem essas variáveis.

This product uses the TMDB API but is not endorsed or certified by TMDB.

### Artistas semelhantes no Last.fm

No R36S, toque uma música com o nome do artista preenchido. Abra **Explorar** e use **L1/R1** para chegar a **Last.fm**. Confirme uma sugestão para abrir o perfil no TheAudioDB. Use **Y** para consultar novamente após trocar de faixa. Na Web, escolha a mesma aba e pesquise pelo nome do artista.

As sugestões mostram a afinidade calculada pelo [Last.fm](https://www.last.fm/api/show/artist.getSimilar). O KPlayer envia o nome do artista ao serviço e guarda as respostas em `midias/.discover/` para uso offline.

Para consultas online, configure `LASTFM_API_KEY` no ambiente que inicia o KPlayer no console ou o servidor Web. Cada instalação consulta o serviço por conta própria. Mantenha a chave fora do repositório e do pacote distribuído.

### Pastas de mídia

Os atalhos **Músicas** e **Vídeos** indexam pastas dedicadas por tipo de arquivo:

- **Músicas (somente áudio):** `/roms/bgmusic` (SD1) e `/roms2/bgmusic` (SD2)
- **Vídeos (somente vídeo):** `/roms/videos` (SD1) e `/roms2/videos` (SD2)

No **Arch R**, use `/storage/roms/bgmusic` ou `/storage/roms/music` para músicas e `/storage/roms/videos` ou `/storage/roms/mplayer` para vídeos.

Para navegar a partir da **raiz do console (`/`)**, copiar, mover, apagar, renomear arquivos e extrair arquivos ZIP/7Z/RAR (inclusive com senha via **7-Zip oficial**), use o card **Arquivos** na tela inicial.

### Formatos, Tags, Capas e Letras (Online e Offline)

- **Extensões reconhecidas:** MP3, FLAC, OGG, WAV, M4A, AAC e OPUS (áudio); MP4, MKV, AVI, MOV e WEBM (vídeo). A decodificação real depende dos plugins VLC do firmware.
- **Busca automática via API:** quando ativada (e com Wi-Fi), o K Player busca capas e letras usando **iTunes Search API** (capa 600×600), **Cover Art Archive** (fallback) e **LRCLIB** (letra sincronizada `.lrc` com fallback para texto simples).
- **Persistência dupla (online e offline):**
  - **Arquivos auxiliares** ao lado da música (`Musica.jpg`/`.png` e `Musica.lrc`).
  - **Tags embutidas direto na música:** **ID3v2.3 (`APIC` + `USLT`)** em arquivos **MP3**, e **`PICTURE` + `VORBIS_COMMENT LYRICS`** em arquivos **FLAC**.
- **Tags ID3 locais (MP3):** leitura de ID3v2.2/2.3/2.4 e ID3v1 para título, artista e álbum; `APIC`/`PIC` para capas; `USLT`/`ULT` para letras (UTF-8, Latin-1 e UTF-16).
- **Capas externas:** mesmo nome da faixa (`.jpg`/`.png`) ou `cover`, `folder`, `front` (`.jpg`/`.png`) na mesma pasta (até 2048×2048). Têm prioridade sobre a capa embutida.
- **Letras sincronizadas (`.lrc`):** arquivo UTF-8 `Musica.lrc` com tempos `[mm:ss.xx]`, suporte a `[offset:ms]` e ajuste fino de atraso (`lyric_offset_ms`). Também aparecem sobre os visualizadores.
- **Fila, Favoritas e Playlists:** fila automática da pasta, repetição (desligada / faixa / fila), aleatório, **Loop A–B (`L2`)**, velocidade, timer de sono, equalizador libVLC e playlists `.m3u` / `.m3u8`.

### Visualizadores MilkDrop / WMP (10 efeitos)

Pressione **FN** (`F12`) na tela de **Músicas** ou ative o protetor de tela automático. Todos os efeitos são reativos ao áudio e suportam relógio, clima e letra sobrepostos:

1. `MilkDrop Plasma` · 2. `Alquimia Fractal` · 3. `Túnel Hiperespaço` · 4. `Nebulosa Líquida` · 5. `Espirógrafo Áureo`
6. `Vórtice Caleid.` · 7. `Supernova 3D` · 8. `Ondas de Seda` · 9. `Rede Sináptica` · 10. `Corona Solar`

### Podcasts, Rádio e IPTV

- Abra **Podcasts**, escolha um programa e baixe episódios para ouvir offline ([veja os controles](CONTROLS.md#podcasts)).
- Coloque listas de rádio `.pls`, `.m3u`, `.m3u8` ou `.asx` em `ports/kplayer/radios_usuario/`.
- Para IPTV, coloque suas listas em `ports/kplayer/iptv_usuario/` ou adicione uma URL na aba **Usuário**.

### Transferência Wi-Fi e Controle Remoto

1. Abra **Transferir via Wi-Fi** no início *(ou **Controle Remoto Web** nas Opções)*.
2. Escaneie o QR Code com o celular/PC na mesma rede. Pressione **X** para alternar entre o **QR de Arquivos** e o **QR do Controle Remoto** (`:8088/remote?p=PIN`).
3. O gerenciador permite enviar/baixar arquivos (até 512 MiB por arquivo), criar pastas, renomear/apagar e descobrir outros R36S na rede local (`/api/peer/scan`).

### Artes de Scraper em Alta Resolução (`kplayer/scraper/`)

Cada pacote R36S inclui artes prontas em `ports/kplayer/scraper/` (sem alterar seu `gamelist.xml`):
- `kplayer-image.png` — Capa transparente (`1200×1200` RGBA)
- `kplayer-marquee.png` — Marquee / Logo transparente (`1600×490` RGBA)
- `kplayer-thumb.png` — Boxart vertical (`900×1200`)
- `kplayer-fanart.png` — Fanart Full HD (`1920×1080`)

---

## English

### Media folders & formats
- **Music:** `/roms/bgmusic` (SD1), `/roms2/bgmusic` (SD2) on dArkOS; `/storage/roms/bgmusic` or `/storage/roms/music` on Arch R.
- **Videos:** `/roms/videos` (SD1), `/roms2/videos` (SD2) on dArkOS; `/storage/roms/videos` or `/storage/roms/mplayer` on Arch R.
- **Full filesystem & archives:** Open **Files** on Home to browse `/`, edit text, read PDFs, and extract ZIP/7Z/RAR (including password-protected archives via **7-Zip**).
- **Supported extensions:** MP3, FLAC, OGG, WAV, M4A, AAC, OPUS (audio) and MP4, MKV, AVI, MOV, WEBM (video).

### Online & Offline Covers, Lyrics and Tags
- **Automatic enrichment:** Fetches album art via **iTunes Search API** (600×600) with **Cover Art Archive** fallback, and lyrics via **LRCLIB** (prefers synced `.lrc`, falls back to plain text).
- **Dual offline saving:** Stores sidecar files (`.jpg`/`.png`, `.lrc`) **and embeds metadata directly** inside **MP3** (ID3v2.3 `APIC` + `USLT`) and **FLAC** (`PICTURE` + `VORBIS_COMMENT LYRICS`).
- **Local priority:** External `Song.jpg`/`.png` or `cover`/`folder`/`front` take priority over embedded art. Synced `.lrc` supports `[offset:ms]` and live delay tuning (`lyric_offset_ms`).

### 10 MilkDrop / WMP Visualizers
Toggle inside **Music** with **FN** (`F12`): `MilkDrop Plasma`, `Alquimia Fractal`, `Túnel Hiperespaço`, `Nebulosa Líquida`, `Espirógrafo Áureo`, `Vórtice Caleid.`, `Supernova 3D`, `Ondas de Seda`, `Rede Sináptica`, and `Corona Solar`.

### Wi-Fi Transfer & QR Web Remote
Open **Transferir via Wi-Fi** and scan the QR code from your phone or PC. Press **X** to switch between **Files QR** (up to 512 MiB per upload) and **Web Remote QR** (`:8088/remote?p=PIN`), with LAN peer discovery via `/api/peer/scan`.

---

## Metadados da Barra / Transport Metadata
The format badge displays the uppercase file extension and reads exact file size via `stat` (1024-byte KB / 1024²-byte MB). Audio sample rate, channels, and bitrate are queried from libVLC when playing.
