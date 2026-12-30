"""The title and the choice of a file: their sky, planets and pictures, all from the original's files on the disc."""
import array, multiprocessing, math, os, struct, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hires as H, galaxy as G, ui_lyt as L, ui_img as I                                 # noqa: E402
from common import u16, u32, name_table                                                      # noqa: E402

SKY = "CometNearOrbitSky"


def model_of(name): return H.dump.load("ObjectData/%s.arc:%s.bdl" % (name, name.lower()))


# --- a model as sky.c wants it ------------------------------------------------------------------------------------------------
class Track:
    """A value of a .btk: keys of (time, value, slope)"""
    def __init__(self, b, count, first, kind, at, size, scale=1.0):
        get = lambda i: struct.unpack_from(">f" if size == 4 else ">h", b, at + (first + i) * size)[0] * scale
        self.keys = [(0, get(0), 0, 0)] if count <= 1 else [(get(4 * i) / scale, get(4 * i + 1), get(4 * i + 2), get(4 * i + 3)) if kind else (get(3 * i) / scale, get(3 * i + 1), get(3 * i + 2), get(3 * i + 2)) for i in range(count)]

    def at(self, t):
        k = self.keys
        if t <= k[0][0] or len(k) == 1: return k[0][1]
        for a, b in zip(k, k[1:]):
            if t <= b[0]:
                d = b[0] - a[0]; s = (t - a[0]) / d
                return a[1] * (2 * s ** 3 - 3 * s * s + 1) + b[1] * (3 * s * s - 2 * s ** 3) + d * (a[3] * (s ** 3 - 2 * s * s + s) + b[2] * (s ** 3 - s * s))
        return k[-1][1]


