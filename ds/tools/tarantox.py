"""Tarantox (Space Junk) for tarantox.c: where the parts on his joints are in every animation, and the cameras of his scenes, from the disc.
   python3 tarantox.py <repository> <build/galaxies> <disc files>   writes gen/tarantox_gen.h"""
import math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, "tools", "asset_construction")]
EVERY = 5                                                     # ticks from row to row
# joint, and place and turn of the part on it, as the original has them. The first three are only places: where the acid comes from, where the eye and the back are hit
PARTS = [("MOUTH", 22, (0, 0, 0), (0, 0, 0)), ("EYE", 12, (0, 0, -100), (0, 0, 0)), ("HIP", 36, (0, 0, -400), (0, 0, 0)),
         ("GLAND", 24, (30, 0, -10), (-35, -5, 0)), ("GLAND_2", 25, (-30, 0, -10), (-35, 5, 0)), ("GLAND_3", 37, (30, 0, -10), (-33, -5, 0)), ("GLAND_4", 38, (-30, 0, -10), (-33, 5, 0)),
         ("SPOT", 34, (0, 0, -320), (0, 180, 0)), ("SPOT_2", 3, (130, -280, -200), (10, 167, 0)), ("SPOT_3", 3, (130, 280, -200), (-10, 167, 0)),
         ("FOOT", 18, (0, 0, 0), (0, 0, 0)), ("FOOT_2", 7, (0, 0, 0), (0, 0, 0)), ("FOOT_3", 28, (0, 0, 0), (0, 0, 0)), ("FOOT_4", 21, (0, 0, 0), (0, 0, 0)), ("FOOT_5", 10, (0, 0, 0), (0, 0, 0)), ("FOOT_6", 31, (0, 0, 0), (0, 0, 0)),
         ("WING", 32, (0, 0, 0), (0, 0, 0))]
CAMERAS = [("APPEAR", "appear"), ("SECOND", "battle2ndstart"), ("DEATH", "death")]


def turned(at, degrees):
    (a, b, c), (sa, sb, sc) = ([f(math.radians(d)) for d in degrees] for f in (math.cos, math.sin))
    return ((b * c, sa * sb * c - a * sc, a * sb * c + sa * sc, at[0]), (b * sc, sa * sb * sc + a * c, a * sb * sc - sa * c, at[1]), (-sb, sa * b, a * b, at[2]))


def main():
    import bosses as B, figures_j3d as J
    from actor_headers_lib import CameraAnim
    from common import Dump
    from scenes import LENS
    dump = Dump(sys.argv[3]); him = B.Skeleton(dump, "TombSpider"); planet = B.Skeleton(dump, "TombSpiderPlanet"); back = [J.mat_inv(r) for r in him.rest]
    game = lambda v: (-v[0], v[2], v[1]); row = lambda v: "{%s}" % ",".join(str(round(x)) for x in v); rows, clips = [], []
    for name, clip, *_ in B.BOSSES["tarantox"]["clips"]:
        ticks, loop = him.length(clip); n = -(-ticks // EVERY) + 1; clips.append("{%d,%d}" % (len(rows), ticks))
        for k in range(n):
            pose = him.pose(clip, k * EVERY % ticks if loop else min(k * EVERY, ticks - 1)); parts = []
            for _, j, at, turn in PARTS:
                m = J.mat_mul(J.mat_mul(pose[j], back[j]), turned(at, turn)); axis = lambda c: [m[r][c] for r in range(3)]
                unit = lambda v: [x / (math.sqrt(sum(y * y for y in v)) or 1) * 16384 for x in v]
                parts.append("{%s,%s,%s}" % (row([min(max(x, -32767), 32767) for x in game(axis(3))]), row(game(unit(axis(1)))), row(game(unit(axis(2))))))
            rows.append("{%s}," % ",".join(parts))
    out = ["// Made by tools/tarantox.py", "#define TOMB_EVERY %d" % EVERY, "enum { %s, TOMB_PARTS };" % ", ".join("TOMB_" + p[0] for p in PARTS), "typedef struct { int16_t at[3], up[3], front[3]; } TombPart;",
           "static const TombPart tomb_parts[][TOMB_PARTS] = {", *rows, "};", "static const struct { int16_t first, ticks; } tomb_clips[] = {%s};" % ",".join(clips)]
    for name, clip in CAMERAS:
        c = CameraAnim(planet.files[clip + ".canm"]); frames = []
        for k in range(-(-c.frames // EVERY) + 1):
            v = c.sample(min(k * EVERY, c.frames - 1)); lens = LENS / (math.tan(math.radians(v[7]) / 2) * 4 / 3)
            frames.append("{%s,%s,%d,%d}," % (row(game(v[:3])), row(game(v[3:6])), round(16384 * math.sin(math.radians(v[6]))), round(lens)))
        out += ["#define TOMB_%s_TICKS %d" % (name, c.frames), "static const TombView tomb_%s[] = {" % name.lower(), *frames, "};"]; print("%s: %d ticks" % (clip, c.frames))
    from actor_headers_kcl_mesh import KCL, wound
    lump = KCL(dump.arc("ObjectData/SpiderMapBlock.arc").find("spidermapblock.kcl"))
    lump = [[round(x) for p in wound(t, n) for x in p] for t, n in zip(lump.triangles, lump.normals)]; print("a lump: %d solid triangles" % len(lump))
    out += ["static const int16_t spider_block_solid[%d][9] = {" % len(lump), *(row(t) + "," for t in lump), "};"]
    out.insert(1, "typedef struct { int16_t eye[3], watch[3], roll, lens; } TombView;")
    with open(os.path.join(sys.argv[2], "gen", "tarantox_gen.h"), "w", newline="\n") as f: f.write("\n".join(out) + "\n")
    print("tarantox: %d rows of %d parts" % (len(rows), len(PARTS)))


if __name__ == "__main__": main()
