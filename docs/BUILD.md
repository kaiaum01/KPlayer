# Compilação e testes do K Player

[Voltar ao README](../README.pt-BR.md) · [Android](ANDROID.md) · [Publicação estável](../updates/README.md)

## R36S em Linux

Para reproduzir o build do CI, use GCC e G++ para ARM64, Python 3, Go 1.25, `pkg-config`, `patch`, `xz-utils`, `make`, `flex`, `bison` e `file`. Para os testes nativos, instale também o runtime SDL2 do host.

Na raiz do repositório, compile os binários ARM64.

```bash
aarch64-linux-gnu-gcc -O2 -std=gnu11 -Wall -Wextra -Werror \
  -I source/include source/kplayer.c -o ports/kplayer/kplayer -ldl -lpthread -lm

aarch64-linux-gnu-gcc -O2 -std=gnu11 -Wall -Wextra -Werror -shared -fPIC \
  source/kp_overlay.c -o ports/kplayer/libkp_overlay.so -ldl
```

Prepare o runtime e gere o pacote.

```bash
bash tools/build_libvlc_arm64.sh
bash tools/fetch_7zip_arm64.sh
kp_go_dir="$(mktemp -d)"
GOPATH="$kp_go_dir" GOOS=linux GOARCH=arm64 CGO_ENABLED=0 \
  go install github.com/0xjuanma/golazo@latest
cp "$kp_go_dir/bin/linux_arm64/golazo" ports/kplayer/golazo
python3 tools/package_release.py
```

O empacotador lê a versão de [`source/version.h`](../source/version.h) e grava `releases/KPlayer-vX.Y.Z-R36S.zip` e o respectivo `.sha256`.

## Testes

```bash
bash -n ports/KPlayer.sh
python3 -m unittest discover -s tests -p 'test_*.py' -v

mkdir -p output
gcc -O1 -g -fsanitize=address,undefined -I source/include tests/test_native.c \
  -o output/test-native -ldl -lpthread -lm
gcc -O1 -g -fsanitize=address,undefined tests/test_tags.c -o output/test-tags

ASAN_OPTIONS=detect_leaks=0 output/test-tags
(cd ports/kplayer && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  ASAN_OPTIONS=detect_leaks=0 ../../output/test-native)
```

## Prévia web

```bash
npm ci
npm run preview
```

Abra [http://127.0.0.1:3000/](http://127.0.0.1:3000/) no computador que iniciou o servidor. Use `npm run lint` para verificar o TypeScript e `npm run build` para gerar o site em `dist/`. Use `npm run dev` quando precisar acessar a prévia pela rede local.

## GitHub Actions

- [Build R36S](../.github/workflows/r36s-build.yml) compila e disponibiliza artefatos de CI.
- [Build por tag](../.github/workflows/release-r36s.yml) gera um pacote de artefato ao enviar uma tag.
- [Auto-update](../.github/workflows/auto-update.yml) publica a release do GitHub e atualiza o manifesto estável quando uma nova versão entra na branch padrão.
