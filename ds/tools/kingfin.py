"""Kingfin (Bonefin) for kingfin.c: the numbers of the fight, how his spine lies and sways, his ways and the cameras in his scenes, from the disc.
   python3 kingfin.py <repository> <build/galaxies> <disc files>   writes gen/kingfin_gen.h; needs his figure (galaxy.py --figures)"""
import json, math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, "tools", "asset_construction")]
EVERY, SWAYS = 6, 120                                         # ticks from row to row; ticks that he takes to beat his tail once
ROWS = [1, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]         # the joints along his spine, Joint00 to Joint12
ROW_OF = {0: 0, 2: 0, 4: 1, 5: 1, 17: 12, **{j: k for k, j in enumerate(ROWS)}}          # fins and tail belong to one of those
SCENES = [("start", "battlestart", "battlestart"), ("rise", "powerup1", "powerup1"), ("rise2", "powerup2", "powerup2"), ("down", "down", "down")]
GUARDS = [("rise", "powerup1", 2), ("rise2", "powerup2", 4)]


def crc(name):                                                 # how a .bcsv file names its columns
    h = 0
    for c in name.encode(): h = (h * 31 + c) & 0xFFFFFFFF
    return h


def main():
    import bosses as B, figures_j3d as J, ui_data as U
    from actor_headers_lib import CameraAnim
    from common import Dump
    from scenes import LENS
    dump = Dump(sys.argv[3]); him = B.skeleton_of(dump, "kingfin"); guard = B.Skeleton(dump, "SkeletalFishGuard")
    game = lambda v: (-v[0], v[2], v[1]); row = lambda v: "{%s}" % ",".join(str(round(x)) for x in v)
    def world(s, clip, t):
        if clip not in s.moves: s.moves[clip] = J.BCK(s.files[clip + ".bck"])
        b = s.moves[clip]; return s.model.world_matrices([b.sample(j, t) if j < b.joint_count else (k.scale, k.rot, k.trans) for j, k in enumerate(s.model.joints)])
    r = U.bcsv(him.files["param.bcsv"])[0]; get = lambda name, other=0: next((v for k, v in r.items() if k in (name, crc(name))), other); levels = []
    for n in range(get("LevelNum", 3)):
        few = get("GuardAppearNumLv%d" % n)
        places = ["{{%d, %d, %d}, %d}" % (*(round(get("GuardPosLv%dId%d%s" % (n, k, c))) for c in "XYZ"), get("GuardWaitLv%dId%d" % (n, k))) for k in range(few)]
        levels.append("    { %d, %d, %d, %d, { %s } }," % (get("EnergyLv%d" % n), get("SpeedLv%d" % n), {0: 3, 1: 4, 2: 2}[get("RailIDLv%d" % n)], few, ", ".join(places) or "{0}")); print("round %d: %s" % (n, levels[-1].strip()))
    rest = [him.model.bind[j][2][3] for j in ROWS]; a, b = world(him, "swim", 0), world(him, "swim", SWAYS // 4); turn = lambda m: 16384 * math.sin(math.atan2(m[0][2], m[2][2]))
    spine = ["{%d, %d, %d, %d, %d}" % (round(z), round(a[j][0][3]), round(b[j][0][3]), round(turn(a[j])), round(turn(b[j]))) for z, j in zip(rest, ROWS)]
    with open(os.path.join(sys.argv[2], "figures", "assets", "figures", "kingfin", "poses.json")) as f: bones = json.load(f)["bones"]
    out = ["// Made by tools/kingfin.py", "#define FIN_EVERY %d" % EVERY, "#define FIN_SWAYS %d" % SWAYS, "#define FIN_ROWS %d" % len(ROWS), "#define FIN_POINTS %d" % len(bones),
           "typedef struct { int16_t energy, speed, rail, guards; struct { int16_t at[3], wait; } guard[4]; } FinRound;", "static const FinRound fin_rounds[] = {", *levels, "};",
           "typedef struct { int16_t at, sway[2], turn[2]; } FinJoint;       // along his spine; how far aside and how much turned at the start and a quarter later", "static const FinJoint fin_spine[FIN_ROWS] = { %s };" % ", ".join(spine),
           "static const uint8_t fin_bones[FIN_POINTS] = { %s };" % ", ".join(str(ROW_OF.get(j, 0)) for j in bones),
           "typedef struct { int16_t eye[3], watch[3], roll, lens; } FinView;", "typedef struct { int16_t at[3]; } FinPlace;"]
    for name, clip, film in SCENES:
        c = CameraAnim(him.files["skeletalfishboss%s.canm" % film]); ticks, _ = him.length_of(clip); views = []
        for k in range(-(-c.frames // EVERY) + 1):
            v = c.sample(min(k * EVERY, c.frames - 1)); far = math.dist(v[:3], v[3:6]); near = min(1, 8000 / far); watch = [e + (w - e) * near for e, w in zip(v[:3], v[3:6])]; lens = LENS / (math.tan(math.radians(v[7]) / 2) * 4 / 3); views.append("{%s,%s,%d,%d}," % (row(game(v[:3])), row(game(watch)), round(16384 * math.sin(math.radians(v[6]))), round(lens)))
        places = ["{%s}," % row(game(him.away(clip, min(k * EVERY, ticks)))) for k in range(-(-ticks // EVERY) + 2)]
        out += ["#define FIN_%s_TICKS %d" % (name.upper(), ticks), "#define FIN_%s_VIEWS %d" % (name.upper(), c.frames), "static const FinView fin_%s_views[] = {" % name, *views, "};", "static const FinPlace fin_%s_places[] = {" % name, *places, "};"]; print("%s: %d ticks, camera %d" % (clip, ticks, c.frames))
    for name, clip, many in GUARDS:                            # the helpers in his scenes
        ticks, _ = guard.length_of(clip + "a"); n = -(-ticks // EVERY) + 2
        out += ["static const FinPlace fin_%s_guards[%d][%d] = {" % (name, many, n)] + ["{%s}," % "".join("{%s}," % row(game([world(guard, clip + "abcd"[g], min(k * EVERY, ticks))[1][c][3] for c in range(3)])) for k in range(n)) for g in range(many)] + ["};"]
    with open(os.path.join(sys.argv[2], "gen", "kingfin_gen.h"), "w", newline="\n") as f: f.write("\n".join(out) + "\n")


if __name__ == "__main__": main()
