# Planejamento e Arquitetura — K Player para R36S

[Voltar ao README](../README.md) · [Compilação](BUILD.md) · [Histórico](../CHANGELOG.md)

## 3.2.8 — Recuperação automática, desempenho e estabilidade

- Ampliar a recuperação iniciada na 3.2.7, simulando falhas de gravação, falta de espaço e reinício durante instalação/restauração.
- Confirmar que a versão anterior volta a abrir com mídias, preferências, favoritos e posição de reprodução intactos.
- Medir no R36S tempo até o menu aceitar comandos, pico de memória e uso de CPU com player em segundo plano.

## 3.2.9 — Refinamento visual e diagnóstico

- Revisar alinhamento, contraste, tamanhos de fonte e foco do controle em 640 × 480 (e proporções 1:1 e 16:9).
- Diferenciar no diagnóstico: serviço ativo, reprodução em andamento e falha de saída de áudio.
- Exibir o resultado da última atualização e orientar a recuperação em caso de erro.

## 3.3.0 — Reorganização estrutural

- Separar gradualmente reprodução, interface, integração com o sistema e atualização em módulos C.
- Definir claramente qual módulo controla fila, volume e retomada, eliminando duplicações sem quebrar os controles do usuário.

### Organização modular do código

O projeto continua compilando a partir de `source/kplayer.c`, com módulos C em headers que compartilham a mesma unidade de compilação:

| Módulo em `source/` | Responsabilidade |
| --- | --- |
| `playback_queue.h` | Alocar e liberar caminhos locais, avançar a fila e manter o histórico aleatório. |
| `playback_engine.h` | Abrir a mídia, controlar transições e obter o volume para o miniplayer. |
| `playback_resume.h` | Ler e salvar `resume.cfg`, aplicar posição de retomada e controlar intervalo de gravação. |
| `system_handoff.h` | Exportar a fila para o miniplayer e integrar com o sistema. |
| `ui_options.h` e `app_settings.h` | Exibir opções (incluindo organização de blocos no início e remapeamento) e persistir preferências. |
| `media_ui.h` e `media_online.h` | Interface de mídia, `.lrc` com ajuste de atraso (`lyric_offset_ms`) e busca automática de capas/letras online e offline. |
| `screensaver.h` | 10 visualizadores MilkDrop / WMP reativos ao áudio acionáveis por **FN** (`F12`). |
| `wifi_diag.h` | Transferência Wi-Fi, QR do Controle Remoto (`:8088/remote?p=PIN`), diagnóstico de RAM/voltagem e backups `.zip`. |
| `updater.h` | Exibir progresso da atualização (instalação e recuperação em `ports/kplayer/updater.py`). |

## Novidades recentes (pós-3.3.0)

- **Menu principal personalizável:** `SELECT` no início abre direto **Organizar blocos do menu** (mover e ocultar atalhos).
- **Controles & Energia:** **FN** (`F12`) alterna os visualizadores nas músicas, **L2** executa Loop A–B rápido, remapeamento de **X / Y / L2 / R2**, modo **Economia automático abaixo de 20% de bateria** e FPS adaptativo em repouso.
- **Capas & Letras online/offline:** API integrada via **iTunes Search**, **Cover Art Archive** e **LRCLIB** salvando sidecar (`.jpg`/`.lrc`) **e tags embutidas** em **MP3 (ID3v2.3)** e **FLAC**.
- **Visualizadores MilkDrop / WMP:** substituição dos 10 efeitos simples por 10 visualizadores complexos e hipnóticos tanto na prévia Web quanto no R36S nativo.
- **Wi-Fi & Diagnóstico:** QR Code do Controle Remoto (`:8088/remote?p=PIN`), descoberta LAN (`/api/peer/scan`), RAM livre/total, voltagem da bateria e `bg_audio.cfg` incluído no backup `.zip`.

## 3.5.1 — Integrações Awesome-APIs (em etapas)

Ordem planejada para enriquecer música e vídeo no R36S e na prévia Web com baixo custo de CPU/memória e cache offline no cartão SD. **AudD foi excluído** porque o R36S não possui microfone.

| Etapa | API | Recurso no KPlayer | Chave / Requisito | Status |
| --- | --- | --- | --- | --- |
| 1 | **TheAudioDB** | Página do Artista (foto, biografia PT/EN, gênero, país, ano e discografia) via cartão **Tocando agora** em Músicas + cache offline (`midias/.artists/`) | Chave pública gratuita `123` (ou `THEAUDIODB_API_KEY` / `theaudiodb.key`) | Implementado |
| 2 | **Deezer, TVmaze, AniList, OpenF1, FreeToGame/GamerPower, Wikipédia PT / Hoje na História, Frankfurter/Currency-api** | Novo atalho **Explorar** no menu principal (R36S + Web) com prévia 30s do Deezer na Web, conversor de moedas e cache offline (`midias/.discover/`) | Sem chave | Implementado |
| 3 | **Last.fm** | **Explorar → Last.fm** — artistas semelhantes, nível de afinidade e cache offline | Requer `LASTFM_API_KEY` para consultar online | Implementado, pendente de validação com chave |
| 4 | **TMDB** | **Vídeos → R2** — pôster, sinopse, nota e reprodução local | Requer `TMDB_API_KEY` | Implementado no R36S, pendente de validação com chave |
| 5 | **Trakt** | **Vídeos → L2** — leitura do histórico de filmes e episódios | Requer `TRAKT_CLIENT_ID` e `TRAKT_ACCESS_TOKEN` | Implementado no R36S, pendente de validação com conta |
| — | ~~NBA REST~~ | Placares NBA | Endpoint `rest.nbaapi.com` indisponível/SSL inválido na verificação | Adiado |
| — | ~~AudD~~ | Reconhecimento estilo Shazam | Excluído (R36S sem microfone) | Fora do escopo |

### Cache inteligente offline (TheAudioDB)

- Perfis consultados ficam salvos de forma atômica em `midias/.artists/<hash>.json` e a foto validada (JPEG/PNG ≤ 512 KB) em `midias/.artists/<hash>.img`.
- Na próxima abertura do mesmo artista, o KPlayer lê o cache local imediatamente sem exigir Wi-Fi. Pressionar **Y** força atualização online; se não houver conexão, o cache existente é mantido e exibido.
- Se a API devolver outro artista ou a foto falhar no download, o aplicativo não grava dados errados e ainda exibe biografia e discografia quando disponíveis.

