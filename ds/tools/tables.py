"""Lists the levels made by galaxy.py in the game's tables: their data and names, the pictures of those names, the opening
flights, and the new objects. The GBA build's own tables are copied and get longer.
usage: tables.py <project folder> <build folder> <symbols of the GBA build> [disc folder]     writes <build folder>/gen/"""
import json, math, os, re, struct, sys

ROOT, OUT = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import ui_lyt                                                                                # noqa: E402
from buttons import doubled                                                                   # noqa: E402
from common import Dump                                                                      # noqa: E402
from galaxy import ORIG, bring_near, settings, thwomps                                                          # noqa: E402
from stages_galaxy import Galaxy                                                             # noqa: E402
from ui_art import SHAPES, UI, ArtList, hide, index_px, name_plate, only, pieces_loose, pieces_strict, quant_cols, tiles_of, unit_cols   # noqa: E402
from ui_data import Context                                                                  # noqa: E402
from ui_headers_anim import CameraAnim, arc_find_name, cam_samples                           # noqa: E402

DISC = sys.argv[4] if len(sys.argv) > 4 else os.path.join(ROOT, ORIG)
MADE, GEN = os.path.join(ROOT, "build", "constructed", "src"), os.path.join(OUT, "gen")
KINDS = {None: "NORMAL", "": "NORMAL", "Red": "COMET_RED", "Dark": "COMET_DARK", "Ghost": "COMET_GHOST", "Quick": "COMET_QUICK",
         "Purple": "COMET_PURPLE", "Black": "COMET_PURPLE"}
MOST_MISSIONS = 7                                # GalaxyInfo has room for these


def read(path):
    with open(path) as f: return f.read()


def write(path, data):
    path = os.path.join(GEN, path); os.makedirs(os.path.dirname(path), exist_ok=True); data = data if isinstance(data, bytes) else data.encode()
    if os.path.exists(path) and open(path, "rb").read() == data: return
    with open(path, "wb") as f: f.write(data)


def macro(text, name):
    m = re.search(r"^#define %s (.*)$" % name, text, re.M); return m.group(1).strip() if m else None


def before(text, table, rows):
    """Adds rows at the end of a C table (or of an enum, whose last name then stays last)"""
    i = text.index(table); i = text.index("\n}", i) + 1
    return text[:i] + rows + text[i:]


class TextBank:
    """Tiles of the texts in the form ui_text_copy_tiles reads: magic, number of references, number of tiles, references, tiles"""
    def __init__(self, rom, at):
        self.magic, refs, tiles = struct.unpack_from("<3I", rom, at); start = at + (12 + refs * 2 + 3 & ~3)
        self.refs = list(struct.unpack_from("<%dH" % refs, rom, at + 12)); self.tiles = [rom[start + 32 * i:start + 32 * i + 32] for i in range(tiles)]
        self.known = {t: i for i, t in enumerate(self.tiles)}

    def add(self, data):
        for i in range(0, len(data), 32):
            t = bytes(data[i:i + 32])
            if t not in self.known: self.known[t] = len(self.tiles); self.tiles.append(t)
            self.refs.append(self.known[t])

    def data(self):
        head = struct.pack("<3I", self.magic, len(self.refs), len(self.tiles)) + struct.pack("<%dH" % len(self.refs), *self.refs)
        return head.ljust(len(head) + 3 & ~3, b"\0") + b"".join(self.tiles)


def without_boxes(text):
    """The GBA build's pictures of the race (3, 2, 1, GO!, lost) end with a box of plain colour. Their last pieces hold only that"""
    for name, pieces, kept in (("RACE3", 6, 4), ("RACE2", 6, 4), ("RACE1", 6, 4), ("RACEGO", 6, 4), ("RACELOSE", 12, 6)):
        text, n = re.subn(r"(\[HUD_ART_%s\] = \{ \d+, )%d," % (name, pieces), r"\g<1>%d," % kept, text)
        if n != 1: sys.exit("HUD_ART_%s has changed" % name)
    return text


def bank_colours(palette, bank): return unit_cols([tuple((c >> k & 31) * 255 / 31 for k in (0, 5, 10)) for c in palette[bank * 16 + 1:bank * 16 + 16]])


