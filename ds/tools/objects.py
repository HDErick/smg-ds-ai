"""Makes the game's objects and enemies anew from the original models on the disc.
usage: objects.py <smg-gba folder> <output folder> <galaxy.gba> <symbols from nm> [--compare] [names]

original(): every figure of the game was cut down from an original model and wears one small picture of it. Here the original is
simplified as far as the DS needs, once for near by and once more for further away, and keeps its own pictures, in 1 to 4 KB
for all of them. Its points are weighted sums of the points of the game's figure, so every animation keeps working.
rounded(): for figures where that does not work out. The edges of the game's figure are split where the original bulges most;
it keeps the game's picture.
The figures that galaxy.py adds from the disc (galaxies.json) go the same way, with the poses that it wrote for them.
Writes objects.s: the models for the cartridge window, and a table that says which figure each one stands for.

figures.json says which version a figure gets: "gba", "rounded", "original" or "detailed" (more triangles, larger pictures).
Without an entry it is "original" if nothing speaks against it, else "rounded".
--compare also writes compare.s: all versions of all figures, for the page of the test ROM that shows them side by side."""
import hashlib, json, math, multiprocessing, os, pickle, re, struct, subprocess, sys, time

ARGS = sys.argv[1:]
import hires as H
from hires import sub, dot, cross, unit
import figures as F
import galaxy as G
import room
from common import read_pak

GBA, OUT, ROM, SYMBOLS = ARGS[:4]
COMPARE, ONLY = "--compare" in ARGS, [a for a in ARGS[4:] if a != "--compare"]
HERE = os.path.dirname(os.path.abspath(__file__))
MADE = os.path.join(HERE, "..", "build", "figures")        # what was converted before
VERSIONS = "gba", "rounded", "original", "detailed"
UPSIDE_DOWN = "icewaterupdownparts", "lavaupdownparts"   # the game's own cannot be seen from above
# it has a better model of its own, the game bends it anew each frame, or never shows it
SKIP = "earthenpipe", "plant", "planttop"
# The game cut large objects into pieces for its small pictures. Pieces on the same joint move as one, so they get one model together:
# (pattern of the pieces' names, name of the whole)
WHOLES = [(r"valveswitch_part0[0-3]$", "valveswitch_base"), (r"valveswitch_part0[45]$", "valveswitch_wheel"), (r"(\w+)_part\d+$", r"\1"), (r"(icevolcanoclimbingwall)_c\d+$", r"\1"),
          (r"(phantomfloater[abc])\d$", r"\1"), (r"(mariolauncher|shutterdoore)j(\d)p\d$", r"\1_\2")]
VARIANTS = [(r"(polesquare)\d+$", r"\1")]      # the same thing in other lengths: chosen together
MORE, MOST = 1.8, 400         # rounded() - triangles: times the figure's, and at most
FINE, FINE_LEAST, FINE_MOST = 2.3, 180, 340      # original() - the same for near by; from further away it has as many as the game's figure
MIDDLE_LEAST = 70            # triangles: for the distance as many as the game's own figure has, but not fewer than this
ICE = "crystalcagel crystalcageldamage crystalcagelbreak crystalcages eggcrystalmintact eggcrystalmwreck honeycrystalbreak honeycrystalwreck mariofreezeice mariofreezeicebreak"
BUBBLE = "airbubble"                    # all of it only bends what lies behind
CLEAR = (*ICE.split(), "honeycrystalcage", "crystalbox", BUBBLE)      # of these, what only mirrors the surroundings is see-through, as in the original
KEEP = {n: "ice, which only shows its surroundings" for n in ICE.split()} | {"starbit%d" % i: "lives on its shine" for i in range(6)}      # figures that are better off with rounded(): why
KEEP |= {"powerstarempty": "see-through in the game", "itembubble": "would hide what is in the bubble", "greencaterpillarbigface": "loses its face", "forestobstaclewood": "loses its shape", "hanachanhead": "holds the calm and the angry head at once", "powerupfire": "loses its rings"} | {n: "a coin is all fine relief" for n in ("coin", "purplecoin", "questioncoin")}
OWN_TINT = "rabbit",          # the game's picture is coloured differently from the original's; only as bright, then
KILOBYTES = 1, 2, 4           # for all pictures of a figure
DETAILED = dict(fine=4.5, least=350, most=700, kilobytes=(2, 4, 8))      # the "detailed" version
# other models of the same character by the original's artists, with their number of triangles left as it is
OTHERS = {("luiginpc", "original"): dict(model="ObjectData/LuigiNPCLow.arc:luiginpclow.bdl", least=700, most=700, kilobytes=(4, 8), leave=(8, 9, 10, 12), eyes=(5, (2, 3, 4))),
          ("peach", "original"): dict(lit=True, solid=True, eyes=(6, (7, 0, 1)), dear={6: 10}, plain=((0.46, 0.76, 0.48, 0.81), (0.46, 0.19)), kilobytes=(4, 8)),
          # the finer one is for the pictures without Bowser, the simpler one for all others (scene_detail in scenes.c)
          ("spidergland", "original"): dict(middle=56), ("spiderspot", "original"): dict(middle=104),      # up to seven at once on Tarantox, in pictures that are full without them
          ("elbazooka", "original"): dict(least=460, most=470, middle=250), ("elbazookabase", "original"): dict(least=140, most=160, middle=70),       # alone on his planet in Toy Time
          ("trash", "original"): dict(least=190, most=190, middle=64, far=(0, 1, 4, 12)),                                         # fifteen at once, around a robot with Bob-ombs
          ("peach", "detailed"): dict(lit=True, solid=True, eyes=(6, (7, 0, 1)), dear={6: 10}, plain=((0.46, 0.76, 0.48, 0.81), (0.46, 0.19)), least=1000, most=1000, middle=400, points=640, kilobytes=(8,)),
          ("luiginpc", "detailed"): dict(model="ObjectData/LuigiNPCMiddle.arc:luiginpcmiddle.bdl", least=700, most=700, kilobytes=(8,), leave=(8, 9, 10, 12), eyes=(5, (2, 3, 4)))}
TOOL = os.path.join(HERE, "..", "build", "pictures")
ADDED = os.path.join(HERE, "..", "build", "galaxies", "figures")       # what galaxy.py made of the figures in galaxies.json
CLOSE = "peach koopajr koopajrship koopa beam_robot beam_robot_head runaway penguincoach meteor fireball_hot lavabubble bowser_shell bowser_rock jr_pod sling_pod".split()      # of these "detailed", unless figures.json says something else
LEAST = 0.004                 # of the size: smaller bulges are not worth a triangle


def closest(p, a, b, c):
    """weights of the corners for the point of the triangle nearest to p"""
    ab, ac, ap = sub(b, a), sub(c, a), sub(p, a)
    d1, d2 = dot(ab, ap), dot(ac, ap)
    if d1 <= 0 and d2 <= 0: return 1.0, 0.0, 0.0
    bp = sub(p, b); d3, d4 = dot(ab, bp), dot(ac, bp)
    if d3 >= 0 and d4 <= d3: return 0.0, 1.0, 0.0
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0: v = d1 / ((d1 - d3) or 1); return 1 - v, v, 0.0
    cp = sub(p, c); d5, d6 = dot(ab, cp), dot(ac, cp)
    if d6 >= 0 and d5 <= d6: return 0.0, 0.0, 1.0
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0: w = d2 / ((d2 - d6) or 1); return 1 - w, 0.0, w
    va = d3 * d6 - d5 * d4
    if va <= 0 and d4 - d3 >= 0 and d5 - d6 >= 0: w = (d4 - d3) / ((d4 - d3 + d5 - d6) or 1); return 0.0, 1 - w, w
    n = va + vb + vc
    return (va / n, vb / n, vc / n) if n else (1.0, 0.0, 0.0)


class Surface:
    def __init__(self, triangles):                                # three points each
        self.t = triangles
        self.mid = [tuple(sum(p[k] for p in t) / 3 for k in range(3)) for t in triangles]
        self.r = [max(math.dist(m, p) for p in t) for m, t in zip(self.mid, triangles)]
        self.n = [unit(cross(sub(t[1], t[0]), sub(t[2], t[0]))) for t in triangles]

    def near(self, p, normal=None, turn=0.0, among=None):
        """(cost, triangle, weights): the nearest one, those facing elsewhere counting as further away"""
        best = (1e30, -1, None)
        for low, i in sorted((max(0.0, math.dist(p, self.mid[i]) - self.r[i]), i) for i in (range(len(self.t)) if among is None else among)):
            if low * low >= best[0]: break
            t = self.t[i]; w = closest(p, *t)
            d = sum((sum(w[c] * t[c][k] for c in range(3)) - p[k]) ** 2 for k in range(3))
            if normal: d += (turn * (1 - dot(normal, self.n[i]))) ** 2
            if d < best[0]: best = (d, i, w)
        return best


