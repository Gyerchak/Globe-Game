#!/usr/bin/env bash
# Run again on the assembled release directory to include the Docker downloads.
set -euo pipefail
version=${1:?expected version}
[[ $version =~ ^[0-9]+(\.[0-9]+)+$ ]] || exit 2
out=${2:?expected output directory}
files=("globe-$version-x86_64.AppImage" "globe-$version-linux-x86_64.tar.gz"
       "globe-$version-1-x86_64.pkg.tar.zst" "globe_${version}-1_amd64.deb" "globe-$version-1.x86_64.rpm")
if [[ -f $out/globe-container.sh ]]; then
    files+=(globe-container.sh "globe-$version-container-linux-x86_64.tar.gz")
fi
{
    echo '#!/usr/bin/env bash'
    echo 'set -euo pipefail'
    echo "version=$version"
    echo 'declare -A hashes'
    for file in "${files[@]}"; do
        digest=$(sha256sum "$out/$file")
        printf 'hashes[%s]=%s\n' "$file" "${digest%% *}"
    done
    cat install/linux/get.sh
} > "$out/globe-linux.sh"
bash -n "$out/globe-linux.sh"
chmod 755 "$out/globe-linux.sh"
