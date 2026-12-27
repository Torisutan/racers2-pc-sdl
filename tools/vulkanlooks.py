#!/usr/bin/env python3
"""Adds the pipelines that the game made while drawing to src/render/VulkanLooks.h, so that they are made in advance from then on.

    racers2 /renderer vulkan /checkvulkan ... 2> log.txt
    python tools/vulkanlooks.py log.txt ...

After a change of sVulkanLook or sDrawState the old lines are worthless: empty the list first (--new) and play through everything again.
"""
import re
import sys

PATH = 'src/render/VulkanLooks.h'
NUMBERS = 12 + 19       # sVulkanLook without its state, sDrawState

names = sys.argv[1:]
looks = set()
if '--new' in names:
    names.remove('--new')
else:
    with open(PATH, encoding='utf-8') as file:
        for line in re.findall(r'^    { \d.*$', file.read(), re.M):
            looks.add(tuple(int(number) for number in re.findall(r'-?\d+', line)))
old = len(looks)
for name in names:
    with open(name, encoding='utf-8', errors='replace') as file:
        for line in re.findall(r'^Vulkan look:((?: -?\d+)+)$', file.read(), re.M):
            looks.add(tuple(int(number) for number in line.split()))
for look in looks:
    if len(look) != NUMBERS:
        sys.exit('A line with %d numbers instead of %d: %s' % (len(look), NUMBERS, look))


def row(look):
    def join(part):
        return ', '.join(str(number) for number in part)
    state = look[12:]
    return '    { %s, { %s, { { %s }, { %s } } } },\n' % (join(look[:12]), join(state[:13]), join(state[13:16]), join(state[16:]))


with open(PATH, 'w', encoding='utf-8', newline='\n') as file:
    file.write('// The pipelines that the game is known to use, see cVulkanPipelines. Made by tools/vulkanlooks.py from what the game printed; do not edit.\n'
               '#ifndef LR2_VULKANLOOKS_H\n#define LR2_VULKANLOOKS_H\n\n#include "VulkanPipelines.h"\n#include <iterator>\n\n'
               'static const sVulkanLook sKnownLooks[] = {\n' + ''.join(row(look) for look in sorted(looks)) + '};\n'
               'static const size_t NUM_KNOWN_LOOKS = std::size(sKnownLooks);\n\n#endif // LR2_VULKANLOOKS_H\n')
print('%d pipelines, %d of them new' % (len(looks), len(looks) - old))