def figure(name, rom, at):
    h = struct.unpack_from("<4H5I", rom, at)
    points = [struct.unpack_from("<3h", rom, at + h[4] + i * 6) for i in range(h[0])]
    tris = []
    for i in range(h[1]):
        r = struct.unpack_from("<H2hH2hH2h2H", rom, at + h[6] + i * 22)
        tris.append(([r[0], r[3], r[6]], [(r[1], r[2]), (r[4], r[5]), (r[7], r[8])], r[9], r[10] >> 3 & 1))
    return points, tris


def main_layer(s):
    """The layer that the others follow: not a grey pattern repeated all over (the weave of clothes) if there is a coloured one"""
    layers = [o for o in s.orders if o and o[0] < 8 and o[1] < 8 and s.maps[o[1]] and s.source(o[0]) is not None]
    grey = lambda o: all(max(c[:3]) - min(c[:3]) < 0.04 for c in (s.maps[o[1]].average((x + 0.5) / 8, (y + 0.5) / 8, 1 / 8, 1 / 8) for y in range(8) for x in range(8)))
    return s.first if len(set(layers)) < 2 or not grey(s.first) else next((o for o in layers if not grey(o)), s.first)


class Original(H.Mesh):
    """An original model whose corners know how the picture of their material lies: (point, piece, (u, v) in units of length)"""
    def __init__(self, model):
        data = model.data; j3d = G.pool.Model(data); textures = [G.Texture(data, h) for h in G.textures_gx.j3d_texture_headers(data)]
        self.info = G.material_info(data); self.surfaces = [G.Surface(data, j3d, i, info, textures) for i, info in enumerate(self.info)]
        for s in self.surfaces: s.first = main_layer(s)
        mat, _ = j3d.sec["MAT3"]; init, remap, cull = (mat + G.u32(data, mat + 0x0C + 4 * k) for k in (0, 1, 4))
        self.both = [G.u32(data, cull + 4 * data[init + 0x14C * G.u16(data, remap + 2 * i) + 1]) == 0 for i in range(len(self.info))]      # seen from both sides
        self.pos, self.raw, self.skin, self.paint, ids, faces = [], [], [], {}, {}, []
        self.order = list(dict.fromkeys(m for m, _, _ in model.shapes))      # the materials as galaxy.py numbers them, by where they first come
        for (m, verts, tris), placed in zip(model.shapes, H.J.bind_geometry(model)):
            s = self.surfaces[m]; src = s.source(s.first[0]) if s.first else None; array = model.arrays.get(13 + src) if src is not None else None; corner = []
            shine = next(((c, k) for c, k in filter(None, s.orders) if c < 8 and k < 8 and s.maps[k] and s.gens[c] and s.gens[c][1] == 1), None) if not s.first else None
            if shine: s.first = shine                             # only a picture of the surroundings, laid by the direction of the surface
            for (drw, att), p in zip(verts, placed):
                skin = tuple(sorted((j, round(w, 4)) for j, w in model.influences(drw))); key = (tuple(round(x, 2) for x in p), skin)
                if key not in ids: ids[key] = len(self.pos); self.pos.append(tuple(p)); self.raw.append(tuple(model.arrays[9][att[9]][:3])); self.skin.append(dict(skin))
                uv = s.lay(s.first[0], *array[att[13 + src]][:2]) if array and 13 + src in att else (0.0, 0.0)
                if s.first and s.gens[s.first[0]][1] == 1 and 10 in att and 10 in model.arrays: n = model.arrays[10][att[10]]; uv = 0.5 + 0.48 * n[0], 0.5 - 0.48 * (0.7 * n[1] - 0.7 * n[2])
                if s.painted and 11 in att and 11 in model.arrays: self.paint.setdefault((ids[key], m), []).append(model.arrays[11][att[11]][:3])
                corner.append((ids[key], uv))
            for a, b, c in tris:                                  # the console's front faces run clockwise
                if len({corner[a][0], corner[b][0], corner[c][0]}) == 3: faces.append((m, corner[a], corner[c], corner[b]))
        def even(s):                                              # one colour all over: how it lies would only hold corners in place
            px = s.picture([1.0] * 3, 16, 16); return all(max(p[k] for p in px) - min(p[k] for p in px) < 12 for k in range(4))
        flat = {m for m in {f[0] for f in faces} if even(self.surfaces[m])}
        self.pieces([(m, *(((c[0], (0.0, 0.0)) if m in flat else c) for c in f)) for m, *f in faces])

    def pieces(self, faces):
        """Separate parts get a number of their own, and small ones more weight: eyebrows would be the first to go"""
        up = {}
        def top(p):
            while up.setdefault(p, p) != p: p = up[p]
            return p
        place = lambda c: tuple(round(x, 1) for x in self.pos[c[0]])
        for m, *f in faces:
            for c in f[1:]: up[top(place(c))] = top(place(f[0]))
        area = lambda f: math.sqrt(sum(x * x for x in cross(*(sub(self.pos[f[k][0]], self.pos[f[0][0]]) for k in (1, 2))))) / 2
        self.piece, sizes, flat = {}, {}, {}
        for m, *f in faces:
            key = self.piece.setdefault((m, top(place(f[0]))), len(self.piece)); sizes[key] = sizes.get(key, 0) + area(f); v = flat.setdefault(m, [0.0, 0.0]); (a, b, c) = (x[1] for x in f)
            v[0] += area(f); v[1] += abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2
        self.long = {m: min(max(math.sqrt(a / b), 1.0), 5000.0) * 0.35 if b > 1e-9 else 1.0 for m, (a, b) in flat.items()}      # a repeat of the picture, as galaxy.py counts it
        self.material = {k: m for (m, _), k in self.piece.items()}; total = sum(sizes.values()) or 1
        self.weight = {k: min(8.0, (total / max(a, 1e-6 * total)) ** 0.4) for k, a in sizes.items()}
        self.faces = list(dict.fromkeys(tuple((c[0], self.piece[m, top(place(f[0]))], tuple(round(x * self.long[m], 3) for x in c[1])) for c in f) for m, *f in faces)); self.normals()

    def from_above(self, model, leave, rings, sides):
        """A round plate, made of rings at the original's own heights: at `rings` from the middle, at its rim, and the rim's lower edge. It wears one
        picture, laid on from above (above.py). Cut down like other models it would sink into the ground in places, above which it is only a little"""
        import above
        faces = [[self.pos[c[0]] for c in f] for f in self.faces if self.material[f[0][1]] not in leave]; reach = 1.01 * max(abs(p[k]) for f in faces for p in f for k in (0, 2))
        def heights(x, z):                                        # of all that lies above or below this spot
            out = []
            for a, b, c in faces:
                d = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])
                if abs(d) < 1e-6: continue
                u = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / d; v = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / d
                if u > -1e-4 and v > -1e-4 and u + v < 1.0001: out.append(a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]))
            return out
        way = [(math.sin(2 * math.pi * k / sides), math.cos(2 * math.pi * k / sides)) for k in range(sides)]; low = min(p[1] for f in faces for p in f)
        rim = [max(r for r in range(20, int(reach) + 1) if heights(x * r, z * r)) - 0.5 for x, z in way]; self.pos = [(0.0, max(heights(0.01, 0.01)), 0.0)]
        for r in (*rings, 0, 0): self.pos += [(x * (r or q), max(heights(x * (r or q), z * (r or q))), z * (r or q)) for (x, z), q in zip(way, rim)]
        self.pos[-sides:] = [(x, low, z) for x, _, z in self.pos[-sides:]]; at = lambda ring, k: 1 + ring * sides + k % sides; made = [(0, at(0, k), at(0, k + 1)) for k in range(sides)]
        for ring in range(len(rings) + 1):
            for k in range(sides): made += [(at(ring, k), at(ring + 1, k), at(ring + 1, k + 1)), (at(ring, k), at(ring + 1, k + 1), at(ring, k + 1))]
        self.raw, self.skin, self.paint = list(self.pos), [{} for _ in self.pos], {}; s = self.surfaces[0]; self.both[0] = False; s.painted = False; s.first = None
        done = above.painted(model, leave, reach, 128, os.path.join(MADE, model + "_above")); lay = lambda p: (p, tuple(0.5 + 0.5 * self.pos[p][k] / reach for k in (0, 2)))
        s.full = lambda: ((128, 128), (False, False)); s.picture = lambda paint, wide=128, high=128, half=None: [done[y * 128 // high * 128 + x * 128 // wide] for y in range(high) for x in range(wide)]
        self.pieces([(0, *(lay(p) for p in f)) for f in made])

    def plain(self):
        """Characters whose stages count on the console's lights: the main picture as it is"""
        def picture(s, paint, wide=32, high=32, half=(False, False)):
            tex = s.maps[s.first[1]]; du, dv = ((2 if tex.wrap[k] == 2 and not half[k] else 1) / n for k, n in enumerate((wide, high))); out = []
            for y in range(high):
                for x in range(wide): c = tex.average((x + 0.5) * du, (y + 0.5) * dv, du, dv); out.append((*(round(255 * v) for v in c[:3]), 255 if s.info["alpha_mode"] == "OPAQUE" or c[3] >= 0.5 else 0))
            return out
        for s in self.surfaces:
            if s.first: s.picture = lambda *a, s=s, **k: picture(s, *a, **k)

    def paint_eyes(self, face, layers, dark=None, skin=None):
        """The eyelids and eyes, which lie just in front of the face, onto its picture (see painted_face in hires.py)"""
        s = self.surfaces[face]; plain = lambda t: t.levels[0]; w, h = 128, 128; px = s.picture([1.0] * 3, w, h); over = {}
        for m in layers: o = self.surfaces[m]; q = o.picture([1.0] * 3, 64, 64); a = [o.maps[o.first[1]].average((x + 0.5) / 64, (y + 0.5) / 64, 1 / 64, 1 / 64)[3] for y in range(64) for x in range(64)]; over[m] = bytes(v for p, k in zip(q, a) for v in (*p[:3], 255 if k >= 0.5 else 0)), 64, 64
        class Flat: pos = self.pos; faces = [tuple((c[0], 5 if self.material[c[1]] == face else 100 + self.material[c[1]], self.uv(c)) for c in f) for f in self.faces if self.material[f[0][1]] == face or self.material[f[0][1]] in layers]
        out = H.painted_face(Flat, bytes(v for p in px for v in p), {100 + m: over[m] for m in layers}, w, h); done = [tuple(out[i:i + 4]) for i in range(0, len(out), 4)]
        s.full = lambda: ((w, h), (False, False)); s.picture = lambda paint, wide=w, high=h, half=None: [done[y * h // high * w + x * w // wide] for y in range(high) for x in range(wide)]
        self.faces = [f for f in self.faces if self.material[f[0][1]] not in layers]
        if dark:                                                  # the hollows behind the eyelids, all of one spot of the picture
            for y in range(int(dark[1] * h), int(dark[3] * h) + 1):
                for x in range(int(dark[0] * w), int(dark[2] * w) + 1): done[y * w + x] = done[int(skin[1] * h) * w + int(skin[0] * w)]
        moved = [a != b[:3] for a, b in zip((tuple(p[:3]) for p in done), px)]; near = {}                # where they are, the face keeps its points
        def eye(f):
            u = [self.uv(c) for c in f]; box = [(int(min(p[k] for p in u) * n), int(max(p[k] for p in u) * n)) for k, n in enumerate((w, h))]
            return any(moved[y % h * w + x % w] for y in range(box[1][0], box[1][1] + 1) for x in range(box[0][0], box[0][1] + 1))
        for i, f in enumerate(self.faces):
            k = f[0][1]
            if self.material[k] != face or not eye(f): continue
            if k not in near: near[k] = max(self.material) + 1; self.material[near[k]] = face; self.weight[near[k]] = 300 * self.weight[k]
            self.faces[i] = tuple((c[0], near[k], c[2]) for c in f)

    def uv(self, c): m = self.material[c[1]]; return tuple(x / self.long[m] for x in c[2])


def game_texture(rom, at, number):
    """Colour of the game's own picture of a figure, by its texture coordinates"""
    h = struct.unpack_from("<4H5I", rom, at); address = struct.unpack_from("<I", rom, at + h[8] + 8 * number)[0] - 0x8000000; colours = open(os.path.join(GBA, "build/constructed/assets/palette.rgba"), "rb").read()
    def colour(u, v): i = rom[address + (int(v) >> 4 & 31) * 32 + (int(u) >> 4 & 31)]; return None if i == 0 else colours[4 * i:4 * i + 3]
    return colour


class Unlike(Exception): pass


def original(cfg, version, doubts, less=1.0):
    """doubts: what speaks against using it, for the list to add to. Unlike: it cannot be made at all"""
    before = list(doubts)
    name = cfg["name"]; how = dict(dict(fine=FINE, least=FINE_LEAST, most=FINE_MOST, kilobytes=KILOBYTES)); how.update(DETAILED if version == "detailed" else {}); how.update(OTHERS.get((name, version), {}))
    if name in KEEP: doubts.append(KEEP[name])
    leave = how.get("leave", ())
    if len(cfg["src"]) > 1: doubts.append("made of several models, this is one of them")
    disc = cfg.get("disc"); rom = open(ROM, "rb").read(); symbol = {l.split()[2]: int(l.split()[0], 16) for l in open(SYMBOLS) if len(l.split()) == 3}
    pak = read_pak(os.path.join(GBA, "asset_construction/figures/figures.pak")); points, tris = [], []; pieces = cfg.get("pieces", [name])
    if disc: _, points, tris = added_points(name)
    for n in () if disc else pieces:                              # the whole of what the game has in pieces
        at = symbol["figure_" + n] - 0x8000000; p, t = figure(n, rom, at); tris += [([len(points) + i for i in x[0]], x[1], (at, x[2]), x[3]) for x in t]; points += p
    if len(pieces) > 1: how.update(most=min(max(how["most"], round(len(tris) * (1.3 if version == "detailed" else 1.0))), 900), kilobytes=(4, 8) if version == "detailed" else (2, 4, 8))
    if disc:                                                      # the figure is the model as it stands on the disc
        skin = None; mesh = Original(H.J.Model(H.dump.load("ObjectData/%s.arc:%s.bdl" % (disc["model"], disc["model"].lower())))); full = len(mesh.faces); size = max(max(p[k] for p in points) - min(p[k] for p in points) for k in range(3))
        if "joints" in disc: mesh.faces = [f for f in mesh.faces if max((w, j) for j, w in mesh.skin[f[0][0]].items())[1] in disc["joints"]]      # as pieces_with() in galaxy.py
        leave = disc.get("without", ())
        if disc.get("above"): mesh.from_above(disc["model"], leave, *disc["above"]); leave = (); how.update(fine=99, least=0, most=2 * len(mesh.faces), kilobytes=(2, 4, 8))
        leave = {mesh.order[k] for k in leave}                    # galaxies.json counts as galaxy.py does; only plates from above go by material
        if "between" in disc:                                      # as in galaxy.py
            low, high, zero, *reach = disc["between"]; tops = lambda f: [mesh.pos[c[0]][1] for c in f]; mesh.faces = [f for f in mesh.faces if low < min(tops(f)) and max(tops(f)) < high and not (reach and max(tops(f)) < reach[0])]; mesh.pos = [(p[0], p[1] - zero, p[2]) for p in mesh.pos]
        if "constant" in disc:
            for x in mesh.surfaces: x.consts[0] = [v / 255 for v in disc["constant"]]
    else:
        fig = F.Figure(H.dump, cfg, {k: pak.get(k + "/" + pieces[0], b"") for k in "mkuf"}); main = next(f for f in cfg["files"] if f["n"].endswith(".obj") and f["n"] != "lod.obj")
        for f in cfg["files"]: fig.build(f)
        first = next(op for op in main["prog"] if op[0] == "v"); mesh = Original(H.J.Model(H.dump.load(how["model"])) if "model" in how else fig.srcs[0].model); full = len(mesh.faces); size = max(max(p[k] for p in points) - min(p[k] for p in points) for k in range(3))
    mesh.faces = [f for f in mesh.faces if mesh.material[f[0][1]] not in leave]
    if "model" in how or "lit" in how: mesh.plain()
    if "solid" in how: mesh.both = [False] * len(mesh.both)       # drawn from both sides on the disc, but no inside of it can be seen
    if "eyes" in how: mesh.paint_eyes(*how["eyes"], *how.get("plain", ()))
    for k, m in mesh.material.items(): mesh.weight[k] *= how.get("dear", {}).get(m, 1)
    joint = cfg.get("joint")
    if joint is not None:
        mine = [f for f in mesh.faces if all(max((w, j) for j, w in mesh.skin[c[0]].items())[1] == joint for c in f if mesh.skin[c[0]])]
        if mine: mesh.faces = mine

    # where the original's points are in the game's figure as it stands
    place = lambda p: (-p[0] * 1000, p[2] * 1000, p[1] * 1000); profile = lambda s: tuple(s.items())
    if disc: scale = 0.004 * disc.get("scale", 1.0); base = [place([x * scale for x in p]) for p in mesh.pos]
    else:
        skin = fig.skin; how_put = first[2].get("c", ""); at_rest = mesh.pos
        if how_put.startswith("raw"): at_rest = mesh.raw
        elif how_put.startswith("pose"):                              # in another length
            m = fig.srcs[0].model; world = m.fit_world([(j.scale, j.rot, j.trans) for j in m.joints], tuple(tuple(o) for o in cfg["cpose"])); mats = [F.mat_mul(world[j], F.mat_inv(m.bind[j])) for j in range(len(world))]
            at_rest = [tuple(sum(w * F.mat_apply(mats[j], p)[k] for j, w in s.items()) for k in range(3)) if s else p for p, s in zip(mesh.pos, mesh.skin)]
        rest, base = list(mesh.pos), [place(fig.fwd(p)) for p in at_rest]
        if len(points) > 256 and skin and cfg.get("keys"): raise Unlike("too many points")
        if skin and skin["bkey"]:
            mats = fig.pose(skin["bkey"])
            if first[2].get("posed"): base = [place(fig.fwd(fig.skin_point(mats, profile(j), p))) for j, p in zip(mesh.skin, mesh.pos)]
            else:
                for i, j in enumerate(mesh.skin):
                    m = fig.blend(mats, profile(j))
                    if m and abs(F.det3(m)) > 1e-12: rest[i] = F.mat_apply(F.mat_inv(m), mesh.pos[i])
    low = Surface([[points[p] for p in t[0]] for t in tris]); middle = lambda f, b: tuple(sum(b[c[0]][k] for c in f) / 3 for k in range(3))
    if not skin and not disc:                                                  # often a little smaller than the original, or moved
        used = {c[0] for f in mesh.faces for c in f}; lo, hi = [[g(base[i][k] for i in used) for k in range(3)] for g in (min, max)]; to, up = [[g(p[k] for p in points) for k in range(3)] for g in (min, max)]
        k = [(up[a] - to[a]) / (hi[a] - lo[a]) if hi[a] - lo[a] > 0.05 * size else 1.0 for a in range(3)]
        if all(0.65 < x < 1.4 for x in k):
            other = [tuple(to[a] + (p[a] - lo[a]) * k[a] for a in range(3)) for p in base]; some = mesh.faces[::1 + len(mesh.faces) // 80]
            if sum(math.sqrt(low.near(middle(f, other))[0]) for f in some) < sum(math.sqrt(low.near(middle(f, base))[0]) for f in some): base = other
        off = max(b - a for a, b in zip(lo, hi)) / size
        if not 0.5 < off < 2: doubts.append("the original has another size"); base = [tuple((to[a] + up[a]) / 2 + (p[a] - (lo[a] + hi[a]) / 2) / off for a in range(3)) for p in base]
    # parts that the game leaves out or draws as a figure of its own, and glows that lie over the rest
    away = {}
    for f in mesh.faces[::1 + len(mesh.faces) // 1500]: away.setdefault(f[0][1], []).append(math.sqrt(low.near(middle(f, base))[0]) / size)
    glow = lambda m: mesh.info[m]["alpha_mode"] == "BLEND" and not mesh.both[m]
    every = all(glow(m) for m in mesh.material.values()); out = {k for k, a in away.items() if not disc and (sum(a) / len(a) > 0.09 or glow(mesh.material[k]) and not every)}
    there = [f for f in mesh.faces if f[0][1] not in out]
    if there: mesh.faces = there
    else: doubts.append("nothing of it is in the game's figure")
    real = Surface([[base[c[0]] for c in f] for f in mesh.faces]); off = sorted(math.sqrt(real.near(p)[0]) / size for p in low.mid)
    if off[int(len(off) * 0.9)] > 0.16: doubts.append("another shape (%.0f%% off)" % (100 * off[int(len(off) * 0.9)]))
    turned = sum(dot(real.n[real.near(m)[1]], n) for m, n in zip(low.mid, low.n)) >= 0
    normal = list(mesh.normal); levels, count = [], len(tris)
    for target in (min(max(round(count * how["fine"]), how["least"]), how["most"]) * less, how.get("middle") or max(round(0.4 * count) if "pieces" in cfg else count, MIDDLE_LEAST)):
        if levels and "far" in how: mesh.faces = [f for f in mesh.faces if mesh.material[f[0][1]] in how["far"]]         # only these materials from further away
        double = sum(mesh.both[mesh.material[f[0][1]]] for f in mesh.faces) / len(mesh.faces); mesh.simplify(round(target / (1 + double)), 1.0, mesh.weight); levels.append(list(mesh.faces))
        if len(levels) == 1 and len(levels[0]) * (1 + double) > 1.4 * how["most"]:
            doubts.append("cannot be simplified enough"); mesh.faces = without_smallest(mesh, base, how["most"] / (1 + double)); levels = [list(mesh.faces)]
    if len(levels) == 1 or disc and disc.get("above") or len(levels[1]) > 0.75 * len(levels[0]):      # the same one far away, then. A very large one without its smallest parts
        levels = levels[:1]
        if len(levels[0]) * (1 + double) > 500 and not (skin and cfg.get("keys")): mesh.faces = list(levels[0]); levels.append(list(without_smallest(mesh, base, 0.45 * len(levels[0]))))
    used = sorted({c[0] for f in levels[0] for c in f} | {c[0] for l in levels for f in l for c in f}); number = {p: i for i, p in enumerate(used)}
    if len(used) > how.get("points", 480):
        if less < 0.4: raise Unlike("too many points")
        doubts[:] = before; return original(cfg, version, doubts, less * 0.8)

    # how they follow the animations
    links, keys, sources, note = None, cfg.get("keys") or [], 0, ""
    if disc and keys:
        sources, wanted, frames = len(points), [], []; skeleton = H.B.Skeleton(H.dump, disc["model"])
        for clip, source, times, _, _ in H.B.keys(skeleton, disc):
            for i, frame in enumerate(times):
                pose = skeleton.pose(source, frame); frames.append([place(tuple(map(float, l.split()[1:4]))) for l in open(os.path.join(ADDED, "assets", "figures", name, "k_%s_%02d.obj" % (clip, i))) if l.startswith("v ")])
                wanted.append([place([x * scale for x in H.B.placed(pose, mesh.skin[p], mesh.pos[p])]) for p in used])
        keep = max(1, len(frames) // 40); frames, wanted = frames[::keep], wanted[::keep]; bone = lambda s: max((w, j) for j, w in s)[1] if s else -1
        bones = [bone(profile(mesh.skin[min(range(len(base)), key=lambda p: math.dist(base[p], q))])) for q in points]
    elif skin and keys:
        sources, folder, frames, wanted = len(points), os.path.join(GBA, "build/constructed/assets/figures", name), [], []
        for k in keys[::max(1, len(keys) // 60)]:
            mats = fig.pose(tuple(k[1:4]) + ((tuple(tuple(o) for o in k[4]),) if len(k) > 4 else ())); frames.append([place(tuple(map(float, l.split()[1:4]))) for l in open(os.path.join(folder, k[0])) if l.startswith("v ")])
            wanted.append([place(fig.fwd(fig.skin_point(mats, profile(mesh.skin[p]), rest[p]))) for p in used])
        bone = lambda s: max((w, j) for j, w in s)[1] if s else -1; bones = [bone(s) for s in skin["weights"]]
    if sources:
        frames.append(list(points)); wanted.append([base[p] for p in used]); metre = lambda l: [[tuple(x / 1000 for x in p) for p in f] for f in l]
        found = H.fit_some((metre(wanted), metre(frames), points, [base[p] for p in used], bones, [bone(profile(mesh.skin[p])) for p in used], range(len(used))), 0.004 * size / 1000)
        links, strays, loose, wrong = [], 0, 0, []
        for i, (l, e) in enumerate(found):
            off = sorted(math.sqrt(x) * 1000 / size for x in e)[int(len(e) * .97)]
            if off > 0.12 or any(abs(w) > 30000 for _, w in l):   # with the nearest triangle of the game's figure instead
                strays += 1; _, t, w = low.near(base[used[i]]); q = [round(4096 * x) for x in w]; q[0] = 4096 - q[1] - q[2]; l = list(zip(tris[t][0], q))
            else: wrong.append(off); loose += off > 0.05
            links.append(l)
        if strays > 0.12 * len(used) or strays + loose > 0.4 * len(used): doubts.append("does not follow the animation (%d of %d points)" % (strays + loose, len(used)))
        note = ", follows within %.1f%%, %d points only roughly" % (100 * sum(wrong) / max(len(wrong), 1), strays + loose)

    # pictures: the original's, as bright and of the same tint as the game has the figure
    materials = sorted({mesh.material[f[0][1]] for f in levels[0]}); mean, raw, top = {}, {}, {}
    for m in materials:
        seen = [p for (_, k), v in mesh.paint.items() if k == m for p in v]; mean[m] = [sum(p[k] for p in seen) / len(seen) / 255 for k in range(3)] if seen else [1.0] * 3
        dims, half = mesh.surfaces[m].full(); raw[m] = (*dims, half, mesh.surfaces[m].picture(mean[m], *dims, half))
    clear = {m for m in materials if name == BUBBLE or mesh.info[m]["uv_src"] == -1 or not mesh.surfaces[m].first and mesh.info[m]["alpha_mode"] == "BLEND"} if name in CLEAR else set()
    for m in clear: raw[m] = (*raw[m][:3], [(*(round(110 + v * 145 / 255) for v in p[:3]), p[3]) for p in raw[m][3]])      # a gleam over what lies behind
    def light(c):
        m, p = mesh.material[c[1]], c[0]; n = normal[p]; l = 0.80 + 0.17 * n[1] + 0.09 * n[2]; paint = mesh.paint.get((p, m)); s = mesh.surfaces[m]
        if not paint or not s.painted: return [l] * 3
        a, b = s.light(tuple(round(sum(x[k] for x in paint) / len(paint)) for k in range(3))), s.light(tuple(round(255 * v) for v in mean[m])); return [l * min((x + 0.04) / (y + 0.04), 2.0) for x, y in zip(a, b)]
    lights = {c: light(c) for l in levels for f in l for c in f}
    def lay(c):                                                   # texels / size of the stored picture
        m = mesh.material[c[1]]; s = mesh.surfaces[m]; tex = s.maps[s.first[1]] if s.first else None
        return tuple(x / (2 if tex and tex.wrap[k] == 2 and not raw[m][2][k] else 1) for k, x in enumerate(mesh.uv(c)))
    def texel(m, u, v):
        w, h, half, px = raw[m]; q = []
        for x, n, mirrored in ((u, w, half[0]), (v, h, half[1])): x = x % (2 if mirrored else 1); q.append(min(int((2 - x if x > 1 else x) * n), n - 1))
        return px[q[1] * w + q[0]]
    ours, theirs = {m: [0.0] * 4 for m in materials}, {m: [0.0] * 4 for m in materials}; textures = {}
    for f in levels[0]:
        m = mesh.material[f[0][1]]; p = [base[c[0]] for c in f]; a = G.size(cross(sub(p[1], p[0]), sub(p[2], p[0]))); uv = [lay(c) for c in f]
        for w in ((1 / 3, 1 / 3, 1 / 3), (0.7, 0.15, 0.15), (0.15, 0.7, 0.15), (0.15, 0.15, 0.7)):
            x = texel(m, *(sum(i * q[k] for i, q in zip(w, uv)) for k in (0, 1)))
            if disc or x[3] < 128: continue
            spot = tuple(sum(i * q[k] for i, q in zip(w, p)) for k in range(3)); _, t, g = low.near(spot, tuple(v if turned else -v for v in unit(cross(sub(p[1], p[0]), sub(p[2], p[0])))), 0.1 * size)
            _, there, tex, _ = tris[t]; textures.setdefault(tex, game_texture(rom, *tex)); y = textures[tex](*(sum(i * q[k] for i, q in zip(g, there)) for k in (0, 1)))
            if not y: continue
            l = [sum(i * lights[c][k] for i, c in zip(w, f)) for k in range(3)]
            for k in range(3): ours[m][k] += a * x[k] * l[k]; theirs[m][k] += a * y[k]
            ours[m][3] += a; theirs[m][3] += a
    blob, order = b"", []
    for m in materials:
        w, h, half, px = raw[m]; many = ours[m][3] or 1; gain = [min(max((b + 2 * many) / (a + 2 * many), 0.02), 3.0) for a, b in zip(ours[m][:3], theirs[m][:3])] if ours[m][3] else [1.0] * 3
        if disc or "model" in how or m in clear: gain = [1.0] * 3
        elif name in OWN_TINT or len(pieces) > 1: gain = [min(max(sum(theirs[m][:3]) / max(sum(ours[m][:3]), 1), 0.5), 2.0)] * 3
        high = sorted(max(lights[c]) for c in lights if mesh.material[c[1]] == m); top[m] = min(max(high[len(high) * 9 // 10], 0.5), 1.6)
        area = sum(G.size(cross(*(sub(base[f[k][0]], base[f[0][0]]) for k in (1, 2)))) for f in levels[0] if mesh.material[f[0][1]] == m) or 1.0
        blob += struct.pack("<6if", w, h, w, h, 64, 2, area ** 0.6) + bytes(v for p in px for v in (*(min(255, round(c * g * top[m])) for c, g in zip(p[:3], gain)), p[3])); order.append(m)
    scratch = os.path.join(MADE, name + "_" + version); best = None
    for kb in how["kilobytes"]:                                          # as much as makes a difference
        with open(scratch + ".in", "wb") as f: f.write(struct.pack("<2i", len(order), kb * 1024) + blob)
        subprocess.check_call([TOOL, scratch + ".in", scratch + ".out"]); b, q, got, wrong = open(scratch + ".out", "rb").read(), 0, [], 0.0
        for m in order: w, h, bits, many, e = struct.unpack_from("<4if", b, q); got.append((m, w, h, bits, struct.unpack_from("<16H", b, q + 20), b[q + 52:q + 52 + many])); q += 52 + many; wrong = max(wrong, e)
        if best is None or wrong < 0.8 * best[0] and best[0] > 0.6: best = wrong, kb, got
    os.remove(scratch + ".in"); os.remove(scratch + ".out"); _, kb, got = best; texels, formats, palettes = b"", {}, []
    for m, w, h, bits, colours, data in sorted(got, key=lambda x: -len(x[5])):
        s = mesh.surfaces[m]; tex, half = s.maps[s.first[1]] if s.first else None, raw[m][2]; formats[m] = len(texels) >> 3 | (w.bit_length() - 4) << 20 | (h.bit_length() - 4) << 23 | (2 if bits == 2 else 3) << 26 | any(p[3] < 128 for p in raw[m][3]) << 29 | (m in clear) << 30, len(palettes), w, h
        if tex: formats[m] = (formats[m][0] | sum(((tex.wrap[k] != 0) << 16 | half[k] << 18) << k for k in (0, 1)), *formats[m][1:])
        palettes.append((colours, bits)); texels += data
    made = []
    for l in levels:
        groups, local = {}, sorted({c[0] for f in l for c in f}); mine = {p: i for i, p in enumerate(local)}; low_uv = {}
        for f in l:
            for c in f:
                for k, x in enumerate(lay(c)): low_uv[f[0][1], k] = min(low_uv.get((f[0][1], k), 1e9), x)
        for f in l:
            m = mesh.material[f[0][1]]; _, _, w, h = formats[m]; t = []
            for c in f:
                u, v = (x - 2 * math.floor(low_uv[f[0][1], k] / 2) if formats[m][0] >> 16 + k & 1 else x for k, x in enumerate(lay(c)))
                if max(abs(u * w), abs(v * h)) > 2040: raise Unlike("its picture repeats too often")
                t.append((mine[c[0]], H.rgb15([min(1.0, x / top[m]) for x in lights[c]]), (round(u * w * 16) & 0xFFFF) | (round(v * h * 16) & 0xFFFF) << 16))
            if not turned and name not in UPSIDE_DOWN: t = t[::-1]
            groups.setdefault(m, []).append(tuple(t))
            if mesh.both[m]: groups[m].append(tuple(t[::-1]))
        if sources: body = b"".join(struct.pack("<%dI" % H.LINKS, *((w & 0xFFFF) << 16 | i * 8 for i, w in links[number[p]] + [(0, 0)] * (H.LINKS - len(links[number[p]])))) for p in local)
        else: body = b"".join(struct.pack("<4h", *(max(-32768, min(32767, round(x))) for x in base[p]), 0) for p in local)
        table = []
        for m, t in sorted(groups.items()):
            runs = H.strips(t); table.append((formats[m][0], len(runs), formats[m][1], b"".join(struct.pack("<I", len(s)) + b"".join(struct.pack("<HHI", p * 8, colour, uv) for p, colour, uv in s) for s in runs)))
        made.append((len(local), sources, sum(map(len, groups.values())), body, table))
    return "%s: %s triangles for %d (original %d), %d points, %d KB: %s%s" % (version, " and ".join(str(l[2]) for l in made), count, full, len(used), kb, " ".join("%dx%dx%d" % (w, h, 1 << b) for _, w, h, b, _, _ in got), note), \
        (made, texels.ljust(kb * 1024, b"\0"), palettes, kb)


def without_smallest(mesh, base, most):
    """leaves out the smallest separate parts until that many triangles are left"""
    pieces = {}
    for f in mesh.faces: pieces.setdefault(f[0][1], []).append(f)
    area = lambda piece: sum(G.size(cross(*(sub(base[f[k][0]], base[f[0][0]]) for k in (1, 2)))) for f in piece); order = sorted(pieces.values(), key=lambda p: -area(p)); out = []
    for p in order:
        if not out or len(out) + len(p) <= most: out += p
    return out


def rounded(cfg):
    name = cfg["name"]
    if len(cfg.get("pieces", ())) > 1: raise Unlike("the game has it in pieces, which stay as they are")
    name = cfg.get("pieces", [name])[0]
    rom = open(ROM, "rb").read(); symbol = {l.split()[2]: int(l.split()[0], 16) for l in open(SYMBOLS) if len(l.split()) == 3}
    pak = read_pak(os.path.join(GBA, "asset_construction/figures/figures.pak"))
    points, tris = figure(name, rom, symbol["figure_" + name] - 0x8000000)
    fig = F.Figure(H.dump, cfg, {k: pak.get(k + "/" + name, b"") for k in "mkuf"})
    main = next(f for f in cfg["files"] if f["n"].endswith(".obj") and f["n"] != "lod.obj")
    for f in cfg["files"]: fig.build(f)
    first = next(op for op in main["prog"] if op[0] == "v")
    mesh = H.Mesh(fig.srcs[0].model); original = len(mesh.faces)
    size = max(max(p[k] for p in points) - min(p[k] for p in points) for k in range(3))

    # the original as it stands in the game's figure
    place = lambda p: (-p[0] * 1000, p[2] * 1000, p[1] * 1000)
    skin = fig.skin; profile = lambda s: tuple(s.items())
    rest = list(mesh.pos)
    base = [place(fig.fwd(p)) for p in mesh.pos]
    if skin and skin["bkey"]:
        mats = fig.pose(skin["bkey"])
        if first[2].get("posed"): base = [place(fig.fwd(fig.skin_point(mats, profile(j), p))) for j, p in zip(mesh.skin, mesh.pos)]
        else:
            for i, j in enumerate(mesh.skin):
                m = fig.blend(mats, profile(j))
                if m and abs(F.det3(m)) > 1e-12: rest[i] = F.mat_apply(F.mat_inv(m), mesh.pos[i])
    corners = [[c[0] for c in f] for f in mesh.faces]
    surface = lambda b: Surface([[b[i] for i in c] for c in corners])
    if skin: real = surface(base)
    else:                     # figures without a skeleton are often a little smaller than the original, or were moved
        used = {i for c in corners for i in c}
        lo, hi = [[g(base[i][k] for i in used) for k in range(3)] for g in (min, max)]
        to, up = [[g(p[k] for p in points) for k in range(3)] for g in (min, max)]
        k = [(up[a] - to[a]) / (hi[a] - lo[a]) if hi[a] - lo[a] > 0.05 * size else 1.0 for a in range(3)]
        tries = [surface(base)]
        if all(0.65 < x < 1.4 for x in k): tries.append(surface([tuple(to[a] + (p[a] - lo[a]) * k[a] for a in range(3)) for p in base]))
        real = min(tries, key=lambda s: sum(math.sqrt(s.near(p)[0]) for p in points[::1 + len(points) // 60]))
    low = Surface([[points[p] for p in t[0]] for t in tris])
    turned = 1 if sum(dot(real.n[real.near(m)[1]], n) for m, n in zip(low.mid, low.n)) >= 0 else -1

    # split edges, those with the largest bulge first
    pos, parents, onto = [tuple(map(float, p)) for p in points], [None] * len(points), {}
    mesh_now = {i: t for i, t in enumerate(tris)}
    count = len(tris); target = min(MOST, max(count, round(count * MORE) + 6))
    edges, best = {}, {}
    def edge_key(a, b): return (min(pos[a], pos[b]), max(pos[a], pos[b]))
    def enter(i):
        p = mesh_now[i][0]
        for k in range(3): edges.setdefault(edge_key(p[k], p[k - 1]), set()).add(i)
    def leave(i):
        p = mesh_now[i][0]
        for k in range(3): edges[edge_key(p[k], p[k - 1])].discard(i)
    def normal_of(i):
        p = [pos[x] for x in mesh_now[i][0]]; return unit(cross(sub(p[1], p[0]), sub(p[2], p[0])))
    def bulge(key):
        """(how much splitting this edge gains, the new point, the original's triangle and weights there)"""
        a, b = key; long = math.dist(a, b); mid = tuple((x + y) / 2 for x, y in zip(a, b))
        around = [normal_of(i) for i in edges[key]]
        n = unit(tuple(sum(m[k] for m in around) for k in range(3)))
        if long < 0.03 * size or dot(n, n) < 0.5 or any(dot(n, m) < 0.25 for m in around): return 0, None, None   # a sharp rim, or both sides of a sheet
        reach = 0.3 * long; found = None
        for i, m in enumerate(real.mid):
            if math.dist(m, mid) > real.r[i] + reach or dot(real.n[i], n) * turned < 0.3: continue
            t = real.t[i]; down = dot(real.n[i], n); h = dot(real.n[i], sub(t[0], mid)) / down
            if abs(h) > reach or found and abs(h) >= abs(found[0]): continue
            hit = tuple(mid[k] + h * n[k] for k in range(3)); w = closest(hit, *t)
            if math.dist(hit, tuple(sum(w[c] * t[c][k] for c in range(3)) for k in range(3))) < 0.002 * size: found = (h, hit, (i, w))
        if not found or abs(found[0]) < LEAST * size: return 0, None, None
        return abs(found[0]) * long, found[1], found[2]
    for i in mesh_now: enter(i)
    dirty = set(edges); number = len(tris)
    while len(mesh_now) < target:
        for key in dirty:
            if edges.get(key): best[key] = bulge(key)
            else: best.pop(key, None)
        dirty = set()
        key = max(best, key=lambda k: best[k][0], default=None)
        if key is None or best[key][0] <= 0: break
        _, at, where = best.pop(key); made = {}
        for i in list(edges[key]):
            p, uv, tex, alpha = mesh_now[i]
            k = next(k for k in range(3) if edge_key(p[k], p[(k + 1) % 3]) == key)
            a, b, c = p[k], p[(k + 1) % 3], p[(k + 2) % 3]; ua, ub, uc = uv[k], uv[(k + 1) % 3], uv[(k + 2) % 3]
            pair = (min(a, b), max(a, b))
            if pair not in made: made[pair] = len(pos); pos.append(at); parents.append(pair); onto[made[pair]] = where
            m, um = made[pair], ((ua[0] + ub[0]) / 2, (ua[1] + ub[1]) / 2)
            leave(i); del mesh_now[i]
            for t in (([a, m, c], [ua, um, uc], tex, alpha), ([m, b, c], [um, ub, uc], tex, alpha)):
                mesh_now[number] = t; enter(number)
                for x in range(3): dirty.add(edge_key(t[0][x], t[0][x - 1]))
                number += 1
    if len(mesh_now) < 1.12 * count: raise Unlike("already as round as the original (%d for %d, original %d)" % (len(mesh_now), count, original))

    error = ""
    keys = cfg.get("keys") or []
    links = {i: [(i, 4096)] for i in range(len(points))}
    extra = range(len(points), len(pos)); sources = 0
    if skin and keys:
        sources = len(points)
        folder = os.path.join(GBA, "build/constructed/assets/figures", name)
        frames, wanted = [], []
        need = sorted({c for i in extra for c in corners[onto[i][0]]})
        for k in keys[::max(1, len(keys) // 80)]:
            mats = fig.pose(tuple(k[1:4]) + ((tuple(tuple(o) for o in k[4]),) if len(k) > 4 else ()))
            frames.append([place(tuple(map(float, l.split()[1:4]))) for l in open(os.path.join(folder, k[0])) if l.startswith("v ")])
            there = {c: place(fig.fwd(fig.skin_point(mats, profile(mesh.skin[c]), rest[c]))) for c in need}
            wanted.append(there)
        frames.append(list(points)); wanted.append(None)             # and the standing figure
        bones = [max((w, j) for j, w in s)[1] if s else -1 for s in skin["weights"]]
        value = lambda l, f: tuple(sum(w * f[i][k] for i, w in l) / 4096 for k in range(3))
        flat = 0; errors = []
        for i in extra:                                              # parents come first
            a, b = parents[i]; tri, w = onto[i]; c = corners[tri]
            bone = max(((x * y, j) for x, q in zip(w, c) for j, y in mesh.skin[q].items()))[1]
            halfway = [tuple((x + y) / 2 for x, y in zip(value(links[a], f), value(links[b], f))) for f in frames]
            goal = [tuple(sum(x * there[q][k] for x, q in zip(w, c)) for k in range(3)) if there else pos[i] for there in wanted]
            # where the original parts from the figure altogether, the middle of the edge will do
            goal = [g if math.dist(g, h) < 0.4 * size else h for g, h in zip(goal, halfway)]
            both = {}
            for q in (a, b):
                for j, w in links[q]: both[j] = both.get(j, 0) + w
            both = sorted(((j, w >> 1) for j, w in both.items() if w >> 1), key=lambda x: -abs(x[1]))[:H.LINKS]
            both[0] = (both[0][0], both[0][1] + 4096 - sum(w for _, w in both))
            for t in (goal, halfway, None):
                if t is None:
                    l = both; off = sorted(math.dist(value(l, f), h) / size for f, h in zip(frames, halfway))[int(len(frames) * .97)]
                    if off < 0.03: break
                    continue
                (l, e), = H.fit_some(([[tuple(x / 1000 for x in p)] for p in t], [[tuple(x / 1000 for x in p) for p in f] for f in frames], points, [pos[i]], bones, [bone], [0]),
                                     0.004 * size / 1000)
                off = sorted(math.sqrt(x) * 1000 / size for x in e)[int(len(e) * .97)]
                if off < 0.03 and all(abs(x) < 30000 for _, x in l): break
                flat += t is goal
            else: raise Unlike("does not follow the animation (%.1f%%)" % (100 * off))
            links[i] = l; errors.append(off)
        errors.sort(); error = ", follows within %.1f%%, worst %.1f%%, %d only halfway" % (100 * errors[len(errors) // 2], 100 * errors[-1], flat)
    groups = {}
    for p, uv, tex, alpha in mesh_now.values():
        groups.setdefault((tex, alpha), []).append(tuple((x, 0x7FFF, (round(u[0]) & 0xFFFF) | (round(u[1]) & 0xFFFF) << 16) for x, u in zip(p, uv)))
    if len(pos) > 480 or len(points) > 256 and sources: raise Unlike("too many points")
    if sources: body = b"".join(struct.pack("<%dI" % H.LINKS, *((w & 0xFFFF) << 16 | i * 8 for i, w in links[p] + [(0, 0)] * (H.LINKS - len(links[p])))) for p in range(len(pos)))
    else: body = b"".join(struct.pack("<4h", *(round(x) for x in p), 0) for p in pos)
    table, data = b"", b""
    for (tex, alpha), t in sorted(groups.items()):
        runs = H.strips(t); table += struct.pack("<4H", tex, alpha, len(runs), 0)
        for s in runs:
            data += struct.pack("<I", len(s)) + b"".join(struct.pack("<HHI", p * 8, colour, uv) for p, colour, uv in s)
    return "%d triangles for %d (original %d), %d points%s" % (len(mesh_now), count, original, len(pos), error), \
        struct.pack("<I4H", 12 + len(body) + len(table) + len(data), len(pos), sources, len(groups), len(mesh_now)) + body + table + data


def convert(job):
    """one version of one figure: what it is like, the model or None, what speaks against it, how long it took"""
    cfg, version = job; t, doubts, blob = time.time(), [], None
    try:
        if "disc" in cfg and version == "rounded": raise Unlike("is made from the disc already")
        what, blob = rounded(cfg) if version == "rounded" else original(cfg, version, doubts)
    except Unlike as e: what = str(e); doubts.append(what)
    except Exception as e:
        last = e.__traceback__
        while last.tb_next: last = last.tb_next
        what = "failed: %s %s line %d" % (type(e).__name__, e, last.tb_lineno); doubts.append("could not be converted")
    out = what, blob, doubts, time.time() - t; path = os.path.join(MADE, "%s.%s" % (cfg["name"], version))
    with open(path + ".new", "wb") as f: pickle.dump(out, f)
    os.replace(path + ".new", path); return (cfg["name"], version), out


def convert_all(jobs, wanted):
    """{(figure, version): ...}, from what was converted before where the tools have not changed since"""
    tools = [os.path.join(HERE, n) for n in ("objects.py", "hires.py", "galaxy.py")] + [TOOL, os.path.join(GBA, "build", "constructed", ".done")]
    since = max(os.path.getmtime(t) for t in tools); done, left = {}, []
    for c in jobs:
        for v in wanted(c["name"]):
            path = os.path.join(MADE, "%s.%s" % (c["name"], v))
            if os.path.exists(path) and os.path.getmtime(path) >= since:
                with open(path, "rb") as f: done[c["name"], v] = pickle.load(f)
            else: left.append((c, v))
    left.sort(key=lambda j: -len(j[0].get("keys") or []) * (j[1] != "rounded"))
    if left:
        with multiprocessing.Pool(max(1, min(8, (os.cpu_count() or 2) - 2))) as pool: done.update(pool.imap_unordered(convert, left))
    return done


def palette_word(at, bits): return at >> (3 if bits == 2 else 4)      # PLTT_BASE counts in eight bytes for four colours, else in sixteen


class Shelf:
    """The file of models and the file of pictures"""
    def __init__(self, name): self.name, self.models, self.pictures, self.known = name, bytearray(), bytearray(), {}

    def put(self, blob, palette):
        """palette(number, colours, bits): its PLTT_BASE. Returns the words of ObjectEntry behind the figure"""
        at = lambda n: "%s + %d" % (self.name, n)
        if isinstance(blob, bytes): self.models += blob; return at(len(self.models) - len(blob)), "0", "0"
        levels, texels, colours, kb = blob; key = hashlib.sha1(texels).digest(); places = []; numbers = [palette(i, *c) for i, c in enumerate(colours)]
        if key not in self.known: self.known[key] = len(self.pictures); self.pictures += texels
        for points, sources, many, body, table in levels:
            places.append(len(self.models)); self.models += struct.pack("<I4H", 12 + len(body) + 8 * len(table) + sum(len(t[3]) for t in table), points, sources, len(table), many) + body
            self.models += b"".join(struct.pack("<I2H", form, strips, numbers[p]) for form, strips, p, _ in table) + b"".join(t[3] for t in table)
        return at(places[0]), at(places[1]) if len(places) > 1 else "0", "%s_pictures + %d" % (self.name, self.known[key] + kb)

    def write(self):
        for end, data in ((".bin", self.models), ("_pictures.bin", self.pictures)):
            with open(os.path.join(OUT, self.name + end), "wb") as f: f.write(data)


SECTION = '    .section .rodata.assets.%s, "a"\n    .balign 4\n%s:\n    .incbin "%s.bin"\n    .balign 16\n%s_pictures:\n    .incbin "%s_pictures.bin"\n'
COMPARE_PALETTES_AT, COMPARE_PALETTES = 0xE000, 32      # as in render.c; so many of 16 colours for each of the two versions that have their own


def objects(jobs, done, chosen):
    names = [c["name"] for c in jobs if chosen[c["name"]] != "gba"]; shelf, palettes, known = Shelf("objects"), bytearray(), {}
    def palette(_, colours, bits):
        n = 4 if bits == 2 else 16; key = colours[:n]
        if key not in known: known[key] = len(palettes); palettes.extend(struct.pack("<%dH" % max(n, 8), *key, *(0,) * (8 - n)))
        return palette_word(room.OBJECT_PALETTES_AT + known[key], bits)
    def row(n):
        fine, simple, pictures = shelf.put(done[n, chosen[n]][1], palette)
        if chosen[n] in ("original", "detailed"):
            if simple == "0": simple = fine                       # never another look far away
            if whole[n]: simple += " + 1"                         # takes less than the pieces, even when it is crowded
        return "    .word figure_%s, %s, %s, %s\n" % (n, fine, simple, pictures)
    rows, pieces, whole = [], {c["name"]: c.get("pieces", [c["name"]]) for c in jobs}, {c["name"]: "pieces" in c for c in jobs}
    for n in names:                                               # every piece stands for the whole: gx_object draws that once
        r = row(n); rows += [r.replace("figure_%s," % n, "figure_%s," % p) for p in pieces[n]]
    shelf.write()
    with open(os.path.join(OUT, "objects_palettes.bin"), "wb") as f: f.write(palettes.ljust(len(palettes) + 2047 & ~2047, b"\0"))
    if room.OBJECT_PALETTES_AT + len(palettes) > COMPARE_PALETTES_AT: sys.exit("too many palettes of objects: %d bytes" % len(palettes))
    with open(os.path.join(OUT, "objects.s"), "w") as f:
        f.write(SECTION % (("objects",) * 5) + '    .balign 4\n    .global object_palettes\nobject_palettes:\n    .incbin "objects_palettes.bin"\n'
                '    .section .rodata.object_table, "a"\n    .balign 4\n    .global object_table, object_table_n, object_palettes_size\nobject_table_n: .word %d\nobject_palettes_size: .word %d\nobject_table:\n' % (len(rows), len(palettes)) + "".join(rows))
    print("%d of %d figures, %s, %d KB, pictures %d KB, palettes %d KB" % (len(names), len(jobs), ", ".join("%d %s" % (sum(chosen[n] == v for n in chosen), v) for v in VERSIONS), len(shelf.models) >> 10, len(shelf.pictures) >> 10, len(palettes) >> 10))


def compare(jobs, done, chosen, rom, symbol):
    """compare.s: CompareFigure[] of source/game/ui/figure_page.c"""
    shelf, colours, rows, texts, more = Shelf("compare"), bytearray(), [], [], []
    def text(t): texts.append(t); return "compare_text_%d" % (len(texts) - 1)
    jobs = [c for c in jobs if "like" not in c and c["name"] not in (*H.CHARACTERS, *H.FITTED, *H.B.BOSSES)]      # those have a better model of their own
    with open(os.path.join(HERE, "..", "figures.json")) as f: decided = json.load(f)
    jobs = sorted((c for c in jobs if any(done[c["name"], v][1] for v in VERSIONS[1:])), key=lambda c: c["name"] in decided)      # what still waits for a choice first
    for i, c in enumerate(jobs):
        name = c["name"]; pieces = c.get("pieces", [name]); lead = pieces[0]; h = [sum(x) for x in zip(*(added_points(n)[0] if "disc" in c else struct.unpack_from("<4H", rom, symbol["figure_" + n] - 0x8000000) for n in pieces))]; mine = bytearray(2 * COMPARE_PALETTES * 32); parts, many, sizes, why = [], [h[1]], [h[2]], []
        for v in VERSIONS[1:]:
            what, blob, doubts, _ = done[name, v]; first = COMPARE_PALETTES * (v == "detailed")
            def palette(k, own, bits):
                if k >= COMPARE_PALETTES: raise Unlike("too many pictures")
                n = 4 if bits == 2 else 16; struct.pack_into("<%dH" % n, mine, (first + k) * 32, *own[:n]); return palette_word(COMPARE_PALETTES_AT + (first + k) * 32, bits)
            try: words = shelf.put(blob, palette) if blob else ("0",) * 3
            except Unlike as e: words, blob, doubts = ("0",) * 3, None, doubts + [str(e)]
            parts.append("figure_%s, %s, %s, %s" % (lead, *words)); why.append(text(doubts[0]) if doubts else "0")
            many.append((struct.unpack_from("<H", blob, 10)[0] if isinstance(blob, bytes) else blob[0][0][2]) if blob else 0); sizes.append((h[2] if isinstance(blob, bytes) else blob[3]) if blob else 0)
        rows.append("    .word figure_%s, %s, %s, compare_colours + %d, %s, %s\n    .hword %s\n    .byte %s\n" % (
            lead, text(name), ", ".join(parts), len(colours), ", ".join(why), "compare_pieces_%d" % i if len(pieces) > 1 else "0", ", ".join(map(str, many)), ", ".join(map(str, sizes + [VERSIONS.index(chosen[name]), len(pieces) - 1, 0, 0])))); colours += mine
        if len(pieces) > 1: more.append("compare_pieces_%d: .word %s\n" % (i, ", ".join("figure_" + n for n in pieces[1:])))
    shelf.write()
    with open(os.path.join(OUT, "compare_colours.bin"), "wb") as f: f.write(colours)
    with open(os.path.join(OUT, "compare.s"), "w") as f:
        f.write(SECTION % (("compare",) * 5) + '    .balign 4\ncompare_colours:\n    .incbin "compare_colours.bin"\n    .global compare_figures, compare_figure_n\ncompare_figure_n: .word %d\ncompare_figures:\n' % len(rows) + "".join(rows) + "".join(more) +
                "".join('compare_text_%d: .asciz "%s"\n' % (i, t.replace('"', "'")) for i, t in enumerate(texts)))
    print("compare: %d figures, %d KB" % (len(rows), len(shelf.models) + len(shelf.pictures) + len(colours) >> 10))


def wholes(index):
    """The figures of the game, with those put together that it has in pieces"""
    out, whole = [], {}
    for c in index:
        n = c["name"]
        if n in SKIP or n in H.CHARACTERS or n in H.FITTED or n in H.B.BOSSES: out.append(c); continue
        for pattern, name in WHOLES:
            m = re.match(pattern, n)
            if not m: continue
            name = m.expand(name)
            if name not in whole:
                joint = [re.search(r"joint_(\d+)", s) for s in c["strings"]] + [re.search(r"j(\d)p\d$", n)]; joint = next((int(j.group(1)) for j in joint if j), None)
                whole[name] = dict(c, name=name, pieces=[], joint=joint); out.append(whole[name])
            whole[name]["pieces"].append(n); break
        else:
            m = next((re.match(p, n) for p, _ in VARIANTS if re.match(p, n)), None); out.append(dict(c, like=m.group(1)) if m else c)
    return out


def added():
    """The figures of galaxies.json that are made of one model of the disc"""
    return [dict(name=n, src=[0], disc=what, keys=["there are some"] if "clips" in what else []) for n, what in G.settings()["figures"].items() if "model" in what and "flame" not in what]


def added_points(name):
    """Header, points and triangles of such a figure as the engine has them"""
    with open(os.path.join(ADDED, "bin", "figure_%s.bin" % name), "rb") as f: b = f.read()
    return (struct.unpack_from("<4H", b, 0), *figure(name, b, 0))


def main():
    os.makedirs(MADE, exist_ok=True); index = json.loads(read_pak(os.path.join(GBA, "asset_construction/figures/figures.pak"))["index.json"])
    index = wholes(index) + added(); jobs = sorted((c for c in index if (c["name"] in ONLY if ONLY else c["name"] not in SKIP)), key=lambda c: c["name"])
    with open(os.path.join(HERE, "..", "figures.json")) as f: wish = json.load(f)
    for n, v in wish.items():
        if v not in VERSIONS or not ONLY and n not in [c["name"] for c in jobs]: sys.exit("figures.json: %s: %s" % (n, v))
    for c in jobs:
        if c.get("like") in wish: wish[c["name"]] = wish[c["like"]]
    every = VERSIONS[1:]; done = convert_all(jobs, lambda n: every if COMPARE else [wish[n]] if n in wish and wish[n] != "gba" else [] if n in wish else ["detailed" if n in CLOSE else "original"]); disc = {c["name"] for c in jobs if "disc" in c}; usual = lambda n: n in disc or done[n, "original"][1] and not done[n, "original"][2]
    done.update(convert_all(jobs, lambda n: ["rounded"] if (n, "rounded") not in done and (n in wish and wish[n] != "gba" and not done[n, wish[n]][1] or n not in wish and not usual(n)) else []))
    chosen = {}
    for c in jobs:
        n = c["name"]; v = wish.get(n) or ("detailed" if n in CLOSE else "original" if usual(n) else "rounded")
        if v != "gba" and not done[n, v][1]: v = "rounded" if done.get((n, "rounded"), (0, None))[1] else "gba"
        chosen[n] = v
    with open(os.path.join(OUT, "objects.txt"), "w") as f:
        for (n, v), (what, blob, doubts, t) in sorted(done.items()): f.write("%s %s %s: %s%s [%d s]\n" % ("+" if chosen[n] == v else "-", n, v, what, " [" + "; ".join(doubts) + "]" if doubts else "", t))
    objects(jobs, done, chosen)
    if COMPARE:
        with open(ROM, "rb") as f: rom = f.read()
        compare(jobs, done, chosen, rom, {l.split()[2]: int(l.split()[0], 16) for l in open(SYMBOLS) if len(l.split()) == 3})


if __name__ == "__main__": main()