class Pictures:
    """New texts next to one of the GBA build's lists of them, in the colours of a text that is already there"""
    def __init__(self, header, prefix, struct_name, rom, sym, text, palette, split, relative):
        self.header, self.prefix, self.row, self.split, self.relative = header, prefix, struct_name, split, relative
        self.bank, self.palette = TextBank(rom, sym[text]), struct.unpack_from("<256H", rom, sym[palette]); self.names, self.pieces, self.arts = [], [], []
        i = header.index("static const %sPiece " % prefix); self.first = header[i:header.index("\n};", i)].count("\n    {")

    def fields(self, name): return [int(v) for v in re.search(r"\[%s\] = \{ (.*?) \}" % re.escape(name), self.header).group(1).split(",")]

    def add(self, name, art, like):
        """like: the numbers of an existing text; the new one gets its bank and slot"""
        idx = index_px(art, bank_colours(self.palette, like[2])); start, first = len(self.bank.refs), self.first + len(self.pieces)
        for x, y, w, h in self.split(art.w, art.h):
            shape, size = SHAPES[w, h]; tile = len(self.bank.refs) - (start if self.relative else 0)
            self.pieces.append("    { %d, %d, 0, %d, %d },\n" % (tile, shape << 2 | size, x, y)); self.bank.add(tiles_of(idx, art.w, art.h, x, y, w, h))
        count = len(self.bank.refs) - start; self.names.append("    %s,\n" % name)
        self.arts.append("    [%s] = { %d, %d, %d, %d, %d, %d, %d, %d },\n" % (name, first, len(self.pieces) + self.first - first, like[2], like[3], art.w, art.h, count, start * 32))
        return count

    def text(self):
        t, count = self.header, self.prefix.upper() + "_ART_COUNT"
        t = t.replace("    %s\n" % count, "".join(self.names) + "    %s\n" % count, 1)
        t = before(t, "static const %sPiece " % self.prefix, "".join(self.pieces)); return before(t, "static const %sArt " % self.prefix, "".join(self.arts))


OFFSETS = [7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 21, 23, 25, 27, 29, 30, 31, 33, 35, 44, 45, 47, 48, 50]      # words of StageHeader


def slim(folder, name):
    """A level without what convert.py has already turned into the DS file: triangles, pictures and their order. Writes <name>.slim.bin"""
    with open(os.path.join(folder, name + ".bin"), "rb") as f: b = bytearray(f.read())
    first, end = struct.unpack_from("<I", b, 4 * 8)[0], struct.unpack_from("<I", b, 4 * 21)[0]
    later = [v for v in (struct.unpack_from("<I", b, 4 * w)[0] for w in OFFSETS if w not in (8, 9, 10, 11, 12, 13, 14, 15, 16, 44, 45)) if v > first]
    end = min(later) if later else len(b); gone = end - first & ~15             # alignment stays

    def move(at):
        v = struct.unpack_from("<I", b, at)[0]
        if v >= first: struct.pack_into("<I", b, at, v - gone if v >= end else 0)
    count, gravities = struct.unpack_from("<2I", b, 4 * 18)
    for i in range(count):
        if b[gravities + 80 * i] == 8: move(gravities + 80 * i + 44)            # GRAV_WIRE: where its points are
    for w in (47, 48):
        grid = struct.unpack_from("<I", b, 4 * w)[0]
        if grid: move(grid + 20); move(grid + 24)
    for w in OFFSETS: move(4 * w)
    for w in (1, 2, 3, 4, 5, 6): struct.pack_into("<I", b, 4 * w, 0)
    with open(os.path.join(folder, name + ".slim.bin"), "wb") as f: f.write(b[:first] + b[first + gone:])


def facing(t):
    """The direction a triangle faces, 16384 long, the way movers.c works it out"""
    e, f = [t[k + 3] - t[k] for k in range(3)], [t[k + 6] - t[k] for k in range(3)]
    n = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]]; long = sum(x * x for x in n) ** 0.5
    return [round(x * 16384 / long) for x in n] if long else [0, 16384, 0]


PART_SOUNDS = {"KoopaVS1PartsMoveStepA": 1, "KoopaVS1PartsMoveStepB": 1, "KoopaVS1PartsRotateMoveStepA": 2, "KoopaVS1PartsRotateMoveStepB": 2}     # part_sounds in moving_parts.c


def drop_rows(stage, found):
    return ["    { { %d, %d, %d }, { %d, %d, %d }, { %d, %d, %d }, %s, %d, %d, %d, %d, %d }," % (*t["pos"], *t["up"], *t["front"], stage, t["height"], t["wait"], t["start"], t["scale"], t["missions"]) for t in found]


