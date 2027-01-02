"""Makes a level out of any galaxy on the disc, without a hand-made recipe: finds the models that are ground or scenery, puts
them at their places, reduces their triangles to a budget (reduce.c), bakes their materials into small pictures, takes the
walkable surface from the original collision files, and hands it all to the asset compiler. convert.py then makes the DS
level from that, like for the others. ../galaxies.json lists the levels and what is particular about each.
usage: galaxy.py <project folder> <build folder> <level> [disc folder]     makes <build folder>/<level>/
       galaxy.py <project folder> <build folder> --figures [disc folder]    makes <build folder>/figures/ with the new objects' models
       galaxy.py <project folder> --names                                   the levels in galaxies.json
       galaxy.py <project folder> --report <galaxy> [disc folder]           what a galaxy needs that is not there yet
       galaxy.py <project folder> --sources [disc folder]                   lines for asset_construction/ds/sources.txt"""
import collections, copy as copies, hashlib, json, math, os, struct, subprocess, sys, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import bosses, scenes, shapes                                                                        # noqa: E402
import light                                                                                 # noqa: E402
import stages_pool as pool                                                                   # noqa: E402
import figures_j3d, textures_gx                                                              # noqa: E402
from common import Dump, read_pak, u16, u32, yaz0_decompress                                 # noqa: E402
from figures_j3d import material_info                                                        # noqa: E402
from stages_galaxy import (AREAS, GRAVITY_KINDS, Arc, Galaxy, GalaxyLines, Names, fmt_csv, g2p, g2v, jhash, read_bcsv,  # noqa: E402
                           scen_mask, switch_key)

ORIG = os.path.join("build", "orig", "files")
LIGHT_UNITS, TEXTURE_SHARE = 120.0, 0.35        # what a step from dark to bright, and a shifted picture, count for in units of length
COLLISION_ERROR = 3.0                           # units the walkable surface may move; Mario is about 155 tall
SHARP = 128                                     # texels: the largest picture
NEAR, FAR = 5000, 900                           # triangles, unless galaxies.json says otherwise
NEAR_PIECE, FAR_PIECE = 1200.0, 4000.0          # separate parts up to this size may be left out
SOLID_MOST, POINTS_MOST = 29000, 32000          # what the asset compiler takes in one level
FAR_POINTS_MOST = 1500
FINE_FAR = 180                                  # triangles from afar of a model with a share of its own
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


# --- platforms that move, turn or appear --------------------------------------------------------------------------------
MOVING = {n: "0x%08X" % jhash(n) for n in ("MoveConditionType", "RotateSpeed", "RotateAngle", "RotateAxis", "RotateAccelType", "RotateStopTime", "RotateType")}
STAYS = {"ElectricRail", "ElectricBall", "JumpHole", "CoconutTree", "WanwanRollingMini", "SeesawMoveNutB", "OceanSmallTurtle",
         "AsteroidBlockRotateStepA", "InvisibleWall10x10", "InvisibleWall10x20"}      # with a rail or a turn that means something else
LOOKS = {"KoopaBattleMapStairTurnAppear": "KoopaBattleMapStairTurn"}         # objects with the model of another one; this one waits for its switch
FALLS = {"KoopaBattleMapStair", "KoopaBattleMapStairBig", "KoopaBattleMapStairTurn"}      # knocked out by a meteor, args[0] ticks after its SW_A goes on
SINKS = {"FloaterOtakingFloaterA"}                         # goes down under Mario, until its SW_A is on
LANDS = {"DesertMovingLand", "DesertMovingLandSmall"}       # go up and down with two switches, args[0] units in args[1] and args[2] ticks
HALVES = {"BeamGoRoundPlanet": ("move.kcl", (1, 15))}           # ground that hangs on joints of the model: move1 and move2 carry half the planet each
STILL = {"AssemblyBlockPartsIceB", "AssemblyBlockPartsIceC", "AssemblyBlockPartsIceD", "AssemblyBlockPartsIceE", "AssemblyBlockPartsTimerA", "BattleShipElevator", "BeamGoRoundPlanet",
         "BlueStarCupsulePlanet", "BumpAppearPlanet", "ChoConveyorPlanetB", "ChooChooTrain", "HeavensDoorInsidePlanetPartsA", "KameckShipLv1", "KoopaBattleMapStair",
         "KoopaBattleMapStairBig", "KoopaBattleMapStairTurn", "KoopaJrKillerShipA", "KoopaShipA", "KoopaShipB", "KoopaShipC", "KoopaShipManholeCover", "LavaBreakBridge", "MechaKoopaPartsArmLeft",
         "MechaKoopaPartsArmRight", "MechaKoopaPartsCaterpillar", "MechaKoopaPartsRollerA", "NutShipFleetBridge", "PhantomHolePlanet", "PlanetRocket", "ReverseGravityRoomPlanet", "SpaceSeparatorA",
         "SpaceShipStep", "TeresaRacePartsB", "TeresaRacePartsBallA", "TeresaRaceSpaceStickA", "TeresaRaceSpaceStickB", "UFONormalB"}      # ground to stand on, although it has an animation
PART_SOLID, PART_MOST, PART_RADIUS = 700, 160, 6000.0    # solid triangles in the original and here; the largest piece that may move


def rail_of(level, o): return level.data["rails"][o["rail"]] if o.get("rail") is not None else None


def moves(level, o):
    """What the game must know of an object that does not stay as it is, or None"""
    if o["name"] in STAYS: return None
    if o["name"] in SINKS:
        sw = o.get("switches") or {}; start = switch_key(level.lines.zone_of(o), sw["SW_A"]) if "SW_A" in sw else -1
        return {"rail": -1, "wait": 0, "turn": 0, "angle": 0, "axis": 90, "stop": 0, "again": 0, "appear": -1, "start": start}
    if o["name"] in LANDS:
        far, down, up = (v if v > 0 else d for v, d in zip(o["args"], (2000, 720, 720))); sw = o.get("switches") or {}; key = lambda k: switch_key(level.lines.zone_of(o), sw[k]) if k in sw else -1
        return {"rail": -1, "wait": 0, "turn": down, "angle": far, "axis": 92, "stop": up, "again": 0, "appear": key("SW_APPEAR"), "start": key("SW_B"), "second": key("SW_A")}
    if o["name"] in FALLS and "SW_A" in (o.get("switches") or {}):
        hit, shooter, kind, shakes, sinks = (v if v >= 0 else d for v, d in zip(o["args"], (300, 3, 0, 60, 240)))      # shooter: Bowser's first, second, third place; 3: the airship. kind 1: no meteor
        return {"rail": -1, "wait": shooter, "turn": shakes, "angle": sinks, "axis": 91, "stop": hit, "again": kind, "appear": -1, "start": switch_key(level.lines.zone_of(o), o["switches"]["SW_A"])}
    get = lambda n, default: next((v for v in (o["fields"].get(MOVING[n]), o["fields"].get(n)) if v not in (None, -1)), default)
    rail, condition, turn = rail_of(level, o), get("MoveConditionType", 0), get("RotateSpeed", 0); sw = o.get("switches") or {}
    if rail and not any(p["args"][0] > 0 for p in rail["points"]): rail = None
    if condition not in (0, 1): turn = 0                                                    # swimming things use the numbers in their own way
    if get("RotateAccelType", 0) not in (0, 1, 2): turn = 0
    angle = get("RotateAngle", 0)
    if get("RotateAccelType", 0) == 2 and turn: turn = 100 * angle // turn                   # given as a time
    if not rail and not turn and "SW_APPEAR" not in sw: return None
    key = lambda k: switch_key(level.lines.zone_of(o), sw[k]) if k in sw else -1
    return {"rail": o["rail"] if rail else -1, "wait": condition, "turn": turn, "angle": angle, "axis": get("RotateAxis", 0),
            "stop": get("RotateStopTime", 0), "again": get("RotateType", 1), "appear": key("SW_APPEAR"), "start": key("SW_B")}


