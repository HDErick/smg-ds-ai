"""What two comet missions need from the disc. Freezeflame 4: the recorded run of Cosmic Mario, its places and cameras, and the
floating blocks of ice it leads over. Beach Bowl 3 and 4: the paths of the rolling blocks, with the ground under each stop, the
Thwomps and the stones that turn and slide.
The GBA build's own converter does this for Honeyhive; its functions are used here with the other galaxy's files.
usage: comets.py <project folder> <build folder> [disc folder]     writes <build folder>/gen/comets_gen.h"""
import math
import os, sys

ROOT, OUT = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import re                                                                                    # noqa: E402
import ui_headers                                                                            # noqa: E402
import ui_headers_cosmic as cosmic                                                           # noqa: E402
import galaxy as converter                                                                      # noqa: E402
from common import cross  # noqa: E402
from ui_data import arc_get                                                                  # noqa: E402
from ui_headers_place import galaxy, mtx_tr                                                  # noqa: E402

DISC = sys.argv[3] if len(sys.argv) > 3 else os.path.join(ROOT, converter.ORIG)
GALAXY, STAND_IN = "IceVolcanoGalaxy", {"gravitychange": "jumproll"}     # a move that neither figure has
BLOCK = "IceLavaIslandIceMovableStepA"
PLACES = {74: "ghost_start", 90: "mario_start", 91: "mario_demo", 92: "ghost_demo", 93: "mario_lose"}
FIRST = "\u30ec\u30fc\u30b9"
CAMERAS = [FIRST + "\u958b\u59cb%d000" % i for i in (1, 2, 3)] + [FIRST + "\u7d42\u4e86000"]


class OtherGalaxy:
    """Hands the camera function this galaxy's files where it asks for Honeyhive's"""
    def __init__(self, ctx): self.ctx = ctx
    def arc(self, name): return self.ctx.arc(name.replace("HoneyBeeKingdomGalaxy", GALAXY))
    def __getattr__(self, name): return getattr(self.ctx, name)


def run_of(ctx, name, groups):
    records = cosmic.decode(arc_get(ctx.arc("ObjectData/GhostData%s.arc" % name), name + ".gst"), groups)
    first = next(i for i, r in enumerate(records) if r["wait_weight"] <= .9) + 11
    return records[first:next(i for i, r in enumerate(records) if r["animation"] == "powerstarget")]


def away_from(p, triangle):
    """From the nearest point of a triangle to p"""
    a, b, c = triangle; sub, dot = (lambda u, v: [x - y for x, y in zip(u, v)]), (lambda u, v: sum(x * y for x, y in zip(u, v)))
    n = cross(sub(b, a), sub(c, a)); area = dot(n, n)
    if area > 0 and all(dot(cross(sub(v, u), sub(p, u)), n) >= 0 for u, v in ((a, b), (b, c), (c, a))): k = dot(sub(p, a), n) / area; return [x * k for x in n]
    best = None
    for u, v in ((a, b), (b, c), (c, a)):
        e = sub(v, u); k = min(max(dot(sub(p, u), e) / (dot(e, e) or 1), 0), 1); d = [x - y - z * k for x, y, z in zip(p, u, e)]
        if best is None or dot(d, d) < dot(best, best): best = d
    return best


def missions_of(o): return sum(1 << m - 1 for m in set(o["scenarios"]))


def placed(table, level, name):
    """Every object of that name: place, up, front, its first number (how far a Thwomp falls), missions"""
    out = ["static const PlacedBlock %s[] = {" % table]
    for o in level.data["objects"]:
        if o["name"] != name: continue
        up, front = cosmic.axes(mtx_tr((0, 0, 0), o["world"]["rot"]))
        out.append("    { { %s }, { %s }, { %s }, %d, %d }," % (cosmic.vals(cosmic.gp(o["world"]["pos"])), up, front, o["args"][0], missions_of(o)))
    return out + ["};"]


STONES = ("OnimasuPlanetRotatePartsA", "OnimasuPlanetRotatePartsB", "OnimasuPlanetRailMovePartsA", "OnimasuPlanetObstaclePartsA")
DRUM_PIECES = 16
TURN = "0xD1DFFB8C"                      # hundredths of a degree per tick


def beach_stones(level):
    """The stones around Beach Bowl's cyclone planet that the GBA build's level lacks: drums that turn about their front, blocks
    that slide to the other end of their path and back, and wedges that stay. Their solid triangles are the disc's"""
    out = ["typedef struct { int32_t pos[3]; int16_t up[3], front[3], reach[3], speed, stop; uint8_t kind, missions, late; } Stone;",
           "typedef struct { uint8_t first, count; int16_t box[4]; } StonePiece;"]
    for k, name in enumerate(STONES):
        triangles = [corners[::-1] for corners, _ in level.collision(name)]     # the engine counts corners the other way round
        pieces = [triangles]
        if "Rotate" in name:                                  # by direction from the axis, so that the game can leave out what is far away
            def around(t): return math.atan2(sum(p[1] for p in t), sum(p[0] for p in t)) % math.tau
            pieces = [[t for t in triangles if int(around(t) / math.tau * DRUM_PIECES) == i] for i in range(DRUM_PIECES)]
        out.append("static const int16_t stone_solid_%d[][9] = {" % k)
        out += ["    { %s }," % ", ".join(str(round(x)) for p in corners for x in p) for piece in pieces for corners in piece] + ["};"]
        first, rows = 0, []
        for piece in pieces:
            flat = [p for t in piece for p in t] or [(0, 0, 0)]; box = [f(p[a] for p in flat) for a in (0, 1) for f in (min, max)]
            rows.append("    { %d, %d, { %s } }," % (first, len(piece), ", ".join(str(round(x)) for x in box))); first += len(piece)
        out += ["static const StonePiece stone_pieces_%d[] = {" % k] + rows + ["};"]
    out.append("static const Stone beach_stones[] = {")
    for o in level.data["objects"]:
        if o["name"] not in STONES: continue
        up, front = cosmic.axes(mtx_tr((0, 0, 0), o["world"]["rot"])); here = cosmic.gp(o["world"]["pos"]); reach, speed, stop, late = [0] * 3, 0, 0, 0
        if "rail" in o:
            ends = level.data["rails"][o["rail"]]["points"]; places = [cosmic.gp(p["pos"]) for p in ends]
            late = cosmic.norm([a - b for a, b in zip(here, places[0])]) > 100
            if len(ends) != 2 or cosmic.norm([a - b for a, b in zip(here, places[late])]) > 100: sys.exit("a sliding stone is not at an end of its path")
            reach = [a - b for a, b in zip(places[not late], places[late])]; speed, stop = ends[0]["args"][0], ends[0]["args"][5]
        elif "Rotate" in o["name"]: speed = o["fields"][TURN]
        out.append("    { { %s }, { %s }, { %s }, { %s }, %d, %d, %d, %d, %d }," % (cosmic.vals(here), up, front, cosmic.vals(reach), speed, stop, STONES.index(o["name"]), missions_of(o), late))
    return out + ["};"]


