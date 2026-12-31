#!/usr/bin/env python3
"""Adds the pipelines that the modern renderer made while drawing to src/render/ModernLooks.h, so that they are made in advance from then on.

    racers2 /renderer modern /quality highest /evenness even.txt ... 2> log.txt
    python tools/modernlooks.py 4 log.txt ...       (the level of the picture: 1 low to 4 highest, which needs a graphics card that follows rays)

After a change of cVulkanObjects::sLook the old lines are worthless: empty the list first (--new) and play through everything again.
"""
import re
import sys

PATH = 'src/render/ModernLooks.h'
NUMBERS = 21        # sLook
SMALL = 11          # sLook::small: depends on the upscaling, so it is set at the start

arguments = sys.argv[1:]
looks = {}          # to a bit for each level
if '--new' in arguments:
    arguments.remove('--new')
else:
    with open(PATH, encoding='utf-8') as file:
        for levels, look in re.findall(r'^    { (\d+), { (.*) } },$', file.read(), re.M):
            looks[tuple(int(number) for number in look.split(', '))] = int(levels)
old = len(looks)
if arguments:
    level = int(arguments[0])
    if not 1 <= level <= 4:
        sys.exit('The level is a number from 1 to 4')
    for name in arguments[1:]:
        with open(name, encoding='utf-8', errors='replace') as file:
            for line in re.findall(r'^Modern look:((?: -?\d+)+)$', file.read(), re.M):
                look = [int(number) for number in line.split()]
                if len(look) != NUMBERS:
                    sys.exit('A line with %d numbers instead of %d: %s' % (len(look), NUMBERS, look))
                look[SMALL] = 0
                looks[tuple(look)] = looks.get(tuple(look), 0) | 1 << level

with open(PATH, 'w', encoding='utf-8', newline='\n') as file:
    file.write('// The pipelines that the game is known to use with the modern renderer, see cVulkanObjects::Prepare. Made by tools/modernlooks.py from what\n'
               '// the game printed; do not edit.\n'
               '#ifndef LR2_MODERNLOOKS_H\n#define LR2_MODERNLOOKS_H\n\n'
               'struct sModernLook {\n    int levels;         // a bit for each level of the picture that uses it, from 1 << 1 for low\n'
               '    int look[%d];       // cVulkanObjects::sLook\n};\n\nstatic const sModernLook sModernLooks[] = {\n' % NUMBERS)
    # Those for most levels first
    for look, levels in sorted(looks.items(), key=lambda item: (-bin(item[1]).count('1'), item[0])):
        file.write('    { %d, { %s } },\n' % (levels, ', '.join(str(number) for number in look)))
    if not looks:
        file.write('    { 0, {} },\n')
    file.write('};\n\n#endif // LR2_MODERNLOOKS_H\n')
print('%d pipelines, %d of them new' % (len(looks), len(looks) - old))
