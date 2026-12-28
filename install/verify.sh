#!/usr/bin/env bash
set -euo pipefail
v=${1:?version}
cd "${2:?release directory}"
files=("globe-setup-$v.exe" "globe-$v-macos.dmg" "globe-$v-android.apk" "globe-$v-unsigned.ipa"
    "globe-$v-linux-x86_64.tar.gz" "globe-$v-x86_64.AppImage" "globe-$v-container-linux-x86_64.tar.gz"
    "globe-$v-1-x86_64.pkg.tar.zst" "globe_$v-1_amd64.deb" "globe-$v-1.x86_64.rpm"
    globe-container.sh globe-linux.sh)
for file in "${files[@]}"; do test -s "$file" || { echo "Missing $file" >&2; exit 1; }; done
test "$(find . -type f | wc -l)" = 12
sha256sum "${files[@]}" > SHA256SUMS
sha256sum -c SHA256SUMS
