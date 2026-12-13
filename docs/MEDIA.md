# Media, Visualizers & Metadata / Mídias, Visualizadores e Metadados — KPlayer R36S

## English

### Media folders

The **Music** and **Videos** tiles index dedicated folders by media type.

- **Music (Audio only):** `/roms/bgmusic` (SD1) and `/roms2/bgmusic` (SD2)
- **Videos (Video only):** `/roms/videos` (SD1) and `/roms2/videos` (SD2)

On Arch R, use `/storage/roms/bgmusic` or `/storage/roms/music` for music and `/storage/roms/videos` or `/storage/roms/mplayer` for videos.

For full console root (`/`) browsing, copy/move/delete/rename operations, and official **7-Zip** archive extraction (including password-protected ZIP/7Z/RAR), open the dedicated **Files (`Arquivos`)** tile on Home.

### Formats, Tags, Artwork & Synced Lyrics
- **Recognized extensions:** MP3, FLAC, OGG, WAV, M4A, AAC, OPUS (audio) and MP4, MKV, AVI, MOV, WEBM (video). Actual decoding depends on the device's installed VLC plugins.
- **Local MP3 ID3 tags:** ID3v2.2/2.3/2.4 and ID3v1 title/artist/album; APIC/PIC JPEG or PNG artwork; USLT/ULT lyrics (UTF-8, Latin-1, UTF-16).
- **External artwork:** `Song.jpg`/`.png`, or `cover.jpg`, `cover.png`, `folder.jpg`, `folder.png`, `front.jpg`, `front.png` in the same folder (up to 2048×2048). External covers take priority over embedded art.
- **Synced lyrics (`.lrc`):** UTF-8 `Song.lrc` / `Song.LRC` alongside `Song.mp3` with `[mm:ss.xx]` timestamps and optional `[offset:ms]`. Lyrics are read locally and also render live over the **10-visualizer Screensaver**.
- **Queue, Favorites & Playlists:** Queue snapshots the current folder's audio files; repeat (off / track / queue), shuffle, speed, sleep timer, and libVLC equalizer are configurable via `SELECT`; local `.m3u` / `.m3u8` playlists are supported.

### High-Resolution Scraper Artwork (`kplayer/scraper/`)
Every R36S release bundles vinyl-disc artwork inside `ports/kplayer/scraper/` without modifying your `gamelist.xml`:
- `kplayer-image.png` — Transparent Cover (`1200×1200` RGBA)
- `kplayer-marquee.png` — Transparent Marquee Logo (`1600×490` RGBA)
- `kplayer-thumb.png` — Vertical Boxart (`900×1200`)
- `kplayer-fanart.png` — Full HD Fanart (`1920×1080`)

---

## Português

### Pastas de mídia

Os atalhos **Músicas** e **Vídeos** indexam pastas dedicadas por tipo de arquivo.

- **Músicas (somente áudio):** `/roms/bgmusic` (SD1) e `/roms2/bgmusic` (SD2)
- **Vídeos (somente vídeo):** `/roms/videos` (SD1) e `/roms2/videos` (SD2)

No Arch R, use `/storage/roms/bgmusic` ou `/storage/roms/music` para músicas e `/storage/roms/videos` ou `/storage/roms/mplayer` para vídeos.

Para navegar a partir da **raiz do console (`/`)**, copiar, mover, apagar, renomear pastas/arquivos e abrir/descompactar arquivos ZIP/7Z/RAR (inclusive com senha via **7-Zip oficial**), use o card separado **Arquivos** na tela inicial.

### Formatos, Tags, Capas e Letras Sincronizadas
- **Extensões reconhecidas:** MP3, FLAC, OGG, WAV, M4A, AAC e OPUS (áudio); MP4, MKV, AVI, MOV e WEBM (vídeo). A decodificação real depende dos plugins VLC instalados no firmware.
- **Tags ID3 locais (MP3):** ID3v2.2/2.3/2.4 e ID3v1 para título, artista e álbum; APIC/PIC para capas JPEG/PNG; USLT/ULT para letras embutidas (UTF-8, Latin-1 e UTF-16).
- **Capas externas:** mesmo nome da faixa com `.jpg`/`.png`, ou `cover`, `folder`, `front` (`.jpg`/`.png`) na mesma pasta (até 2048×2048). Têm prioridade sobre a capa embutida.
- **Letras sincronizadas (`.lrc`):** arquivo `Musica.lrc` / `Musica.LRC` UTF-8 ao lado da música, com tempos `[mm:ss.xx]` e suporte a `[offset:ms]`. As letras são 100% locais e também podem ser exibidas sobre os **10 visualizadores do Protetor de Tela**.
- **Fila, Favoritas e Playlists:** a fila preserva as faixas da pasta atual; repetição (desligada / faixa / fila), aleatório, velocidade, timer de sono e equalizador libVLC ficam em `SELECT`; playlists locais `.m3u` / `.m3u8` são suportadas.

### Podcasts, rádio e IPTV

- Abra **Podcasts**, escolha um programa e selecione um episódio. Veja os [controles de reprodução e download](CONTROLS.md#podcasts).
- Coloque suas listas de rádio `.pls`, `.m3u`, `.m3u8` ou `.asx` em `ports/kplayer/radios_usuario/`.
- Para IPTV, coloque suas listas em `ports/kplayer/iptv_usuario/` ou adicione uma URL na aba **Usuário**.

### Transferir arquivos via Wi-Fi

1. No console, abra **Transferir via Wi-Fi**.
2. No computador ou celular conectado à mesma rede, abra o endereço mostrado no R36S ou escaneie o QR Code.
3. Informe o PIN do console e selecione o cartão e a pasta.

O gerenciador permite enviar e baixar arquivos, criar pastas e renomear ou apagar arquivos e pastas vazias. O limite de envio é de 512 MiB por arquivo.

### Artes de Scraper em Alta Resolução (`kplayer/scraper/`)
Cada pacote R36S inclui as artes fiéis ao disco de vinil K dentro de `ports/kplayer/scraper/`, sem alterar o seu `gamelist.xml`:
- `kplayer-image.png` — Capa com fundo transparente (`1200×1200` RGBA)
- `kplayer-marquee.png` — Marquee / Logo com fundo transparente (`1600×490` RGBA)
- `kplayer-thumb.png` — Boxart vertical (`900×1200`)
- `kplayer-fanart.png` — Fanart Full HD (`1920×1080`)

---

## Transport Metadata / Metadados da Barra
The format badge displays the uppercase file extension and reads the exact file size via `stat` (1024-byte KB / 1024²-byte MB), displaying `-- MB` when unavailable. Audio sample rate, channels, and bitrate are queried from libVLC tracks when playing.
