"""Makes a level out of any galaxy on the disc, without a hand-made recipe: finds the models that are ground or scenery, puts
them at their places, reduces their triangles to a budget (reduce.c), bakes their materials into small pictures, takes the
walkable surface from the original collision files, and hands it all to the asset compiler. convert.py then makes the DS
level from that, like for the others. ../galaxies.json lists the levels and what is particular about each.
usage: galaxy.py <project folder> <build folder> <level> [disc folder]     makes <build folder>/<level>/
       galaxy.py <project folder> <build folder> --figures [disc folder]    makes <build folder>/figures/ with the new objects' models
       galaxy.py <project folder> --names                                   the levels in galaxies.json
       galaxy.py <project folder> --report <galaxy> [disc folder]           what a galaxy needs that is not there yet
       galaxy.py <project folder> --sources [disc folder]                   lines for asset_construction/ds/sources.txt"""
import collections, hashlib, json, math, os, struct, subprocess, sys, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import light                                                                                 # noqa: E402
import stages_pool as pool                                                                   # noqa: E402
import textures_gx                                                                           # noqa: E402
from common import Dump, read_pak, u16, u32, yaz0_decompress                                 # noqa: E402
from figures_j3d import material_info                                                        # noqa: E402
from stages_galaxy import AREAS, GRAVITY_KINDS, Arc, Galaxy, GalaxyLines, Names, read_bcsv, scen_mask  # noqa: E402

ORIG = os.path.join("build", "orig", "files")
LIGHT_UNITS, TEXTURE_SHARE = 120.0, 0.35        # what a step from dark to bright, and a shifted picture, count for in units of length
COLLISION_ERROR = 3.0                           # units the walkable surface may move; Mario is about 155 tall
NEAR, FAR = 5000, 900                           # triangles, unless galaxies.json says otherwise
NEAR_PIECE, FAR_PIECE = 1200.0, 4000.0          # separate parts up to this size may be left out
SOLID_MOST, POINTS_MOST = 29000, 32000          # what the asset compiler takes in one level
GRAVITIES = {"gpoint", "gcube", "gplanebox", "gplane", "gplanecyl", "gdisk", "gdisktorus", "gwire", "gsegment"}
QUIET = {"Mario", "GeneralPos", "DemoGroup", "ViewGroupCtrlCube", "LightCtrlCube", "BloomCube", "DepthOfFieldCube", "LensFlareArea",
         "BrightSun", "ScreenBlurCube", "AudioEffectSphere", "ChangeBgmCube", "SoundEmitterCube", "SoundEmitterSphere"}   # nothing to see or to do for these


def settings():
    with open(os.environ.get("GALAXIES") or os.path.join(ROOT, "ds", "galaxies.json")) as f: return json.load(f)


def kinds(root):
    """{name on the disc: (name in the engine, flags)}, collected from the levels with recipes"""
    folder, out = os.path.join(root, "asset_construction", "stages"), {}
    for f in sorted(os.listdir(folder)):
        if f.endswith(".pak"): out.update({k: tuple(v) for k, v in json.loads(read_pak(os.path.join(folder, f))["meta"])["kinds"].items()})
    out.update({k: (v, 0) for k, v in settings()["types"].items()})
    return out


# --- what lies in a galaxy ---------------------------------------------------------------------------------------------
class Shelf:
    """Models by name, whatever the case of their letters on the disc"""
    def __init__(self, disc):
        self.dump, self.known = Dump(disc), {}
        self.names = {f.lower(): f for f in os.listdir(os.path.join(disc, "ObjectData"))}

    def file(self, name): return self.names.get(name.lower() + ".arc")

    def get(self, name):
        if name not in self.known:
            arc = Arc(self.dump.read("ObjectData/" + self.file(name))); files = {}
            for path in arc.files: files[path.rsplit("/", 1)[-1].lower()] = path
            self.known[name] = arc, files
        return self.known[name]


def is_sky(name): return name.endswith("Sky") or "SkyA" in name or name in ("VROrbit", "CelestrialSphere", "SkyUniverse")


