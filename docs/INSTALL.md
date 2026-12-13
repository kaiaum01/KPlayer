# Instalação do K Player no R36S

[English](#english) · [Voltar ao README](../README.pt-BR.md)

## Português

### Instalação nova

1. Baixe o arquivo `KPlayer-vX.Y.Z-R36S.zip` da [release estável mais recente](https://github.com/kaiaum01/KPlayer/releases/latest). O ZIP de código-fonte do GitHub é destinado à compilação.
2. Extraia `KPlayer.sh` e a pasta `kplayer/` lado a lado no diretório correspondente.

| Firmware ou cartão | Pasta de instalação |
| --- | --- |
| dArkOS, cartão principal | `/roms/ports/` |
| dArkOS, segundo cartão | `/roms2/ports/` |
| Arch R | `/storage/roms/ports/` |

3. Se necessário, atualize a lista de jogos no EmulationStation. Abra **Ports → KPlayer**.

O pacote contém o binário ARM64, arquivos de execução e artes opcionais em `kplayer/scraper/`. Para organizar suas músicas, vídeos ou listas, consulte [Mídias](MEDIA.md#português).

### Atualizar de uma versão instalada

1. Conecte o R36S à internet e abra **SELECT → Verificar atualizações**.
2. Quando a nova versão aparecer, escolha **Baixar e atualizar**. O atualizador verifica o SHA-256 do ZIP antes da instalação e preserva mídias, configurações, favoritos, histórico e listas do usuário.
3. Aguarde o K Player reiniciar.

Se o console exibir **Atualizado pelo sistema**, use o mecanismo de atualização do firmware. Esse modo se aplica quando há um arquivo `packaged` na pasta `kplayer/` ou quando o firmware define `KPLAYER_DISABLE_UPDATER=1`.

### Se a atualização não aparecer

- Confirme a conexão do console e execute **Verificar atualizações** novamente. Consulte a versão anunciada em [updates/latest.json](../updates/latest.json).
- Para atualizar manualmente uma instalação feita por ZIP, faça backup da pasta `kplayer/` e mescle o novo pacote em `ports/`. Mantenha as configurações, mídias e listas existentes. Preserve o nome `KPlayer.sh`.
- Se o port voltar ao menu ao abrir, confira o caminho de instalação e consulte `ports/kplayer/log.txt`.

O miniplayer no aplicativo funciona no Arch R. A opção experimental de integração ao sistema inteiro tem requisitos adicionais de firmware.

## English

### Install

1. Download `KPlayer-vX.Y.Z-R36S.zip` from the [latest stable release](https://github.com/kaiaum01/KPlayer/releases/latest).
2. Extract `KPlayer.sh` and the `kplayer/` folder side by side into `/roms/ports/` or `/roms2/ports/` on dArkOS, or `/storage/roms/ports/` on Arch R.
3. Refresh the EmulationStation game list if needed and open **Ports → KPlayer**.

See [Media](MEDIA.md#english) for library folders. Optional scraper artwork is included in `kplayer/scraper/`.

### Update and troubleshoot

- Connect the console to the internet, then choose **SELECT → Verificar atualizações → Baixar e atualizar**. The updater checks the ZIP against its SHA-256 and preserves media, user playlists, favorites, history and settings.
- If the app reports **Atualizado pelo sistema**, update through your firmware.
- If you installed from a ZIP and need to update manually, back up `kplayer/` and merge the extracted release into your existing `ports/` directory. Keep your local settings, media, playlists and the `KPlayer.sh` launcher name.
- If the port fails to start, verify the folder layout and check `ports/kplayer/log.txt`.
