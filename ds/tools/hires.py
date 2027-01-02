"""Makes the detailed Marios, Rosalina, the bosses, the pipe and the energy ball of the Observatory from the original models on the disc, simplified only as far as the DS needs.
usage: hires.py <smg-gba folder> <output folder> [mario|mariobee|ghostmario|pipe|core|rosetta|dinopackun|...]

The game animates Mario as 140 points. Every point of the detailed Mario is a weighted sum of a few of those, fitted
over a sample of all his animation frames against the original skeleton, so every animation and blend keeps working."""
import heapq, json, math, multiprocessing, os, struct, sys, time, zlib

GBA, OUT = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(GBA, "tools/asset_construction"))
import figures as F
import figures_j3d as J
import mario_figure as MF
import textures_gx as GX
import bosses as B
from common import Dump, read_pak

SCALE = 0.004                 # original units to the game's metres; the game's points are 1/1000 of that
LINKS = 6                     # animation points per detailed point
dump = Dump(os.environ.get("DISC") or os.path.join(GBA, "build/orig/files"))


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def unit(a):
    n = math.sqrt(dot(a, a)) or 1.0
    return tuple(x / n for x in a)


# --- mesh: points welded over all shapes; a corner is (point, material, uv) ------------------------------------------
class Mesh:
    def __init__(self, model):
        self.pos, self.skin, self.faces, self.paint = [], [], [], {}      # paint: colours of the original's corners, by point
        ids = {}
        for (mat, verts, tris), placed in zip(model.shapes, J.bind_geometry(model)):
            corner = []
            for (drw, att), p in zip(verts, placed):
                skin = tuple(sorted((j, round(w, 4)) for j, w in model.influences(drw)))
                key = (tuple(round(x, 2) for x in p), skin)
                if key not in ids:
                    ids[key] = len(self.pos); self.pos.append(tuple(p)); self.skin.append(dict(skin))
                if 11 in att and 11 in model.arrays: self.paint.setdefault(ids[key], []).append(model.arrays[11][att[11]])
                uv = model.arrays[13][att[13]] if 13 in att else (0.0, 0.0)
                corner.append((ids[key], mat, (round(uv[0], 4), round(uv[1], 4))))
            for a, b, c in tris:                                  # the console's front faces run clockwise
                if len({corner[a][0], corner[b][0], corner[c][0]}) == 3: self.faces.append((corner[a], corner[c], corner[b]))
        self.faces = list(dict.fromkeys(self.faces))
        self.normals()

    def add(self, other, at, joints, materials):
        """Another model as part of this one"""
        first = len(self.pos); self.pos += [tuple(x + y for x, y in zip(p, at)) for p in other.pos]; self.skin += [{j + joints: w for j, w in s.items()} for s in other.skin]
        self.faces += [tuple((p + first, m + materials, uv) for p, m, uv in f) for f in other.faces]; self.paint.update({p + first: c for p, c in other.paint.items()}); self.normals()

    def normals(self):
        n = [[0.0] * 3 for _ in self.pos]
        for f in self.faces:
            p = [self.pos[c[0]] for c in f]
            v = cross(sub(p[1], p[0]), sub(p[2], p[0]))
            for c in f:
                for k in range(3): n[c[0]][k] += v[k]
        self.normal = [unit(x) for x in n]

    def simplify(self, target, uv_scale, importance):
        """Edge collapses onto existing points, cheapest first, by the distance to the original surface in position and
        texture space together. Texture seams and open edges only shorten along themselves."""
        faces = dict(enumerate(self.faces))
        around = [set() for _ in self.pos]
        for i, f in faces.items():
            for c in f: around[c[0]].add(i)
        full = lambda c: self.pos[c[0]] + (c[2][0] * uv_scale, c[2][1] * uv_scale)
        quad, area_of = {}, [0.0] * len(self.pos)

        def add(c, q):
            old = quad.get(c)
            quad[c] = q if old is None else [x + y for x, y in zip(old, q)]

        def plane_quadric(p, axes, w):                            # squared distance to the flat through p along axes
            q = [w if i == j else 0.0 for i in range(5) for j in range(5)] + [-w * x for x in p] + [w * dot(p, p)]
            for e in axes:
                d = dot(p, e)
                for i in range(5):
                    for j in range(5): q[i * 5 + j] -= w * e[i] * e[j]
                    q[25 + i] += w * d * e[i]
                q[30] -= w * d * d
            return q

        def value(q, p):
            s = q[30]
            for i in range(5):
                r = 2 * q[25 + i]
                for j in range(5): r += q[i * 5 + j] * p[j]
                s += r * p[i]
            return s

        edges = {}
        for f in self.faces:
            p = [full(c) for c in f]
            a = math.sqrt(dot(*[cross(sub(p[1][:3], p[0][:3]), sub(p[2][:3], p[0][:3]))] * 2)) / 2
            e1 = unit(sub(p[1], p[0])); d = sub(p[2], p[0]); t = dot(d, e1)
            e2 = unit(tuple(x - t * y for x, y in zip(d, e1)))
            q = plane_quadric(p[0], (e1, e2), a * importance.get(f[0][1], 1.0))
            for k in range(3):
                add(f[k], q); area_of[f[k][0]] += a
                edges.setdefault(frozenset((f[k][0], f[(k + 1) % 3][0])), []).append((f, k))
        for uses in edges.values():
            if len(uses) != 1: continue
            f, k = uses[0]
            a, b = full(f[k]), full(f[(k + 1) % 3])
            e = unit(sub(b[:3], a[:3])) + (0.0, 0.0)
            q = plane_quadric(a[:3] + (0.0, 0.0), (e, (0, 0, 0, 1, 0), (0, 0, 0, 0, 1)), 3 * dot(sub(b[:3], a[:3]), sub(b[:3], a[:3])))
            add(f[k], q); add(f[(k + 1) % 3], q)

        def normal(p): return cross(sub(p[1], p[0]), sub(p[2], p[0]))

        def cost(u, v):
            shared = around[u] & around[v]
            if not shared: return None
            move = {}
            for i in shared:
                cu = next(c for c in faces[i] if c[0] == u); cv = next(c for c in faces[i] if c[0] == v)
                if move.setdefault(cu[1:], cv) != cv: return None
            near = lambda x: {c[0] for i in around[x] for c in faces[i]} - {x}
            if len((near(u) & near(v))) != len(shared): return None
            use = {}
            for i in around[u]:
                for c in faces[i]:
                    if c[0] != u: use[c[0]] = use.get(c[0], 0) + 1
            if len(shared) != 1 and 1 in use.values(): return None      # would pull an open edge inwards
            total, seen = 0.0, set()
            for i in around[u]:
                f = faces[i]; cu = next(c for c in f if c[0] == u)
                if cu[1:] not in move: return None
                if cu not in seen: seen.add(cu); total += value(quad[cu], full(move[cu[1:]]))
                if i in shared: continue
                before = normal([self.pos[c[0]] for c in f]); after = normal([self.pos[v if c[0] == u else c[0]] for c in f])
                if dot(before, after) <= 0.25 * math.sqrt(dot(before, before) * dot(after, after)): return None
            su, sv = self.skin[u], self.skin[v]
            differ = sum(abs(su.get(j, 0) - sv.get(j, 0)) for j in set(su) | set(sv)) / 2
            d = sub(self.pos[u], self.pos[v])
            return max(total, 0.0) + (0.04 * differ + 0.0005) * dot(d, d) * area_of[u], move

        stamp = [0] * len(self.pos); heap = []

        def push(u):
            best = None
            for v in {c[0] for i in around[u] for c in faces[i]} - {u}:
                r = cost(u, v)
                if r and (best is None or r[0] < best[0]): best = (r[0], v)
            if best: heapq.heappush(heap, (best[0], u, best[1], stamp[u]))

        for u in range(len(self.pos)):
            if around[u]: push(u)
        while len(faces) > target and heap:
            _, u, v, s = heapq.heappop(heap)
            if s != stamp[u] or not around[u]: continue
            r = cost(u, v)
            if not r: stamp[u] += 1; push(u); continue
            _, move = r
            for old in {c for i in around[u] for c in faces[i] if c[0] == u}: add(move[old[1:]], quad[old])
            area_of[v] += area_of[u]
            for i in list(around[u]):
                f = faces[i]
                if i in around[v]:
                    for c in f: around[c[0]].discard(i)
                    del faces[i]
                else:
                    faces[i] = tuple(move[c[1:]] if c[0] == u else c for c in f)
                    around[u].discard(i); around[v].add(i)
            for x in {c[0] for i in around[v] for c in faces[i]} | {v}: stamp[x] += 1; push(x)
        self.faces = list(faces.values())


