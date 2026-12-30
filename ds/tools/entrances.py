"""Puts the disc's own dome entrances into the Observatory. The GBA version has rough ones made by hand: dark diamonds for the
round jewels, no arch, no round window. Only what is drawn changes; Mario still walks on the level as the game knows it.
usage: entrances.py <smg-gba folder> <output folder> [disc folder]
Writes <output folder>/observatory as galaxy.py does for the levels that only the DS has; convert.py takes it from there."""
import itertools, math, os, struct, sys

import galaxy as G
from stages_math import rot_matrix

NAME, OBJECT = "observatory", "AstroDomeEntrance"
MODELS = [OBJECT + n for n in ("Observatory", "Well", "Kitchen", "BedRoom", "Machine", "Tower")]      # by the number of the dome
OLD = "dome_terrace dome_fountain dome_kitchen dome_bedroom dome_engine dome_garden".split()
NEAR, FAR = 200, 60                             # triangles of each
SMALL = {"jewel": 28, "StarLight": 100, "syokudai": 44}        # of its jewels, its five lamps and their posts, which would lose their shape among the rest
HIDDEN = ("insidewood", "domeinside", "whitemetal")           # behind the door; the cups that hold the lamps
NOT_FAR = ("syokudai", "jewel", "pinkflower", "yellowflower", "golddoorwalu", "gold_v")       # too small to see from afar; the last is most of the sixth dome
GLOBE = 0.62                                    # a lamp is white in the middle and fades away to its rim: this much of it is drawn, solid


def special(material, px):
    """What an animation or the light behind it does in the original"""
    if material == "DoorDummyMat_v": return [(20, 14, 24, 255)] * len(px)                              # it opens: dark inside
    if material.startswith("StarLight"): return [(255, 255, 250, 255)] * len(px)
    return px


def globes(faces):
    """The lamps as plain balls: fewer triangles than any reduction of them that stays round"""
    up = {}
    def top(p):
        while up.setdefault(p, p) != p: p = up[p]
        return p
    key = lambda c: tuple(round(x) for x in c[:3])
    for f, _ in faces:
        for c in f[1:]: up[top(key(c))] = top(key(f[0]))
    parts = {}
    for f, m in faces: parts.setdefault(top(key(f[0])), []).append((f, m))
    g = (1 + math.sqrt(5)) / 2; h = math.sqrt(1 + g * g); ball = [tuple(v[(k - turn) % 3] / h for k in range(3)) for turn in range(3) for v in ((0, a, b * g) for a in (-1, 1) for b in (-1, 1))]
    near = lambda a, b: sum((x - y) ** 2 for x, y in zip(a, b)) < 1.2; out = []
    side = lambda a, b, c, o: sum(x * y for x, y in zip(G.cross(a, b, c), (p - q for p, q in zip(a, o))))
    for part in parts.values():                 # twenty triangles each, as wide and high as the lamp and facing the way its own do
        points = [c[:3] for f, _ in part for c in f]; low, high = [min(p[k] for p in points) for k in range(3)], [max(p[k] for p in points) for k in range(3)]
        middle = [(a + b) / 2 for a, b in zip(low, high)]; half = [GLOBE * (b - a) / 2 for a, b in zip(low, high)]; outward = sum(side(*(c[:3] for c in f), middle) for f, _ in part) > 0
        corner = lambda v: (*(m + x * r for m, x, r in zip(middle, v, half)), *part[0][0][0][3:])
        for a, b, c in itertools.combinations(ball, 3):
            if near(a, b) and near(b, c) and near(a, c):
                t = tuple(map(corner, (a, b, c))); out.append((t if (side(*(q[:3] for q in t), middle) > 0) == outward else t[::-1], part[0][1]))
    return out


def plain(faces):
    """From afar a material is one colour: how its picture lies would only hold corners in place"""
    return [(tuple((*c[:3], 0.0, 0.0, *c[5:]) for c in f), m) for f, m in faces]


