#!/usr/bin/env python3
"""Compares the maths of a port build with that of the original game, function by function, without running the game.

The reference is the source of racers2-pc-decomp built with Visual C++ 6 SP5, which gives the bytes of the original for
every function the decomp calls byte-identical.

  python tools/mathtest/mathtest.py --vc6 DIR --decomp DIR [--count N] [--arch x86|x64] [--cl "FLAGS"]

DIR of --vc6 holds msvc600_sp5-master and msvc600_sp6-master. Exit code 1: at least one result differs.
"""
import argparse, os, shutil, struct, subprocess, sys
from array import array
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SOURCES = ["src/maths/Maths.cpp", "src/maths/Bezier.cpp", "src/maths/IntSqrt.cpp", "src/collision/CollisionPhysics.cpp"]
PORT_SOURCES = SOURCES + ["src/maths/PortableMaths.cpp", "src/platform/FPUControl.cpp"]


def run(cmd, cwd, env=None):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors="replace")
    if r.returncode:
        sys.exit("failed: %s\n%s%s" % (cmd if isinstance(cmd, str) else " ".join(cmd), r.stdout, r.stderr))


def build_vc6(a, work):
    sp5, sp6 = (os.path.join(a.vc6, d, "VC98") for d in ("msvc600_sp5-master", "msvc600_sp6-master"))
    tc = os.path.join(work, "tc")
    os.makedirs(tc, exist_ok=True)
    for f in ("CL.EXE", "C1.DLL", "C1XX.DLL", "C2.DLL"):
        shutil.copy(os.path.join(sp5, "Bin", f), tc)
    for f in (os.path.join(sp6, "Bin", "LINK.EXE"), os.path.join(a.vc6, "msvc600_sp6-master", "Common", "MSDev98", "Bin", "MSPDB60.DLL")):
        shutil.copy(f, tc)
    env = dict(os.environ, PATH=tc + ";" + os.environ["PATH"], INCLUDE=os.path.join(sp6, "Include"), LIB=os.path.join(sp6, "Lib"))
    env.pop("CL", None)
    inc = "/I" + os.path.join(a.decomp, "include")
    cl = os.path.join(tc, "CL.EXE")
    src = [os.path.join(a.decomp, s) for s in SOURCES]
    run([cl] + "/nologo /c /O2 /Gd /Gy- /GF-".split() + [inc] + src, work, env)          # the flags of the original
    run([cl] + "/nologo /c /Od /Op".split() + [inc, os.path.join(HERE, "mathtest.cpp")], work, env)
    link(os.path.join(tc, "LINK.EXE"), work, env)


def link(exe, work, env=None):
    objs = [os.path.splitext(os.path.basename(s))[0] + ".obj" for s in SOURCES] + ["mathtest.obj"]
    # The files hold more than the tested functions; what those need of the rest of the game is never called.
    cmd = [exe, "/nologo", "/FORCE:UNRESOLVED", "/OUT:mathtest.exe"] + objs
    r = subprocess.run(cmd, cwd=work, env=env, capture_output=True, text=True, errors="replace")
    if not os.path.exists(os.path.join(work, "mathtest.exe")):
        sys.exit("link failed\n" + r.stdout + r.stderr)


def build_port(a, work):
    vswhere = os.path.expandvars(r"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe")
    vs = subprocess.check_output([vswhere, "-latest", "-property", "installationPath"], text=True).strip()
    src = " ".join('"%s"' % os.path.join(ROOT, s) for s in PORT_SOURCES + ["tools/mathtest/mathtest.cpp"])
    objs = " ".join(os.path.splitext(os.path.basename(s))[0] + ".obj" for s in PORT_SOURCES) + " mathtest.obj"
    bat = os.path.join(work, "build.cmd")
    with open(bat, "w") as f:
        f.write('@echo off\ncall "%s\\VC\\Auxiliary\\Build\\vcvarsall.bat" %s >nul 2>&1\n' % (vs, a.arch))
        f.write('cl /nologo /c /MP4 /permissive /Zc:forScope- /EHsc /W0 /D_CRT_SECURE_NO_WARNINGS %s /I"%s" %s || exit /b 1\n'
                % (a.cl, os.path.join(ROOT, "include"), src))
        f.write("link /nologo /FORCE:UNRESOLVED /OUT:mathtest.exe %s >link.txt\nif exist mathtest.exe exit /b 0\nexit /b 1\n" % objs)
    run(["cmd", "/c", bat], work)


def blocks(path):
    data = open(path, "rb").read()
    pos = 0
    while pos < len(data):
        name = data[pos:pos + 48].rstrip(b"\0").decode()
        kind, size = struct.unpack_from("<ii", data, pos + 48)
        yield name, kind, data[pos + 56:pos + 56 + size]
        pos += 56 + size


def ordered(word):      # floats as whole numbers in the order of their size: the distance counts representable values
    return word if word < 0x80000000 else 0x80000000 - word


def is_nan(word):
    return word & 0x7fffffff > 0x7f800000


def compare(ref, port, count):
    bad = 0
    print("%-36s %s" % ("results that differ, of %d calls" % count, "game sizes / wide / special / extreme   (largest distance)"))
    rows = {}
    for (n, k, r), (n2, k2, p) in zip(blocks(ref), blocks(port), strict=True):
        assert (n, k, len(r)) == (n2, k2, len(p)), (n, k)
        words, worst = len(r) // 4 // count, 0
        calls = set()
        if r != p:
            x, y = array("I", r), array("I", p)
            for i, (u, v) in enumerate(zip(x, y)):
                if u != v and not (is_nan(u) and is_nan(v)):
                    calls.add(i // words)
                    worst = max(worst, abs(ordered(u) - ordered(v)))
        rows.setdefault(n, []).append((len(calls), worst))
    for n, cells in rows.items():
        differs = any(c for c, _ in cells)
        bad += differs
        print("%-36s %s" % (n, "   ".join("%d (%d)" % c if c[0] else "0" for c in cells) if differs else "identical"))
    print("%d of %d functions identical" % (len(rows) - bad, len(rows)))
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--vc6", required=True)
    ap.add_argument("--decomp", required=True)
    ap.add_argument("--count", type=int, default=20000)
    ap.add_argument("--arch", default="x86")
    ap.add_argument("--cl", default="/O2 /fp:precise")
    ap.add_argument("--work", default=os.path.join(ROOT, "build", "mathtest"))
    a = ap.parse_args()
    works = [os.path.join(a.work, n) for n in ("vc6", "port_" + a.arch)]

    def side(work, build):
        shutil.rmtree(work, ignore_errors=True)
        os.makedirs(work)
        build(a, work)
        run([os.path.join(work, "mathtest.exe"), os.path.join(work, "out.bin"), str(a.count)], work)

    with ThreadPoolExecutor() as pool:
        list(pool.map(side, works, (build_vc6, build_port)))
    out = [os.path.join(w, "out.bin") for w in works]
    sys.exit(1 if compare(out[0], out[1], a.count) else 0)


main()
