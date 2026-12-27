"""Original models of the DS version: the ride, the ball and the bubble. They are made here from turned outlines, boxes
and rings and use nothing from the disc. galaxy.py --figures writes them for figures with a "shape" in galaxies.json.
Units as in the levels (a jump is about 300), y is up, z is ahead.
usage: shapes.py     lists the shapes with their size"""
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


# --- the three rides -------------------------------------------------------------------------------------------------------
def skimmer():
    """The skimmer: a reed raft with outriggers and a striped sail fin"""
    s = Shape((214, 176, 104), (56, 150, 160), (246, 240, 224), (226, 104, 72))
    s.box((0, 0, 0), (90, 16, 190), 0, 0.92).box((0, 6, 215), (60, 14, 40), 3, 0.6)
    for x in (-150, 150): s.turned([(0, -34), (30, -20), (30, 14), (0, 28)], 6, [1, 1, 2], (x, 0, 60)).turned([(0, -34), (30, -20), (30, 14), (0, 28)], 6, [1, 1, 2], (x, 0, -80)).box((x, 0, -10), (22, 18, 90), 1)
    s.box((0, 12, 60), (150, 8, 14), 0).box((0, 12, -80), (150, 8, 14), 0)
    return s.sheet([(0, 16, -80), (0, 16, -200), (0, 190, -190)], 3).sheet([(0, 16, -80), (0, 190, -190), (0, 120, -90)], 2)


def rollglobe():
    """The globe: a patchwork ball"""
    return Shape((236, 232, 214), (72, 140, 196), (238, 158, 70), (96, 176, 120)).turned(ball(150, 8), 12, [1, (0, 0, 2), (0, 2, 0), (3, 0, 0), (0, 0, 3), (0, 2, 0), (2, 0, 0), 1])


def driftpearl():
    """The drift pearl: only its rims are solid, so that Mario is seen inside"""
    s = Shape((190, 236, 255), (255, 255, 255), (150, 190, 250)); s.hoop(170, 6, 14, (0, 1))
    for k in range(2):                    # two more, upright and at right angles
        for f, c, l in Shape(*s.colours).hoop(170, 6, 14, (2, 0)).faces: s.faces.append(([(p[0], p[2], -p[1]) if k else (p[1], p[0], -p[2]) for p in f], c, l))
    return s


# --- places: these stand in the level itself, at "own" in galaxies.json --------------------------------------------------------
COURSE_POINTS, COURSE_HALF = 96, 420      # samples of a course, half its width (RIDE_HALF in rides.c)
COURSES = {                               # knots of a closed curve around the origin: x, height, z
    "ripple": [(0, 0, -5200), (3600, 300, -4700), (6100, 900, -1900), (5200, 500, 1500), (2300, -100, 2300), (900, 300, 4900), (-2200, 900, 5600), (-4700, 1300, 3300),
               (-3300, 700, 500), (-5600, 100, -1700), (-3500, -200, -4600)],
    "corkwave": [(0, 0, -4600), (4300, 700, -5200), (6300, 1500, -2300), (3300, 1900, -500), (5400, 1300, 2400), (3000, 400, 5200), (-700, 0, 3600), (-3400, 800, 5400), (-6200, 1600, 2700),
                 (-3700, 1000, 200), (-6000, 300, -2500), (-3300, -100, -5000)]}


def course(name):
    knots = COURSES[name]; n = len(knots); out = []
    for i in range(COURSE_POINTS):
        t = i * n / COURSE_POINTS; k = int(t); f = t - k; a, b, c, d = (knots[(k + j) % n] for j in (-1, 0, 1, 2))
        out.append(tuple(0.5 * (2 * y + (z - x) * f + (2 * x - 5 * y + 4 * z - w) * f * f + (3 * y - x - 3 * z + w) * f ** 3) for x, y, z, w in zip(a, b, c, d)))
    return out


def waterway(name):
    """The course as a band of water with foam at its edges"""
    s = Shape((52, 140, 206), (70, 164, 220), (236, 248, 255), (30, 96, 160)); at = course(name); rows = []
    for i, p in enumerate(at):
        q, r = at[i - 1], at[(i + 1) % len(at)]; side = unit((r[2] - q[2], 0, q[0] - r[0]))
        rows.append([tuple(p[k] + side[k] * w + (0, drop, 0)[k] for k in range(3)) for w, drop in ((-COURSE_HALF - 70, -90), (-COURSE_HALF, 0), (0, -12), (COURSE_HALF, 0), (COURSE_HALF + 70, -90))])
    for i, a in enumerate(rows):
        b = rows[(i + 1) % len(rows)]
        for k, c in enumerate((2, i % 2, 1 - i % 2, 2)):
            for up in (-900, 900): s.face([a[k], a[k + 1], b[k + 1], b[k]], c if up < 0 else 3, (at[i][0], at[i][1] + up, at[i][2]))
    return s


PLACES = {name: (lambda n=name: waterway(n)) for name in COURSES}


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


def place(name, at):
    """(surface, [(points, texture coordinates)]) in the level"""
    return stand(PLACES[name](), at)


def stand(s, at=(0, 0, 0)):
    return OwnSurface(s), [([tuple(v + w for v, w in zip(p, at)) for p in t], [((c * 4 + 2) / 32, 1 - (l * 4 + 2) / 32)] * 3) for t, c, l in s.faces]


SHAPES = {f.__name__: f for f in (skimmer, rollglobe, driftpearl)}


def write(folder, name, shape, write_png, scale=0.004):
    """<name>.obj, its .mtl and its picture. Returns the lines for the asset compiler"""
    s = SHAPES[shape](); os.makedirs(folder, exist_ok=True); numbers, out = {}, ["mtllib %s.mtl" % name]
    if len(s.points()) > 384: raise SystemExit("%s has %d points, a figure may have 384" % (shape, len(s.points())))
    for c in range(COLOURS):
        for l in range(SHADES): out.append("vt %.5f %.5f" % ((c * 4 + 2) / 32, 1 - (l * 4 + 2) / 32))
    out.append("usemtl %s_own" % name)
    for t, c, l in s.faces:
        row = []
        for p in t[::-1]:                                                             # the engine's figures run the other way round
            key = tuple(round(v * scale, 5) for v in p)
            if key not in numbers: numbers[key] = len(numbers) + 1; out.append("v %.5f %.5f %.5f" % key)
            row.append("%d/%d" % (numbers[key], c * SHADES + l + 1))
        if len({r.split("/")[0] for r in row}) == 3: out.append("f " + " ".join(row))
    with open(os.path.join(folder, name + ".obj"), "w", newline="\n") as f: f.write("\n".join(out) + "\n")
    with open(os.path.join(folder, name + ".mtl"), "w", newline="\n") as f: f.write("newmtl %s_own\n\tmap_Kd %s_own.png\n" % (name, name))
    write_png(os.path.join(folder, name + "_own.png"), 32, 32, s.picture())
    return ["figure %s %s.obj 0.2 0.4" % (name, name), "end"]


if __name__ == "__main__":
    for name, make in {**SHAPES, **PLACES}.items():
        s = make(); p = s.points(); print("%-12s %3d triangles, %3d points, %s" % (name, len(s.faces), len(p), " x ".join("%d" % (max(q[k] for q in p) - min(q[k] for q in p)) for k in range(3))))