def rolling_blocks(level):
    ground, points, paths = [], [], []
    for o in level.data["objects"]:
        if o["name"] not in ("OnimasuPlanet", "OnimasuPlanetPartsGoal"): continue
        m = mtx_tr(o["world"]["pos"], o["world"]["rot"]); size = o["world"]["scale"]
        for corners, _ in level.collision(o["name"]): ground.append([converter.at(m, [x * s for x, s in zip(c, size)]) for c in corners])
    for o in level.data["objects"]:
        if o["name"] != "Onimasu": continue
        stops = [p["pos"] for p in level.data["rails"][o["rail"]]["points"]]
        paths.append("    { %d, %d, %d }," % (len(points), len(stops), missions_of(o)))
        for p in stops:
            up = min((away_from(p, t) for t in ground), key=cosmic.norm); far = cosmic.norm(up)
            if abs(far - 400) > 8: sys.exit("a rolling block floats %d above the ground" % far)
            points.append("    { { %s }, { %s } }," % (cosmic.vals(cosmic.gp(p)), cosmic.vals(cosmic.gp([x * 16384 / far for x in up]))))
    return ["typedef struct { int32_t pos[3]; int16_t up[3]; } RollStop;", "static const RollStop roll_stops[] = {"] + points + ["};",
            "typedef struct { uint8_t first, count, missions; } RollPath;", "static const RollPath roll_paths[] = {"] + paths + ["};"]


def main():
    ctx = ui_headers.Ctx(DISC, os.path.join(ROOT, "build", "constructed"), {}); groups = cosmic.anime_groups(ctx)
    racer = sorted({r["clip"] for r in run_of(ctx, "HoneyBeeKingdomGalaxy", groups)}); racer += [c for c in cosmic.EXTRA_CLIPS if c not in racer]
    with open(os.path.join(ROOT, "build", "assets", "assets_gen.h")) as f: mario = {n.lower(): int(v) for n, v in re.findall(r"#define ANIM_MARIO_(\w+) (\d+)", f.read())}
    lines, run = ["// Made by tools/comets.py. In a frame, pad 1 means: a clip of Mario's own figure"], run_of(ctx, GALAXY, groups)
    lines += ["#define ICE_RACE_FRAMES %d" % len(run), "static const CosmicFrame ice_replay[] = {"]
    for r in run:
        clip = r["clip"] if r["clip"] in racer or r["clip"] in mario else STAND_IN[r["clip"]]
        number, own = (racer.index(clip), 0) if clip in racer else (mario[clip], 1)
        if number > 255: sys.exit("clip %s has a number above 255" % clip)
        up, front = cosmic.axes(mtx_tr((0, 0, 0), r["rot"])); pos = cosmic.vals([x / 4 for x in cosmic.gp(r["pos"])])
        lines.append("    { { %s }, { %s }, { %s }, %d, %d, %d }," % (pos, up, front, number, own, round(r["frame"] * 8)))
    lines.append("};"); objects = galaxy(ctx, GALAXY)["objects"]
    for i, name in PLACES.items():
        o = objects[i]; up, front = cosmic.axes(mtx_tr(o.local_pos, o.local_rot))
        lines.append("static const int32_t ice_%s_pos[3] = { %s };" % (name, cosmic.vals(cosmic.gp(o.world_pos))))
        lines += ["static const int16_t ice_%s_%s[3] = { %s };" % (name, k, v) for k, v in (("up", up), ("front", front))]
    cosmic.CAMERAS = CAMERAS
    cameras = cosmic.camera_lines(OtherGalaxy(ctx), {56: objects[74], 67: objects[92]})
    lines += [l.replace("cosmic_camera_samples", "ice_camera_samples") for l in cameras if not l.startswith("typedef")]
    lines.append("typedef struct { int32_t pos[3]; int16_t up[3], front[3], height; uint8_t missions; } PlacedBlock;")
    lines += placed("ice_blocks", converter.Level(DISC, GALAXY, converter.kinds(ROOT), {}), BLOCK)
    beach = converter.Level(DISC, "HeavenlyBeachGalaxy", converter.kinds(ROOT), {})
    lines += placed("beach_thwomps", beach, "Dossun") + beach_stones(beach) + rolling_blocks(beach)
    path = os.path.join(OUT, "gen", "comets_gen.h"); os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="\n") as f: f.write("\n".join(lines) + "\n")
    print("race: %d frames" % len(run))


main()