# --- output: triangle strips -----------------------------------------------------------------------------------------
def strips(tris):
    """tris: triples of hashable corners; returns lists of corners, every other triangle turned as the DS expects"""
    left = dict(enumerate(tris)); edge = {}
    for i, t in left.items():
        for k in range(3): edge.setdefault((t[k], t[(k + 1) % 3]), []).append(i)
    out = []
    while left:
        best = None
        for i in list(left)[:40]:
            for r in range(3):
                t = left[i]; s = [t[r], t[(r + 1) % 3], t[(r + 2) % 3]]; used = {i}
                while True:
                    e = (s[-1], s[-2]) if len(s) & 1 else (s[-2], s[-1])
                    n = next((j for j in edge.get(e, ()) if j in left and j not in used), None)
                    if n is None: break
                    used.add(n); s.append(next(c for k, c in enumerate(left[n]) if (left[n][k - 2], left[n][k - 1]) == e))
                if best is None or len(used) > len(best[1]): best = (s, used)
        out.append(best[0])
        for i in best[1]: del left[i]
    return out


def write(name, points, links, sources, groups, texels=b"", palettes=b"", variants=1):
    """groups: (texture word per variant, strips of (point, colour, uv word)). Strips are stored as length, then corners."""
    pad = lambda b: b + b"\0" * (-len(b) % 4)
    body = [pad(links or b"".join(struct.pack("<4h", *p, 0) for p in points))]
    table, data, corners = b"", b"", 0
    for words, runs in groups:
        table += struct.pack("<3I2H", *(list(words) + [0] * (3 - len(words))), len(runs), 0)
        for s in runs:
            data += struct.pack("<I", len(s)); corners += len(s)
            for p, colour, uv in s: data += struct.pack("<HHI", p * 8, colour, uv)
    body += [table, data, texels, palettes]
    head, at = struct.pack("<4s4H", b"SMHD", len(points), sources, len(groups), variants), 12 + 4 * 6
    offs = []
    for b in body: offs.append(at); at += len(b)
    with open(os.path.join(OUT, name + ".bin"), "wb") as f: f.write(head + struct.pack("<6I", *offs, at) + b"".join(body))
    print("%s: %d points, %d triangles, %d corners in strips, %d KB" % (
        name, len(points), sum(len(s) - 2 for g in groups for s in g[1]), corners, at >> 10))


def game(p): return tuple(max(-32768, min(32767, round(x * SCALE * 1000))) for x in (-p[0], p[2], p[1]))
def rgb15(c): return min(31, int(c[0] * 31 + .5)) | min(31, int(c[1] * 31 + .5)) << 5 | min(31, int(c[2] * 31 + .5)) << 10


