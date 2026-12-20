<div align="center">

![K Player for R36S — Portable Media Center](docs/images/banner-en.svg)

# K Player for R36S

**Native ARM64 media center for dArkOS and Arch R — local music, video, offline podcasts, radio, IPTV, YouTube, and hypnotic MilkDrop/WMP visualizers.**

[![Latest Release](https://img.shields.io/badge/release-v3.3.0-1db954?style=for-the-badge)](https://github.com/kaiaum01/KPlayer/releases/tag/v3.3.0)
[![Platform](https://img.shields.io/badge/R36S-ARM64%20%7C%20dArkOS%20%7C%20Arch%20R-22d3ee?style=for-the-badge)](#install-or-update)
[![Stack](https://img.shields.io/badge/C%20%2B%20SDL2-libVLC-8b5cf6?style=for-the-badge)](docs/BUILD.md)
[![License](https://img.shields.io/badge/license-GPL-lightgrey?style=for-the-badge)](LICENSE)

[Português (Brasil)](README.md) · [**Download v3.3.0 (R36S ZIP)**](https://github.com/kaiaum01/KPlayer/releases/download/v3.3.0/KPlayer-v3.3.0-R36S.zip) · [Installation](docs/INSTALL.md#english) · [Controls](docs/CONTROLS.md#english) · [Media](docs/MEDIA.md#english) · [YouTube](docs/YOUTUBE.md#english)

</div>

---

## Highlights

| Area | What you can do |
| --- | --- |
| **Console Blade Home** | Customizable dashboard with rotating banner, active mini-player, weather, news, and scores. Press **SELECT** on Home to **reorder or hide menu blocks**. |
| **Music & Video** | MP3, FLAC, OGG, WAV, M4A, AAC, OPUS, MP4, MKV, AVI, MOV and WEBM playback with queue, `.m3u/.m3u8` playlists, libVLC EQ, speed, sleep timer, and **quick A–B Loop (`L2`)**. |
| **10 MilkDrop / WMP Visualizers** | Hypnotic audio-reactive presets with feedback warp trails and 3D geometry — toggle anytime with **FN** (`F12`). |
| **Online & Offline Covers & Lyrics** | Automatic fetching via **iTunes**, **Cover Art Archive** and **LRCLIB**, saving both sidecar files (`.jpg`/`.lrc`) and **embedded tags** inside MP3 (ID3v2.3) and FLAC files. |
| **Podcasts & Radio** | Browse featured podcasts, add RSS feeds, download episodes for offline playback, and stream/record online radio. |
| **IPTV + EPG** | Separate tabs for Saimo TV, IPTV-Org, movies, series, and your own M3U playlists with programme listings where available. |
| **YouTube + AI Search** | Public search/playback via `yt-dlp`, optional SponsorBlock, resume tracking, and QR code sign-in. |
| **Files, Wi-Fi & QR Remote** | Full root `/` browser, text editor, PDF reader, 7-Zip extraction, PIN-protected Wi-Fi uploads, **QR Web Remote (`:8088/remote`)**, and LAN peer discovery. |
| **Controls, Battery & Diagnostics** | Remappable **X / Y / L2 / R2**, **auto Eco mode below 20% battery**, live **free/total RAM & battery voltage** diagnostics, and full `.zip` backup (including `bg_audio.cfg`). |

---

## Visualizers & Artwork

![K Player vinyl disc and swirling emerald MilkDrop aurora waves](docs/images/banner-art.jpg)

Press **FN** (`F12`) inside **Music** to launch 10 audio-reactive visualizers inspired by Winamp MilkDrop & Windows Media Player Alchemy:
`MilkDrop Plasma` · `Alquimia Fractal` · `Túnel Hiperespaço` · `Nebulosa Líquida` · `Espirógrafo Áureo` · `Vórtice Caleid.` · `Supernova 3D` · `Ondas de Seda` · `Rede Sináptica` · `Corona Solar`

*(Use **L1/R1** to switch presets, **X** for lyrics, **Y** for clock & weather, any other button to exit.)*

---

## Screens

| Home · Console Blade | Music · Lyrics, queue & folder |
| :---: | :---: |
| [![Console Blade home and mini-player](docs/images/v3.3.0/home.png)](docs/images/v3.3.0/home.png) | [![Album art, playback controls and queue](docs/images/v3.3.0/audio.png)](docs/images/v3.3.0/audio.png) |
| **Library** | **Options & Diagnostics** |
| [![File and media library browser](docs/images/v3.3.0/library.png)](docs/images/v3.3.0/library.png) | [![Settings and system diagnostics](docs/images/v3.3.0/options.png)](docs/images/v3.3.0/options.png) |

<p align="center"><em>Native 640 × 480 UI previews in Portuguese with sample data. <a href="README.md#conheça-as-telas">See more screens</a>.</em></p>

---

## Install or update

1. Download the **R36S ZIP** from the [latest release](https://github.com/kaiaum01/KPlayer/releases/latest) (pick the file ending in `R36S.zip`).
2. Extract **`KPlayer.sh`** and the **`kplayer/`** folder side by side into your firmware's `ports/` directory:
   - **dArkOS SD1:** `/roms/ports/` · **dArkOS SD2:** `/roms2/ports/` · **Arch R:** `/storage/roms/ports/`
3. Open **Ports → KPlayer**. For future updates, use **SELECT → Verificar atualizações** (SHA-256 verified).

See the [installation guide](docs/INSTALL.md#english) for manual updates, folder layout and recovery.

---

## Documentation

| Guide | Covers |
| --- | --- |
| [Controls](docs/CONTROLS.md#english) | Gamepad, FN visualizer, L2 A–B loop, remapping, podcasts, and keyboard |
| [Media](docs/MEDIA.md#english) | Folders, formats, online/offline embedded covers & lyrics, and scraper art |
| [YouTube](docs/YOUTUBE.md#english) | Playback, AI search, and QR code sign-in |
| [Build & Web Preview](docs/BUILD.md) | ARM64 cross-build, tests, packaging, and local web preview |
| [Android](docs/ANDROID.md#english) | Separate Kotlin / Jetpack Compose / Media3 app |
| [Auto-update](updates/README.md) · [Changelog](CHANGELOG.md) | Stable manifest, checksums, and release history |

<sub>Stream and API availability depends on each external provider. See the <a href="TERMS.md">terms</a>, <a href="LICENSE">GPL license</a>, and <a href="THIRD_PARTY.md">third-party notices</a>.</sub>
