#!/bin/bash
# tools/packagetest.sh FILE.AppImage -- is it complete, without anything of the game, and does it start unpacked and from another folder?
set -eu
file=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; mkdir "$work/start"; cd "$work"
"$file" --appimage-extract > /dev/null
(cd squashfs-root; find . | sort)
for name in AppRun usr/bin/racers2 usr/share/licenses/racers2.txt usr/share/licenses/third_party.txt usr/share/licenses/SDL3.txt racers2.desktop racers2.png .DirIcon; do
    [ -s "squashfs-root/$name" ] || { echo "$name is missing"; exit 1; }
done
if find squashfs-root | grep -iE '\.(gtc|inf|wrl|md2|tga|mip|aif|tun|mpg|exe|dll)$'; then echo "These do not belong into the package"; exit 1; fi

# Without the game the program says what is missing and ends with 1.
cd start; result=0
env -u APPIMAGE SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 20 ../squashfs-root/AppRun /renderer none /background > ../output.txt 2>&1 || result=$?
cat ../output.txt
[ $result = 1 ] && grep -q "Missing: GAMEDATA.GTC" ../output.txt || { echo "It ended with $result"; exit 1; }
[ -z "$(ls -A)" ] || { echo "It wrote something into the current folder:"; ls -A; exit 1; }
echo "package: ok"
