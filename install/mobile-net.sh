#!/usr/bin/env bash
# Build the same TCP/CURVE stack as the desktop game into a target-only prefix.
# Run in a separate process to keep cross compiler flags out of CMake and Gradle.
set -euo pipefail
platform=${1:?expected android or ios}
mkdir -p "${2:?expected network build directory}"
cd "$2"
prefix="$PWD/prefix"
mkdir -p "$prefix/licenses"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" PKG_CONFIG_PATH=
case "$platform" in
    android)
        ndk=${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:?Android NDK required}}
        bin="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"
        host=aarch64-linux-android
        export CC="$bin/${host}26-clang" CXX="$bin/${host}26-clang++"
        export AR="$bin/llvm-ar" NM="$bin/llvm-nm" RANLIB="$bin/llvm-ranlib"
        export STRIP="$bin/llvm-strip" OBJDUMP="$bin/llvm-objdump" LD="$bin/ld.lld"
        export LDFLAGS="-Wl,-z,max-page-size=16384"
        ;;
    ios)
        host=aarch64-apple-darwin23
        export SDKROOT="$(xcrun --sdk iphoneos --show-sdk-path)"
        export CC="$(xcrun --sdk iphoneos --find clang)" CXX="$(xcrun --sdk iphoneos --find clang++)"
        export LDFLAGS="-arch arm64 -isysroot $SDKROOT -mios-version-min=17.0"
        ;;
    *) echo "Unsupported platform: $platform" >&2; exit 2 ;;
esac
export CFLAGS="-O2 -fPIC" CXXFLAGS="-O2 -fPIC -std=c++14"
if [[ $platform == ios ]]; then
    export CFLAGS="$CFLAGS $LDFLAGS" CXXFLAGS="$CXXFLAGS $LDFLAGS"
fi

source_release() {
    local url=$1 checksum=$2 archive=${1##*/}
    curl --proto '=https' --proto-redir '=https' --retry 3 -fsSL "$url" -o "$archive"
    printf '%s  %s\n' "$checksum" "$archive" | shasum -a 256 -c -
    tar -xzf "$archive"
}
source_release https://download.libsodium.org/libsodium/releases/libsodium-1.0.23.tar.gz \
    7a43b97568d3a6b6dbfe1ccef8f13a7a0a04d8ec06499c0353014d5bfe47adf4
source_release https://github.com/zeromq/libzmq/releases/download/v4.3.5/zeromq-4.3.5.tar.gz \
    6653ef5910f17954861fe72332e68b03ca6e4d9c7160eb3a8de5a5a913bfab43

# Explicitly distinguish the build machine from the target, even on Apple Silicon.
build=$(sh libsodium-1.0.23/build-aux/config.guess)
common=(--build="$build" --host="$host" --prefix="$prefix" --libdir="$prefix/lib"
        --disable-shared --enable-static --with-pic --disable-dependency-tracking)
(
    cd libsodium-1.0.23
    ./configure "${common[@]}" --disable-pie
    make -j3 install
    cp LICENSE "$prefix/licenses/libsodium.txt"
)
test "$(pkg-config --variable=prefix libsodium)" = "$prefix"
(
    cd zeromq-4.3.5
    ./configure "${common[@]}" --with-libsodium --enable-curve --disable-libsodium_randombytes_close \
        --without-docs --disable-Werror --disable-perf --disable-curve-keygen --disable-drafts \
        --disable-ws --disable-libbsd --disable-libunwind --with-poller=poll --with-api-poller=poll
    grep '^#define ZMQ_HAVE_CURVE 1' src/platform.hpp
    grep '^#define ZMQ_USE_LIBSODIUM 1' src/platform.hpp
    make -j3 src/libzmq.la
    cp src/.libs/libzmq.a "$prefix/lib/"
    cp include/zmq.h "$prefix/include/"
    cp LICENSE "$prefix/licenses/ZeroMQ.txt"
)
# Cross-link the public APIs, without running a target executable on the host.
cat > link-check.cpp <<'CPP'
#include <zmq.h>
#include <sodium.h>
int main() {
    char pub[41], secret[41];
    return sodium_init() < 0 || !zmq_has("curve") || zmq_curve_keypair(pub, secret);
}
CPP
"$CXX" $CXXFLAGS $LDFLAGS -I"$prefix/include" link-check.cpp \
    "$prefix/lib/libzmq.a" "$prefix/lib/libsodium.a" -o link-check
