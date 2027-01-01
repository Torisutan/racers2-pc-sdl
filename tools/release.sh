#!/bin/bash
# tools/release.sh TAG FOLDER -- puts the packages in FOLDER into a draft of a release on GitHub, which only the owners see until one of them publishes it.
#
# .github/workflows/packages.yml starts it for a tag of the game such as v1.0.0, server.yml for one of the server such as server-v1.0.0-beta.1. It needs gh.
# A tag such as v1.0.0-beta.1 becomes a pre-release. A draft that is there already gets the new files; a published release stays as it is.
set -eu
[ $# = 2 ] || { sed -n 2p "$0"; exit 1; }
tag=$1 docs=$(cd "$(dirname "$0")/.." && pwd)/docs title=$1 notes=RELEASE_NOTES.md
[[ $tag =~ ^(server-)?v[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]] || { echo "$tag is no version such as v1.0.0 or server-v1.0.0-beta.1"; exit 1; }
cd "$2"
if [[ $tag = server-* ]]; then
    # RecompLauncher takes the first release that is no pre-release, else the first of all, for the game. So the server's is always a pre-release, and a
    # release of the game with a later commit has to follow it.
    [[ $tag == *-*-* ]] || { echo "A release of the server has to be a pre-release, such as server-v1.0.0-beta.1"; exit 1; }
    title="Server for internet games ${tag#server-}" notes=SERVER_NOTES.md
    expected=$(printf "racers2-$tag-%s\n" Linux-arm64.tar.gz Linux-x64.tar.gz Windows-x64.zip | LC_ALL=C sort)
else
    expected=$(printf "racers2-$tag-%s\n" Linux-arm64-symbols.debug Linux-arm64.AppImage Linux-x64-symbols.debug Linux-x64.AppImage \
        Windows-x64-symbols.zip Windows-x64.zip Windows-x86-symbols.zip Windows-x86.zip macOS-symbols.zip macOS.zip | LC_ALL=C sort)
fi
found=$(ls | LC_ALL=C sort)
[ "$found" = "$expected" ] || { echo "These are not the files of a release:"; diff <(echo "$expected") <(echo "$found") || true; exit 1; }

if draft=$(gh release view "$tag" --json isDraft --jq .isDraft 2> /dev/null); then
    [ "$draft" = true ] || { echo "$tag is published already"; exit 1; }
    gh release upload "$tag" --clobber -- *
else
    options=(--draft --title "$title" --notes-file "$docs/$notes")
    [[ $tag != *-* ]] || options+=(--prerelease)
    gh release create "$tag" "${options[@]}" -- *
fi
