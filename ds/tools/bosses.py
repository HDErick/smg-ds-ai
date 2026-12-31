"""The great bosses that the GBA version does not have, made from the models and animations on the disc: Bowser, Bowser Jr.

A boss is animated as a set of points, like every figure of the game: some 200 points of his model (figure() here), placed
by the original's skeleton in every few frames of every animation. What is drawn is a detailed model that follows those points
(animated() in hires.py)."""
import json, os, struct, sys
import scenes

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import figures_j3d as J

SCALE = 0.004
MOST = 224                    # the points that the engine unpacks at once

# clips: name in the game, animation on the disc, frames from one pose to the next[, last frame].
# The rest is for the detailed model, as in FITTED of hires.py. moves: the archive of the animations, if they are not in the model's.
# face: the eyes are painted onto it, as for every Mario. mirror: materials that only reflect a picture around them, and which
SPRING = dict(moves="MarioAnime", target=700, importance={1: 1.6, 5: 4.0, 6: 1.5, 7: 0.5}, face=5, mirror={7: "Env4"},
              clips=[("hop", "hopperwaita", 4), ("hopb", "hopperwaitb", 4), ("go", "hopperruna", 3), ("gob", "hopperrunb", 3), ("high", "hopperjumpa", 4), ("highb", "hopperjumpb", 4), ("wall", "hopperwalljump", 4),
                     ("dropstart", "hoppermariohipdropstart", 3), ("drop", "hoppermariohipdrop", 4), ("fall", "hopper", 4)],
              pictures=[("MarioBody.0", 128, 64), ("MarioCap.0", 64, 32), ("MarioFace", 128, 64), ("MarioHair", 32, 32), ("Env4", 32, 32)])
GHOST = dict(target=560, importance={0: 1.5, 1: 6.0}, pictures=[("MarioCap.0", 64, 32), ("TeresaMarioBody", 64, 64), ("TeresaMarioEye.0", 64, 64)], light=(1.1, 0),
             clips=[("wait", "wait", 6), ("run", "run", 5), ("fly", "fly", 4), ("fall", "fall", 5), ("hit", "hit", 4), ("spin", "spin", 3), ("quick", "fallquicklystart", 4), ("change", "change", 4)])
