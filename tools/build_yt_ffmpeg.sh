#!/bin/bash
# Standalone player binary. Network input is limited to the loopback HTTP
# relay, which handles TLS and the selected stream's request headers.
set -euo pipefail
cd "$(dirname "$0")/.."
base=$PWD
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
curl -fsSL --retry 3 https://ffmpeg.org/releases/ffmpeg-6.1.4.tar.xz -o ffmpeg.tar.xz
echo "a231e3d5742c44b1cdaebfb98ad7b6200d12763e0b6db9e1e2c5891f2c083a18  ffmpeg.tar.xz" | sha256sum -c -
tar --no-same-owner -xf ffmpeg.tar.xz
cd ffmpeg-6.1.4
./configure --enable-cross-compile --cross-prefix=aarch64-linux-gnu- --target-os=linux --arch=aarch64 \
  --disable-autodetect --disable-everything --disable-ffplay --disable-ffprobe --enable-ffmpeg \
  --disable-doc --disable-debug --disable-avdevice --enable-small --enable-network \
  --enable-protocol=http,tcp,pipe,file --enable-demuxer=mov,matroska,avi,mp3,aac \
  --enable-decoder=h264,aac,mp3,opus,vorbis,vp9,mpeg4,hevc \
  --enable-parser=h264,aac,mpegaudio,opus,vorbis,vp9,mpeg4video,hevc \
  --enable-filter=scale,pad,fps,format,aresample,aformat,null,anull,trim,atrim \
  --enable-muxer=rawvideo,pcm_s16le --enable-encoder=rawvideo,pcm_s16le
make -j"$(nproc)" ffmpeg
install -m755 ffmpeg "$base/ports/kplayer/kp-ffmpeg"
