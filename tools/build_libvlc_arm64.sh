#!/bin/bash
# Cross-compiles patched libvlc.so.5, libvlccore.so.9, and self-contained core VLC 3.0.23 plugins
# for ARM64 R36S (dArkOS / Arch R). Never bundles GPU/Wayland/X11/EGL/GLES/GBM/Vulkan libs.
set -euo pipefail

base="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$base"

OUT_DIR="$base/ports/kplayer/lib"
PLUGINS_OUT="$OUT_DIR/vlc/plugins"
VLC_VERSION="3.0.23"
VLC_TARBALL="vlc-${VLC_VERSION}.tar.xz"
VLC_SHA256="e891cae6aa3ccda69bf94173d5105cbc55c7a7d9b1d21b9b21666e69eff3e7e0"

FORCE=0
if [ "${1:-}" = "--force" ]; then
  FORCE=1
fi

if [ "$FORCE" -eq 0 ] \
   && [ -s "$OUT_DIR/libvlc.so.5" ] \
   && [ -s "$OUT_DIR/libvlccore.so.9" ] \
   && [ -s "$PLUGINS_OUT/codec/libavcodec_plugin.so" ] \
   && [ -s "$PLUGINS_OUT/video_output/libvmem_plugin.so" ] \
   && [ -s "$PLUGINS_OUT/audio_output/libamem_plugin.so" ]; then
  echo "libvlc.so.5, libvlccore.so.9, and core ARM64 plugins already present in $OUT_DIR; skipping rebuild."
  file "$OUT_DIR/libvlc.so.5" "$OUT_DIR/libvlccore.so.9" || true
  exit 0
fi

WORK_DIR="${TMPDIR:-/tmp}/kplayer-vlc-arm64-$$"
trap 'rm -rf "$WORK_DIR"' EXIT
mkdir -p "$WORK_DIR/empty-pc" "$WORK_DIR/build" "$WORK_DIR/stage" "$OUT_DIR"

TAR_PATH="$base/upstream/$VLC_TARBALL"
NEED_DOWNLOAD=1
if [ -f "$TAR_PATH" ]; then
  ACTUAL_SHA="$(sha256sum "$TAR_PATH" | awk '{print $1}')"
  if [ "$ACTUAL_SHA" = "$VLC_SHA256" ]; then
    NEED_DOWNLOAD=0
  else
    echo "Local $TAR_PATH checksum mismatch ($ACTUAL_SHA); downloading official tarball..."
  fi
fi

if [ "$NEED_DOWNLOAD" -eq 1 ]; then
  TAR_PATH="$WORK_DIR/$VLC_TARBALL"
  curl -fSL --retry 3 --retry-delay 2 \
    "https://get.videolan.org/vlc/${VLC_VERSION}/${VLC_TARBALL}" \
    -o "$TAR_PATH" \
  || curl -fSL --retry 3 --retry-delay 2 \
    "https://download.videolan.org/pub/videolan/vlc/${VLC_VERSION}/${VLC_TARBALL}" \
    -o "$TAR_PATH"
  echo "${VLC_SHA256}  ${TAR_PATH}" | sha256sum -c -
fi

tar --no-same-owner -xf "$TAR_PATH" -C "$WORK_DIR"
(
  cd "$WORK_DIR/vlc-${VLC_VERSION}"
  patch -p1 < "$base/patches/kplayer-vlc.patch"
)

JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

# Minimal software decoding for the standalone VLC build. No network or GPU stack.
curl -fsSL --retry 3 https://ffmpeg.org/releases/ffmpeg-6.1.4.tar.xz -o "$WORK_DIR/ffmpeg.tar.xz"
echo "a231e3d5742c44b1cdaebfb98ad7b6200d12763e0b6db9e1e2c5891f2c083a18  $WORK_DIR/ffmpeg.tar.xz" | sha256sum -c -
tar --no-same-owner -xf "$WORK_DIR/ffmpeg.tar.xz" -C "$WORK_DIR"
(
  cd "$WORK_DIR/ffmpeg-6.1.4"
  ./configure --prefix="$WORK_DIR/av" --enable-cross-compile --cross-prefix=aarch64-linux-gnu- \
    --target-os=linux --arch=aarch64 --disable-autodetect --disable-everything --disable-network \
    --disable-programs --disable-doc --disable-debug --disable-avdevice --disable-avfilter \
    --disable-avformat --enable-pic --enable-static --disable-shared --enable-small \
    --enable-decoder=h264,aac,aac_latm,mp3,opus,flac,vorbis,vp9 \
    --enable-parser=h264,aac,aac_latm,mpegaudio,opus,flac,vorbis,vp9
  make -j"$JOBS"
  make install
)

