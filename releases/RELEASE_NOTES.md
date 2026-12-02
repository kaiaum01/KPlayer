# KPlayer v2.1.9 — Edição R36S (Smart Life QR Code US no App & Mini-Player L3+R3 Corrigido)

Central de mídia portátil nativa para **R36S (dArkOS / PortMaster)** escrita em **C + SDL2 + libVLC ARM64**, adaptativa à resolução do dispositivo.

---

## Novidades da v2.1.9 (R36S Nativo & Web Preview)

- **Casa Smart — Login Exclusivo por QR Code Smart Life (Região US):**
  - Limpeza completa de credenciais antigas de API Tuya Cloud, `tuya.cfg` e cadastros manuais/LAN.
  - Digite seu **Código do Usuário** (`Smart Life → Eu → Configurações → Conta e Segurança → Código do Usuário`) diretamente **dentro do próprio app** (teclado virtual no R36S ou campo na Preview Web), escaneie o QR Code oficial e controle todos os dispositivos da sua conta na **região US (`apigw.tuyaus.com`)**.
  - Corrigida a criptografia da sessão e a busca de casas/dispositivos para exibir seus aparelhos imediatamente após o login, com renovação automática de token.
- **Mini-Player Nativo (`L3 + R3`) Corrigido no R36S:**
  - Agora abre mesmo quando nenhuma música está tocando (0 faixas na fila) e busca faixas de fallback em `/roms/bgmusic`.
  - Detecta o mapeamento `L3 + R3` também via `SDL_GAMECONTROLLERCONFIG_FILE` e `gamecontrollerdb.txt` do PortMaster/dArkOS.
  - Renderização mais compatível em jogos GLES/EGL, SDL2 com render targets, jogos em `SDL_UpdateWindowSurface` e fallback seguro `/dev/fb0` quando o processo ainda não recebeu o hook, mantendo `libkp_overlay.so` sempre sincronizado após atualizações.

---

## Como Instalar ou Atualizar no R36S

### Atualização Automática (Recomendado)
1. Abra o KPlayer no R36S conectado ao Wi-Fi.
2. Pressione **`SELECT` → `[A] Verificar atualizações` → `Baixar e atualizar (sem perder dados)`**.
3. O KPlayer baixa o pacote da pasta `updates/` (ou GitHub Releases), valida o checksum SHA-256, mantém o lançador fixo **`KPlayer.sh`** atualizado internamente sem mexer em nenhum `gamelist.xml`, atualiza `libkp_overlay.so`, preserva favoritos, histórico, listas IPTV/Rádio, sessão Smart Life (`tuya_user.txt`, `tuya_session.json`), clima, tema e idioma, e reinicia automaticamente.

### Instalação Manual — R36S (dArkOS / PortMaster)
1. Baixe **`KPlayer-v2.1.9-R36S.zip`** nos anexos desta release.
2. Extraia e copie **`KPlayer.sh`** e a pasta **`kplayer/`** para `/roms/ports/` (ou `/roms2/ports/` no SD2).
3. Abra **Ports → KPlayer** no R36S. As artes em alta resolução do disco K ficam em `kplayer/scraper/`.
