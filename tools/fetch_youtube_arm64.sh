#!/bin/bash
# Reproducible ARM64 tools, isolated from any PilasTube or system installation.
set -euo pipefail
cd "$(dirname "$0")/../ports/kplayer"
mkdir -p licencas
fetch() {
  curl -fsSL --retry 3 "$1" -o "$2.part"
  echo "$3  $2.part" | sha256sum -c -
  mv "$2.part" "$2"
  chmod 755 "$2"
  aarch64-linux-gnu-readelf -h "$2" | grep AArch64
}
fetch https://github.com/yt-dlp/yt-dlp/releases/download/2026.12.12/yt-dlp_linux_aarch64 yt-dlp 13bfe554bc33a4c476a57f95484ddc3003a67d57381002ce2193005b84cbb81a
curl -fsSL --retry 3 https://github.com/yt-dlp/yt-dlp/releases/download/2026.12.12/yt-dlp -o yt-core.pyz
echo "64dc23fcd1838b1c085d20b4e60c63add7d8847f93348f58f28dc91ddf9a07cf  yt-core.pyz" | sha256sum -c -
fetch https://github.com/quickjs-ng/quickjs/releases/download/v0.18.0/qjs-linux-aarch64 qjs 2c005c7171424a598d31c53c8dc4a0ae2e4958eb6fbb37908c885a307c78187c
curl -fsSL --retry 3 https://raw.githubusercontent.com/quickjs-ng/quickjs/v0.18.0/LICENSE -o licencas/QuickJS.txt
curl -fsSL --retry 3 https://raw.githubusercontent.com/yt-dlp/yt-dlp/2026.12.12/LICENSE -o licencas/yt-dlp.txt
curl -fsSL --retry 3 https://raw.githubusercontent.com/FFmpeg/FFmpeg/n6.1.4/COPYING.LGPLv2.1 -o licencas/FFmpeg.txt
cp ../../THIRD_PARTY.md licencas/KPlayer-Third-Party.txt
