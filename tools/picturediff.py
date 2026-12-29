#!/usr/bin/env python3
"""How different do two pictures look? Needs numpy and Pillow.

    picturediff.py REFERENCE PICTURE [ERRORS.png]

prints the average error as somebody sees it who switches between the two (0 = the same, 1 = black against white), and how much light there is in the
second picture compared with the first. ERRORS.png shows where: black = the same, white = most different.

The measure is FLIP: Andersson and others, "FLIP: A Difference Evaluator for Alternating Images", High Performance Graphics 2020; written from the paper.
Two pictures of a camera that stands still, one after the other, give the flicker.
"""
import math
import sys

import numpy
from PIL import Image

PER_DEGREE = 0.7 * 3840 / 0.7 * math.pi / 180.0        # pixels in a degree: a screen 0.7 m wide with 3840 pixels, 0.7 m away
TO_XYZ = numpy.array([[10135552 / 24577794, 8788810 / 24577794, 4435075 / 24577794],
                      [2613072 / 12288897, 8788810 / 12288897, 887015 / 12288897],
                      [1425312 / 73733382, 8788810 / 73733382, 70074185 / 73733382]])       # linear sRGB, D65
WHITE = TO_XYZ.sum(axis=1)
TO_RGB = numpy.linalg.inv(TO_XYZ)
# What the eye still sees of fine patterns in brightness, red-green and blue-yellow: sums of bells (a, b)
SENSITIVE = (((1.0, 0.0047),), ((1.0, 0.0053),), ((34.1, 0.04), (13.5, 0.025)))
WIDEST = 0.04
FEATURE = 0.082                                        # degrees: how wide the edges and points are that count
COLOUR_POWER, FEATURE_POWER = 0.7, 0.5
KNEE, KNEE_ERROR = 0.4, 0.95                           # differences of colour above 0.4 of the largest one share the last 5 percent


def load(path):
    """Height x width x 3, 0 to 1 as in the file"""
    with Image.open(path) as image:
        return numpy.asarray(image.convert('RGB'), dtype=numpy.float64) / 255.0


def to_linear(seen):
    return numpy.where(seen <= 0.04045, seen / 12.92, ((seen + 0.055) / 1.055) ** 2.4)


def brightness(picture):
    """The average light of the picture"""
    return float((to_linear(picture) @ TO_XYZ[1]).mean())


def to_opponents(linear):
    x, y, z = numpy.moveaxis(linear @ TO_XYZ.T / WHITE, -1, 0)
    return numpy.stack((116.0 * y - 16.0, 500.0 * (x - y), 200.0 * (y - z)), axis=-1)


def from_opponents(colours):
    y = (colours[..., 0] + 16.0) / 116.0
    xyz = numpy.stack((y + colours[..., 1] / 500.0, y, y - colours[..., 2] / 200.0), axis=-1) * WHITE
    return xyz @ TO_RGB.T


def to_lab(linear):
    """L*a*b*, the colours weaker where it is dark (Hunt)"""
    parts, edge = linear @ TO_XYZ.T / WHITE, 6.0 / 29.0
    x, y, z = numpy.moveaxis(numpy.where(parts > edge ** 3, numpy.cbrt(parts), parts / (3.0 * edge * edge) + 4.0 / 29.0), -1, 0)
    light = 116.0 * y - 16.0
    return numpy.stack((light, 0.01 * light * 500.0 * (x - y), 0.01 * light * 200.0 * (y - z)), axis=-1)


def distance(a, b):
    """HyAB: right for large differences of colour, too"""
    away = a - b
    return numpy.abs(away[..., 0]) + numpy.hypot(away[..., 1], away[..., 2])


def spread(plane, across, down):
    """Weights across, then down; beyond the border goes on what is at the border"""
    for axis, weights in ((1, across), (0, down)):
        reach, size = len(weights) // 2, plane.shape[axis]
        room = [(0, 0), (0, 0)]
        room[axis] = (reach, reach)
        wide = numpy.pad(plane, room, mode='edge')
        plane = numpy.zeros_like(plane)
        for i, weight in enumerate(weights):
            plane += weight * (wide[:, i:i + size] if axis == 1 else wide[i:i + size, :])
    return plane