def sort_objects(shelf, objects, known, choice):
    """Splits a galaxy's objects into scenery to draw or stand on, skies, and names without a counterpart in the engine"""
    ground, skies, missing = [], [], collections.Counter()
    for o in objects:
        name = o["name"]
        if not o["scenarios"] or name in known or name in QUIET or name in AREAS or name in GRAVITY_KINDS or name.endswith("Zone"): continue
        if name in choice.get("skip", ()): continue
        if not shelf.file(name): missing[name] += 1; continue
        if is_sky(name): skies.append(name); continue
        _, files = shelf.get(name)
        model = name.lower() + ".bdl" in files or name.lower() + ".bmd" in files
        solid = any(f.endswith(".kcl") for f in files)
        moves = any(f.endswith(".bck") for f in files)
        # animated things without a surface to stand on are characters, and need code of their own
        if name in choice.get("still", ()) or (solid and not moves) or (model and not moves and not solid): ground.append(o)
        else: missing[name] += 1
    return ground, skies, missing


# --- materials ---------------------------------------------------------------------------------------------------------
def write_png(path, w, h, px):
    chunk = lambda kind, b: struct.pack(">I", len(b)) + kind + b + struct.pack(">I", zlib.crc32(kind + b))
    rows = b"".join(b"\0" + bytes(v for p in px[y * w:(y + 1) * w] for v in p) for y in range(h))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


