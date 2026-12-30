"""Converts levels from a locally built smg-gba ROM into DS display lists, 4bpp textures and a culling tree.
usage: convert.py <galaxy.gba> <symbols from nm> <output dir> <light tool> [stages]
Levels that are not in the GBA ROM come from build/galaxies, where galaxy.py puts them, and the Observatory with its new
entrances from entrances.py."""
import array, collections, functools, json, os, struct, subprocess, sys, zlib
import light, room

STAGES = "observatory honeyhive goodegg honeyhive_tower beachbowl freezeflame buoybase deepdark gustygarden astrodome".split()
# See-through textures laid over plain ground that the source data leaves out: {texture: what to put under it}
FILL = {"gustygarden": {144: 145, 147: 145, 148: 145, 153: 145}}
GLASS = 0x80            # segment kind: glass spheres that marble planets break
F = ("points_n tris_n tex_n chunk_n leaf_n lt_n rank_n points tris tex chunks lto lt ranks rank_tris tw ts sky gc grav cc cols nc nodes "
     "oc objs start_n starts").split()
GAME_BASE = 0x8000000
FIFO_COLOR, FIFO_TEXCOORD, FIFO_VTX16, FIFO_TEX, FIFO_PLTT, FIFO_BEGIN = 0x20, 0x22, 0x23, 0x2A, 0x2B, 0x40
FIFO_XY, FIFO_XZ, FIFO_YZ, FIFO_DIFF = 0x25, 0x26, 0x27, 0x28


WATER_TINT = 0.08, 0.42, 0.65


# How many triangles a level may get more: these fill the memory or the frame already
MORE = {"observatory": 0.1, "goodegg": 0.15, "freezeflame": 0.2, "buoybase": 0.0}


def single(v): return struct.unpack("f", struct.pack("f", v))[0]          # rounds as the asset compiler does
def colour15(c): return sum(min(int(v * 31 + 0.5), 31) << 5 * k for k, v in enumerate(c))


class Lists:
    """Packs GX commands four to a word. The top bits of the four bytes, unused by the hardware, tell fifo_words how many
    parameters follow: nothing set for the usual four, else bit 31 and the number less one in bits 7, 15 and 23."""
    def __init__(self):
        self.words = array.array("I"); self.cmds = []; self.args = []

    def add(self, cmd, *args):
        self.cmds.append(cmd); self.args += args
        if len(self.cmds) == 4: self.flush()

    def flush(self):
        if not self.cmds: return
        c = self.cmds + [0] * (4 - len(self.cmds))
        n = len(self.args) - 1; mark = 0 if n == 3 else 1 << 31 | (n & 1) << 7 | (n & 2) << 14 | (n & 4) << 21
        if not 0 <= n < 8: sys.exit("%d parameters in one word of commands" % (n + 1))
        self.words.append(c[0] | c[1] << 8 | c[2] << 16 | c[3] << 24 | mark)
        self.words.extend(self.args); self.cmds = []; self.args = []


def read_png(path):
    """[(r, g, b, a)] of an 8-bit picture, top row first, and its size"""
    b = open(path, "rb").read(); at, body, plte, trns = 8, b"", b"", b""
    while at < len(b):
        n, kind = struct.unpack_from(">I4s", b, at); chunk = b[at + 8:at + 8 + n]; at += 12 + n
        if kind == b"IHDR": w, h, depth, form = struct.unpack_from(">2I2B", chunk)
        elif kind == b"IDAT": body += chunk
        elif kind == b"PLTE": plte = chunk
        elif kind == b"tRNS": trns = chunk
    size = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[form]
    if depth != 8: sys.exit("%s: %d bits per channel" % (path, depth))
    raw, out, last = zlib.decompress(body), [], bytes(w * size)
    for y in range(h):
        how, row = raw[y * (w * size + 1)], bytearray(raw[y * (w * size + 1) + 1:(y + 1) * (w * size + 1)])
        for i in range(len(row)):
            a, u, c = row[i - size] if i >= size else 0, last[i], last[i - size] if i >= size else 0
            if how == 4: g = a + u - c; add = min((abs(g - a), 0, a), (abs(g - u), 1, u), (abs(g - c), 2, c))[2]
            else: add = (0, a, u, a + u >> 1)[how]
            row[i] = row[i] + add & 255
        last = bytes(row)
        for x in range(w):
            p = row[x * size:(x + 1) * size]
            if form == 3: p = tuple(plte[3 * p[0]:3 * p[0] + 3]) + (trns[p[0]] if p[0] < len(trns) else 255,)
            elif form in (0, 4): p = (p[0],) * 3 + (p[1] if size == 2 else 255,)
            out.append(tuple(p) if len(p) == 4 else tuple(p) + (255,))
    return out, w, h