BOSSES = {
    # The power-ups that change Mario's whole body. Spring: 0 body, 1 cap, 2 eyelids, 3 4 eyeballs, 5 face, 6 hair, 7 spring. Ghost: 0 cap, 1 eyes, 2 body
    "mariospring": dict(SPRING, model="HopperMario"), "luigispring": dict(SPRING, model="HopperLuigi"),
    "marioboo": dict(GHOST, model="TeresaMario"), "luigiboo": dict(GHOST, model="TeresaLuigi"),
    # 0 body, 1 eyeballs, 2 eyelids, 3 hair, 4 lips, 5 mouth and tongue, 6 rings and spikes on them, 7 8 9 shell, spikes, belly
    "bowser": dict(model="Koopa", target=1460,
                   importance={1: 900.0, 2: 400.0, 4: 1.6, 5: 1.2, 0: 1.1, 6: 0.8},
                   clips=[("wait", "wait", 4), ("walk", "walk", 2), ("run", "run", 2), ("roar", "demokoopapowerup", 3), ("leapstart", "jumpawaystart", 2), ("leap", "jumpaway", 4),
                          ("jumpstart", "jumpstart", 2), ("jump", "jump", 3), ("land", "land", 2), ("dropstart", "hipdropjumpstart", 2), ("droprise", "hipdropjump", 3), ("drop", "hipdrop", 3),
                          ("dropland", "hipdropland", 2), ("wavestart", "shockwavejumpstart", 2), ("wavejump", "shockwavejump", 3), ("waveland", "shockwaveland", 2),
                          ("firestart", "attackfirestart", 3), ("fire", "attackfire", 2), ("tail", "attacktail", 2), ("rollstart", "attackrollstart", 2), ("roll", "attackroll", 50), ("rollend", "attackrollend", 3),
                          ("burnstart", "damagetailrunfaststart", 2), ("burn", "damagetailrunfast", 2), ("burnend", "damagetailrunend", 3), ("spinstart", "spinstart", 2), ("spin", "spin", 2),
                          ("spinend", "spinend", 2), ("down", "down", 2), ("downland", "downland", 3), ("recover", "recover", 3),
                          ("guardface", "guardface", 3), ("guardbody", "guardbody", 3), ("leapland", "jumpawayland", 3), ("search", "search", 4), ("escapestart", "escaperunstart", 2),
                          ("escapefly", "escaperunstartloop", 3), ("escapeland", "escaperunstartland", 2), ("escape", "escaperun", 2), ("escapeturn", "escapeturn", 3), ("escapeend", "escaperunend", 3),
                          ("tailstart", "damagetailrunstart", 2), ("tailrun", "damagetailrun", 3), ("rollland", "attackrollland", 3), ("wavelast", "shockwavejump3rd", 3), ("jumpfast", "jumpfast", 3),
                          ("jumpstartfast", "jumpstartfast", 2), ("landfast", "landfast", 2), ("firemini", "firemini", 3), ("meet", "demokoopavs1start", 3, 1359)],
                   pictures=[("KoopaBody", 128, 256), ("KoopaEyeBall", 32, 32), ("KoopaEyeLid.0", 32, 32), ("KoopaHair", 64, 128), ("KoopaLip", 32, 64), ("KoopaMouth", 64, 64), ("KoopaRing", 32, 32), ("KoopaShell", 128, 64)],
                   light=(1.25, 0), holes=(2,), bright=(1, 2), over=(1,)),
    # The airship with Bowser Jr. on deck: his materials count from 100, "ship+he" are the animations of both.
    # Ship: 0 1 wood and mast, 2 rotor, 3 5 6 8 9 10 iron, 4 the face on the bow, 7 deck. He: 0 eyes, 1 body, 2 lids, 4 the mask he can wear
    "bowserjr": dict(model="KoopaJrShip", rider=("KoopaJr", (0, 52, 640)), target=810,
                     importance={4: 2.0, 2: 12.0, 1: 2.0, 5: 2.5, 10: 2.5, 100: 9000.0, 102: 4000.0, 101: 900.0, 103: 100.0, 105: 100.0},
                     clips=[("wait", "wait+wait", 8), ("angry", "wait+waitangry", 8, 248), ("talk", "wait+talk", 6), ("damage", "damage+damage", 5), ("stumble", "wait+stumble", 5), ("recover", "wait+recovery", 5)],
                     pictures=[("kz_ki00", 64, 64), ("kz_ki01", 32, 32), ("kz_tetu00", 64, 64), ("kz_tetuA00", 32, 32), ("kz_kuppa", 128, 128), ("kz_tetu03", 64, 64), ("kz_tetu04", 64, 64), ("\uff4b\uff5a_KoopaPannel", 64, 64),
                               ("KoopaJr_Body", 128, 64), ("KoopaJr_Eye.0", 32, 32)], light=(1.25, 0), bright=(9,), over=(9,), leave=(104,), crumbs=(420, (4,)), even={5: 420, 10: 300}),
    # The manta ray that Mario surfs on. 0 eyes, 1 body
    "surfray": dict(model="SurfRay", target=700, importance={0: 30.0},
                    clips=[("sleep", "firstwait", 8), ("wake", "firstwaitturn", 8), ("wait", "wait", 8), ("ready", "waitracestart", 9), ("run", "run", 6), ("dash", "rundash", 6), ("jump", "jump", 5),
                           ("fall", "fall", 7), ("land", "land", 5), ("answer", "lectureanswer", 6), ("shaky", "lectureunbalance", 7)],
                    pictures=[("SurfRayBody", 128, 128), ("SurfRayEye.0", 32, 32)], light=(1.25, 0), bright=(0,), over=(0,)),
}


