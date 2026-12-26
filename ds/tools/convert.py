"""Converts levels from a locally built smg-gba ROM into DS display lists, 4bpp textures and a culling tree.
usage: convert.py <galaxy.gba> <symbols from nm> <output dir>"""
import array, collections, os, struct, sys

STAGES = "observatory honeyhive goodegg honeyhive_tower beachbowl freezeflame buoybase deepdark gustygarden astrodome".split()
# See-through textures laid over plain ground that the source data leaves out: {texture: what to put under it}
FILL = {"gustygarden": {144: 145, 147: 145, 148: 145, 153: 145}}
GLASS = 0x80            # segment kind: glass spheres that marble planets break
F = ("points_n tris_n tex_n chunk_n leaf_n lt_n rank_n points tris tex chunks lto lt ranks rank_tris tw ts sky gc grav cc cols nc nodes "
     "oc objs start_n starts").split()
GAME_BASE = 0x8000000
FIFO_COLOR, FIFO_TEXCOORD, FIFO_VTX16, FIFO_TEX, FIFO_PLTT, FIFO_BEGIN = 0x20, 0x22, 0x23, 0x2A, 0x2B, 0x40
FIFO_XY, FIFO_XZ, FIFO_YZ, FIFO_DIFF = 0x25, 0x26, 0x27, 0x28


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