def moving_parts(names, first_stage, dump):
    """The platforms of all new levels as C tables, from what galaxy.py found"""
    out = ["typedef struct { const uint8_t* figure; uint16_t first, count, attribute; int16_t reach, lo[3], hi[3]; uint8_t size; } PartShape;",
           "typedef struct { int32_t pos[3]; int16_t up[3], front[3], shape, rail, turn, angle, stop, appear, start, second; uint8_t axis, again, wait, missions, sound; } MovingPart;"]
    carried, rides, drops = [], [], drop_rows("STAGE_BEACHBOWL", thwomps(Galaxy(dump, "HeavenlyBeachGalaxy").build()))
    solid, owns, shapes, places, firsts = [], [], [], [], [0]          # owns: attributes that single triangles have beside those of the whole
    for name in names:
        with open(os.path.join(OUT, name, "movers.json")) as f: found = json.load(f)
        for p in found["places"]:
            row = "    { { %d, %d, %d }, { %d, %d, %d }, { %d, %d, %d }, " % (*p["pos"], *p["up"], *p["front"])
            places.append(row + ", ".join(str(v) for v in (p["shape"] + len(shapes), p["rail"], p["turn"], p["angle"], p["stop"], p["appear"], p["start"], p.get("second", -1), p["axis"], p["again"], p["wait"], p["missions"], PART_SOUNDS.get(p.get("name"), 0))) + " },")
        carried += ["    { %d, %d, { %d, %d, %d } }," % (len(firsts) - 1, number, *at) for number, at in found.get("riders", ())]; rides.append(len(found.get("riders", ())))
        drops += drop_rows(first_stage + len(firsts) - 1, found.get("thwomps", ()))
        for w in found["shapes"]:
            shapes.append("    { %s, %d, %d, %d, %d, { %d, %d, %d }, { %d, %d, %d }, %d }," % ("figure_" + w["figure"] if w["figure"] else "0", len(solid), len(w["solid"]), w["attribute"], w["reach"], *(f([t[a + 3 * k] for t in w["solid"] for k in range(3)] or [0]) for f in (min, max) for a in range(3)), w["size"])); solid += w["solid"]; owns += w.get("own", [0] * len(w["solid"]))
        firsts.append(len(places))
        if len(found["shapes"]) > 24: sys.exit("%s has more shapes of moving platforms than PART_SHAPES in moving_parts.c" % name)
    if len(solid) > 65535: sys.exit("too many solid triangles in the platforms that move")
    out += ["#define PART_STAGE_FIRST %d" % first_stage, "#define PARTS_MOST %d" % max(b - a for a, b in zip(firsts, firsts[1:])), "static const int16_t part_solid[][9] = {"]
    out += ["    { %s }," % ", ".join(map(str, t)) for t in solid] + ["};", "static const int16_t part_facing[][4] = {"] + ["    { %d, %d, %d, %d }," % (*facing(t), own) for t, own in zip(solid, owns)] + ["};", "static const PartShape part_shapes[] = {"] + shapes + ["};", "static const MovingPart moving_parts[] = {"]
    out += places + ["};", "static const uint16_t part_first[] = { %s };" % ", ".join(map(str, firsts)), "// Gravity that goes along with a platform: the level's number from PART_STAGE_FIRST on, the platform's, the middle of the gravity",
                     "typedef struct { int16_t level, part; int32_t at[3]; } PartRider;", "#define RIDERS_MOST %d" % max([1, *rides]), "static const PartRider part_riders[] = {"] + (carried or ["    { -1, 0, { 0, 0, 0 } },"]) + ["};"]
    out += ["typedef struct { int32_t pos[3]; int16_t up[3], front[3], stage, height, wait, start; uint8_t scale, missions; } Thwomp;", "static const Thwomp thwomps[] = {"] + drops + ["};"]
    return "\n".join(out) + "\n"


RING_STEP, RING_HALF, RING_WIDE = 400.0, 1200.0, 12        # units from row to row of a ring of water; half its width where a point of its path says 12


def along(rail):
    """The path of a rail as closely spaced points: (place, how far from the start, width)"""
    points, out, far = rail["points"], [], 0.0; pairs = list(zip(points, points[1:] + points[:1]))[:None if rail["closed"] == "CLOSE" else -1]
    for a, b in pairs:
        w = [p["args"][1] if p["args"][1] >= 0 else RING_WIDE for p in (a, b)]
        for k in range(65):
            t = k / 64; u = 1 - t; p = [u ** 3 * h + 3 * u * u * t * i + 3 * u * t * t * j + t ** 3 * l for h, i, j, l in zip(a["pos"], a["ctrl_out"], b["ctrl_in"], b["pos"])]
            if out: far += math.dist(out[-1][0], p)
            if k or not out: out.append((p, far, w[0] + (w[1] - w[0]) * t))
    return out


