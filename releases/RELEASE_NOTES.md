## KPlayer v3.6.2 — Reprodução rápida de vídeos do YouTube no R36S

- **Abertura muito mais rápida no YouTube:** resolução direta via InnerTube (`ANDROID`/`IOS`) antes de acionar `yt-dlp` + `QuickJS`, reduzindo o tempo até iniciar vídeos e músicas no R36S.
- **Fallback `yt-dlp` otimizado:** tenta `android,tv` sem inicializar o `qjs` primeiro, usando o cliente web completo apenas como último recurso (com timeout de socket de 10 s).
- **Arranque do `kp-ffmpeg` reduzido:** `-probesize` baixado para `256 KB` (vídeo) / `128 KB` (música) e `-analyzeduration` para `1,5 s` / `1 s`.
- **Áudio mais estável no Wi-Fi:** buffer antecipado elevado para `~1,5 s` com blocos de `16 KB`, mantendo sincronia de vídeo exata.
