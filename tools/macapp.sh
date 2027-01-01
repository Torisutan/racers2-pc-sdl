#!/bin/bash
# tools/macapp.sh VERSION FOLDER -- makes racers2-VERSION-macOS.zip with racers2.app, and a file with the symbols in FOLDER. Needs macOS with Apple's command
# line tools, CMake and Ninja.
#
# One app for Intel and Apple processors, from macOS 11 on. SDL is part of the program. The app is signed without a certificate of Apple, so macOS asks before
# it runs one from the internet, see docs/RELEASE_NOTES.md. The package has no game data.
set -eu
[ $# = 2 ] || { sed -n 2p "$0"; exit 1; }
version=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); source=$(cd "$(dirname "$0")/.." && pwd)
work=${WORK:-$source/build/macapp}; mkdir -p "$work"; cd "$work"

sdl=3.4.22 sdl_sum=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
[ -f SDL3-$sdl.tar.gz ] || curl -fsSL --retry 3 -o SDL3-$sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-$sdl.tar.gz
echo "$sdl_sum  SDL3-$sdl.tar.gz" | shasum -a 256 -c -

options=(-DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_OSX_ARCHITECTURES=x86_64;arm64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0)
if [ ! -d "sdl-$sdl" ]; then
    tar xf SDL3-$sdl.tar.gz
    cmake -G Ninja -S SDL3-$sdl -B sdl-build "${options[@]}" -DCMAKE_INSTALL_PREFIX="$work/sdl-$sdl.new" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
        -DSDL_TESTS=OFF > sdl.log
    cmake --build sdl-build > sdl.build.log || { tail -30 sdl.build.log; exit 1; }
    cmake --install sdl-build > sdl.install.log
    mv sdl-$sdl.new sdl-$sdl
fi
cmake -G Ninja -S "$source" -B game "${options[@]}" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON -DCMAKE_PREFIX_PATH="$work/sdl-$sdl"
cmake --build game --target racers2 retailtest gametest nettest platformtest

rm -rf package icon.iconset; content=package/racers2.app/Contents; mkdir -p $content/MacOS $content/Resources/licenses icon.iconset
for size in 16 32 128 256 512; do
    sips -z $size $size "$source/icon.png" --out icon.iconset/icon_${size}x$size.png > /dev/null
    [ $size = 16 ] || sips -z $size $size "$source/icon.png" --out icon.iconset/icon_$((size / 2))x$((size / 2))@2x.png > /dev/null
done
iconutil -c icns icon.iconset -o $content/Resources/racers2.icns
cp "$source/LICENSE" $content/Resources/licenses/racers2.txt
cp "$source/third_party/LICENSES.txt" $content/Resources/licenses/third_party.txt
cp SDL3-$sdl/LICENSE.txt $content/Resources/licenses/SDL3.txt
number=${version#v}; case $number in [0-9]*) ;; *) number=0.0.0;; esac
cat > $content/Info.plist << END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>racers2</string>
<key>CFBundleIdentifier</key><string>racers2-pc-sdl</string>
<key>CFBundleName</key><string>racers2</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>${number%%-*}</string>
<key>CFBundleIconFile</key><string>racers2</string>
<key>LSMinimumSystemVersion</key><string>11.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSLocalNetworkUsageDescription</key><string>To find and play games with other computers in your network.</string>
</dict></plist>
END
plutil -lint $content/Info.plist

rm -rf racers2.dSYM; dsymutil game/racers2 -o racers2.dSYM
strip -S -o $content/MacOS/racers2 game/racers2 2> strip.log || { cat strip.log; exit 1; }
# The same name for every version, so that macOS keeps what the player has allowed
codesign -s - --force -i racers2-pc-sdl -r='designated => identifier "racers2-pc-sdl"' package/racers2.app
codesign --verify --deep --strict --all-architectures package/racers2.app

[ "$(lipo -archs $content/MacOS/racers2)" = "x86_64 arm64" ] || { echo "Not for both processors"; exit 1; }
for machine in x86_64 arm64; do
    vtool -arch $machine -show-build $content/MacOS/racers2 | grep -qE "(minos|version) 11\.0" || { echo "$machine is not for macOS 11"; exit 1; }
done
if otool -L $content/MacOS/racers2 | sed 1d | grep -vE "^[[:space:]]+(/System/Library/|/usr/lib/)|:$"; then echo "The program needs these libraries"; exit 1; fi

rm -f "$out/racers2-$version-macOS.zip" "$out/racers2-$version-macOS-symbols.zip"
ditto -c -k --keepParent package/racers2.app "$out/racers2-$version-macOS.zip"
ditto -c -k --keepParent racers2.dSYM "$out/racers2-$version-macOS-symbols.zip"
ls -l "$out"
