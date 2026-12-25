#!/usr/bin/env python3
"""Disassembles a function of the original exe: python tools/retailtest/disasm.py "LEGO Racers 2.exe" ADDRESS SIZE"""
import sys, capstone
data = open(sys.argv[1], "rb").read()
start, size = int(sys.argv[2], 16), int(sys.argv[3], 0)
for i in capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32).disasm(data[start - 0x400000:start - 0x400000 + size], start):
    print("%x %s %s" % (i.address, i.mnemonic, i.op_str))
