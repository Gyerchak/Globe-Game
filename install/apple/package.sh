#!/usr/bin/env bash
# Run from the checkout after unpacking data.tar.gz into the game directory.
set -euo pipefail
platform=${1:?expected macos or ios}
version=${2:?expected x.y.z}
out=${3:?expected output folder}
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 2
mkdir -p "$out"
out=$(cd "$out" && pwd)
build="$out/build"
msl=(--msl --msl-version 20100 --msl-decoration-binding)
options=()
case "$platform" in
    ios)
        minimum=17.0
        bash install/mobile-net.sh ios "$out/network"
        options=(-DGLOBE_NET="$out/network/prefix" -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
        msl+=(--msl-ios)
        stage="$out/Payload"
        contents="$stage/Globe.app"
        resources=$contents
        ;;
    macos)
        # Match the Homebrew bottles installed on this runner.
        minimum="$(sw_vers -productVersion | cut -d. -f1).0"
        options=(-DCMAKE_PREFIX_PATH="$(brew --prefix)")
        stage="$out/disk"
        contents="$stage/Globe.app/Contents"
        resources="$contents/Resources"
        ;;
    *) exit 2 ;;
esac
cmake -S install/apple -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$minimum" "${options[@]}"
cmake --build "$build" --target Globe
mkdir "$stage"
app="$stage/Globe.app"
ditto "$build/Globe.app" "$app"
mkdir -p "$resources/.shaders" "$resources/.data" "$resources/assets"
cp .data/earth.map "$resources/.data/"
cp -R assets/fonts assets/art "$resources/assets/"
test -s "$resources/assets/art/landscapes.png"
cp NOTICE.md LICENSE "$resources/"
for font in Regular Bold Mono Serif; do test -s "$resources/assets/fonts/$font.ttf"; done
for shader in planet.vert planet.frag ui.vert ui.frag; do
    metal="$resources/.shaders/$shader.msl"
    spirv-cross ".shaders/$shader.spv" "${msl[@]}" --output "$metal"
    grep -q 'main0(' "$metal"
done
python3 install/apple/bundle.py "$platform" "$version" "$minimum" "$app"
plutil -lint "$contents/Info.plist"

if [[ $platform == ios ]]; then
    deps="$build/_deps"
    cp -R "$out/network/prefix/licenses" "$app/"
    cp "$deps/sdl-src/LICENSE.txt" "$app/SDL.txt"
    cp "$deps/freetype-src/docs/FTL.TXT" "$app/FreeType.txt"
    cp "$deps/libpng-src/LICENSE" "$app/libpng.txt"
    cp "$deps/glm-src/copying.txt" "$app/GLM.txt"
    lipo "$app/Globe" -verify_arch arm64
    if codesign -d "$app/Globe" 2>/dev/null; then
        codesign --remove-signature "$app/Globe"
    fi
    ipa="globe-$version-unsigned.ipa"
    (cd "$out" && zip -qr "$ipa" Payload && unzip -tq "$ipa")
else
    executable="$contents/MacOS/Globe"
    frameworks="$contents/Frameworks"
    mkdir -p "$frameworks"
    dylibbundler -od -b -x "$executable" -d "$frameworks/" -p '@executable_path/../Frameworks/' -s "$(brew --prefix)/lib"
    for binary in "$executable" "$frameworks"/*; do
        otool -l "$binary" | awk '/cmd LC_RPATH$/ {getline; getline; print $2}' > "$out/search-paths.txt"
        while read -r dir; do
            case "$dir" in
                /opt/homebrew/*|/usr/local/*) install_name_tool -delete_rpath "$dir" "$binary" ;;
            esac
        done < "$out/search-paths.txt"
        otool -L "$binary" > "$out/links.txt"
        if grep -E '/(opt/homebrew|usr/local)/' "$out/links.txt"; then exit 1; fi
    done
    codesign --force --sign - "$frameworks"/*
    codesign --force --sign - "$app"
    codesign --verify --deep --strict "$app"
    ln -s /Applications "$stage/Applications"
    printf 'Requires macOS %s or newer on %s. Drag Globe to Applications.\nThis build is ad hoc signed and has no Apple notarization.\n' \
        "$minimum" "$(uname -m)" > "$stage/Read me.txt"
    dmg="$out/globe-$version-macos.dmg"
    for attempt in 1 2 3; do
        hdiutil create -ov -format UDZO -srcfolder "$stage" -volname Globe "$dmg" && break
        [[ $attempt -lt 3 ]] || exit 1
        sleep 8
    done
    hdiutil verify "$dmg"
fi
