#!/usr/bin/env python3
"""Writes src/render/shaders/energy.glsl: how much light a rough mirror (GGX) sends back, for each roughness and each direction it is seen from.

What such a mirror does not send back, light that would hit it twice and more, the formula loses. With this table it is given back, and what lies under
a clear layer gets exactly the rest. Only needed after changing the formula in mirror.glsl; then also run tools/shaders.py.
"""
import math
import os

SIZE = 16
STEPS = 96                      # squared: so many directions for each entry
FILE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'render', 'shaders', 'energy.glsl')


def energy(roughness, up):
    """The two parts: what counts as often as the mirror mirrors straight ahead, and what comes on top at a flat angle."""
    a = max(roughness * roughness, 1e-4)
    side = math.sqrt(max(1.0 - up * up, 0.0))
    size = math.hypot(side * a, up)
    x, z = side * a / size, up / size
    first = second = 0.0
    for i in range(STEPS):
        round_ = 2.0 * math.pi * (i + 0.5) / STEPS
        for j in range(STEPS):
            # as Mirror in mirror.glsl
            high = (1.0 - (j + 0.5) / STEPS) * (1.0 + z) - z
            flat = math.sqrt(max(1.0 - high * high, 0.0))
            hx, hy, hz = (flat * math.cos(round_) + x) * a, flat * math.sin(round_) * a, high + z
            length = math.sqrt(hx * hx + hy * hy + hz * hz)
            hx, hz = hx / length, hz / length
            to = side * hx + up * hz
            out = 2.0 * to * hz - up
            if out <= 0.0:
                continue
            seen, lit = math.sqrt(a * a + (1.0 - a * a) * up * up), math.sqrt(a * a + (1.0 - a * a) * out * out)
            part = out * (up + seen) / (out * seen + up * lit)
            fresnel = max(1.0 - to, 0.0) ** 5
            first += (1.0 - fresnel) * part
            second += fresnel * part
    return first / STEPS ** 2, second / STEPS ** 2


def main():
    lines = ['// Written by tools/energy.py: how much light a rough mirror sends back. Each row is a roughness from 0 to 1, in it the directions from flat to',
             '// straight ahead, the square root of the cosine from 0 to 1.', f'const int ENERGY_SIZE = {SIZE};', 'const vec2 ENERGY[ENERGY_SIZE * ENERGY_SIZE] = vec2[](']
    for row in range(SIZE):
        parts = [energy(row / (SIZE - 1), max((i / (SIZE - 1)) ** 2, 1e-3)) for i in range(SIZE)]
        lines.append('    ' + ', '.join(f'vec2({a:.4f}, {b:.4f})' for a, b in parts) + (',' if row < SIZE - 1 else ');'))
    with open(FILE, 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
