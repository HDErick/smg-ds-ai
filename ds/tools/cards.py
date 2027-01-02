"""Glowing discs that always face the camera (black hole, fire bar): the original's flat models as pictures of 32 colours and 8 steps
of opacity, gen/cards_gen.h for gx_card.  python3 cards.py <repository> <build/galaxies> <disc files> [png folder]"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(sys.argv[1], "tools", "asset_construction")]
import galaxy as G                                                                      # noqa: E402
import light                                                                            # noqa: E402

# name here: model, its shapes
# and two that are round, seen through: the glass of the rolling ball (its material; the star inside is a figure), and the big bubble, which has no model
GLASS = {"glass": ("Tamakoro", (3,), 150), "bubble": ("BigBubble", None, 150)}
FLAGS = {"flag": "Flag", "golf": "FlagTamakoro"}                 # cloth, for gx_cloth: the whole picture, solid
CARDS = {"hole": ("BlackHole", (0,)), "whirl": ("BlackHoleRange", (0,)), "ember": ("FireBarBall", (0, 1))}
SIZE, FINER = 64, 2           # pixels, and samples along each of their sides


class Look(G.Surface):
    """Also evaluates opacity"""
    def __init__(self, data, model, index, info, textures):
        super().__init__(data, model, index, info, textures)
        mat, _ = model.sec["MAT3"]; at = mat + G.u32(data, mat + 0x0C) + G.u16(data, mat + G.u32(data, mat + 0x10) + index * 2) * 0x14C
        table = lambda k: mat + G.u32(data, mat + 0x0C + k * 4); pick = lambda k, field, n: table(k) + G.u16(data, field) * n if G.u16(data, field) != 0xFFFF else None
        r = [pick(17, at + 0xDC + 2 * k, 8) for k in range(3)]; self.a = [struct.unpack_from(">h", data, q + 6)[0] / 255 if q else 0.0 for q in r]
        c = [pick(18, at + 0x94 + 2 * k, 4) for k in range(4)]; self.k = [data[q + 3] / 255 if q else 1.0 for q in c]; self.steps = []
        for s in range(len(self.stages)):
            q = pick(20, at + 0xE4 + 2 * s, 20); self.steps.append((tuple(data[q + 10:q + 14]), tuple(data[q + 14:q + 19]), data[at + 0xAC + s]))
        q = table(25) + G.u16(data, at + 0x148) * 4; self.blend = tuple(data[q:q + 4])

    def opacity(self, samples, paint):
        regs = [0.0] + self.a
        for (sel, (op, bias, scale, clamp, to), select), (_, alpha) in zip(self.steps, samples):
            konst = 1 - select / 8 if select < 8 else self.k[select - 28] if 28 <= select < 32 else 1.0
            src = [*regs, alpha, paint, konst, 0.0]; a, b, c, d = (src[s & 7] for s in sel)
            v = ((d - ((1 - c) * a + c * b) if op == 1 else d + (1 - c) * a + c * b) + light.BIAS[bias & 3]) * light.SCALE[scale & 3]
            regs[to & 3] = min(max(v, 0.0), 1.0) if clamp else v
        return min(max(regs[0], 0.0), 1.0)


def picture(shelf, name, wanted):
    """How far it reaches, and SIZE x SIZE of (light, opacity): light has the opacity in it, and may be more than that where it is only added"""
    arc, files = shelf.get(name); data = arc.get(files[name.lower() + ".bdl"]); model = G.pool.Model(data); info = G.material_info(data)
    textures = [G.Texture(data, h) for h in G.textures_gx.j3d_texture_headers(data)]; corners = []; o, _ = model.sec["VTX1"]; paints = G.u32(data, o + 0x0C + 12)
    for i, shape in enumerate(model.shapes):
        if i not in wanted: continue
        look = Look(data, model, shape["material"], info[shape["material"]], textures); at = []
        for drw, att in shape["verts"]:
            paint = [v / 255 for v in data[o + paints + 4 * att[11]:o + paints + 4 * att[11] + 4]] if 11 in att and paints else [1.0] * 4
            at.append((model.position(drw, att[9]), paint, {k: model.arrays[13 + k][att[13 + k]][:2] for k in range(8) if 13 + k in att}))
        corners += [(look, [at[v] for v in t]) for t in shape["tris"]]
    corners.sort(key=lambda c: c[0].blend[0] == 1)                      # solid ones first
    reach = max(abs(c[0][k]) for _, t in corners for c in t for k in (0, 1)); n = SIZE * FINER; field = [[0.0] * 4 for _ in range(n * n)]
    for look, t in corners:
        p = [((c[0][0] / reach + 1) * n / 2, (1 - c[0][1] / reach) * n / 2) for c in t]; area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1])
        if abs(area) < 1e-9: continue
        for y in range(max(0, int(min(q[1] for q in p))), min(n, int(max(q[1] for q in p)) + 1)):
            for x in range(max(0, int(min(q[0] for q in p))), min(n, int(max(q[0] for q in p)) + 1)):
                w = [((p[(i + 1) % 3][0] - x - .5) * (p[(i + 2) % 3][1] - y - .5) - (p[(i + 2) % 3][0] - x - .5) * (p[(i + 1) % 3][1] - y - .5)) / area for i in range(3)]
                if min(w) < 0: continue
                paint = [sum(w[i] * t[i][1][k] for i in range(3)) for k in range(4)]; samples = []
                for order in look.orders:
                    s = look.maps[order[1]] if order and order[1] < 8 else None; src = look.source(order[0]) if s and order[0] < 8 else None
                    if not s or src is None or src not in t[0][2]: samples.append(((1.0, 1.0, 1.0), 1.0)); continue
                    q = s.average(*look.lay(order[0], *(sum(w[i] * t[i][2][src][k] for i in range(3)) for k in (0, 1))), 0.02, 0.02); samples.append((q[:3], q[3]))
                c = look.mix(samples, paint); a = look.opacity(samples, paint[3]); f = field[y * n + x]; kind, src, dst, _ = look.blend
                if kind != 1: a = 1.0 if a >= 0.5 else 0.0
                for k in range(3): f[k] = c[k] * a + f[k] * (1.0 if kind == 1 and dst == 1 else 1 - a)
                if not (kind == 1 and dst == 1): f[3] = a + f[3] * (1 - a)
    out = []
    for y in range(SIZE):
        for x in range(SIZE):
            q = [field[(y * FINER + j) * n + x * FINER + i] for j in range(FINER) for i in range(FINER)]; out.append([sum(v[k] for v in q) / len(q) for k in range(4)])
    return reach, out


def plain(data, header):
    """A picture without an opacity of its own has its brightness there"""
    t = G.Texture(data, header)
    if data[header] < 2: t.levels = [(w, h, bytes(v for k in range(0, len(px), 4) for v in (*px[k:k + 3], px[k]))) for w, h, px in t.levels]
    return t


def ball(shelf, name, shapes):
    """SIZE x SIZE of (light, opacity) of a round thing whose pictures lie on it by which way it faces"""
    arc, files = shelf.get(name); looks, out = [], []
    if shapes is None:                                               # BigBubbleDrawer: the rainbow along it, and the shine that also is its opacity
        bti = {k.split("/")[-1].lower(): plain(arc.get(v), 0) for k, v in files.items() if k.lower().endswith(".bti")}; rainbow, shine = bti["rainbow.bti"], bti["bubble.bti"]
    else:
        data = arc.get(files[name.lower() + ".bdl"]); model = G.pool.Model(data); info = G.material_info(data); textures = [plain(data, h) for h in G.textures_gx.j3d_texture_headers(data)]
        looks = [Look(data, model, i, info[i], textures) for i in shapes]
    for y in range(SIZE):
        for x in range(SIZE):
            total = [0.0] * 4
            for j in range(FINER * FINER):
                nx, ny = ((x + (j % FINER + 0.5) / FINER) / SIZE * 2 - 1) * 1.03, (1 - (y + (j // FINER + 0.5) / FINER) / SIZE * 2) * 1.03; f = [0.0] * 4
                if nx * nx + ny * ny < 1:
                    nz = math.sqrt(1 - nx * nx - ny * ny)
                    if shapes is None:
                        r = rainbow.average(0.5 + math.atan2(nx, nz) / math.pi / 2, 0.5 - math.asin(ny) / math.pi, 0.02, 0.02); a = shine.average((nx + 1) / (nz + 1.5), (ny + 1) / (nz + 1.5), 0.02, 0.02)[3]
                        f = [min(1.0, c + 0.878 * a) * a for c in r[:3]] + [a]
                    for look in looks:
                        samples = []
                        for order in look.orders:
                            s = look.maps[order[1]] if order and order[1] < 8 else None; g = look.gens[order[0]] if s and order[0] < 8 else None
                            if not s: samples.append(((1.0, 1.0, 1.0), 1.0)); continue
                            q = s.average(*look.lay(order[0], 0.5 + nx / 2, 0.5 - ny / 2), 0.02, 0.02) if g and g[1] == 1 else s.whole(); samples.append((q[:3], q[3]))
                        c = look.mix(samples, [1.0] * 3); a = look.opacity(samples, 1.0); f = [c[k] * a + f[k] * (1 - a) for k in range(3)] + [a + f[3] * (1 - a)]
                total = [t + v / FINER / FINER for t, v in zip(total, f)]
            out.append(total)
    return out


def reduced(pixels, most):
    """most: of the 7 steps of opacity. The hardware counts what has all 7 as solid, and it would cut into what lies just behind it.
    5 bits for the colour, 3 for how much covers what is behind: light that is only added covers as much as it is bright"""
    cover = [min(1.0, max(p[3], *p[:3])) for p in pixels]; colour = [[min(1.0, c / a) if a > 0.03 else 0.0 for c in p[:3]] for p, a in zip(pixels, cover)]
    seen = [i for i, a in enumerate(cover) if a > 0.07]; order = sorted(seen, key=lambda i: sum(colour[i])); middle = [list(colour[order[(2 * k + 1) * len(order) // 64]]) for k in range(32)]
    near = lambda c: min(range(32), key=lambda k: sum((x - y) ** 2 for x, y in zip(c, middle[k])))
    for _ in range(8):
        sums = [[0.0] * 4 for _ in middle]
        for i in seen:
            s = sums[near(colour[i])]
            for k in range(3): s[k] += colour[i][k] * cover[i]
            s[3] += cover[i]
        middle = [[s[k] / s[3] for k in range(3)] if s[3] else m for s, m in zip(sums, middle)]
    ragged = [0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2]         # spreads what eight steps of opacity cannot show
    texels = [near(colour[i]) | min(most, int(cover[i] * 7 + (ragged[(i // SIZE % 4) * 4 + i % 4] + 0.5) / 8)) << 5 for i in range(SIZE * SIZE)]
    return texels, [round(m[0] * 31) | round(m[1] * 31) << 5 | round(m[2] * 31) << 10 for m in middle]


def sea(shelf):
    """The surface of the sea for gx_ring_*, 128 x 128 of 4 colours that repeat without a seam: as in oceanring() of hires.py, but a quarter as large"""
    pack, files = shelf.get("WaterWave"); w, h, px = G.Texture(pack.get(files["water.bti"]), 0).levels[0]; n = 128
    dot = lambda x, y: px[(y * h // n % h * w + x * w // n % w) * 4] / 255
    level = [(dot(x, y) + dot(x + 47, y + 29)) / 2 for y in range(n) for x in range(n)]
    def wide(v):                                                     # rows become columns
        return [sum(v[y * n + (x + k) % n] for k in range(-12, 12, 2)) / 12 for x in range(n) for y in range(n)]
    level = [a - 0.75 * b for a, b in zip(level, wide(wide(level)))]; order = sorted(level); low, high = order[len(order) * 45 // 100], order[len(order) * 995 // 1000]
    v = [min(3, max(0, round((a - low) / (high - low) * 3))) for a in level]
    colours = [sum(round(c * 31) << 5 * k for k, c in enumerate(q)) for q in ((0.03, 0.50, 0.78), (0.14, 0.64, 0.88), (0.45, 0.85, 0.97), (0.93, 1.0, 1.0))]
    return bytes(v[i] | v[i + 1] << 2 | v[i + 2] << 4 | v[i + 3] << 6 for i in range(0, n * n, 4)), colours


def cloth(text, name, texels, colours):
    text.append("static const uint8_t cloth_picture_%s[] __attribute__((aligned(4))) = {%s};\nstatic const uint16_t cloth_colours_%s[] = {%s};\n" % (name, ",".join(map(str, texels)), name, ",".join(map(str, colours))))


def main():
    out, disc = sys.argv[2], sys.argv[3]; shelf = G.Shelf(disc); text = ["// Made by tools/cards.py\n"]; rows = []
    for name, (model, shapes, *round_one) in {**CARDS, **GLASS}.items():
        reach, pixels = (round_one[0] * 1.03, ball(shelf, model, shapes)) if round_one else picture(shelf, model, shapes)
        if name == "whirl":                                          # the hole, half as large as its model, lies on its middle: at a distance the hardware cannot tell which of the two is nearer
            for i in range(SIZE * SIZE):
                if math.hypot(i % SIZE + 0.5 - SIZE / 2, i // SIZE + 0.5 - SIZE / 2) < 240 / reach * SIZE / 2: pixels[i] = [0.0] * 4
        texels, colours = reduced(pixels, 6 if name == "whirl" or round_one else 7)
        text.append("static const uint8_t card_picture_%s[] __attribute__((aligned(4))) = {%s};\nstatic const uint16_t card_colours_%s[] = {%s};\n" % (name, ",".join(map(str, texels)), name, ",".join(map(str, colours))))
        rows.append("{card_picture_%s, card_colours_%s, %d}" % (name, name, round(reach))); print("%s: %s, %d units, covers %.0f%%" % (name, model, reach, 100 * sum(t >> 5 for t in texels) / 7 / len(texels)))
        if len(sys.argv) > 4:
            import zlib
            rgba = b"".join(b"\0" + b"".join(bytes([(colours[t & 31] >> 5 * k & 31) * 255 // 31 * (t >> 5) // 7 + (90 if (x // 8 + y // 8) % 2 else 50) * (7 - (t >> 5)) // 7 for k in range(3)]) for x, t in enumerate(texels[y * SIZE:y * SIZE + SIZE])) for y in range(SIZE))
            part = lambda k, b: struct.pack(">I", len(b)) + k + b + struct.pack(">I", zlib.crc32(k + b))
            with open(os.path.join(sys.argv[4], "card_%s.png" % name), "wb") as f: f.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">2I5B", SIZE, SIZE, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(rgba)) + part(b"IEND", b""))
    for name, arc in FLAGS.items():
        pack, files = shelf.get(arc); t = G.Texture(pack.get(files[arc.lower() + ".bti"]), 0)
        texels, colours = reduced([[*t.average((x + 0.5) / SIZE, (y + 0.5) / SIZE, 1 / SIZE, 1 / SIZE)[:3], 1.0] for y in range(SIZE) for x in range(SIZE)], 7)
        cloth(text, name, texels, colours); print("%s: %s, cloth" % (name, arc))
    pack, files = shelf.get("SpiderThread"); t = G.Texture(pack.get(files["spiderthread.bti"]), 0)                 # the thread of a web: along the strip, without the clear edges at its sides
    texels, colours = reduced([[v * q[3] for v in q[:3]] + [q[3]] for y in range(SIZE) for x in range(SIZE) for q in [t.average(0.25 + 0.5 * (y + 0.5) / SIZE, (x + 0.5) / SIZE, 0.5 / SIZE, 1 / SIZE)]], 6); cloth(text, "thread", texels, colours)
    texels, colours = sea(shelf); print("sea: %d bytes" % len(texels))
    text.append("static const uint8_t sea_picture[] __attribute__((aligned(4))) = {%s};\nstatic const uint16_t sea_colours[] = {%s};\n" % (",".join(map(str, texels)), ",".join(map(str, colours))))
    text.append("enum { %s };\nstatic const struct { const uint8_t* picture; const uint16_t* colours; int reach; } cards[] = {%s};\n" % (", ".join("CARD_" + n.upper() for n in (*CARDS, *GLASS)), ", ".join(rows)))
    with open(os.path.join(out, "gen", "cards_gen.h"), "w") as f: f.write("".join(text))


if __name__ == "__main__":
    main()
