# KPlayer Auto-Update Channel (`updates/`)

Esta pasta é o canal estável do **K Player para R36S**. Use o [manifesto atual](latest.json) para consultar a versão e o SHA-256 ou o [histórico](history.json) para ver as versões anteriores.

## Como publicar uma versão estável do R36S

1. Sincronize a versão em `source/version.h`, `ports/KPlayer.sh` e `ports/kplayer/updater.py`. Atualize `releases/RELEASE_NOTES.md` e integre à branch padrão (`main`).
2. O workflow [Auto-Update e Release Automática](../.github/workflows/auto-update.yml) roda quando a branch padrão recebe uma versão maior que a de `updates/latest.json`. Ele executa os testes, compila o R36S e confere o SHA-256 do pacote.
3. O Actions publica a GitHub Release com o ZIP e o SHA-256. Em seguida, envia `updates/latest.json` e `updates/history.json` à branch padrão. Pacotes de até 45 MiB também ficam em `updates/vX.Y.Z/`. Pacotes maiores são baixados da GitHub Release.
4. No console, abra **SELECT → Verificar atualizações**. O app consulta o manifesto, valida o SHA-256 do download e mantém as mídias, listas, favoritos e configurações durante a instalação.

As branches de release e as tags geram artefatos de teste. Se o envio do manifesto falhar, o Actions marca a execução como falha. O workflow pode ser executado novamente na branch padrão após a correção.

## Dados do usuário preservados durante o update
- `iptv_usuario/` (playlists `.m3u`/`.m3u8` e URLs do usuário)
- `radios_usuario/` (rádios `.pls` do usuário)
- `midias/` (mídias locais)
- `settings.cfg`, `preferences.cfg`, `history.txt` e `favorites.txt`
- Preferências e histórico salvos no navegador/Android
