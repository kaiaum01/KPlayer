# YouTube no R36S

Abra **YouTube** na tela inicial do Console Blade ou em **Opções → YouTube**. A busca pública e a reprodução usam Wi-Fi e não precisam do PilasTube. O player aceita arquivos com som e imagem juntos ou faixas separadas. Ele prioriza H.264 até 480p e aceita VP9 até 360p, com áudio AAC ou Opus. Conteúdos privados, transmissões ao vivo e vídeos com restrições podem não tocar.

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

## Se não carregar ou tocar

Tente abrir a música ou o vídeo e aguarde o aviso de erro. No K Player, abra **Transferir via Wi-Fi**. No celular ou PC da mesma rede, abra o endereço exibido e digite o PIN. Em **Diagnóstico do YouTube**, escolha **Ver relatório** ou **Baixar relatório**. Anexe o arquivo **KPlayer-YouTube.txt** à conversa de suporte. O envio é manual.

O relatório descreve a última tentativa, sem título, endereço de reprodução ou credenciais. SINGLE e SEPARATE mostram quantos segundos levou para localizar as faixas. READY indica em milissegundos quando o decodificador produziu áudio e, no modo vídeo, imagem. PCM e FRAMES mostram os totais ao fechar.

Na 3.1.6, `TIMEOUT 45` seguido de `ARM 0` indica que a primeira tentativa demorou demais e o K Player iniciou a segunda. Aguarde até mais 75 segundos antes de abrir as opções. Se houver apenas um método disponível, o limite é de 120 segundos. `INTERRUPTED` mostra quantos segundos se passaram até a abertura ser interrompida, por exemplo, ao sair da tela.

## Conta opcional

1. Use um servidor K Player Web seu, com HTTPS válido e as variáveis `GOOGLE_YOUTUBE_CLIENT_ID` e `GOOGLE_YOUTUBE_CLIENT_SECRET` configuradas no servidor. Ele precisa oferecer as rotas `/api/youtube`. A interface de transferência Wi-Fi do console não oferece essas rotas.
2. Crie `ports/kplayer/youtube-server.txt` contendo somente a origem, por exemplo `https://player.example.org`. Não grave senhas ou chaves do Google no cartão.
3. Abra Biblioteca e pressione **Y**. Leia o QR, confira o endereço do Google e confirme o código no telefone. A biblioteca sincroniza metadados da conta. A reprodução continua usando os vídeos públicos.
4. Use **Y** para alternar entre curtidas, playlists e canais e recentes. Em curtidas ou playlists, **START** encerra a sessão. A sessão local fica em uma pasta privada temporária do sistema.

## English

Open **Options → YouTube**. L1 and R1 switch between Home, Search and Library. X toggles music/video, Y searches or opens account pairing in Library. Public playback works without PilasTube and requires compatible public streams. For optional QR pairing put the HTTPS origin of your trusted K Player Web server in `ports/kplayer/youtube-server.txt`. Configure the Google device credentials on the server only. Use START on the liked tracks or playlists screen to sign out.
