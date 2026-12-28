# helper.sh prefixes the published script with version and release checksums.
case ${1:-} in
    arch|debian|ubuntu|fedora|appimage|portable|container|server) mode=$1; shift ;;
    *) echo 'Usage: bash globe-linux.sh arch|debian|ubuntu|fedora|appimage|portable|container|server [arguments]' >&2; exit 2 ;;
esac
(( EUID != 0 )) || { echo 'Run without sudo. Only the package manager needs it.' >&2; exit 1; }
base="https://github.com/Gyerchak/Globe-Game/releases/download/v$version"
cache="${XDG_CACHE_HOME:-$HOME/.cache}/globe/releases/$version"
mkdir -p "$cache"
fetch() {
    local file=$1 digest path temp
    digest=${hashes[$file]:?Missing checksum. Use the complete release helper.}
    path=$cache/$file
    if [[ -f $path ]] && sha256sum --status -c <<< "$digest  $path"; then return; fi
    temp=$(mktemp "$cache/download.XXXXXXXX")
    curl --proto '=https' --proto-redir '=https' -fL --retry 3 "$base/$file" -o "$temp"
    sha256sum -c <<< "$digest  $temp"
    mv -T "$temp" "$path"
}
case $mode in
    arch) file=globe-$version-1-x86_64.pkg.tar.zst; manager=(pacman -U) ;;
    debian|ubuntu) file=globe_${version}-1_amd64.deb; manager=(apt install) ;;
    fedora) file=globe-$version-1.x86_64.rpm; manager=(dnf install) ;;
    appimage)
        file=globe-$version-x86_64.AppImage
        fetch "$file"
        chmod u+x "$cache/$file"
        exec "$cache/$file" "$@" ;;
    portable)
        file=globe-$version-linux-x86_64.tar.gz
        fetch "$file"
        mkdir -p "$HOME/.local/opt"
        dir=$(mktemp -d "$HOME/.local/opt/globe.XXXXXXXX")
        tar -xzf "$cache/$file" --strip-components=1 -C "$dir"
        mkdir -p "$HOME/.local/bin"
        for program in globe globe-server; do
            link="$HOME/.local/bin/$program"
            if [[ -e $link || -L $link ]]; then
                [[ -L $link && $(readlink "$link") == "$HOME/.local/opt/globe."*/"$program" ]] ||
                    { echo "Keeping existing $link. Run $dir/$program instead." >&2; continue; }
            fi
            ln -sfnT "$dir/$program" "$link"
        done
        echo "Installed in $dir. Run $dir/globe."
        exit 0 ;;
    container|server)
        image=globe-$version-container-linux-x86_64.tar.gz
        fetch globe-container.sh
        fetch "$image"
        exec bash "$cache/globe-container.sh" "$cache/$image" "${mode/container/client}" "$@" ;;
esac
fetch "$file"
sudo "${manager[@]}" "$cache/$file"
