#!/bin/sh
set -eu
# No account, fixed port or real game saves. Only bind loopback.
root=$(mktemp -d .obj/dedicated.XXXXXX)
stop_server() {
    kill -TERM "$server" 2>/dev/null || true
    wait "$server" || true
}
exercise_host() {
    suite=$1
    shift
    room=$root/$suite
    ./GlobeServer --bind 127.0.0.1 --port 0 --room "$room" "$@" >"$root/$suite.log" 2>&1 &
    server=$!
    trap stop_server EXIT
    tries=0
    while [ ! -s "$room/invite.txt" ]; do
        if ! kill -0 "$server" 2>/dev/null || [ "$tries" -ge 100 ]; then
            cat "$root/$suite.log" >&2
            exit 1
        fi
        tries=$((tries+1))
        sleep 0.05
    done
    ".obj/$suite-tests" "$room/players" "$room/invite.txt"
    stop_server
    trap - EXIT
}
exercise_host online
exercise_host council-online --council 1836
