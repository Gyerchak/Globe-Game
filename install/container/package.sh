#!/usr/bin/env bash
set -euo pipefail
version=${1:?expected version}
[[ $version =~ ^[0-9]+(\.[0-9]+)+$ ]] || exit 2
out=${2:?expected output directory}
mkdir -p "$out" build
if [[ ! -d build/stage ]]; then
    mkdir build/stage
    tar -xzf "$out/globe-$version-linux-x86_64.tar.gz" --strip-components=1 -C build/stage
fi
[[ $(<build/stage/VERSION) == "$version" ]]
image=globe:$version
docker build --tag "$image" --file install/container/Dockerfile build/stage
docker save "$image" | gzip -1 > "$out/globe-$version-container-linux-x86_64.tar.gz"
install -m755 install/container/run.sh "$out/globe-container.sh"
