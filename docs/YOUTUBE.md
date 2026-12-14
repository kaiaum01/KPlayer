# YouTube no R36S

Abra **YouTube** no início ou em **Opções**. A pesquisa e a reprodução de vídeos públicos usam Wi-Fi. O PilasTube e o login são opcionais.

## Controles

| Tecla | Ação |
| --- | --- |
| Direcional | Escolher cartões e acessar a barra superior |
| B e A | Confirmar e cancelar, conforme a opção de inverter A e B |
| L1 e R1 | Trocar de aba no catálogo ou de faixa no player |
| X | Alternar entre músicas e vídeos |
| Y | Buscar ou trocar de seção na Biblioteca |
| START | Abrir as ações do item e as preferências |

Na **Biblioteca**, use **Y** para acessar Recentes, Favoritos e Inscrições. As inscrições locais usam os feeds RSS dos canais. Favoritar, inscrever-se e bloquear afetam somente o console. Para desfazer um bloqueio, use **START → Desbloquear canal** e atualize a lista.

## Reprodução e preferências

O pacote inclui o mesmo executável oficial de yt-dlp ARM64 de 2026.08.19 que acompanha a cópia do PilasTube usada como referência. O K Player lê os formatos, escolhe H.264 até 480p ou VP9 até 360p, com AAC ou Opus, e entrega as faixas ao FFmpeg integrado. A saída é SDL2. Conteúdo privado, transmissões ao vivo e vídeos com restrições podem falhar.

**START → Preferências** permite alterar qualidade, avanço automático de músicas, retomada, filtros e SponsorBlock. Também é possível editar `ports/kplayer/u_preferences.txt` com o aplicativo fechado. Atualize a lista após alterar filtros. O SponsorBlock começa desativado. Ao ativar, o aplicativo consulta o serviço externo com o identificador do vídeo e as categorias configuradas em `sb_categories`.

Em `ports/kplayer`, os arquivos `yt_subs.json`, `yt_favorites.json`, `yt_history.json`, `yt_positions.json`, `yt_seen.json`, `yt_searches.json` e `yt_blocked.json` guardam os dados locais. As posições são salvas durante a reprodução e ao sair. Aos 95% de vídeos com mais de dez segundos, a posição é removida e o vídeo é marcado como visto.

## Conta opcional

Configure `GOOGLE_YOUTUBE_CLIENT_ID` e `GOOGLE_YOUTUBE_CLIENT_SECRET` apenas no seu servidor K Player Web. Em `ports/kplayer/youtube-server.txt`, informe somente a origem HTTPS do seu servidor. Use **Entrar com QR**. Com uma sessão válida, o aplicativo recupera as curtidas, playlists e inscrições da conta. Para sair, pressione **START → Sair da conta** em Curtidas ou Playlists.

A sessão do K Player Web é guardada em uma pasta privada do usuário ou temporariamente em `/tmp` quando a pasta privada não está disponível. Uma reinicialização do servidor ou a expiração da sessão pode exigir novo login. Não copie `oauth_token.json` do PilasTube para o cartão.

## Diagnóstico

Após uma falha, abra **Transferir via Wi-Fi** e acesse o endereço pelo celular ou PC. Digite o PIN e escolha **Diagnóstico do YouTube → Baixar relatório**. O envio de `KPlayer-YouTube.txt` é manual.

`ARM` indica o extrator principal. Em sistemas com Python 3.11 ou superior e os dois extratores disponíveis, cada um tem até 60 segundos por tentativa. `PYZ` indica a alternativa. `INTERRUPTED` registra uma interrupção, inclusive ao abrir opções durante o carregamento. `SINGLE` ou `SEPARATE` indicam que as faixas foram encontradas e `READY` registra o início da decodificação.

## English

Open **Options → YouTube**. Press X to switch music/video, Y to search or cycle library sections and START for item actions and preferences. For optional QR login, put your trusted K Player Web HTTPS origin in `ports/kplayer/youtube-server.txt`. Keep Google credentials on the server. The Wi-Fi file manager provides a downloadable YouTube diagnostic report.
