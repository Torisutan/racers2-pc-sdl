#!/usr/bin/env python3
"""How near is a renderer to the right light? Shows twenty places, four in each world, with it and with the path tracer, and compares them (picturediff.py).

    places.py PROGRAM FOLDER [RENDERER [more arguments for it]]

in a folder with the game's data. RENDERER is "modern" if left out. FOLDER gets the pictures, and a sheet for each world: reference, picture, errors. The
references are made once for each program, since its materials and lamps are in them too. Wants a graphics card that can follow rays, numpy and Pillow.
The pictures show the game, so they do not belong into the repository. The result is not 0 if something could not be compared.
"""
import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys

os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')      # five compare at once, before numpy is loaded

from PIL import Image

import picturediff

WORLDS = ('Sandy Bay', 'Arctic', 'Dino Island', 'Mars', 'Xalax')       # demo races 0 to 4
STEPS = (300, 700, 1100, 1500)                                         # the races end before 2000, and the next one counts from 0 again
WIDTH, HEIGHT, PATHS = 960, 540, 256                                  # with 1024 paths the errors of a place are the same to 0.001
DATA = ('COMPRESS.INF', 'FILELIST.INF', 'GAMEDATA.GTC', 'game data')


def play(program, folder, world, arguments):
    """One race. It has a folder of its own, as pictures land in the current one"""
    os.makedirs(folder, exist_ok=True)
    for name in os.listdir(folder):
        if re.fullmatch(r'picture_\d+\.bmp|state\.txt', name):
            os.remove(os.path.join(folder, name))
    for name in DATA:
        link = os.path.join(folder, name)
        if os.path.exists(name) and not os.path.lexists(link):
            os.symlink(os.path.abspath(name), link)
    # The same exposure for all, else the eye that gets used to the light is compared. One step for each picture, as smoothing over time needs it, and the
    # same for the reference: the camera of a demo race follows the pictures
    run = [program, '/windowed', '/multi', '/background', '/nomovies', '/seed', '5', '/width', str(WIDTH), '/height', str(HEIGHT), '/demo', str(world), '/fast', '1', '/exposure', '100',
           '/pictures', ','.join(map(str, STEPS)), '/statehash', 'state.txt', '/steps', str(STEPS[-1] + 5)] + arguments
    with open(os.path.join(folder, 'log.txt'), 'wb') as log:
        try:
            subprocess.run(run, cwd=folder, stdout=log, stderr=subprocess.STDOUT, timeout=600, check=False)
        except subprocess.TimeoutExpired:
            pass                                       # the pictures that are missing are named later


def states(folder):
    """The state of the race at each step, of the last race in the file"""
    with open(os.path.join(folder, 'state.txt'), encoding='ascii') as file:
        return {line.split()[0]: line for line in file if line.strip()}


def make_reference(program, folder, world, key):
    made = os.path.join(folder, 'made.txt')
    if os.path.exists(made):
        with open(made, encoding='ascii') as file:
            if file.read() == key:
                return
        os.remove(made)
    play(program, folder, world, ['/renderer', 'pathtracing', '/reference', str(PATHS)])
    if all(os.path.exists(os.path.join(folder, f'picture_{step}.bmp')) for step in STEPS):
        with open(made, 'w', encoding='ascii') as file:
            file.write(key)


def compare(right, shown, sheet):
    """For each place the error and the light, or what is wrong"""
    found, rows = [], []
    for step in STEPS:
        try:
            a, b = (picturediff.load(os.path.join(folder, f'picture_{step}.bmp')) for folder in (right, shown))
            if states(right)[str(step)] != states(shown)[str(step)]:
                raise ValueError('another moment of the race')
            errors = picturediff.flip(a, b)
        except (OSError, KeyError, ValueError) as wrong:
            found.append(str(wrong) or type(wrong).__name__)
            continue
        found.append((float(errors.mean()), picturediff.brightness(b) / picturediff.brightness(a) - 1.0))
        rows.append([Image.open(os.path.join(folder, f'picture_{step}.bmp')).convert('RGB') for folder in (right, shown)] + [picturediff.paint(errors)])
    if rows:
        whole = Image.new('RGB', (WIDTH * 3 // 2, HEIGHT // 2 * len(rows)))
        for down, row in enumerate(rows):
            for across, picture in enumerate(row):
                whole.paste(picture.resize((WIDTH // 2, HEIGHT // 2)), (across * WIDTH // 2, down * HEIGHT // 2))
        whole.save(sheet)
    return found


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    program, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    renderer, more = (sys.argv[3:] + ['modern'])[0], sys.argv[4:]
    with open(program, 'rb') as file:
        key = f'{hashlib.sha256(file.read()).hexdigest()} {WIDTH} {HEIGHT} {PATHS} {STEPS}\n'
    worlds = range(len(WORLDS))
    rights, showns = ([os.path.join(folder, f'{name}{world}') for world in worlds] for name in ('reference', renderer))
    with concurrent.futures.ThreadPoolExecutor(5) as several:
        races = [several.submit(make_reference, program, rights[world], world, key) for world in worlds]
        races += [several.submit(play, program, showns[world], world, ['/renderer', renderer] + more) for world in worlds]
        for race in races:
            race.result()
    with concurrent.futures.ProcessPoolExecutor(5) as several:
        found = list(several.map(compare, rights, showns, [os.path.join(folder, f'{renderer}{world}.png') for world in worlds]))
    wrong = 0
    for name, places in zip(WORLDS, found):
        good = [place for place in places if not isinstance(place, str)]
        for step, place in zip(STEPS, places):
            if isinstance(place, str):
                print(f'{name}, step {step}: NOT COMPARED, {place}')
                wrong += 1
        if good:
            print(f'{name}: error {sum(e for e, _ in good) / len(good):.3f}, light {sum(l for _, l in good) / len(good) * 100.0:+.0f} %; places '
                  + ', '.join(f'{e:.3f} {l * 100.0:+.0f} %' for e, l in good))
    everything = [place for places in found for place in places if not isinstance(place, str)]
    if everything:
        print(f'{len(everything)} places: error {sum(e for e, _ in everything) / len(everything):.4f}')
    return wrong != 0


if __name__ == '__main__':
    sys.exit(main())
