#!/usr/bin/env bash
set -euo pipefail
fail() { echo "$*" >&2; exit 1; }
case ${1:-} in
    ''|-h|--help)
        echo 'Usage: bash globe-container.sh VERSION_OR_ARCHIVE [client [--audio] | server [--advertise HOST]] [-- GAME_ARGS...]'
        echo 'Server listens on localhost TCP 38765 unless --advertise HOST publishes the port to the network.'
        exit 0 ;;
esac
version=$1
archive=
if [[ ${1##*/} =~ ^globe-(.+)-container-linux-x86_64\.tar\.gz$ ]]; then
    version=${BASH_REMATCH[1]}
    archive=$1
    [[ -r $archive ]] || fail "Cannot read $archive"
fi
[[ $version =~ ^[0-9]+(\.[0-9]+)+$ ]] || fail 'Use the release version or original archive filename.'
shift
mode=client
case ${1:-} in server|client) mode=$1; shift ;; esac
(( EUID != 0 )) || fail 'Run as your desktop user.'
if [[ -z ${ENGINE:-} ]]; then
    if command -v podman >/dev/null; then ENGINE=podman; else ENGINE=docker; fi
fi
[[ $ENGINE == podman || $ENGINE == docker ]] || fail 'Choose ENGINE=podman or ENGINE=docker.'
args=(run --rm --pull=never --cap-drop=ALL --security-opt=no-new-privileges --user "$EUID:$(id -g)")
if [[ $ENGINE == podman ]]; then args+=(--userns=keep-id); fi
data=${XDG_DATA_HOME:-$HOME/.local/share}/globe-container/$mode
[[ $data == /* ]] || fail 'XDG_DATA_HOME must be absolute.'
mkdir -p -m 700 "$data"
if [[ $mode == server ]]; then
    host=127.0.0.1
    mapping=127.0.0.1:38765:38765/tcp
    if [[ ${1:-} == --advertise ]]; then
        host=${2:?expected reachable hostname or IPv4 address}
        mapping=38765:38765/tcp
        shift 2
    fi
    if [[ ${1:-} == -- ]]; then shift; fi
    args+=(--entrypoint /opt/globe/GlobeServer -v "$data:/data:Z" -p "$mapping")
    echo "Invitation file: $data/room/invite.txt"
    set -- "$@" --bind 0.0.0.0 --port 38765 --advertise "$host" --room /data/room
else
    runtime=${XDG_RUNTIME_DIR:-/run/user/$EUID}
    if [[ ${1:-} == --audio ]]; then
        [[ -S $runtime/pulse/native ]] || fail 'PulseAudio socket unavailable.'
        args+=(-v "$runtime/pulse/native:/tmp/pulse:ro" -e PULSE_SERVER=unix:/tmp/pulse -e SDL_AUDIO_DRIVER=pulseaudio)
        shift
    fi
    if [[ ${1:-} == -- ]]; then shift; fi
    mkdir -p -m 700 "$data/runtime"
    args+=(-v "$data:/data" -e XDG_RUNTIME_DIR=/data/runtime)
    socket=${WAYLAND_DISPLAY:-wayland-0}
    [[ $socket == /* ]] || socket=$runtime/$socket
    if [[ -S $socket && ${SDL_VIDEO_DRIVER:-} != x11 ]]; then
        args+=(-v "$socket:/tmp/wayland:ro" -e WAYLAND_DISPLAY=/tmp/wayland -e SDL_VIDEO_DRIVER=wayland)
    elif [[ ${DISPLAY:-} =~ ^:([0-9]+)(\.[0-9]+)?$ ]]; then
        socket=/tmp/.X11-unix/X${BASH_REMATCH[1]}
        auth=${XAUTHORITY:-$HOME/.Xauthority}
        [[ -S $socket && -f $auth ]] || fail 'Check the local X11 display and Xauthority file.'
        args+=(-v "$socket:$socket:ro" -v "$auth:/tmp/Xauthority:ro" -e DISPLAY
               -e XAUTHORITY=/tmp/Xauthority -e "XAUTHLOCALHOSTNAME=$(uname -n)" -e SDL_VIDEO_DRIVER=x11)
    else
        fail 'No local Wayland or X11 display available.'
    fi
    for node in /dev/dri/renderD*; do
        [[ -c $node && -r $node && -w $node ]] || continue
        args+=(--device "$node:$node:rw")
        if [[ $ENGINE == docker ]]; then args+=(--group-add "$(stat -c %g "$node")"); fi
    done
    if [[ $ENGINE == podman ]]; then args+=(--group-add keep-groups); fi
fi
if [[ -n $archive ]]; then "$ENGINE" load -i "$archive"; fi
exec "$ENGINE" "${args[@]}" "globe:$version" "$@"