def shrink(px, w, h, tw, th):
    out = []
    for y in range(th):
        for x in range(tw):
            r = [px[k * 4:k * 4 + 4] for yy in range(y * h // th, (y + 1) * h // th) for k in range(yy * w + x * w // tw, yy * w + (x + 1) * w // tw)]
            solid = [p for p in r if p[3] > 127]
            out.append(tuple(sum(p[k] for p in solid) // len(solid) for k in range(3)) if len(solid) * 2 > len(r) else None)
    return out


def twice(px, w, h):
    """a picture with holes at twice the size, the edges of the holes smoothed"""
    out = []
    for y in range(h * 2):
        for x in range(w * 2):
            u, v = (x - 0.5) / 2, (y - 0.5) / 2; i, j = math.floor(u), math.floor(v); near = []
            for dj in (0, 1):
                for di in (0, 1):
                    a, b = min(max(i + di, 0), w - 1), min(max(j + dj, 0), h - 1); p = px[(b * w + a) * 4:(b * w + a) * 4 + 4]
                    if p[3] > 127: near.append(((u - i if di else 1 - u + i) * (v - j if dj else 1 - v + j), p))
            share = sum(s for s, _ in near)
            out.append(tuple(round(sum(s * p[k] for s, p in near) / share) for k in range(3)) if share >= 0.5 else None)
    return out


def quantise(images, limit):
    """median cut to `limit` colours; entry 0 stays for holes"""
    count = {}
    for im in images:
        for c in im:
            if c: c = tuple(x >> 2 for x in c); count[c] = count.get(c, 0) + 1
    boxes = [list(count)]
    while len(boxes) < limit:
        def spread(b): return max(max(c[k] for c in b) - min(c[k] for c in b) for k in range(3)) * math.sqrt(sum(count[c] for c in b))
        boxes.sort(key=spread); b = boxes.pop()
        if len(b) < 2: boxes.append(b); break
        k = max(range(3), key=lambda k: max(c[k] for c in b) - min(c[k] for c in b))
        b.sort(key=lambda c: c[k]); half, run, i = sum(count[c] for c in b) / 2, 0, 0
        while i < len(b) - 1 and (run < half or i == 0): run += count[b[i]]; i += 1
        boxes += [b[:i], b[i:]]
    palette = [tuple(sum(c[k] * count[c] for c in b) / sum(count[c] for c in b) * 4 + 2 for k in range(3)) for b in boxes]
    near = {}
    def index(c):
        if c is None: return 0
        c = tuple(x >> 2 for x in c)
        if c not in near: near[c] = 1 + min(range(len(palette)), key=lambda i: sum((palette[i][k] - c[k] * 4 - 2) ** 2 for k in range(3)))
        return near[c]
    return palette, [bytes(index(c) for c in im) for im in images]


def solve(A, B, keep):
    M = [[A[i][j] for j in keep] + [B[i]] for i in keep]
    m = len(keep)
    for i in range(m):                                            # symmetric and positive: no pivoting needed
        row = M[i]; p = row[i]
        for r in range(i + 1, m):
            k = M[r][i] / p
            if k: M[r] = [x - k * y for x, y in zip(M[r], row)]
    w = [0.0] * m
    for i in reversed(range(m)): w[i] = (M[i][m] - sum(M[i][j] * w[j] for j in range(i + 1, m))) / M[i][i]
    return w


def fit_some(job, even=0.0012):
    """For each target point: weights (sum 1) of LINKS source points that follow it best over all frames."""
    targets, frames, rest_sources, rest_targets, source_bones, target_bones, mine = job
    out = []
    for t in mine:
        noise = len(frames) * 3 * even ** 2       # keeps the weights small
        order = sorted(range(len(rest_sources)), key=lambda i: dot(*[sub(rest_sources[i], rest_targets[t])] * 2))
        same = [i for i in order if source_bones[i] == target_bones[t]]
        base = (same or order)[0]
        others = [i for i in dict.fromkeys(same[:14] + order[:14]) if i != base]
        n = len(others); A = [[0.0] * n for _ in range(n)]; B = [0.0] * n      # normal equations of the differences to base
        cols = [[] for _ in range(n)]; rhs = []
        for f, src in enumerate(frames):
            b = src[base]; h = targets[f][t]
            rhs += [h[0] - b[0], h[1] - b[1], h[2] - b[2]]
            for c, i in zip(cols, others): s = src[i]; c += [s[0] - b[0], s[1] - b[1], s[2] - b[2]]
        for i in range(n):
            B[i] = sum(map(float.__mul__, cols[i], rhs))
            for j in range(i, n): A[i][j] = A[j][i] = sum(map(float.__mul__, cols[i], cols[j]))
            A[i][i] += noise
        def gain(keep): w = solve(A, B, keep); return sum(B[k] * x for k, x in zip(keep, w)), keep
        keep = []
        while len(keep) < min(n, LINKS + 1): keep = max(gain(keep + [k]) for k in range(n) if k not in keep)[1]
        while len(keep) > LINKS - 1: keep = max(gain([x for x in keep if x != k]) for k in keep)[1]
        w = solve(A, B, keep)
        while max(map(abs, w + [1 - sum(w)])) > 4:                # they are stored with 16 bits, 4096 for 1
            for i in range(n): A[i][i] += noise
            noise *= 2; w = solve(A, B, keep)
        sq = [sum(cols[k][r] * x for k, x in zip(keep, w)) - rhs[r] for r in range(len(rhs))]
        q = [round(x * 4096) for x in w]
        out.append(([(others[k], x) for k, x in zip(keep, q)] + [(base, 4096 - sum(q))], [sum(x * x for x in sq[r:r + 3]) for r in range(0, len(sq), 3)]))
    return out


def fit(name, targets, frames, rest_sources, rest_targets, source_bones, target_bones):
    n = len(rest_targets)
    with multiprocessing.Pool(4) as pool:
        parts = pool.map(fit_some, [(targets, frames, rest_sources, rest_targets, source_bones, target_bones, range(k, n, 8)) for k in range(8)], 1)
    done = [parts[t % 8][t // 8] for t in range(n)]
    wrong = [x for _, e in done for x in e]
    print("%s: points follow the original within %.1f mm on average, %.1f mm at worst (he is 600 mm tall)" % (
        name, 1000 * math.sqrt(sum(wrong) / len(wrong)), 1000 * math.sqrt(max(wrong))))
    return [l for l, _ in done], [sorted(e)[int(len(e) * 0.97)] ** 0.5 for _, e in done]      # and how far each strays, but for its worst moments


def fit_rigid(name, targets, frames, rest_sources, rest_targets, source_bones, target_bones):
    """The same for stiff pieces that the game may also bend (bosses.corners): only the four points of its own bone"""
    out, worst, most = [], 0.0, 0.0
    for t, p in enumerate(rest_targets):
        mine = [i for i, b in enumerate(source_bones) if b == target_bones[t]]; o, *axes = [rest_sources[i] for i in mine]
        x, y, z = (sub(a, o) for a in axes); d = sub(p, o); det = dot(x, cross(y, z)); w = [dot(d, cross(y, z)) / det, dot(x, cross(d, z)) / det, dot(x, cross(y, d)) / det]
        q = [round(v * 4096) for v in w]; most = max([most] + [abs(v) for v in w])
        out.append([(mine[0], 4096 - sum(q))] + list(zip(mine[1:], q)) + [(mine[0], 0)] * (LINKS - 4))
        for f in range(0, len(frames), 5):
            got = [sum(frames[f][i][k] * v for i, v in out[-1]) / 4096 for k in range(3)]; worst = max(worst, math.dist(got, targets[f][t]))
    if most > 7.9: sys.exit("%s: a share of %.1f does not fit" % (name, most))
    print("%s: stiff pieces, %.1f mm off at worst, shares up to %.1f" % (name, 1000 * worst, most)); return out, None


# --- Mario, with and without his bee suit, and his ghost -------------------------------------------------------------
# materials: 0 body, 1 cap, 2 eyelids, 3 4 eyeballs (both painted onto the face), 5 face, then hair and hands; the bee has a fur collar before those
# small pieces that would vanish among the rest: material, where they lie in its picture, triangles of each
DETAILS = [(0, (0.53, 0.70, 0.79, 0.97), 14), (5, (0.02, 0.37, 0.67, 0.85), 16)]          # the yellow buttons, the eyebrows
LUIGI_DETAILS = [DETAILS[0], (5, (0.0, 0.49, 0.52, 0.72), 16)]
COMMON = [("MarioFace", 128, 128), ("MarioHair", 32, 32), ("MarioHand", 32, 64)]
CHARACTERS = {
    "mario": dict(source="ObjectData/Mario.arc:mario.bdl", target=640, importance={1: 1.6, 5: 4.0, 6: 1.5},
                  pictures=[("MarioBody.0", 128, 64), ("MarioCap.0", 64, 32)] + COMMON + [("MarioBody.2", 128, 64), ("MarioCap.2", 64, 32)],
                  image_of={0: 0, 1: 1, 5: 2, 6: 3, 7: 4, 8: 4}, fire=(5, 6)),
    "mariobee": dict(source="ObjectData/BeeMario.arc:beemario.bdl", target=660, importance={1: 1.6, 5: 4.0, 7: 1.5},
                     pictures=[("BeeMarioBody", 128, 64), ("BeeMarioCap", 64, 32)] + COMMON + [("FurCollar_vBody", 32, 32)],
                     image_of={0: 0, 1: 1, 5: 2, 6: 5, 7: 3, 8: 4, 9: 4}, wings=True),
    "ghostmario": dict(source="ObjectData/Mario.arc:mario.bdl", target=480, importance={5: 2.0}, pictures=None, image_of={})}
# Luigi's skeleton and pictures are laid out like Mario's, so he moves by the points of the game's Mario. of: whose; the sizes of
# the pictures have to stay the same, because the one takes the other's place in the texture memory
CHARACTERS |= {name: dict(CHARACTERS[of], of=of, source="ObjectData/" + source, target=CHARACTERS[of]["target"] + more) for name, of, source, more in (
    ("luigi", "mario", "Luigi.arc:luigi.bdl", 30), ("luigibee", "mariobee", "BeeLuigi.arc:beeluigi.bdl", 20), ("ghostluigi", "ghostmario", "Luigi.arc:luigi.bdl", 0))}
LUIGI_MOVES = "luigirun luigijump luigijumproll luigijumpback luigirunend luigispin luigispinground luigispaceflyshort luigiwait".split()      # instead of Mario's
WINGS = 9                     # of the last 15 points of the game's bee: two wings and their blur; the feelers are part of the cap here


def png(path):
    """width, height and RGBA rows of the build's own pictures (8 bits, not interlaced)"""
    data = open(path, "rb").read(); at, body, size = 8, b"", None
    while at < len(data):
        n, kind = struct.unpack(">I4s", data[at:at + 8]); part = data[at + 8:at + 8 + n]; at += 12 + n
        if kind == b"IHDR": size = struct.unpack(">2I5B", part)
        if kind == b"IDAT": body += part
    w, h, depth, kind = size[:4]; bpp = {2: 3, 6: 4}[kind]; assert depth == 8 and not size[6]
    raw = zlib.decompress(body); out, old = bytearray(), bytearray(w * bpp)
    for y in range(h):
        f = raw[y * (w * bpp + 1)]; row = bytearray(raw[y * (w * bpp + 1) + 1:(y + 1) * (w * bpp + 1)])
        for i in range(len(row)):
            a = row[i - bpp] if i >= bpp else 0; b = old[i]; c = old[i - bpp] if i >= bpp else 0
            p = a + b - c; near = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            row[i] = (row[i] + (0, a, b, (a + b) >> 1, near)[f]) & 255
        for x in range(w): out += row[x * bpp:x * bpp + bpp] + (b"" if bpp == 4 else b"\xff")
        old = row
    return w, h, bytes(out)


def painted_face(mesh, face, layers, w, h):
    """The face's picture with what lies on it: layers = {material: (its picture, size)}, the upper ones first. The original has
    eyelids and irises as surfaces of their own just in front of the face; once simplified they would sink into it."""
    out, done = bytearray(face), set(); over = []
    for m, (px, lw, lh) in layers.items():
        for f in mesh.faces:
            if f[0][1] == m: a, b, c = (mesh.pos[q[0]] for q in f); over.append((m, a, sub(b, a), sub(c, a), [q[2] for q in f], px, lw, lh))
    rank = list(layers)
    def seen(p, n):
        best = None
        for m, a, u, v, uv, px, lw, lh in over:                   # where the line through p along n meets the triangle
            q = cross(n, v); det = dot(u, q)
            if abs(det) < 1e-9: continue
            s = sub(p, a); x = dot(s, q) / det; r = cross(s, u); y = dot(n, r) / det
            if x < -0.02 or y < -0.02 or x + y > 1.02 or not -0.4 < dot(v, r) / det < 5.0 or best and rank.index(m) >= best[0]: continue
            tu, tv = (uv[0][k] + x * (uv[1][k] - uv[0][k]) + y * (uv[2][k] - uv[0][k]) for k in (0, 1))
            i = (min(math.floor(tv % 1.0 * lh), lh - 1) * lw + min(math.floor(tu % 1.0 * lw), lw - 1)) * 4
            if px[i + 3] > 127: best = rank.index(m), px[i:i + 3]
        return best and best[1]
    lo, hi = [[g(mesh.pos[c[0]][k] for f in mesh.faces if f[0][1] in layers for c in f) + d for k in range(3)] for g, d in ((min, -3), (max, 3))]
    for f in mesh.faces:
        p = [mesh.pos[c[0]] for c in f]
        if f[0][1] != 5 or any(max(q[k] for q in p) < lo[k] or min(q[k] for q in p) > hi[k] for k in range(3)): continue
        n = unit(cross(sub(p[1], p[0]), sub(p[2], p[0]))); t = [(c[2][0] * w, c[2][1] * h) for c in f]
        area = (t[1][0] - t[0][0]) * (t[2][1] - t[0][1]) - (t[2][0] - t[0][0]) * (t[1][1] - t[0][1])
        if abs(area) < 1e-6: continue
        for y in range(math.floor(min(q[1] for q in t)) - 1, math.floor(max(q[1] for q in t)) + 2):              # Luigi's lies over several repeats of the picture
            for x in range(math.floor(min(q[0] for q in t)) - 1, math.floor(max(q[0] for q in t)) + 2):
                a, b = x + 0.5 - t[0][0], y + 0.5 - t[0][1]
                i = (a * (t[2][1] - t[0][1]) - (t[2][0] - t[0][0]) * b) / area; j = ((t[1][0] - t[0][0]) * b - a * (t[1][1] - t[0][1])) / area
                inside = min(i, j, 1 - i - j); at = y % h * w + x % w
                if inside < -0.15 or at in done or max(face[at * 4:at * 4 + 3]) < 110: continue     # not onto the moustache
                if inside >= 0: done.add(at)
                c = seen(tuple(p[0][k] + i * (p[1][k] - p[0][k]) + j * (p[2][k] - p[0][k]) for k in range(3)), n)
                if c: out[at * 4:at * 4 + 3] = c
    return bytes(out)


def details(mesh, small):
    """Takes the buttons and eyebrows out of the mesh and simplifies each of them on its own, a little further out than they were"""
    up, pieces, kept = {}, {}, []
    def top(p):
        while up.setdefault(p, p) != p: p = up[p]
        return p
    key = lambda c: tuple(round(x, 2) for x in mesh.pos[c[0]])
    for f in mesh.faces:
        for c in f[1:]: up[top(key(c))] = top(key(f[0]))
    for f in mesh.faces: pieces.setdefault((top(key(f[0])), f[0][1]), []).append(f)
    rest = []
    for (_, m), piece in pieces.items():
        many = next((n for k, (u0, u1, v0, v1), n in small if k == m and all(u0 < c[2][0] < u1 and v0 < c[2][1] < v1 for f in piece for c in f)), None)
        if many is None: rest += piece; continue
        mesh.faces = piece; mesh.simplify(many, 0.0, {}); kept += mesh.faces
        for p in {c[0] for f in mesh.faces for c in f}: mesh.pos[p] = tuple(x + 0.7 * n for x, n in zip(mesh.pos[p], mesh.normal[p]))
    mesh.faces = rest
    return kept


def character(name):
    this = CHARACTERS[name]; of = this.get("of", name)
    data = dump.load(this["source"])
    model = J.Model(data); mesh = Mesh(model)
    first = len(mesh.faces); painted = None
    if this["pictures"]:
        heads = GX.j3d_texture_headers(data); pic = lambda n: (lambda w, h, px: (px, w, h))(*GX.bti_levels(data, heads[model.texture_names.index(n)], False)[0])
        px, w, h = pic("MarioFace"); painted = painted_face(mesh, px, {2: pic("mario_eyeLid.0"), 3: pic("MarioEyeBall"), 4: pic("MarioEyeBall")}, w, h)
        mesh.faces = [f for f in mesh.faces if f[0][1] not in (2, 3, 4)]
    small = details(mesh, DETAILS if of == name else LUIGI_DETAILS) if this["pictures"] else []
    mesh.simplify(this["target"], 24.0 if this["pictures"] else 0.0, this["importance"]); mesh.faces += small
    used = sorted({c[0] for f in mesh.faces for c in f}); number = {p: i for i, p in enumerate(used)}
    per = {}
    for f in mesh.faces: per[f[0][1]] = per.get(f[0][1], 0) + 1
    print("%s: %d of %d triangles; per material %s" % (name, len(mesh.faces), first, sorted(per.items())))

    pak = read_pak(os.path.join(GBA, "asset_construction/mario_figure/mario_figure.pak")); meta = json.loads(pak["meta.json"])
    corrections = [(c[0], tuple(x / 1e10 for x in c[1:4]), tuple(x / 1e7 for x in c[4:7])) for c in meta["corrections"]]
    src = body = MF.Sources(dump, corrections)
    if of != name:                                                # the same animations on his own skeleton
        body = MF.Sources(dump, []); body.mario = MF.Model(data); body.corr = {j: body.mario.correction(j, MF.rotvec_matrix(r, t)) for j, r, t in corrections}
    folder = os.path.join(GBA, "build/constructed/assets/figures", of)
    def lines(n, tag): return [l.split()[1:] for l in open(os.path.join(folder, n)) if l.startswith(tag + " ")]
    def load(n): return [tuple(map(float, l)) for l in lines(n, "v")][:140]          # the bee's wings and feelers come after
    sources, targets, k = [], [], 0
    for clip, n, group, bck, start, step in (c[:6] for c in meta["figures"][of]):
        for i in range(n):
            k += 1
            if i and k % (17 if of == "mario" else 7): continue   # the first key of every clip, and some of the others
            pose = body.pose(bck, start + i * step)
            sources.append(load("k_%s_%02d.obj" % (clip, i)))
            targets.append([MF.skin(pose, list(mesh.skin[p]), list(mesh.skin[p].values()), tuple(x * SCALE for x in mesh.pos[p])) for p in used])
    if name == "luigi":                                           # and those that only he has
        flat = [round(x * 1e5) for p in load("mario_base.obj") for x in p]; groups = MF.Builder(src, meta).groups({"mario": flat})
        for clip in LUIGI_MOVES:
            many = src.bck(clip).frame_count; spec = {"clips": {clip: {"group": 0, "bck": clip, "start": 0, "step": many / 9}}}
            for i in range(9):
                v = MF.predict_key_values(src, groups, spec, clip, i); sources.append([tuple(v[q:q + 3]) for q in range(0, len(v), 3)]); pose = body.pose(clip, i * many / 9)
                targets.append([MF.skin(pose, list(mesh.skin[p]), list(mesh.skin[p].values()), tuple(x * SCALE for x in mesh.pos[p])) for p in used])
    main = lambda bones, weights: max(zip(weights, bones))[1]
    links, _ = fit(name, targets, sources, load(of + "_base.obj"), [tuple(x * SCALE for x in mesh.pos[p]) for p in used],
                [main(b, [q / 1e8 for q in w] + [1 - sum(w) / 1e8]) for b, w, _ in meta["groups"]["0"]],
                [main(list(mesh.skin[p]), list(mesh.skin[p].values())) for p in used])
    points = [game(mesh.pos[p]) for p in used]
    image_of, wanted = this["image_of"], this["pictures"]
    texels, palettes, groups, looks = b"", b"", [], 1
    if wanted:
        names = model.texture_names; heads = GX.j3d_texture_headers(data)
        def picture(n, tw, th):
            w, h, px = GX.bti_levels(data, heads[names.index(n)], False)[0]
            return shrink(painted if n == "MarioFace" else px, w, h, tw, th)
        images = [picture(*w) for w in wanted]
        if this.get("wings"):
            w, h, px = png(os.path.join(folder, "mariobeeparts.png")); wanted = wanted + [("parts", w * 2, h * 2)]; images.append(twice(px, w, h))
        palette, images = quantise(images, 255)
        words = []
        for (_, w, h), im in zip(wanted, images):
            words.append(len(texels) >> 3 | (w.bit_length() - 4) << 20 | (h.bit_length() - 4) << 23 | 4 << 26); texels += im
        for k in {i for m, i in image_of.items() if any(f[0][1] == m and not -0.1 < v < 1.1 for f in mesh.faces for c in f for v in c[2])}: words[k] |= 3 << 16      # repeats
        def frost(c):
            l = (c[0] * .3 + c[1] * .5 + c[2] * .2) / 255; l = l ** 0.7
            return (0.16 + 0.80 * l, 0.42 + 0.56 * l, 0.66 + 0.34 * l)
        colours = [[0] + [rgb15([x / 255 for x in c]) for c in palette]]
        if "fire" in this: colours.append([0] + [rgb15(frost(c)) for c in palette]); looks = 3
        palettes = b"".join(struct.pack("<256H", *(p + [0] * (256 - len(p)))) for p in colours)

    def corner(c):
        # light from above and a little from the front, fixed to the body
        n = mesh.normal[c[0]]; l = 0.80 + 0.17 * n[1] + 0.09 * n[2]
        if not wanted: return number[c[0]], max(0, min(31, round(l * 31))) * 0x421, sky(points[number[c[0]]])
        i = image_of[c[1]]; _, w, h = wanted[i]
        return number[c[0]], max(0, min(31, round(l * 31))) * 0x421, (round(c[2][0] * w * 16) & 0xFFFF) | (round(c[2][1] * h * 16) & 0xFFFF) << 16
    for i in range(len(set(image_of.values())) or 1):
        tris = [tuple(corner(c) for c in f) for f in mesh.faces if not wanted or image_of[f[0][1]] == i]
        fire = words[this["fire"][i]] if "fire" in this and i < 2 else words[i] if wanted else 0
        groups.append(((words[i], fire, words[i]) if wanted else (0, 0, 0), strips(tris)))
    if this.get("wings"):                                         # flat triangles with cut-out pictures, seen from both sides
        uv = [tuple(map(float, l)) for l in lines(of + "_base.obj", "vt")][-15:]; at = len(points); runs = []
        base = [tuple(map(float, l)) for l in lines(of + "_base.obj", "v")][140:140 + WINGS]
        for k in range(WINGS):
            points.append(tuple(round(x * 1000) for x in (-base[k][0], base[k][2], base[k][1]))); links.append([(140 + k, 4096)] + [(0, 0)] * (LINKS - 1))
        for t in range(0, WINGS, 3):
            c = [(at + t + k, 0x7FFF, round(uv[t + k][0] * wanted[-1][1] * 16) | round((1 - uv[t + k][1]) * wanted[-1][2] * 16) << 16) for k in range(3)]
            runs += [c, c[::-1]]
        groups.append(((words[-1] | 1 << 29,) * 3, runs))
    blob = b"".join(struct.pack("<%dI" % LINKS, *((w & 0xFFFF) << 16 | i * 8 for i, w in l)) for l in links)
    write(name, points, blob, 155 if this.get("wings") else 140, groups, texels, palettes, looks)


def sky(p):
    """the ghost's picture of the night sky, laid over it from the front: 32 texels for half its height"""
    return round((p[0] - p[1] * .5) * 1.7) & 0xFFFF | (round((p[2] + p[1] * .3) * 1.7) & 0xFFFF) << 16


# --- Rosalina and the bosses: like Mario, but skeleton and animations come from the recipe of the game's own figure -----
# image_of: the picture of each material; materials without one are left out. -1: no picture, `tint` is the colour.
# light: makes the pictures brighter (times, plus), for the shine that the console lays over them.
# plain: materials that do not use the painted shading of the original's corners.
# only: materials shown in one look of the figure, else in all. ahead: moves eyes and lids out of the face, in original units.
FITTED = {
    # 0 1 eyeballs, 2 dress, 3 crown, 4 hair, 5 skin, 6 wand, 7 eyelids
    "rosetta": dict(target=880, importance={0: 2000.0, 1: 2000.0, 2: 0.6, 3: 1.5, 4: 1.2, 5: 2.5, 7: 40.0},
                    pictures=[("Rosetta_all", 128, 128), ("Rosetta_clothe", 128, 128), ("Rosetta_eye_Lid.0", 64, 64), ("Rosetta_eyeball", 64, 64)],
                    image_of={0: 3, 1: 3, 2: 1, 3: 0, 4: 0, 5: 0, 6: 0, 7: 2}, ahead={7: 0.5, 0: 0.3, 1: 0.3}, bright=(2, 3), holes=(2,)),
    # Dino Piranha. 0 body, 1 2 petals (a figure of their own in the game), 3 head, 4 lips, 5 mouth
    "dinopackun": dict(target=700, light=(1.2, 0), importance={3: 1.5, 4: 1.3}, pictures=[("DinoPackunBody", 128, 64), ("DinoPackunHead", 128, 128)], image_of={0: 0, 3: 1, 4: 1, 5: 0},
                       cut=lambda p: p[2] < -1.05),       # the tail: the game draws it in pieces
    # King Kaliente. 0 body, 1 2 5 jewels, 3 cloak, 4 crown
    "otaking": dict(target=740, importance={1: 3.0, 2: 3.0, 5: 3.0, 4: 1.5}, pictures=[("OtaKingBody", 128, 128), ("Crown", 64, 64)],
                    image_of={0: 0, 1: 1, 2: 1, 3: 0, 4: 1, 5: 1}, plain=(0,), shade=(0.68, 0.24, 0.16), tint={0: (1.0, 0.68, 0.6), 4: (1.7, 1.45, 0.7)}, light=(1.3, 0), looks=2, only={2: 0, 4: 0}),      # look 1: his crown is gone
    # the same king in dome 5: other colours, another crown
    "otakinglv2": dict(of="otaking", model="ObjectData/OtaKingLv2.arc:otakinglv2.bdl", target=740, importance={1: 3.0, 2: 3.0, 5: 3.0, 4: 1.5}, pictures=[("OtaKingBodyLv2", 128, 128), ("CrownLv2", 64, 64)],
                       image_of={0: 0, 1: 1, 2: 1, 3: 0, 4: 1, 5: 1}, plain=(0,), shade=(0.68, 0.24, 0.16), light=(1.3, 0), looks=2, only={2: 0, 4: 0}),
    # Mandibug with its child on the back, look 1 without. Child: 0 body, 1 15 eyes, 3 shell, 11 to 14 feet
    "stinkbugparent": dict(target=760, light=(1.25, 0), importance={1: 4.0, 15: 4.0, 2: 4.0, 10: 4.0, 3: 1.5}, pictures=[("StinkBugSmallBody", 128, 128), ("StinkBugSmallEye", 32, 32), ("StinkBugChildEye", 32, 32)],
                           image_of={0: 0, 1: 2, 2: 1, 3: 0, 4: 0, 5: 0, 6: 0, 7: 0, 8: 0, 9: 0, 10: 1, 11: 0, 12: 0, 13: 0, 14: 0, 15: 2},
                           looks=2, only={0: 0, 1: 0, 3: 0, 11: 0, 12: 0, 13: 0, 14: 0, 15: 0}),
    # Bugaboom. 0 body and legs, 1 6 eyes, 2 7 eyelids, 3 5 fangs, 4 shell
    "bossstinkbug": dict(target=690, light=(1.25, 0), importance={1: 3.0, 6: 3.0, 2: 3.0, 7: 3.0, 3: 2.0, 5: 2.0}, pictures=[("BossFartBugBody", 128, 128), ("BossFartBugEye", 64, 64), ("BossFartBugFang", 64, 64)],
                         image_of={0: 0, 1: 1, 2: 1, 3: 2, 4: 0, 5: 2, 6: 1, 7: 1}),
    # Baron Brrr. 0 body, 1 crown
    "icemerameraking": dict(target=700, light=(1.5, 30), importance={}, pictures=[("IceMerameraKingBody", 128, 128)], image_of={0: 0, 1: 0}),
    # Major Burrows. 0 skin, 1 eyes, 2 to 5 faces (angry, careless, crying, normal), 6 helmet, 7 claws, 8 fur, 9 to 12 fur around the faces
    "dodoryu": dict(target=780, light=(1.25, 0), importance={1: 6.0, 5: 1.5}, pictures=[("FurDodoryuBody_Mat_vBody", 128, 128), ("FurDodoryuFaceNormal_Mat_vBody", 64, 64), ("DodoryuEye.1", 32, 32)],
                    image_of={0: 0, 1: 2, 5: 1, 6: 0, 7: 0, 8: 0, 12: 1}),
}
HIDE = 0xFFFFFFFF             # instead of a texture: not in this look


def fitted(name):
    this = FITTED[name]; image_of, looks, recipe = this["image_of"], this.get("looks", 1), this.get("of", name)      # of: made like that one
    pak = read_pak(os.path.join(GBA, "asset_construction/figures/figures.pak"))
    cfg = next(c for c in json.loads(pak["index.json"]) if c["name"] == recipe)
    fig = F.Figure(dump, cfg, {k: pak.get(k + "/" + recipe, b"") for k in "mkuf"})
    for f in cfg["files"]: fig.build(f)
    model, skin = fig.srcs[0].model, fig.skin
    posed = any(op[0] == "v" and op[2].get("posed") for f in cfg["files"] if f["n"] == recipe + ".obj" for op in f["prog"])
    source = this.get("model", cfg["src"][0]); model = J.Model(dump.load(source)) if "model" in this else model
    mesh = Mesh(model); mesh.faces = [f for f in mesh.faces if f[0][1] in image_of and not any(this.get("cut", lambda p: False)(fig.fwd(mesh.pos[c[0]])) for c in f)]; first = len(mesh.faces)
    mesh.simplify(this["target"], 40.0, this["importance"])
    ahead = this.get("ahead", {})
    for p, d in {c[0]: ahead[c[1]] for f in mesh.faces for c in f if c[1] in ahead}.items():
        x, y, z = mesh.pos[p]; mesh.pos[p] = (x, y, z + d)
    used = sorted({c[0] for f in mesh.faces for c in f}); number = {p: i for i, p in enumerate(used)}
    per = {}
    for f in mesh.faces: per[f[0][1]] = per.get(f[0][1], 0) + 1
    print("%s: %d of %d triangles; per material %s" % (name, len(mesh.faces), first, sorted(per.items())))
    folder = os.path.join(GBA, "build/constructed/assets/figures", recipe)
    load = lambda n: [tuple(map(float, l.split()[1:4])) for l in open(os.path.join(folder, n)) if l.startswith("v ")]
    keys = cfg["keys"][::max(1, len(cfg["keys"]) // 70)]
    sources, poses = [load(k[0]) for k in keys], [fig.pose(tuple(k[1:4]) + ((tuple(tuple(o) for o in k[4]),) if len(k) > 4 else ())) for k in keys]
    bone = lambda s: max((w, j) for j, w in s)[1] if s else -1
    weights = lambda p: tuple(mesh.skin[p].items())
    rest = load(recipe + ".obj"); size = max(max(p[k] for p in rest) - min(p[k] for p in rest) for k in range(3))
    stand = {p: mesh.pos[p] for p in used}
    if skin["bkey"]:                                              # the game's figure stands in one of the poses
        mats = fig.pose(skin["bkey"])
        for p in used:
            if posed: stand[p] = fig.skin_point(mats, weights(p), mesh.pos[p])
            else:
                m = fig.blend(mats, weights(p))
                if m and abs(F.det3(m)) > 1e-12: mesh.pos[p] = F.mat_apply(F.mat_inv(m), mesh.pos[p])
    source_bones = [bone(s) for s in skin["weights"]]
    def follow(points):
        targets = [[fig.fwd(fig.skin_point(mats, weights(p), mesh.pos[p])) for p in points] for mats in poses]
        links, off = fit(name, targets, sources, rest, [fig.fwd(stand[p]) for p in points], source_bones, [bone(weights(p)) for p in points])
        return dict(zip(points, zip(links, off)))
    # Some small bones, of cuffs and feet, have no counterpart in the game's figure: there the points go with the next larger bone, if that is better
    best, fixed, gone = follow(used), set(), {}
    def parent(j):
        j = model.joint_parent[j]
        while j in gone: j = gone[j]
        return j
    while True:
        lost = {bone(weights(p)) for p in used if best[p][1] > 0.04 * size} - fixed
        up = {j: parent(j) for j in lost if parent(j) > 0}
        if not up: break
        moved = [p for p in used if set(mesh.skin[p]) & set(up)]; old = {p: mesh.skin[p] for p in moved}
        for p in moved:
            new = {}
            for j, w in mesh.skin[p].items(): new[up.get(j, j)] = new.get(up.get(j, j), 0) + w
            mesh.skin[p] = new
        now, better = follow(moved), False
        for j in up:
            mine = [p for p in moved if bone(tuple(old[p].items())) == j]
            before, after = (sum(b[p][1] for p in mine) for b in (best, now))
            print("%s: bone %d with %d: %d points, %.0f mm instead of %.0f" % (name, j, up[j], len(mine), 1000 * after / len(mine), 1000 * before / len(mine)))
            if after < 0.8 * before: best.update((p, now[p]) for p in mine); better = True; gone[j] = up[j]
            else:
                fixed.add(j)
                for p in mine: mesh.skin[p] = old[p]
        for p in moved:
            if bone(tuple(old[p].items())) not in up: mesh.skin[p] = old[p]
        if better: fixed.clear()                                  # with a parent that moved up itself it may work now
    left = [p for p in used if best[p][1] > 0.04 * size]
    print("%s: %.1f%% of its size off on average, %d points more than 4%%: bones %s, worst %.1f%%" % (name, 100 * sum(b[1] for b in best.values()) / len(used) / size, len(left),
          sorted({bone(weights(p)) for p in left}), 100 * max(b[1] for b in best.values()) / size))
    paint_and_write(name, this, mesh, used, [best[p][0] for p in used], len(rest), [(dump.load(source), model.texture_names)])


def paint_and_write(name, this, mesh, used, links, sources, files):
    image_of, looks, number = this["image_of"], this.get("looks", 1), {p: i for i, p in enumerate(used)}
    images, of = [], {n: (data, GX.j3d_texture_headers(data)[k]) for data, textures in files[::-1] for k, n in enumerate(textures)}
    for n, tw, th in this["pictures"]:
        w, h, px = GX.bti_levels(*of[n], False)[0]; px = this.get("painted", {}).get(n, px)
        if len(images) in this.get("over", ()): px = bytes(255 if k & 3 == 3 else (v * px[k | 3] + 255 * (255 - px[k | 3])) // 255 for k, v in enumerate(px))      # an iris over white
        images.append(shrink(px, w, h, tw, th))
        if len(images) - 1 not in this.get("holes", ()): images[-1] = [c or tuple(px[k * 4:k * 4 + 3]) for c, k in zip(images[-1], ((y * h // th) * w + x * w // tw for y in range(th) for x in range(tw)))]
    gain, lift = this.get("light", (1.0, 0))
    images = [[c and tuple(min(255, round(x * gain) + lift) for x in c) for c in im] for im in images]
    palette, images = quantise(images, 255)
    texels, words, groups = b"", {-1: 0}, []
    for i, ((n, w, h), im) in enumerate(zip(this["pictures"], images)):
        words[i] = len(texels) >> 3 | (w.bit_length() - 4) << 20 | (h.bit_length() - 4) << 23 | 4 << 26 | (1 << 29 if i in this.get("holes", ()) else 0)
        data, head = of[n]
        for k in (0, 1):
            u = [c[2][k] for f in mesh.faces for c in f if image_of[c[1]] == i]
            if u and (min(u) < -0.02 or max(u) > 1.02) and data[head + 6 + k]: words[i] |= (1 << 16 | (1 << 18 if data[head + 6 + k] == 2 else 0)) << k
        texels += im

    def corner(c):
        n = mesh.normal[c[0]]; i = image_of[c[1]]; _, w, h = this["pictures"][i] if i >= 0 else (0, 0, 0)
        l = 1.0 if i in this.get("bright", ()) else light[0] + light[1] * n[1] + light[2] * n[2]
        paint = mesh.paint.get(c[0]); paint = [sum(p[k] for p in paint) / len(paint) / 255 for k in range(3)] if paint and name != "rosetta" and c[1] not in this.get("plain", ()) else (1, 1, 1)
        return number[c[0]], rgb15([max(0.0, min(1.0, l * a * b)) for a, b in zip(paint, this.get("tint", {}).get(c[1], (1, 1, 1)))]), \
            (round(c[2][0] * w * 16) & 0xFFFF) | (round(c[2][1] * h * 16) & 0xFFFF) << 16
    only, light = this.get("only", {}), this.get("shade", (0.80, 0.17, 0.09))           # all around, from above, from the front
    for i, look in sorted({(image_of[f[0][1]], only.get(f[0][1], -1)) for f in mesh.faces}):
        groups.append(([words[this.get("swap", {}).get(i, i) if k else i] if look in (-1, k) else HIDE for k in range(looks)],
                       strips([tuple(corner(c) for c in f) for f in mesh.faces if (image_of[f[0][1]], only.get(f[0][1], -1)) == (i, look)])))
    if len(used) > ({"bowser": 832, "kingfin": 1100}.get(name, 480)) or sources > 256: sys.exit("%s: too many points" % name)
    blob = b"".join(struct.pack("<%dI" % LINKS, *((w & 0xFFFF) << 16 | i * 8 for i, w in l)) for l in links)
    write(name, [None] * len(used), blob, sources, groups, texels, struct.pack("<256H", *([0] + [rgb15([x / 255 for x in c]) for c in palette] + [0] * (255 - len(palette)))), looks)


# --- the bosses that only the DS version has (bosses.py) ---------------------------------------------------------------
def animated(name):
    this = dict(B.BOSSES[name]); skeleton = B.skeleton_of(dump, name); mesh = skeleton.mesh(sys.modules[__name__]); mesh.faces = [f for f in mesh.faces if f[0][1] not in this.get("leave", ())]; first = len(mesh.faces)
    even = this.get("even", {})                             # the picture laid on by place, over so many units: no seams, so fewer triangles do
    mesh.faces = [tuple((p, m, (round((mesh.pos[p][0] * 0.6 + mesh.pos[p][2]) / even[m], 4), round(-mesh.pos[p][1] / even[m], 4)) if m in even else uv) for p, m, uv in f) for f in mesh.faces]
    if "crumbs" in this: mesh.faces = B.without_crumbs(mesh.faces, mesh.pos, *this["crumbs"])
    small = []; mirror = this.get("mirror", {}); round_it = lambda n: (round(n[0] / 2 + 0.5, 3), round(0.5 - n[1] / 2, 3))
    if "face" in this:
        heads = GX.j3d_texture_headers(skeleton.data); pic = lambda n: (lambda w, h, px: (px, w, h))(*GX.bti_levels(skeleton.data, heads[skeleton.model.texture_names.index(n)], False)[0])
        px, w, h = pic("MarioFace"); this["painted"] = {"MarioFace": painted_face(mesh, px, {2: pic("mario_eyeLid.0"), 3: pic("MarioEyeBall"), 4: pic("MarioEyeBall")}, w, h)}
        mesh.faces = [f for f in mesh.faces if f[0][1] not in (2, 3, 4)]; small = details(mesh, LUIGI_DETAILS if "luigi" in name else DETAILS)
    mesh.faces = [tuple((p, m, round_it(mesh.normal[p]) if m in mirror else uv) for p, m, uv in f) for f in mesh.faces]
    names = [n for n, _, _ in this["pictures"]]; this["image_of"] = {m: -1 if m in this.get("flat", ()) else names.index(mirror.get(m) or skeleton.picture(m)) for m in {f[0][1] for f in mesh.faces + small}}
    mesh.simplify(this["target"], 60.0, this["importance"]); mesh.faces += small; used = sorted({c[0] for f in mesh.faces for c in f}); per = {}
    for f in mesh.faces: per[f[0][1]] = per.get(f[0][1], 0) + 1
    print("%s: %d of %d triangles, %d points; per material %s" % (name, len(mesh.faces), first, len(used), sorted(per.items())))
    folder = os.path.join(os.environ.get("G", "build/galaxies"), "figures", "assets", "figures", name)
    with open(os.path.join(folder, "poses.json")) as f: made = json.load(f)
    load = lambda n: [tuple(map(float, l.split()[1:4])) for l in open(os.path.join(folder, n + ".obj")) if l.startswith("v ")]
    poses = made["poses"][::max(1, len(made["poses"]) // 90)]; small = lambda p: tuple(x * SCALE for x in p)
    targets = [[small(B.placed(pose, mesh.skin[p], mesh.pos[p])) for p in used] for pose in (skeleton.pose(clip, frame) for _, clip, frame in poses)]
    rest = load(name); links, _ = (fit_rigid if this.get("rigid") else fit)(name, targets, [load(n) for n, _, _ in poses], rest, [small(mesh.pos[p]) for p in used], made["bones"], [max((w, j) for j, w in mesh.skin[p].items())[1] for p in used])
    paint_and_write(name, this, mesh, used, links, len(rest), skeleton.pictures())


# --- the pipe: shaded by its own shape instead of the console's reflection picture ------------------------------------
def pipe():
    mesh = Mesh(J.Model(dump.load("ObjectData/EarthenPipe.arc:earthenpipe.bdl")))
    first = len(mesh.faces); mesh.simplify(260, 0.0, {})
    print("pipe: %d of %d triangles" % (len(mesh.faces), first))
    used = sorted({c[0] for f in mesh.faces for c in f}); number = {p: i for i, p in enumerate(used)}

    def corner(c, face):
        n, y = mesh.normal[c[0]], mesh.pos[c[0]][1]
        r = math.hypot(mesh.pos[c[0]][0], mesh.pos[c[0]][2]); outward = (n[0] * mesh.pos[c[0]][0] + n[2] * mesh.pos[c[0]][2]) / (r or 1)
        side = math.atan2(mesh.pos[c[0]][2], mesh.pos[c[0]][0])
        if outward < -0.3: l = 0.45 + 0.35 * max(-1.0, y / 120)      # the inside, darker with depth
        else: l = 0.62 + 0.20 * n[1] + 0.26 * max(0.0, math.cos(side - 1.1)) ** 3 + 0.12 * math.cos(side - 1.1)
        l = max(0.0, min(1.0, l)); s = max(0.0, l - 0.72) / 0.28
        return number[c[0]], rgb15((0.10 + 0.30 * l + 0.45 * s, 0.22 + 0.60 * l + 0.18 * s, 0.02 + 0.06 * l + 0.35 * s)), 0
    tris = [tuple(corner(c, f) for c in f) for f in mesh.faces]
    write("pipe", [game(mesh.pos[p]) for p in used], b"", 0, [((0, 0, 0), strips(tris))])


# --- the energy ball in the middle of the Observatory: its noise picture and its seven looks, one per Grand Star -------
def core():
    arc = dump.arc("ObjectData/AstroCore.arc"); files = {p.split("/")[-1].lower(): b for p, b in arc.files}
    data = files["astrocore.bdl"]; w, h, px = GX.bti_levels(data, GX.j3d_texture_headers(data)[0], False)[0]
    assert (w, h) == (128, 128)
    grey = px[::4]; lo, hi = min(grey), max(grey)
    step = [round((v - lo) * 15 / (hi - lo)) for v in grey]
    texels = bytes(step[i] | step[i + 1] << 4 for i in range(0, len(step), 2))
    looks = b""
    for n in range(7):
        b = files["revival%d.brk" % n]; at = 0x20; u = lambda o: struct.unpack_from(">H", b, o)[0]; u32 = lambda o: struct.unpack_from(">I", b, o)[0]
        table, index, names, tracks = at + u32(at + 0x20), at + u32(at + 0x28), at + u32(at + 0x30), [at + u32(at + 0x38 + 4 * k) for k in range(3)]
        colour = {}
        for i in range(u(at + 12)):
            e = table + 28 * i; o = names + u(names + 4 + 4 * i + 2); name = b[o:b.index(b"\0", o)].decode(); v = []
            for k in range(3):                                    # the last key of each channel
                count, first, kind = struct.unpack_from(">3H", b, e + 6 * k)
                v.append(max(0, min(255, struct.unpack_from(">h", b, tracks[k] + 2 * (first + ((count - 1) * (3 if kind == 0 else 4) + 1 if count > 1 else 0)))[0])))
            colour[name[0], b[e + 24]] = v
        b = files["revival%d.bck" % n]; count, first, kind = struct.unpack_from(">3H", b, at + u32(at + 0x14))
        size = struct.unpack_from(">f", b, at + u32(at + 0x18) + 4 * (first + ((count - 1) * (3 if kind == 0 else 4) + 1 if count > 1 else 0)))[0]
        t = [(lo + (hi - lo) * i / 15) / 255 for i in range(16)]
        ramp = [rgb15([min(1.0, 2 * (x + (y - x) * f) / 255) for x, y in zip(colour["C", 0], colour["C", 1])]) for f in t]
        looks += struct.pack("<16H", *ramp) + bytes(colour["G", 0] + colour["N", 0] + colour["N", 1]) + struct.pack("<BH", 0, round(size / 3 * 540))
        print("core %d: radius %d, colours %s" % (n, round(size / 3 * 540), colour))
    with open(os.path.join(OUT, "core.bin"), "wb") as f: f.write(looks + texels)


# --- the rings of water that rays swim in: surface, trough from inside and from outside, flag; see gx_ring in render.c -------
def oceanring():
    """Four pictures with their palettes of 16 colours. The original lays two moving layers of one picture over each other and lets only
    their bright spots through; here both are in the picture, which moves as a whole"""
    def bti(arc, name):
        for p, b in dump.arc("ObjectData/%s.arc" % arc).files:
            if p.split("/")[-1].lower() == name.lower() + ".bti": return GX.bti_levels(b, 0, False)[0]
        sys.exit("no picture " + name)
    def smooth(picture, x, y):                                 # its first channel between the dots, 0 to 1
        w, h, px = picture; x -= 0.5; y -= 0.5; i, j = math.floor(x), math.floor(y); s, t = x - i, y - j; v = lambda a, b: px[(b % h * w + a % w) * 4] / 255
        return (v(i, j) * (1 - s) + v(i + 1, j) * s) * (1 - t) + (v(i, j + 1) * (1 - s) + v(i + 1, j + 1) * s) * t
    lerp = lambda a, b, t: tuple(x + (y - x) * t for x, y in zip(a, b)); palettes, texels = b"", b""
    water, inside, shine, flag = bti("WaterWave", "Water"), bti("OceanRing", "WaterPipeInside"), bti("OceanRing", "WaterPipeHighLight"), bti("FlagSurfing", "FlagSurfing")
    def steps(w, h, value, colours, bits):                      # a picture that goes from one colour to the next
        top = len(colours) - 1; v = [min(top, max(0, round(value(x, y) * top))) for y in range(h) for x in range(w)]; n = 8 // bits
        return [rgb15(c) for c in colours], bytes(sum(v[i + k] << bits * k for k in range(n)) for i in range(0, len(v), n))
    level = [(smooth(water, (x + 0.5) / 2, (y + 0.5) / 2) + smooth(water, (x + 0.5) / 2 + 47, (y + 0.5) / 2 + 29)) / 2 for y in range(256) for x in range(256)]
    def wide(v, step, reach=24):                               # its average over a wide stretch of a row or column, around the corner as well
        return [sum(v[(i // step + k) % 256 * step + i % step if step > 1 else i - i % 256 + (i + k) % 256] for k in range(-reach, reach, 4)) / (reach // 2) for i in range(65536)]
    around = wide(wide(level, 1), 256); level = [a - b * 0.75 for a, b in zip(level, around)]                      # no big plain patches: they would show how often it repeats
    order = sorted(level); low, high = order[len(order) * 45 // 100], order[len(order) * 995 // 1000]
    made = [steps(256, 256, lambda x, y: (level[y * 256 + x] - low) / (high - low), [(0.20, 0.52, 0.93), (0.33, 0.66, 0.98), (0.56, 0.83, 1.0), (0.93, 0.99, 1.0)], 2)]
    made.append(steps(128, 128, lambda x, y: min(1, smooth(inside, x * 2 + 1, y * 2 + 1) * 2.2 + 0.2), [lerp((0, 0.11, 0.10), (0.47, 0.63, 0.96), i / 15) for i in range(16)], 4))
    made.append(steps(128, 32, lambda x, y: smooth(shine, x + 0.5, y + 0.5), [lerp((0.08, 0.40, 1.0), (0.85, 0.95, 1.0), i / 15) for i in range(16)], 4))
    palette, (image,) = quantise([shrink(flag[2], flag[0], flag[1], 64, 64)], 15)
    made.append(([0] + [rgb15([v / 255 for v in c]) for c in palette], bytes(image[i] | image[i + 1] << 4 for i in range(0, len(image), 2))))
    for colours, dots in made: palettes += struct.pack("<16H", *(list(colours) + [0] * 16)[:16]); texels += dots
    with open(os.path.join(OUT, "oceanring.bin"), "wb") as f: f.write(palettes + texels)
    print("oceanring: %d bytes of pictures" % len(texels))


WHAT = sys.argv[3:] or list(CHARACTERS) + ["pipe", "core", "oceanring"] + list(FITTED) + list(B.BOSSES)
os.makedirs(OUT, exist_ok=True)
if __name__ == "__main__":
    for w in WHAT:
        t = time.time(); {"pipe": pipe, "core": core, "oceanring": oceanring, **{n: lambda n=n: fitted(n) for n in FITTED}, **{n: lambda n=n: animated(n) for n in B.BOSSES}}.get(w, lambda: character(w))(); print("%s took %d s" % (w, time.time() - t))
