## K Player v3.5.5 — Correções de reprodução do YouTube (Web e R36S)

- Web (YouTube Music): o player deixa de ficar oculto fora da tela e passa a aparecer de forma compacta e clicável, evitando bloqueio de autoplay nos navegadores e permitindo iniciar o áudio manualmente quando necessário.
- Web (YouTube Music e Vídeo): adicionada política de referência `strict-origin-when-cross-origin`, fallback automático para `youtube-nocookie.com` em erros 150/152/153, remoção do conflito de `origin` em iframes aninhados e sincronização real de Play/Pause com o estado do player.
- Web: botões inline de **Tocar**, **Tentar novamente** e **Abrir no YouTube** quando o autoplay é bloqueado ou o vídeo restringe incorporação.
- R36S nativo: removido o corte de 35 segundos na inicialização do FFmpeg, ampliado o buffer de análise (`probesize`/`analyzeduration`) com reconexão automática HTTP e adicionado fallback de cliente (`android,tv`) e codecs no `yt-dlp`.
