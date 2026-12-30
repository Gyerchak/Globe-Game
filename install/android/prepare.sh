#!/usr/bin/env bash
# From the checkout root, provide an empty build directory and data.tar.gz.
set -euo pipefail
work=$(realpath -m "${1:?expected a build directory}")
ndk=${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:?Android NDK r28+ required}}
bash install/mobile-net.sh android "$work/network"
cmake -DGLOBE_NET="$work/network/prefix" -S install/android -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DANDROID_STL=c++_static \
    -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON
cmake --build "$work/build" --target main --parallel 3

template="$work/build/_deps/sdl-src/android-project"
for item in build.gradle settings.gradle gradle.properties gradlew gradle; do
    if [[ -e "$template/$item" ]]; then cp -R "$template/$item" "$work/"; fi
done
cp -R install/android/app "$work/"
app="$work/app/src/main"
cp -R "$template/app/src/main/java" "$app/"
mkdir -p "$app/assets" "$app/jniLibs/arm64-v8a"
tar -xzf data.tar.gz -C "$app/assets"
cp -R assets/art "$app/assets/assets/"
cp -R "$work/network/prefix/licenses" "$app/assets/"
llvm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"
for lib in libmain.so libSDL3.so; do
    "$llvm/llvm-strip" --strip-unneeded \
        -o "$app/jniLibs/arm64-v8a/$lib" "$work/build/lib/$lib"
done
"$llvm/llvm-nm" -D --defined-only "$app/jniLibs/arm64-v8a/libmain.so" | grep -E ' T SDL_main$'
for density in mdpi:48 hdpi:72 xhdpi:96 xxhdpi:144 xxxhdpi:192; do
    dir="$app/res/mipmap-${density%:*}"
    mkdir -p "$dir"
    convert install/icon.png -resize "${density#*:}" "$dir/ic_launcher.png"
done
