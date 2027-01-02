"""Each galaxy's own sky, painted from the original's model on the disc: all around at once, 512 x 256 pixels of 256 colours.
python3 skies.py <repository> <nitro folder> <disc files> <build/sky> [png folder]"""
import array, math, multiprocessing, os, re, struct, sys, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
WIDE, HIGH, FACE = 512, 256, 384
OLD = {"observatory": "AstroGalaxy", "honeyhive": "HoneyBeeKingdomGalaxy", "goodegg": "EggStarGalaxy", "beachbowl": "HeavenlyBeachGalaxy", "freezeflame": "IceVolcanoGalaxy",
       "buoybase": "OceanFloaterLandGalaxy", "deepdark": "OceanPhantomCaveGalaxy", "gustygarden": "CosmosGardenGalaxy"}      # the levels that the engine brought along
INSIDE = {"galaxyreactor_sun": "KoopaVS3HoleSunInsidePlanet"}      # a place in a level with a sky of its own: the last planet lies inside a sun
POLE = math.radians(48.2)      # that one has holes straight above and below: its picture lies on its side, one pole so far to the right of forwards, where it is whole
SKIES = re.compile(r"Sky$|SkyA$|^VR"); AIRS = re.compile(r"Air$")


def sky_of(dump, galaxy):
    """The sky that most of the galaxy's missions have; where there is none, the dome of air around its rooms"""
    names = [o["name"] for o in galaxy.build()["objects"]]
    for look in (SKIES, AIRS):
        for name in names:
            if look.search(name) and os.path.exists(os.path.join(sys.argv[3], "ObjectData", name + ".arc")): return name
    return None


# directions of a cube: right, down, forwards (x, y, z of the disc)
FACES = [((-1, 0, 0), (0, -1, 0), (0, 0, 1)), ((0, 0, -1), (0, -1, 0), (-1, 0, 0)), ((1, 0, 0), (0, -1, 0), (0, 0, -1)), ((0, 0, 1), (0, -1, 0), (1, 0, 0)),
         ((-1, 0, 0), (0, 0, 1), (0, 1, 0)), ((-1, 0, 0), (0, 0, -1), (0, -1, 0))]


