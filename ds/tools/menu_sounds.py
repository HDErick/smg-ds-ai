"""Music and sounds of the title and the choice of a file, made from the original's streams, sequences and instruments on the disc.
   menu_sounds.py <project folder> <nitrofs> <disc folder> <sound_pack>   writes menu_sounds.s, menu_sounds.h and sounds/"""
import multiprocessing, os, struct, subprocess, sys
from array import array

ROOT = sys.argv[1]
sys.path[:0] = [os.path.join(ROOT, "tools/asset_construction")]
import audio, audio_jaudio as J                                                           # noqa: E402
from common import Dump, yaz0_decompress                                                  # noqa: E402

MUSIC, EFFECT = 32000, 22050                    # samples a second
TITLE, FILES = "AudioRes/Stream/SMG_title_strm.ast", "AudioRes/Stream/SMG_fileselect_strm.ast"
RHYTHM = 0x1000038                              # a sequence that runs along with the stream: chords, beats, and drums that are heard only near a file
SOUNDS = [("GAME_START", 0x20), ("POINT", 0x98), ("SELECT", 0x5E), ("CANCEL", 0x61), ("YES", 0x34), ("NO", 0x35), ("NEW", 0x66), ("NG", 0x67), ("COPY", 0x68),
          ("CHANGE", 0x9B), ("DELETE", 0x6A), ("START", 0x97), ("UPPER", 0x99), ("HEAD", 0x9A), ("OPEN", 0x9C), ("CLOSE", 0x9D), ("MORPH", 0x9F),
          ("MORPH_DUMMY", 0xA2), ("BLUR", 0xAE), ("TO_MARIO", 0xC2), ("TO_LUIGI", 0xC3)]
MELODIES = [("HIT", ["ME_ASTRO_DOME_HIT_GALAXY%d" % i for i in range(1, 6)]), ("HIT_EMPTY", ["ME_ASTRO_DOME_HIT_GALAXY_N%d" % i for i in range(1, 6)]),
            ("CHOSEN", ["ME_ASTRO_DOME_SELECT%d" % i for i in range(1, 5)])]
LOUD = 800                                      # what a full stream gets of the DS's 2047


def sounds():
    data, _ = audio.load_data(os.path.join(ROOT, "asset_construction"))
    return audio.Builder(Dump(sys.argv[3]), data, os.path.join(ROOT, "build/constructed"))


class Powers(dict):                             # the recipes know only those that they need
    def __missing__(self, k): return struct.unpack("f", struct.pack("f", 2.0 ** float.fromhex(k)))[0]


class Sequence(J.Sim):
    """Also says which track played a note, and when bank and program of a track change (scale and chord on the rhythm track)"""
    def __init__(self, *k): super().__init__(*k); self.of = []; self.chords = []

    def note(self, t, *k): n = super().note(t, *k); self.of.append(self.tracks.index(t)); return n

    def step(self, t):
        before = t.bank, t.prog; super().step(t)
        if (t.bank, t.prog) != before: self.chords.append((t.time, self.tracks.index(t), t.bank, t.prog))


# --- the short melodies: notes chosen from the chord that the music has reached ----------------------------------------------------
NONE = 0x7F


class Chord:
    def __init__(self, b, n):
        chords, _ = struct.unpack_from(">HH", b, 12); c = b[struct.unpack_from(">I", b, 16 + 4 * n)[0]:][:8]; self.scales = [struct.unpack_from(">I", b, 16 + 4 * (chords + i))[0] for i in range(struct.unpack_from(">H", b, 14)[0])]; self.b = b
        self.root, self.bass = c[1], c[1] if c[0] == NONE else c[0]; self.tones = [x for x in c[1:5] if x != NONE]
        self.all = sorted(set(self.tones + [x for x in c[5:8] if x != NONE] + [self.bass]))

    def scale(self, n):
        up, down = struct.unpack_from(">II", self.b, self.scales[n]); self.up = [x for x in self.b[up:up + 12] if x != NONE]; self.down = [x for x in self.b[down:down + 12] if x != NONE]; return self

    def part(self, low, high, of, but=None):
        for x in of:
            y = x + 12 if x < self.root else x
            if self.root + low <= y <= self.root + high and y % 12 != but: return y % 12
        return None

    def tone(self, bits):                       # the first that the chord has of bass, root, third, fifth, sixth, seventh, ninth, eleventh
        third = self.part(3, 5, self.tones)
        for k, x in enumerate([self.bass, self.root, third, self.part(6, 8, self.tones), self.part(8, 9, self.all), self.part(9, 11, self.tones), self.part(1, 3, self.all, third), self.part(5, 6, self.all)]):
            if bits >> k & 1 and x is not None and x in self.all: return x
        return None

    def step(self, note, up, steps, of):
        if note % 12 not in of:                 # the nearest one that way is the first step
            while note % 12 not in of: note += 1 if up else -1
            steps -= 1
        for _ in range(steps):
            note += 1 if up else -1
            while note % 12 not in of: note += 1 if up else -1
        return note


