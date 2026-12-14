# YouTube no R36S

Abra **YouTube** na tela inicial do Console Blade ou em **Opções → YouTube**. A busca pública e a reprodução usam Wi-Fi e não dependem do PilasTube. O console usa o player nativo do K Player (`yt_extras.py` + `youtube_fetch.py` + player C/SDL2).

| Controle | Função |
| --- | --- |
| ← e → | Trocar entre Início, Buscar e Biblioteca |
| ↑ e ↓ | Selecionar o item |
| X | Alternar Música e Vídeo ou símbolos no teclado |
| Y | Buscar por nome (Início/Buscar) ou alternar seções da Biblioteca |
| B e A | Confirmar e voltar, conforme a opção Trocar A e B |
| L1 e R1 | Faixa anterior e próxima na fila atual (R1 favorita quando parado) |
| START | Atualizar lista, Tocar tudo (Buscar) ou sair da conta (Curtidas/Playlists) |

## Recursos locais (sem login)

- **Preferências editáveis (`u_preferences.txt`)**: criado automaticamente em `ports/kplayer/u_preferences.txt` (`quality=auto|360|480`, `sponsorblock=true|false`, `sb_categories`, `autoplay`, `hide_shorts`, `hide_seen`, `resume_enabled`, `region`).
- **Dados persistentes em JSON**: `yt_subs.json` (inscrições via RSS), `yt_favorites.json` (favoritos), `yt_history.json` (histórico), `yt_positions.json` (retomar de onde parou), `yt_seen.json` (marcador de assistidos), `yt_searches.json` (buscas recentes) e `yt_blocked.json` (canais bloqueados).
- **SponsorBlock**: pula automaticamente trechos configurados (`sponsor`, `intro`, `outro`, `selfpromo`, `interaction`) quando `sponsorblock=true`.
- **Sugestões de busca**: suporte via `--suggest` na camada de dados (`yt_extras.py`).

## Conta opcional (sessão privada)

1. Use um servidor K Player Web seu com HTTPS válido e as variáveis `GOOGLE_YOUTUBE_CLIENT_ID` e `GOOGLE_YOUTUBE_CLIENT_SECRET` configuradas apenas no servidor.
2. Crie `ports/kplayer/youtube-server.txt` contendo somente a origem (ex.: `https://player.example.org`). Nunca grave senhas, chaves ou tokens OAuth no cartão SD.
3. Na Biblioteca, pressione **Y** até a seção **Curtidas** para emparelhar via QR Code. A sessão local fica somente em pasta privada temporária do sistema (`/tmp/kplayer-youtube-<uid>`).
