#!/usr/bin/env bash
set -euo pipefail
work=$(realpath "${1:?expected the prepared build directory}")
code=$(git rev-list --count HEAD)
if [[ -n ${ANDROID_KEYSTORE_B64:-} ]]; then
    export GLOBE_KEYSTORE="$work/release.jks"
    (umask 077; printf '%s' "$ANDROID_KEYSTORE_B64" | base64 --decode > "$GLOBE_KEYSTORE")
    unset ANDROID_KEYSTORE_B64
else
    echo "::warning::Using a temporary debug signature. Updates require the same signing key."
fi
(cd "$work" && bash gradlew --no-daemon assembleRelease -PglobeVersion="${VERSION:?}" -PglobeCode="$code")
mkdir -p out
apk="out/globe-$VERSION-android.apk"
cp "$work/app/build/outputs/apk/release/app-release.apk" "$apk"
tools=$(find "$ANDROID_HOME/build-tools" -name apksigner | sort -V | tail -1)
"$tools" verify "$apk"
unzip -Z1 "$apk" > "$work/entries"
for entry in lib/arm64-v8a/{libmain,libSDL3}.so assets/.data/earth.map assets/.data/installed \
             assets/.shaders/{planet,ui}.{vert,frag}.spv assets/assets/fonts/{Regular,Bold,Mono,Serif}.ttf \
             assets/assets/art/landscapes.png assets/LICENSE assets/NOTICE.md assets/licenses/{ZeroMQ,libsodium}.txt; do
    grep -Fx "$entry" "$work/entries" || { echo "Missing $entry" >&2; exit 1; }
done
