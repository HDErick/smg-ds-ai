"""The fire and smoke around projectiles, from the original's particles: gen/fires_gen.h for source/game/actors/objects/fires.h.
   python3 fires.py <repository> <build/galaxies> <disc files>"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(sys.argv[1], "tools", "asset_construction")]
import actor_headers_candle as C                                                        # noqa: E402
import actor_headers_lib as L                                                           # noqa: E402
import galaxy as G                                                                      # noqa: E402

# name here: what it is called on the disc, how large, most particles of a layer at once
FIRES = {"ball": ("KameckBeamFire 00 01 03", 1.3, 22), "mario": ("KameckBeamFire 00 01 03", 0.7, 14), "bubble": ("FireBubble 00 01 02", 1.0, 14), "meteor": ("Meteorite 00 01 02 03", 1.0, 9),
         "kameck": ("KameckFireBall 00 01", 1.0, 18), "nozzle": ("FirePressureFire 00 01 02 03", 1.0, 16), "smoke": ("HomingKillerSmoke 00 01", 1.0, 16)}
STEPS = 8                     # pictures of a particle's life
SIZE = 32                     # of the pictures


def main():
    out, disc = sys.argv[2], sys.argv[3]
    files = {p.lower().split("/")[-1]: b for p, b in G.Dump(disc).arc(C.ARC).files}
    jpc = C.JPC(files["particles.jpc"]); names = L.BCSV(files["particlenames.bcsv"]); ids = {names.get(i, "name"): names.get(i, "id") for i in range(names.n)}
    pictures, text, rows = {}, [], []
    for fire, (name, scale, most) in FIRES.items():
        layers = []
        for full in (name.split()[0] + n for n in name.split()[1:]):
            r = jpc.resources[ids[full]]; b = r.blocks; d = struct.unpack_from(">24f", b["BEM1"], 0x10); life, volume = struct.unpack_from(">hh", b["BEM1"], 0x72)
            omni, axis, _, ahead, _, _, rate = d[9:16]; inner, drag = d[19], d[20]                    # speeds in units per frame
            way_ = turned([x / math.hypot(*d[6:9]) for x in d[6:9]], struct.unpack_from(">3h", b["BEM1"], 0x68)); tdb = C.texture_db(b["TDB1"]); frames, _, shape = C.frames(r, {g: g for g in tdb})
            count = min(most, max(1, round(rate * life))); lift = 0.0
            for block in fields(r.raw):
                if struct.unpack_from(">I", block, 8)[0] & 15 == 0: lift += struct.unpack_from(">3f", block, 0x18)[1] * struct.unpack_from(">f", block, 0x24)[0]
            kind = struct.unpack_from(">I", b["BEM1"], 8)[0] >> 8 & 7               # where they start: 0 cube, 1 ball, 2 cylinder, 3 torus, 4 point, 5 circle, 6 line
            if kind == 4: volume = 0
            if kind == 0: volume /= 2
            steps = []
            for i in range(STEPS):
                at = min(life - 1, round((i + 0.5) * life / STEPS)); f = frames[at * 12:at * 12 + 12]; way = at if drag >= 0.999 else (1 - drag ** at) / (1 - drag)
                p = pictures.setdefault(f[11], len(pictures))
                steps.append("{%d, %d, %d, %d, {%d, %d, %d}, {%d, %d, %d}, %d, %d}" % (round(f[0] / 256 * scale), round(f[1] / 256 * scale), round(way * scale * 16), round(lift * at * at / 2 * scale), *f[2:5], *f[6:9], f[10], p))
            text.append("static const FireStep fire_%s[] = {%s};\n" % (full.lower() + "_" + fire, ", ".join(steps)))
            layers.append("{fire_%s, %d, %d, %d, {%d, %d, %d}, %d, %d, %d, {%d, %d, %d}}" % (full.lower() + "_" + fire, life, count, shape["blend_destination"] == 1, *[round(x * scale) for x in d[3:6]], round(volume * scale), round(inner * 256), round((omni + axis) * 256), *[round(x * ahead * 256) for x in way_]))
            print("%s: %s, start %d within %d, %d of %d particles, %s" % (fire, full, kind, volume, count, round(rate * life), "light" if shape["blend_destination"] == 1 else "smoke"))
        rows.append((fire, layers))
    for g, i in pictures.items():
        w, h, rgba = C.decode_bti(jpc.textures[g]); plain = jpc.textures[g][0] < 2; cells = []
        for y in range(SIZE):
            for x in range(SIZE):
                xs, ys = range(x * w // SIZE, max((x + 1) * w // SIZE, x * w // SIZE + 1)), range(y * h // SIZE, max((y + 1) * h // SIZE, y * h // SIZE + 1))
                all_ = [rgba[(v * w + u) * 4:(v * w + u) * 4 + 4] for v in ys for u in xs]; p = [sum(q[k] for q in all_) // len(all_) for k in range(4)]
                cells += p[:3] + [p[0] if plain else p[3]]
        text.append("static const uint8_t fire_picture_%d[] = {%s};\n" % (i, ",".join(map(str, cells))))
    text.append("static const uint8_t* const fire_pictures[] = {%s};\n" % ", ".join("fire_picture_%d" % i for i in pictures.values()))
    text.append("enum { %s };\n" % ", ".join("FIRE_" + n.upper() for n, _ in rows))
    text += ["static const FireLayer fire_layers_%s[] = {%s};\n" % (n, ", ".join(l)) for n, l in rows]
    text.append("static const struct { const FireLayer* layer; int count; } fires[] = {%s};\n" % ", ".join("{fire_layers_%s, %d}" % (n, len(l)) for n, l in rows))
    with open(os.path.join(out, "gen", "fires_gen.h"), "w") as f: f.write("// Made by tools/fires.py\n" + "".join(text))


def turned(v, angles):
    """Turned by degrees about x, then y, then z"""
    for axis, a in enumerate(angles):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); i, k = (axis + 1) % 3, (axis + 2) % 3
        v[i], v[k] = c * v[i] - s * v[k], s * v[i] + c * v[k]
    return v


def fields(raw):
    o = 8
    while o + 8 <= len(raw):
        size = struct.unpack_from(">I", raw, o + 4)[0]
        if raw[o:o + 4] == b"FLD1": yield raw[o:o + size]
        o += max(size, 8)


if __name__ == "__main__":
    main()
