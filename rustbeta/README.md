# K Player RustBeta

A primeira versão experimental tem uma biblioteca de músicas locais e controles para tocar, pausar e parar. A interface usa SDL2 em 640 × 480 e incorpora as fontes do K Player. A reprodução usa LibVLC 3.

## Rodar no computador

Instale Rust 1.85 ou superior com Cargo, SDL2 e SDL2_ttf com arquivos de desenvolvimento, e o runtime completo do VLC 3. No Debian ou Ubuntu, os pacotes do sistema são `libsdl2-dev`, `libsdl2-ttf-dev` e `vlc`.

```sh
cd rustbeta
cargo run --release -- ./midias
```

Coloque músicas em `midias` ou passe o caminho de outra pasta. A lista lê os arquivos diretamente dentro dessa pasta. Se o VLC estiver em outro local, defina `KPLAYER_RUSTBETA_VLC` com o caminho da biblioteca.

No Windows, use as bibliotecas de desenvolvimento SDL2 e SDL2_ttf da mesma arquitetura e toolchain do Rust. Aponte o linker para as pastas das bibliotecas com `-L native=<pasta>` em `RUSTFLAGS` e coloque as DLLs de runtime no `PATH`. Para usar o VLC instalado no caminho padrão de 64 bits, execute no PowerShell antes do `cargo run`.

```powershell
$env:PATH = "C:\Program Files\VideoLAN\VLC;$env:PATH"
$env:KPLAYER_RUSTBETA_VLC = 'C:\Program Files\VideoLAN\VLC\libvlc.dll'
```

| Ação | Teclado | Controle SDL2 |
| --- | --- | --- |
| Navegar | ↑ / ↓ | Direcional |
| Tocar | Enter | A |
| Pausar ou retomar | Espaço | Start |
| Parar | Backspace | B |
| Sair | Esc | Select |

## Testar no R36S

Compile com `cargo build --release` em um ambiente Linux ARM64 com SDL2 e SDL2_ttf de desenvolvimento, compatível com a distribuição do console. Crie uma pasta própria no cartão para o binário `kplayer-rustbeta`, o script `KPlayer-RustBeta.sh` e a pasta `midias`. O console precisa do runtime SDL2, SDL2_ttf e LibVLC 3 com seus plugins. O script também aceita o runtime do VLC em `lib/` dentro da pasta da beta.

```sh
chmod +x kplayer-rustbeta
bash KPlayer-RustBeta.sh
```

O script inicia em tela cheia e usa o mapeamento SDL do ambiente do console quando disponível. O teste no hardware inclui confirmar o mapeamento dos botões e a saída de áudio.

Ao distribuir o binário, inclua a [licença OFL das fontes incorporadas](../extras/fontes-modernas/OFL.txt).
