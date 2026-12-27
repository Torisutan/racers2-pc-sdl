#!/bin/bash
# tools/release.sh TAG FOLDER -- puts the packages in FOLDER into a draft of a release on GitHub, which only the owners see until one of them publishes it.
#
# .github/workflows/packages.yml starts it for a tag. It needs gh. A tag with a "-", such as v1.0.0-beta.1, becomes a pre-release. A draft that is there
# already gets the new files; a published release stays as it is.
set -eu
[ $# = 2 ] || { sed -n 2p "$0"; exit 1; }
tag=$1 notes=$(cd "$(dirname "$0")/.." && pwd)/docs/RELEASE_NOTES.md
[[ $tag =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]] || { echo "$tag is no version such as v1.0.0"; exit 1; }
cd "$2"
expected=$(printf "racers2-$tag-%s\n" Linux-arm64-symbols.debug Linux-arm64.AppImage Linux-x64-symbols.debug Linux-x64.AppImage \
    Windows-x64-symbols.zip Windows-x64.zip Windows-x86-symbols.zip Windows-x86.zip | LC_ALL=C sort)
found=$(ls | LC_ALL=C sort)
[ "$found" = "$expected" ] || { echo "These are not the files of a release:"; diff <(echo "$expected") <(echo "$found") || true; exit 1; }

if draft=$(gh release view "$tag" --json isDraft --jq .isDraft 2> /dev/null); then
    [ "$draft" = true ] || { echo "$tag is published already"; exit 1; }
    gh release upload "$tag" --clobber -- *
else
    options=(--draft --title "$tag" --notes-file "$notes")
    [[ $tag != *-* ]] || options+=(--prerelease)
    gh release create "$tag" "${options[@]}" -- *
fi
