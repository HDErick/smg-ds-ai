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
         "kameck": ("KameckFireBall 00 01", 1.0, 18), "nozzle": ("FirePressureFire 00 01 02 03", 1.0, 16), "smoke": ("HomingKillerSmoke 00 01", 1.0, 16),
         # those that come once, when something lands, jumps or vanishes. Of the last the beams (00 01) are left out: a picture here cannot lie along its way
         "ring": ("SmokeCircle 00", 1.0, 15), "landing": ("DinoPackunLandSmoke 01 02", 1.0, 18), "leap": ("KoopaShockWaveJump 00", 1.0, 15), "stamp": ("KoopaOPDemoStartFootSmoke 00 01", 1.0, 24), "vanish": ("KoopaVanish 02 03 04 05", 1.0, 16),
         "sun": ("DemoKoopaVs3End 01 02 03 04", 1.25, 20),
         # Kamella comes out of it, and her staff breaks. Tarantox: his acid, what he loses when he is hit, his cocoon, his end and that of his planet
         "kamella": ("BossKameckAppear 00 01 02 03 04 05", 1.0, 12), "staff": ("BossKameckStickBreak 00 01 02 03 04 05 06", 1.0, 10),
         "acid": ("TombSpiderAcid 00 01 02 03", 1.0, 16), "acids": ("TombSpiderAcidS 00 01", 1.0, 12), "cocoon": ("TombSpiderCocoonBreak 00 01 02", 1.0, 14), "gland": ("TombSpiderGlandBreak 00 01 02", 1.0, 12),
         "spot": ("TombSpiderVitalSpotBreak 00 01 02", 1.0, 12), "spider": ("TombSpiderDeath 00 01 02 03 04 05", 1.0, 12), "planet": ("TombSpiderPlanetBreakSmoke 00 01 02 03 04 05", 1.0, 10)}
ONCE = {"ring", "landing", "leap", "stamp", "vanish", "sun", "kamella", "staff", "cocoon", "gland", "spot", "spider", "planet"}
STEPS = 8                     # pictures of a particle's life
SIZE = 32                     # of the pictures; twice that for those which cover half the screen, and ready for the hardware: 5 bits of brightness, 3 of opacity
LARGE = 400                   # units from the middle to the edge


def main():
    out, disc = sys.argv[2], sys.argv[3]
    files = {p.lower().split("/")[-1]: b for p, b in G.Dump(disc).arc(C.ARC).files}
    jpc = C.JPC(files["particles.jpc"]); names = L.BCSV(files["particlenames.bcsv"]); ids = {names.get(i, "name"): names.get(i, "id") for i in range(names.n)}
    pictures, wide, lights, text, rows = {}, {}, set(), [], []
    for fire, (name, scale, most) in FIRES.items():
        layers = []
        for full in (name.split()[0] + n for n in name.split()[1:]):
            r = jpc.resources[ids[full]]; b = r.blocks; d = struct.unpack_from(">24f", b["BEM1"], 0x10); life, volume = struct.unpack_from(">hh", b["BEM1"], 0x72); born = struct.unpack_from(">h", b["BEM1"], 0x6E)[0] if fire in ONCE else 0      # ticks in which they start
            omni, axis, _, ahead, _, _, rate = d[9:16]; inner, drag = d[19], d[20]                    # speeds in units per frame
            way_ = turned([x / math.hypot(*d[6:9]) for x in d[6:9]], struct.unpack_from(">3h", b["BEM1"], 0x68)); tdb = C.texture_db(b["TDB1"]); frames, _, shape = C.frames(r, {g: g for g in tdb})
            count = min(most, max(1, round(rate * (born or life)))); lift = 0.0
            for block in fields(r.raw):
                if struct.unpack_from(">I", block, 8)[0] & 15 == 0: lift += struct.unpack_from(">3f", block, 0x18)[1] * struct.unpack_from(">f", block, 0x24)[0]
            kind = struct.unpack_from(">I", b["BEM1"], 8)[0] >> 8 & 7               # where they start: 0 cube, 1 ball, 2 cylinder, 3 torus, 4 point, 5 circle, 6 line
            if kind == 4: volume = 0
            if kind == 0: volume /= 2
            steps = []
            if shape["blend_destination"] == 1: lights |= {f[k * 12 + 11] for f in (frames,) for k in range(life)}
            for i in range(STEPS):
                at = min(life - 1, round((i + 0.5) * life / STEPS)); f = frames[at * 12:at * 12 + 12]; way = at if drag >= 0.999 else (1 - drag ** at) / (1 - drag)
                p = pictures.setdefault(f[11], len(pictures)); wide[f[11]] = max(wide.get(f[11], 0), f[0] / 256 * scale)
                steps.append("{%d, %d, %d, %d, {%d, %d, %d}, {%d, %d, %d}, %d, %d}" % (round(f[0] / 256 * scale), round(f[1] / 256 * scale), round(way * scale * 16), max(-32767, round(lift * at * at / 2 * scale)), *f[2:5], *f[6:9], f[10], p))
            text.append("static const FireStep fire_%s[] = {%s};\n" % (full.lower() + "_" + fire, ", ".join(steps)))
            layers.append("{fire_%s, %d, %d, %d, %d, {%d, %d, %d}, %d, %d, %d, {%d, %d, %d}}" % (full.lower() + "_" + fire, life, count, shape["blend_destination"] == 1, born, *[round(x * scale) for x in d[3:6]], round(volume * scale), round(inner * 256), round((omni + axis) * 256), *[round(x * ahead * 256) for x in way_]))
            print("%s: %s, start %d within %d, %d of %d particles, %s" % (fire, full, kind, volume, count, round(rate * life), "light" if shape["blend_destination"] == 1 else "smoke"))
        rows.append((fire, layers))
    for g, i in pictures.items():
        w, h, rgba = C.decode_bti(jpc.textures[g]); plain = jpc.textures[g][0] < 2; cells = []; size = SIZE * 2 if wide[g] > LARGE else SIZE
        for y in range(size):
            for x in range(size):
                xs, ys = range(x * w // size, max((x + 1) * w // size, x * w // size + 1)), range(y * h // size, max((y + 1) * h // size, y * h // size + 1))
                all_ = [rgba[(v * w + u) * 4:(v * w + u) * 4 + 4] for v in ys for u in xs]; p = [sum(q[k] for q in all_) // len(all_) for k in range(4)]
                a = p[0] if plain else p[3]
                if size == SIZE: cells += p[:3] + [a]
                else: cells.append(p[0] >> 3 | min(255, max(0, (p[0] * a // 255 - 16 if g in lights else a) + 16)) >> 5 << 5)
        text.append("static const uint8_t fire_picture_%d[] __attribute__((aligned(4))) = {%s};\n" % (i, ",".join(map(str, cells))))
    text.append("static const uint8_t* const fire_pictures[] = {%s};\n" % ", ".join("fire_picture_%d" % i for i in pictures.values()))
    text.append("static const uint8_t fire_sizes[] = {%s};\n" % ", ".join(str(SIZE * 2 if wide[g] > LARGE else SIZE) for g in pictures))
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