def moving_textures(name):
    """{(material name, matrix number): function of time giving (scale s, t, turn, shift s, t)}"""
    try: b = H.dump.load("ObjectData/%s.arc:%s.btk" % (name, name.lower()))
    except KeyError: return {}
    o = b.index(b"TTK1"); tables = [o + u32(b, o + 0x14 + 4 * k) for k in range(8)]; at, _, names, number, _, sc, ro, tr = tables; names = name_table(b, names); out = {}
    turn = math.pi / 32768 * 2 ** b[o + 9]
    for i in range(u16(b, o + 12) // 3):
        def track(axis, what, table, size, scale=1.0):
            e = at + i * 54 + axis * 18 + what * 6; return Track(b, u16(b, e), u16(b, e + 2), u16(b, e + 4), table, size, scale)
        five = track(0, 0, sc, 4), track(1, 0, sc, 4), track(2, 1, ro, 2, turn), track(0, 2, tr, 4), track(1, 2, tr, 4)
        out[names[i], b[number + i]] = lambda t, five=five: [k.at(t) for k in five]
    return out


def times(a, b): return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def scene(name, shapes_wanted=None, time=0, even={}):
    """The whole model as bytes for sky.c, and what was in it: [(material, corners)]. even: {picture: one brightness for all of it}"""
    data = model_of(name); model = H.J.Model(data); part = G.pool.Model(data); o, _ = part.sec["MAT3"]
    table = lambda k: o + u32(data, o + 0x0C + 4 * k); names = name_table(data, table(2)); moving = moving_textures(name)
    textures = b""; heads = H.GX.j3d_texture_headers(data)
    for n, h in enumerate(heads):
        w, hh, px = H.GX.bti_levels(data, h, False)[0]; px = bytearray(px)
        if n in even: w, hh, px = 8, 8, bytearray([round(255 * even[n])] * 256)
        if data[h] in (0, 1): px[3::4] = px[0::4]                       # pictures of brightness only: it is their opacity too
        textures += struct.pack("<4i", w, hh, data[h + 6], data[h + 7]) + bytes(px)
    mats, info = b"", []
    for i in range(u16(data, o + 8)):
        at = table(0) + u16(data, table(1) + 2 * i) * 0x14C
        pick = lambda k, off, size, form: None if u16(data, at + off) == 0xFFFF else struct.unpack_from(form, data, table(k) + u16(data, at + off) * size)
        z = struct.unpack_from("4B", data, table(26) + 4 * data[at + 6]); comp = pick(24, 0x146, 8, ">8B"); blend = pick(25, 0x148, 4, ">4B")
        stages = data[table(19) + data[at + 4]]; gens = data[table(10) + data[at + 3]]
        m = struct.pack("<13i", gens, stages, u32(data, table(4) + 4 * data[at + 1]), z[0], z[2], *blend[:3], comp[0], comp[1], comp[2], comp[3], comp[4])
        regs = [pick(17, 0xDC + 2 * k, 8, ">4h") or (0, 0, 0, 0) for k in range(4)]; regs = [(0, 0, 0, 0)] + regs[:3]
        for r in regs + [pick(18, 0x94 + 2 * k, 4, ">4B") or (255,) * 4 for k in range(4)]: m += struct.pack("<4f", *(v / 255 for v in r))
        maps = [u16(data, at + 0x84 + 2 * k) for k in range(8)]; m += struct.pack("<8i", *(-1 if t == 0xFFFF else u16(data, table(15) + 2 * t) for t in maps))
        swaps = [pick(22, 0x124 + 2 * k, 4, ">4B") or (0, 1, 2, 3) for k in range(4)]
        for s in range(8):
            q = pick(20, 0xE4 + 2 * s, 20, ">20B") if s < stages else None
            if not q: m += bytes(4 * 30); continue
            order = pick(16, 0xBC + 2 * s, 4, ">4B") or (255,) * 4; swap = pick(21, 0x104 + 2 * s, 4, ">4B") or (0, 0)
            m += struct.pack("<30i", *q[1:5], *q[5:10], *q[10:14], *q[14:19], order[0], order[1], data[at + 0x9C + s], data[at + 0xAC + s], *swaps[swap[0] & 3], *swaps[swap[1] & 3])
        chan = [pick(7, 0x0C + 2 * k, 8, ">8B") or (0,) * 8 for k in range(2)]; colour = pick(5, 0x08, 4, ">4B") or (255,) * 4; amb = pick(8, 0x14, 4, ">4B") or (0,) * 4
        coords = []
        for k in range(min(gens, 4)):
            g = pick(11, 0x28 + 2 * k, 4, ">4B"); srt = None
            if 30 <= g[2] < 60:
                number = (g[2] - 30) // 3; q = table(13) + u16(data, at + 0x48 + 2 * number) * 0x64; f = struct.unpack_from(">3f2f", data, q + 4)
                turn = struct.unpack_from(">h", data, q + 0x18)[0] * math.pi / 32768; shift = struct.unpack_from(">2f", data, q + 0x1C); effect = struct.unpack_from(">16f", data, q + 0x24)
                srt = [f[0], f[1], f[3], f[4], turn, *shift, data[q + 1] & 63, [list(effect[4 * r:4 * r + 4]) for r in range(4)]]
                if (names[i], number) in moving: srt[2:7] = moving[names[i], number](time)
            coords.append((g, srt))
        mats += m; info.append(dict(picture=u16(data, table(15) + 2 * maps[0]) if maps[0] != 0xFFFF else None, name=names[i], mode=data[at], chan=chan, colour=colour, amb=amb, coords=coords))
    # the console draws what is solid first, the last one entered before the others, then what is see-through
    shapes = list(zip(model.shapes, H.J.bind_geometry(model))); order = [s for s in reversed(shapes) if info[s[0][0]]["mode"] != 4] + [s for s in reversed(shapes) if info[s[0][0]]["mode"] == 4]
    rows, verts, what = b"", [], []
    for (mi, corners, tris), placed in order:
        if shapes_wanted and mi not in shapes_wanted: continue
        i = info[mi]; ready = []
        for (_, att), p in zip(corners, placed):
            paint = model.arrays[11][att[11]] if 11 in att and 11 in model.arrays else (255,) * 4
            rgb = paint if i["chan"][0][1] else i["colour"]; a = paint if i["chan"][1][1] else i["colour"]
            row = [*p, *(v / 255 for v in rgb[:3]), a[3] / 255 if len(a) > 3 else 1.0]
            for g, srt in (i["coords"] + [(None, None)] * 4)[:4]:
                if g is None: row += [0, 0, 1]; continue
                if g[1] == 0: s = [p[0], p[1], p[2], 1.0]
                elif 4 <= g[1] <= 11: s = [*(model.arrays[9 + g[1]][att[9 + g[1]]][:2]), 1.0, 1.0]
                else: s = [0, 0, 1, 1]
                if not srt: row += [s[0], s[1], 1]; continue
                cx, cy, sx, sy, turn, tx, ty, mode, effect = srt; q = 1.0
                if g[1] == 0:                                           # laid on by a projector that stands still in the model
                    s = [sum(effect[r][k] * s[k] for k in range(4)) for r in range(3)]; q = s[2]
                    if mode in (8, 9, 2, 3): s = [0.5 * s[0] + 0.5 * s[2], -0.5 * s[1] + 0.5 * s[2]]
                u, v = s[0] / q if q else 0, s[1] / q if q else 0; c, n = math.cos(turn), math.sin(turn)
                u, v = sx * (c * (u - cx) - n * (v - cy)) + cx + tx, sy * (n * (u - cx) + c * (v - cy)) + cy + ty
                row += [u * q, v * q, q]
            ready.append(row)
        rows += struct.pack("<3i", mi, len(verts), 3 * len(tris)); what.append((mi, [[ready[v] for v in t] for t in tris]))
        for t in tris: verts += [ready[v] for v in t]
    pack = struct.Struct("<19f")
    return struct.pack("<4i", len(heads), len(info), len(what), len(verts)) + textures + mats + rows + b"".join(pack.pack(*v) for v in verts), info, what


def paint(tool, scratch, scene_bytes, requests):
    """requests: (matrix, width, height, samples per side); the matrix turns a direction into x, y in pixels and their divisor.
    Returns pictures of (r, g, b) floats, row by row"""
    open(scratch + ".scene", "wb").write(scene_bytes)
    open(scratch + ".ask", "wb").write(struct.pack("<i", len(requests)) + b"".join(struct.pack("<9f3i", *(v for r in m for v in r), w, h, n) for m, w, h, n in requests))
    subprocess.check_call([tool, scratch + ".scene", scratch + ".ask", scratch + ".out"]); a = array.array("f"); a.frombytes(open(scratch + ".out", "rb").read()); out, at = [], 0
    for _, w, h, _ in requests: n = w * h * 3; out.append(a[at:at + n]); at += n
    [os.remove(scratch + e) for e in (".scene", ".ask", ".out")]
    return out


def view(axes, focal, width, height, middle_y=0.0):
    """The matrix of a camera: axes right, up, back; focal length and the height of the horizon above the middle in pixels"""
    r, u, b = axes; return [[focal * r[k] - width / 2 * b[k] for k in range(3)], [-focal * u[k] - (height / 2 + middle_y) * b[k] for k in range(3)], [-b[k] for k in range(3)]]


# --- the parts of the sky that stand still, as one picture on a sphere ----------------------------------------------------------
unit = lambda v: tuple(x / math.sqrt(sum(y * y for y in v)) for x in v)
add = lambda a, b, f=1.0: tuple(x + f * y for x, y in zip(a, b))
dot = lambda a, b: sum(x * y for x, y in zip(a, b))
cross = lambda a, b: (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
FACES = [((0, 0, -1), (1, 0, 0), (0, 1, 0)), ((1, 0, 0), (0, 0, 1), (0, 1, 0)), ((0, 0, 1), (-1, 0, 0), (0, 1, 0)), ((-1, 0, 0), (0, 0, -1), (0, 1, 0)), ((0, 1, 0), (1, 0, 0), (0, 0, 1)), ((0, -1, 0), (1, 0, 0), (0, 0, -1))]
CUT, ATLAS = 9, (1024, 480)             # pieces along the side of a face of the cube; the picture they all lie in
PAIRS = 3000                                # of colours, 4 bytes each: 12 of the 16 KB for all pictures


def pieces():
    """[(face, column, row, corners 00 10 01 11)]: u to the right, v down"""
    out = []
    for f, (front, right, up) in enumerate(FACES):
        at = lambda i, j: unit(add(add(front, right, math.tan(math.radians(90 * i / CUT - 45))), up, -math.tan(math.radians(90 * j / CUT - 45))))
        for j in range(CUT):
            for i in range(CUT):
                c = [at(i, j), at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)]
                if max(p[1] for p in c) > LOWEST: out.append((f, i, j, c))
    return out


def arrange(list_, density):
    """Places for all pieces: [(x, y, w, h)], or None if there is no room"""
    size = []
    for f, i, j, c in list_:
        far = lambda a, b: math.acos(min(dot(c[a], c[b]), 1)); d = density * (0.6 if f == 5 else 1)
        size.append([max(4, round(max(far(a, b), far(e, g)) * d / 4) * 4) for a, b, e, g in ((0, 1, 2, 3), (0, 2, 1, 3))])
    x = y = tall = 0; out = [None] * len(size)
    for k in sorted(range(len(size)), key=lambda k: (-size[k][1], -size[k][0])):
        w, h = size[k]
        if x + w > ATLAS[0]: x, y, tall = 0, y + tall, 0
        out[k] = x, y, w, h; x += w; tall = max(tall, h)
    return out if y + tall <= ATLAS[1] else None


def inverse(m):
    a, b, c = m; d = dot(a, cross(b, c)); q = cross(b, c), cross(c, a), cross(a, b); return [[v / d for v in r] for r in q]


LOWEST = math.sin(math.radians(-46))


def still_sky(tool, scratch, scene_bytes):
    """(pieces, their places, the packed picture)"""
    list_ = pieces(); density = next(d for d in range(300, 50, -1) if arrange(list_, d)); place = arrange(list_, density); ask = []
    for (f, i, j, c), (x, y, w, h) in zip(list_, place):
        for o, a, b, turned in ((c[0], c[1], c[2], 0), (c[3], c[2], c[1], 1)):       # two triangles: each is a plane with an even grid
            u, v = add(a, o, -1), add(b, o, -1)
            if turned: o, u, v = add(add(o, u), v), add((0, 0, 0), u, -1), add((0, 0, 0), v, -1)
            q = inverse([[u[k] / w for k in range(3)], [v[k] / h for k in range(3)], o])      # columns: across, down, corner
            ask.append((q, w, h, 3))
    print("sky: %d pieces, %.0f pixels to a radian" % (len(list_), density)); sheet = array.array("f", bytes(ATLAS[0] * ATLAS[1] * 12)); got = paint(tool, scratch, scene_bytes, ask)
    for n, (x, y, w, h) in enumerate(place):
        a, b = got[2 * n], got[2 * n + 1]
        for r in range(h):
            half = max(0, min(w, round(w * (1 - (r + 0.5) / h)))); at = ((y + r) * ATLAS[0] + x) * 3
            sheet[at:at + 3 * w] = a[r * w * 3:(r * w + half) * 3] + b[(r * w + half) * 3:(r + 1) * w * 3]
    open(scratch + ".sheet", "wb").write(sheet.tobytes())
    subprocess.check_call([tool, "pack", str(ATLAS[0]), str(ATLAS[1]), str(PAIRS), scratch + ".sheet", scratch + ".packed"])
    packed = open(scratch + ".packed", "rb").read(); os.remove(scratch + ".packed"); return list_, place, packed, sheet


# --- lists of commands for the 3D hardware -------------------------------------------------------------------------------------
SLOT1 = 0x20000                         # pictures: the sky's colours from 0, its choices from here, then all others
MATRIX, COLOR, NORMAL, TEXCOORD, VTX16, DIFFUSE, SPECULAR, POLY, TEXIMAGE, PALETTE, BEGIN, END = 0x10, 0x20, 0x21, 0x22, 0x23, 0x30, 0x31, 0x29, 0x2A, 0x2B, 0x40, 0x41
s16 = lambda v: max(-32768, min(32767, round(v))) & 0xFFFF
rgb15 = lambda c: sum(max(0, min(31, round(v * 31))) << 5 * k for k, v in enumerate(c[:3]))


class List:
    def __init__(self): self.ids, self.words, self.out = [], [], []

    def put(self, id_, *words):
        self.ids.append(id_); self.words += words
        if len(self.ids) == 4: self.flush()

    def flush(self):
        if self.ids: self.out += [sum(i << 8 * k for k, i in enumerate(self.ids)), *self.words]; self.ids, self.words = [], []

    def look(self, attributes, image=0, palette=0): attributes is None or self.put(POLY, attributes); self.put(TEXIMAGE, image); self.put(PALETTE, palette)

    def point(self, p, scale):
        x, y, z = (s16(v * scale) for v in p[:3]); self.put(VTX16, x | y << 16, z)

    def bytes(self): self.flush(); return struct.pack("<%dI" % len(self.out), *self.out)


def attributes(alpha=31, id_=0, front=True, back=False, lights=0, mode=0, depth_equal=False): return lights | mode << 4 | back << 6 | front << 7 | depth_equal << 14 | alpha << 16 | id_ << 24
def image(address, w, h, kind, clear=False, repeat=True, moved=False):
    s = lambda n: int(math.log2(n)) - 3
    return address >> 3 | (3 << 16 if repeat else 0) | s(w) << 20 | s(h) << 23 | kind << 26 | clear << 29 | moved << 30
A3I5, FOUR, SIXTEEN, MANY, BLOCKS, A5I3 = 1, 2, 3, 4, 5, 6


class Pictures:
    """The textures besides the sky, one after the other, and their colours"""
    def __init__(self, at, colours): self.at, self.data, self.colours = at, bytearray(), bytearray(colours)

    def add(self, px): a = self.at + len(self.data); self.data += px; self.data += bytes(-len(self.data) % 8); return a

    def palette(self, colours):             # returns the number for PALETTE; those of 4 colours need another one
        raw = struct.pack("<%dH" % len(colours), *colours); self.colours += bytes(-len(self.colours) % 16); at = bytes(self.colours).find(raw)
        while at >= 0 and at % 16: at = bytes(self.colours).find(raw, at + 1)
        if at < 0: at = len(self.colours); self.colours += raw
        return at >> 4


def smaller(px, w, h, tw, th):              # the first channel, 0..1
    kx, ky = w // tw, h // th; return [sum(px[4 * ((y * ky + j) * w + x * kx + i)] for j in range(ky) for i in range(kx)) / (255 * kx * ky) for y in range(th) for x in range(tw)]


# --- the comet: three skins that flow, laid over the sky -------------------------------------------------------------------------
# The original adds their light to what is behind them; the DS can only blend. So the painted sky has the comet as if its pictures were
# as dark as they get, and each skin blends towards what it would be if its picture were as bright as it gets.
FAR = 7.9 / 800000                          # the sky in the units of the hardware
SKINS = {2: 2, 0: 1, 1: 0}                  # shape: its picture, in the order in which they are drawn


def skin_pictures():
    """{picture: (its brightness at 64x64, least, most)}"""
    data = model_of(SKY); heads = H.GX.j3d_texture_headers(data); out = {}
    for n in SKINS.values(): w, h, px = H.GX.bti_levels(data, heads[n], False)[0]; q = smaller(px, w, h, 64, 64); r = sorted(q); out[n] = q, r[len(r) // 50], r[-len(r) // 50]
    return out


def comet(pictures, what, tool, scratch):
    """Command lists; the pictures move along one axis"""
    shape = dict(what); out = []; seen = skin_pictures(); size = 64
    for m, n in SKINS.items():
        q, low, high = seen[n]; bright = lookup(tool, scratch, scene(SKY, even={k: high if k == n else v[1] for k, v in seen.items()})[0], {tuple(v[:3]) for t in shape[m] for v in t})
        dark = lookup(tool, scratch, scene(SKY, even={k: v[1] for k, v in seen.items()})[0], bright); l = List()
        at = pictures.add(bytes(max(0, min(31, round((v - low) / (high - low) * 31))) << 3 for v in q)); l.look(attributes(31, 1 + len(out)), image(at, size, size, A5I3, moved=True), pictures.palette([0x7FFF] * 8)); l.put(BEGIN, 0); used = 0
        for t in shape[m]:
            if max(abs(a - b) for v in t for a, b in zip(bright[tuple(v[:3])], dark[tuple(v[:3])])) < 0.012: continue
            u0, v0 = (math.floor(min(v[7 + k] for v in t)) for k in (0, 1)); used += 1
            for v in (reversed(t) if m != 0 else t):
                l.put(COLOR, rgb15(bright[tuple(v[:3])])); l.put(TEXCOORD, s16((v[7] - u0) * size * 16) | s16((v[8] - v0) * size * 16) << 16); l.point(v, FAR * 4096)
        l.put(END); out.append(l.bytes()); print("comet: skin %d, %d triangles" % (len(out), used))
    return out


def lookup(tool, scratch, scene_bytes, points):
    """The colour of the painted sky at each of these points"""
    points = list(points); ask = []
    for p in points:
        b = tuple(-x for x in unit(p)); r = unit(cross((0, 1, 0) if abs(b[1]) < 0.9 else (0, 0, 1), b)); ask.append((view((r, cross(b, r), b), 60, 4, 4), 4, 4, 2))
    return {p: [sum(q[k::3]) / 16 for k in range(3)] for p, q in zip(points, paint(tool, scratch, scene_bytes, ask))}


def sky_lists(list_, place):
    """[(direction of the middle, sine of the radius, command list)] for 3x3 pieces each"""
    groups = {}
    for piece, spot in zip(list_, place): groups.setdefault((piece[0], piece[1] // 3, piece[2] // 3), []).append((piece[3], spot))
    out = []
    for g in groups.values():
        middle = unit([sum(p[k] for c, _ in g for p in c) for k in range(3)]); radius = max(math.acos(min(1, dot(middle, p))) for c, _ in g for p in c); l = List()
        l.look(attributes(), image(0, ATLAS[0], 512, BLOCKS, repeat=False)); l.put(COLOR, 0x7FFF); l.put(BEGIN, 0)
        for c, (x, y, w, h) in g:
            e = 1 / 8; uv = [(x + e, y + e), (x + w - e, y + e), (x + e, y + h - e), (x + w - e, y + h - e)]
            for i in (0, 2, 1, 3, 1, 2): l.put(TEXCOORD, s16(uv[i][0] * 16) | s16(uv[i][1] * 16) << 16); l.point(c[i], 4 * 4096)
        l.put(END); out.append((middle, math.sin(radius), l.bytes()))
    return out


# --- pictures of the layouts ------------------------------------------------------------------------------------------------------
def apart(a, b): return 3 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 2 * (a[2] - b[2]) ** 2


def choose(pixels, n):
    """n colours for the pixels: split where they differ most, then moved to the middle of what they stand for"""
    boxes = [pixels]
    while len(boxes) < n:
        spread = lambda b, k: max(p[k] for p in b) - min(p[k] for p in b)
        i, k = max(((i, k) for i in range(len(boxes)) for k in range(3)), key=lambda t: spread(boxes[t[0]], t[1]) * len(boxes[t[0]]) ** 0.4)
        b = sorted(boxes[i], key=lambda p: p[k])
        if spread(b, k) == 0: break
        boxes[i:i + 1] = [b[:len(b) // 2], b[len(b) // 2:]]
    colours = [tuple(sum(p[k] for p in b) / len(b) for k in range(3)) for b in boxes]
    for _ in range(3):
        near = [[] for _ in colours]
        for p in pixels: near[min(range(len(colours)), key=lambda i: apart(p, colours[i]))].append(p)
        colours = [tuple(sum(p[k] for p in b) / len(b) for k in range(3)) if b else c for b, c in zip(near, colours)]
    return colours


def doubled(d):
    """Names of the materials whose last step of mixing colours doubles the light, as on the buttons: the shared tool leaves such steps out"""
    at = d.index(b"mat1"); out = set()
    for k in range(u16(d, at + 8)):
        o = at + u32(d, at + 12 + 4 * k); bits = u32(d, o + 60); steps = bits >> 18 & 31
        size = lambda shift, wide, each: (bits >> shift & (1 << wide) - 1) * each
        q = o + 64 + size(0, 4, 4) + size(4, 4, 20) + size(8, 4, 4) + size(25, 1, 4) + size(27, 1, 4) + size(12, 1, 4) + size(13, 2, 20) + size(15, 3, 4)
        if steps and d[q + 16 * (steps - 1) + 6] >> 6 & 3 == 1: out.add(d[o:o + 20].split(b"\0")[0].decode("latin-1"))
    return out


def corner_colours(mat, colours, alpha, plain=L.ras_colors):
    return [[v * 2 for v in c[:3]] + c[3:] if mat and mat.get("double") else c for c in plain(mat, colours, alpha)]


L.ras_colors = corner_colours


class Layout:
    """One of the original's layouts, drawn as the console would"""
    fonts = None

    def __init__(self, name):
        if not Layout.fonts: L.open_lib(os.path.join(H.GBA, "build/constructed/.bin")); Layout.fonts = L.load_fonts(H.dump.arc("LayoutData/Font.arc"))
        arc = H.dump.arc("LayoutData/%s.arc" % name); self.bundle = L.load_layout(arc); double = doubled(bytes(L.arc_find_suffix(arc, ".brlyt")[0][1]))
        for m in self.bundle["layout"]["materials"]: m["double"] = m["name"] in double

    def draw(self, anims, hidden=(), only=None, texts={}, show=(), larger=1.0):
        """anims: [(name, time)]. A canvas of (r, g, b, a)"""
        lay = L.apply_language(self.bundle["layout"], "UsEn"); lay = L.apply_anims(lay, [(self.bundle["anims"][a], t) for a, t in anims])
        def walk(p, inside):
            inside = inside or only is None or p["name"] in only
            if p["name"] in hidden: p["visible"] = False
            if p["name"] in show: p["visible"] = True
            if not inside and p["kind"] not in ("pane",): p["visible"] = p["visible"] and any(c["name"] in only for c in L.iter_panes(p))
            if p["name"] in texts: p["text"] = texts[p["name"]]
            if p["kind"] == "textbox" and larger != 1: p["font_size"] = [v * larger for v in p["font_size"]]; p["size"] = [v * larger for v in p["size"]]; p["line_space"] = p.get("line_space", 0) * larger
            for c in p["children"]: walk(c, inside)
        walk(lay["root"], False)
        return L.render(self.bundle, Layout.fonts, [], lang=None, layout=lay)


def shrunk(canvas, scale, box=None):
    """(w, h, [(r, g, b, a)] 0..1, box)"""
    box = box or I.bbox(canvas, 0.01); im = I.shrink(canvas, box, scale); d = im.d
    return im.w, im.h, [tuple(min(max(d[i * 4 + k], 0), 1) for k in range(4)) for i in range(im.w * im.h)], box


def soft(pictures, px, n=32):
    """Colours and texels of a picture with soft edges: 32 colours and 8 steps of opacity, or 8 and 32"""
    seen = [tuple(v * 31 for v in p[:3]) for p in px if p[3] > 0.06] or [(0, 0, 0)]; colours = choose(seen, n); near = {}
    def index(p):
        k = tuple(round(v * 62) for v in p[:3])
        if k not in near: c = [v * 31 for v in p[:3]]; near[k] = min(range(len(colours)), key=lambda i: apart(c, colours[i]))
        return near[k]
    steps = 256 // n - 1; at = pictures.add(bytes(index(p) | round(p[3] * steps) * n if p[3] * steps >= 0.5 else 0 for p in px))
    return at, pictures.palette([rgb15([v / 31 for v in c]) for c in colours] + [0] * (n - len(colours)))


FLAT = 64                               # pixels to a unit, for what lies flat before the scene


def flat(l, x, y, w, h, u=0, v=0, uw=None, vh=None):
    uw, vh = w if uw is None else uw, h if vh is None else vh
    l.put(BEGIN, 1)
    for a, b, s, t in ((x, y, u, v), (x, y + h, u, v + vh), (x + w, y + h, u + uw, v + vh), (x + w, y, u + uw, v)):
        l.put(TEXCOORD, s16(s * 16) | s16(t * 16) << 16); l.point((a, -b, 0), 4096 / FLAT)
    l.put(END)


LOGO_SCALE = 0.5


def logo(pictures):
    """Command lists: the logo, the line with the year, a white glow of its shape. Around the middle of the layout"""
    lay = Layout("TitleLogo"); full = [("appear", 200), ("wait", 0)]; out = []
    w, h, px, box = shrunk(lay.draw(full, hidden=("PicNintendo", "PicLogoShine", "PicBloomA", "PicBloomB", "PicFlash", "PicSpeculum")), LOGO_SCALE); l = List(); n = 0
    left, top = (box[0] - 304) * LOGO_SCALE, (box[1] - 228) * LOGO_SCALE
    for y in range(0, h, 32):
        for x in range(0, w, 32):
            part = [px[(y + j) * w + x + i] if x + i < w and y + j < h else (0, 0, 0, 0) for j in range(32) for i in range(32)]
            if not any(p[3] > 0.06 for p in part): continue
            at, colours = soft(pictures, part); n += 1; l.look(None, image(at, 32, 32, A3I5, repeat=False), colours); l.put(COLOR, 0x7FFF); flat(l, left + x, top + y, 32, 32)
    out.append(l.bytes()); spots = {p["name"]: p.get("trans", p.get("translate")) for p in L.iter_panes(lay.bundle["layout"]["root"])}; logo.gleams = [(round(spots["EffPosition%d" % k][0] * LOGO_SCALE), round(-spots["EffPosition%d" % k][1] * LOGO_SCALE)) for k in range(1, 8)]
    print("logo: %dx%d at %.0f, %.0f, %d pieces" % (w, h, left, top, n))
    w, h, px, box = shrunk(lay.draw(full, only=("PicNintendo",)), 0.62); l = List(); wide = 1 << math.ceil(math.log2(w)); high = 1 << max(3, math.ceil(math.log2(h)))
    at, colours = soft(pictures, [px[j * w + i] if i < w and j < h else (0, 0, 0, 0) for j in range(high) for i in range(wide)], 8)
    l.look(None, image(at, wide, high, A5I3, repeat=False), colours); l.put(COLOR, 0x7FFF); flat(l, -w / 2, -h / 2, wide, high); out.append(l.bytes())
    glow = next(t for n, t in lay.bundle["textures"].items() if n.lower() == "mytitlelogobloom.tpl"); l = List(); px = smaller(glow.rgba, glow.w, glow.h, 64, 32); top = max(px)
    at = pictures.add(bytes(round(v / top * 31) << 3 for v in px)); l.look(None, image(at, 64, 32, A5I3, repeat=False), pictures.palette([0x7FFF] * 8))
    w, h = 288 * 1.8 * LOGO_SCALE, 176 * 1.8 * LOGO_SCALE; flat(l, -w / 2, -64 * 0.9 * LOGO_SCALE - h / 2, w, h, 0, 0, 64, 32); out.append(l.bytes())        # its colour and strength: from the program
    return out


# --- the heads and the planet ---------------------------------------------------------------------------------------------------
# name: triangles from afar and from near, size of its picture, of its eyes'
HEADS = [("Planet", 200, 700, (64, 64), None), ("Mario", 340, 1100, (128, 64), (32, 32)), ("Luigi", 340, 1100, (128, 64), (32, 32)),
         ("Yoshi", 380, 1200, (128, 64), (32, 32)), ("Kinopio", 280, 800, (128, 64), (32, 32)), ("Peach", 380, 1200, (64, 64), (32, 32))]
UNIT = 1 / 16                           # of the hardware for one of the models'
FINE = 1 / 40                           # what a step of a picture and of the painted light is worth in the reduction, in units of the model


def sixteen(pictures, images):
    """Pictures (with None for holes) of 16 colours, each with its own or all with the same ones: [(address, palette)]"""
    palette, texels = H.quantise(images, 15); colours = pictures.palette([0] + [rgb15([v / 255 for v in c]) for c in palette] + [0] * (15 - len(palette)))
    return [(pictures.add(bytes(t[i] | t[i + 1] << 4 for i in range(0, len(t), 2))), colours) for t in texels]


def head(pictures, tool, scratch, name, afar, near, size, eye):
    """[command lists: head from afar, eyes from afar, both from near, then what selects the picture of open, half open, closed eyes]"""
    full = "FileSelectData" + name; _, info, what = scene(full); data = model_of(full); heads = H.GX.j3d_texture_headers(data); names = name_table(data, data.index(b"TEX1") + u32(data, data.index(b"TEX1") + 16))
    normal, key, tris = {}, (lambda v: tuple(round(x, 2) for x in v[:3])), []
    for m, faces in what:
        for t in faces:
            t = t[::-1]; n = cross(add(t[1][:3], t[0][:3], -1), add(t[2][:3], t[0][:3], -1))
            for v in t: normal[key(v)] = add(normal.get(key(v), (0, 0, 0)), n)
            w = [1 / FINE * 0.5, 1 / FINE * 0.5]; is_eye = "Eye" in info[m]["name"]
            tris.append((tuple((*v[:3], v[7] * w[0], v[8] * w[1], *(x * 6 for x in v[3:6])) for v in t), int(is_eye)))
    looks = []
    wrap = lambda h: (data[h + 6] > 0) << 16 | (data[h + 7] > 0) << 17 | (data[h + 6] == 2) << 18 | (data[h + 7] == 2) << 19
    def ready(number, size, colours=None):
        h = heads[number]; w, hh, px = H.GX.bti_levels(data, h, False)[0]; return H.shrink(px, w, hh, *size), wrap(h)
    body = next(i for i in info if "Eye" not in i["name"])["picture"]; px, bits = ready(body, size); at, colours = sixteen(pictures, [px])[0]
    look = lambda at, size, bits, colours: (image(at, *size, SIXTEEN, repeat=False) | bits, colours)
    main = look(at, size, bits, colours)
    if eye:
        three = [ready(names.index("%sEye.%d" % (full, k)), eye) for k in range(3)]; looks = [look(at, eye, three[0][1] | 1 << 29, c) for at, c in sixteen(pictures, [t[0] for t in three])]
    out = []
    for budget in (afar, near):
        few, said = G.reduce(tool, scratch, tris, budget)
        for part in (0, 1):
            l = List(); corners = []; one = size if part == 0 else eye
            for t, m in few:
                if m != part: continue
                u0, v0 = (math.floor(min(c[3 + k] for c in t) * FINE * 2 / 2) * 2 for k in (0, 1)); row = []
                for c in t:
                    n = unit(normal[key(c)]); light = max(0, min(31, round(c[5] / 6 * 31)))
                    row.append((c[:3], light, sum((max(-512, min(511, round(x * 511))) & 1023) << 10 * k for k, x in enumerate(n)), s16((c[3] * FINE * 2 - u0) * one[0] * 16) | s16((c[4] * FINE * 2 - v0) * one[1] * 16) << 16))
                corners.append(tuple(row))
            if part == 0: l.put(TEXIMAGE, main[0]); l.put(PALETTE, main[1])
            before = None
            for s in H.strips(corners):
                l.put(BEGIN, 2 if len(s) > 3 else 0)
                for q, light, n, uv in s:
                    if light != before: l.put(DIFFUSE, light * 0x421 | 1 << 15 | (light * 0x421) << 16); before = light
                    l.put(TEXCOORD, uv); l.put(NORMAL, n); l.point(q, UNIT * 4096)
                l.put(END)
            out.append(l.bytes())
        print("%s: %s" % (name, said))
    for at, c in looks: l = List(); l.put(TEXIMAGE, at); l.put(PALETTE, c); out.append(l.bytes())
    return out + [b""] * (7 - len(out))


# --- what lies over the lower screen: pieces of the original's layouts, 256 colours for all -----------------------------------------
SMALL = 256 / 608
PICTURE = lambda n: chr(L.PICTURE_CHAR_BASE + n)


def message(name):
    """A text of the original; its pictures of buttons as characters, its other marks as chr(1), chr(2) ..."""
    if not message.known:
        files = {p.split("/")[-1]: d for p, d in H.dump.arc("UsEnglish/MessageData/Message.arc").files}; t, b = files["messageid.tbl"], files["message.bmg"]
        rows, _, start, size = struct.unpack_from(">4I", t, 0); field = {struct.unpack_from(">I", t, 16 + 12 * i)[0]: u16(t, 16 + 12 * i + 8) for i in range(2)}; text = start + rows * size
        info = b.index(b"INF1"); data = b.index(b"DAT1") + 8
        for i in range(rows):
            q = text + u32(t, start + i * size + field[563954530]); at = data + u32(b, info + 16 + u32(t, start + i * size + field[70793394]) * u16(b, info + 10)); out, marks = "", 0
            while u16(b, at):
                c = u16(b, at)
                if c != 0x1A: out += chr(c); at += 2; continue
                tag = b[at + 2:at + b[at + 2]]
                if tag[1] == 3: out += PICTURE(tag[3])
                elif tag[1] != 1: marks += 1; out += chr(marks)
                at += b[at + 2]
            message.known[t[q:t.index(b"\0", q)].decode("ascii", "replace")] = out
    return message.known[name]


message.known = {}


class Pieces:
    def __init__(self): self.names, self.rows = [], []

    def keep(self, name, canvas, box=None, at=(0, 0), behind=(0.02, 0.1, 0.2), solid=0.45):
        """box: in the layout. at: how far it is moved, there too"""
        if box is None: box = I.bbox(canvas, min(0.3, solid))
        x0, y0 = math.floor(box[0] * SMALL), math.floor(box[1] * SMALL); x1, y1 = math.ceil(box[2] * SMALL), math.ceil(box[3] * SMALL)
        box = [min(max(round(v / SMALL), 0), most) for v, most in zip((x0, y0, x1, y1), (canvas.w, canvas.h) * 2)]
        w, h, px, _ = shrunk(canvas, SMALL, box); dark = behind
        self.names.append(name); self.rows.append((x0 + round(at[0] * SMALL), y0 + round(at[1] * SMALL), w, h, [tuple(round(255 * (c * p[3] + d * (1 - p[3]))) for c, d in zip(p, dark)) if p[3] > solid else None for p in px]))

    def bytes(self):
        palette, texels = H.quantise([r[4] for r in self.rows], 255); table, data = b"", b""
        for (x, y, w, h, _), t in zip(self.rows, texels): table += struct.pack("<4hI", x, y, w, h, len(data)); data += t
        return table, data, struct.pack("<256H", 0, *(rgb15([v / 255 for v in c]) for c in palette + [(0, 0, 0)] * (255 - len(palette))))


def differ(a, b):
    """The box in which two canvases are not the same"""
    w = a.w; rows = [y for y in range(a.h) if a.d[y * w * 4:(y + 1) * w * 4] != b.d[y * w * 4:(y + 1) * w * 4]]
    xs = [x for y in rows for x in range(w) if a.d[(y * w + x) * 4:(y * w + x) * 4 + 4] != b.d[(y * w + x) * 4:(y * w + x) * 4 + 4]]
    return min(xs), rows[0], max(xs) + 1, rows[-1] + 1


def interface():
    """The pieces, and the widths of the figures in 1/16 of a pixel"""
    P = Pieces(); widths = {}; two = lambda a, b: dict.fromkeys(a.split(), b)
    end = lambda lay, *names: [(n, 1000) for n in names if n in lay.bundle["anims"]]
    press = Layout("PressStart"); words = message("Layout_PressStartPressAB")
    say = lambda name, text, larger=1.3: P.keep(name, press.draw(end(press, "appear"), texts=two("ShaStart TxtStart", text), larger=larger))
    say("PRESS", words.split()[0] + " " + PICTURE(0), 1.6); say("GUIDE", message("System_FileSelect008")); say("COPY_GUIDE", message("System_FileSelect002"))
    say("NO_CARD", "No SD card: nothing will be saved", 1.1); say("NEWER", "The saved games are from a later version", 1.0)
    # the bar with what is known of a file
    bar = Layout("FileInfo"); on = end(bar, "appear"); star = message("Layout_FileInfoStar"); bit = message("Layout_FileInfoSPiece")
    texts = {**two("ShaStarIcon TxtStarIcon", star), **two("ShaSPieceIcon TxtSPieceIcon", bit)}
    P.keep("BAR", bar.draw(on, only=("FileInfoWindow", "StarIcon", "StarPieceIcon"), texts=texts))
    for n in range(6): P.keep("BAR_FILE%d" % (n + 1), bar.draw(on, only=("FileNumber",), texts={"TxtFileNumber": str(n + 1)}))
    for k, n in enumerate(("MARIO", "LUIGI")):
        P.keep("NAME_" + n, bar.draw(on, only=("FileName",), texts=two("ShaName TxtName", message("System_FileSelect_Icon00%d" % k))))
        P.keep("FACE_" + n, bar.draw(on, only=("Txt" + n.title(),), texts={"TxtMario": message("Layout_FileInfoMario"), "TxtLuigi": message("Layout_FileInfoLuigi")}, show=("BrosIcon", "Txt" + n.title())))
    crown = message("Layout_FileInfoCompIcon")
    P.keep("CROWN1", bar.draw(on, only=("Complete1",), texts=two("ShaCompleteIcon1 TxtCompleteIcon1", crown))); P.keep("CROWN2", bar.draw(on, only=("Complete2",), texts={**two("ShaCompleteIcon2 TxtCompleteIcon2", crown), **two("ShaCompleteNum TxtCompleteNum", message("Layout_FileInfoComplete"))}))
    def figures(name, panes, chars):
        for c in chars:
            many = lambda n: I.bbox(bar.draw(on, only=panes, texts=dict.fromkeys(panes, c * n)), 0.3); a, b = many(2), many(3); wide = (b[2] - b[0]) - (a[2] - a[0]); left = abs(a[0] - b[0]) < 1.5
            full = bar.draw(on, only=panes, texts=dict.fromkeys(panes, c * 3)); x = b[0] if left else b[2] - wide
            P.keep("%s_%s" % (name, {"/": "SLASH", ":": "COLON"}.get(c, c)), full, (x, b[1], x + wide, b[3])); widths.setdefault(name, []).append(round(wide * SMALL * 16)); widths[name + "_LEFT"] = [int(left)]
    figures("STARS", ("ShaStarNum", "TxtStarNum"), "0123456789"); figures("BITS", ("ShaSPieceNum", "TxtSPieceNum"), "0"); figures("SMALL", ("TxtTime",), "0123456789/:")
    P.keep("DAY_PLACE", bar.draw(on, only=("TxtDay",), texts={"TxtDay": "0"})); P.keep("MISS_PLACE", bar.draw(on, only=("TxtMissCount",), show=("MissCounter",), texts={"TxtMissCount": "0"}))
    # buttons, as they are and as they are when pointed at
    def button(name, lay, pane, texts={}, larger=1.35):
        for state, wait in (("", "buttonwait"), ("_ON", "buttonselectin")):
            P.keep(name + state, lay.draw(end(lay, "buttonappear", wait), only=(pane,), texts=texts, larger=larger))
    file_ = Layout("FileSelect"); text = {**two("ShaStart TxtStart ShaStartUsEn TxtStartUsEn", message("Layout_FileSelectStart")), **two("ShaCopy TxtCopy", message("Layout_FileSelectCopy")), **two("ShaMii TxtMii", message("Layout_FileSelectMii")), **two("ShaDelete TxtDelete", message("Layout_FileSelectDelete"))}
    button("START", file_, "StartButton", text); button("COPY", file_, "CopyButton", text); button("ICON", file_, "MiiButton", text); button("ERASE", file_, "DeleteButton", text)
    button("BACK", Layout("BackButton"), "BackButton", two("Sha Txt ShaUsEn TxtUsEn", message("Layout_BackButtonBack")), 1.15); button("BROS", Layout("BrosButton"), "BrosButton")
    # the window with a question: its text, and the answers
    ask = Layout("SysInfoWindow")
    def window(name, text, low=False, answers=True):
        lay = ask.bundle["layout"]
        for p in L.iter_panes(lay["root"]):
            if p["name"] == "TxtConfirm": p["text_position_raw"] = 7 if low else 4
        return ask.draw(end(ask, "appear", "buttonappear", "buttonwait"), hidden=("BG", "Left", "Right"), texts={"TxtConfirm": text + "\n " * low}, larger=1.25)     # an empty line keeps the larger text off the buttons
    for name, number, low in (("CREATE", 1, False), ("DELETE", 7, False), ("USE", 13, True), ("CHANGE", 5, True), ("BROKEN", 12, False)): P.keep("ASK_" + name, window(name, message("System_FileSelect%03d" % number), low))
    for name, number in (("COPY", 16), ("OVERWRITE", 14)):
        said = message("System_FileSelect%03d" % number); base = window(name, said.replace("\1", "1").replace("\2", "1")); P.keep("ASK_" + name, base)
        for arg in (1, 2):
            all_ = [window(name, said.replace(chr(arg), str(n + 1)).replace(chr(3 - arg), "1")) for n in range(6)]; boxes = [differ(base, c) for c in all_[1:]]
            box = [f(b[k] for b in boxes) for k, f in enumerate((min, min, max, max))]
            for n, c in enumerate(all_): P.keep("ASK_%s_%s%d" % (name, "FROM" if arg == 1 else "TO", n + 1), c, box)
    for answer, side, texts in (("NO", "Left", (7, 13, 5)), ("YES", "Right", (7,))):
        for k, number in enumerate(texts): button(answer + ("", "_BACK", "_QUIT")[k], ask, side, two("Sha%s Txt%s" % (side, side), message("System_FileSelect%03d_%s" % (number, answer.title()))))
    # the choice of a head
    pick = Layout("MiiSelect"); P.keep("PICK", pick.draw(end(pick, "appear", "wait"), hidden=("BG", "Arrow", "PageNumber", "TxtName", "MiiPosition", "TxtMiiChange")))
    icon = Layout("MiiIcon"); show = Layout("MiiConfirmIcon")
    for k, (n, frame) in enumerate((("MARIO", 0), ("LUIGI", 4), ("YOSHI", 3), ("TOAD", 2), ("PEACH", 1))):
        for state, more in (("", [("buttonwait", 1000)]), ("_ON", [("buttonselectin", 1000)]), ("_OFF", [("buttonwait", 1000), ("hide", 1)])):
            P.keep("HEAD_%s%s" % (n, state), icon.draw([("buttonappear", 1000)] + more + [("character", frame)], hidden=("MiiIcon",)), **(dict(behind=(1, 1, 1), solid=0.2) if state == "_OFF" else {}))
        P.keep("CALLED_" + n, show.draw(end(show, "buttonappear", "buttonwait"), only=("MiiName",), texts=two("ShaMiiName TxtMiiName", message("System_FileSelect_Icon00%d" % k))))
    print("interface: %d pieces, %d KB" % (len(P.names), sum(r[2] * r[3] for r in P.rows) >> 10)); return P.names, P.bytes(), widths


def labels(pictures):
    """The numbers over the planets"""
    lay = Layout("FileNumber"); drawn = [lay.draw([("appear", 1000), ("wait", 0)], texts={"TxtFileNumber": str(n + 1)}) for n in range(6)]; images = []
    for c in drawn:
        w, h, px, _ = shrunk(c, SMALL, [304 - 38, 228 - 38, 304 + 38, 228 + 38]); images.append([tuple(round(255 * v) for v in px[y * w + x][:3]) if x < w and y < h and px[y * w + x][3] > 0.5 else None for y in range(32) for x in range(32)])
    out = []
    for at, colours in sixteen(pictures, images): l = List(); l.look(None, image(at, 32, 32, SIXTEEN, True, False), colours); l.put(COLOR, 0x7FFF); flat(l, -w / 2, -w / 2, 32, 32); out.append(l.bytes())
    return out


def glint(pictures):
    """A gleam: a small light with four rays"""
    px = [min(1, 1.2 * math.exp(-((x * x + y * y) ** 0.5) / 1.6) + 0.9 * math.exp(-abs(x * y) / 1.2) * max(0, 1 - (x * x + y * y) ** 0.5 / 8) ** 1.5) for y in (k - 7.5 for k in range(16)) for x in (k - 7.5 for k in range(16))]
    l = List(); l.put(TEXIMAGE, image(pictures.add(bytes(round(31 * v) << 3 for v in px)), 16, 16, A5I3, repeat=False)); l.put(PALETTE, pictures.palette([0x7FFF] * 8)); flat(l, -8, -8, 16, 16); return l.bytes()


def write(folder, tool):
    pool = multiprocessing.Pool(1); drawing = pool.apply_async(interface)
    scratch = os.path.join(folder, "menu"); still, _, what = scene(SKY, even={n: v[1] for n, v in skin_pictures().items()})
    list_, place, packed, _ = still_sky(tool, scratch, still); os.remove(scratch + ".sheet"); blocks = ATLAS[0] * ATLAS[1] // 16
    pictures = Pictures(SLOT1 + 2 * blocks, packed[6 * blocks:])
    skins = comet(pictures, what, tool, scratch); groups = sky_lists(list_, place); flats = logo(pictures)
    flats.append(glint(pictures)); low = Pictures(120 << 10, b""); low.colours = pictures.colours; ui, (table, pixels, palette), widths = drawing.get(); heads_ = []
    for k, h in enumerate(HEADS): heads_ += head(low if k in (0, 1) else pictures, os.path.join(os.path.dirname(tool), "reduce"), scratch, *h)
    lists = [("COMET", skins), ("LOGO", flats), ("NUMBER", labels(pictures)), ("HEAD", heads_)]; names, data, spans = [], b"", []
    for name, some in lists: names.append((name, len(spans))); spans += some
    names.append(("SKY", len(spans))); names.append(("SKY_END", len(spans) + len(groups))); spans += [g[2] for g in groups]
    index = b"".join(struct.pack("<2I", sum(len(x) for x in spans[:i]) // 4, len(s) // 4) for i, s in enumerate(spans))
    parts = [("TEXELS", packed[:4 * blocks]), ("BLOCKS", packed[4 * blocks:6 * blocks]), ("PICTURES", bytes(pictures.data)), ("LOW", bytes(low.data)), ("COLOURS", bytes(pictures.colours)), ("LISTS", index), ("COMMANDS", b"".join(spans)),
             ("GROUPS", b"".join(struct.pack("<4i", *(round(v * 4096) for v in (*g[0], g[1]))) for g in groups)),
             ("PIECES", table), ("PIXELS", pixels), ("PALETTE", palette)]
    out, table = b"", []
    for name, d in parts: d += bytes(-len(d) % 32); table.append((len(out), len(d))); out += d
    room = pictures.at + len(pictures.data) - 2 * SLOT1; print("menu: pictures %d KB, %d bytes %s; colours %d; commands %d KB" % (len(pictures.data) >> 10, abs(room), "too many" if room > 0 else "free", len(pictures.colours), sum(map(len, spans)) >> 10))
    print("low: %d of 8192 bytes" % len(low.data))
    if room > 0 or len(low.data) > 8192 or len(pictures.colours) > 16384: sys.exit("menu.py: pictures too large")
    open(os.path.join(folder, "models/menu.bin"), "wb").write(struct.pack("<%dI" % (2 * len(table)), *(v for t in table for v in t)) + bytes(-8 * len(table) % 32) + out)
    text = "// Made by tools/menu.py\nenum { %s, PARTS };\nenum { %s };\n" % (", ".join("PART_" + n for n, _ in parts), ", ".join("LIST_%s = %d" % n for n in names)) + "enum { %s, PIECES };\n" % ", ".join("UI_" + n for n in ui)
    text += "static const signed char GLEAMS[7][2] = {%s};\n" % ", ".join("{%d, %d}" % g for g in logo.gleams)
    text += "".join("static const short WIDE_%s[] = {%s};\n" % (n, ", ".join(map(str, w))) for n, w in widths.items())
    open(os.path.join(folder, "menu_parts.h"), "w").write(text)


if __name__ == "__main__": write(sys.argv[2], sys.argv[3])
