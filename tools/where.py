#!/usr/bin/env python3
"""Shows where the main thread of a running 32-bit game is: python tools/where.py PID MAPFILE [SAMPLES]

Names come from the linker map. The callers are every value on the stack that points into the code, so some are left over
from earlier calls."""
import bisect, ctypes as C, ctypes.wintypes as W, re, sys, time

k = C.WinDLL("kernel32", use_last_error=True)
ps = C.WinDLL("psapi")
k.OpenProcess.restype = k.OpenThread.restype = k.CreateToolhelp32Snapshot.restype = W.HANDLE


class ThreadEntry(C.Structure):
    _fields_ = [(n, W.DWORD) for n in "size usage tid pid pri delta flags".split()]


def main():
    pid, samples = int(sys.argv[1]), int(sys.argv[3]) if len(sys.argv) > 3 else 3
    table = []
    for line in open(sys.argv[2], errors="replace"):
        m = re.match(r"\s+0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f?\s*i?\s*(\S*)", line)
        if m:
            table.append((int(m[2], 16) - 0x400000, m[1], m[3]))
    table.sort()
    starts = [t[0] for t in table]
    proc = W.HANDLE(k.OpenProcess(0x0410, False, pid))
    mods, need = (W.HMODULE * 4)(), W.DWORD()
    ps.EnumProcessModulesEx(proc, mods, C.sizeof(mods), C.byref(need), 3)
    base = mods[0]
    snap = W.HANDLE(k.CreateToolhelp32Snapshot(4, 0))
    e, tids = ThreadEntry(), []
    e.size = C.sizeof(e)
    ok = k.Thread32First(snap, C.byref(e))
    while ok:
        if e.pid == pid:
            tids.append(e.tid)
        ok = k.Thread32Next(snap, C.byref(e))
    thread = W.HANDLE(k.OpenThread(0x004A, False, tids[0]))   # the oldest thread is listed first

    def name(address):
        rva = address - base
        i = bisect.bisect_right(starts, rva) - 1
        if 0 <= i and rva < starts[-1] + 0x1000:
            return "%s+0x%x  [%s]" % (table[i][1], rva - starts[i], table[i][2])

    for _ in range(samples):
        context = (C.c_uint32 * 179)()                         # WOW64_CONTEXT
        context[0] = 0x10007
        k.Wow64SuspendThread(thread)
        try:
            k.Wow64GetThreadContext(thread, C.byref(context))
            eip, esp = context[46], context[49]
            stack, got = (C.c_uint32 * 2048)(), C.c_size_t()
            size = 8192
            while size and not k.ReadProcessMemory(proc, C.c_void_p(esp), stack, C.c_size_t(size), C.byref(got)):
                size //= 2
        finally:
            k.ResumeThread(thread)
        print("at 0x%08x %s" % (eip, name(eip) or "(outside the game)"))
        shown = 0
        for v in stack[:size // 4]:
            n = name(v) if v > base + 0x1000 else None
            if n and "+0x0 " not in n:
                print("    " + n)
                shown += 1
                if shown == 14:
                    break
        time.sleep(0.2)


main()
