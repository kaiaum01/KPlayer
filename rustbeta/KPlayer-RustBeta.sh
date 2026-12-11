#!/usr/bin/env bash
set -euo pipefail

beta_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
binary="$beta_dir/kplayer-rustbeta"
if [[ ! -x "$binary" ]]; then
    binary="$beta_dir/target/release/kplayer-rustbeta"
fi
if [[ ! -x "$binary" ]]; then
    printf '%s\n' 'Binário RustBeta ausente. Consulte rustbeta/README.md.' >&2
    exit 1
fi

if [[ -n "${sdl_controllerconfig:-}" ]]; then
    export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
fi
if [[ -d "$beta_dir/lib" ]]; then
    export LD_LIBRARY_PATH="$beta_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
if [[ -d "$beta_dir/lib/vlc/plugins" ]]; then
    export VLC_PLUGIN_PATH="${VLC_PLUGIN_PATH:-$beta_dir/lib/vlc/plugins}"
fi

export KPLAYER_RUSTBETA_FULLSCREEN=1
exec "$binary" "${1:-$beta_dir/midias}"