@functools.lru_cache(None)
def recipes():
    """How the pictures of the GBA version's levels are made from the disc's: {file: (sources, recipe)}"""
    import textures                                              # of tools/asset_construction
    from common import Dump, read_pak
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."); pak = read_pak(os.path.join(root, "asset_construction", "textures", "textures.pak"))
    meta = json.loads(pak["meta.json"]); table = [list(s) for s in meta["sources"]]
    for s in table: s[4] = 0                                     # the full size, not one of the smaller copies kept for the distance
    disc = os.environ.get("DISC") or os.path.join(root, "build", "orig", "files")
    return textures, textures.Sources(Dump(disc), table, disc, root, {}), {f["path"]: i["pred"] for i in meta["images"] for f in i["files"]}


SHARP, FINEST = 128, 2.5      # the largest picture; units of the world that a texel should not get smaller than (Mario is 155 tall)


class Textures:
    """The level's pictures. The ones it was built from have 32x32; sharp() gets them anew from the disc, share_out() gives each its size"""
    def __init__(self, folder, name, made):
        self.folder, self.pictures, self.ids, self.texels, self.palettes = folder, {}, {}, bytearray(), bytearray()
        self.fill, self.gain, self.name, self.made, self.near = {}, {}, name, made, {}
        halves = os.path.join(made, "sharp", "halves.json"); self.halves = json.load(open(halves)) if os.path.exists(halves) else {}

    def sharp(self, name):
        """(width, height, which ways the picture is only half of a mirrored one, colours with opacity), rows as the hardware counts them"""
        half = self.halves.get(name)
        if half is not None:
            px, w, h = read_png(os.path.join(self.made, "sharp", name + ".png"))
            if not half[1]: px = [p for y in reversed(range(h)) for p in px[y * w:(y + 1) * w]]       # see Surface.full in galaxy.py
            return w, h, tuple(half), px
        base, bw, bh = read_png(os.path.join(self.folder, name + ".png")); up = lambda px, w, h: [p for y in reversed(range(h)) for p in px[y * w:(y + 1) * w]]
        textures, sources, recipe = recipes() if self.name in STAGES else (None, None, {}); how = recipe.get("assets/stages/%s/%s.png" % (self.name, name))
        if not how or how["op"] not in ("box", "vlerp"): return bw, bh, (False, False), up(base, bw, bh)
        size = []
        for n, b in zip(sources.texture(how["src"])[:2], (bw, bh)):
            while b < n and b < SHARP: b *= 2
            size.append(b)
        w, h = size
        see = {p[3] >= 128 for p in base}
        if (w, h) == (bw, bh) or see == {False}: return bw, bh, (False, False), up(base, bw, bh)       # see-through all over stays that way
        raw = textures.predict(sources, how, w, h); px = [tuple(raw[i:i + 4]) for i in range(0, len(raw), 4)]; fx, fy = w // bw, h // bh
        if see == {True}: px = [(*p[:3], 255) for p in px]
        for y in range(bh):                                      # what was changed by hand in the small picture is changed here too
            for x in range(bw):
                at = [(y * fy + j) * w + x * fx + i for j in range(fy) for i in range(fx)]; solid = [px[i] for i in at if px[i][3] >= 128]; want = base[y * bw + x]
                if not solid or want[3] < 128: continue
                off = [want[k] - sum(p[k] for p in solid) / len(solid) for k in range(3)]
                if max(map(abs, off)) > 3:
                    for i in at: px[i] = (*(min(max(round(c + d), 0), 255) for c, d in zip(px[i], off)), px[i][3])
        return w, h, (False, False), up(px, w, h)

    def share_out(self, mesh, tool, scratch, room):
        """Chooses size and colours of every picture near by (pictures.c), from how much of it there is"""
        seen = collections.defaultdict(lambda: [0.0, 0.0, None])
        for f, area in zip(mesh.faces, mesh.sizes):
            if f[6] == "core:unlit": continue
            uv = [c[1:] for c in f[4]]; s = seen[f[5]]; s[0] += area
            s[1] += abs((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[2][0] - uv[0][0]) * (uv[1][1] - uv[0][1])) / 2 / 512 ** 2
            box = [g(c[k] for c in uv) for g in (min, max) for k in (0, 1)]; s[2] = box if s[2] is None else [g(a, b) for g, a, b in zip((min, min, max, max), s[2], box)]
        names, blob, shapes = sorted(seen), b"", {}
        for name in names:
            area, repeats, box = seen[name]; w, h, half, px = self.sharp(name); gain = self.gain.get(name, 1.0)
            if name in self.fill:
                ow, oh, _, under = self.sharp(self.fill[name]); px = [p if p[3] >= 128 else (*under[(i // w) * oh // h * ow + (i % w) * ow // w][:3], 255) for i, p in enumerate(px)]
            long = (area / repeats) ** 0.5 if repeats > 1e-9 else 1e9; most = []; shift = []
            for k, n in enumerate((w, h)):                       # whole repeats less, so that the numbers stay small
                off = round((box[k] + box[k + 2]) / 2 / 512) * 512; reach = max(abs(box[k] - off), abs(box[k + 2] - off), 1); shift.append(off); twice = 2 if half[k] else 1
                while n > 8 and (reach * n * twice / 32 > 32700 or n * twice / 2 * FINEST >= long): n //= 2
                most.append(n)
            blob += struct.pack("<6if", w, h, *most, 64, 2, area ** 0.6 * 1e-3) + bytes(v for p in px for v in (*(min(255, round(c * gain)) for c in p[:3]), p[3])); shapes[name] = half, shift, any(p[3] < 128 for p in px)
        with open(scratch + ".in", "wb") as f: f.write(struct.pack("<2i", len(names), room) + blob)
        subprocess.check_call([tool, scratch + ".in", scratch + ".out"]); self.near, at, error, sizes = {}, 0, 0.0, collections.Counter()
        with open(scratch + ".out", "rb") as f: b = f.read()
        os.remove(scratch + ".in"); os.remove(scratch + ".out")
        for name in names:
            w, h, bits, many, off = struct.unpack_from("<4if", b, at); cols = struct.unpack_from("<16H", b, at + 20); at += 52; (x, y), shift, holes = shapes[name]
            param = len(self.texels) >> 3 | 3 << 16 | x << 18 | y << 19 | (w.bit_length() - 4) << 20 | (h.bit_length() - 4) << 23 | (2 if bits == 2 else 3) << 26
            self.texels += b[at:at + many]; at += many; self.near[name] = [param, self.own_palette(cols, bits), cols, None, bits, (w * (2 if x else 1), h * (2 if y else 1)), shift, holes]; error += off; sizes["%dx%dx%d" % (w, h, 1 << bits)] += 1
        print("%s: %d pictures in %d of %d KB: %s" % (self.name, len(names), len(self.texels) >> 10, room >> 10, ", ".join("%d of %s" % (n, s) for s, n in sizes.most_common())), flush=True)

    def own_palette(self, cols, bits):
        """PLTT_BASE counts in eight bytes for four colours, else in sixteen"""
        at = len(self.palettes); self.palettes += struct.pack("<%dH" % (8 if bits == 2 else 16), *cols[:4 if bits == 2 else 16], *(0,) * (4 if bits == 2 else 0)); return at >> (3 if bits == 2 else 4)

    def get_near(self, name, alpha, water):
        """As get(), and how to lay it: texels of a whole repeat, what to take off the coordinates first"""
        t = self.near[name]
        if water and t[3] is None: t[3] = self.own_palette([colour15([v / 31 + 0.18 * (tint - v / 31) for v, tint in zip(self.rgb(c), WATER_TINT)]) for c in t[2]], t[4])
        return t[0] | (alpha and t[7]) << 29, t[3] if water else t[1], t[5], t[6]

    def picture(self, name):
        """32x32 colours 0-1, None = hole; bottom row first, as the level's coordinates count"""
        if name not in self.pictures:
            px, w, h = read_png(os.path.join(self.folder, name + ".png"))
            under = self.picture(self.fill[name]) if name in self.fill else [None] * 1024
            self.pictures[name] = [tuple(c / 255 for c in p[:3]) if p[3] >= 128 else u for p, u in zip(
                (px[(31 - y) * h // 32 * w + x * w // 32] for y in range(32) for x in range(32)), under)]
        return self.pictures[name]

    def brightest(self, name):
        """How much brighter the picture may get before its light parts turn white"""
        v = sorted(max(c) for c in self.picture(name) if c)
        return 1 / max(v[len(v) * 95 // 100], 0.05) if v else 1

    @staticmethod
    def rgb(c): return c & 31, c >> 5 & 31, c >> 10 & 31

    def quantise(self, cols):
        """cols: 15-bit colours or None. Returns 4-bit indices (0 = hole) and the colours chosen."""
        hist = collections.Counter(c for c in cols if c is not None)
        def dist(a, b):
            a, b = self.rgb(a), self.rgb(b)
            return 3 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 2 * (a[2] - b[2]) ** 2
        chosen = [c for c, _ in hist.most_common(1)]
        near = {c: dist(c, chosen[0]) for c in hist} if chosen else {}
        while len(chosen) < min(15, len(hist)):
            best = max(hist, key=lambda c: near[c] * hist[c])
            chosen.append(best)
            for c in hist: near[c] = min(near[c], dist(c, best))
        for _ in range(4):                                       # each colour to the middle of the ones it stands for
            sums = [[0, 0, 0, 0] for _ in chosen]
            for c, n in hist.items():
                s = sums[min(range(len(chosen)), key=lambda k: dist(c, chosen[k]))]; v = self.rgb(c)
                for k in range(3): s[k] += v[k] * n
                s[3] += n
            chosen = [sum((2 * s[k] + s[3]) // (2 * s[3]) << 5 * k for k in range(3)) if s[3] else c for s, c in zip(sums, chosen)]
        to = {c: 1 + min(range(len(chosen)), key=lambda k: dist(c, chosen[k])) for c in hist}
        return [0 if c is None else to[c] for c in cols], chosen

    def palette(self, cols):
        self.palettes += struct.pack("<16H", *([0] + cols + [0] * (15 - len(cols))))
        return len(self.palettes) // 16 - 2

    def colours(self, name, small=False, water=False):
        gain, cols = self.gain.get(name, 1.0), self.picture(name)
        if small:
            fours = [[c for c in (cols[(y + j) * 32 + x + i] for j in (0, 1) for i in (0, 1)) if c] for y in range(0, 32, 2) for x in range(0, 32, 2)]
            cols = [tuple(sum(c[k] for c in f) / len(f) for k in range(3)) if len(f) > 1 else None for f in fours]
        return [c and tuple((lambda v: v + 0.18 * (tint - v) if water else v)(min(v * gain, 1.0)) for v, tint in zip(c, WATER_TINT)) for c in cols]

    def average(self, name, water=False):
        cols = [c for c in self.colours(name, water=water) if c]
        return tuple(sum(c[k] for c in cols) / max(len(cols), 1) for k in range(3))

    def get(self, name, alpha=False, water=False, small=False):
        """Returns (TEXIMAGE_PARAM, PLTT_BASE). water: seen through water; small: at half size, for the distance."""
        if (name, small) not in self.ids:
            index, cols = self.quantise([c and colour15(c) for c in self.colours(name, small)]); at = len(self.texels)
            self.texels += bytes(index[i] | index[i + 1] << 4 for i in range(0, len(index), 2))
            size = 1 if small else 2
            self.ids[name, small] = [at >> 3 | 3 << 16 | size << 20 | size << 23 | 3 << 26, self.palette(cols), cols, None]
        t = self.ids[name, small]
        if water and t[3] is None:
            t[3] = self.palette([colour15([v / 31 + 0.18 * (tint - v / 31) for v, tint in zip(self.rgb(c), WATER_TINT)]) for c in t[2]])
        return t[0] | alpha << 29, t[3] if water else t[1]     # only marked triangles have holes; elsewhere index 0 is black


def make_strips(faces):
    """Splits triangles (three hashable corners each, front-facing) into strips: lists of corners."""
    by_edge = collections.defaultdict(list)
    for n, f in enumerate(faces):
        for k in range(3): by_edge[f[k], f[(k + 1) % 3]].append((n, f[(k + 2) % 3]))
    free = [True] * len(faces)

    def follow(n, turn):
        f = faces[n]; strip = [f[turn], f[(turn + 1) % 3], f[(turn + 2) % 3]]; used = [n]; odd = True
        while True:
            edge = (strip[-1], strip[-2]) if odd else (strip[-2], strip[-1])
            step = next(((m, c) for m, c in by_edge.get(edge, ()) if free[m] and m not in used), None)
            if not step: return strip, used
            used.append(step[0]); strip.append(step[1]); odd = not odd

    def neighbours(n):
        f = faces[n]
        return sum(any(free[m] for m, _ in by_edge.get((f[(k + 1) % 3], f[k]), ())) for k in range(3))

    strips = []
    for n in sorted(range(len(faces)), key=neighbours):      # corners and edges of the mesh first
        if not free[n]: continue
        strip, used = max((follow(n, turn) for turn in range(3)), key=lambda r: len(r[1]))
        for m in used: free[m] = False
        strips.append(strip)
    return strips


def triangles_of(strip):
    for k in range(len(strip) - 2):
        a, b, c = strip[k:k + 3]
        yield (b, a, c) if k & 1 else (a, b, c)


def rotated(t):
    k = t.index(min(t)); return t[k:] + t[:k]


class Pen:
    """Writes vertices with the shortest exact command, given the previous one."""
    def __init__(self, lists, points): self.lists, self.points, self.at, self.uv, self.count, self.colour = lists, points, None, None, 0, None

    def corner(self, c, textured):
        p, u, v, colour = c
        # a colour that is hardly different is not worth a command
        if self.colour is None or any(abs((colour >> k & 31) - (self.colour >> k & 31)) > 1 for k in (0, 5, 10)): self.lists.add(FIFO_COLOR, colour); self.colour = colour
        if textured and self.uv != (u, v):
            self.lists.add(FIFO_TEXCOORD, (u & 0xFFFF) | (v & 0xFFFF) << 16); self.uv = (u, v)
        x, y, z = q = self.points[p]; last, self.at = self.at, q; self.count += 1
        d = last and [a - b for a, b in zip(q, last)]
        if d and all(-512 <= e <= 511 for e in d): self.lists.add(FIFO_DIFF, d[0] & 1023 | (d[1] & 1023) << 10 | (d[2] & 1023) << 20)
        elif d and d[2] == 0: self.lists.add(FIFO_XY, (x & 0xFFFF) | (y & 0xFFFF) << 16)
        elif d and d[1] == 0: self.lists.add(FIFO_XZ, (x & 0xFFFF) | (z & 0xFFFF) << 16)
        elif d and d[0] == 0: self.lists.add(FIFO_YZ, (y & 0xFFFF) | (z & 0xFFFF) << 16)
        else: self.lists.add(FIFO_VTX16, (x & 0xFFFF) | (y & 0xFFFF) << 16, z & 0xFFFF)


def emit(lists, faces, points):
    """faces: (texture param, 0 = none, palette, [(point, u, v, colour)] * 3), already front-facing.
    Returns the number of vertices sent."""
    groups = collections.defaultdict(list)
    for tex, pal, verts in faces: groups[tex, pal].append(tuple(verts if tex else ((p, 0, 0, c) for p, _, _, c in verts)))
    pen = Pen(lists, points)
    for (tex, pal), tris in sorted(groups.items()):
        lists.add(FIFO_TEX, tex)
        if tex: lists.add(FIFO_PLTT, pal)
        strips = make_strips(tris)
        if collections.Counter(rotated(t) for s in strips for t in triangles_of(s)) != collections.Counter(map(rotated, tris)):
            sys.exit("strips do not match the triangles they were made from")
        single = [s for s in strips if len(s) == 3]
        if single: lists.add(FIFO_BEGIN, 0)
        for s in single:
            for c in s: pen.corner(c, tex)
        for s in strips:
            if len(s) == 3: continue
            lists.add(FIFO_BEGIN, 2)
            for c in s: pen.corner(c, tex)
    return pen.count


def read_level(folder, name):
    """The faces the level was built from: {places of the three corners: material}, and {material: picture}"""
    points, faces, pictures, material = [], {}, {}, None
    for line in open(os.path.join(folder, name + ".mtl")):
        w = line.split()
        if w[:1] == ["newmtl"]: material = w[1]
        elif w[:1] == ["map_Kd"]: pictures[material] = w[1][:-4]
    for line in open(os.path.join(folder, name + ".obj")):
        w = line.split()
        if not w: continue
        if w[0] == "v": points.append(tuple(single(float(v)) for v in w[1:4]))
        elif w[0] == "usemtl": material = w[1]
        elif w[0] == "f":
            c = [int(v.split("/")[0]) - 1 for v in w[1:]]
            for k in range(1, len(c) - 1): faces.setdefault(frozenset((c[0], c[k], c[k + 1])), []).append(material)
    return points, faces, pictures


class Mesh:
    """One mesh of a level: its triangles with their pictures, then their light"""
    def __init__(self, rom, base, folder, name, far):
        self.rom, self.base, self.far = rom, base, far
        h = self.h = dict(zip(F, struct.unpack_from("<28I", rom, base)))
        self.shift = rom[base + 151]
        self.pts = list(struct.iter_unpack("<3h", rom[base + h["points"]:base + h["points"] + 6 * h["points_n"]]))
        places, faces, self.pictures = read_level(folder, name)
        spots = collections.defaultdict(list)                   # which corners of the source lie at a point
        for i, p in enumerate(places): spots[tuple(int(single(v * (1000 / (1 << self.shift)))) for v in p)].append(i)
        by_place = collections.defaultdict(list)
        spot_of = {i: k for k, v in spots.items() for i in v}
        for corners, materials in faces.items(): by_place[frozenset(spot_of[i] for i in corners)] += materials
        first = struct.unpack_from("<%dH" % (h["leaf_n"] + 1), rom, base + h["lto"])
        rank = struct.unpack_from("<%dH" % h["lt_n"], rom, base + h["ranks"])
        rank_tris = struct.unpack_from("<%dH" % (h["rank_n"] // 3), rom, base + h["rank_tris"])
        water = struct.unpack_from("<%dH" % h["tex_n"], rom, base + h["tw"]) if h["tw"] else range(h["tex_n"])
        self.faces, self.names, strange = [], {}, 0
        for leaf in range(h["leaf_n"]):
            for j in range(first[leaf], first[leaf + 1]):
                v = struct.unpack_from("<HhhHhhHhhHB", rom, base + h["tris"] + 24 * rank_tris[rank[j]])
                n = v[9] & 0x3FF
                found = by_place.get(frozenset((-self.pts[p][0], self.pts[p][2], self.pts[p][1]) for p in (v[0], v[3], v[6])))
                if not found: strange += 1; found = [None]
                material = found[0]
                if len(found) > 1 and n in self.names: material = next((m for m in found if self.pictures.get(m) == self.names[n]), material)
                picture = self.pictures.get(material)
                if len(set(map(self.pictures.get, found))) == 1: self.names.setdefault(n, picture)
                self.faces.append([leaf, n, v[9] >> 10, v[10], [(v[0], v[1], v[2]), (v[6], v[7], v[8]), (v[3], v[4], v[5])], picture, material, water[n] != n])
        for f in self.faces: f[5] = f[5] or self.names.get(f[1])
        if strange: print("%s: %d triangles are not in the source" % (name, strange))
        if any(f[5] is None for f in self.faces): sys.exit("%s: triangles without a picture" % name)

    def place(self, p): x, y, z = self.pts[p]; return float(-x << self.shift), float(z << self.shift), float(y << self.shift)

    def fit(self, tool, scratch, source):
        """Finds the light of every corner. Corners at one place share it if picture and direction are about the same."""
        spots, fitted, self.classes, n = collections.defaultdict(list), [], [], 0
        for f in self.faces:
            p = [self.place(c[0]) for c in f[4]]
            a, b = [[p[k][i] - p[0][i] for i in range(3)] for k in (1, 2)]
            normal = a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]
            size = sum(v * v for v in normal) ** 0.5 or 1; normal = [v / size for v in normal]
            mine = []
            for q in p:
                here = spots[q, f[5]]
                got = next((c for c, m in here if sum(x * y for x, y in zip(m, normal)) > 0.6), None)
                if got is None: got = n; n += 1; here.append((got, normal))
                mine.append(got)
            self.classes.append(mine); fitted.append((p, mine, f[5].replace("_mip", ""), size / 2, normal))
        self.light, self.bends, self.missing = light.fit(tool, scratch, source, [f[:3] for f in fitted], n, 900 if self.far else 300)
        self.sizes, self.normals = [f[3] for f in fitted], [f[4] for f in fitted]

    def refine(self, more, means):
        """Splits sides of triangles where the original surface bends or its light changes in between, the worst first, up to
        `more` new triangles. New points move towards the original surface, but only MOST_MOVED units: Mario keeps
        walking on the simple triangles."""
        sides = collections.defaultdict(list)                   # by place, so that both neighbours split
        for i, f in enumerate(self.faces):
            q = [self.pts[c[0]] for c in f[4]]
            for k in range(3): sides[frozenset((q[k], q[(k + 1) % 3]))].append((i, k))
        found = []
        for ends, users in sides.items():
            if len(ends) < 2: continue
            a, b = sorted(ends); long = sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5 * (1 << self.shift)
            if long < SHORTEST or not all(self.faces[i][5] in means for i, _ in users): continue
            n = self.normals[users[0][0]]; bend = sum(self.bends[i][k] for i, k in users) / len(users)
            # the rim of a surface and sharp edges stay where they are
            smooth = len(users) == 2 and all(sum(x * y for x, y in zip(n, self.normals[i])) > 0.6 for i, _ in users)
            if not smooth: bend = 0
            dark = [sum(self.missing[i][k][j] for i, k in users) for j in (0, 1)]
            grey = min(3 * means[p][0] + 5 * means[p][1] + 2 * means[p][2] for p in (self.faces[i][5] for i, _ in users)) / 10
            dark = abs(dark[0] / dark[1]) / (grey + 0.03) if dark[1] > 0 else 0
            move = max(-MOST_MOVED, min(MOST_MOVED, bend))
            if abs(move) < 4 and dark < 0.07: continue
            score = min(long, 900) * (abs(move) / MOST_MOVED * 0.5 + min(dark, 0.5) * 2)
            found.append((score, a, b, ends, len(users), n, move))
        found.sort(key=lambda f: (-f[0], f[1], f[2])); middle = {}
        for score, a, b, ends, users, n, move in found:
            if more < users: break
            more -= users; n = -n[0], n[2], n[1]                 # the original's axes to the game's
            middle[ends] = len(self.pts)
            self.pts.append(tuple(max(-32760, min(32760, round((x + y) / 2 + d * move / (1 << self.shift)))) for x, y, d in zip(a, b, n)))
        faces = []
        for f in self.faces:
            c, q = f[4], [self.pts[v[0]] for v in f[4]]
            mid = [middle.get(frozenset((q[k], q[(k + 1) % 3]))) for k in range(3)]
            mid = [m and (m, c[k][1] + c[(k + 1) % 3][1] >> 1, c[k][2] + c[(k + 1) % 3][2] >> 1) for k, m in enumerate(mid)]
            split = sum(m is not None for m in mid)
            if split == 0: parts = [c]
            elif split == 3: parts = [[c[0], mid[0], mid[2]], [mid[0], c[1], mid[1]], [mid[2], mid[1], c[2]], [mid[0], mid[1], mid[2]]]
            else:
                k = next(k for k in range(3) if mid[k] and not mid[k - 1])          # turned so that the first side is split, the last not
                c, mid = c[k:] + c[:k], mid[k:] + mid[:k]
                if split == 1: parts = [[c[0], mid[0], c[2]], [mid[0], c[1], c[2]]]
                else: parts = [[mid[0], c[1], mid[1]], [c[0], mid[0], mid[1]], [c[0], mid[1], c[2]]]
            faces += [f[:4] + [p] + f[5:] for p in parts]
        self.faces = faces
        return len(middle)


def convert_mesh(m, textures, means, scrolls):
    rom, base, h, far = m.rom, m.base, m.h, m.far
    record = None
    if far and base and struct.unpack_from("<H", rom, base + 186)[0] & 8:      # only the GBA build has this list
        table = struct.unpack_from("<I", rom, base + h["tex"] - 8)[0] - GAME_BASE
        record = struct.unpack_from("<%dI" % h["tex_n"], rom, table)
    lists, first_segment, segments, drawn, sent = Lists(), [], [], 0, 0
    leaves = collections.defaultdict(list)
    for f, classes in zip(m.faces, m.classes): leaves[f[0]].append((f, classes))
    for leaf in range(h["leaf_n"]):
        first_segment.append(len(segments)); groups = collections.defaultdict(list)
        for (_, n, missions, flags, corners, picture, material, tinted), classes in leaves[leaf]:
            if material == "core:unlit": continue      # the Observatory's energy ball: gx_core in render.c draws it
            kind = 0
            if missions == 63: missions = 0       # all of them
            if flags & 4:
                speed = struct.unpack_from("<2h", rom, base + h["ts"] + 4 * n)
            if flags & 8 and missions == 2: kind |= GLASS
            wet = bool(flags & 1) and tinted
            shine = [corner_light(m.light[c], means.get(picture), textures.gain.get(picture, 1.0), ":unlit" in (material or "")) for c in classes]
            if record and record[n] & 0x80000000:
                flat = textures.average(picture, wet)
                face = 0, 0, [(p, 0, 0, colour15([a * b for a, b in zip(s, flat)])) for (p, _, _), s in zip(corners, shine)]
            else:
                if far: (param, pal), (wide, high), off = textures.get(picture, bool(flags & 8), wet, True), (16, 16), (0, 0)
                else: param, pal, (wide, high), off = textures.get_near(picture, bool(flags & 8), wet)
                if flags & 4:
                    speed = speed[0] * wide // 32, speed[1] * high // 32
                    if speed not in scrolls: scrolls.append(speed)
                    kind = kind & GLASS | scrolls.index(speed) + 1
                if kind & 7: param |= 1 << 30     # texture coordinates go through the texture matrix
                face = param, pal, [(p, (u - off[0]) * wide // 32, (w - off[1]) * high // 32, colour15(s)) for (p, u, w), s in zip(corners, shine)]
            groups[kind, missions].append(face)
        for (kind, missions), faces in sorted(groups.items()):
            start = len(lists.words); sent += emit(lists, faces, m.pts); lists.flush(); drawn += len(faces)
            segments.append(struct.pack("<IHBB", start, len(lists.words) - start, missions, kind))
    first_segment.append(len(segments))
    chunks, grow = b"", 0 if far else (MOST_MOVED >> m.shift) + 1
    for i in range(h["chunk_n"]):
        c = struct.unpack_from("<6h2H", rom, base + h["chunks"] + 32 * i)
        chunks += struct.pack("<6h2H", *(a + b >> 1 for a, b in zip(c, c[3:6])), *(min((b - a >> 1) + 1 + grow, 32767) for a, b in zip(c, c[3:6])), *c[6:])
    return [chunks, struct.pack("<%dH" % len(first_segment), *first_segment).ljust(len(first_segment) * 2 + 3 & ~3, b"\0"),
            b"".join(segments), lists.words.tobytes()], drawn, sent


LEAST_LIGHT = 0.28
SHORTEST, MOST_MOVED = 170, 12


def corner_light(c, mean, gain, unlit):
    """The painted light relative to its mean over all of a picture, which is already in the picture. The picture was made
    brighter by `gain`, because colours on the DS can only darken."""
    if unlit or not mean or c[3] <= 0: return (1 / gain,) * 3
    return [min(max(v, LEAST_LIGHT) / gain, 1.0) for v in relative(c, mean)]


def relative(c, mean):
    """Half by colour, half by brightness: a channel the paint hardly has would swing wildly"""
    grey, bright = (3 * c[0] + 5 * c[1] + 2 * c[2]) / 10, (3 * mean[0] + 5 * mean[1] + 2 * mean[2]) / 10
    v = [((c[k] + 0.03) / (mean[k] + 0.03) + (grey + 0.03) / (bright + 0.03)) / 2 for k in range(3)]
    top = max(v)                                                 # softer lights: the DS has little room above its pictures
    return [x * (top ** 0.55 if top > 1 else top ** 0.85) / top for x in v] if top > 0 else v


def light_means(m, textures):
    """{picture: mean light}, and sets how much brighter each picture gets"""
    sums, spread = collections.defaultdict(lambda: [0.0] * 4), collections.defaultdict(list)
    for f, classes, size in zip(m.faces, m.classes, m.sizes):
        for c in classes:
            v = m.light[c]
            if v[3] > 0:
                for k in range(3): sums[f[5]][k] += v[k] * size
                sums[f[5]][3] += size
    means = {p: tuple(s[k] / s[3] for k in range(3)) for p, s in sums.items()}
    for f, classes, size in zip(m.faces, m.classes, m.sizes):
        for c in classes:
            v = m.light[c]
            if v[3] > 0: spread[f[5]].append((max(relative(v, means[f[5]])), size))
    for p, values in spread.items():
        values.sort(); left = 0.92 * sum(s for _, s in values)
        for v, s in values:
            left -= s
            if left <= 0: break
        textures.gain[p] = max(1.0, min(v, 2.5, textures.brightest(p)))
    return means


def main():
    rom = open(sys.argv[1], "rb").read()
    sym = {p[2]: int(p[0], 16) - GAME_BASE for p in map(str.split, open(sys.argv[2])) if len(p) == 3}
    out, tool = sys.argv[3], sys.argv[4]; pictures = os.path.join(os.path.dirname(tool), "pictures"); os.makedirs(out, exist_ok=True)
    for name in sys.argv[5:] or STAGES:
        own = name not in STAGES or name == "observatory"; made = os.path.join(os.environ.get("G") or os.path.join(os.path.dirname(sys.argv[2]), "galaxies"), name)          # by galaxy.py
        folder = os.path.join(made, "assets", "stages", name) if own else os.path.join(os.path.dirname(sys.argv[1]), "constructed", "assets", "stages", name)
        textures, scrolls = Textures(folder, name, made), []
        if own:
            blobs = [os.path.join(made, "bin", "stage_%s%s.bin" % (name, end)) for end in ("", "_far")]
            near, far = [Mesh(open(b, "rb").read(), 0, folder, name + end, end != "") if os.path.exists(b) else None for b, end in zip(blobs, ("", "_far"))]
        else:
            near = Mesh(rom, sym["stage_" + name], folder, name, False)
            far = Mesh(rom, sym["stage_%s_far" % name], folder, name + "_far", True) if "stage_%s_far" % name in sym else None
        for over, under in FILL.get(name, {}).items(): textures.fill[near.names[over]] = near.names[under]
        source = (light.stored(os.path.join(made, "light.bin")) if own else []) + (light.sources(name) if name in STAGES else [])
        for m in (near, far):
            if m: m.fit(tool, os.path.join(out, "light_" + name), source)
        means = light_means(near, textures)
        if name in STAGES:          # reduce.c keeps corners where the light changes, so those are fine as they are
            near.refine(int(len(near.faces) * MORE.get(name, 0.3)), means)
            near.fit(tool, os.path.join(out, "light_" + name), source); means = light_means(near, textures)
        afar = 128 * len({f[5] for f in far.faces}) if far else 0                                   # what the smaller pictures of the distance take
        textures.share_out(near, pictures, os.path.join(out, "pictures_" + name), room.for_level(name) - afar)
        near_parts, drawn, sent = convert_mesh(near, textures, means, scrolls)
        far_parts = convert_mesh(far, textures, means, scrolls)[0] if far else [b""] * 4
        if len(scrolls) > 4: sys.exit("too many scrolling speeds")
        if len(textures.texels) > room.for_level(name) or len(textures.palettes) > room.OBJECT_PALETTES_AT: sys.exit("%s: textures too large" % name)
        parts = near_parts + far_parts + [bytes(textures.palettes), bytes(textures.texels)]
        at, offsets = 128, []
        for p in parts: offsets.append(at); at += len(p)
        head = struct.pack("<4s10I", b"SMG3", *offsets)
        head += struct.pack("<6I", near.shift, (far or near).shift, len(near_parts[0]) // 16, len(far_parts[0]) // 16, len(textures.palettes), len(textures.texels))
        head += struct.pack("<8h", *(sum(scrolls, ()) + (0,) * (8 - 2 * len(scrolls))))
        with open(os.path.join(out, name + ".bin"), "wb") as f: f.write(head.ljust(128, b"\0") + b"".join(parts))
        lit = sum(s for m, s in zip(near.classes, near.sizes) if all(near.light[c][3] > 0 for c in m)) / (sum(near.sizes) or 1)
        print("%-16s %5d tris, %4.2f vertices each, geometry %4d KB, segments %d+%d, textures %3d = %3d KB VRAM, palettes %d KB, scroll %s, %d%% lit" % (
            name, drawn, sent / drawn, sum(map(len, near_parts + far_parts)) >> 10, len(near_parts[2]) // 8, len(far_parts[2]) // 8,
            len(textures.ids) + len(textures.near), len(textures.texels) >> 10, len(textures.palettes) >> 10, scrolls, 100 * lit), flush=True)


main()
