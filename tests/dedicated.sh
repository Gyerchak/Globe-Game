#!/bin/sh
set -eu
# No account, fixed port or real game saves. The test only binds loopback.
root=$(mktemp -d .obj/dedicated.XXXXXX)
./GlobeServer --bind 127.0.0.1 --port 0 --room "$root/host" >"$root/server.log" 2>&1 &
server=$!
stop_server() {
    kill -TERM "$server" 2>/dev/null || true
    wait "$server" || true
}
trap stop_server EXIT
tries=0
while [ ! -s "$root/host/invite.txt" ]; do
    if ! kill -0 "$server" 2>/dev/null || [ "$tries" -ge 100 ]; then
        cat "$root/server.log" >&2
        exit 1
    fi
    tries=$((tries+1))
    sleep 0.05
done
.obj/online-tests "$root/players" "$root/host/invite.txt"