def melody(seq, start, chord):
    """[(tick, key, velocity, bank, program, envelope)], the kind of tick, and whether it begins at once"""
    b24 = lambda a: int.from_bytes(seq[a:a + 3], "big"); b16 = lambda a: int.from_bytes(seq[a:a + 2], "big")
    out = []; s = {"low": 0, "high": 120, "from": 60, "bank": 0, "prog": 0, "release": 0, "env": None, "tick": 4, "once": False}; state = {"note": 60, "at": 0, "first": True}

    def base(a):                                # how a note is chosen
        note = state["note"]
        while True:
            c = seq[a]; a += 1
            if c == 0x70: continue
            if c == 0x71: return note
            if c == 0x80: note = state["note"]
            elif c == 0x81:
                p = b24(a); a += 3; note = next(x for x in (chord.tone(k) for k in seq[p + 2:p + 2 + seq[p]]) if x is not None)
            elif c == 0x90:
                down, kind, n = seq[a:a + 3]; a += 3                   # 0 = up, as the original's names have it
                note = note + (-12 if down else 12) * n if kind == 3 else chord.step(note, not down, n, chord.all if kind == 0 else chord.down if down else chord.up)
                while note > s["high"]: note -= 12
                while note < s["low"]: note += 12
            else: raise SystemExit("melody: unknown rule %02x" % c)

    def run(a):
        while True:
            c = seq[a]; a += 1
            if c == 0x24: return
            if c == 0x10: run(b24(a + 1)); a += 4
            elif c == 0x20: s["once"] = seq[a] == 6; s["tick"] = s["tick"] if s["once"] else seq[a]; a += 1
            elif c == 0x2A: a += 1
            elif c == 0x28: s["tick"] = seq[a]; state["at"] += b16(a + 1); a += 3
            elif c == 0x02: s["bank"], s["prog"] = seq[a], seq[a + 1]; a += 2
            elif c == 0x03: s["release"] = b16(a); a += 2
            elif c == 0x04: s["env"] = struct.unpack_from(">4HH", seq, a); a += 10
            elif c == 0x50: s["high"] = seq[a]; a += 1
            elif c == 0x51: s["low"] = seq[a]; a += 1
            elif c == 0x52: s["from"] = seq[a]; a += 1
            elif c == 0x40:
                note = base(b24(a)); velocity = seq[a + 3]; a += 4
                if state["first"]:
                    while note > s["from"] + 12: note -= 12
                    while note < s["from"]: note += 12
                    state["first"] = False
                while note > s["high"]: note -= 12
                while note < s["low"]: note += 12
                state["note"] = note; out.append([state["at"], note, velocity, s["bank"], s["prog"], s["release"], s["env"]])
                if not s["once"]: state["at"] += 1
            else: raise SystemExit("melody: unknown command %02x" % c)
    run(start); return out, state["at"], s["tick"], s["once"]


# --- making them -------------------------------------------------------------------------------------------------------------------
def packed(job):
    name, samples, rate, new, loop, folder, tool = job
    raw = os.path.join(folder, name + ".raw"); open(raw, "wb").write(samples.tobytes()); out = os.path.join(folder, name + ".snd")
    subprocess.run([tool, raw, str(rate), str(new), str(loop), out], check=True); os.remove(raw); return name


def full(samples):                              # as loud as can be, and how much louder than it was
    top = max(1, max(max(samples), -min(samples))); k = 31000 / top; return array("h", [int(v * k) for v in samples]), top / 31000


