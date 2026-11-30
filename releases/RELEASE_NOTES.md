# KPlayer v2.1.8 — Edição R36S (Casa Smart Tuya QR Code, Notícias & Placar Unificados & Players Aprimorados)

Central de mídia portátil nativa para **R36S (dArkOS / PortMaster)** escrita em **C + SDL2 + libVLC ARM64**, adaptativa à resolução do dispositivo.

---

## Novidades da v2.1.8 (R36S Nativo & Web Preview)

- **Casa Smart (Tuya Smart / Smart Life) com Login por QR Code:**
  - Conecte sua conta **Smart Life / Tuya Smart** usando seu **Código do Usuário** (`Conta e Segurança → Código do Usuário`) e escaneando o QR Code oficial diretamente na tela do KPlayer.
  - Identifica automaticamente lâmpadas, tomadas, réguas, ar-condicionado e sensores (via conta Smart Life, Tuya Cloud ou rede Wi-Fi local UDP 6666/6667) permitindo ligar/desligar e ajustar brilho, temperatura de cor, cores RGB, temperatura alvo e timer.
- **Notícias & Placar da Bola Unificados (`L1` / `R1`):**
  - Manchetes e jogos ao vivo reunidos em um único atalho no menu principal, alternando rapidamente entre as abas com **`L1`/`R1`**.
- **IPTV +18 Opcional com PornHub e XVideos:**
  - Controle exclusivo dentro das **Opções do IPTV** (desativado por padrão, protegido por aviso prévio e PIN de 4 direções), com escolha entre **PornHub** e **XVideos**.
- **Mini-Player (`L3 + R3`) Estabilizado & Players de Vídeo Aprimorados:**
  - Correção definitiva das piscadas e conflitos do Mini-Player com o EmulationStation, mantendo o áudio estável sem pausar.
  - Players de Vídeo e IPTV com barra rápida de controles, zoom, velocidade, loop A-B, bloqueio de tela, histórico de exibição, favoritos no topo, Transferência Wi-Fi via QR Code, Playlists `.m3u` e Diagnóstico.

---

## Como Instalar ou Atualizar no R36S

### Atualização Automática (Recomendado)
1. Abra o KPlayer no R36S conectado ao Wi-Fi.
2. Pressione **`SELECT` → `[A] Verificar atualizações` → `Baixar e atualizar (sem perder dados)`**.
3. O KPlayer baixa o pacote da pasta `updates/` (ou GitHub Releases), valida o checksum SHA-256, mantém o lançador fixo **`KPlayer.sh`** atualizado internamente sem mexer em nenhum `gamelist.xml`, preserva favoritos, histórico, listas IPTV/Rádio, configurações Tuya/Smart Life, clima, tema e idioma, e reinicia automaticamente.

### Instalação Manual — R36S (dArkOS / PortMaster)
1. Baixe **`KPlayer-v2.1.8-R36S.zip`** nos anexos desta release.
2. Extraia e copie **`KPlayer.sh`** e a pasta **`kplayer/`** para `/roms/ports/` (ou `/roms2/ports/` no SD2).
3. Abra **Ports → KPlayer** no R36S. As artes em alta resolução do disco K ficam em `kplayer/scraper/`.