(
  cd "$WORK_DIR/build"
  export PKG_CONFIG_LIBDIR="$WORK_DIR/empty-pc"
  export PKG_CONFIG_PATH="$WORK_DIR/av/lib/pkgconfig"
  export PKG_CONFIG="pkg-config --static"
  export CC="${CC:-aarch64-linux-gnu-gcc}"
  export CXX="${CXX:-aarch64-linux-gnu-g++}"
  export AR="${AR:-aarch64-linux-gnu-ar}"
  export RANLIB="${RANLIB:-aarch64-linux-gnu-ranlib}"
  export STRIP="${STRIP:-aarch64-linux-gnu-strip}"
  export BUILDCC="${BUILDCC:-gcc}"
  export CFLAGS="-O2 -Wno-date-time"
  export CXXFLAGS="-O2 -Wno-date-time"

  ac_cv_header_zlib_h=no \
  ac_cv_header_png_h=no \
  ac_cv_header_jpeglib_h=no \
  ac_cv_header_bzlib_h=no \
  ac_cv_header_lzma_h=no \
  "../vlc-${VLC_VERSION}/configure" \
    --host=aarch64-linux-gnu \
    --prefix=/usr \
    --libdir=/usr/lib/aarch64-linux-gnu \
    --without-x \
    --disable-nls --disable-dbus --disable-lua --disable-qt --disable-skins2 --disable-vlc \
    --enable-avcodec --disable-avformat --enable-swscale --disable-a52 --disable-mad --disable-png --disable-jpeg \
    --disable-xcb --disable-xvideo --disable-glx --disable-wayland --disable-kms --disable-gles2 \
    --disable-v4l2 --disable-sout --disable-vlm \
    --disable-alsa --disable-libgcrypt --disable-gnutls --disable-freetype --disable-fribidi --disable-fontconfig

  make -j"$JOBS" -C compat
  make -j"$JOBS" -C src
  make -j"$JOBS" -C lib
  make -j"$JOBS" -C modules
  make -C src install-libLTLIBRARIES DESTDIR="$WORK_DIR/stage"
  make -C lib install-libLTLIBRARIES DESTDIR="$WORK_DIR/stage"
  make -C modules install DESTDIR="$WORK_DIR/stage"
)

cp -L "$WORK_DIR/stage/usr/lib/aarch64-linux-gnu/libvlc.so.5" "$OUT_DIR/libvlc.so.5"
cp -L "$WORK_DIR/stage/usr/lib/aarch64-linux-gnu/libvlccore.so.9" "$OUT_DIR/libvlccore.so.9"

STAGE_PLUGINS="$WORK_DIR/stage/usr/lib/aarch64-linux-gnu/vlc/plugins"
rm -rf "$PLUGINS_OUT"
mkdir -p "$PLUGINS_OUT"

# Copy only safe, non-GPU/non-display VLC plugin categories so Arch R works standalone without VLC installed.
for cat in access audio_filter audio_mixer audio_output codec demux logger meta_engine misc packetizer stream_filter video_chroma; do
  if [ -d "$STAGE_PLUGINS/$cat" ]; then
    mkdir -p "$PLUGINS_OUT/$cat"
    find "$STAGE_PLUGINS/$cat" -maxdepth 1 -type f -name '*.so' -exec cp -L {} "$PLUGINS_OUT/$cat/" \;
  fi
done
mkdir -p "$PLUGINS_OUT/video_output"
for vout in libvmem_plugin.so libvdummy_plugin.so; do
  if [ -f "$STAGE_PLUGINS/video_output/$vout" ]; then
    cp -L "$STAGE_PLUGINS/video_output/$vout" "$PLUGINS_OUT/video_output/$vout"
  fi
done

# Sanity check essential Arch R plugins
for req in \
  "$PLUGINS_OUT/codec/libavcodec_plugin.so" \
  "$PLUGINS_OUT/video_output/libvmem_plugin.so" \
  "$PLUGINS_OUT/audio_output/libamem_plugin.so" \
  "$PLUGINS_OUT/access/libfilesystem_plugin.so"; do
  if [ ! -s "$req" ]; then
    echo "ERROR: Required ARM64 VLC plugin missing: $req" >&2
    exit 1
  fi
done

if command -v "${STRIP:-aarch64-linux-gnu-strip}" >/dev/null 2>&1; then
  "${STRIP:-aarch64-linux-gnu-strip}" --strip-unneeded \
    "$OUT_DIR/libvlc.so.5" "$OUT_DIR/libvlccore.so.9" || true
  find "$PLUGINS_OUT" -type f -name '*.so' -exec "${STRIP:-aarch64-linux-gnu-strip}" --strip-unneeded {} + || true
fi

ls -lh "$OUT_DIR/libvlc.so.5" "$OUT_DIR/libvlccore.so.9"
echo "Bundled ARM64 VLC plugins: $(find "$PLUGINS_OUT" -type f -name '*.so' | wc -l) modules"
file "$OUT_DIR/libvlc.so.5" "$OUT_DIR/libvlccore.so.9" || true
