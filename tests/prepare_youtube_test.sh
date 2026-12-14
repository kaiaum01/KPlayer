#!/bin/bash
# Run the shipping AArch64 decoder from the SDL test, with synthetic media.
set -euo pipefail
ffmpeg -loglevel error -f lavfi -i testsrc2=size=320x180:rate=24 -f lavfi -i sine=frequency=440 \
  -t 2 -c:v libx264 -pix_fmt yuv420p -c:a aac -movflags +faststart -y output/test-yt.mp4
ffmpeg -loglevel error -i output/test-yt.mp4 -map 0:v -c copy -y output/test-video.mp4
ffmpeg -loglevel error -i output/test-yt.mp4 -map 0:a -c copy -y output/test-audio.m4a
cat >output/test-ffmpeg <<'EOF'
#!/bin/sh
exec qemu-aarch64 -L /usr/aarch64-linux-gnu ./kp-ffmpeg "$@"
EOF
chmod 755 output/test-ffmpeg