class Textures:
    def __init__(self, rom, palette):
        self.rom, self.pal, self.ids, self.texels, self.palettes = rom, palette, {}, bytearray(), bytearray()
        self.tints, self.fill = {}, {}

    def raw(self, address): return self.rom[address - GAME_BASE:address - GAME_BASE + 1024]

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
        to = {c: 1 + min(range(len(chosen)), key=lambda k: dist(c, chosen[k])) for c in hist}
        return [0 if c is None else to[c] for c in cols], chosen

    def colours(self, raw, small):
        cols = [self.pal[i] if i else None for i in raw]
        if not small: return cols
        out = []
        for y in range(0, 32, 2):
            for x in range(0, 32, 2):
                four = [cols[(y + j) * 32 + x + i] for j in (0, 1) for i in (0, 1)]; four = [self.rgb(c) for c in four if c is not None]
                out.append(None if len(four) < 2 else sum((sum(c[k] for c in four) + len(four) // 2) // len(four) << 5 * k for k in range(3)))
        return out

    def palette(self, cols):
        self.palettes += struct.pack("<16H", *([0] + cols + [0] * (15 - len(cols))))
        return len(self.palettes) // 16 - 2

    def get(self, address, alpha=False, water=None, small=False):
        """Returns (TEXIMAGE_PARAM, PLTT_BASE) for the 32x32 8bpp texture at a cartridge address.
        water: address of the same picture seen through water; small: at half size, for the distance."""
        raw = self.raw(address)
        if raw in self.fill: raw = bytes(a or b for a, b in zip(raw, self.fill[raw]))
        if (raw, small) not in self.ids:
            index, cols = self.quantise(self.colours(raw, small)); at = len(self.texels)
            self.texels += bytes(index[i] | index[i + 1] << 4 for i in range(0, len(index), 2))
            size = 1 if small else 2
            self.ids[raw, small] = (at >> 3 | 3 << 16 | size << 20 | size << 23 | 3 << 26, self.palette(cols), index, len(cols))
        param, pal, index, n = self.ids[raw, small]
        if water and water != address:
            if (raw, small, water) not in self.tints:
                seen = [[] for _ in range(n)]
                for i, c in zip(index, self.colours(self.raw(water), small)):
                    if i and c is not None: seen[i - 1].append(self.rgb(c))
                self.tints[raw, small, water] = self.palette([sum(sum(c[k] for c in s) // len(s) << 5 * k for k in range(3)) if s else 0 for s in seen])
            pal = self.tints[raw, small, water]
        return param | alpha << 29, pal     # only marked triangles have holes; elsewhere index 0 is black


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
    def __init__(self, lists, points): self.lists, self.points, self.at, self.uv, self.count = lists, points, None, None, 0

    def corner(self, c, textured):
        p, u, v = c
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
    """faces: (texture param, palette, flat colour or None, [(point, u, v)] * 3), already front-facing.
    Returns the number of vertices sent."""
    groups = collections.defaultdict(list)
    for tex, pal, flat, verts in faces:
        groups[tex, pal, -1 if flat is None else flat].append(tuple(c if flat is None else (c[0], 0, 0) for c in verts))
    pen = Pen(lists, points)
    for (tex, pal, flat), tris in sorted(groups.items()):
        lists.add(FIFO_TEX, tex)
        if tex: lists.add(FIFO_PLTT, pal)
        lists.add(FIFO_COLOR, 0x7FFF if flat < 0 else flat)
        strips = make_strips(tris)
        if collections.Counter(rotated(t) for s in strips for t in triangles_of(s)) != collections.Counter(map(rotated, tris)):
            sys.exit("strips do not match the triangles they were made from")
        single = [s for s in strips if len(s) == 3]
        if single: lists.add(FIFO_BEGIN, 0)
        for s in single:
            for c in s: pen.corner(c, flat < 0)
        for s in strips:
            if len(s) == 3: continue
            lists.add(FIFO_BEGIN, 2)
            for c in s: pen.corner(c, flat < 0)
    return pen.count


def convert_mesh(rom, base, far, textures, scrolls):
    h = dict(zip(F, struct.unpack_from("<28I", rom, base)))
    shift = rom[base + 151]
    pts = list(struct.iter_unpack("<3h", rom[base + h["points"]:base + h["points"] + 6 * h["points_n"]]))
    tex = struct.unpack_from("<%dI" % (2 * h["tex_n"]), rom, (base + h["tex"]) & 0xFFFFFFFF)
    record = None
    if far and struct.unpack_from("<H", rom, base + 186)[0] & 8:
        table = struct.unpack_from("<I", rom, base + h["tex"] - 8)[0] - GAME_BASE
        record = struct.unpack_from("<%dI" % h["tex_n"], rom, table)
    first = struct.unpack_from("<%dH" % (h["leaf_n"] + 1), rom, base + h["lto"])
    rank = struct.unpack_from("<%dH" % h["lt_n"], rom, base + h["ranks"])
    rank_tris = struct.unpack_from("<%dH" % (h["rank_n"] // 3), rom, base + h["rank_tris"])
    water = struct.unpack_from("<%dH" % h["tex_n"], rom, base + h["tw"]) if h["tw"] else range(h["tex_n"])
    lists, first_segment, segments, drawn, sent = Lists(), [], [], 0, 0
    for leaf in range(h["leaf_n"]):
        first_segment.append(len(segments)); groups = collections.defaultdict(list)
        for j in range(first[leaf], first[leaf + 1]):
            t = base + h["tris"] + 24 * rank_tris[rank[j]]
            v = struct.unpack_from("<HhhHhhHhhHB", rom, t)
            n = v[9] & 0x3FF; missions = v[9] >> 10; kind = 0
            if missions == 63: missions = 0       # all of them
            if v[10] & 4:
                speed = struct.unpack_from("<2h", rom, base + h["ts"] + 4 * n)
                if speed not in scrolls: scrolls.append(speed)
                kind = scrolls.index(speed) + 1
            if v[10] & 8 and missions == 2: kind |= GLASS
            verts = [(v[0], v[1], v[2]), (v[6], v[7], v[8]), (v[3], v[4], v[5])]
            if record and record[n] & 0x80000000:
                face = 0, 0, textures.pal[record[n] & 255], verts
            else:
                if far: verts = [(p, u >> 1, w >> 1) for p, u, w in verts]
                param, pal = textures.get(tex[2 * n], v[10] >> 3 & 1, tex[2 * water[n]] if v[10] & 1 else None, far)
                if kind & 7: param |= 1 << 30     # texture coordinates go through the texture matrix
                face = param, pal, None, verts
            groups[kind, missions].append(face)
        for (kind, missions), faces in sorted(groups.items()):
            start = len(lists.words); sent += emit(lists, faces, pts); lists.flush(); drawn += len(faces)
            segments.append(struct.pack("<IHBB", start, len(lists.words) - start, missions, kind))
    first_segment.append(len(segments))
    chunks = b"".join(rom[base + h["chunks"] + 32 * i:base + h["chunks"] + 32 * i + 16] for i in range(h["chunk_n"]))
    return [chunks, struct.pack("<%dH" % len(first_segment), *first_segment).ljust(len(first_segment) * 2 + 3 & ~3, b"\0"),
            b"".join(segments), lists.words.tobytes()], h, shift, drawn, sent


def main():
    rom = open(sys.argv[1], "rb").read()
    sym = {p[2]: int(p[0], 16) - GAME_BASE for p in map(str.split, open(sys.argv[2])) if len(p) == 3}
    out = sys.argv[3]; os.makedirs(out, exist_ok=True)
    palette = struct.unpack_from("<256H", rom, sym["game_palette"])
    only = sys.argv[4:] or STAGES
    for name in only:
        textures = Textures(rom, palette)
        base = sym["stage_" + name]
        scrolls = []
        h = struct.unpack_from("<28I", rom, base); tex_at = lambda t: struct.unpack_from("<I", rom, (base + h[9] + 8 * t) & 0xFFFFFFFF)[0]
        for over, under in FILL.get(name, {}).items(): textures.fill[textures.raw(tex_at(over))] = textures.raw(tex_at(under))
        near, h, shift, drawn, sent = convert_mesh(rom, base, False, textures, scrolls)
        far, far_shift = [b""] * 4, shift
        if "stage_%s_far" % name in sym: far, _, far_shift, _, _ = convert_mesh(rom, sym["stage_%s_far" % name], True, textures, scrolls)
        if len(scrolls) > 4: sys.exit("too many scrolling speeds")
        if len(textures.texels) > 0x40000 or len(textures.palettes) > 0xF800: sys.exit("%s: textures too large" % name)
        parts = near + far + [bytes(textures.palettes), bytes(textures.texels)]
        at, offsets = 128, []
        for p in parts: offsets.append(at); at += len(p)
        head = struct.pack("<4s10I", b"SMG2", *offsets)
        head += struct.pack("<6I", shift, far_shift, len(near[0]) // 16, len(far[0]) // 16, len(textures.palettes), len(textures.texels))
        head += struct.pack("<8h", *(sum(scrolls, ()) + (0,) * (8 - 2 * len(scrolls))))
        open(os.path.join(out, name + ".bin"), "wb").write(head.ljust(128, b"\0") + b"".join(parts))
        print("%-16s %5d tris, %4.2f vertices each, geometry %4d KB, segments %d+%d, textures %3d = %3d KB VRAM, palettes %d KB, scroll %s" % (
            name, drawn, sent / drawn, sum(map(len, near + far)) >> 10, len(near[2]) // 8, len(far[2]) // 8,
            len(textures.ids), len(textures.texels) >> 10, len(textures.palettes) >> 10, scrolls), flush=True)


main()
