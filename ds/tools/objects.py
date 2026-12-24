"""Makes rounder versions of the game's objects and enemies from the original models on the disc.
usage: objects.py <smg-gba folder> <output folder> <galaxy.gba> <symbols from nm> [names]

Every figure of the game was cut down from an original model. Here the edges of the game's figure are split where the
original bulges most, and the new points are moved onto the original's surface. All else stays: the texture runs on
through the new points, and they are weighted sums of the figure's own points, so every animation keeps working.
Writes objects.s: the models for the cartridge window, and a table that says which figure each one stands for."""
import json, math, multiprocessing, os, struct, sys, time

ARGS = sys.argv[1:]
import hires as H
from hires import sub, dot, cross, unit
import figures as F
from common import read_pak

GBA, OUT, ROM, SYMBOLS = ARGS[:4]
ONLY = ARGS[4:]
# bushes with holes between their leaves, levels in miniature, pieces of the ground, and what the game makes anew each frame
SKIP = ("earthenpipe screwswitch cutbush flower flowerblue plant planttop trapeze waterpressure astrodomedemoastrogalaxy miniaturegalaxyunknownkoopa minieggstargalaxy "
        "minihatenagalaxy minihoneybeekingdomgalaxy").split()
PIECES = ("_part", "climbingwall_c", "phantomfloater", "mariolauncherj", "shutterdoorej", "polesquare", "oceanfloater", "ffmountain")
MORE, MOST = 1.8, 400         # triangles: times the figure's, and at most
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


def make(cfg):
    name = cfg["name"]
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
    if len(mesh_now) < 1.12 * count: return name, "already as round as the original (%d for %d, original %d)" % (len(mesh_now), count, original)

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
            else: return name, "does not follow the animation (%.1f%%)" % (100 * off)
            links[i] = l; errors.append(off)
        errors.sort(); error = ", follows within %.1f%%, worst %.1f%%, %d only halfway" % (100 * errors[len(errors) // 2], 100 * errors[-1], flat)
    groups = {}
    for p, uv, tex, alpha in mesh_now.values():
        groups.setdefault((tex, alpha), []).append(tuple((x, 0x7FFF, (round(u[0]) & 0xFFFF) | (round(u[1]) & 0xFFFF) << 16) for x, u in zip(p, uv)))
    if len(pos) > 480 or len(points) > 256 and sources: return name, "too many points"
    if sources: body = b"".join(struct.pack("<%dI" % H.LINKS, *((w & 0xFFFF) << 16 | i * 8 for i, w in links[p] + [(0, 0)] * (H.LINKS - len(links[p])))) for p in range(len(pos)))
    else: body = b"".join(struct.pack("<4h", *(round(x) for x in p), 0) for p in pos)
    table, data = b"", b""
    for (tex, alpha), t in sorted(groups.items()):
        runs = H.strips(t); table += struct.pack("<4H", tex, alpha, len(runs), 0)
        for s in runs:
            data += struct.pack("<I", len(s)) + b"".join(struct.pack("<HHI", p * 8, colour, uv) for p, colour, uv in s)
    return name, "%d triangles for %d (original %d), %d points%s" % (len(mesh_now), count, original, len(pos), error), \
        struct.pack("<I4H", 12 + len(body) + len(table) + len(data), len(pos), sources, len(groups), len(mesh_now)) + body + table + data


def attempt(cfg):
    t = time.time()
    try: r = make(cfg)
    except Exception as e: r = (cfg["name"], "failed: %s %s line %d" % (type(e).__name__, e, e.__traceback__.tb_next.tb_lineno if e.__traceback__.tb_next else 0))
    return r + (None,) * (3 - len(r)) + (time.time() - t,)


if __name__ == "__main__":
    index = json.loads(read_pak(os.path.join(GBA, "asset_construction/figures/figures.pak"))["index.json"])
    jobs = [c for c in index if (c["name"] in ONLY if ONLY else c["name"] not in SKIP and not any(p in c["name"] for p in PIECES))]
    jobs.sort(key=lambda c: -len(c.get("keys") or []))
    with multiprocessing.Pool(max(1, min(8, (os.cpu_count() or 2) - 2))) as pool: done = sorted(pool.imap_unordered(attempt, jobs))
    made = [d for d in done if d[2]]
    with open(os.path.join(OUT, "objects.txt"), "w") as f:
        for name, what, blob, t in done: f.write("%s %s: %s [%d s]\n" % ("+" if blob else "-", name, what, t))
    with open(os.path.join(OUT, "objects.bin"), "wb") as f:
        at = {}
        for name, _, blob, _ in made: at[name] = f.tell(); f.write(blob)
    with open(os.path.join(OUT, "objects.s"), "w") as f:
        f.write('    .section .rodata.assets.objects, "a"\n    .balign 4\nobjects:\n    .incbin "objects.bin"\n'
                '    .section .rodata.object_table, "a"\n    .balign 4\n    .global object_table, object_table_n\nobject_table_n: .word %d\nobject_table:\n' % len(made))
        for name in at: f.write("    .word figure_%s, objects + %d\n" % (name, at[name]))
    print("%d of %d figures, %d KB" % (len(made), len(done), sum(len(d[2]) for d in made) >> 10))
