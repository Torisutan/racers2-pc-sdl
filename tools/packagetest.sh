#!/bin/bash
# tools/packagetest.sh FILE -- a package for Linux (.AppImage) or Windows (.zip, in Git Bash): is it complete, without anything of the game, and does it
# start unpacked and from another folder?
set -eu
source=$(cd "$(dirname "$0")/.." && pwd)
file=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; mkdir "$work/start"; cd "$work"
case $file in
    *.AppImage)
        "$file" --appimage-extract > /dev/null; mv squashfs-root package
        program=AppRun licenses=usr/share/licenses others="usr/bin/racers2 racers2.desktop racers2.png .DirIcon" foreign='exe|dll';;
    *.zip)
        mkdir package; (cd package; cmake -E tar xf "$file")
        export MSYS_NO_PATHCONV=1       # options such as /background are not paths
        program=racers2.exe licenses=licenses others= foreign='dll|pdb|lib';;
    *) echo "What is $file?"; exit 1;;
esac
(cd package; find . | sort)
cmp package/recomplauncher.json "$source/recomplauncher.json"
# RecompLauncher has to find the program by the names in recomplauncher.json: a path in the package, or for an AppImage what its file name begins with.
names=$(tr -d '\r\n' < package/recomplauncher.json | sed 's/.*"program": *\[\([^]]*\)\].*/\1/' | tr -d '" ' | tr ',' '\n')
echo "$names" | grep -qx "$program" || { echo "recomplauncher.json does not name $program"; exit 1; }
for name in $names; do
    case $file in *.AppImage) ;; *) continue;; esac
    case $name in *.AppImage) case $(basename "$file") in "${name%%.*}"*) ;; *) echo "RecompLauncher does not find this file as $name"; exit 1;; esac;; esac
done
for name in $program $licenses/racers2.txt $licenses/third_party.txt $licenses/SDL3.txt $others; do
    [ -s "package/$name" ] || { echo "$name is missing"; exit 1; }
done
if find package | grep -iE "\.(gtc|inf|wrl|md2|tga|mip|aif|tun|mpg|$foreign)\$"; then echo "These do not belong into the package"; exit 1; fi

# Without the game the program says what is missing and ends with 1.
cd start; result=0
env -u APPIMAGE SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 20 ../package/$program /renderer none /background > ../output.txt 2>&1 || result=$?
cat ../output.txt
[ $result = 1 ] && grep -q "Missing: GAMEDATA.GTC" ../output.txt || { echo "It ended with $result"; exit 1; }
[ -z "$(ls -A)" ] || { echo "It wrote something into the current folder:"; ls -A; exit 1; }

# A double click may start it anywhere. Then it has to find the game beside the program or the AppImage: here one empty file, so it misses only the others.
mkdir "$work/beside"
case $file in
    *.AppImage) cp "$file" "$work/beside/game.AppImage"; beside=$work/beside; program=$beside/game.AppImage;;
    *) beside=$work/package; program=$beside/$program;;
esac
: > "$beside/GAMEDATA.GTC"; result=0
APPIMAGE_EXTRACT_AND_RUN=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 20 "$program" /renderer none /background > ../output.txt 2>&1 || result=$?
[ $result = 1 ] && grep -q "Missing: FILELIST.INF, COMPRESS.INF" ../output.txt || { cat ../output.txt; echo "It does not look beside the program, $result"; exit 1; }
echo "package: ok"
