![K Player — Portable media center for R36S](docs/images/banner.svg)

# K Player for R36S

[Português (Brasil)](README.pt-BR.md) · [Download the latest release](https://github.com/kaiaum01/KPlayer/releases/latest) · [Installation](docs/INSTALL.md#english) · [Controls](docs/CONTROLS.md#english)

> **[K Player 3.0.10](https://github.com/kaiaum01/KPlayer/releases/tag/v3.0.10) · [Download the R36S ZIP](https://github.com/kaiaum01/KPlayer/releases/download/v3.0.10/KPlayer-v3.0.10-R36S.zip)**
>
> Updating from **3.0.9**? Open **SELECT → Verificar atualizações** to install **3.0.10**. After the app restarts, check again for **3.1.0**. If you already have 3.1.0, skip this download.

K Player is a native media center for the R36S running dArkOS or Arch R. It runs on ARM64 with C, SDL2 and libVLC. The current stable R36S release is **3.1.0**.

| Section | What you can do |
| --- | --- |
| Music and video | Play local files, read synced `.lrc` lyrics, manage the music queue and resume media from the Home mini-player. |
| Podcasts and radio | Browse 18 featured podcasts, open episode lists, download episodes for offline listening on R36S, and tune to online or custom radio stations. |
| IPTV | Browse Saimo TV and IPTV-Org in separate tabs, see programme listings where available, and add your own M3U playlists. |
| Files | Manage files, read PDFs, edit text and extract archives. Use **Files via Wi-Fi** to browse the SD cards from your browser and transfer files with the console PIN. |
| Home | Browse the Console Blade dashboard, switch its banner, open the active player, and check news, weather and football scores. |

## Install or update

1. Download the **R36S ZIP** from the [latest release](https://github.com/kaiaum01/KPlayer/releases/latest).
2. Extract `KPlayer.sh` and the `kplayer/` folder into your firmware’s `ports/` directory.
3. Open **Ports → KPlayer**. For later updates, use **SELECT → Verificar atualizações**.

See the [installation guide](docs/INSTALL.md#english) for firmware paths, manual updates and troubleshooting.

## Documentation

| Guide | Covers |
| --- | --- |
| [Controls](docs/CONTROLS.md#english) | Gamepad, keyboard and podcast playback |
| [Media](docs/MEDIA.md#english) | Media folders, file formats, covers, lyrics and playlists |
| [Build and web preview](docs/BUILD.md) | ARM64 build, test suite, packaging and local preview |
| [Android](docs/ANDROID.md#english) | Separate Android app and build instructions |
| [Stable auto-update](updates/README.md) | Manifest, checksum and release workflow |
| [Changelog](CHANGELOG.md) and [release notes](releases/RELEASE_NOTES.md) | Changes by version |

K Player plays local media and streams from external providers. Availability depends on each provider. See the [terms](TERMS.md), [GPL license](LICENSE) and [third-party notices](THIRD_PARTY.md).
