#!/bin/bash
# KPlayer v3.5.10 - dArkOS / Arch R / Debian 13 ARM64 / PortMaster
KPLAYER_VERSION="3.5.10"
script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)" || exit 1
GAMEDIR="$script_dir/kplayer"
cd "$GAMEDIR" || exit 1
if [ -d "$GAMEDIR/.kplayer-rollback" ]; then
    python3 "$GAMEDIR/updater.py" recover || exit 1
    exec bash "$script_dir/KPlayer.sh"
fi
exec 3>&2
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
    /storage/.config/PortMaster \
    "$HOME/.config/PortMaster" \
    "$script_dir/PortMaster" \
    /storage/roms/ports/PortMaster \
    /roms/ports/PortMaster \
    /roms2/ports/PortMaster; do
    if [ -f "$candidate/control.txt" ]; then controlfolder="$candidate"; break; fi
done
if [ -z "$controlfolder" ]; then
    printf 'PortMaster/control.txt nao encontrado.\n' | tee /dev/fd/3 2>/dev/null || printf 'PortMaster/control.txt nao encontrado.\n'
    exit 1
fi
source "$controlfolder/control.txt"
if [ -n "${CFW_NAME:-}" ] && [ -f "$controlfolder/mod_${CFW_NAME}.txt" ]; then
    source "$controlfolder/mod_${CFW_NAME}.txt"
fi

# Deteccao automatica de Arch R (https://arch-r.io/pt-BR/docs/technical/ & /docs/ports-dev/)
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
    if [ -z "${XDG_RUNTIME_DIR:-}" ] && [ -d /var/run/0-runtime-dir ]; then
        export XDG_RUNTIME_DIR="/var/run/0-runtime-dir"
    fi
    export KPLAYER_CFW="archr"
    if [ -n "${WAYLAND_DISPLAY:-}" ]; then
        case "${SDL_VIDEODRIVER:-}" in
            ""|kmsdrm) export SDL_VIDEODRIVER=wayland ;;
        esac
    fi
    printf 'Sistema detectado: Arch R (Wayland / PipeWire / PortMaster)\n'
elif [ -n "${CFW_NAME:-}" ]; then
    export KPLAYER_CFW="$CFW_NAME"
fi

get_controls
if [ -n "${sdl_controllerconfig:-}" ]; then export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"; fi
if [ -n "${DISPLAY_WIDTH:-}" ]; then export KPLAYER_DISPLAY_W="$DISPLAY_WIDTH"; fi
if [ -n "${DISPLAY_HEIGHT:-}" ]; then export KPLAYER_DISPLAY_H="$DISPLAY_HEIGHT"; fi
if [ -n "${DEVICE_NAME:-}" ]; then export KPLAYER_DEVICE="$DEVICE_NAME"; fi
if [ -z "${GPTOKEYB:-}" ]; then
    for _gk in "$controlfolder/gptokeyb" "$controlfolder/gptokeyb2" /usr/bin/gptokeyb; do
        if [ -x "$_gk" ]; then GPTOKEYB="$_gk"; break; fi
    done
fi
if [ -z "${GPTOKEYB:-}" ]; then
    printf 'Aviso: GPTOKEYB nao foi definido pelo PortMaster; continuando sem remapeamento.\n'
fi

# Motor VLC recompilado para este port; prioriza plugins do SO no dArkOS e bundle proprio no Arch R.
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
    vlc_candidates="/usr/lib/aarch64-linux-gnu/vlc/plugins $GAMEDIR/lib/vlc/plugins /usr/lib/vlc/plugins"
fi
for vdir in $vlc_candidates; do
    if [ -d "$vdir" ]; then
        kp_vlc_plugins="$vdir"
        break
    fi
done
if [ -z "$kp_vlc_plugins" ]; then
    if [ "$IS_ARCHR" -eq 1 ]; then
        kp_vlc_plugins="$GAMEDIR/lib/vlc/plugins"
    else
        kp_vlc_plugins="/usr/lib/aarch64-linux-gnu/vlc/plugins"
    fi
fi
export VLC_PLUGIN_PATH="$kp_vlc_plugins"
if [ -d "$GAMEDIR/share/vlc" ]; then
    export VLC_DATA_PATH="$GAMEDIR/share/vlc"
else
    export VLC_DATA_PATH="/usr/share/vlc"
fi