def as_the_eye(colours):
    """Without the patterns that are too fine to be seen"""
    reach = math.ceil(3.0 * math.sqrt(WIDEST / (2.0 * math.pi ** 2)) * PER_DEGREE)
    places = numpy.arange(-reach, reach + 1) / PER_DEGREE
    planes = []
    for number, bells in enumerate(SENSITIVE):
        total, whole = 0.0, 0.0
        for a, b in bells:
            bell = numpy.exp(-math.pi ** 2 * places ** 2 / b)
            strength = a * math.sqrt(math.pi / b)
            total = total + strength * spread(colours[..., number], bell, bell)
            whole += strength * bell.sum() ** 2
        planes.append(total / whole)
    return numpy.clip(from_opponents(numpy.stack(planes, axis=-1)), 0.0, 1.0)


def features(bright):
    """How strong the edges and the points are at each pixel"""
    wide = 0.5 * FEATURE * PER_DEGREE
    reach = math.ceil(3.0 * wide)
    places = numpy.arange(-reach, reach + 1)
    bell = numpy.exp(-places ** 2 / (2.0 * wide * wide))
    found = []
    for kernel in (-places * bell, (places ** 2 / (wide * wide) - 1.0) * bell):
        kernel = numpy.where(kernel < 0.0, kernel / -kernel[kernel < 0.0].sum(), kernel / kernel[kernel > 0.0].sum())
        found.append(numpy.hypot(spread(bright, kernel, bell / bell.sum()), spread(bright, bell / bell.sum(), kernel)))
    return found


def flip(reference, picture):
    """The error of each pixel, 0 to 1"""
    if reference.shape != picture.shape:
        raise ValueError(f'the pictures have different sizes: {reference.shape[1::-1]} and {picture.shape[1::-1]}')
    a, b = to_opponents(to_linear(reference)), to_opponents(to_linear(picture))

    most = float(distance(to_lab(numpy.array([0.0, 1.0, 0.0])), to_lab(numpy.array([0.0, 0.0, 1.0])))) ** COLOUR_POWER
    colour, knee = distance(to_lab(as_the_eye(a)), to_lab(as_the_eye(b))) ** COLOUR_POWER, KNEE * most
    colour = numpy.where(colour < knee, colour * KNEE_ERROR / knee, KNEE_ERROR + (colour - knee) / (most - knee) * (1.0 - KNEE_ERROR))

    (edges_a, points_a), (edges_b, points_b) = (features((c[..., 0] + 16.0) / 116.0) for c in (a, b))
    feature = (numpy.maximum(numpy.abs(edges_a - edges_b), numpy.abs(points_a - points_b)) / math.sqrt(2.0)) ** FEATURE_POWER
    return numpy.clip(colour, 0.0, 1.0) ** (1.0 - numpy.clip(feature, 0.0, 1.0))


def paint(errors):
    """Black, violet, orange, white"""
    at = [0.0, 0.25, 0.5, 0.75, 1.0]
    ways = ([0, 80, 200, 250, 255], [0, 20, 60, 160, 255], [0, 130, 80, 60, 240])
    return Image.fromarray(numpy.stack([numpy.interp(errors, at, way) for way in ways], axis=-1).round().astype(numpy.uint8))


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    reference, picture = load(sys.argv[1]), load(sys.argv[2])
    try:
        errors = flip(reference, picture)
    except ValueError as wrong:
        sys.exit(str(wrong))
    light = brightness(reference)
    print(f'error {errors.mean():.4f}, light {(brightness(picture) / light - 1.0) * 100.0 if light > 0.0 else 0.0:+.1f} %')
    if len(sys.argv) == 4:
        paint(errors).save(sys.argv[3])


if __name__ == '__main__':
    main()
