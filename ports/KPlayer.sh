#!/bin/bash
# KPlayer v2.2.1 - dArkOS / Arch R / Debian 13 ARM64 / PortMaster
KPLAYER_VERSION="2.2.1"
script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)" || exit 1
GAMEDIR="$script_dir/kplayer"
cd "$GAMEDIR" || exit 1
exec > "$GAMEDIR/log.txt" 2>&1
printf 'K PLAYER v%s nativo\n' "$KPLAYER_VERSION"
# Remove atalhos versionados antigos (KPlayer v*.sh) caso KPlayer.sh esteja ativo
if [ "$(basename -- "$0")" = "KPlayer.sh" ] && [ -f "$script_dir/KPlayer.sh" ]; then
    for old_sh in "$script_dir"/KPlayer\ v*.sh; do
        [ -f "$old_sh" ] && rm -f "$old_sh" 2>/dev/null || true
    done
fi
XDG_DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
controlfolder=""
for candidate in \
    /opt/system/Tools/PortMaster \
    /opt/tools/PortMaster \
    "$XDG_DATA_HOME/PortMaster" \
    "$script_dir/PortMaster" \
    /storage/roms/ports/PortMaster \
    /roms/ports/PortMaster \
    /roms2/ports/PortMaster; do
    if [ -f "$candidate/control.txt" ]; then controlfolder="$candidate"; break; fi
done
if [ -z "$controlfolder" ]; then
    printf 'PortMaster/control.txt nao encontrado.\n'; exit 1
fi
source "$controlfolder/control.txt"
if [ -n "${CFW_NAME:-}" ] && [ -f "$controlfolder/mod_${CFW_NAME}.txt" ]; then
    source "$controlfolder/mod_${CFW_NAME}.txt"
fi

# Deteccao automatica de Arch R (https://arch-r.io/pt-BR/docs/technical/)
IS_ARCHR=0
case "${CFW_NAME:-}" in
    [Aa]rch[Rr]*|[Aa]rch-[Rr]*) IS_ARCHR=1 ;;
esac
if [ "$IS_ARCHR" -eq 0 ] && [ -r /etc/os-release ]; then
    if grep -qiE '^(ID|NAME|PRETTY_NAME)=.*arch[ -]?r([^a-z0-9]|$)' /etc/os-release 2>/dev/null; then
        IS_ARCHR=1
    fi
fi
if [ "$IS_ARCHR" -eq 0 ] && { [ -x /usr/bin/archr-launcher ] || command -v archr-launcher >/dev/null 2>&1; }; then
    IS_ARCHR=1
fi
if [ "$IS_ARCHR" -eq 1 ]; then
    if [ -z "${CFW_NAME:-}" ] && [ -f "$controlfolder/mod_ArchR.txt" ]; then
        source "$controlfolder/mod_ArchR.txt"
    fi
    export KPLAYER_CFW="archr"
    printf 'Sistema detectado: Arch R (Wayland / PipeWire / PortMaster)\n'
elif [ -n "${CFW_NAME:-}" ]; then
    export KPLAYER_CFW="$CFW_NAME"
fi

get_controls
if [ -n "${sdl_controllerconfig:-}" ]; then export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"; fi
if [ -n "${DISPLAY_WIDTH:-}" ]; then export KPLAYER_DISPLAY_W="$DISPLAY_WIDTH"; fi
if [ -n "${DISPLAY_HEIGHT:-}" ]; then export KPLAYER_DISPLAY_H="$DISPLAY_HEIGHT"; fi
if [ -n "${DEVICE_NAME:-}" ]; then export KPLAYER_DEVICE="$DEVICE_NAME"; fi
if [ -z "${GPTOKEYB:-}" ]; then printf 'GPTOKEYB nao foi definido pelo PortMaster.\n'; exit 1; fi

# Motor VLC recompilado para este port; detecta plugins do Arch Linux ARM ou Debian 13.
unset PYTHON_VLC_LIB_PATH
export KPLAYER_GAMEDIR="$GAMEDIR"
export KPLAYER_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}"
export KPLAYER_DISABLE_OVERLAY="1"
kp_ld_path="$GAMEDIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [ -d /usr/lib/compat ]; then
    case ":$kp_ld_path:" in
        *:/usr/lib/compat:*) ;;
        *) kp_ld_path="$kp_ld_path:/usr/lib/compat" ;;
    esac
fi
export LD_LIBRARY_PATH="$kp_ld_path"

kp_vlc_plugins=""
if [ "$IS_ARCHR" -eq 1 ]; then
    vlc_candidates="$GAMEDIR/lib/vlc/plugins /usr/lib/vlc/plugins /usr/lib/aarch64-linux-gnu/vlc/plugins"
else
    vlc_candidates="$GAMEDIR/lib/vlc/plugins /usr/lib/aarch64-linux-gnu/vlc/plugins /usr/lib/vlc/plugins"
fi
for vdir in $vlc_candidates; do
    if [ -d "$vdir" ]; then
        kp_vlc_plugins="$vdir"
        break
    fi