# --- coins in lines and circles, one by one ------------------------------------------------------------------------------
def rail_places(rail, count):
    points = rail["points"]; closed = rail.get("closed") == "CLOSE"; path = []
    for a, b in zip(points, points[1:] + points[:1] * closed):
        for k in range(24):
            t = k / 24; w = ((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3)
            path.append([sum(x * y for x, y in zip(w, c)) for c in zip(a["pos"], a["ctrl_out"], b["ctrl_in"], b["pos"])])
    path.append((points[0] if closed else points[-1])["pos"]); along = [0.0]
    for a, b in zip(path, path[1:]): along.append(along[-1] + math.dist(a, b))
    step, k, out = along[-1] / max(count if closed else count - 1, 1), 0, []
    for i in range(count):
        while k + 2 < len(path) and along[k + 1] < i * step: k += 1
        t = min(max((i * step - along[k]) / ((along[k + 1] - along[k]) or 1), 0), 1); out.append([x + (y - x) * t for x, y in zip(path[k], path[k + 1])])
    return out


COINS = {"RailCoin": "Coin", "PurpleRailCoin": "PurpleCoin", "CirclePurpleCoinGroup": "PurpleCoin", "StarPieceFollowGroup": "StarPiece"}


def single_coins(data):
    out, number = [], max(o["index"] for o in data["objects"]) + 1
    for o in data["objects"]:
        kind, count = COINS.get(o["name"]), (o["args"] or [-1])[0]
        if not kind or count <= 0 or o["name"] != "CirclePurpleCoinGroup" and o.get("rail") is None: out.append(o); continue
        if o["name"] == "CirclePurpleCoinGroup":
            place = pool.placement_world(o, data["zone_placements"]); far = o["args"][2] if o["args"][2] > 0 else 200
            places = [at(place, (far * math.cos(math.tau * i / count), 0, far * math.sin(math.tau * i / count))) for i in range(count)]
        else: places = rail_places(data["rails"][o["rail"]], count)
        for p in places:
            p = list(p); rot = o["world"]["rot"]
            coin = dict(o, index=number, name=kind, zone_placement=-1, raw=[p, rot, [1.0] * 3], local={"pos": p, "rot": rot, "scale": [1.0] * 3},
                        world={"pos": p, "rot": rot, "scale": [1.0] * 3}, args=[-1, -1, 77] + [-1] * 5)      # 77: turns to the ground by itself
            coin.pop("rail", None); out.append(coin); number += 1
    data["objects"] = out


# --- what lies in a galaxy ---------------------------------------------------------------------------------------------
class Shelf:
    """Models by name, whatever the case of their letters on the disc"""
    def __init__(self, disc):
        self.disc, self.dump, self.known = disc, Dump(disc), {}
        self.names = {f.lower(): f for f in os.listdir(os.path.join(disc, "ObjectData"))}

    def file(self, name): return self.names.get(name.lower() + ".arc")

    def get(self, name):
        if name not in self.known:
            arc = Arc(self.dump.read("ObjectData/" + self.file(name))); files = {}
            for path in arc.files: files[path.rsplit("/", 1)[-1].lower()] = path
            self.known[name] = arc, files
        return self.known[name]


def is_sky(name): return name.endswith("Sky") or "SkyA" in name or name in ("VROrbit", "VRDarkSpace", "VRSandwichSun", "CelestrialSphere", "SkyUniverse")


GLOW = {"SphereAir", "DarknessRoomAir"}      # shells of air around a planet: seen through in the original, here they would hide it


def sort_objects(shelf, objects, known, choice):
    """Splits a galaxy's objects into scenery to draw or stand on, skies, and names without a counterpart in the engine"""
    ground, skies, missing = [], [], collections.Counter()
    for o in objects:
        name = o["name"]
        if not o["scenarios"] or name in known or name in QUIET or name in AREAS or name in GRAVITY_KINDS or name.endswith("Zone"): continue
        if name in GLOW or name == "PowerStarHalo" or name in choice.get("skip", ()): continue
        if not shelf.file(name): missing[name] += 1; continue
        if is_sky(name): skies.append(name); continue
        _, files = shelf.get(name)
        model = name.lower() + ".bdl" in files or name.lower() + ".bmd" in files
        solid = any(f.endswith(".kcl") for f in files)
        moves = any(f.endswith(".bck") for f in files)
        # animated things without a surface to stand on are characters, and need code of their own
        if name in LANDS or name in STILL or name in choice.get("still", ()) or (solid and not moves) or (model and not moves and not solid): ground.append(o)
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

    def full(self):
        """The size of its picture that loses nothing, within what a level of the DS has room for, and which ways a mirrored half does"""
        if not self.first: return (32, 32), (False, False)
        coord, main = self.first; tex = self.maps[main]; out, half = [], []
        others = [(self.maps[o[1]], o[0]) for o in self.orders if o and o[1] < 8 and self.maps[o[1]] and o[0] < 8 and o[0] != coord and self.source(o[0]) == self.source(coord)]
        for k in (0, 1):
            half.append(tex.wrap[k] == 2 and not others)          # mirrored: the hardware can do that, one half is enough
            most = tex.levels[0][k] * (2 if tex.wrap[k] == 2 and others else 1); n = 16 if half[k] else 32
            for t, c in others: most = max(most, t.levels[0][k] * self.scale(c)[k] / self.scale(coord)[k])       # laid more often is finer
            while n < most and n < SHARP: n *= 2
            out.append(n)
        return tuple(out), tuple(half)

    def picture(self, paint, wide=32, high=32, half=(False, False)):
        """A picture of (r, g, b, a), top row first, with the average paint already in it"""
        coord, main = self.first if self.first else (None, None); tex = self.maps[main] if self.first else None; out = []
        twice = [2 if tex and tex.wrap[k] == 2 and not half[k] else 1 for k in (0, 1)]            # mirrored: the picture holds both halves
        du, dv = twice[0] / wide, twice[1] / high
        for y in range(high):
            for x in range(wide):
                u, v = (x + 0.5) * du, (y + 0.5) * dv; samples, hole = [], 255
                for order in self.orders:
                    t = self.maps[order[1]] if order and order[1] < 8 else None
                    if not t: samples.append(((1.0, 1.0, 1.0), 1.0)); continue
                    if order[0] == coord: s = t.average(u, v, du, dv)
                    elif order[0] < 8 and coord is not None and self.source(order[0]) == self.source(coord):      # same coordinates, laid at another size
                        a, b = self.scale(order[0]), self.scale(coord); s = t.average(u * a[0] / b[0], v * a[1] / b[1], du * a[0] / b[0], dv * a[1] / b[1])
                    else: s = t.whole()
                    samples.append((s[:3], s[3]))
                if tex and self.info["alpha_mode"] != "OPAQUE": hole = 255 if tex.average(u, v, du, dv)[3] >= 0.5 else 0
                out.append((*(round(255 * c) for c in self.mix(samples, paint)), hole))
        return out

    def scale(self, coord):
        g = self.gens[coord]; m = self.srts[(g[2] - 30) // 3] if 30 <= g[2] < 60 else None
        return [abs(s) or 1.0 for s in m[1]] if m else [1.0, 1.0]


def colours_of(b):
    """The colours that a .brk gives the constants of its materials at its start: {(material, number of the constant): (r, g, b)}"""
    o = b.index(b"TRK1"); half = lambda x: struct.unpack_from(">H", b, o + x)[0]; word = lambda x: struct.unpack_from(">I", b, o + x)[0]; found = {}
    for i in range(half(12)):
        entry = word(0x20) + 28 * i; name = o + word(0x30) + half(word(0x30) + 4 + 4 * i + 2); values = []
        for k in range(3):
            count, first = half(entry + 6 * k), half(entry + 6 * k + 2); values.append(struct.unpack_from(">h", b, o + word(0x38 + 4 * k) + 2 * (first + (count > 1)))[0] / 255)
        found[b[name:b.index(b"\0", name)].decode("ascii"), b[o + entry + 24]] = values
    return found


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


SWITCH_AREAS = {"SwitchCube", "SwitchSphere", "SwitchCylinder"}


def open_ways(objects, known):
    """A launcher whose switch nothing here can set, in any mission, is there from the start: the way on would stay closed for good.
    One that waits for something in another mission only is meant to stay away, and does"""
    def key(o, field):
        v = (o.get("switches") or {}).get(field, -1)
        return None if v in (None, -1) else v if v >= 1000 else (o.get("zone"), v)
    setters = {key(o, f) for o in objects if o["name"] in known or o["name"] in SWITCH_AREAS for f in ("SW_A", "SW_B", "SW_DEAD")}
    opened = []
    for o in objects:
        if not o["name"].endswith("SpinDriver") or key(o, "SW_APPEAR") in setters | {None}: continue
        opened.append("%s (switch %s, missions %s)" % (o["name"], o["switches"].pop("SW_APPEAR"), " ".join(map(str, o["scenarios"] or []))))
    return opened


# What brings the star of a mission out, by the names the disc has for it, as far as the engine has it in any level:
# the large crystal cage, the note fairy, the puzzle of panels, 100 coins, the king of the lava, the great bosses
BRINGS = {"\u30c7\u30a3\u30ce\u30d1\u30c3\u30af\u30f3Vs2", "\u30dc\u30b9\u30d9\u30fc\u30b4\u30de\u30f3", "\u30c1\u30b3\u96c6\u3081", "\u30af\u30ea\u30dc\u30fc\u5168\u6ec5\u30c1\u30a7\u30c3\u30ab\u30fc", "\u58ca\u308c\u308b\u7c60[\u56de\u8ee2\u30bf\u30a4\u30d7]",        # the Lumas, the Goombas, the turning cage
          "\u30af\u30ea\u30b9\u30bf\u30eb\u30b1\u30fc\u30b8[\u5927]", "\u97f3\u7b26\u306e\u5996\u7cbe", "\u30d5\u30ea\u30c3\u30d7\u30d1\u30cd\u30eb\u76e3\u8996\u8005",
          "\uff11\uff10\uff10\u679a\u30b3\u30a4\u30f3", "\u30aa\u30bf\u30ad\u30f3\u30b0",
          "\u30dc\u30b9\u30ab\u30e1\u30c3\u30af", "\u30c8\u30a5\u30fc\u30e0\u30b9\u30d1\u30a4\u30c0\u30fc",       # Kamella, Tarantox
          "\u30b4\u30df\u7ba1\u7406\u4eba",              # the robot with the rubbish
          "\u30b9\u30ab\u30eb\u30b7\u30e3\u30fc\u30af", "\u30a6\u30a9\u30fc\u30bf\u30fc\u30d0\u30ba\u30fc\u30ab", "\u30a8\u30ec\u30af\u30c8\u30ea\u30c3\u30af\u30d0\u30ba\u30fc\u30ab",       # Kingfin, the gunner under glass twice
          # Megaleg, Bowser, Bowser Jr.'s airship, Bowser twice more
          "\u4e09\u811a\u30dc\u30b9", "\u30af\u30c3\u30d1\u5927\u738b\uff08\uff36\uff33\uff11\uff09", "\u30af\u30c3\u30d1\uff2a\uff52\u30b7\u30c3\u30d7", "\u30af\u30c3\u30d1\u5927\u738b\uff08\uff36\uff33\uff12\uff09", "\u30af\u30c3\u30d1\u5927\u738b\uff08\uff36\uff33\uff13\uff09"}


def early_stars(scenarios, also=()):
    """A star whose bringer (a boss, a race, something to collect) is not in the engine stands at its place from the start"""
    early = []
    for s in scenarios:
        if not s.get("appear_power_star_obj") or s["appear_power_star_obj"] in BRINGS or s["appear_power_star_obj"] in also or s.get("comet") == "Purple": continue
        s["appear_power_star_obj"] = None; early.append(s["no"])
    return sorted(early)


def bring_near(data, choice):
    """Some galaxies are two places far apart, more than the engine's numbers reach. "shift" in galaxies.json is [x that lies between
    them, how far the place below it moves, how far the one above]"""
    if "shift" not in choice: return data
    middle, low, high = choice["shift"]; to = lambda p: [v + d for v, d in zip(p, high if p[0] > middle else low)]
    for o in data["objects"]:
        o["world"], o["local"] = ({**o[k], "pos": to(o[k]["pos"])} for k in ("world", "local")); o["raw"] = [to(o["raw"][0]), *o["raw"][1:]]
    for r in data["rails"]:
        for p in r["points"]: p.update({k: to(p[k]) for k in ("pos", "ctrl_in", "ctrl_out")})
    return data


class Level:
    """The drawn and the solid triangles of a galaxy, in the world of the original"""
    def __init__(self, disc, galaxy, known, choice):
        self.shelf, self.choice = Shelf(disc), choice
        self.source = Galaxy(self.shelf.dump, galaxy); self.data = bring_near(self.source.build(), choice)
        for o in self.data["objects"]:                                                             # the bosses and the rides are there when Mario comes
            if settings()["types"].get(o["name"]) in ("bowser", "bowserjr", "megaleg", "driftpearl", "rollglobe"): (o.get("switches") or {}).pop("SW_APPEAR", None)
            if o["name"].startswith("TreasureBox"):                                                 # what is in a chest (finds.c)
                inside = [i for i, n in enumerate(("Empty", "Coin", "OneUp", "LifeUp", "BlueChip", "YellowChip", "AirBubble")) if o["name"].endswith(n)]
                o["args"] = [*(list(o["args"]) + [-1] * 8)[:7], inside[0] if inside else 0]
            if o["name"] == "BossKameck":                                                            # Kamella: the paths of her three rounds, and of the two who help her in the last
                mine = [c for c in self.data["objects"] if c["fields"].get("ParentID", -1) >= 0 and c["zone_placement"] == o["zone_placement"] and c.get("rail") is not None]
                ways = [c["rail"] for c in sorted((c for c in mine if c["name"] == "BossKameckMoveRail"), key=lambda c: c["args"][0])]; help = [c["rail"] for c in mine if c["name"] == "ChildKameck"]
                o["args"] = [o["args"][0], *(ways + [-1] * 3)[:3], *(help + [-1] * 2)[:2], -1, -1]
            if o["name"] == "ChildKuribo": o["args"] = [*(list(o["args"]) + [-1] * 8)[:7], 77]         # one of those that all have to go
            if o["name"] == "CoinReplica": o["name"] = "Coin"; o["switches"] = {"SW_APPEAR": v for k, v in (o.get("switches") or {}).items() if k == "SW_A"}      # out of a cage
            for key in (o["name"], "%s@%s" % (o["name"], o["zone"])):
                if key in choice.get("move", {}): self.move(o, choice["move"][key])
        for o in self.data["objects"]: o["name"] = LOOKS.get(o["name"], o["name"])
        self.add_places(); self.add_ways(); self.mark_balls()
        single_coins(self.data); self.opened = open_ways(self.data["objects"], known); self.early = early_stars(self.data["scenarios"], choice.get("brings", ())); self.lines = GalaxyLines(self.data, self.source, known)
        self.ground, self.skies, self.missing = sort_objects(self.shelf, self.data["objects"], known, choice)
        self.surfaces, self.drawn, self.solid, self.models, self.tables = [], [], [], {}, {}
        self.movers, stays, self.machine = [], [], []
        for number, part in enumerate(choice.get("machine", ())):                                  # a boss made of many models: which of them move as one
            ref = part["at"]; found = [o for o in self.data["objects"] if o["name"] in part["parts"] and o["args"][0] in part["joints"] and math.dist(o["world"]["pos"], ref) < 4500]
            if not found: sys.exit("machine part %d: none of its models are in the level" % number)
            self.machine.append((number, part, found))
        for o in self.ground:
            how = moves(self, o)
            if how and o["name"] not in LANDS and (len(self.collision(o["name"])) > PART_SOLID or self.reach(o) > PART_RADIUS): how = None
            self.movers.append((o, how)) if how else stays.append(o)
        self.ground = one_of_each(stays); self.every = scen_mask([s["no"] for s in self.data["scenarios"]])
        self.surfaces, self.models = [], {}
        self.share_bits()

    def move(self, o, to):
        """Puts an object at another place of the galaxy, where our own deck is"""
        o["world"]["pos"] = [float(v) for v in to]; o["zone_placement"] = -1; o["local"] = {"pos": list(o["world"]["pos"]), "rot": [0.0, 0.0, 0.0], "scale": o["world"]["scale"]}; o["raw"] = (tuple(float(v) for v in to), (0.0, 0.0, 0.0), o["raw"][2])

    def add_object(self, name, at, args=(), fields=None):
        """An object that the galaxy's own list does not have"""
        trs = {"pos": [float(v) for v in at], "rot": [0.0] * 3, "scale": [1.0] * 3}; o = {"index": len(self.data["objects"]), "name": name, "zone": self.data["galaxy"], "zone_placement": -1,
            "local": trs, "world": copies.deepcopy(trs), "args": (list(args) + [-1] * 8)[:8], "switches": {}, "fields": fields or {}, "scenarios": [s["no"] for s in self.data["scenarios"]], "raw": [trs["pos"], trs["rot"], trs["scale"]]}
        self.data["objects"].append(o); return o

    def add_places(self):
        """Planets that the original only brings out for a fight: [model, middle, how far its gravity reaches, missions]"""
        for name, at, reach, *missions in self.choice.get("places", ()):
            o = self.add_object(name, at); o["scenarios"] = missions[0] if missions else o["scenarios"]
            if reach: self.add_object("GlobalPointGravity", at, fields={"Range": float(reach), "Distant": 0.0, "Priority": 9, "Inverse": -1, "Power": "Normal", "Gravity_type": "Normal"})

    def add_ways(self):
        """Sling stars of our own, where a ride that the engine does not have was the only way on: [from, highest point, to, ticks],
        or, where no throw would get there, [from, three or more points of a curve, ticks]"""
        for start, *way, ticks in self.choice.get("ways", ()):
            if len(way) > 2: way.insert(0, start)
            points = []
            for k, p in enumerate(way):
                a, b = way[max(k - 1, 0)], way[min(k + 1, len(way) - 1)]; bend = [(y - x) / 6 if 0 < k < len(way) - 1 and len(way) > 2 else 0.0 for x, y in zip(a, b)]
                points.append({"pos": [float(v) for v in p], "ctrl_in": [v - d for v, d in zip(p, bend)], "ctrl_out": [v + d for v, d in zip(p, bend)], "args": [-1] * 8})
            self.data["rails"].append({"index": len(self.data["rails"]), "zone": self.data["galaxy"], "closed": "OPEN", "args": [-1] * 8, "points": points})
            self.add_object("SpinDriver", start, [ticks])["rail"] = len(self.data["rails"]) - 1

    def mark_balls(self):
        """The holes and cups for a rolling ball stay scenery; a marker next to each tells rides.c what they do (args[7])"""
        self.tracks = []
        for o in list(self.data["objects"]):
            what = {"BallRail": 0, "JumpHole": 1, "BallOpener": 2, "SphereRailDash": 3}.get(o["name"])
            if what is None: continue
            if what in (1, 2): o = copies.deepcopy(o); o["index"] = len(self.data["objects"]); o["name"] = "BallMark"; o["switches"] = {}; self.data["objects"].append(o)
            o["args"] = (list(o["args"]) + [-1] * 8)[:7] + [what]
            if what in (0, 3) and o.get("rail") is not None:
                p = self.data["rails"][o["rail"]]["points"]; path = []
                for a, b in zip(p, p[1:]):
                    n = max(2, min(12, round(math.dist(a["pos"], b["pos"]) / 350)))
                    for i in range(n + (b is p[-1])):
                        t = i / n; u = 1 - t; path.append(tuple(u ** 3 * w + 3 * u * u * t * x + 3 * u * t * t * y + t ** 3 * z for w, x, y, z in zip(a["pos"], a["ctrl_out"], b["ctrl_in"], b["pos"])))
                self.tracks.append(path)

    def missions(self, o):
        m = scen_mask(o["scenarios"])
        return 0 if m == self.every else sum({1 << b for k, b in enumerate(self.bits) if m >> k & 1 and b < 6})

    def share_bits(self):
        """The bit that stands for each mission on a triangle. There is room for six: with more missions, those that see the same share one"""
        n = max(s["no"] for s in self.data["scenarios"]); self.bits = list(range(n))
        if n <= 6: return
        masks = sorted({scen_mask(o["scenarios"]) for o in self.ground} - {self.every}); seen = {(0,) * len(masks): 6}      # 6: none of its own
        for k in range(n): self.bits[k] = seen.setdefault(tuple(m >> k & 1 for m in masks), len(seen) - 1)
        if max(b for b in self.bits if b != 6) > 5: sys.exit("the missions differ in more ways than a triangle can tell")

    def load(self):
        for o in self.ground:
            place = pool.placement_world(o, self.data["zone_placements"]); first = len(self.drawn)
            for tri, s in self.model(o["name"]):
                self.drawn.append(([at(place, p) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, self.missions(o)))
            # seen from close by a small planet fills the view as a large one does; what Mario cannot stand on counts less
            area = sum(size(cross(*t[0])) for t in self.drawn[first:]) / 2; whose = o["index"], min(max(math.sqrt(1e7 / max(area, 1)), 0.31), 5) if self.collision(o["name"]) else 0.3, o["name"]
            for k in range(first, len(self.drawn)): self.drawn[k] = (*self.drawn[k][:4], Part(self.drawn[k][4], whose))
            for tri, attributes in self.collision(o["name"]): self.solid.append(([at(place, p) for p in tri], attributes, self.missions(o)))
        for path in self.tracks: self.put("track", shapes.stand(shapes.track(path)))

    def put(self, name, made, solid=False):
        surface, faces = made; s = len(self.surfaces); self.surfaces.append(["own_%s_%d" % (name, s), surface])
        for points, uvs in faces:
            self.drawn.append((points, uvs, [None] * 3, s, 0))
            if solid: self.solid.append((points, (0, 0, 0), 0))

    def reach(self, o):
        big = max(o["world"]["scale"]); points = [p for tri, _ in self.collision(o["name"]) for p in tri] or [p for tri, _ in self.model(o["name"]) for p, _, _ in tri]
        return max(map(size, points), default=0) * big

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
        if name in self.choice.get("colours", ()):                             # painted by an animation: the model itself says black
            for (material, k), colour in colours_of(arc.get(files["wait.brk"])).items():
                for surface, known in zip(surfaces, model.materials):
                    if known["name"] == material and k < 3: surface.regs[k] = colour
        vtx, _ = model.sec["VTX1"]; p = vtx + u32(data, vtx + 8); paint = u32(data, vtx + 0x0C + 3 * 4); form = None
        while u32(data, p) != 0xFF:
            if u32(data, p) == 11: form = u32(data, p + 8)
            p += 16
        numbers = {}; normals = figures_j3d.Model(data).arrays.get(10) if self.choice.get("mirror") else None
        for shape in model.shapes:
            if shape["material"] is None or shape["material"] in self.choice.get("bare", {}).get(name, ()): continue      # layers of a model to leave out
            raised = self.choice.get("raised", {}).get(name, {}).get(str(shape["material"]), 0)          # a pattern in the very plane of what it lies on, which would flicker
            surface = surfaces[shape["material"]]; surface.name = model.materials[shape["material"]]["name"]
            if shape["material"] not in numbers:
                numbers[shape["material"]] = len(self.surfaces); self.surfaces.append(["%s_%d" % (name.lower(), shape["material"]), surface])
            src = surface.source(surface.first[0]) if surface.first else None; array = model.arrays.get(13 + src) if src is not None else None
            shine = self.choice.get("mirror") and not surface.first and next(((c, m) for c, m in filter(None, surface.orders) if c < 8 and m < 8 and surface.maps[m] and surface.gens[c][1] == 1), None)
            if shine: surface.first = shine                                 # a picture of the surroundings, laid by the direction of the surface: as seen from above and in front
            corners = []
            for drw, att in shape["verts"]:
                if 9 not in att: corners.append(None); continue
                uv = surface.lay(surface.first[0], *array[att[13 + src]][:2]) if array and 13 + src in att else (0.0, 0.0)
                if surface.first and surface.gens[surface.first[0]][1] == 1 and normals and 10 in att:
                    n = normals[att[10]]; uv = 0.5 + 0.48 * n[0], 0.5 - 0.48 * (0.7 * n[1] - 0.7 * n[2])
                if array: uv = [x / (2 if surface.maps[surface.first[1]].wrap[k] == 2 else 1) for k, x in enumerate(uv)]
                c = vtx + paint + 4 * att[11] if paint and form == 5 and 11 in att and surface.painted else None
                at = model.position(drw, att[9])
                if raised: at = (at[0], at[1] + raised, at[2])
                corners.append((at, (uv[0], 1 - uv[1]), tuple(data[c:c + 3]) if c else None))
            for t in shape["tris"]:
                if all(corners[v] for v in t): out.append(([corners[v] for v in t], numbers[shape["material"]]))
        if name in self.choice.get("joints", {}): out[:] = pieces_with(out, self.shelf.disc, name, self.choice["joints"][name])
        return out

    def collision(self, name):
        """[(three points clockwise, (floor, wall, camera passes))]"""
        if name in self.tables: return self.tables[name]
        out = self.tables[name] = []; arc, files = self.shelf.get(name)
        stem = self.choice.get("collision", {}).get(name, name.lower())
        path = files.get(stem + ".kcl") or next((files[f] for f in sorted(files) if f.endswith(".kcl")), None)
        if not path: return out
        out += self.ground_file(arc, path)
        if name in HALVES:
            half, joints = HALVES[name]; model = pool.Model(arc.get(files[name.lower() + ".bdl"])); half = self.ground_file(arc, files[half])
            for j in joints:
                m = model.bind_world[j]; out += [([tuple(sum(m[r][k] * v for k, v in enumerate((*p, 1.0))) for r in range(3)) for p in tri], a) for tri, a in half]
        return out

    def ground_file(self, arc, path):
        out = []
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
        pictures = {}; self.paints = {}
        for entry, p, (a, b) in zip(self.surfaces, paint, area):
            surface = entry[1]; mean = [v / p[3] for v in p[:3]] if p[3] else [1.0] * 3; self.paints.setdefault(entry[0], (surface, mean))
            px = surface.picture(mean); name = pictures.setdefault(tuple(px), entry[0])
            entry[2:5] = [name, px, min(max(math.sqrt(a / b), 50.0), 20000.0) if b > 1e-9 else 1000.0]


    def write_sharp(self, folder, names):
        """The pictures again in full size, for convert.py, which gives each as much of the level's texture memory as it is worth"""
        os.makedirs(folder, exist_ok=True)
        for f in os.listdir(folder): os.remove(os.path.join(folder, f))
        halves = {}
        for name in sorted(names):
            surface, mean = self.paints[name]
            if not hasattr(surface, "full"): continue             # our own
            size, half = surface.full()
            if size == (32, 32) and not any(half): continue
            write_png(os.path.join(folder, name + ".png"), *size, surface.picture(mean, *size, half)); halves[name] = half
        with open(os.path.join(folder, "halves.json"), "w") as f: json.dump(halves, f)


# --- reduction ---------------------------------------------------------------------------------------------------------
class Part(int):
    """The number of a material that knows (object, how much it counts, model)"""
    def __new__(cls, value, whose): self = super().__new__(cls, value); self.whose = whose; return self


def reduce(tool, scratch, triangles, wanted, error=0.0, piece=0.0, apart=False):
    """triangles: ([(x, y, z, u, v, r, g, b)] * 3, number of the material). piece: separate parts up to this size may go altogether"""
    pack = struct.Struct("<24fi"); whose = [getattr(m, "whose", None) for _, m in triangles]; objects = {}                # Part: which object a triangle is of
    for w in whose:
        if w: objects.setdefault(w[0], (len(objects), w))
    with open(scratch + ".in", "wb") as f:
        f.write(struct.pack("<4i4f", len(triangles), wanted, len(objects), apart, error, piece, 0, 0)); f.write(b"".join(pack.pack(*c[0], *c[1], *c[2], m) for c, m in triangles))
        f.write(struct.pack("<%di" % len(whose), *(objects[w[0]][0] if w else -1 for w in whose)) + struct.pack("<%df" % len(objects), *(w[1] for _, w in objects.values())))
    said = subprocess.check_output([tool, scratch + ".in", scratch + ".out"]).decode().strip()
    with open(scratch + ".out", "rb") as f: b = f.read()
    os.remove(scratch + ".in"); os.remove(scratch + ".out")
    left = struct.unpack("<i", b[:4])[0]; end = 4 + left * pack.size; marks = {n: w for n, w in objects.values()}
    return [((v[0:8], v[8:16], v[16:24]), Part(v[24], marks[n]) if n >= 0 else v[24]) for v, (n,) in zip(pack.iter_unpack(b[4:end]), struct.iter_unpack("<i", b[end:]))], said


def share_out(tool, scratch, triangles, wanted, error, piece):
    """As reduce, but no model may take more than its share of the triangles for itself: the others would be left with next to nothing"""
    own, said, cap, whole, name = [], [], max(wanted // 3, 900), (triangles, wanted), lambda t: getattr(t[1], "whose", (0, 0, ""))[2]
    whose = {}
    for t in triangles: whose[name(t)] = max(whose.get(name(t), 0), getattr(t[1], "whose", (0, 0, ""))[1])
    while True:
        few, word = reduce(tool, scratch, triangles, wanted, error, piece); many = collections.Counter(map(name, few)); many.pop("", None)
        top = lambda m: max(cap if whose[m] > 0.3 else cap // 4, 12 * len({t[1].whose[0] for t in triangles if name(t) == m})); greedy = [m for m, n in many.items() if n > top(m) * 1.25]
        if not greedy:
            if said and len(few) < wanted * 0.97 and len(own) + len(few) < len(whole[0]):                # more than the others can use: larger shares
                own, said, cap, (triangles, wanted) = [], [], cap * 3 // 2, whole; continue
            return own + few, "; ".join(said + [word])
        for m in greedy:
            mine = [t for t in triangles if name(t) == m]; kept, _ = reduce(tool, scratch, mine, top(m), error, piece, True); own += kept; wanted -= len(kept); said.append("%s: %d instead of %d" % (m, len(kept), many[m]))
        triangles = [t for t in triangles if name(t) not in greedy]


def hull(points):
    """The closed shape around some points: triangles in the order that the disc has them. A point at a time, the faces that see it are replaced"""
    points = sorted({tuple(round(v / 8) * 8.0 for v in p) for p in points}); sub = lambda a, b: tuple(x - y for x, y in zip(a, b)); dot = lambda a, b: sum(x * y for x, y in zip(a, b))
    normal = lambda a, b, c: (lambda u, v: (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]))(sub(b, a), sub(c, a))
    a = points[0]; b = max(points, key=lambda p: size(sub(p, a))); c = max(points, key=lambda p: size(normal(a, b, p))); n = normal(a, b, c); d = max(points, key=lambda p: abs(dot(n, sub(p, a))))
    if dot(n, sub(d, a)) > 0: b, c = c, b
    faces = {(a, b, c), (a, d, b), (b, d, c), (c, d, a)}
    for p in points:
        seen = [f for f in faces if (lambda n: dot(n, sub(p, f[0])) > 1e-3 * size(n))(normal(*f))]
        edges = {(f[i], f[(i + 1) % 3]) for f in seen for i in range(3)}; faces.difference_update(seen)
        faces.update((x, y, p) for x, y in edges if (y, x) not in edges)
    return [f[::-1] for f in faces if size(normal(*f)) > 1]


def slab_hulls(triangles, axis, cuts):
    """Closed shapes for the slices of a limb between the cuts: machines are hollow, and Mario would fall into them"""
    out = []
    for lo, hi in zip(cuts, cuts[1:]):
        points = []
        for tri in triangles:
            for i in range(3):
                p, q = tri[i], tri[(i + 1) % 3]
                if lo <= p[axis] <= hi: points.append(p)
                for cut in (lo, hi):
                    if (p[axis] - cut) * (q[axis] - cut) < 0: t = (cut - p[axis]) / (q[axis] - p[axis]); points.append(tuple(cut if k == axis else a + (b - a) * t for k, (a, b) in enumerate(zip(p, q))))
        out.append(hull(points))
    return out


def pieces_of(faces):
    """Triangles sorted into the pieces that hang together"""
    up, place = {}, lambda c: tuple(round(v) for v in c[:3])
    def top(p):
        while up.setdefault(p, p) != p: p = up[p]
        return p
    for corners, _ in faces:
        for c in corners[1:]: up[top(place(c))] = top(place(corners[0]))
    out = collections.defaultdict(list)
    for f in faces: out[top(place(f[0][0]))].append(f)
    return list(out.values())


def drawn_triangles(level):
    out = []
    for points, uvs, colours, s, missions in level.drawn:
        surface, repeat = level.surfaces[s][1], level.surfaces[s][4] * TEXTURE_SHARE; corners = []
        for p, uv, c in zip(points, uvs, colours):
            lit = surface.light(c) if c else None
            corners.append((*p, uv[0] * repeat, uv[1] * repeat, *(v * LIGHT_UNITS for v in lit or (1, 1, 1))))
        out.append((corners, Part(s << 8 | missions, missions.whose) if isinstance(missions, Part) else s << 8 | missions))
    return out


class ObjFile:
    def __init__(self, name, scale=0.001): self.name, self.scale, self.lines, self.v, self.vt, self.material = name, scale, ["mtllib %s.mtl" % name], {}, {}, None

    def number(self, table, kind, values):
        if values not in table: table[values] = len(table) + 1; self.lines.append(kind + " " + " ".join("%.6f" % v for v in values))
        return table[values]

    def face(self, material, points, uvs=None):
        p = [self.number(self.v, "v", tuple(round(x * self.scale, 6) for x in q)) for q in points]
        if len(set(p)) < 3 or (self.scale == 0.001 or self.name.startswith("mv_")) and thin(points, 1.5 if uvs else 0.9): return False       # nothing left in whole units
        if not all(any(cross(*([whole(x * self.scale * 1000) for x in q] for q in points))) for whole in (int, round)): return False       # a figure's points on one line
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
    if wall == 7: words.append("honey")
    if through: words.append("nocamera")
    return "solid_%d_%d_%d_%x:%s" % (floor, wall, through, missions, ",".join(words))


def report(level):
    count = collections.Counter(o["name"] for o in level.ground)
    for name, n in sorted(count.items()):
        t, c = len(level.model(name)), len(level.collision(name)); switched = any(o["switches"] for o in level.ground if o["name"] == name)
        print("  %-30s x%-3d %5d triangles, %4d solid%s%s" % (name, n, t, c, ", has switches" if switched else "",
              ", moves in the original" if any(o.get("rail") is not None for o in level.ground if o["name"] == name) else ""))
    for name, n in sorted(collections.Counter(o["name"] for o, _ in level.movers).items()): print("  %-30s x%-3d moves, turns or appears" % (name, n))
    print("  skies: %s" % (", ".join(sorted(set(level.skies))) or "none"))
    if level.early: print("  what brings the star is not in the engine, so it is there from the start: missions %s" % " ".join(map(str, level.early)))
    if level.opened: print("  open from the start, nothing here sets the switch: %s" % ", ".join(level.opened))
    print("  not in the engine: %s" % (", ".join("%s x%d" % x for x in sorted(level.missing.items())) or "nothing"))


def figure_files(folder, name, surfaces, faces, scale):
    """A figure's model with its pictures, and its line for the asset compiler"""
    os.makedirs(folder, exist_ok=True); obj, materials = ObjFile(name, scale), {}
    for corners, m in ((c[::-1], m) for c, m in faces):          # the disc has them clockwise, the figures of the engine the other way round
        entry = surfaces[m >> 8]; repeat = entry[4] * TEXTURE_SHARE; materials[entry[0]] = entry[2]
        obj.face(entry[0], [c[:3] for c in corners], [(c[3] / repeat, c[4] / repeat) for c in corners])
    obj.save(folder, materials)
    for entry in surfaces: write_png(os.path.join(folder, entry[2] + ".png"), 32, 32, entry[3])
    return ["figure %s %s.obj 0.2 0.4" % (name, name), "end"]


def attribute_of(floor, wall):
    """COL_ values of the engine for a surface, as stage_extras.c gives them to the level's own triangles"""
    return (2 if floor in (1, 25, 31) else 0) | (4 if floor in (2, 19) else 0) | (0x20 if wall == 7 else 0) | (0x40 if wall in (3, 8) else 0) | \
        (0x80 if floor in (5, 33) else 0) | (0x100 if floor == 10 else 0) | (0x200 if wall == 1 else 0)


def thwomps(data):
    """Every Thwomp of a galaxy: where it lands, how far up it waits and for how long, its switch and size (Dossun.cpp in Petari)"""
    out = []
    for o in data["objects"]:
        if o["name"] != "Dossun" or not o["scenarios"]: continue
        m = pool.placement_world(o, data["zone_placements"]); col = lambda k: [m[i][k] / (size([m[j][k] for j in range(3)]) or 1) for i in range(3)]
        high, wait = (v if v >= 0 else d for v, d in zip(o["args"], (1000, 180))); sw = o.get("switches") or {}
        out.append({"pos": [round(v * 256) for v in g2p([m[i][3] for i in range(3)])], "up": [round(v * 16384) for v in g2v(col(1))], "front": [round(v * 16384) for v in g2v(col(2))], "height": high, "wait": wait,
                    "start": switch_key(data["zone_list"].index(o["zone"]), sw["SW_A"]) if "SW_A" in sw else -1, "scale": round(64 * abs(o["world"]["scale"][0])), "missions": scen_mask(o["scenarios"])})
    return out


def riders(level):
    """Gravity that goes along with a platform: [number of the platform, middle of the gravity as the game has it]. An area names the
    platform that carries it by its number on the disc, which build() leaves out"""
    data, at, known, number = level.data, 0, {}, {o["index"]: k for k, (o, _) in enumerate(level.movers)}; rows = []
    for zone, place in [(level.source.name, -1)] + [(p["zone"], p["index"]) for p in data["zone_placements"]]:       # in the order in which build() numbers them
        if zone not in data["zone_list"]: continue
        for _, file, row in level.source.read_zone(zone)["entries"]:
            known.setdefault((zone, place, file.lower(), row.get("l_id")), []).append(at); at += 1
    for o in data["objects"]:
        if o["name"] not in GRAVITY_KINDS or o["name"] == "GlobalWireGravity" or not o["scenarios"]: continue
        link = next(((file, o["fields"][k]) for k, file in (("MapParts_ID", "mappartsinfo"), ("Obj_ID", "objinfo")) if (o["fields"].get(k) or 0) >= 0 and k in o["fields"]), None)
        m = pool.placement_world(o, data["zone_placements"]); up = [m[i][1] / (size([m[j][1] for j in range(3)]) or 1) for i in range(3)]
        far = 500 * abs(o["world"]["scale"][1]) if o["name"] in ("GlobalCubeGravity", "GlobalPlaneGravityInBox") else 0          # the compiler keeps the middle of a box, the disc that of its floor
        for host in known.get((o["zone"], o["zone_placement"], *link), ()) if link else ():
            if host in number: rows.append([number[host], [round(v * 256) for v in g2p([m[i][3] + up[i] * far for i in range(3)])]])
    return rows


def build_movers(level, tool, folder, name):
    """Figures and solid triangles of the platforms that move. tables.py puts what this returns into the game's tables"""
    shapes, places, lines, keep = {}, [], [], (level.surfaces, level.drawn, level.models)
    for o, how in level.movers:
        scale = tuple(round(abs(v), 3) for v in o["world"]["scale"]); shape = (o["name"], scale)
        if shape not in shapes:
            what = {"figure": None, "solid": [], "attribute": 0, "reach": 0, "size": 1}; shapes[shape] = len(shapes), what; own = "mv_%s_%d" % (name, len(shapes) - 1)
            level.surfaces, level.drawn, level.models = [], [], {}; big = lambda p: tuple(x * s for x, s in zip(p, scale))
            for tri, s in level.model(o["name"]): level.drawn.append(([big(p) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, 0))
            solid = [([big(p) for p in tri], a) for tri, a in level.collision(o["name"])]
            what["reach"] = round(max([size(p) for points, *_ in level.drawn for p in points] + [size(p) for tri, _ in solid for p in tri] + [100]))
            while what["reach"] > 8000 * what["size"]: what["size"] *= 2       # a figure's numbers end at 8191 units: larger ones are kept smaller
            if level.drawn:
                level.bake(); wanted = level.choice.get("part_triangles", {}).get(o["name"], min(len(level.drawn), 40 + what["reach"] // 12, 200)); full = drawn_triangles(level)
                if isinstance(wanted, list):          # so many for each of its materials, of which small pieces of up to 20 keep half, or all if there is only one like that
                    faces = []
                    for s, n in enumerate(wanted):
                        found = sorted(pieces_of([f for f in full if f[1] >> 8 == s]), key=len)
                        for k, piece in enumerate(found):
                            alone = sum(len(p) == len(piece) for p in found) == 1; share = max(len(piece) // (1 if alone else 2), 2) if len(piece) <= 20 else max(n // (len(found) - k), 2); n -= share; faces += reduce(tool, os.path.join(folder, name, own), piece, share)[0]
                else: faces, _ = reduce(tool, os.path.join(folder, name, own), full, wanted)
                if faces: what["figure"] = own; lines += figure_files(os.path.join(folder, name, "assets", "figures", own), own, level.surfaces, faces, 0.004 / what["size"])
            if solid:
                codes = collections.Counter(a for _, a in solid); (floor, wall, _), _ = codes.most_common(1)[0]
                if not wall: wall = next((a[1] for a in codes if a[1] == 7), 0)
                what["attribute"] = attribute_of(floor, wall); error = COLLISION_ERROR; land = o["name"] in LANDS      # their quicksand is a surface of its own
                full = [([(*p, 0, 0, 0, 0, 0) for p in tri], 256 * (land and a[0] == 25)) for tri, a in solid]
                while True:
                    few, _ = reduce(tool, os.path.join(folder, name, own), full, 0, error)
                    if len(few) <= PART_MOST * (4 if land else 1) or error > 300: break
                    error *= 1.6
                what["solid"] = [[round(x) for c in corners[::-1] for x in c[:3]] for corners, _ in few]
                if land: what["own"] = [2 if m else 0 for _, m in few]
        m = pool.placement_world(o, level.data["zone_placements"]); col = lambda k: [m[i][k] / (size([m[j][k] for j in range(3)]) or 1) for i in range(3)]
        places.append(dict(how, shape=shapes[shape][0], pos=[round(v * 256) for v in g2p([m[i][3] for i in range(3)])], up=[round(v * 16384) for v in g2v(col(1))],
                           front=[round(v * 16384) for v in g2v(col(2))], missions=scen_mask(o["scenarios"]), name=o["name"]))
    for number, part, found in level.machine:
        own = "mv_%s_%d" % (name, len(shapes)); what = {"figure": None, "solid": [], "attribute": 0, "reach": 100, "size": 1}; shapes[number, own] = len(shapes), what
        level.surfaces, level.drawn, level.models = [], [], {}; solid, pieces = [], []
        for o in found:
            m = pool.placement_world(o, level.data["zone_placements"]); wide = part.get("wide", {}).get(o["name"], 1.0)
            here = lambda p: tuple(v - r for v, r in zip(at(m, (p[0] * wide, p[1], p[2] * wide)), part["at"]))
            first, under = len(level.drawn), len(solid)
            for tri, s in level.model(o["name"]): level.drawn.append(([here(p) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, 0))
            solid += [([here(p) for p in tri], a) for tri, a in level.collision(o["name"])]; pieces.append((o["name"], first, len(level.drawn), under, len(solid)))
        level.bake(); light = part.get("light", 1.0)                              # the original lights it, here the pictures have to be brighter
        for entry in level.surfaces: entry[3] = [tuple(min(255, round(v * light)) for v in q[:3]) + tuple(q[3:]) for q in entry[3]]
        full, share = drawn_triangles(level), part["triangles"]
        if isinstance(share, dict):                                               # so many triangles for each of the models: together, the small ones would be flattened
            faces = [f for piece, first, end, _, _ in pieces if share.get(piece) for f in reduce(tool, os.path.join(folder, name, own), full[first:end], share[piece], 0.0, part.get("crumbs", 0.0))[0]]
        else: faces, _ = reduce(tool, os.path.join(folder, name, own), full, share, 0.0, part.get("crumbs", 0.0))
        what["figure"] = own; lines += figure_files(os.path.join(folder, name, "assets", "figures", own), own, level.surfaces, faces, 0.004)
        full, error = [([(*p, 0, 0, 0, 0, 0) for p in tri], 0) for tri, _ in solid], COLLISION_ERROR
        share = part.get("solid", PART_MOST)
        if "slabs" in part:
            few = [f for shape in slab_hulls([t for t, _ in solid], part["slabs"][0], part["slabs"][1:]) for f in reduce(tool, os.path.join(folder, name, own), [([(*p, 0, 0, 0, 0, 0) for p in t], 0) for t in shape], share)[0]]; error = 0
        elif isinstance(share, dict):
            few = [f for piece, _, _, first, end in pieces if share.get(piece) and end > first for f in reduce(tool, os.path.join(folder, name, own), full[first:end], share[piece])[0]]
        while solid and "slabs" not in part and not isinstance(share, dict):
            few, _ = reduce(tool, os.path.join(folder, name, own), full, 0, error)
            if len(few) <= share or error > 300: break
            error *= 1.6
        if solid: what["solid"] = [[round(x) for c in corners[::-1] for x in c[:3]] for corners, _ in few]
        what["reach"] = round(max(size(p) for points, *_ in level.drawn for p in points))
        print("  machine part %d: %d models, %d figure triangles, %d of %d solid, %.0f units off, reach %d" % (number, len(found), len(faces), len(what["solid"]), len(solid), error, what["reach"]))
        for k in range(part.get("times", 1)):
            places.append({"rail": -1, "wait": 0, "turn": 0, "angle": 0, "axis": 100 + 10 * k + number, "stop": 0, "again": 0, "appear": -1, "start": -1, "shape": shapes[number, own][0], "pos": [0, 0, 0],
                           "up": [0, 0, 16384], "front": [0, 16384, 0], "missions": 255, "name": "machine"})
    level.surfaces, level.drawn, level.models = keep
    print("  moving parts: %d of %d shapes, %d figure triangles at most each, %d solid" % (len(places), len(shapes), 200, sum(len(w["solid"]) for _, w in shapes.values())))
    with open(os.path.join(folder, name, "movers.json"), "w") as f: json.dump({"shapes": [w for _, w in shapes.values()], "places": places, "riders": riders(level), "thwomps": thwomps(level.data)}, f)
    return lines


def one_of_each(objects):
    """The original places the same thing at the same place once per mission. Of two triangles in one place the reduction keeps the first, and with it only the first one's mission"""
    first = {}
    for o in objects:
        key = o["name"], tuple(sorted((o.get("switches") or {}).items())), tuple(round(v, 1) for k in ("pos", "rot", "scale") for v in o["world"][k])
        if key in first: first[key]["scenarios"] = sorted({*first[key]["scenarios"], *o["scenarios"]})
        else: first[key] = o
    return list(first.values())


def build(root, out, name, disc):
    choice = settings()["levels"][name]; folder = os.path.join(out, name, "assets", "stages", name); os.makedirs(folder, exist_ok=True)
    known = kinds(root); level = Level(disc, choice["galaxy"], known, choice); level.load(); level.bake()
    print("%s (%s): %d triangles to draw, %d solid" % (name, choice["galaxy"], len(level.drawn), len(level.solid))); report(level)
    tool, scratch = os.path.join(root, "ds", "build", "reduce"), os.path.join(out, name, "reduce")
    full, own = drawn_triangles(level), []                                   # "fine": models with a share of their own, as the planet of a great fight
    for model, many in choice.get("fine", {}).items():
        mine = {s for s, entry in enumerate(level.surfaces) if entry[0].rpartition("_")[0] == model.lower()}
        if not mine: sys.exit("fine: %s is not in the level" % model)
        few, said = reduce(tool, scratch, [t for t in full if t[1] >> 8 in mine], many); print("  %s:" % model, said)
        own.append(few); full = [t for t in full if t[1] >> 8 not in mine]
    near, said = share_out(tool, scratch, full, choice.get("near", NEAR), choice.get("error", 0.0), NEAR_PIECE); print("  near:", said)
    wanted, piece = choice.get("far", FAR), FAR_PIECE; places = lambda faces: len({tuple(round(v) for v in c[:3]) for corners, _ in faces for c in corners})
    afar = [face for few in own for face in reduce(tool, scratch, few, FINE_FAR)[0]]; most = FAR_POINTS_MOST - places(afar)
    while True:
        far, said = share_out(tool, scratch, near, wanted, 0.0, piece)
        if places(far) <= most: break
        wanted, piece = wanted * 9 // 10, piece * 1.5
    print("  far:", said)
    near, far = near + [face for few in own for face in few], far + afar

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
    level.write_sharp(os.path.join(out, name, "sharp"), {level.surfaces[m >> 8][2] for _, m in near})

    lines = GalaxyLines(level.data, level.source, known).build(); odd = [line.split()[1] for line in lines if line.startswith("gravity ") and line.split()[1] not in GRAVITIES]
    late = {"id=%d" % o["index"]: switch_key(level.lines.zone_of(o), o["switches"]["SW_APPEAR"]) for o in level.data["objects"] if o["name"] in choice.get("gated", ()) and "SW_APPEAR" in (o.get("switches") or {})}
    for i, line in enumerate(lines):                                                                # launchers that wait for their switch; the recipes leave that out
        key = next((late[w] for w in line.split() if w in late), None) if line.startswith("object ") else None
        if key is not None: print("  waits for switch %d: %s" % (key, line.split()[1])); lines[i] = line + " sw=-1,-1,%d,-1,-1" % key if "sw=" not in line else sys.exit("gated: " + line)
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
    parts = build_movers(level, tool, out, name)
    lines = ["stage " + name] + ["  far %s_far.obj" % name] * has_far + ["  " + line for line in choice.get("stage", [])] + ["end"] + parts
    main = compile_assets(root, os.path.join(out, name), lines); tracks = [line.split()[1] for line in main if line.startswith("music ")]
    with open(os.path.join(out, name, "missions.txt"), "w") as f: f.write(" ".join(str(b + 1) for b in level.bits))      # for tables.py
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


def lay_flame(shelf):
    """A flame's colours lie along it and stay as they are beyond their ends: the picture has to hold the whole way"""
    for s, entry in enumerate(shelf.surfaces):
        v = [uv[1] for d in shelf.drawn if d[3] == s for uv in d[1]]; low, high = min(v), max(v); entry += [None] * 3 + [(low, high)]
        shelf.drawn = [d if d[3] != s else (d[0], [(u, 0.02 + 0.96 * (w - low) / (high - low)) for u, w in d[1]], *d[2:]) for d in shelf.drawn]


def flame(surface, ends):
    """Its picture: colours from nose to tail, torn by the noise that the original shifts them with"""
    colours, noise, out = surface.maps[0], surface.maps[1], []
    for y in range(32):
        for x in range(32):
            w = ends[0] + (ends[1] - ends[0]) * (1 - (y + 0.5) / 32); rough = noise.average((x + 0.5) / 32, (y + 0.5) / 32, 1 / 32, 1 / 32)[0] - noise.whole()[0]
            c = colours.average(0.5, min(max(1 - w + 1.2 * rough, 0.01), 0.99), 1 / 16, 1 / 64); out.append((*(round(255 * v) for v in c[:3]), 255 if c[3] > 0.45 else 0))
    return out


def particle_picture(disc, wanted):
    """A picture that the disc's particle effects are drawn with"""
    data = next(b for p, b in Dump(disc).arc("ParticleData/Effect.arc").files if p.lower().endswith(".jpc")); at = u32(data, 12)
    for _ in range(u16(data, 10)):
        if data[at + 12:at + 32].split(b"\0")[0].decode() == wanted: return Texture(data[at + 32:at + u32(data, at + 4)], 0)
        at += u32(data, at + 4)
    sys.exit("no particle picture " + wanted)


def bolts(folder, name, disc, what):
    """Lightning on the ground all around a spot: `rays` that lie on a ball of radius `ball`, and short ones that stand between them"""
    picture, px, (near, far, wide, ball), rays = particle_picture(disc, what["bolts"]), [], what["size"], what["rays"]
    for y in range(32):
        for x in range(32):
            r, g, b, a = picture.average(0.08 + 0.84 * (x + 0.5) / 32, 0.04 + 0.92 * (y + 0.5) / 32, 1 / 32, 1 / 32); v = max(r, g, b) * a
            core = min(max((v - 0.35) / 0.4, 0), 1); px.append((*(round(e + (255 - e) * core) for e in what["rim"]), 255 if v > 0.27 else 0))
    faces = []
    def quad(p, uv):
        for k in ((0, 1, 2), (0, 2, 3)): faces.append((tuple((*p[i], *uv[i], 1, 1, 1) for i in k), 0))
    for i in range(rays):
        a = 2 * math.pi * i / rays; ahead, side = (math.sin(a), math.cos(a)), (math.cos(a), -math.sin(a)); reach = far * (1 if i % 2 else 0.72); cuts = 3
        spot = lambda r, s: (ahead[0] * r + side[0] * s, math.sqrt(ball * ball - r * r - s * s) - ball, ahead[1] * r + side[1] * s)
        for k in range(cuts):
            r0, r1 = (near + (reach - near) * j / cuts for j in (k, k + 1)); v0, v1 = 1 - k / cuts, 1 - (k + 1) / cuts
            quad([spot(r0, -wide), spot(r0, wide), spot(r1, wide), spot(r1, -wide)], [(0, v0), (1, v0), (1, v1), (0, v1)])
        a += math.pi / rays; x, z = math.sin(a) * reach * 0.7, math.cos(a) * reach * 0.7; dx, dz = math.cos(a) * wide * 0.8, -math.sin(a) * wide * 0.8; low = spot(reach * 0.7, 0)[1]
        up = [(x - dx, low, z - dz), (x + dx, low, z + dz), (x + dx, low + 2.2 * wide, z + dz), (x - dx, low + 2.2 * wide, z - dz)]; uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
        quad(up, uv); quad(up[::-1], uv[::-1])
    return figure_files(folder, name, [[name + "_0", None, name + "_0", px, 1 / TEXTURE_SHARE]], faces, 0.004)


def mario_clips(root, folder, name, disc, clips):
    """More animations for Mario: the points of his figure in poses that the GBA build does not have. rides.c lays them on him"""
    import mario_figure as M
    made = os.path.join(root, "build", "constructed", "assets", "figures", "mario")
    for f in os.listdir(made):
        if not f.startswith("k_"): copy(os.path.join(made, f), os.path.join(folder, f))
    meta = json.loads(read_pak(os.path.join(root, "asset_construction", "mario_figure", "mario_figure.pak"))["meta.json"])
    src = M.Sources(Dump(disc), [(c[0], tuple(x / 1e10 for x in c[1:4]), tuple(x / 1e7 for x in c[4:7])) for c in meta["corrections"]])
    with open(os.path.join(folder, "mario_base.obj")) as f: base = [round(float(x) * 1e5) for line in f if line.startswith("v ") for x in line.split()[1:4]]
    if name == "marioscene":                                      # he goes far in some of them: scenes.py says where to
        still, body, far = src.pose, bosses.Skeleton(Dump(disc), "Mario", moves="MarioAnime"), {c[1] for c in clips}
        def pose(source, frame):
            out = still(source, frame)
            if source not in far: return out
            away = scenes.place(body, source, frame, True); return [[v - away[k // 4] if k % 4 == 3 else v for k, v in enumerate(m)] for m in out]
        src.pose = pose
    groups, lines = M.Builder(src, meta).groups({"mario": base}), ["figure %s mario_base.obj 0.1 0.5" % name]
    for clip, source, step, *many in clips:                       # many: as many poses as the animation has whose place it takes
        move = src.bck(source); loop = move.loop_mode == 2; count = many[0] - (not loop) if many else max(1, round(move.frame_count / step)); names = []
        spec = {"clips": {clip: {"group": 0, "bck": source, "start": 0, "step": step if many and not loop else move.frame_count / count}}}
        for i in range(count + (not loop)):
            v = M.predict_key_values(src, groups, spec, clip, i); names.append("k_%s_%02d" % (clip, i))
            with open(os.path.join(folder, names[-1] + ".obj"), "w", newline="\n") as f: f.write("".join("v %.5f %.5f %.5f\n" % tuple(v[k:k + 3]) for k in range(0, len(v), 3)))
        lines.append("  anim %s %d %s %s" % (clip, step, "loop" if loop else "once", " ".join(names)))
    print("%s: %d animations" % (name, len(lines) - 1)); return lines + ["end"]


def pieces_with(triangles, disc, model, joints):
    """What of a model hangs on these joints"""
    import hires
    mesh = hires.Mesh(bosses.Skeleton(hires.Dump(disc), model).model); near = lambda p: tuple(round(v) for v in p)
    mine = {frozenset(near(mesh.pos[c[0]]) for c in f) for f in mesh.faces if max((w, j) for j, w in mesh.skin[f[0][0]].items())[1] in joints}
    return [t for t in triangles if frozenset(near(p) for p, _, _ in t[0]) in mine]


def build_figures(root, out, disc):
    base, lines, shelf = os.path.join(out, "figures"), [], Figures(disc)
    for name, what in settings()["figures"].items():
        folder = os.path.join(base, "assets", "figures", name); os.makedirs(folder, exist_ok=True)
        if "boss" in what: lines += bosses.figure(folder, name, disc, write_png); continue                 # animated, with a detailed model from hires.py
        if "mario" in what: lines += mario_clips(root, folder, name, disc, scenes.mario_clips() if name == "marioscene" else what["clips"]); continue
        if "bolts" in what: lines += bolts(folder, name, disc, what); continue
        shelf.surfaces, shelf.drawn, shelf.models, shelf.choice = [], [], {}, what
        kept = pieces_with(shelf.model(what["model"]), disc, what["model"], what["joints"]) if "joints" in what else shelf.model(what["model"])
        for tri, s in kept:
            if s in what.get("without", ()): continue                               # layers that the original adds to the light, which here would only cover the others
            low, high, zero, *reach = what.get("between", (-1e9, 1e9, 0))            # only what lies between two heights, counted from a third, and comes up to a fourth
            if not all(low < p[1] < high for p, _, _ in tri) or reach and max(p[1] for p, _, _ in tri) < reach[0]: continue
            shelf.drawn.append(([(p[0], p[1] - zero, p[2]) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, 0))
        if "flame" in what: lay_flame(shelf)
        shelf.bake()
        if "flame" in what:
            for entry in shelf.surfaces: entry[2:4] = [entry[0], flame(entry[1], entry[5])]
        faces, said = reduce(os.path.join(root, "ds", "build", "reduce"), os.path.join(base, "reduce"), drawn_triangles(shelf), what.get("triangles", 100), 0.0, what.get("piece", 0.0)); print("%s: %s" % (name, said))
        if "constant" in what:                                                      # the colour that a .brk animation gives it
            for entry in shelf.surfaces: entry[1].consts[0] = [v / 255 for v in what["constant"]]; del entry[2:]
            shelf.bake()
        made = figure_files(folder, name, shelf.surfaces, faces, 0.004 * what.get("scale", 1.0))
        if "clips" in what: made[1:1] = bosses.moving(folder, name, disc, what["model"], what["clips"], what.get("scale", 1.0))
        lines += made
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
            wanted |= {"ObjectData/" + level.shelf.file(o["name"]) for o in level.ground + [o for o, _ in level.movers] + [o for _, _, found in level.machine for o in found]}
        wanted |= {"ObjectData/%s.arc" % f["model"] for f in settings()["figures"].values() if "model" in f} | {"ObjectData/%s.arc" % m for n, f in settings()["figures"].items() if "boss" in f for m in (bosses.BOSSES[n]["model"], *bosses.BOSSES[n].get("rider", ())[:1])}
        wanted |= {"ObjectData/%s.arc" % n for n in ("OceanRing", "WaterWave", "FlagSurfing", "Mario", "MarioAnime", "Luigi", "BeeLuigi", "LuigiNPCLow", "LuigiNPCMiddle")}        # for hires.py and mario_clips()
        wanted |= {"ParticleData/Effect.arc"}
        wanted |= {"MovieData/%s.thp" % f for f in ("FinalBattle", "EpilogueA", "EndingA", "EndingB")}                  # for films.py
        wanted |= {"AudioRes/Stream/SMG_staffroll_strm.ast", "LayoutData/StaffRollTitle.arc", "LayoutData/Font.arc", "ObjectData/StaffRollTexture.arc"}
        wanted.add("ObjectData/OtaKingLv2.arc")                                                    # for hires.py
        wanted |= {"ObjectData/AstroDomeEntrance%s.arc" % n for n in ("Observatory", "Well", "Kitchen", "BedRoom", "Machine", "Tower")}      # for entrances.py
        for path in sorted(wanted):
            full = os.path.join(disc, path)
            if os.path.exists(full): print("%s  %s" % (hashlib.sha256(open(full, "rb").read()).hexdigest(), path))
    else:
        disc = sys.argv[4] if len(sys.argv) > 4 else os.path.join(root, ORIG)
        if sys.argv[3] == "--figures": build_figures(root, sys.argv[2], disc)
        else: build(root, sys.argv[2], sys.argv[3], disc)


if __name__ == "__main__": main()