def main():
    out, tool = sys.argv[2], sys.argv[4]; folder = os.path.join(out, "sounds"); os.makedirs(folder, exist_ok=True)
    for f in os.listdir(folder): os.remove(os.path.join(folder, f))
    b = sounds(); snd = b.snd; snd.pow2 = Powers(); jobs = []; loud = {}; lines = []; dump = b.dump
    table = snd.arc.bst; word = lambda o: struct.unpack_from(">I", table, o)[0]

    def volume(sid):
        s, g, i = J.sid_parts(sid); o = word(word(word(word(12) + 4 + 4 * s) + 4 + 4 * g) + 8 + 4 * i) & 0xFFFFFF; return table[o + 1] / 127

    # the streams: both sides, whole
    for name, rel, sid in ("title", TITLE, 0x2000001), ("files", FILES, 0x2000026):
        loop = struct.unpack_from(">I", dump.read(rel), 0x18)[0]; sides, rate = b.stream(rel); top = max(max(max(x), -min(x)) for x in sides) / 23000      # room for the peaks between the samples
        for side, x in zip(("left", "right"), sides):
            jobs.append((name + "_" + side, array("h", [int(v / top) for v in x]) if top > 1 else x, rate, MUSIC, loop, folder, tool))
        loud[name] = LOUD * volume(sid) * max(1, top)
        if name == "files": files_loop, files_end = loop, len(sides[0])
    # the drums that join in
    seconds = files_end / 32000; again = seconds - files_loop / 32000; s = Sequence(snd.bgm_data(RHYTHM), 0, None, seconds + again + 1, None, 400000); s.run()
    drums = [r for r in (snd.resolve_note(n) for n, t in zip(s.notes, s.of) if t == 3) if r]
    pcm, _ = b.render(drums, 32000, seconds + again + 1, 0); long = files_end + files_end - files_loop
    pcm = array("h", pcm[:long]) + array("h", bytes(2 * max(0, long - len(pcm))))
    whole = pcm[:files_loop] + pcm[files_end:long]                       # the second time around: the last drums still sound when the loop begins again
    whole, k = full(whole); jobs.append(("files_near", whole, 32000, MUSIC, files_loop, folder, tool)); loud["near"] = 1.414 * LOUD * volume(RHYTHM) * k
    # ticks: how far apart the rhythm track's notes of a kind are
    beat = {}
    for n, t in zip(s.notes, s.of):
        if t == 2: beat.setdefault(n.key, []).append(n.time)
    keys = [0x18, 0x1E, 0x1B, 0x19, 0x1A]; tick = {}
    for kind, key in enumerate(keys):
        times = beat[key]; gaps = sorted(y - x for x, y in zip(times, times[1:]) if y - x > 0.01); tick[kind] = gaps[len(gaps) // 2]
    # effects
    for name, sid in SOUNDS:
        pcm, rate = b.render(snd.variants(sid, None, 0)[0], 32000, 4.0, 1, 0); pcm, k = full(pcm)
        jobs.append(("se_" + name.lower(), pcm, rate, EFFECT, -1, folder, tool)); loud["se_" + name.lower()] = 1.414 * LOUD * volume(sid) * k
    # melodies, one for every chord
    d = yaz0_decompress(dump.read("AudioRes/Info/JaiMe.arc"))
    def inside(d, want):
        n, entries = struct.unpack_from(">2I", d, 0x28); strings = struct.unpack_from(">I", d, 0x34)[0] + 0x20; first = struct.unpack_from(">I", d, 12)[0] + 0x20
        for i in range(n):
            _, _, kind, _, at, off, size = struct.unpack_from(">HHBBHII", d, 0x20 + entries + 20 * i); name = d[strings + at:d.index(b"\0", strings + at)].decode()
            if kind & 1 and name == want: return d[first + off:first + off + size]
        raise KeyError(want)
    seq, params = inside(d, "defaultme.bme"), inside(d, "metable.bmt"); chords = inside(yaz0_decompress(dump.read("AudioRes/Info/JaiChord.arc")), "smg_fileselect_midi.cit")
    count, first, names = struct.unpack_from(">3I", params, 0); ids = {params[p:params.index(b"\0", p)].decode(): i for i, p in enumerate(struct.unpack_from(">%dI" % count, params, names))}
    changes = sorted({(round(t * 32000), c, sc) for t, track, sc, c in s.chords if track == 2 and t < seconds - 0.01}); last = {}
    for t, c, sc in changes: last[t] = (c, sc)
    turns = [(0, (0, 0))] + [(t, x) for t, x in sorted(last.items()) if t]; made = {}; which = {}; tables = []
    for group, list_ in MELODIES:
        for name in list_:
            i = ids[name]; start = struct.unpack_from(">I", seq, 4 + 4 * i)[0]; row = []
            for _, (c, sc) in turns:
                notes, end, kind, once = melody(seq, start, Chord(chords, c).scale(sc)); key = str(notes)
                if key not in made:
                    parts = []
                    for j, (at, note, velocity, bank, program, release, env) in enumerate(notes):
                        n = J.Note(); n.time = at * tick[kind]; n.bank, n.prog, n.key, n.vel = bank, program, note, velocity
                        n.gate = ((notes[j + 1][0] if j + 1 < len(notes) else end) - at) * tick[kind]; n.vol = 1.0; n.pitch_oct = 0.0; n.adsr = env; snd.adsr = env is not None
                        r = snd.resolve_note(n); snd.adsr = False
                        if r is None: raise SystemExit("%s: no instrument %d, %d for %d" % (name, bank, program, note))
                        if env is None and release: r.direct_release = release
                        parts.append(r)
                    pcm, _ = b.render(parts, 32000, 6.0, 0, 0); pcm, k = full(pcm); made[key] = "me_%d" % len(made)
                    v = params[first + 8 * i + 1] / 127; loud[made[key]] = 1.414 * LOUD * v * v * k; jobs.append((made[key], pcm, 32000, EFFECT, -1, folder, tool))
                row.append(made[key]); which[name] = (0 if once else tick[kind])
            tables.append((name, row))
    with multiprocessing.Pool(max(1, (os.cpu_count() or 2) // 2)) as pool: pool.map(packed, sorted(jobs, key=lambda j: -len(j[1])), 1)
    # the list of all of them
    names = [j[0] for j in jobs]; number = {n: i for i, n in enumerate(names)}; say = lines.append
    part = {"title_left": "title", "title_right": "title", "files_left": "files", "files_right": "files", "files_near": "near"}
    with open(os.path.join(out, "menu_sounds.s"), "w", newline="\n") as f:
        f.write('    .section .rodata.assets.menu_sounds, "a"\n')
        for n in names: f.write("    .balign 4\n    .global menu_sound_%s\nmenu_sound_%s:\n    .incbin \"sounds/%s.snd\"\n" % (n, n, n))
    say("// Made by tools/menu_sounds.py")
    for n in names: say("extern const uint8_t menu_sound_%s[];" % n)
    say("static const struct { const uint8_t* blob; uint16_t loud; } menu_sounds[] = {")
    for n in names: say("    {menu_sound_%s, %d}," % (n, min(2047, round(loud[part.get(n, n)]))))
    say("};\nenum { SE_%s };" % ", SE_".join(n for n, _ in SOUNDS)); say("#define SOUND_EFFECTS %d" % number["se_" + SOUNDS[0][0].lower()])
    say("enum { SOUND_TITLE, SOUND_FILES = 2, SOUND_NEAR = 4 };"); say("static const uint32_t menu_chords[] = {%s};   // where in the music they change" % ", ".join(str(t) for t, _ in turns))
    say("static const uint8_t menu_melodies[][%d] = {" % len(turns))
    for n, row in tables: say("    {%s},   // %s" % (", ".join(str(number[x]) for x in row), n))
    say("};\nenum { %s };" % ", ".join("MELODY_%s = %d" % (g, sum(len(x) for _, x in MELODIES[:i])) for i, (g, _) in enumerate(MELODIES)))
    say("static const uint16_t menu_ticks[] = {%s};   // begins at a multiple of so many samples of the music" % ", ".join(str(round(which[n] * 32000)) for n, _ in tables))
    open(os.path.join(out, "menu_sounds.h"), "w", newline="\n").write("\n".join(lines) + "\n")
    size = sum(os.path.getsize(os.path.join(folder, n + ".snd")) for n in names)
    print("menu sounds: %d, %d KB; ticks %s; too loud: %s" % (len(names), size >> 10, {k: round(v, 4) for k, v in tick.items()}, [n for n in names if loud[part.get(n, n)] > 2047]))
    print("  loud", {k: round(v) for k, v in loud.items()})


if __name__ == "__main__": main()