def around(name):
    """The sky as rows of (r, g, b) 0..1; up is the first row, the middle column is forwards (+z), further columns lie to the right"""
    import menu; from common import Dump; menu.H.dump = Dump(sys.argv[3])
    what, _, _ = menu.scene(name); scratch = os.path.join(sys.argv[2], "sky_" + name); f = FACE / 2
    ask = [([[f * r[k] + f * d[k] for k in range(3)], [f * u[k] + f * d[k] for k in range(3)], list(d)], FACE, FACE, 2) for r, u, d in FACES]
    faces = menu.paint(sys.argv[4], scratch, what, ask); rows = []
    for y in range(HIGH):
        lat = math.pi * (0.5 - (y + 0.5) / HIGH); c, s = math.cos(lat), math.sin(lat); row = []
        for x in range(WIDE):
            lon = 2 * math.pi * ((x + 0.5) / WIDE - 0.5); v = (-c * math.sin(lon), s, c * math.cos(lon))
            if name in INSIDE.values(): v = (-v[0] * math.cos(POLE) - v[1] * math.sin(POLE), v[2], -v[0] * math.sin(POLE) + v[1] * math.cos(POLE))
            r, u, d = max(FACES, key=lambda a: sum(p * q for p, q in zip(a[2], v))); z = sum(p * q for p, q in zip(d, v)); n = FACES.index((r, u, d))
            px = min(FACE - 1.001, max(0, f + f * sum(p * q for p, q in zip(r, v)) / z - 0.5)); py = min(FACE - 1.001, max(0, f + f * sum(p * q for p, q in zip(u, v)) / z - 0.5))
            ix, iy = int(px), int(py); a, b = px - ix, py - iy; at = 3 * (iy * FACE + ix); q = faces[n]; ex = 3; ey = 3 * FACE
            row.append([(q[at + k] * (1 - a) + q[at + ex + k] * a) * (1 - b) + (q[at + ey + k] * (1 - a) + q[at + ey + ex + k] * a) * b for k in range(3)])
        rows.append(row)
    # the picture repeats upwards too: towards both poles it runs into the same colour
    pole = [sum(rows[y][x][k] for y in (0, HIGH - 1) for x in range(0, WIDE, 4)) / (WIDE // 2) for k in range(3)]
    for y in range(HIGH):
        far = min(y, HIGH - 1 - y); w = max(0.0, 1 - far / 26) ** 1.5
        if w: rows[y] = [[p[k] * (1 - w) + pole[k] * w for k in range(3)] for p in rows[y]]
    return rows


def colours_of(rows, most):
    """The colours for it: boxes are split where they are the most uneven"""
    count = {}
    for row in rows:
        for p in row: key = tuple(min(63, int(v * 63.99)) for v in p); count[key] = count.get(key, 0) + 1
    def box(points):
        n = sum(w for _, w in points); mean = [sum(p[k] * w for p, w in points) / n for k in range(3)]; uneven = [sum((p[k] - mean[k]) ** 2 * w for p, w in points) for k in range(3)]
        return [max(uneven), uneven.index(max(uneven)), mean, points]
    boxes = [box(list(count.items()))]
    while len(boxes) < most:
        b = max(boxes, key=lambda b: b[0])
        if b[0] <= 0: break
        boxes.remove(b); k, middle = b[1], b[2][b[1]]; boxes += [box([p for p in b[3] if p[0][k] <= middle]), box([p for p in b[3] if p[0][k] > middle])]
    return [[v / 63 for v in b[2]] for b in boxes]


BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def sky(name):
    rows = around(name); palette = colours_of(rows, 255); words = [0] + [sum(min(31, round(v * 31)) << 5 * k for k, v in enumerate(c)) for c in palette]; near = {}; out = bytearray()
    for y, row in enumerate(rows):
        for x, p in enumerate(row):
            shift = (BAYER[(y & 3) * 4 + (x & 3)] - 7.5) / 16 / 48; key = tuple(int((v + shift) * 96) for v in p)
            if key not in near: near[key] = 1 + min(range(len(palette)), key=lambda i: sum((palette[i][k] - (key[k] + 0.5) / 96) ** 2 for k in range(3)))
            out.append(near[key])
    words += [0] * (256 - len(words))
    with open(os.path.join(sys.argv[2], "skies", name.lower() + ".bin"), "wb") as f: f.write(struct.pack("<256H", *words) + out)
    if len(sys.argv) > 5:
        part = lambda k, b: struct.pack(">I", len(b)) + k + b + struct.pack(">I", zlib.crc32(k + b)); rgb = [bytes((w >> 5 * k & 31) * 255 // 31 for k in range(3)) for w in words]
        with open(os.path.join(sys.argv[5], "sky_%s.png" % name), "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">2I5B", WIDE, HIGH, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(b"".join(b"\0" + b"".join(rgb[i] for i in out[y * WIDE:(y + 1) * WIDE]) for y in range(HIGH)))) + part(b"IEND", b""))
    return "%s: %d colours" % (name, len(palette))


if __name__ == "__main__":
    args = sys.argv; folder, disc = args[2], args[3]; os.makedirs(os.path.join(folder, "skies"), exist_ok=True)
    sys.argv = [args[0], args[1], os.path.join(folder, "none"), "none"]; import galaxy as G                       # noqa: E402  (it reads the arguments)
    dump = G.Shelf(disc).dump; sys.argv = args; levels = {**OLD, **{k: v["galaxy"] for k, v in G.settings()["levels"].items()}}
    has = {level: sky_of(dump, G.Galaxy(dump, galaxy)) for level, galaxy in levels.items()}
    has.update(INSIDE); wanted = sorted({s for s in has.values() if s})
    if os.environ.get("ONLY"): wanted = [w for w in wanted if w in os.environ["ONLY"].split()]
    with multiprocessing.Pool(int(os.environ.get("JOBS", 4))) as pool:
        for line in pool.imap_unordered(sky, wanted): print(line)
    with open(os.path.join(folder, "skies.h"), "w") as f:
        f.write("// Made by tools/skies.py: which sky each level has\n#define SKIES %s\n" % " ".join('{"%s", "%s"%s},' % (k, v.lower(), ", 1" * (k in INSIDE)) for k, v in has.items() if v))
        f.write("#define SKY_LIES %.5ff, %.5ff\n" % (math.cos(POLE), math.sin(POLE)))
