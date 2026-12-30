#!/usr/bin/env bash
# Run in MSYS2 UCRT64 at the checkout root with the shared data archive.
set -euo pipefail
mkdir game
tar -xzf data.tar.gz -C game
cp -R assets/art game/assets/
test -s game/assets/art/landscapes.png
magick install/icon.png -define icon:auto-resize=256,128,64,48,32,16 game/globe.ico
printf '1 ICON "game/globe.ico"\n' > globe.rc
windres globe.rc -O coff -o globe.res
common=(-std=c++23 -O2 -DNDEBUG -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -Isrc -s
        src/net/*.cpp src/game/game.cpp)
network=(-liphlpapi -lws2_32 -ladvapi32)
g++ "${common[@]}" src/*.cpp src/render/*.cpp globe.res -mwindows -o game/Globe.exe \
    $(pkg-config --cflags --libs sdl3 freetype2 libpng libzmq libsodium) "${network[@]}"
g++ "${common[@]}" src/{planet,sandbox,strategy,society,provinces,dynasty,dispatch,academy,treasury}.cpp server/main.cpp -o game/GlobeServer.exe \
    $(pkg-config --cflags --libs libzmq libsodium) "${network[@]}"

# Traverse the PE import tables without launching either program.
queue=(game/*.exe)
for ((index=0; index<${#queue[@]}; ++index)); do
    objdump -p "${queue[index]}" | awk '/DLL Name:/ {print $3}' > imports.txt
    while read -r lib; do
        if [[ -f /ucrt64/bin/$lib && ! -f game/$lib ]]; then
            cp "/ucrt64/bin/$lib" game/
            queue+=("game/$lib")
        fi
    done < imports.txt
done
test -s game/SDL3.dll
test -s game/.data/earth.map
