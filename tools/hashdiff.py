#!/usr/bin/env python3
"""Compares two files of "/statehash", from the last start of the step counter on: python tools/hashdiff.py A B"""
import sys

def race(path):
    lines = [l.split() for l in open(path)]
    start = max(i for i, l in enumerate(lines) if l[0] == "0" or i and int(l[0]) < int(lines[i - 1][0]))
    return lines[start:], start

(a, at), (b, bt) = race(sys.argv[1]), race(sys.argv[2])
print("race starts in line %d and %d" % (at + 1, bt + 1))
count = min(len(a), len(b))
bad = next((i for i in range(count) if a[i] != b[i]), None)
if bad is None:
    print("the same for %d steps" % count)
    sys.exit(0)
print("different from step %s on" % a[bad][0])
for i in range(max(0, bad - 2), min(count, bad + 3)):
    print("  ", *a[i], "|", *b[i])
sys.exit(1)
