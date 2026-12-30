# SPDX-License-Identifier: MPL-2.0
"""Build the two original, shared-origin binary STL parts for Origin's preview."""
from math import pi, sin, cos, sqrt
from pathlib import Path
from struct import pack

dest = Path(__file__).resolve().parents[1] / "Content" / "MotorExample"
dest.mkdir(exist_ok=True)
triangles = []


def tri(a, b, c):
    e = [v-u for u, v in zip(a, b)]
    f = [v-u for u, v in zip(a, c)]
    n = [e[i-2]*f[i-1]-e[i-1]*f[i-2] for i in range(3)]
    m = sqrt(sum(t*t for t in n))
    if m > 1e-9:
        triangles.append(pack("<12fH", *(t/m for t in n), *a, *b, *c, 0))


def quad(a, b, c, d):
    tri(a, b, c)
    tri(a, c, d)


def box(p, h, angle=0):
    def corner(i):
        x, y, z = [c + r*(1 if i & (1 << j) else -1)
                   for j, (c, r) in enumerate(zip(p, h))]
        return (x, y*cos(angle)-z*sin(angle), y*sin(angle)+z*cos(angle))
    for face in [(0, 4, 6, 2), (1, 3, 7, 5), (0, 1, 5, 4),
                 (2, 6, 7, 3), (0, 2, 3, 1), (4, 5, 7, 6)]:
        quad(*(corner(i) for i in face))


def lathe(profile, segments=72, y=0, z=0):
    def point(xr, i):
        x, r = xr
        return (x, y+r*cos(i*2*pi/segments), z+r*sin(i*2*pi/segments))
    for start, end in zip(profile, profile[1:]):
        for i in range(segments):
            quad(point(start, i), point(start, i+1),
                 point(end, i+1), point(end, i))


def write(name):
    with (dest / name).open("wb") as f:
        f.write(pack("<80sI", b"Origin - motor study / mm", len(triangles)))
        f.writelines(triangles)
    print(name, len(triangles))
    triangles.clear()


# Cooling shroud, ribbed stator, two end bells and bearing boss.
lathe([(-66, 0), (-66, 39), (-64, 42), (-61, 43), (-48, 43), (-47, 42),
       (-47, 40), (-43, 40), (-42, 44), (-36, 44), (-35, 38), (43, 38),
       (44, 45), (50, 45), (52, 43), (52, 37), (54, 37), (54, 31),
       (58, 26), (58, 18), (63, 18), (64, 16), (64, 9), (59, 9), (59, 0)])
for i in range(36):
    angle = i*2*pi/36
    if 7 <= i <= 11:
        continue
    box((4, 41, 0), (38, 4, .95), angle)
for i in range(8):
    angle = (i+.5)*2*pi/8
    y, z = 40*cos(angle), 40*sin(angle)
    lathe([(52, 0), (52, 3), (53, 3), (53, 0)], 16, y, z)
    lathe([(53, 0), (53, 2.6), (55, 2.6), (55.5, 2.1), (55.5, 0)], 6, y, z)
for side in [-1, 1]:
    box((4, side*35, -48), (45, 14, 3))
    box((4, side*29, -38), (32, 5, 8.5))
    for x in [-24, 32]:
        box((x, side*35, -39), (3, 6, 6))
box((-3, 0, 44), (20, 18, 9))
box((-3, 0, 54.5), (22, 20, 1.5))
for y in [-8, 8]:
    lathe([(-33, 0), (-33, 4), (-29, 4), (-29, 6), (-23, 6), (-23, 0)], 8, y, 45)
write("housing.stl")

# An asymmetric shaft key and a raised witness line make the motion visible.
lathe([(58, 0), (58, 8), (69, 8), (69, 7), (104, 7), (105, 6),
       (105, 2), (101, 2), (101, 0)], 48)
box((88, 0, 7.5), (13, 2, 1.1))
box((105.15, 0, 4), (.2, .65, 1.8))
write("shaft.stl")
