#!/usr/bin/env bash
# From the project root on Ubuntu 24.04, after compiling and unpacking data.tar.gz.
set -euo pipefail
umask 022
version=${1:?expected version}
[[ $version =~ ^[0-9]+(\.[0-9]+)+$ ]] || exit 2
out=$(realpath -m "${2:?expected output directory}")
mkdir -p build "$out"
work=$(mktemp -d "$PWD/build/linux.XXXXXXXX")
name=globe-$version-linux
stage=$work/$name
mkdir -p "$stage"/{.data,.shaders,assets,lib,licenses}
install -m755 Globe GlobeServer "$stage/"
install -m644 .data/{earth.map,installed} "$stage/.data/"
install -m644 .shaders/{planet,ui}.{vert,frag}.spv "$stage/.shaders/"
cp -R assets/fonts assets/art "$stage/assets/"
test -s "$stage/assets/art/landscapes.png"
for font in Regular Bold Mono Serif; do test -s "$stage/assets/fonts/$font.ttf"; done
install -m644 LICENSE NOTICE.md install/icon.png "$stage/"
if [[ -f /tmp/globe-sdl/LICENSE.txt ]]; then
    install -m644 /tmp/globe-sdl/LICENSE.txt "$stage/licenses/SDL3.txt"
fi
printf '%s\n' "$version" > "$stage/VERSION"
ln -s Globe "$stage/globe"
ln -s GlobeServer "$stage/globe-server"

# ldd lists dependencies recursively. The host supplies glibc, the loader and GPU drivers.
export LD_LIBRARY_PATH="/usr/local/lib:/usr/local/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
for exe in Globe GlobeServer; do ldd "$stage/$exe"; done > "$work/imports"
if grep 'not found' "$work/imports"; then exit 1; fi
awk '$2 == "=>" && $3 ~ /^\// {print $1, $3}' "$work/imports" | sort -u |
while read -r soname source; do
    case "$soname" in
        libc.so.*|libm.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libresolv.so.*|libutil.so.*) continue ;;
    esac
    install -m755 "$source" "$stage/lib/$soname"
    patchelf --set-rpath '$ORIGIN' "$stage/lib/$soname"
    owner=$(dpkg-query -S "$(realpath "$source")" 2>/dev/null | cut -d: -f1 | head -1 || true)
    if [[ -n $owner && -f /usr/share/doc/$owner/copyright ]]; then
        cp -L "/usr/share/doc/$owner/copyright" "$stage/licenses/$owner.txt"
    fi
done
for exe in Globe GlobeServer; do
    patchelf --set-rpath '$ORIGIN/lib' "$stage/$exe"
    env -u LD_LIBRARY_PATH ldd "$stage/$exe" > "$work/$exe.libs"
    if grep 'not found' "$work/$exe.libs"; then exit 1; fi
done
for dep in SDL3 zmq sodium png freetype; do
    grep -F "$stage/lib/lib$dep" "$work/Globe.libs"
done
tar -czf "$out/$name-x86_64.tar.gz" -C "$work" "$name"

app=$work/AppDir
cp -al "$stage" "$app"
cat > "$app/AppRun" <<'RUN'
#!/bin/sh
exec "$(dirname "$0")/Globe" "$@"
RUN
chmod 755 "$app/AppRun"
cp install/linux/globe.desktop "$app/"
desktop-file-validate "$app/globe.desktop"
convert install/icon.png -resize 256x256 "$app/globe.png"
ln -s globe.png "$app/.DirIcon"
ARCH=x86_64 VERSION="$version" APPIMAGE_EXTRACT_AND_RUN=1 "${APPIMAGETOOL:?}" --no-appstream \
    "$app" "$out/globe-$version-x86_64.AppImage"

root=$work/payload
mkdir -p "$root/usr"/{bin,lib,share/doc/globe}
cp -al "$stage" "$root/usr/lib/globe"
ln -s ../lib/globe/Globe "$root/usr/bin/globe"
ln -s ../lib/globe/GlobeServer "$root/usr/bin/globe-server"
cat LICENSE NOTICE.md > "$root/usr/share/doc/globe/copyright"
install -Dm644 "$app/globe.desktop" "$root/usr/share/applications/globe.desktop"
install -Dm644 "$app/globe.png" "$root/usr/share/icons/hicolor/256x256/apps/globe.png"
rpmbuild -bb --define "_topdir $work" --define "_tmppath $work" \
    --define "game_version $version" install/linux/globe.spec
rpmfile=globe-$version-1.x86_64.rpm
rpm -qip "$work/RPMS/x86_64/$rpmfile"
mv "$work/RPMS/x86_64/$rpmfile" "$out/"

(
    cd "$root"
    cat > .PKGINFO <<INFO
pkgname = globe
pkgbase = globe
pkgver = $version-1
pkgdesc = Globe strategy game and dedicated server
url = https://github.com/Gyerchak/Globe-Game
builddate = $(date +%s)
packager = Gyerchak <Gyerchak@users.noreply.github.com>
size = $(du -sb usr | cut -f1)
arch = x86_64
license = MIT
depend = glibc>=2.39
depend = vulkan-icd-loader
depend = libx11
depend = libxkbcommon
depend = wayland
INFO
    owner=(--uid 0 --gid 0 --uname root --gname root)
    bsdtar -cf - "${owner[@]}" --format=mtree \
        --options='!all,use-set,type,uid,gid,mode,time,size,sha256,link' .PKGINFO usr | gzip -n > .MTREE
    arch="$out/globe-$version-1-x86_64.pkg.tar.zst"
    bsdtar -cf - "${owner[@]}" .PKGINFO .MTREE usr | zstd -q -T2 -3 > "$arch"
    bsdtar -xOf "$arch" .PKGINFO
    mkdir -p "$work/deb/DEBIAN"
    mv usr "$work/deb/"
    cd "$work/deb"
    cat > DEBIAN/control <<CONTROL
Package: globe
Version: $version-1
Section: games
Priority: optional
Architecture: amd64
Maintainer: Gyerchak <Gyerchak@users.noreply.github.com>
Installed-Size: $(du -sk usr | cut -f1)
Depends: libc6 (>= 2.39), libvulkan1, libx11-6, libxkbcommon0, libwayland-client0
Homepage: https://github.com/Gyerchak/Globe-Game
Description: Globe strategy game and dedicated server
 Includes the desktop client and world map for offline play.
CONTROL
    deb="$out/globe_${version}-1_amd64.deb"
    dpkg-deb --root-owner-group --threads-max=2 -Zzstd -z3 --build . "$deb"
    dpkg-deb -I "$deb"
)
bash install/linux/helper.sh "$version" "$out"
if [[ -e build/stage || -L build/stage ]]; then mv -T build/stage "$work/previous"; fi
mv -T "$stage" build/stage
