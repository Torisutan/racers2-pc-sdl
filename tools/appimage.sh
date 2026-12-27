#!/bin/bash
# tools/appimage.sh VERSION FOLDER -- makes racers2-VERSION-Linux-x64.AppImage (arm64 on such a computer) and a file with the symbols in FOLDER.
#
# Meant for Ubuntu 22.04, see .github/workflows/packages.yml: the program then runs on every system with glibc 2.35 or newer. SDL is part of the
# program and opens what it needs of the system (X11, Wayland, sound, Vulkan) when it runs. So nothing else has to be packed.
# The package has no game data. Its folder also runs unpacked, from wherever it is.
set -eu
[ $# = 2 ] || { sed -n 2p "$0"; exit 1; }
version=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); source=$(cd "$(dirname "$0")/.." && pwd)
work=$source/build/appimage; mkdir -p "$work"; cd "$work"

sdl=3.4.22 sdl_sum=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
runtime=20251108    # the small program at the start of an AppImage, which shows its content as a folder
case $(uname -m) in
    x86_64)  name=x64   machine=x86_64  runtime_sum=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d;;
    aarch64) name=arm64 machine=aarch64 runtime_sum=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444;;
    *) echo "No AppImage for $(uname -m)"; exit 1;;
esac

fetch() { # file, address, SHA-256
    [ -f "$1" ] || curl -fsSL --retry 3 -o "$1" "$2"
    echo "$3  $1" | sha256sum -c --quiet
}
fetch SDL3-$sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-$sdl.tar.gz $sdl_sum
fetch runtime-$machine https://github.com/AppImage/type2-runtime/releases/download/$runtime/runtime-$machine $runtime_sum

if [ ! -d "sdl-$sdl" ]; then
    tar xf SDL3-$sdl.tar.gz
    cmake -G Ninja -S SDL3-$sdl -B sdl-build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX="$work/sdl-$sdl.new" -DCMAKE_INSTALL_LIBDIR=lib \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF > sdl.log
    # Without its headers SDL leaves out a part without a word. A player with only that one would have no window or no sound.
    for part in SDL_VIDEO_DRIVER_X11 SDL_VIDEO_DRIVER_WAYLAND SDL_VIDEO_VULKAN SDL_VIDEO_OPENGL_EGL SDL_AUDIO_DRIVER_PULSEAUDIO SDL_AUDIO_DRIVER_PIPEWIRE SDL_AUDIO_DRIVER_ALSA HAVE_LIBUDEV_H; do
        grep -rqE "^#define $part 1" sdl-build/include-config-*/build_config/SDL_build_config.h || { echo "SDL is without $part"; exit 1; }
    done
    cmake --build sdl-build
    cmake --install sdl-build > sdl.install.log
    mv sdl-$sdl.new sdl-$sdl
fi

cmake -G Ninja -S "$source" -B game -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_COMPILE_WARNING_AS_ERROR=ON -DCMAKE_PREFIX_PATH="$work/sdl-$sdl" -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
cmake --build game --target racers2 retailtest nettest platformtest

rm -rf racers2.AppDir; mkdir -p racers2.AppDir/usr/bin racers2.AppDir/usr/share/licenses
objcopy --only-keep-debug game/racers2 "$out/racers2-$version-Linux-$name-symbols.debug"
objcopy --strip-debug --add-gnu-debuglink="$out/racers2-$version-Linux-$name-symbols.debug" game/racers2 racers2.AppDir/usr/bin/racers2
cp "$source/LICENSE" racers2.AppDir/usr/share/licenses/racers2.txt
cp "$source/third_party/LICENSES.txt" racers2.AppDir/usr/share/licenses/third_party.txt
cp SDL3-$sdl/LICENSE.txt racers2.AppDir/usr/share/licenses/SDL3.txt
cp "$source/icon.png" racers2.AppDir/racers2.png
cp "$source/recomplauncher.json" racers2.AppDir/         # tells RecompLauncher how to start the game
ln -s racers2.png racers2.AppDir/.DirIcon
ln -s usr/bin/racers2 racers2.AppDir/AppRun
cat > racers2.AppDir/racers2.desktop << 'END'
[Desktop Entry]
Type=Application
Name=racers2
Exec=racers2
Icon=racers2
Categories=Game;
END

# Only the C library may be asked of the system, and not a newer one than that of Ubuntu 22.04.
readelf -d racers2.AppDir/usr/bin/racers2 | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p' | sort > needed.txt
if grep -vE '^(libc|libm|libdl|libpthread|librt|ld-linux-(x86-64|aarch64))\.so\.[0-9]+$' needed.txt; then echo "The program needs these libraries"; exit 1; fi
newest=$(objdump -T racers2.AppDir/usr/bin/racers2 | grep -oE 'GLIBC_2\.[0-9]+' | sort -uV | tail -1)
[ "$(printf '%s\nGLIBC_2.35\n' "$newest" | sort -V | tail -1)" = GLIBC_2.35 ] || { echo "The program needs $newest"; exit 1; }

file=$out/racers2-$version-Linux-$name.AppImage
rm -f racers2.squashfs; mksquashfs racers2.AppDir racers2.squashfs -root-owned -noappend -comp zstd -Xcompression-level 19 -no-progress > squashfs.log
cat runtime-$machine racers2.squashfs > "$file"; chmod +x "$file"
echo "$file: $(stat -c %s "$file") bytes, needs $newest and $(tr '\n' ' ' < needed.txt)"