class Skeleton:
    """A model with its animations. A pose is one matrix per joint, from the place at rest to the place in that frame"""
    def __init__(self, dump, name, rider=None, moves=None):
        self.rider = Skeleton(dump, rider[0]) if rider else None; self.place = rider and [[float(i == k) for k in range(3)] + [float(rider[1][i])] for i in range(3)]
        arc = dump.arc("ObjectData/%s.arc" % name); self.files = {p.split("/")[-1].lower(): b for p, b in arc.files}
        if moves: self.files.update({p.split("/")[-1].lower(): b for p, b in dump.arc("ObjectData/%s.arc" % moves).files if p.lower().endswith(".bck")})
        self.data = self.files[name.lower() + ".bdl"]; self.model = J.Model(self.data); self.rest = [J.mat_inv(m) for m in self.model.bind]; self.moves = {}

    def length(self, clip):
        if self.rider:                                                        # each goes round as often as fits into the longer one
            a, b = clip.split("+"); (n, loop), (m, _) = self.length_of(a), self.rider.length_of(b); return max(n, m), loop
        return self.length_of(clip)

    def length_of(self, clip):
        b = self.files[clip + ".bck"]; o = J.section(b, b"ANK1")
        return struct.unpack_from(">H", b, o + 10)[0], b[o + 8] == 2          # frames, and whether it goes round

    def picture(self, material):
        """The first picture of a material"""
        if material >= 100: return self.rider.picture(material - 100)
        b = self.data; o = J.section(b, b"MAT3"); at = lambda k: o + struct.unpack_from(">I", b, o + 12 + 4 * k)[0]; u = lambda x: struct.unpack_from(">H", b, x)[0]
        return self.model.texture_names[u(at(15) + 2 * u(at(0) + 0x14C * u(at(1) + 2 * material) + 0x84))]

    def pictures(self):
        """The files that hold the pictures, and the names in each"""
        return [(self.data, self.model.texture_names)] + (self.rider.pictures() if self.rider else [])

    def mesh(self, H):
        out = H.Mesh(self.model)
        if self.rider: out.add(H.Mesh(self.rider.model), [p[3] for p in self.place], len(self.model.joints), 100)
        return out

    def pose(self, clip, frame):
        if self.rider:
            whole, _ = self.length(clip); a, b = clip.split("+"); out = []
            for s, c in ((self, a), (self.rider, b)):
                n, loop = s.length_of(c); at = frame / whole * max(1, round(whole / n)) * n; out.append(s.pose_of(c, at % n if loop else min(at, n)))
            back = J.mat_inv(self.place); return out[0] + [J.mat_mul(self.place, J.mat_mul(m, back)) for m in out[1]]
        return self.pose_of(clip, frame)

    def pose_of(self, clip, frame):
        if clip not in self.moves: self.moves[clip] = J.BCK(self.files[clip + ".bck"])
        b = self.moves[clip]; joints = self.model.joints
        world = self.model.world_matrices([b.sample(j, frame) if j < b.joint_count else (t.scale, t.rot, t.trans) for j, t in enumerate(joints)])
        if clip in scenes.clips():                                             # it goes far: scenes.py says where to
            away = scenes.place(self, clip, frame, False); world = [[row[:3] + [row[3] - d] for row, d in zip([list(r) for r in w], away)] + [list(r) for r in w[3:]] for w in world]
        return [J.mat_mul(w, r) for w, r in zip(world, self.rest)]


def placed(pose, skin, p):
    out = [0.0, 0.0, 0.0]
    for j, w in skin.items():
        q = J.mat_apply(pose[j], p)
        for k in range(3): out[k] += w * q[k]
    return tuple(out)


def keys(skeleton, boss):
    """name, frames, ticks per pose and loop of every animation"""
    for name, clip, step, *last in boss["clips"]:
        n, loop = skeleton.length(clip); n = last[0] if last else n; count = max(1, round(n / step))
        yield name, clip, [n * i / count for i in range(count + (not loop))], step, loop


def control(mesh, H):
    """The points that carry the animation: three or more on every joint, far apart, so that they tell how it lies and turns"""
    of = {}
    for p in sorted({c[0] for f in mesh.faces for c in f}): of.setdefault(max((w, -j) for j, w in mesh.skin[p].items())[1], []).append(p)
    away = lambda p, q: H.dot(*[H.sub(mesh.pos[p], mesh.pos[q])] * 2); chosen, reach = {}, {}
    def one_more(j):
        have = chosen.setdefault(j, []); rest = [p for p in of[j] if p not in have]
        if not rest: reach[j] = 0.0; return
        middle = tuple(sum(mesh.pos[p][k] for p in of[j]) / len(of[j]) for k in range(3))
        far = (lambda p: min(away(p, q) for q in have)) if have else (lambda p: H.dot(*[H.sub(mesh.pos[p], middle)] * 2))
        best = max(rest, key=far); reach[j] = far(best) if have else 1e9; have.append(best)
    for j in of:
        for _ in range(3): one_more(j)
    if sum(map(len, chosen.values())) > MOST: sys.exit("too many joints for %d points" % MOST)
    while sum(map(len, chosen.values())) < MOST and max(reach.values()): one_more(max(reach, key=reach.get))
    return sorted(p for v in chosen.values() for p in v)