# Backend de áudio: usa ALSA por padrão fora do Arch R e segue o
# servidor PulseAudio/PipeWire quando a saída padrão é Bluetooth.
kp_aout="alsa"
if [ "$IS_ARCHR" -eq 1 ]; then
    kp_pulse_sock=""
    for _ps in \
        "${XDG_RUNTIME_DIR:-}/pulse/native" \
        /var/run/0-runtime-dir/pulse/native \
        /run/user/*/pulse/native; do
        if [ -n "$_ps" ] && [ -S "$_ps" ]; then
            kp_pulse_sock="$_ps"
            break
        fi
    done
    kp_pipewire_sock=""
    for _pw in \
        "${XDG_RUNTIME_DIR:-}/pipewire-0" \
        /var/run/0-runtime-dir/pipewire-0 \
        /run/user/*/pipewire-0; do
        if [ -n "$_pw" ] && [ -S "$_pw" ]; then
            kp_pipewire_sock="$_pw"
            break
        fi
    done
    if [ -n "$kp_pulse_sock" ]; then
        if [ -z "${PULSE_SERVER:-}" ]; then
            export PULSE_SERVER="unix:$kp_pulse_sock"
        fi
        if [ -z "${SDL_AUDIODRIVER:-}" ]; then
            export SDL_AUDIODRIVER="pulseaudio"
        fi
    elif [ -n "$kp_pipewire_sock" ] && [ -z "${SDL_AUDIODRIVER:-}" ]; then
        export SDL_AUDIODRIVER="pulseaudio"
    fi
    if [ -n "$kp_pulse_sock" ] && [ -f "$VLC_PLUGIN_PATH/audio_output/libpulse_plugin.so" ]; then
        kp_aout="pulse"
    elif [ -f "$VLC_PLUGIN_PATH/audio_output/libamem_plugin.so" ]; then
        kp_aout="amem"
    elif [ -f "$VLC_PLUGIN_PATH/audio_output/libalsa_plugin.so" ]; then
        kp_aout="alsa"
    fi
else
    if [ ! -f "$VLC_PLUGIN_PATH/audio_output/libalsa_plugin.so" ] && [ -f "$VLC_PLUGIN_PATH/audio_output/libamem_plugin.so" ]; then
        kp_aout="amem"
    fi
    if [ -z "${KPLAYER_AOUT:-}" ] && command -v pactl >/dev/null 2>&1 &&
        command -v timeout >/dev/null 2>&1; then
        kp_default_sink=$(timeout 2s pactl get-default-sink 2>/dev/null || true)
        case "$kp_default_sink" in
            bluez_*)
                if [ -f "$VLC_PLUGIN_PATH/audio_output/libpulse_plugin.so" ]; then
                    kp_aout="pulse"
                elif [ -f "$VLC_PLUGIN_PATH/audio_output/libamem_plugin.so" ]; then
                    kp_aout="amem"
                    export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-pulseaudio}"
                fi
                if [ "$kp_aout" != "alsa" ] && [ -z "${PULSE_SERVER:-}" ]; then
                    kp_pulse_server=$(timeout 2s env LC_ALL=C pactl info 2>/dev/null |
                        sed -n 's/^Server String: //p')
                    if [ -n "$kp_pulse_server" ]; then
                        export PULSE_SERVER="$kp_pulse_server"
                    fi
                fi
                ;;
        esac
    fi
fi
export KPLAYER_AOUT="${KPLAYER_AOUT:-$kp_aout}"
printf 'Ambiente: CFW=%s WAYLAND=%s SDL_VIDEO=%s SDL_AUDIO=%s AOUT=%s VLC_PLUGINS=%s\n' \
    "${KPLAYER_CFW:-unknown}" "${WAYLAND_DISPLAY:-none}" "${SDL_VIDEODRIVER:-auto}" \
    "${SDL_AUDIODRIVER:-auto}" "$KPLAYER_AOUT" "$VLC_PLUGIN_PATH"