class Surface(light.Material):
    """All of a material that goes into its picture: textures, how they are laid, and the stages that mix them"""
    def __init__(self, data, model, index, info, textures):
        mat, _ = model.sec["MAT3"]; at = mat + u32(data, mat + 0x0C) + u16(data, mat + u32(data, mat + 0x10) + index * 2) * 0x14C
        super().__init__(data, mat, at)
        table = lambda k: mat + u32(data, mat + 0x0C + k * 4)
        self.info, self.maps, self.orders, self.gens, self.srts = info, [], [], [], []
        for k in range(8):
            t = u16(data, at + 0x84 + 2 * k); self.maps.append(None if t == 0xFFFF else textures[u16(data, table(15) + 2 * t)])
            g = u16(data, at + 0x28 + 2 * k); self.gens.append(None if g == 0xFFFF else tuple(data[table(11) + 4 * g:table(11) + 4 * g + 3]))
        for k in range(10):
            t = u16(data, at + 0x48 + 2 * k)
            q = table(13) + t * 0x64
            self.srts.append(None if t == 0xFFFF else (struct.unpack_from(">2f", data, q + 4), struct.unpack_from(">2f", data, q + 0x10),
                                                       struct.unpack_from(">h", data, q + 0x18)[0] * math.pi / 32768, struct.unpack_from(">2f", data, q + 0x1C)))
        for s in range(len(self.stages)):
            o = u16(data, at + 0xBC + 2 * s); self.orders.append(None if o == 0xFFFF else tuple(data[table(16) + 4 * o:table(16) + 4 * o + 2]))
        # the picture follows the first texture that is laid by coordinates of the model
        self.first = next(((c, m) for c, m in filter(None, self.orders) if c < 8 and m < 8 and self.maps[m] and self.source(c) is not None), None)

    def source(self, coord):
        g = self.gens[coord]; return g[1] - 4 if g and 4 <= g[1] <= 11 else None

    def lay(self, coord, u, v):
        g = self.gens[coord]; m = self.srts[(g[2] - 30) // 3] if 30 <= g[2] < 60 else None
        if not m: return u, v
        (cx, cy), (sx, sy), turn, (tx, ty) = m; c, s = math.cos(turn), math.sin(turn)
        return sx * (c * (u - cx) - s * (v - cy)) + cx + tx, sy * (s * (u - cx) + c * (v - cy)) + cy + ty

    def mix(self, samples, paint):
        out = []
        for k in range(3):
            regs = [0.0] + [r[k] for r in self.regs]
            for (sel, (op, bias, scale, clamp, to), select), (tex, alpha) in zip(self.stages, samples):
                src = [regs[0], 0, regs[1], 0, regs[2], 0, regs[3], 0, tex[k], alpha, paint[k], 1.0, 1.0, 0.5, self.konst(select)[k], 0.0]
                a, b, c = (min(max(src[s & 15], 0.0), 1.0) for s in sel[:3]); d = src[sel[3] & 15]
                v = (1 - c) * a + c * b
                v = ((d - v if op == 1 else d + v) + light.BIAS[bias & 3]) * light.SCALE[scale & 3]
                regs[to & 3] = min(max(v, 0.0), 1.0) if clamp else v
            out.append(min(max(regs[0], 0.0), 1.0))
        return out

    def picture(self, paint):
        """32x32 of (r, g, b, a), top row first, with the average paint already in it"""
        coord, main = self.first if self.first else (None, None); tex = self.maps[main] if self.first else None; out = []
        twice = [2 if tex and tex.wrap[k] == 2 else 1 for k in (0, 1)]            # mirrored: the picture holds both halves
        for y in range(32):
            for x in range(32):
                u, v = (x + 0.5) / 32 * twice[0], (y + 0.5) / 32 * twice[1]; samples, hole = [], 255
                for order in self.orders:
                    t = self.maps[order[1]] if order and order[1] < 8 else None
                    if not t: samples.append(((1.0, 1.0, 1.0), 1.0)); continue
                    if order[0] == coord: s = t.average(u, v, twice[0] / 32, twice[1] / 32)
                    elif order[0] < 8 and coord is not None and self.source(order[0]) == self.source(coord):      # same coordinates, laid at another size
                        a, b = self.scale(order[0]), self.scale(coord); s = t.average(u * a[0] / b[0], v * a[1] / b[1], twice[0] / 32 * a[0] / b[0], twice[1] / 32 * a[1] / b[1])
                    else: s = t.whole()
                    samples.append((s[:3], s[3]))
                if tex and self.info["alpha_mode"] != "OPAQUE": hole = 255 if tex.average(u, v, twice[0] / 32, twice[1] / 32)[3] >= 0.5 else 0
                out.append((*(round(255 * c) for c in self.mix(samples, paint)), hole))
        return out

    def scale(self, coord):
        g = self.gens[coord]; m = self.srts[(g[2] - 30) // 3] if 30 <= g[2] < 60 else None
        return [abs(s) or 1.0 for s in m[1]] if m else [1.0, 1.0]


class Texture:
    def __init__(self, data, header):
        self.wrap = data[header + 6], data[header + 7]; self.levels, self.all = textures_gx.bti_levels(data, header, False), None

    def at(self, x, y):
        w, h, px = self.levels[0]; place = []
        for v, n, how in ((x, w, self.wrap[0]), (y, h, self.wrap[1])):
            if how == 0: v = min(max(v, 0), n - 1)
            else: v = v % (2 * n) if how == 2 else v % n; v = 2 * n - 1 - v if v >= n else v
            place.append(v)
        i = 4 * (place[1] * w + place[0]); return px[i:i + 4]

    def average(self, u, v, du, dv):
        w, h, _ = self.levels[0]; nx, ny = max(1, min(8, round(abs(du) * w))), max(1, min(8, round(abs(dv) * h)))
        found = [self.at(math.floor((u + du * ((i + 0.5) / nx - 0.5)) * w), math.floor((v + dv * ((j + 0.5) / ny - 0.5)) * h)) for j in range(ny) for i in range(nx)]
        solid = [p for p in found if p[3] > 127] or found
        return [sum(p[k] for p in solid) / len(solid) / 255 for k in range(3)] + [sum(p[3] for p in found) / len(found) / 255]

    def whole(self):
        if not self.all: self.all = self.average(0.5, 0.5, 1, 1)
        return self.all


# --- geometry ----------------------------------------------------------------------------------------------------------
def at(m, p): return tuple(m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2] + m[i][3] for i in range(3))
def cross(a, b, c):
    x, y = [q - p for p, q in zip(a, b)], [q - p for p, q in zip(a, c)]
    return x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]
