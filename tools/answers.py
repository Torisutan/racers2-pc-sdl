#!/usr/bin/env python3
"""Is the light of the path tracer right? Lets the game show small scenes whose light follows from a formula ("/answer N", src/render/TestScene.cpp)
and compares.

    answers.py PROGRAM [more arguments for it]

in a folder with the game's data. Wants a graphics card that can follow rays. The result is not 0 if an answer is wrong.
"""
import array
import concurrent.futures
import math
import os
import subprocess
import sys
import tempfile

WIDTH, HEIGHT, PATHS, PART = 320, 240, 4096, 20        # compared are averages over PART x PART pixels
LAMP, POWER = (0.0, 1.0, 8.0), 0.869


def linear(seen):
    return seen / 12.92 if seen <= 0.04045 else ((seen + 0.055) / 1.055) ** 2.4


def fade(away):
    return (1.0 - (away / 100.0) ** 4) ** 2


def lamp_strength():
    """As cModernRenderer::FindLamps: as bright as in 2001 at half of the range."""
    seen = POWER * fade(50.0) / 50.0
    return seen * (seen * (seen * 0.305306011 + 0.682171111) + 0.012522878) * 50.0 ** 2 / fade(50.0)


def way(x, y):
    return ((x + 0.5) / WIDTH * 2.0 - 1.0) / 1.5, -((y + 0.5) / HEIGHT * 2.0 - 1.0) / 2.0, 1.0


def meets_ball(to, middle):
    """The distance, None = it goes past. Radius 1"""
    size, half, rest = sum(t * t for t in to), sum(t * m for t, m in zip(to, middle)), sum(m * m for m in middle) - 1.0
    root = half * half - size * rest
    return (half - math.sqrt(root)) / size if root > 0.0 else None


def ball(x, y):
    to, middle = way(x, y), (0.0, 0.0, 5.0)
    at = meets_ball(to, middle)
    if at is None:
        return None
    faces = sum((t * at - m) * s for t, m, s in zip(to, middle, (-1.0, 1.0, -1.0))) / math.sqrt(3.0)
    return faces if faces > 0.15 else None             # nearer to the night side the corners of the ball count


def floor(x, y):
    """Without the colour of the floor and the strength of the lamp"""
    to = way(x, y)
    if to[1] >= -0.05 or meets_ball(to, LAMP) is not None:
        return None
    at = -2.0 / to[1]
    away = math.dist([t * at for t in to], LAMP)
    return 3.0 / away ** 3 if away < 12.0 else None


def render(program, more, number):
    with tempfile.TemporaryDirectory() as folder:
        name = os.path.join(folder, 'light.pfm')
        run = [program, '/windowed', '/multi', '/background', '/nomovies', '/seed', '5', '/width', str(WIDTH), '/height', str(HEIGHT), '/demo', '0', '/steps', '25', '/pictures', '20',
               '/statehash', os.path.join(folder, 'state.txt'), '/fast', '5', '/renderer', 'pathtracing', '/reference', str(PATHS), '/answer', str(number), '/light', name] + more
        subprocess.run(run, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300, check=False)
        with open(name, 'rb') as file:
            assert file.readline() == b'PF\n' and file.readline().split() == [str(WIDTH).encode(), str(HEIGHT).encode()]
            little = float(file.readline()) < 0.0
            values = array.array('f', file.read())
    if little != (sys.byteorder == 'little'):
        values.byteswap()
    return [[values[((HEIGHT - 1 - y) * WIDTH + x) * 3 + 1] for x in range(WIDTH)] for y in range(HEIGHT)]


def parts(light, answer):
    """For each part of the picture that has an answer everywhere: the light and the answer"""
    for top in range(0, HEIGHT, PART):
        for left in range(0, WIDTH, PART):
            pixels = [(x, y) for y in range(top, top + PART) for x in range(left, left + PART)]
            answers = [answer(x, y) for x, y in pixels]
            if None not in answers:
                yield sum(light[y][x] for x, y in pixels) / len(pixels), sum(answers) / len(pixels)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    program, more = sys.argv[1], sys.argv[2:]
    with concurrent.futures.ThreadPoolExecutor(4) as several:
        lights = dict(zip(range(1, 8), several.map(lambda number: render(program, more, number), range(1, 8))))
    grey, strength = linear(0.7354), lamp_strength()
    tests = [
        ('the sun on a matt ball', 1, ball, 0.005),
        ('a grey box that glows', 2, lambda x, y: linear(0.3) / (1.0 - grey), 0.005),
        ('a white box that glows', 3, lambda x, y: linear(0.1) / (1.0 - linear(0.95)), 0.005),
        ('a lamp over a matt floor', 4, lambda x, y: None if floor(x, y) is None else floor(x, y) * grey * strength * fade(6.0), 0.01),
        ('the same as a ball that glows', 5, lambda x, y: None if floor(x, y) is None else floor(x, y) * grey, 0.01),
        ('plastic: aimed at the lamp, and found by chance', 6, lambda x, y: None if floor(x, y) is None else lights[7][y][x] * strength, 0.02)]
    wrong = 0
    for name, number, answer, most in tests:
        found = list(parts(lights[number], answer))
        if not found:
            print(f'{number} {name}: NOTHING SEEN')
            wrong += 1
            continue
        average = sum(a for a, _ in found) / sum(b for _, b in found) - 1.0
        worst = max((a / b - 1.0 for a, b in found), key=abs)
        good = abs(average) < most / 2.0 and abs(worst) < 3.0 * most
        wrong += not good
        print(f'{number} {name}: average {average * 100.0:+.2f} %, worst of {len(found)} parts {worst * 100.0:+.2f} %, {"ok" if good else "WRONG"}')
    print('answers: ok' if wrong == 0 else f'answers: {wrong} WRONG')
    return wrong != 0


if __name__ == '__main__':
    sys.exit(main())
