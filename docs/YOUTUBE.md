# YouTube no R36S

Abra **YouTube** na tela inicial do Console Blade ou em **Opções → YouTube**. A busca pública e a reprodução usam Wi-Fi e não precisam do PilasTube. O console usa o player nativo e aceita vídeos públicos com áudio e vídeo juntos em MP4 H.264 até 480p. Conteúdos privados, transmissões ao vivo e vídeos com restrições podem não tocar.

| Controle | Função |
| --- | --- |
| L1 e R1 no catálogo | Trocar entre Início, Buscar e Biblioteca |
| Direcional | Selecionar cartões e subir até os controles |
| X | Alternar Música e Vídeo ou trocar símbolos no teclado |
| Y | Atualizar o início, editar a busca ou abrir a conta na biblioteca |
| B e A | Confirmar e voltar, conforme a opção Trocar A e B |
| L1 e R1 no player | Faixa anterior e próxima na fila atual |

O player usa o FFmpeg incluído no pacote e a saída SDL2 a 24 quadros por segundo. Velocidade, legendas e seleção de faixa de áudio dependem do VLC e não estão disponíveis neste modo.

Na busca, digite um nome ou um link do YouTube e pressione **Y**. Na Biblioteca, os recentes ficam no cartão. Para limpar o histórico, feche o app e remova apenas `ports/kplayer/.youtube-recent.tsv`.

## Conta opcional

1. Use um servidor K Player Web seu, com HTTPS válido e as variáveis `GOOGLE_YOUTUBE_CLIENT_ID` e `GOOGLE_YOUTUBE_CLIENT_SECRET` configuradas no servidor. Ele precisa oferecer as rotas `/api/youtube`. A interface de transferência Wi-Fi do console não oferece essas rotas.
2. Crie `ports/kplayer/youtube-server.txt` contendo somente a origem, por exemplo `https://player.example.org`. Não grave senhas ou chaves do Google no cartão.
3. Abra Biblioteca e pressione **Y**. Leia o QR, confira o endereço do Google e confirme o código no telefone. A biblioteca sincroniza metadados da conta. A reprodução continua usando os vídeos públicos.
4. Use **Y** para alternar entre curtidas, playlists e canais e recentes. Em curtidas ou playlists, **START** encerra a sessão. A sessão local fica em uma pasta privada temporária do sistema.

## English

Open **Options → YouTube**. L1 and R1 switch between Home, Search and Library. X toggles music/video, Y searches or opens account pairing in Library. Public playback works without PilasTube and requires compatible public streams. For optional QR pairing put the HTTPS origin of your trusted K Player Web server in `ports/kplayer/youtube-server.txt`. Configure the Google device credentials on the server only. Use START on the liked tracks or playlists screen to sign out.
