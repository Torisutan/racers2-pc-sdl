#!/usr/bin/env python3
"""Shows the arithmetic of a function of the original exe as formulas, in the order it is computed:
python tools/retailtest/x87.py "LEGO Racers 2.exe" ADDRESS SIZE

Brackets are the order of the operations. The code is read from top to bottom; after a jump the FPU stack may be off."""
import struct, sys
import capstone
from capstone import x86

data = open(sys.argv[1], "rb").read()
address, size = int(sys.argv[2], 16), int(sys.argv[3], 0)
pe = struct.unpack_from("<I", data, 60)[0]
table = pe + 24 + struct.unpack_from("<H", data, pe + 20)[0]
sections = [struct.unpack_from("<IIII", data, table + 40 * i + 8) for i in range(struct.unpack_from("<H", data, pe + 6)[0])]


def offset(va):
    for virtual, rva, raw, at in sections:
        if rva <= va - 0x400000 < rva + raw:
            return va - 0x400000 - rva + at


md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True
stack, memory, depth, registers, count = [], {}, 0, {}, 0


def push(e): stack.insert(0, e)
def pop(): return stack.pop(0) if stack else "?"
def get(i): return stack[i] if i < len(stack) else "?"


def place(op):
    m = op.mem
    base, disp = md.reg_name(m.base) if m.base else "", m.disp
    if base == "esp":
        base, disp = "S", disp + depth
    elif base in registers and registers[base].startswith("&"):
        base, extra = registers[base][1:].split(":")
        disp += int(extra)
    text = base + ("+%s*%d" % (md.reg_name(m.index), m.scale) if m.index else "")
    if text == "" and offset(disp) is not None and op.size in (4, 8) and 0x52f000 <= disp < 0x53d000:
        return "%.9g" % struct.unpack_from("<f" if op.size == 4 else "<d", data, offset(disp))[0]
    return "[%s%s%x]" % (text, "-" if disp < 0 else "+", abs(disp)) if text else "[%x]" % disp


def load(op):
    p = place(op)
    return memory.get(p, p)


def store(p, e):
    """Every stored formula gets a number, by which later ones refer to it."""
    global count
    if any(c in e for c in "(*+") and not e.startswith("["):
        count += 1
        print("%x  t%d: %s = %s" % (i.address, count, p, e))
        e = "t%d" % count
    else:
        print("%x  %s = %s" % (i.address, p, e))
    memory[p] = e


for i in md.disasm(data[offset(address):offset(address) + size], address):
    n, ops = i.mnemonic, i.operands
    mem = ops[0] if ops and ops[0].type == x86.X86_OP_MEM else None
    reg = [int(md.reg_name(o.reg)[3]) if md.reg_name(o.reg).startswith("st(") else 0 for o in ops if o.type == x86.X86_OP_REG]
    if n == "fld": push(load(mem) if mem else get(reg[-1]))
    elif n in ("fldz", "fld1", "fldpi"): push({"fldz": "0", "fld1": "1", "fldpi": "pi"}[n])
    elif n == "fild": push("int" + place(mem))
    elif n in ("fst", "fstp"):
        e = get(0)
        if mem:
            store(place(mem), e)
        elif reg and reg[0] < len(stack): stack[reg[0]] = e
        if n == "fstp": pop()
    elif n in ("fistp", "fist"): print("%x  int %s = %s" % (i.address, place(mem), get(0))); n == "fistp" and pop()
    elif n == "fxch":
        k = reg[-1] if reg else 1
        while len(stack) <= k: stack.append("?")
        stack[0], stack[k] = stack[k], stack[0]
    elif n == "fchs": stack[0:1] = ["-" + get(0)]
    elif n == "fabs": stack[0:1] = ["abs(%s)" % get(0)]
    elif n == "fsqrt": stack[0:1] = ["sqrt(%s)" % get(0)]
    elif n in ("fcom", "fcomp", "fcompp", "fucompp", "ftst"):
        print("%x  %s ? %s" % (i.address, get(0), load(mem) if mem else "0" if n == "ftst" else get(reg[-1] if reg else 1)))
        if n != "fcom" and n != "ftst": pop()
        if n.endswith("pp"): pop()
    elif n[:4] in ("fadd", "fmul", "fsub", "fdiv"):
        # Which register is written, and the order of a subtraction, are read from the opcode.
        o = {"fadd": "+", "fmul": "*", "fsub": "-", "fdiv": "/"}[n[:4]]
        first, second = i.bytes[0], i.bytes[1]
        if mem: a, b, to, rev = get(0), load(mem), 0, n[4:].startswith("r")
        elif first == 0xd8: a, b, to, rev = get(0), get(second & 7), 0, (second & 0xf8) in (0xe8, 0xf8)
        else: a, b, to, rev = get(second & 7), get(0), second & 7, (second & 0xf8) in (0xe0, 0xf0)
        if rev: a, b = b, a
        while len(stack) <= to: stack.append("?")
        stack[to] = "(%s %s %s)" % (a, o, b)
        if not mem and first == 0xde: pop()
    elif n == "push":
        depth -= 4
    elif n == "pop":
        depth += 4
        registers.pop(md.reg_name(ops[0].reg), None)
    elif n in ("add", "sub") and md.reg_name(ops[0].reg) == "esp" and ops[1].type == x86.X86_OP_IMM:
        depth += ops[1].imm if n == "add" else -ops[1].imm
    elif n.startswith("j") or n in ("call", "ret"): print("%x  %s %s" % (i.address, n, i.op_str))
    elif n == "mov" and ops[0].type == x86.X86_OP_MEM:
        if ops[1].type == x86.X86_OP_REG: store(place(ops[0]), registers.get(md.reg_name(ops[1].reg), md.reg_name(ops[1].reg)))
        elif ops[1].type == x86.X86_OP_IMM: store(place(ops[0]), "%.9g" % struct.unpack("<f", struct.pack("<I", ops[1].imm & 0xffffffff)))
    elif n == "mov" and ops[0].type == x86.X86_OP_REG:
        name = md.reg_name(ops[0].reg)
        if ops[1].type == x86.X86_OP_MEM: registers[name] = load(ops[1])
        elif ops[1].type == x86.X86_OP_REG: registers[name] = registers.get(md.reg_name(ops[1].reg), md.reg_name(ops[1].reg))
        else: registers[name] = "%x" % ops[1].imm
    elif n == "lea":
        m, name = ops[1].mem, md.reg_name(ops[0].reg)
        base = md.reg_name(m.base) if m.base else ""
        registers[name] = "&%s:%d" % ("S" if base == "esp" else base, m.disp + (depth if base == "esp" else 0)) if not m.index and base in ("esp", "ebp", "ecx") and base not in registers else name + "'"
    elif n == "and" and ops[0].type == x86.X86_OP_REG and ops[1].type == x86.X86_OP_IMM and ops[1].imm & 0xffffffff == 0x7fffffff:
        name = md.reg_name(ops[0].reg)
        registers[name] = "abs(%s)" % registers.get(name, name)
    elif n in ("add", "xor", "sub", "or", "and") and ops[0].type == x86.X86_OP_REG:
        registers.pop(md.reg_name(ops[0].reg), None)
        print("%x      %s %s" % (i.address, n, i.op_str))