def main():
    root, out = sys.argv[1], sys.argv[2]; disc = sys.argv[3] if len(sys.argv) > 3 else os.path.join(root, G.ORIG)
    made = os.path.join(root, "build", "constructed", "assets", "stages", NAME); folder = os.path.join(out, NAME, "assets", "stages", NAME); os.makedirs(folder, exist_ok=True)
    level = G.Figures(disc); level.surfaces, level.drawn, level.choice = [], [], {"mirror": True}
    domes, first = [], [0]
    for o in G.Galaxy(level.shelf.dump, "AstroGalaxy").build()["objects"]:
        if o["name"] != OBJECT: continue
        w, model = o["world"], MODELS[o["args"][0] - 1]; r = rot_matrix(w["rot"]); domes.append((r, w["pos"]))
        for tri, s in level.model(model):
            level.drawn.append(([tuple(sum(r[i][k] * p[k] for k in range(3)) + w["pos"][i] for i in range(3)) for p, _, _ in tri], [uv for _, uv, _ in tri], [c for _, _, c in tri], s, 0))
        first.append(len(level.surfaces))
    if len(domes) != 6: sys.exit("%d dome entrances in the Observatory instead of 6" % len(domes))
    level.bake(); names = {}
    for d in range(6):                          # short names, the material's own colour where the console works something out
        for s in range(first[d], first[d + 1]): level.paints["door%d_%d" % (d, s - first[d])] = level.paints[level.surfaces[s][0]]; names[level.surfaces[s][0]] = level.surfaces[s][0] = "door%d_%d" % (d, s - first[d])
    pictures = {}
    for entry in level.surfaces: entry[3] = special(entry[1].name, entry[3]); entry[2] = pictures.setdefault(tuple(entry[3]), entry[0])
    tool, scratch = os.path.join(root, "ds", "build", "reduce"), os.path.join(out, NAME, "reduce"); full, sets = G.drawn_triangles(level), []
    for many, end in ((NEAR, ""), (FAR, "_far")):
        faces = []
        for d in range(6):
            own = [t for t in full if first[d] <= t[1] >> 8 < first[d + 1]]; kind = lambda t: next((k for k in SMALL if level.surfaces[t[1] >> 8][1].name.startswith(k)), None)
            named = lambda t, names: level.surfaces[t[1] >> 8][1].name.startswith(names); own = [t for t in own if not named(t, HIDDEN) and not (end and named(t, NOT_FAR[:5] if MODELS[d].endswith("Tower") else NOT_FAR))]
            lamps = globes([t for t in own if kind(t) == "StarLight"]); rest = [t for t in own if not kind(t)]
            if end: rest, lamps = plain(rest), plain(lamps)
            for part, n in [(rest, 110 if end and MODELS[d].endswith(("Well", "Tower")) else many)] + [(lamps, 10 if end else SMALL["StarLight"])] + [([t for t in own if kind(t) == k], SMALL[k]) for k in ("jewel", "syokudai") if not end]:
                few, said = G.reduce(tool, scratch, part, n, piece=350.0 if end and part is rest else 0.0) if part else ([], "none"); faces += few; print("%s%s: %s" % (MODELS[d], end, said))
        sets.append((faces, NAME + end))

    def at_a_dome(points):
        """In the distance the parts carry no names"""
        for r, pos in domes:
            local = [[sum(r[i][k] * (1000 * p[i] - pos[i]) for i in range(3)) for k in range(3)] for p in points]
            if all(-30 < y < 1050 and max(abs(x), abs(z)) < 860 for x, y, z in local) and max(p[1] for p in local) > 150: return True
        return False

    for f in os.listdir(made): G.copy(os.path.join(made, f), os.path.join(folder, f))
    for faces, name in sets:
        lines, places, count, keep, gone = [], [], 0, True, 0
        for line in open(os.path.join(made, name + ".obj")):
            word = line.split()
            if word[:1] == ["v"]: places.append(tuple(map(float, word[1:4])))
            if word[:1] == ["vt"]: count += 1
            if word[:1] == ["o"]: keep = word[1] not in OLD
            if word[:1] == ["f"] and (not keep or name != NAME and at_a_dome([places[int(c.split("/")[0]) - 1] for c in word[1:]])): gone += 1; continue
            lines.append(line.rstrip("\n"))
        obj, materials = G.ObjFile(name), {}
        for corners, m in faces:
            entry = level.surfaces[m >> 8]; repeat = entry[4] * G.TEXTURE_SHARE; material = entry[0] + ":unsolid" + ",unlit" * (not entry[1].painted); materials[material] = entry[2] + "_a" * (name != NAME)
            obj.face(material, [c[:3] for c in corners], [(c[3] / repeat, c[4] / repeat) for c in corners])
        for line in obj.lines[1:]:
            if line.startswith("f "): line = "f " + " ".join("%d/%d" % (int(a) + len(places), int(b) + count) for a, b in (c.split("/") for c in line.split()[1:]))
            lines.append(line)
        with open(os.path.join(folder, name + ".obj"), "w", newline="\n") as f: f.write("\n".join(lines) + "\n")
        with open(os.path.join(folder, name + ".mtl"), "a", newline="\n") as f:
            for m, picture in materials.items(): f.write("\nnewmtl %s\n\tmap_Kd %s.png\n" % (m, picture))
        print("%s: %d faces of the old entrances out, %d in" % (name, gone, len(faces)))
    for entry in level.surfaces:
        G.write_png(os.path.join(folder, entry[2] + ".png"), 32, 32, entry[3]); seen = [p for p in entry[3] if p[3]] or entry[3]
        G.write_png(os.path.join(folder, entry[2] + "_a.png"), 32, 32, [(*(sum(p[k] for p in seen) // len(seen) for k in range(3)), 255)] * 1024)
    level.write_sharp(os.path.join(out, NAME, "sharp"), {level.surfaces[m >> 8][2] for _, m in sets[0][0] if level.surfaces[m >> 8][1].name != "DoorDummyMat_v" and not level.surfaces[m >> 8][1].name.startswith("StarLight")})
    with open(os.path.join(out, NAME, "light.bin"), "wb") as f:                                        # for convert.py, with the light of the rest
        for points, _, colours, s, _ in level.drawn:
            if all(colours): f.write(struct.pack("<18f32s", *(v for p in points for v in p), *(v for c in colours for v in level.surfaces[s][1].light(c)), level.surfaces[s][2].encode()))
    G.compile_assets(root, os.path.join(out, NAME), ["stage " + NAME, "  far %s_far.obj" % NAME, "  death_height -12", "end"])


main()
