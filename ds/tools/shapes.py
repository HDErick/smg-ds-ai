"""Shapes that the disc only describes by a path: the rails that the star ball rolls along. They are made here from boxes and rings.
Units as in the levels (a jump is about 300), y is up, z is ahead."""
import math, os, struct, zlib

SHADES, COLOURS = 8, 8                    # the picture of a figure: a column per colour, a row per shade, 4 x 4 dots each
LIGHT = (0.35, 0.85, 0.40)


def unit(v):
    n = math.sqrt(sum(x * x for x in v)) or 1.0
    return tuple(x / n for x in v)


def across(a, b, c):
    e, f = [y - x for x, y in zip(a, b)], [y - x for x, y in zip(a, c)]
    return (e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0])


class Shape:
    def __init__(self, *colours): self.colours, self.faces = colours, []

    def face(self, points, colour, inside):
        """A flat face, turned away from the point `inside`"""
        for k in range(1, len(points) - 1):
            t = [points[0], points[k], points[k + 1]]; n = across(*t)
            if sum(x * x for x in n) < 1e-3: continue
            middle = [sum(p[i] for p in t) / 3 - inside[i] for i in range(3)]
            if sum(x * y for x, y in zip(n, middle)) > 0: t[1], t[2] = t[2], t[1]          # clockwise from outside, like the disc's models
            else: n = tuple(-x for x in n)
            lit = 0.62 + 0.38 * sum(x * y for x, y in zip(unit(n), unit(LIGHT)))
            self.faces.append((t, colour, max(0, min(SHADES - 1, round((1 - lit) * SHADES)))))

    def turned(self, outline, sides, colours, at=(0, 0, 0), turn=0.0, wave=0.0):
        """outline: (radius, height) from the bottom up. colours: one per band, or one per side of a band. wave: every other side stands out"""
        ring = lambda r, y: [(at[0] + r * (1 + wave * (i % 2)) * math.sin(2 * math.pi * (i + turn) / sides), at[1] + y,
                              at[2] + r * (1 + wave * (i % 2)) * math.cos(2 * math.pi * (i + turn) / sides)) for i in range(sides)]
        rings = [ring(r, y) for r, y in outline]
        for k, (a, b) in enumerate(zip(rings, rings[1:])):
            c = colours[k % len(colours)]; inside = (at[0], at[1] + (outline[k][1] + outline[k + 1][1]) / 2, at[2])
            if outline[k][1] == outline[k + 1][1]: inside = (at[0], inside[1] + (1 if outline[k][0] < outline[k + 1][0] else -1) * 50, at[2])
            for i in range(sides):
                j = (i + 1) % sides; self.face([a[i], a[j], b[j], b[i]], c[i % len(c)] if isinstance(c, tuple) else c, inside)
        return self

    def box(self, at, half, colour, top=1.0):
        """top: size of the upper side against the lower one"""
        x, y, z = half; p = lambda i, j, k: (at[0] + i * x * (top if j > 0 else 1), at[1] + j * y, at[2] + k * z * (top if j > 0 else 1))
        for f in (((-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1)), ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)), ((-1, -1, -1), (-1, 1, -1), (-1, 1, 1), (-1, -1, 1)),
                  ((1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)), ((-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)), ((-1, 1, -1), (1, 1, -1), (1, 1, 1), (-1, 1, 1))):
            self.face([p(*c) for c in f], colour, at)
        return self

    def hoop(self, radius, thick, sides, colour, at=(0, 0, 0)):
        for i in range(sides):
            p = []
            for a in (i, i + 1):
                s, c = math.sin(2 * math.pi * a / sides), math.cos(2 * math.pi * a / sides)
                p.append([(at[0] + (radius + dr) * s, at[1] + dy, at[2] + (radius + dr) * c) for dr, dy in ((thick, 0), (0, thick), (-thick, 0), (0, -thick))])
            middle = tuple(sum(q[k][i2] for q in p for k in range(4)) / 8 for i2 in range(3))
            for k in range(4): self.face([p[0][k], p[1][k], p[1][(k + 1) % 4], p[0][(k + 1) % 4]], colour[i % len(colour)] if isinstance(colour, tuple) else colour, middle)
        return self

    def sheet(self, points, colour):
        """Seen from both sides"""
        self.face(points, colour, (points[0][0], points[0][1] - 1000, points[0][2])); self.face(points, colour, (points[0][0], points[0][1] + 1000, points[0][2]))
        return self

    def points(self): return {tuple(round(v, 2) for v in p) for t, _, _ in self.faces for p in t}

    def picture(self):
        px = []
        for y in range(32):
            for x in range(32):
                c = self.colours[min(x // 4, len(self.colours) - 1)]; l = 1.12 - 0.095 * (y // 4)
                px.append((*(max(0, min(255, round(v * l))) for v in c), 255))
        return px


def ball(radius, steps, squash=1.0): return [(radius * math.sin(math.pi * k / steps), -radius * squash * math.cos(math.pi * k / steps)) for k in range(steps + 1)]


# --- this one stands in the level itself ----------------------------------------------------------------------------------------
def track(path):
    """Two rails below a path that a rolling ball follows (rides.c)"""
    s = Shape((222, 166, 60), (150, 104, 40), (240, 214, 130), (96, 104, 124)); rows = []
    for i, p in enumerate(path):
        q, r = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]; side = unit((r[2] - q[2], 0, q[0] - r[0])) if abs(r[0] - q[0]) + abs(r[2] - q[2]) > 1 else (1, 0, 0)
        rows.append([tuple(p[k] + side[k] * w for k in range(3)) for w in (-105, -65, 65, 105)])
    for i, (a, b) in enumerate(zip(rows, rows[1:])):
        for k in (0, 2):
            for up in (-300, 300): s.face([a[k], a[k + 1], b[k + 1], b[k]], i % 2 if up < 0 else 3, (a[k][0], a[k][1] + up, a[k][2]))
    return s


class OwnSurface:
    """Stands for a material of the disc where galaxy.py wants one"""
    painted = False
    def __init__(self, shape): self.shape = shape
    def picture(self, mean): return self.shape.picture()
    def light(self, colour): return (1.0, 1.0, 1.0)


def stand(s, at=(0, 0, 0)):
    return OwnSurface(s), [([tuple(v + w for v, w in zip(p, at)) for p in t], [((c * 4 + 2) / 32, 1 - (l * 4 + 2) / 32)] * 3) for t, c, l in s.faces]