def rings(levels, first_stage, dump):
    """The rings of water that rays swim in, and the races on them, for rides.c, in the game's directions: (-x, z, y)"""
    points, rows, ways, spots = [], [], [], []
    names = {"start": "\u30b9\u30bf\u30fc\u30c8\u4f4d\u7f6e\uff08\u30b5\u30fc\u30d5\u30a3\u30f3\uff09", "warp": "\u30ef\u30fc\u30d7\u4f4d\u7f6e\uff08\u30b5\u30fc\u30d5\u30a3\u30f3\uff09",
             "after": "\u30ec\u30fc\u30b9\u7d42\u4e86\u5f8c\u4f4d\u7f6e", "coach": "\u30b3\u30fc\u30c1\u30ec\u30fc\u30b9\u7d42\u4e86\u5f8c\u4f4d\u7f6e"}      # places that the disc has names for
    for i, what in enumerate(levels.values()):
        race = "SurfRay" in what.get("rides", ())
        if not race and not what.get("swim"): continue                                 # swim: only its water
        data = bring_near(Galaxy(dump, what["galaxy"]).build(), what); spot = {}
        for o in data["objects"]:
            if o["name"] != "GeneralPos": continue
            rx, ry = (math.radians(v) for v in o["world"]["rot"][:2]); x, y, z = math.cos(rx) * math.sin(ry), -math.sin(rx), math.cos(rx) * math.cos(ry); a = math.radians(o["world"]["rot"][2])
            front = (math.cos(a) * x - math.sin(a) * y, math.sin(a) * x + math.cos(a) * y, z); p = o["world"]["pos"]
            spot.update({k: "{ { %d, %d, %d }, { %d, %d, %d } }" % (-p[0], p[2], p[1], *(round(16384 * v) for v in (-front[0], front[2], front[1]))) for k, n in names.items() if n in o["fields"].values()})
        if race: spots.append("    { %d, %d, %s }," % (first_stage + i, what.get("limit", 0), ", ".join(".%s = %s" % s for s in sorted(spot.items()))))
        for o in data["objects"]:
            if o["name"] not in ("OceanRing", "OceanRingAndFlag"): continue
            rail = data["rails"][o["rail"]]; fine = along(rail); closed = rail["closed"] == "CLOSE"; n = round(fine[-1][1] / RING_STEP); at, path = 0, []
            for k in range(n + (not closed)):
                while at < len(fine) - 2 and fine[at + 1][1] < k * fine[-1][1] / n: at += 1
                (p, d, w), (q, e, v) = fine[at:at + 2]; t = min(1.0, (k * fine[-1][1] / n - d) / (e - d) if e > d else 0.0); path.append([x + (y - x) * t for x, y in zip(p, q)] + [RING_HALF * (w + (v - w) * t) / RING_WIDE])
            middle = [round((min(p[a] for p in path) + max(p[a] for p in path)) / 2) for a in range(3)]
            for w in data["rails"] if race else ():                                      # the race on it: from its first row to its last, one way or the other
                if w["args"][0] not in (3, 4) or w["closed"] == "CLOSE" or not closed: continue
                near = lambda p: min(range(n), key=lambda k: math.dist(path[k][:3], p)); a, b, c = (near(w["points"][k]["pos"]) for k in (0, 1, -1)); way = 1 if (b - a) % n < n / 2 else -1
                ways.append("    { %d, %d, %d, %d }," % (len(rows), a, (c - a) * way % n, way))
            rows.append("    { %d, %d, %d, %d, %d, { %d, %d, %d } }," % (first_stage + i, len(points), len(path), closed, o["args"][0], -middle[0], middle[2], middle[1]))
            points += ["    { %d, %d, %d, %d }," % (round(middle[0] - p[0]), round(p[2] - middle[2]), round(p[1] - middle[1]), round(p[3])) for p in path]
    return "\n".join(["#define RING_STEP %d" % RING_STEP, "typedef struct { int16_t stage; uint16_t first, count; int16_t closed, kind; int32_t at[3]; } RingCourse;", "static const RingCourse ring_courses[] = {"] + rows +
                     ["};", "typedef struct { int16_t course, start, rows, way; } RingRace;", "static const RingRace ring_races[] = {"] + ways + ["};",
                      "typedef struct { int32_t at[3]; int16_t front[3]; } SurfSpot;", "typedef struct { int16_t stage, limit; SurfSpot after, coach, start, warp; } SurfPlaces;", "static const SurfPlaces surf_places[] = {"] + spots + ["};", "static const int16_t ring_points[][4] = {"] + points + ["};"]) + "\n"


def ocean_balls(levels, first_stage, dump):
    """Seas that are a ball in space, for ocean_ring.c: where the middle is, and how far out the water goes"""
    rows = ["    { %d, { %d, %d, %d }, %d }," % (first_stage + i, -o["world"]["pos"][0], o["world"]["pos"][2], o["world"]["pos"][1], round(100 * o["world"]["scale"][0])) for i, what in enumerate(levels.values()) if what.get("ocean")
            for o in bring_near(Galaxy(dump, what["galaxy"]).build(), what)["objects"] if o["name"] == "OceanSphere"]
    return "\n".join(["typedef struct { int16_t stage; int32_t at[3], radius; } OceanBall;", "static const OceanBall ocean_balls[] = {"] + rows + ["};"]) + "\n"


def clean_places(levels, first_stage, dump):
    """Where Mario stands before and after the robot's half minute (cleanup.c), and which of its texts (ROBOTS in scenes.py) it says there"""
    names = {"before": "\u30d0\u30c8\u30eb\u30b7\u30c3\u30d7\u30fb\u30bf\u30a4\u30e0\u30a2\u30bf\u30c3\u30af\u524d\u4f4d\u7f6e", "after": "\u30d0\u30c8\u30eb\u30b7\u30c3\u30d7\u30fb\u30bf\u30a4\u30e0\u30a2\u30bf\u30c3\u30af\u5f8c\u4f4d\u7f6e"}; rows = []
    for i, what in enumerate(levels.values()):
        if what.get("hooks", {}).get("before_player") != "clean_tick": continue
        spot = {}
        for o in bring_near(Galaxy(dump, what["galaxy"]).build(), what)["objects"]:
            if re.fullmatch("BombTimeAttack.*Planet", o["name"]): p = o["world"]["pos"]; spot["middle"] = ".middle = { %d, %d, %d }" % (-p[0], p[2], p[1])
            if o["name"] != "GeneralPos": continue
            rx, ry, rz = (math.radians(v) for v in o["world"]["rot"]); x, y, z = math.cos(rx) * math.sin(ry), -math.sin(rx), math.cos(rx) * math.cos(ry)
            front = (math.cos(rz) * x - math.sin(rz) * y, math.sin(rz) * x + math.cos(rz) * y, z); p = o["world"]["pos"]
            spot.update({k: ".%s = { { %d, %d, %d }, { %d, %d, %d } }" % (k, -p[0], p[2], p[1], *(round(16384 * v) for v in (-front[0], front[2], front[1]))) for k, n in names.items() if n in o["fields"].values()})
        rows.append("    { %d, %d, %s }," % (first_stage + i, len(rows), ", ".join(spot[k] for k in (*names, "middle"))))
    return "\n".join(["typedef struct { int16_t stage, texts; SurfSpot before, after; int32_t middle[3]; } CleanPlaces;", "static const CleanPlaces clean_places[] = {"] + rows + ["};"]) + "\n"


