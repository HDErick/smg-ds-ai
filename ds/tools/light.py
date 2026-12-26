"""The painted light of the original models, for the corners of the levels' simpler triangles (convert.py).
Super Mario Galaxy multiplies its ground textures with a colour kept at every corner of the models: shadows, dark corners
and bright edges painted by the artists. The materials say how that colour is used; this evaluates them for a texture
of medium brightness."""
import array, json, os, struct, subprocess, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
from common import Dump, read_pak, u16, u32                                                  # noqa: E402
from stages_galaxy import Arc, Galaxy                                                        # noqa: E402
from stages_math import rot_matrix                                                           # noqa: E402
import stages_pool                                                                           # noqa: E402

BIAS, SCALE = (0.0, 0.5, -0.5, 0.0), (1.0, 2.0, 4.0, 0.5)


class Material:
    """The colour part of a material's texture stages"""
    def __init__(self, b, o, at):
        table = lambda k: o + u32(b, o + 0x0C + k * 4)
        pick = lambda k, field, size: table(k) + u16(b, field) * size if u16(b, field) != 0xFFFF else None
        regs = [pick(17, at + 0xDC + 2 * k, 8) for k in range(3)]
        self.regs = [[v / 255 for v in struct.unpack_from(">3h", b, r)] if r else [0.0] * 3 for r in regs]
        consts = [pick(18, at + 0x94 + 2 * k, 4) for k in range(4)]
        self.consts = [[v / 255 for v in b[c:c + 3]] if c else [1.0] * 3 for c in consts]
        self.stages = []
        for s in range(b[table(19) + b[at + 4]]):
            q = pick(20, at + 0xE4 + 2 * s, 20)
            if q: self.stages.append((tuple(b[q + 1:q + 5]), tuple(b[q + 5:q + 10]), b[at + 0x9C + s]))
        lights = pick(7, at + 0x0C, 8)
        self.painted = bool(lights) and b[lights + 1] == 1
        self.known = {}

    def konst(self, select):
        if select < 8: return [1 - select / 8] * 3
        return self.consts[select - 12] if 12 <= select < 16 else [1.0] * 3

    def light(self, paint):
        if not self.painted: return None
        if paint not in self.known: self.known[paint] = tuple(self.channel(k, paint[k] / 255) for k in range(3))
        return self.known[paint]

    def channel(self, k, paint):
        regs = [0.0] + [r[k] for r in self.regs]                # what the stage before left, and three constants
        for (sel, (op, bias, scale, clamp, to), select) in self.stages:
            src = [regs[0], 0, regs[1], 0, regs[2], 0, regs[3], 0, 0.5, 0.5, paint, 1.0, 1.0, 0.5, self.konst(select)[k], 0.0]
            a, b, c = (min(max(src[s & 15], 0.0), 1.0) for s in sel[:3]); d = src[sel[3] & 15]
            v = (1 - c) * a + c * b
            v = ((d - v if op == 1 else d + v) + BIAS[bias & 3]) * SCALE[scale & 3]
            regs[to & 3] = min(max(v, 0.0), 1.0) if clamp else v
        return max(regs[0], 0.0)


def painted_parts(data):
    """[(positions, texture name, lights)] * 3 corners of every triangle of a model, in its own space"""
    model = stages_pool.Model(data); o, size = model.sec["VTX1"]
    if "MAT3" not in model.sec: return
    paint = u32(data, o + 0x0C + 3 * 4)
    p = o + u32(data, o + 8); form = None
    while u32(data, p) != 0xFF:
        if u32(data, p) == 11: form = u32(data, p + 8)
        p += 16
    if not paint or form != 5: return
    mat, _ = model.sec["MAT3"]; init, remap = mat + u32(data, mat + 0x0C), mat + u32(data, mat + 0x10)
    materials = [Material(data, mat, init + u16(data, remap + i * 2) * 0x14C) for i in range(u16(data, mat + 8))]
    for shape in model.shapes:
        mi = shape["material"]
        if mi is None or not materials[mi].painted: continue
        name = model.materials[mi]["texture"] or ""
        spots = []
        for drw, att in shape["verts"]:
            if 9 not in att or 11 not in att: spots.append(None); continue
            at = o + paint + 4 * att[11]
            spots.append((model.position(drw, att[9]), materials[mi].light(tuple(data[at:at + 3]))))
        for tri in shape["tris"]:
            if all(spots[v] for v in tri): yield [spots[v] for v in tri], name


def sources(stage):
    """All painted triangles of a level's models at their places: (three points, three lights, texture name)"""
    dump = Dump(os.path.join(ROOT, "build", "orig", "files"))
    meta = json.loads(read_pak(os.path.join(ROOT, "asset_construction", "stages", stage + ".pak"))["meta"].decode())
    objects = Galaxy(dump, meta["galaxy"]).build()["objects"]
    models, out = {}, []
    for name, index, kinds in meta["sources"]:
        if name not in models:
            models[name] = []
            try: arc = Arc(dump.read("ObjectData/%s.arc" % name))
            except OSError: continue
            if not any(path.lower().endswith(".kcl") for path in arc.files): continue      # nothing to stand on: no ground
            for path in arc.files:
                if path.lower().endswith((".bdl", ".bmd")): models[name] += painted_parts(arc.get(path))
        w = objects[index]["world"]; r, s, t = rot_matrix(w["rot"]), w["scale"], w["pos"]
        place = lambda p: tuple(sum(r[i][k] * s[k] * p[k] for k in range(3)) + t[i] for i in range(3))
        out += [([place(p) for p, _ in spots], [c for _, c in spots], texture) for spots, texture in models[name]]
    return out


def stored(path):
    """The same, as galaxy.py wrote it"""
    with open(path, "rb") as f: rows = struct.iter_unpack("<18f32s", f.read())
    return [([r[0:3], r[3:6], r[6:9]], [r[9:12], r[12:15], r[15:18]], r[18].rstrip(b"\0").decode()) for r in rows]


def fit(tool, scratch, source, faces, classes, reach):
    """faces: (three points, three classes, texture name). Returns the light of each class as (r, g, b, weight), how far
    the original surface lies above the middle of each side of the faces, and the light missing there as (sum, weight)."""
    names = {}
    number = lambda n: names.setdefault(n, len(names))
    data = bytearray(struct.pack("<4i", len(source), classes, len(faces), reach))
    for p, c, name in source: data += struct.pack("<18fi", *p[0], *p[1], *p[2], *c[0], *c[1], *c[2], number(name))
    for p, c, name in faces: data += struct.pack("<9f4i", *p[0], *p[1], *p[2], *c, number(name))
    with open(scratch + ".in", "wb") as f: f.write(data)
    subprocess.check_call([tool, scratch + ".in", scratch + ".out"])
    a = array.array("f"); a.frombytes(open(scratch + ".out", "rb").read())
    os.remove(scratch + ".in"); os.remove(scratch + ".out")
    at = classes * 4; end = at + 3 * len(faces)
    return ([tuple(a[i:i + 4]) for i in range(0, at, 4)], [tuple(a[i:i + 3]) for i in range(at, end, 3)],
            [tuple(zip(a[i:i + 6:2], a[i + 1:i + 6:2])) for i in range(end, len(a), 6)])