MAIN_LOCK="/dev/shm/kplayer-main.lock"
printf '%s\n' "$$" > "$MAIN_LOCK" 2>/dev/null || true
start_mapper() {
    if [ -n "${GPTOKEYB:-}" ]; then
        $GPTOKEYB "kplayer" -c "$GAMEDIR/kplayer.gptk" &
        mapper_pid=$!
    fi
}
stop_mapper() {
    if [ -n "${mapper_pid:-}" ]; then
        kill "$mapper_pid" 2>/dev/null || true
        wait "$mapper_pid" 2>/dev/null || true
        mapper_pid=""
    fi
}
cleanup() {
    rm -f "$MAIN_LOCK" 2>/dev/null || true
    stop_mapper
    if declare -f pm_finish >/dev/null 2>&1; then
        pm_finish 2>/dev/null || true
    fi
    if [ "$IS_ARCHR" -eq 0 ] && command -v systemctl >/dev/null 2>&1; then
        $ESUDO systemctl restart oga_events 2>/dev/null || true
    fi
    if [ -z "${WAYLAND_DISPLAY:-}" ] && [ -w /dev/tty0 ]; then
        printf '\033c' > /dev/tty0
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
chmod +x ./kplayer ./updater.py ./iptv_fetch.py ./football_fetch.py ./weather_fetch.py ./news_fetch.py ./youtube_fetch.py ./yt_extras.py ./yt-dlp ./qjs ./kp-ffmpeg ./file_ops.py ./bg_audio.py ./system_inject.py ./pdf_ops.py ./wifi_transfer.py ./system_tools.py ./ports_manager.py ./awesome_apis.py ./7zzs 2>/dev/null || true
if ! ./kplayer --check; then
    printf 'Falha na verificacao ./kplayer --check (consulte %s/log.txt)\n' "$GAMEDIR" >&3 2>/dev/null || true
    exit 1
fi
# Se houver daemon minimizado (codigo 44), pede encerramento limpo via IPC antes de assumir o audio
# A unidade instalada usa Restart=always. Ela já cede o áudio ao MAIN_LOCK.
kp_bg_resident() {
    command -v systemctl >/dev/null 2>&1 &&
        systemctl is-active --quiet kplayer-miniplayer.service 2>/dev/null
}
kp_bg_ready() {
    python3 "$GAMEDIR/bg_audio.py" ready "$GAMEDIR/.bg-minimize.json"
}
if ! kp_bg_resident && { ./kplayer --bg-ctl QUIT >/dev/null 2>&1 ||
    { [ -n "${ESUDO:-}" ] && $ESUDO ./kplayer --bg-ctl QUIT >/dev/null 2>&1; }; }; then
    for ((attempt=0; attempt<30; attempt++)); do
        [ -S "${KPLAYER_BG_SOCK:-/dev/shm/kplayer-bg.sock}" ] || break
        sleep 0.1
    done
fi
ES_CFG="${HOME:-/home/ark}/.emulationstation/es_settings.cfg"
[ -f "$ES_CFG" ] || ES_CFG="/home/ark/.emulationstation/es_settings.cfg"
ES_BGM_ORIG="$GAMEDIR/.es_music.orig"
kp_es_set_bgm() {
    local target="$1"
    [ -f "$ES_CFG" ] || return 0
    # O launcher pode pertencer ao grupo do ES. A tarefa que o reinicia precisa sobreviver ao stop.
    local update='
        cfg=$1
        target=$2
        if [ "$3" = restart ]; then
            admin=()
            if [ "$(id -u)" != 0 ]; then admin=(sudo -n); fi
            "${admin[@]}" systemctl stop emulationstation || exit 1
            restart_es() { "${admin[@]}" systemctl start emulationstation; }
            trap restart_es EXIT
        fi
        sed -i "/name=\"audio\.bgmusic\"/d" "$cfg" || exit 1
        if [ "$target" != absent ]; then
            printf "<bool name=\"audio.bgmusic\" value=\"%s\" />\n" "$target" >> "$cfg"
        fi
    '
    if command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet emulationstation 2>/dev/null; then
        $ESUDO systemd-run --quiet --collect --no-block --uid="$(id -u)" --gid="$(id -g)" \
            /bin/bash -c "${update//\$/\$\$}" kplayer-es "$ES_CFG" "$target" restart
    else
        /bin/bash -c "$update" kplayer-es "$ES_CFG" "$target" offline
    fi
}
minimized_bg=0
start_mapper
if declare -f pm_platform_helper >/dev/null 2>&1; then
    pm_platform_helper "$GAMEDIR/kplayer" || true
fi
while true; do
    chmod +x ./kplayer ./updater.py ./iptv_fetch.py ./football_fetch.py ./weather_fetch.py ./news_fetch.py ./youtube_fetch.py ./yt_extras.py ./yt-dlp ./qjs ./kp-ffmpeg ./file_ops.py ./bg_audio.py ./system_inject.py ./pdf_ops.py ./wifi_transfer.py ./system_tools.py ./ports_manager.py ./awesome_apis.py ./7zzs 2>/dev/null || true
    printf '%s\n' "$$" > "$MAIN_LOCK" 2>/dev/null || true
    ./kplayer
    result=$?
    if [ "$result" -eq 42 ]; then
        printf 'K PLAYER atualizado com sucesso — reiniciando automaticamente...\n'
        stop_mapper
        trap - EXIT
        sleep 1
        if [ -f "$script_dir/KPlayer.sh" ]; then
            exec bash "$script_dir/KPlayer.sh"
        fi
        # Fallback seguro caso KPlayer.sh tenha sido movido: reinicia diretamente o binario
        trap cleanup EXIT
        start_mapper
        if declare -f pm_platform_helper >/dev/null 2>&1; then
            pm_platform_helper "$GAMEDIR/kplayer" || true
        fi
        continue
    fi
    if [ "$result" -eq 43 ] && [ -f "$GAMEDIR/.bg-launch.json" ]; then
        printf 'K PLAYER iniciando port com Mini-Player nativo e retorno automatico...\n'
        stop_mapper
        python3 "$GAMEDIR/bg_audio.py" run "$GAMEDIR/.bg-launch.json" || true
        rm -f "$GAMEDIR/.bg-launch.json" 2>/dev/null || true
        start_mapper
        if declare -f pm_platform_helper >/dev/null 2>&1; then
            pm_platform_helper "$GAMEDIR/kplayer" || true
        fi
        continue
    fi
    if [ "$result" -eq 44 ] && [ -f "$GAMEDIR/.bg-minimize.json" ]; then
        stop_mapper
        bg_kind=resident
        if kp_bg_resident; then
            # Publicar a nova fila antes de devolver a saída de áudio ao serviço.
            if ! python3 "$GAMEDIR/system_inject.py" sync-audio "$GAMEDIR/.bg-minimize.json"; then
                printf 'Falha ao transferir a fila ao serviço. Reabrindo o player.\n'
                start_mapper
                continue
            fi
            rm -f "$MAIN_LOCK"
        else
            rm -f "$MAIN_LOCK"
            bg_kind=systemd
            export KPLAYER_BG_AOUT="$KPLAYER_AOUT"
            export KPLAYER_GAMEDIR="$GAMEDIR"
            bg_env=()
            for var in HOME LD_LIBRARY_PATH VLC_PLUGIN_PATH VLC_DATA_PATH KPLAYER_GAMEDIR KPLAYER_BG_AOUT KPLAYER_BG_SOCK SDL_AUDIODRIVER XDG_RUNTIME_DIR PULSE_SERVER PULSE_COOKIE; do
                [ -n "${!var:-}" ] && bg_env+=(-E "$var=${!var}")
            done
            bg_cmd=("$GAMEDIR/kplayer" --bg-audio "$GAMEDIR/.bg-minimize.json" 0)
            if ! { command -v systemd-run >/dev/null 2>&1 &&
                   $ESUDO systemd-run --quiet --collect --unit=kplayer-bg --uid="$(id -u)" --gid="$(id -g)" \
                       --working-directory="$GAMEDIR" "${bg_env[@]}" "${bg_cmd[@]}"; }; then
                bg_kind=setsid
                setsid "${bg_cmd[@]}" >/dev/null 2>&1 < /dev/null &
            fi
        fi
        if ! kp_bg_ready; then
            printf 'Mini-Player sem confirmação de áudio (%s). Confira miniplayer.log.\n' "$bg_kind"
            result=1
            break
        fi
        minimized_bg=1
        printf 'K PLAYER minimizado (%s, IPC confirmado).\n' "$bg_kind"
        # Um fallback setsid ainda pode pertencer ao grupo do EmulationStation.
        if [ "$bg_kind" = systemd ] && [ -f "$ES_CFG" ] && [ ! -f "$ES_BGM_ORIG" ]; then
            cur_bgm="$(grep -o 'audio.bgmusic" value="[a-z]*' "$ES_CFG" 2>/dev/null | sed 's/.*"//' | head -n1)"
            if [ "${cur_bgm:-absent}" = "true" ] && printf '%s\n' "${cur_bgm:-absent}" > "$ES_BGM_ORIG"; then
                kp_es_set_bgm "false"
            fi
        fi
        result=0
        break
    fi
    break
done
if [ "$minimized_bg" -eq 0 ] && [ -f "$ES_BGM_ORIG" ] && [ ! -S /dev/shm/kplayer-bg.sock ]; then
    orig_bgm="$(cat "$ES_BGM_ORIG" 2>/dev/null || true)"
    if { [ "$orig_bgm" = true ] || [ "$orig_bgm" = absent ]; } &&
       grep -q 'name="audio.bgmusic" value="false"' "$ES_CFG" 2>/dev/null; then
        kp_es_set_bgm "$orig_bgm" && rm -f "$ES_BGM_ORIG"
    else
        rm -f "$ES_BGM_ORIG"
    fi
fi
printf 'K PLAYER finalizado: codigo %s\n' "$result"
if [ "$result" -ne 0 ]; then
    tail -n 20 "$GAMEDIR/log.txt" >&3 2>/dev/null || true
fi
exit "$result"