def figure(folder, path, name):
    """A model as the game wants it: with the addresses of its pictures (tools/assets/textures.py does this for the GBA build)"""
    with open(os.path.join(folder, name + ".bin"), "rb") as f: data = f.read()
    count, at = struct.unpack_from("<H", data, 4)[0], struct.unpack_from("<I", data, 24)[0]
    if at + 2048 * count != len(data): sys.exit(name + " does not end with its pictures")
    words = "".join("    .word %s_pictures + %d, %s_pictures + %d\n" % (name, 2048 * i, name, 2048 * i + 1024) for i in range(count))
    file = '    .incbin "%s/%s.bin", ' % (path, name)
    return "    .global %s\n    .balign 4\n%s:\n%s0, %d\n%s%s_pictures:\n%s%d\n" % (name, name, file, at, words, name, file, at)


def main():
    ui_lyt.open_lib(os.path.join(ROOT, "build", "constructed", ".bin")); choice = settings(); sym = {p[2]: int(p[0], 16) - 0x8000000 for p in map(str.split, open(sys.argv[3])) if len(p) == 3}
    with open(os.path.join(ROOT, "build", "galaxy.gba"), "rb") as f: rom = f.read()
    main_header = read(os.path.join(ROOT, "build", "assets", "assets_gen.h")); ui = UI(Context(DISC)); arts = ArtList(ui); dump = Dump(DISC)
    hud = Pictures(read(os.path.join(MADE, "ui", "hud_tiles_gen.h")), "Hud", "HudArt", rom, sym, "hud_text", "hud_palette", pieces_strict, False)
    ss = Pictures(read(os.path.join(MADE, "ui", "scenario_select_gen.h")), "Ss", "SsArt", rom, sym, "ss_text", "ss_palette", pieces_loose, True)
    debug, intro = read(os.path.join(MADE, "ui", "debug_points_gen.h")), read(os.path.join(MADE, "game", "scenario_intro_gen.h"))
    stages = int(macro(main_header, "STAGE_COUNT")); lists = {k: macro(main_header, k).strip("{} ").split(", ") for k in ("STAGE_BLOBS", "STAGE_FAR_BLOBS", "STAGE_ROCK_DROPS", "STAGE_OCCLUDERS")}
    most = {k: int(macro(main_header, k)) for k in ("STAGE_MAX_TRIS", "STAGE_MAX_RANKS", "STAGE_MAX_POINTS", "STAGE_FAR_MAX_POINTS", "STAGE_MAX_OBJECTS", "STAGE_TEXTURE_LIMIT", "STAGE_MAX_LEAVES", "STAGE_MAX_HOME_LEAVES")}
    lines, blobs, externs, slots, shared, hidden = [], [], [], {1: 0, 2: 0}, [], []       # shared: levels where missions share a bit
    rows = {k: [] for k in ("galaxies", "missions", "names", "scenarios", "hooks", "levels", "render", "debug", "titles", "intros", "samples")}
    first_sample, intro_n = intro[intro.index("intro_samples[] = {"):].count("\n    {"), int(macro(intro, "INTRO_CAMERA_COUNT"))

    def take(folder, wanted):
        """The data the asset compiler wrote for a level or for the objects"""
        source = read(os.path.join(folder, "assets.s")); header = read(os.path.join(folder, "assets_gen.h"))
        for block in source.split("    .global ")[1:]:
            name = block.split("\n", 1)[0]
            if not name.startswith(wanted): continue
            path = os.path.relpath(folder, os.path.join(OUT, "..")).replace("\\", "/"); externs.append("extern const uint8_t %s[];" % name)
            if name.startswith("stage_"): slim(folder, name); block = block.replace('/%s.bin"' % name, '/%s.slim.bin"' % name).replace('"%s.bin"' % name, '"%s.slim.bin"' % name)
            blobs.append(figure(folder, path, name) if name.startswith("figure_") else "    .global " + block.replace('.incbin "', '.incbin "%s/' % path).rstrip() + "\n")
        return header

    stage_art = [ui.anim("StageTitle", "Appear")]; select = [ui.anim("ScenarioSelect", "Appear", 30), ui.anim("ScenarioSelect", "SelectIn", 20)]

    def picture(layout, pane, text, states, clear=()):
        lay = ui.shadowed(layout) if clear else only(ui.shadowed(layout), [pane])
        for p in clear: ui_lyt.set_text_recursive(lay, p, "")
        ui_lyt.set_text_recursive(lay, pane, text); return arts.add_canvas("text", ui.render(layout, lay, states), "text")

    hud_name, hud_plate, ss_name, ss_title = hud.fields("HUD_ART_T_HONEYHIVE_NAME"), hud.fields("HUD_ART_T_HONEYHIVE_PLATE"), ss.fields("SS_ART_G_HONEYHIVE"), ss.fields("SS_ART_S_HONEYHIVE_1")
    for i, (name, what) in enumerate(choice["levels"].items()):
        up, disc = name.upper(), what["galaxy"]; folder = os.path.join(OUT, name, "bin")
        header = take(folder, ("stage_%s" % name, "occl_", "rock_drops_", "figure_"))
        for k in lists: lists[k] += macro(header, k).strip("{} ").split(", ")
        for k in most: most[k] = max(most[k], int(macro(header, k)))
        lines += ["#define STAGE_%s %d" % (up, stages + i), "#define GALAXY_%s (GALAXY_OF_GBA + %d)" % (up, i)]
        found = {r["ScenarioNo"]: r for r in Galaxy(dump, disc).scenario_rows if r.get("ScenarioNo")}; n = max(found)
        if n > MOST_MISSIONS: sys.exit("%s has %d missions, the game's tables hold %d" % (name, n, MOST_MISSIONS))
        kinds = what.get("missions") or ["HIDDEN" if r.get("IsHidden") else KINDS[r.get("Comet")] for r in map(found.get, range(1, n + 1))]
        title = ui.msg["GalaxyName_" + disc]; titles = [ui.msg_text("ScenarioName_%s%d" % (disc, m), [ui.player]) for m in range(1, n + 1)]

        hud.add("HUD_ART_T_%s_NAME" % up, picture("StageTitle", "Galaxy", title, stage_art, ("Scenario",)), hud_name)
        slots[1] = max(slots[1], ss.add("SS_ART_G_%s" % up, picture("ScenarioSelect", "Galaxy", title, select), ss_name))
        for m, text in enumerate(titles, 1):
            hud.add("HUD_ART_T_%s_M%d" % (up, m), picture("StageTitle", "Scenario", text, stage_art, ("Galaxy",)), hud_name)
            slots[2] = max(slots[2], ss.add("SS_ART_S_%s_%d" % (up, m), picture("ScenarioSelect", "Scenario", text, select), ss_title))
        hud.add("HUD_ART_T_%s_PLATE" % up, arts.add_canvas("plate", name_plate(ui, ui.msg["GalaxyNameShort_" + disc], 2), "plate"), hud_plate)

        stars, placed = {}, Galaxy(dump, disc).build()["objects"]
        for o in placed:
            if o["name"] == "PowerStar": stars.setdefault(o["args"][0], set()).update(o["scenarios"] or [o["args"][0]])
        begins = {m for o in placed if o["name"] == "Mario" and not o["fields"].get("MarioNo") for m in o["scenarios"] or range(1, n + 1)}
        away = {m: min(found & begins or found) for m, found in stars.items() if 1 <= m <= n and not {m} <= found & begins}                                   # a star that lies only in another mission's version of the level
        hidden += ["(stage) == STAGE_%s && (mission) == %d ? %d : " % (up, m, k) for m, k in sorted(away.items())]
        bits = read(os.path.join(OUT, name, "missions.txt")).split()
        if bits != [str(m) for m in range(1, n + 1)]: shared.append("(stage) == STAGE_%s ? \"%s\"[(mission) - 1] : " % (up, "".join("\\%s" % b for b in bits)))
        numbers = lambda values: "{" + ", ".join(map(str, values)) + "}"
        rows["galaxies"].append("[GALAXY_%s] = {HUD_ART_T_%s_NAME, STAGE_%s, %d, %s, %s, {0}, HUD_ART_T_%s_PLATE}," % (
            up, up, up, n, numbers("HUD_ART_T_%s_M%d" % (up, m) for m in range(1, n + 1)), numbers(range(1, n + 1)), up))
        rows["missions"].append("[GALAXY_%s] = %s," % (up, numbers("MISSION_" + k for k in kinds)))
        rows["names"].append("[GALAXY_%s] = SS_ART_G_%s," % (up, up)); rows["scenarios"].append("[GALAXY_%s] = SS_ART_S_%s_1," % (up, up))
        more = "".join(", .%s = %s" % kv for kv in what.get("hooks", {}).items())
        rows["hooks"].append("static const LevelHooks level_%s = {.galaxy_stage = STAGE_%s, .load_before_actors = dyncol_clear, .actor_init = garden_init, .actor_spawned = honey_actor_spawned, .actor_think = garden_think, .actor_figure = garden_figure, .before_actors = new_objects_solid, .after_actors = garden_after%s};" % (name, up, more))
        rows["levels"].append("[STAGE_%s] = &level_%s," % (up, name)); rows["render"].append('{"%s", %d, %d},' % (name, what.get("cut", 3500), what.get("water", 31)))
        c_text = lambda s: '"%s"' % s.replace("\\", "").replace('"', '\\"')
        rows["debug"].append(" [STAGE_%s] = %s,\n" % (up, c_text(title))); rows["titles"].append(" [STAGE_%s] = %s,\n" % (up, numbers(map(c_text, titles))))
        arc = ui.ctx.arc("StageData/%s.arc" % disc)
        for m in range(1, n + 1):
            data = arc_find_name(arc, "StartScenario%d.canm" % m)
            if data is None: continue
            anim = CameraAnim(data); found_samples = cam_samples(anim, int(macro(intro, "INTRO_STEP")))
            rows["intros"].append("    { STAGE_%s, %d, 0, %d, %d, %d },\n" % (up, m, anim.frames, first_sample + len(rows["samples"]), len(found_samples)))
            rows["samples"] += ["    { { %d, %d, %d }, { %d, %d, %d } },\n" % s for s in found_samples]

    for name, pane, like in (("GOAL", "Goal", "GO"), ("TIMEUP", "TimeUp", "LOSE")):                                        # for the races that surf.c holds
        lay = only(ui.shadowed("Race"), [pane]); ui_lyt.set_text_recursive(lay, pane, ui.msg_text("Layout_Race" + pane))
        hud.add("HUD_ART_RACE" + name, arts.add_canvas("race", ui.render("Race", lay, [ui.anim("Race", pane, 60)]), "race"), hud.fields("HUD_ART_RACE" + like))
    for i, name in enumerate(("YES", "NO")):                                                                                 # the two buttons under a question, one of them chosen (cleanup.c)
        for m in ui.bundle("SelectButton")["layout"]["materials"]: m["double"] = m["name"] in doubled(bytes(ui_lyt.arc_find_suffix(dump.arc("LayoutData/SelectButton.arc"), ".brlyt")[0][1]))
        lay = ui.shadowed("SelectButton"); ends = [("Left", "L"), ("Right", "R")]
        for (pane, _), key in zip(ends, ("Yes", "No")): ui_lyt.set_text_recursive(lay, pane, ui.msg_text("Select_BombTimeAttackLv1_" + key))
        anim, at = ui.anim("SelectButton", "ButtonSelectIn"); pane, letter = ends[i]
        mine = lambda c: c.startswith(pane) or c.startswith((letter + "Button", "Pic" + letter, "Sha" + letter, "Txt" + letter))
        states = [ui.anim("SelectButton", "ButtonAppear"), ui.anim("SelectButton", "ButtonWait"), ({**anim, "contents": [c for c in anim["contents"] if mine(c["name"])]}, at)]
        like = hud.fields("HUD_ART_T_TOOBAD"); like[2] = 9; hud.add("HUD_ART_ASK_" + name, arts.add_canvas("ask", ui.render("SelectButton", lay, states), "ask"), like)
    lay = ui.shadowed("PlayerLeft"); ui_lyt.set_text_recursive(lay, "Counter", ""); hide(lay, "CenterPlayerLeft")             # Luigi's head next to the lives
    art = arts.add_canvas("luigi", ui.render("PlayerLeft", lay, [ui.anim("PlayerLeft", "Appear"), ui.anim("PlayerLeft", "Luigi", 2)]), "luigi"); like = hud.fields("HUD_ART_MARIO")
    colours = unit_cols(quant_cols([tuple(art.px[i:i + 3]) for i in range(0, len(art.px), 4) if art.px[i + 3]], 15)); tiles = tiles_of(index_px(art, colours), art.w, art.h, 0, 0, 32, 16)
    if len(tiles) != like[6] * 32: sys.exit("Luigi's head is not as large as Mario's")
    words = lambda b: ", ".join(str(v) for v in struct.unpack("<%dH" % (len(b) // 2), b)); c15 = [sum(min(31, round(v * 31)) << 5 * k for k, v in enumerate(c)) for c in colours]
    write("luigi_head_gen.h", "// Made by tools/tables.py: in the place of Mario's head next to the lives. The first colour is never seen: it tells whose head is there\n"
          "static const uint16_t luigi_head_colours[16] = { %s }, luigi_head_tiles[%d] = { %s };\n" % (", ".join(map(str, [0x7C1F] + c15 + [0] * (15 - len(c15)))), len(tiles) // 2, words(bytes(tiles))))
    header = take(os.path.join(OUT, "figures", "bin"), "figure_")
    lines += [l for l in header.splitlines() if re.match(r"#define ANIM_\w+ \d+$", l) and any(l.startswith("#define ANIM_%s_" % n.upper()) for n, w in choice["figures"].items() if {"boss", "clips", "mario"} & set(w))]
    new_types = [k for k in dict.fromkeys(choice["types"].values()) if macro(main_header, "OBJ_" + k.upper()) is None]; first = int(macro(main_header, "OBJ_TYPE_COUNT"))       # as galaxy.py numbers them in each level
    for i, kind in enumerate(new_types):
        if macro(header, "OBJ_" + kind.upper()) not in (None, str(first + i)): sys.exit("The figures were made with another list of types")
        lines.append("#define OBJ_%s %d" % (kind.upper(), first + i))
    for k, v in [("OBJ_TYPE_COUNT", first + len(new_types)), ("STAGE_COUNT", len(lists["STAGE_BLOBS"]))] + list(most.items()) + [(k, "{ %s }" % ", ".join(v)) for k, v in lists.items()]:
        lines += ["#undef " + k, "#define %s %s" % (k, v)]
    limit = int(macro(main_header, "FIGURE_SCREEN_POINT_LIMIT")); assert int(macro(header, "FIGURE_SCREEN_POINT_LIMIT")) <= limit
    lines += ["#define NEW_GALAXY_COUNT %d" % len(choice["levels"]), "extern const uint8_t hud_text_all[], ss_text_all[];", "#define hud_text hud_text_all", "#define ss_text ss_text_all"] + externs
    drawn = {name: what.get("figures", 24) for name, what in choice["levels"].items()}                  # objects drawn at once
    lines += ["#define NEW_FIGURES(stage) (%s24)" % "".join("(stage) == STAGE_%s ? %d : " % (n.upper(), v) for n, v in drawn.items() if v != 24), "#define NEW_FIGURES_MOST %d" % max([24, *drawn.values()])]
    lines.append("#define MISSION_BIT(stage, mission) ((mission) < 1 ? (mission) : %s(mission))" % "".join(shared))
    lines.append("#define HIDDEN_IN(stage, mission) (%s(mission))" % "".join(hidden))
    for k in ("galaxies", "missions", "names", "scenarios", "hooks", "levels"): lines.append("#define NEW_%s %s" % (k.upper(), " \\\n    ".join([""] + rows[k])))
    write("galaxies_gen.h", "// Made by tools/tables.py from galaxies.json. Goes right after assets_gen.h.\n" + "\n".join(lines) + "\n")
    write("movers_gen.h", "// Made by tools/tables.py: platforms that move, turn or appear\n" + moving_parts(choice["levels"], stages, dump))
    write("rides_gen.h", "// Made by tools/tables.py: the rings of water and the races on them\n" + rings(choice["levels"], stages, dump) + clean_places(choice["levels"], stages, dump) + ocean_balls(choice["levels"], stages, dump))
    write("levels_gen.h", "// Made by tools/tables.py: the new levels for render.c\n#define NEW_LEVELS %s\n" % " ".join(rows["render"]))

    text = ss.text().replace("uint8_t first, count, bank, slot;", "uint16_t first; uint8_t count, bank, slot;")
    sizes = [int(v) for v in re.search(r"ss_slot_size\[SS_SLOT_COUNT\] = \{ (.*?) \}", text).group(1).split(",")]; bases = [int(v) for v in re.search(r"ss_slot_base\[SS_SLOT_COUNT\] = \{ (.*?) \}", text).group(1).split(",")]
    for k in slots: sizes[k] = max(sizes[k], slots[k])
    for k in range(2, len(sizes)): bases[k] = bases[k - 1] + sizes[k - 1]
    if bases[-1] + sizes[-1] > 512: sys.exit("the names in the star list take too many tiles")
    for k, v in (("base", bases), ("size", sizes)): text = re.sub(r"(ss_slot_%s\[SS_SLOT_COUNT\] = \{ ).*?( \})" % k, lambda m: m.group(1) + ", ".join(map(str, v)) + m.group(2), text)
    write("ui/scenario_select_gen.h", text); write("ui/hud_tiles_gen.h", without_boxes(hud.text()))
    write("ui/debug_points_gen.h", before(before(debug.replace("debug_mission_names[STAGE_COUNT][6]", "debug_mission_names[STAGE_COUNT][%d]" % MOST_MISSIONS), "debug_stage_names", "".join(rows["debug"])), "debug_mission_names", "".join(rows["titles"])))
    intro = before(before(intro, "intro_cameras[] = {", "".join(rows["intros"])), "intro_samples[] = {", "".join(rows["samples"]))
    write("game/scenario_intro_gen.h", intro.replace("#define INTRO_CAMERA_COUNT %d" % intro_n, "#define INTRO_CAMERA_COUNT %d" % (intro_n + len(rows["intros"]))))
    write("hud_text.bin", hud.bank.data()); write("ss_text.bin", ss.bank.data())
    path = os.path.relpath(GEN, os.path.join(OUT, "..")).replace("\\", "/")
    for s in ("hud_text", "ss_text"): blobs.append('    .global %s_all\n    .balign 4\n%s_all:\n    .incbin "%s/%s.bin"\n' % (s, s, path, s))
    write("galaxies.s", '    .section .rodata.assets, "a"\n' + "\n".join(blobs))
    print("tables: %d new levels, %d opening flights, texts %d + %d tiles" % (len(choice["levels"]), len(rows["intros"]), len(hud.bank.tiles), len(ss.bank.tiles)))


main()
