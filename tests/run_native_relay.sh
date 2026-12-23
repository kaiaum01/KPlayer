#!/bin/bash
# Run from the repository root with output/test-native already built.
set -euo pipefail
bash tests/prepare_youtube_test.sh
: > output/test-relay.txt
python3 tests/yt_fixture.py &
fixture_pid=$!
trap 'kill "$fixture_pid" 2>/dev/null || true; wait "$fixture_pid" 2>/dev/null || true' EXIT
for n in {1..50}; do
  if [[ -n "$(sed -n '3p' output/test-relay.txt)" ]]; then break; fi
  sleep 0.1
done
KP_TEST_DECODE="$(head -n 1 output/test-relay.txt)"
KP_TEST_AUDIO="$(sed -n '3p' output/test-relay.txt)"
if [[ -z "$KP_TEST_DECODE" || -z "$KP_TEST_AUDIO" ]]; then
  echo "YouTube test relay did not provide both stream URLs" >&2
  exit 1
fi
export KP_TEST_DECODE KP_TEST_AUDIO
(cd ports/kplayer && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 ../../output/test-native)