def without_crumbs(faces, pos, least, keep):
    """Leaves out the pieces of a machine (materials below 100) that are smaller than that"""
    up = {}
    def top(p):
        while up.setdefault(p, p) != p: p = up[p]
        return p
    key = lambda p: tuple(round(x) for x in pos[p])
    for f in faces:
        for c in f[1:]: up[top(key(c[0]))] = top(key(f[0][0]))
    pieces = {}
    for f in faces: pieces.setdefault(top(key(f[0][0])), []).append(f)
    wide = lambda piece: max(max(pos[c[0]][k] for f in piece for c in f) - min(pos[c[0]][k] for f in piece for c in f) for k in range(3))
    return [f for piece in pieces.values() if piece[0][0][1] >= 100 or piece[0][0][1] in keep or wide(piece) >= least for f in piece]


def moving(folder, name, disc, model, clips, scale):
    """Gives a figure that build_figures() has written its animations: every point goes with the point of the original next to it"""
    import hires as H
    from common import Dump
    skeleton = Skeleton(Dump(disc), model); mesh = H.Mesh(skeleton.model); known, skins, lines = range(len(mesh.pos)), [], []
    with open(os.path.join(folder, name + ".obj")) as f: points = [tuple(float(x) / (SCALE * scale) for x in l.split()[1:4]) for l in f if l.startswith("v ")]
    for p in points: skins.append(mesh.skin[min(known, key=lambda q: sum((a - b) ** 2 for a, b in zip(p, mesh.pos[q])))])
    for clip, source, frames, step, loop in keys(skeleton, {"clips": clips}):
        names = []
        for i, frame in enumerate(frames):
            pose = skeleton.pose(source, frame); names.append("k_%s_%02d" % (clip, i))
            with open(os.path.join(folder, names[-1] + ".obj"), "w", newline="\n") as f:
                f.write("mtllib %s.mtl\n" % name + "".join("v %.6f %.6f %.6f\n" % tuple(x * SCALE * scale for x in placed(pose, s, p)) for s, p in zip(skins, points)))
        lines.append("anim %s %d %s %s" % (clip, step, "loop" if loop else "once", " ".join(names)))
    print("%s: %d points, %d animations" % (name, len(points), len(lines)))
    return lines


def figure(folder, name, disc, write_png):
    import hires as H
    from common import Dump
    boss, skeleton = BOSSES[name], Skeleton(Dump(disc), BOSSES[name]["model"], BOSSES[name].get("rider"), BOSSES[name].get("moves")); mesh = skeleton.mesh(H); used = control(mesh, H)
    number = {p: i + 1 for i, p in enumerate(used)}; full = len(mesh.faces)
    mesh.faces = [((used[k], 0), (used[k + 1], 0), (used[k + 2], 0)) for k in range(0, len(used) - 2, 3)]        # never drawn: the detailed model is
    def save(file, points, faces=()):
        with open(os.path.join(folder, file + ".obj"), "w", newline="\n") as f:
            f.write("mtllib %s.mtl\n" % name + "".join("v %.6f %.6f %.6f\n" % tuple(x * SCALE for x in p) for p in points))
            if faces: f.write("vt 0.5 0.5\nusemtl %s_own\n" % name + "".join("f %s\n" % " ".join("%d/1" % number[c[0]] for c in t) for t in faces))
    save(name, [mesh.pos[p] for p in used], mesh.faces)
    with open(os.path.join(folder, name + ".mtl"), "w", newline="\n") as f: f.write("newmtl %s_own\n\tmap_Kd %s_own.png\n" % (name, name))
    write_png(os.path.join(folder, name + "_own.png"), 32, 32, [(190, 150, 70, 255)] * 1024)
    lines, listed = ["figure %s %s.obj 0.2 0.4" % (name, name)], []
    for clip, source, frames, step, loop in keys(skeleton, boss):
        names, low, high = [], 1e9, -1e9
        for i, frame in enumerate(frames):
            pose = skeleton.pose(source, frame); points = [placed(pose, mesh.skin[p], mesh.pos[p]) for p in used]; names.append("k_%s_%02d" % (clip, i)); save(names[-1], points)
            listed.append((names[-1], source, frame)); low = min([low] + [p[1] for p in points]); high = max([high] + [p[1] for p in points])
        lines.append("anim %s %d %s %s" % (clip, step, "loop" if loop else "once", " ".join(names))); print("  %s %s: %d poses, %d ticks, height %d to %d" % (name, clip, len(names), step * (len(names) - (not loop)), low, high))
    with open(os.path.join(folder, "poses.json"), "w") as f: json.dump({"poses": listed, "bones": [max((w, j) for j, w in mesh.skin[p].items())[1] for p in used]}, f)
    print("%s: %d triangles on the disc, %d points, %d poses" % (name, full, len(used), len(listed)))
    return lines + ["end"]
