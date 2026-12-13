# KPlayer v3.1.0 — Edição R36S

## Áudio e inicialização do miniplayer

- O miniplayer decodifica MP3, FLAC e WAV locais e envia o áudio ao SDL2 quando o VLC do pacote não tem saída nativa. A rádio continua usando VLC.
- Na inicialização, o miniplayer procura o áudio imediatamente no ALSA. Com PulseAudio ou PipeWire, a espera pelos sockets caiu de até 20 segundos para até 1 segundo.
- Se o miniplayer já estiver ativo, reinicie o R36S após atualizar. O serviço padrão da 3.0.9 recebe os novos tempos quando sincroniza ou inicia com permissão de escrita. A primeira partida ainda pode usar o tempo antigo.

Consulte o [guia de instalação](../docs/INSTALL.md) e o [changelog](../CHANGELOG.md).
