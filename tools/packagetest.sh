#!/bin/bash
# tools/packagetest.sh FILE -- a package for Linux (.AppImage) or Windows (.zip, in Git Bash): is it complete, without anything of the game, and does it
# start unpacked and from another folder?
set -eu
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
echo "package: ok"