def thin(points, least):
    return size(cross(*([math.floor(x + 0.5) for x in p] for p in points))) < least * max(math.dist(points[k], points[k - 1]) for k in range(3))
def size(v): return math.sqrt(sum(x * x for x in v))


class Level:
    """The drawn and the solid triangles of a galaxy, in the world of the original"""
    def __init__(self, disc, galaxy, known, choice):
        self.shelf, self.choice = Shelf(disc), choice
        self.source = Galaxy(self.shelf.dump, galaxy); self.data = self.source.build()
        self.ground, self.skies, self.missing = sort_objects(self.shelf, self.data["objects"], known, choice)
        self.every = scen_mask([s["no"] for s in self.data["scenarios"]])
        self.surfaces, self.drawn, self.solid, self.models, self.tables = [], [], [], {}, {}

    def missions(self, o): m = scen_mask(o["scenarios"]); return 0 if m == self.every else m

    def load(self):
        for o in self.ground:
            place = pool.placement_world(o, self.data["zone_placements"])
            for tri, s in self.model(o["name"]):
                self.drawn.append(([at(place, p) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, self.missions(o)))
            for tri, attributes in self.collision(o["name"]): self.solid.append(([at(place, p) for p in tri], attributes, self.missions(o)))

    def model(self, name):
        """[((point, texture coordinates, paint) * 3, number of the surface)], clockwise as the original has them"""
        if name in self.models: return self.models[name]
        out = self.models[name] = []; arc, files = self.shelf.get(name)
        path = files.get(name.lower() + ".bdl") or files.get(name.lower() + ".bmd")
        if not path: return out
        data = arc.get(path); model = pool.Model(data)
        if "MAT3" not in model.sec: return out
        textures = [Texture(data, h) for h in textures_gx.j3d_texture_headers(data)]
        surfaces = [Surface(data, model, i, info, textures) for i, info in enumerate(material_info(data))]
        vtx, _ = model.sec["VTX1"]; p = vtx + u32(data, vtx + 8); paint = u32(data, vtx + 0x0C + 3 * 4); form = None
        while u32(data, p) != 0xFF:
            if u32(data, p) == 11: form = u32(data, p + 8)
            p += 16
        numbers = {}
        for shape in model.shapes:
            if shape["material"] is None: continue
            surface = surfaces[shape["material"]]
            if shape["material"] not in numbers:
                numbers[shape["material"]] = len(self.surfaces); self.surfaces.append(["%s_%d" % (name.lower(), shape["material"]), surface])
            src = surface.source(surface.first[0]) if surface.first else None; array = model.arrays.get(13 + src) if src is not None else None
            corners = []
            for drw, att in shape["verts"]:
                if 9 not in att: corners.append(None); continue
                uv = surface.lay(surface.first[0], *array[att[13 + src]][:2]) if array and 13 + src in att else (0.0, 0.0)
                if array: uv = [x / (2 if surface.maps[surface.first[1]].wrap[k] == 2 else 1) for k, x in enumerate(uv)]
                c = vtx + paint + 4 * att[11] if paint and form == 5 and 11 in att and surface.painted else None
                corners.append((model.position(drw, att[9]), (uv[0], 1 - uv[1]), tuple(data[c:c + 3]) if c else None))
            for t in shape["tris"]:
                if all(corners[v] for v in t): out.append(([corners[v] for v in t], numbers[shape["material"]]))
        return out

    def collision(self, name):
        """[(three points clockwise, (floor, wall, camera passes))]"""
        if name in self.tables: return self.tables[name]
        out = self.tables[name] = []; arc, files = self.shelf.get(name)
        stem = self.choice.get("collision", {}).get(name, name.lower())
        path = files.get(stem + ".kcl") or next((files[f] for f in sorted(files) if f.endswith(".kcl")), None)
        if not path: return out
        data = arc.get(path); rows = arc.get(path[:-4] + ".pa"); rows = read_bcsv(rows, Names()) if rows else []
        points, normals, prisms, octree = struct.unpack_from(">4I", data, 0)
        vec = lambda base, i: struct.unpack_from(">3f", data, base + 12 * i)
        for i in range((octree - prisms - 16) // 16):
            height, p, n, a, b, c, kind = struct.unpack_from(">f6H", data, prisms + 16 + 16 * i)
            p, n, a, b, c = vec(points, p), vec(normals, n), vec(normals, a), vec(normals, b), vec(normals, c); corners = [p]
            for one, two in ((b, n), (n, a)):
                d = (one[1] * two[2] - one[2] * two[1], one[2] * two[0] - one[0] * two[2], one[0] * two[1] - one[1] * two[0]); s = sum(x * y for x, y in zip(d, c))
                if abs(s) < 1e-6: break
                corners.append(tuple(x + y * height / s for x, y in zip(p, d)))
            if len(corners) < 3: continue
            if sum(x * y for x, y in zip(cross(*corners), n)) > 0: corners[1], corners[2] = corners[2], corners[1]
            r = rows[kind] if kind < len(rows) else {}
            out.append((corners, (r.get("Floor_code") or 0, r.get("Wall_code") or 0, r.get("Camera_through") or 0)))
        return out

    def bake(self):
        """Gives every surface its average paint, its picture, and the length of one repeat of it"""
        paint, area = [[0.0] * 4 for _ in self.surfaces], [[0.0, 0.0] for _ in self.surfaces]
        for points, uvs, colours, s, _ in self.drawn:
            a = size(cross(*points)) / 2; (u0, v0), (u1, v1), (u2, v2) = uvs
            area[s][0] += a; area[s][1] += abs((u1 - u0) * (v2 - v0) - (u2 - u0) * (v1 - v0)) / 2
            for c in colours:
                if c: paint[s] = [x + y * a for x, y in zip(paint[s], (*(v / 255 for v in c), 1.0))]
        pictures = {}
        for entry, p, (a, b) in zip(self.surfaces, paint, area):
            surface = entry[1]; mean = [v / p[3] for v in p[:3]] if p[3] else [1.0] * 3
            px = surface.picture(mean); name = pictures.setdefault(tuple(px), entry[0])
            entry += [name, px, min(max(math.sqrt(a / b), 50.0), 20000.0) if b > 1e-9 else 1000.0]


# --- reduction ---------------------------------------------------------------------------------------------------------
def reduce(tool, scratch, triangles, wanted, error=0.0, piece=0.0):
    """triangles: ([(x, y, z, u, v, r, g, b)] * 3, number of the material). piece: separate parts up to this size may go altogether"""
    pack = struct.Struct("<24fi")
    with open(scratch + ".in", "wb") as f:
        f.write(struct.pack("<4i4f", len(triangles), wanted, 0, 0, error, piece, 0, 0)); f.write(b"".join(pack.pack(*c[0], *c[1], *c[2], m) for c, m in triangles))
    said = subprocess.check_output([tool, scratch + ".in", scratch + ".out"]).decode().strip()
    with open(scratch + ".out", "rb") as f: b = f.read()
    os.remove(scratch + ".in"); os.remove(scratch + ".out")
    return [((v[0:8], v[8:16], v[16:24]), v[24]) for v in pack.iter_unpack(b[4:])], said


def drawn_triangles(level):
    out = []
    for points, uvs, colours, s, missions in level.drawn:
        surface, repeat = level.surfaces[s][1], level.surfaces[s][4] * TEXTURE_SHARE; corners = []
        for p, uv, c in zip(points, uvs, colours):
            lit = surface.light(c) if c else None
            corners.append((*p, uv[0] * repeat, uv[1] * repeat, *(v * LIGHT_UNITS for v in lit or (1, 1, 1))))
        out.append((corners, s << 8 | missions))
    return out


class ObjFile:
    def __init__(self, name, scale=0.001): self.name, self.scale, self.lines, self.v, self.vt, self.material = name, scale, ["mtllib %s.mtl" % name], {}, {}, None

    def number(self, table, kind, values):
        if values not in table: table[values] = len(table) + 1; self.lines.append(kind + " " + " ".join("%.6f" % v for v in values))
        return table[values]

    def face(self, material, points, uvs=None):
        p = [self.number(self.v, "v", tuple(round(x * self.scale, 6) for x in q)) for q in points]
        if len(set(p)) < 3 or self.scale == 0.001 and thin(points, 1.5 if uvs else 0.9): return False       # nothing left in whole units
        t = [self.number(self.vt, "vt", tuple(round(x, 5) for x in q)) for q in uvs or [(0.0, 0.0)] * 3]
        if material != self.material: self.lines.append("usemtl " + material); self.material = material
        self.lines.append("f " + " ".join("%d/%d" % c for c in zip(p, t))); return True

    def save(self, folder, materials):
        with open(os.path.join(folder, self.name + ".obj"), "w", newline="\n") as f: f.write("\n".join(self.lines) + "\n")
        with open(os.path.join(folder, self.name + ".mtl"), "w", newline="\n") as f:
            for m, picture in materials.items(): f.write("newmtl %s\n\tmap_Kd %s.png\n" % (m, picture))


def solid_material(floor, wall, through, missions):
    """The engine reads these words; the numbers are the original's floor and wall codes"""
    words = ["invisible"] + ["scen=%02x" % missions] * bool(missions) + ["floor_code=%d" % floor, "wall_code=%d" % wall]
    if floor in (1, 25, 31): words.append("death")
    if floor in (2, 19): words.append("slip")
    if floor in (5, 33): words.append("ice")
    if floor in (20, 21, 22, 23): words.append("water")
    if wall in (3, 8): words.append("nograb")
    if through: words.append("nocamera")
    return "solid_%d_%d_%d_%x:%s" % (floor, wall, through, missions, ",".join(words))


def report(level):
    count = collections.Counter(o["name"] for o in level.ground)
    for name, n in sorted(count.items()):
        t, c = len(level.model(name)), len(level.collision(name)); switched = any(o["switches"] for o in level.ground if o["name"] == name)
        print("  %-30s x%-3d %5d triangles, %4d solid%s%s" % (name, n, t, c, ", has switches" if switched else "",
              ", moves in the original" if any(o.get("rail") is not None for o in level.ground if o["name"] == name) else ""))
    print("  skies: %s" % (", ".join(sorted(set(level.skies))) or "none"))
    print("  not in the engine: %s" % (", ".join("%s x%d" % x for x in sorted(level.missing.items())) or "nothing"))


def build(root, out, name, disc):
    choice = settings()["levels"][name]; folder = os.path.join(out, name, "assets", "stages", name); os.makedirs(folder, exist_ok=True)
    known = kinds(root); level = Level(disc, choice["galaxy"], known, choice); level.load(); level.bake()
    print("%s (%s): %d triangles to draw, %d solid" % (name, choice["galaxy"], len(level.drawn), len(level.solid))); report(level)
    tool, scratch = os.path.join(root, "ds", "build", "reduce"), os.path.join(out, name, "reduce")
    near, said = reduce(tool, scratch, drawn_triangles(level), choice.get("near", NEAR), choice.get("error", 0.0), NEAR_PIECE); print("  near:", said)
    far, said = reduce(tool, scratch, near, choice.get("far", FAR), 0.0, FAR_PIECE); print("  far:", said)

    def visible(obj, faces, materials):
        for corners, m in faces:
            s, missions = m >> 8, m & 255; _, surface, picture, _, repeat = level.surfaces[s]; repeat *= TEXTURE_SHARE
            words = ["unsolid"] + ["scen=%02x" % missions] * bool(missions) + ["unlit"] * (not surface.painted)
            material = "%s:%s" % (level.surfaces[s][0], ",".join(words)); materials[material] = picture
            obj.face(material, [c[:3] for c in corners], [(c[3] / repeat, c[4] / repeat) for c in corners])

    obj, materials = ObjFile(name), {}; visible(obj, near, materials)
    codes, solid = {}, []
    for points, attributes, missions in level.solid: solid.append(([(*p, 0, 0, 0, 0, 0) for p in points], codes.setdefault((*attributes, missions), len(codes))))
    if solid:
        points = lambda triangles: len({tuple(round(v) for v in c[:3]) for corners, _ in triangles for c in corners}); drawn, error = points(near), COLLISION_ERROR
        while True:
            fewer, said = reduce(tool, scratch, solid, 0, error)
            if len(fewer) <= SOLID_MOST and drawn + points(fewer) <= POINTS_MOST or error > 100: break
            error *= 1.6
        solid = fewer; print("  solid:", said); back = {v: k for k, v in codes.items()}
        obj.v = {}; first = len(obj.lines); shift = sum(line.startswith("v ") for line in obj.lines)       # edges of the solid surface are looked at on their own
        own = ObjFile(name)
        for corners, m in solid: own.face(solid_material(*back[m]), [c[:3] for c in corners])
        for line in own.lines[1:]:
            if line.startswith("f "): line = "f " + " ".join("%d" % (int(c.split("/")[0]) + shift) for c in line.split()[1:])
            if not line.startswith("vt "): obj.lines.append(line)
    obj.save(folder, materials)
    if len(far) < len(near) * 0.8: obj, materials = ObjFile(name + "_far"), {}; visible(obj, far, materials); obj.save(folder, materials); has_far = True
    else: has_far = False
    for _, _, picture, px, _ in level.surfaces: write_png(os.path.join(folder, picture + ".png"), 32, 32, px)

    lines = GalaxyLines(level.data, level.source, known).build(); odd = [line.split()[1] for line in lines if line.startswith("gravity ") and line.split()[1] not in GRAVITIES]
    if odd: print("  gravity the engine does not know, left out: " + ", ".join("%s x%d" % g for g in sorted(collections.Counter(odd).items())))
    lines = [line for line in lines if not (line.startswith("gravity ") and line.split()[1] in odd or line.startswith("part "))]     # parts belong to the recipes
    with open(os.path.join(folder, name + ".galaxy"), "w", newline="\n") as f: f.write("\n".join(lines) + "\n")
    with open(os.path.join(folder, name + ".stage"), "w", newline="\n") as f: f.write("\n".join(choice.get("extra", [])) + "\n")
    with open(os.path.join(out, name, "light.bin"), "wb") as f:                                    # for convert.py
        number = {}
        for points, _, colours, s, _ in level.drawn:
            surface = level.surfaces[s][1]
            if not all(colours): continue
            picture = level.surfaces[s][2]; f.write(struct.pack("<18f32s", *(v for p in points for v in p), *(v for c in colours for v in surface.light(c)), picture.encode()[:32]))

    copy(os.path.join(root, "build", "constructed", "assets", "stages", choice.get("sky", "goodegg"), "sky.png"), os.path.join(folder, "sky.png"))
    lines = ["stage " + name] + ["  far %s_far.obj" % name] * has_far + ["  " + line for line in choice.get("stage", [])] + ["end"]
    main = compile_assets(root, os.path.join(out, name), lines); tracks = [line.split()[1] for line in main if line.startswith("music ")]
    path = os.path.join(out, name, "bin", "stage_%s.bin" % name); b = bytearray(open(path, "rb").read())
    b[150] = tracks.index(choice["music"]); open(path, "wb").write(b)                                # the header's number of the music


def copy(a, b):
    with open(a, "rb") as f, open(b, "wb") as g: g.write(f.read())


def compile_assets(root, folder, lines):
    """Runs the asset compiler over <folder>/assets with the project's palette and object types. Returns the project's assets.cfg"""
    made, assets, binaries = os.path.join(root, "build", "constructed", "assets"), os.path.join(folder, "assets"), os.path.join(folder, "bin")
    os.makedirs(assets, exist_ok=True); os.makedirs(binaries, exist_ok=True)
    for f in ("palette.rgba", "shadow.png"): copy(os.path.join(made, f), os.path.join(assets, f))
    with open(os.path.join(made, "assets.cfg")) as f: main = f.read().splitlines()
    types = [line for line in main if line.startswith("object_types")]; known = set(" ".join(types).split())
    more = [t for t in dict.fromkeys(settings()["types"].values()) if t not in known]
    with open(os.path.join(assets, "assets.cfg"), "w", newline="\n") as f: f.write("\n".join(types + ["object_types " + t for t in more] + lines) + "\n")
    said = subprocess.check_output([os.path.join(root, "build", "tools", "asset_compiler"), assets, binaries]).decode()
    print("\n".join("  " + line.strip() for line in said.splitlines() if "samples" not in line)); return main


class Figures(Level):
    """Models without a level around them"""
    def __init__(self, disc):
        self.shelf, self.choice, self.models = Shelf(disc), {}, {}


def build_figures(root, out, disc):
    base, lines, shelf = os.path.join(out, "figures"), [], Figures(disc)
    for name, what in settings()["figures"].items():
        folder = os.path.join(base, "assets", "figures", name); os.makedirs(folder, exist_ok=True)
        shelf.surfaces, shelf.drawn, shelf.models = [], [], {}
        for tri, s in shelf.model(what["model"]): shelf.drawn.append(([p for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, 0))
        shelf.bake(); faces, said = reduce(os.path.join(root, "ds", "build", "reduce"), os.path.join(base, "reduce"), drawn_triangles(shelf), what.get("triangles", 100)); print("%s: %s" % (name, said))
        if "constant" in what:                                                      # the colour that a .brk animation gives it
            for entry in shelf.surfaces: entry[1].consts[0] = [v / 255 for v in what["constant"]]; del entry[2:]
            shelf.bake()
        obj, materials = ObjFile(name, 0.004 * what.get("scale", 1.0)), {}
        for corners, m in faces:
            entry = shelf.surfaces[m >> 8]; repeat = entry[4] * TEXTURE_SHARE; materials[entry[0]] = entry[2]
            obj.face(entry[0], [c[:3] for c in corners], [(c[3] / repeat, c[4] / repeat) for c in corners])
        obj.save(folder, materials)
        for entry in shelf.surfaces: write_png(os.path.join(folder, entry[2] + ".png"), 32, 32, entry[3])
        lines += ["figure %s %s.obj 0.2 0.4" % (name, name), "end"]
    compile_assets(root, base, lines)


def main():
    root = sys.argv[1]
    if sys.argv[2] == "--names": print(" ".join(settings()["levels"])); return
    if sys.argv[2] == "--report":
        choice = next((c for c in settings()["levels"].values() if c["galaxy"] == sys.argv[3]), {})
        level = Level(sys.argv[4] if len(sys.argv) > 4 else os.path.join(root, ORIG), sys.argv[3], kinds(root), choice); print(sys.argv[3]); report(level)
    elif sys.argv[2] == "--sources":
        disc = sys.argv[3] if len(sys.argv) > 3 else os.path.join(root, ORIG); wanted = set()
        for choice in settings()["levels"].values():
            level = Level(disc, choice["galaxy"], kinds(root), choice); g = choice["galaxy"]
            wanted |= {"StageData/%s/%sScenario.arc" % (g, g)} | {"StageData/%s.arc" % z for z in level.data["zone_list"]}
            wanted |= {"ObjectData/" + level.shelf.file(o["name"]) for o in level.ground}
        wanted |= {"ObjectData/%s.arc" % f["model"] for f in settings()["figures"].values()}
        for path in sorted(wanted):
            full = os.path.join(disc, path)
            if os.path.exists(full): print("%s  %s" % (hashlib.sha256(open(full, "rb").read()).hexdigest(), path))
    else:
        disc = sys.argv[4] if len(sys.argv) > 4 else os.path.join(root, ORIG)
        if sys.argv[3] == "--figures": build_figures(root, sys.argv[2], disc)
        else: build(root, sys.argv[2], sys.argv[3], disc)


if __name__ == "__main__": main()