done
if [ -z "$kp_vlc_plugins" ]; then
    if [ "$IS_ARCHR" -eq 1 ]; then
        kp_vlc_plugins="/usr/lib/vlc/plugins"
    else
        kp_vlc_plugins="/usr/lib/aarch64-linux-gnu/vlc/plugins"
    fi
fi
export VLC_PLUGIN_PATH="$kp_vlc_plugins"
export VLC_DATA_PATH="/usr/share/vlc"

# Backend de audio: usa PipeWire/PulseAudio no Arch R quando disponivel; ALSA no dArkOS/ArkOS.
kp_aout="alsa"
if [ "$IS_ARCHR" -eq 1 ]; then
    kp_pulse_sock=""
    if [ -n "${XDG_RUNTIME_DIR:-}" ] && [ -S "$XDG_RUNTIME_DIR/pulse/native" ]; then
        kp_pulse_sock="$XDG_RUNTIME_DIR/pulse/native"
    else
        for _ps in /run/user/*/pulse/native; do
            if [ -S "$_ps" ]; then
                kp_pulse_sock="$_ps"
                break
            fi
        done
    fi
    if [ -n "$kp_pulse_sock" ]; then
        if [ -z "${SDL_AUDIODRIVER:-}" ]; then
            export SDL_AUDIODRIVER="pulseaudio"
        fi
        if [ -f "$VLC_PLUGIN_PATH/audio_output/libpulse_plugin.so" ]; then
            kp_aout="pulse"
        fi
    fi
fi
export KPLAYER_AOUT="${KPLAYER_AOUT:-$kp_aout}"

MAIN_LOCK="/dev/shm/kplayer-main.lock"
printf '%s\n' "$$" > "$MAIN_LOCK" 2>/dev/null || true
cleanup() {
    rm -f "$MAIN_LOCK" 2>/dev/null || true
    if [ -n "${mapper_pid:-}" ]; then kill "$mapper_pid" 2>/dev/null || true; wait "$mapper_pid" 2>/dev/null || true; fi
    if [ "$IS_ARCHR" -eq 0 ] && command -v systemctl >/dev/null 2>&1; then $ESUDO systemctl restart oga_events 2>/dev/null || true; fi
    if [ -z "${WAYLAND_DISPLAY:-}" ] && [ -w /dev/tty0 ]; then printf '\033c' > /dev/tty0; fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
chmod +x ./kplayer ./updater.py ./iptv_fetch.py ./football_fetch.py ./weather_fetch.py ./news_fetch.py ./file_ops.py ./bg_audio.py ./system_inject.py ./pdf_ops.py ./wifi_transfer.py ./system_tools.py ./7zzs 2>/dev/null || true
./kplayer --check || exit 1
$GPTOKEYB "kplayer" -c "$GAMEDIR/kplayer.gptk" &
mapper_pid=$!
while true; do
    chmod +x ./kplayer ./updater.py ./iptv_fetch.py ./football_fetch.py ./weather_fetch.py ./news_fetch.py ./file_ops.py ./bg_audio.py ./system_inject.py ./pdf_ops.py ./wifi_transfer.py ./system_tools.py ./7zzs 2>/dev/null || true
    printf '%s\n' "$$" > "$MAIN_LOCK" 2>/dev/null || true
    ./kplayer
    result=$?
    if [ "$result" -eq 42 ]; then
        printf 'K PLAYER atualizado com sucesso — reiniciando automaticamente...\n'
        if [ -n "${mapper_pid:-}" ]; then kill "$mapper_pid" 2>/dev/null || true; wait "$mapper_pid" 2>/dev/null || true; fi
        trap - EXIT
        sleep 1
        if [ -f "$script_dir/KPlayer.sh" ]; then
            exec bash "$script_dir/KPlayer.sh"
        fi
        # Fallback seguro caso KPlayer.sh tenha sido movido: reinicia diretamente o binario
        trap cleanup EXIT
        $GPTOKEYB "kplayer" -c "$GAMEDIR/kplayer.gptk" &
        mapper_pid=$!
        continue
    fi
    if [ "$result" -eq 43 ] && [ -f "$GAMEDIR/.bg-launch.json" ]; then
        printf 'K PLAYER iniciando port com Mini-Player nativo e retorno automatico...\n'
        if [ -n "${mapper_pid:-}" ]; then kill "$mapper_pid" 2>/dev/null || true; wait "$mapper_pid" 2>/dev/null || true; mapper_pid=""; fi
        python3 "$GAMEDIR/bg_audio.py" run "$GAMEDIR/.bg-launch.json" || true
        rm -f "$GAMEDIR/.bg-launch.json" 2>/dev/null || true
        $GPTOKEYB "kplayer" -c "$GAMEDIR/kplayer.gptk" &
        mapper_pid=$!
        continue
    fi
    break
done
printf 'K PLAYER finalizado: codigo %s\n' "$result"
exit "$result"
