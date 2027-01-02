"""The scenes of Kamella's first version (Space Junk), from the disc: where she, Mario and the camera are, every four ticks and seen from her
place in the level. The same table that the game has for her second version (actor_headers_kamella.py makes that one).
   python3 kamella.py <repository> <build/galaxies> <disc files>   writes gen/kamella_first_gen.h"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, "tools", "asset_construction")]
SCENES = [("start", "demobosskameckstart"), ("powerup", "demobosskameckpowerup"), ("down", "demobosskameckdown")]


def main():
    import actor_headers_kamella as K
    from actor_headers_lib import BCK, CameraAnim, Model, rint
    from common import Dump
    files = {p.split("/")[-1].lower(): b for p, b in Dump(sys.argv[3]).arc(K.DEMO_ARC).files}; model = Model(files["bosskameckbattledemo.bdl"])
    joints = [model.joint(n) for n in ("KameckPosition", "MarioPosition")]; out = ["// Made by tools/kamella.py"]
    row = lambda v: "{%s}" % ",".join(map(str, v))
    for name, clip in SCENES:
        moves, camera = BCK(files[clip + ".bck"]), CameraAnim(files[clip + ".canm"]); last = moves.frame_count; poses = []
        for f in range(0, -(-last // K.STEP) * K.STEP + 1, K.STEP):
            f = min(f, last); c = camera.sample(min(f, camera.frames - 1))
            poses.append("{%s,%s,%d,%d}," % (",".join(row(K.quant_pose(K.joint_matrix(model, moves, j, f))) for j in joints), ",".join(row([rint(x) for x in c[k:k + 3]]) for k in (0, 3)), rint(c[6] * 256), rint(c[7] * 256)))
        out += ["#define KAMELLA_FIRST_%s_DURATION %d" % (name.upper(), last), "static const KamellaDemoPose kamella_first_%s[] = {" % name, *poses, "};"]
        print("%s: %d ticks, %d poses" % (clip, last, len(poses)))
    with open(os.path.join(sys.argv[2], "gen", "kamella_first_gen.h"), "w", newline="\n") as f: f.write("\n".join(out) + "\n")


if __name__ == "__main__": main()
