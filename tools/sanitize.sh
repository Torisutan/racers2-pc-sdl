#!/bin/bash
# tools/sanitize.sh [FOLDER] -- the tests of tools/retailtest under the sanitizers of GCC and Clang, Linux only. Exit 0: nothing found.
#
#   gcc    address, undefined with the types of objects
#   clang  address, undefined, overflow of pointers
#   unset  Clang's memory sanitizer: decisions that depend on values never set
#
# All three also look for floats that do not fit into an int, where x86 and ARM give different numbers.
# Left out by name, everything else counts:
#   - "invalid vptr" for the types in MADE_UP: the tests make these objects from zeroed memory without a function table (tests.cpp)
#   - in "unset" what the system libraries report about themselves, because they are not built for it
MADE_UP='cCar|cForceContact|cLegoCar|cLegoRacer|cLegoWheel|cMobilePhysics|cObject|cPassiveForceObject|cReactiveForceObject|cSkeleton|cSpline|cTerrain2|cWalkerSkeleton|cWaterCourse|cWheel'
source=$(cd "$(dirname "$0")/.." && pwd); out=${1:-$source/build/sanitize}; mkdir -p "$out"; out=$(cd "$out" && pwd)
jobs=$(( ($(nproc) + 2) / 3 ))
export UBSAN_OPTIONS=print_stacktrace=0 MSAN_OPTIONS=halt_on_error=0
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=0:detect_stack_use_after_return=1:alloc_dealloc_mismatch=0    # the game gives back all memory the same way
check() { # name, compiler, sanitizers
    local dir=$out/$1 launcher; launcher=$(command -v ccache)
    cmake -G Ninja -S "$source" -B "$dir" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=$2 -DCMAKE_CXX_COMPILER_LAUNCHER=$launcher \
        -DLR2_SANITIZE=$3 > "$dir.log" 2>&1 && cmake --build "$dir" -j $jobs --target retailtest >> "$dir.log" 2>&1 || { echo "$1: does not build, see $dir.log"; return 1; }
    rm -rf "$dir/results"; mkdir "$dir/results"; cd "$dir/results"
    local names; names=$(grep -v '^#' "$source/tools/retailtest/reference.txt" | cut -d' ' -f1 | sort -u)
    echo "$names" | xargs -P $jobs -I{} sh -c '"$1" -reference "$2" {} > {}.out 2> {}.err; echo "$? {}" >> codes' - ../retailtest "$source/tools/retailtest/reference.txt"
    # The note after a finding tells whether the object has no table (made up) or one of another type.
    cat *.err | sed -E "s#$source/##; s/0x[0-9a-f]+/ADDRESS/g; s/==[0-9]+==//" | awk -v types="'($MADE_UP)'" '
        /does not point to an object of type/ { held = $0; next }
        held != "" { if (!(/object has invalid vptr/ && held ~ types)) print held " -- " $0; held = ""; next }
        /runtime error:|^ERROR: AddressSanitizer/ { print }
        /WARNING: MemorySanitizer/ { getline; if (/ (src|include|tools)\//) print "unset value: " $0 }' | sort | uniq -c | sort -rn > findings
    local ok; ok=$(grep -hE '^[0-9]+ of [0-9]+ as in' *.out | awk '$1 != $3' | wc -l)
    echo "$1: $(wc -l < codes) runs, $ok with other results than the original, $(wc -l < findings) findings"; cut -c1-220 findings | head -40
    [ "$ok" = 0 ] && [ ! -s findings ] && [ "$(wc -l < codes)" = "$(echo "$names" | wc -l)" ]
}
status=0
check gcc g++ address,undefined,float-cast-overflow > "$out/gcc.txt" & a=$!
check clang clang++ address,undefined,float-cast-overflow,local-bounds > "$out/clang.txt" & b=$!
check unset clang++ memory > "$out/unset.txt" & c=$!
for p in $a $b $c; do wait $p || status=1; done
cat "$out/gcc.txt" "$out/clang.txt" "$out/unset.txt"; exit $status
