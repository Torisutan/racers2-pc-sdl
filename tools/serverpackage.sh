#!/bin/bash
# tools/serverpackage.sh VERSION FOLDER -- makes racers2-server-VERSION-Linux-x64.tar.gz (arm64 on such a computer, .zip in Git Bash on Windows) in FOLDER, unpacks and tries it.
#
# The server for games over the internet with all that belongs to it (docs/SERVER.md). It needs no SDL and no vcpkg. For Linux meant for Ubuntu 22.04, see
# .github/workflows/server.yml: the program then runs on every system with glibc 2.35 or newer.
set -eu
[ $# = 2 ] || { sed -n 2p "$0"; exit 1; }
version=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); source=$(cd "$(dirname "$0")/.." && pwd)
build=$source/build/server; mkdir -p "$build"
common=(-S "$source" -B "$build" -DLR2_ONLY_SERVER=ON "-DLR2_SERVER_VERSION=$version" -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_WARNING_AS_ERROR=ON)
case $(uname -sm) in
    "Linux x86_64")  system=Linux-x64;;
    "Linux aarch64") system=Linux-arm64;;
    MINGW*x86_64)    system=Windows-x64;;
    *) echo "No package for $(uname -sm)"; exit 1;;
esac
name=racers2-server-$version-$system
rm -rf "$build/content"; mkdir -p "$build/content/$name/licenses"; content=$build/content/$name
if [ $system = Windows-x64 ]; then
    cmake "${common[@]}" -A x64 -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_EXE_LINKER_FLAGS=-PDBALTPATH:racers2-server.pdb
    cmake --build "$build" --config Release --target racers2-server
    cp "$build/Release/racers2-server.exe" "$content/"
else
    cmake "${common[@]}" -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
    cmake --build "$build" --target racers2-server
    install -m 755 "$build/racers2-server" "$content/"; strip "$content/racers2-server"
    cp "$source"/tools/server/{racers2-server.service,racers2-dns.service,racers2-dns.timer,Dockerfile,compose.yaml} "$content/"
    install -m 755 "$source"/tools/server/{install.sh,racers2-dns.sh} "$content/"
    newest=$(objdump -T "$content/racers2-server" | grep -oE 'GLIBC_2\.[0-9]+' | sort -uV | tail -1)
    [ "$(printf '%s\nGLIBC_2.35\n' "$newest" | sort -V | tail -1)" = GLIBC_2.35 ] || { echo "The program needs $newest"; exit 1; }
fi
cp "$source/docs/SERVER.md" "$content/README.md"
cp "$source/LICENSE" "$content/licenses/racers2.txt"
cp "$source/third_party/monocypher/LICENCE.md" "$content/licenses/monocypher.txt"
cd "$build/content"
case $system in
    Windows*) file=$name.zip; rm -f "$out/$file"; cmake -E tar cf "$file" --format=zip "$name";;
    *)        file=$name.tar.gz; tar czf "$file" --owner=0 --group=0 "$name";;
esac
mv "$file" "$out/"

# Does it start as it is unpacked?
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; cd "$work"
cmake -E tar xf "$out/$file"; cd "$name"; find . -type f | sort
./racers2-server --version | grep -F "racers2-server $version,"
if ./racers2-server 99999 2> /dev/null; then echo "It takes a port that does not exist"; exit 1; fi
./racers2-server 23117 > output.txt 2>&1 & server=$!
sleep 2; kill -0 $server || { cat output.txt; exit 1; }
kill $server; wait $server || true
grep -x "Listening on port 23117, 16 rooms" <(tr -d '\r' < output.txt)
case $system in Windows*) ;; *) grep -x "The server ends" output.txt;; esac        # Windows has no signal for it here
echo "$out/$file: $(wc -c < "$out/$file") bytes"
