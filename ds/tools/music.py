"""All the music of the original: its streams, whole and with their loops, and the pieces that it plays from notes.
   music.py <project folder> <nitrofs> <disc folder> <sound_pack>   writes music.bin and music.h
A stream with two pairs of channels becomes two tracks in step; how loud each is depends on the state that the game asks for."""
import multiprocessing, os, struct, sys
from array import array
import menu_sounds as S
from menu_sounds import J

RATE = 22050                                    # samples a second
LOUD = 1100                                     # what a side of a full stream gets of the DS's 2047

# in the order of the original's numbers; the name of the file stands on the disc
STREAMS = """LIBRARY TITLE GALAXY_01 BOSS_01_A BOSS_02_A BOSS_02_B BOSS_03_A BOSS_03_B GALAXY_02 GALAXY_02_HURRY GALAXY_02_CHASE GALAXY_03 RACE_01 GALAXY_04 BOSS_04 GALAXY_05
GALAXY_06 GALAXY_INTER GALAXY_27 BOSS_05_A STAR_EXIST BOSS_06_A BOSS_06_B GALAXY_08 GALAXY_09 ASTRO_DOME GALAXY_10 GALAXY_10_HURRY GALAXY_11 GALAXY_12 ASTRO_OUT PROLOGUE_01 PROLOGUE_02
PROLOGUE_03 PROLOGUE_04 GALAXY_13 BOSS_01_B GALAXY_14 FILE_SELECT BOSS_05_B ASTRO_DOME_2 BOSS_KOOPA MEET_KOOPA GALAXY_15_HURRY GALAXY_15 KINOPIO_TANKEN GALAXY_22 RACE_02 GALAXY_16
GALAXY_17 GALAXY_01_TOMB GALAXY_18 GALAXY_19 GALAXY_20 GALAXY_21 GALAXY_23 GALAXY_24 BOSS_MECHA_KOOPA GALAXY_25 GALAXY_26 BOSS_09_A BOSS_09_B STAR_EXIST_2 STAFF_ROLL PROLOGUE_05
FIRST_ASTRO GALAXY_28 BOSS_KOOPA_FINAL EPILOGUE_B ASTRO_DOME_LOFT PROLOGUE_01_B ASTRO_OUT_2 KINOPIO_TANKEN_B ASTRO_OUT_3 SECOND_ASTRO""".split()
ELSEWHERE = {"TITLE", "FILE_SELECT"}            # menu_sounds.py has these, with both sides
# how loud the two pairs are, of 254, in the states 0 to 7; None = as it was. State 0 is the one that a track begins in
STATES = {"GALAXY_03": {5: (0, 254), 6: (0, 254)}, "GALAXY_04": {5: (0, 144), 6: (0, 144), 7: (254, 144)}, "GALAXY_11": {7: (0, 186)}, "RACE_02": {2: (254, 192)},
          "GALAXY_16": {2: (0, 248)}, "GALAXY_24": {2: (254, 254), 3: (254, 254)}, "BOSS_09_A": {2: (254, 226)}, "BOSS_09_B": {2: (254, 226)},
          "BOSS_KOOPA": {k: (252, 240 if k in (2, 3, 4) else 0) for k in range(8)}, "ASTRO_DOME": {2: (254, 202), 3: None, 4: None, 5: None, 6: None, 7: (0, 0)},
          "ASTRO_DOME_LOFT": {2: (0, 202), 3: None, 4: None, 5: None, 6: None, 7: (0, 0)}}
# played from notes: number of the piece
NOTES = {"CLEAR": 1, "MISS": 2, "GAMEOVER": 3, "IN_BUBBLE": 4, "MINIGAME_START": 0x10, "RACE_WIN": 0x12, "RACE_LOSE_NOTES": 0x13, "START_DEMO": 0x14, "MUTEKI_A": 0x17, "PINCH_1": 0x18, "PINCH_2": 0x19,
         "FIRE_A": 0x1D, "STAR_POW_GET": 0x2B, "SENARIO_SEL_1": 0x2E, "ASTRO_RETURN": 0x31, "NEW_GALAXY": 0x32, "FIRST_MORPH_A": 0x34, "FIRST_MORPH_B": 0x35, "MUTEKI_B": 0x36, "FIRE_B": 0x37,
         "KOOPA_APPEAR": 0x3A, "RED_COMET_APPEAR": 0x3F, "GRAND_STAR_GET": 0x40, "ICE_A": 0x42, "ICE_B": 0x43, "TAMAKORO": 0x4B, "PINCH_3": 0x4D, "MEET_TICO_ZOOM_OUT": 0x55, "APPEAR_PLANET": 0x56,
         "APPEAR_HD_TOWER": 0x57, "KOOPA_JR_APPEAR": 0x59, "FLYING_A": 0x5A, "FLYING_B": 0x5B, "SENARIO_SEL_2": 0x5D, "HIGH_SCORE": 0x5E, "KOOPA_GRAND_STAR_1": 0x61, "KOOPA_GRAND_STAR_3": 0x62,
         "TAMAKORO_2": 0x63, "GRAND_STAR_GET_2": 0x64, "JINGLE_LIGHT_1": 0x65, "KOOPA_VS3_SUN": 0x66, "SENARIO_SEL_3": 0x67, "GALAXY_COMPLETE": 0x68}
# the numbers that the GBA game has for its tracks
FIRST = """ASTRO_OUT GALAXY_10 GALAXY_01 START_DEMO RACE_LOSE_NOTES GALAXY_18 GALAXY_03 GALAXY_16 GALAXY_04 GALAXY_INTER STAR_EXIST GALAXY_05 BOSS_04 GALAXY_14 BOSS_05_A BOSS_03_A BOSS_03_B
SENARIO_SEL_1 FIRE_A ICE_A""".split()


class Piece(J.Sim):
    """Notices where a piece begins again: a track that jumps back to where it has been before"""
    def __init__(self, *k): super().__init__(*k); self.seen = {}; self.loops = {}

    def step(self, t):
        i = self.tracks.index(t); at = t.pc
        if not t.stack:
            before = self.seen.get((i, at))
            if before is not None and t.time - before > 0.5 and i not in self.loops: self.loops[i] = (before, t.time)
            self.seen.setdefault((i, at), t.time)
        super().step(t)


def table(snd):
    t = snd.arc.bst; w = lambda o: struct.unpack_from(">I", t, o)[0]
    def entry(sid): s, g, i = J.sid_parts(sid); return w(w(w(w(12) + 4 + 4 * s) + 4 + 4 * g) + 8 + 4 * i) & 0xFFFFFF
    return t, entry


def loudest(x): return max(1, max(x), -min(x))


def piece(job):                                 # [(name, how loud a full track is, samples a second)]
    name, sid, folder, tool = job; b = S.sounds(); b.snd.pow2 = S.Powers(); t, entry = table(b.snd); e = entry(sid); volume = t[e + 1] / 127; made = []; note = ""
    if sid >> 24 == 2:
        a = struct.unpack_from(">I", t, e + 4)[0]; rel = "AudioRes/Stream/" + t[a:t.index(b"\0", a)].decode().split("/")[-1]; head = b.dump.read(rel)[:0x40]
        loops, start = struct.unpack_from(">H", head, 14)[0], struct.unpack_from(">I", head, 0x18)[0]; sides, rate = b.stream(rel)
        for k in range(0, len(sides), 2):
            x = array("h", [(l + r) >> 1 for l, r in zip(*sides[k:k + 2])]); x, was = S.full(x); n = name + "_B" if k else name
            S.packed((n, x, rate, RATE, start if loops else -1, folder, tool)); made.append((n, 2 * LOUD * volume * was))
        note = rel.split("/")[-1]
    else:
        s = Piece(b.snd.bgm_data(sid), 0, None, 400, None, 400000); notes = s.run()
        if s.loops:
            start, end = max(s.loops.values(), key=lambda x: x[1] - x[0]); start = max(start, *[x[0] for x in s.loops.values()]); long = end - max(s.loops.values(), key=lambda x: x[1] - x[0])[0]
            found = [r for r in (b.snd.resolve_note(n) for n in notes if n.time < start + 2 * long) if r]; pcm, _ = b.render(found, 32000, start + 2 * long + 1, 0)
            p, q = round(start * 32000), round(long * 32000); pcm = array("h", pcm[:p + 2 * q]) + array("h", bytes(2 * max(0, p + 2 * q - len(pcm))))
            pcm = pcm[:p] + pcm[p + q:]; note = "loops from %.2f to %.2f" % (start, start + long)      # the second time around: with what still sounds from the end
        else:
            found = [r for r in (b.snd.resolve_note(n) for n in notes) if r]; last = max([r.note.time for r in found], default=0); pcm, _ = b.render(found, 32000, min(60, last + 6), 1); p = -1; note = "%.2f s" % (len(pcm) / 32000)
        if not found: return name, [], "no notes"
        pcm, was = S.full(pcm); S.packed((name, pcm, 32000, RATE, p, folder, tool)); made.append((name, 1.414 * LOUD * volume * was))
    return name, made, note


def main():
    out, tool = sys.argv[2], sys.argv[4]; folder = os.path.join(out, "music"); os.makedirs(folder, exist_ok=True)
    jobs = [(n, 0x2000000 + i, folder, tool) for i, n in enumerate(STREAMS) if n not in ELSEWHERE] + [(n, 0x1000000 + i, folder, tool) for n, i in NOTES.items()]
    with multiprocessing.Pool(max(1, (os.cpu_count() or 2) // 2)) as pool: found = pool.map(piece, sorted(jobs, key=lambda j: -j[1]), 1)
    done = {n: (made, note) for n, made, note in found}; order = [j[0] for j in jobs if done[j[0]][0]]; at = 0; where = {}
    with open(os.path.join(out, "music.bin"), "wb") as f:
        for n in order:
            for k, _ in done[n][0]:
                data = open(os.path.join(folder, k + ".snd"), "rb").read(); data += bytes(-len(data) % 512); where[k] = at; f.write(data); at += len(data)
    for k in where: os.remove(os.path.join(folder, k + ".snd"))
    os.rmdir(folder); order = FIRST + [n for n in order if n not in FIRST]
    with open(os.path.join(out, "music.h"), "w", newline="\n") as f:
        say = lambda x: f.write(x + "\n"); say("// Made by tools/music.py: where each track lies in music.bin, and how loud it is. The first ones have the numbers of the GBA game")
        say("#undef MUSIC_COUNT\n#undef MUSIC_BLOBS\nenum { %s, MUSIC_COUNT };" % ", ".join("MUSIC_%s = %d" % (n, i) for i, n in enumerate(order)))
        say("typedef struct { uint32_t at, second; uint16_t loud, second_loud; int8_t states; } MusicTrack;     // second: the other pair of channels, or 0")
        say("static const MusicTrack music_table[MUSIC_COUNT] = {"); states = [n for n in order if n in STATES]
        for n in order:
            m = done[n][0]; say("    {%d, %d, %d, %d, %d},   // %s, %s" % (where[m[0][0]], where[m[1][0]] if len(m) > 1 else 0, min(2047, round(m[0][1])), min(2047, round(m[1][1])) if len(m) > 1 else 0, states.index(n) if n in states else -1, n, done[n][1]))
        say("};\n#define MUSIC_KEEP 255\nstatic const uint8_t music_states[][8][2] = {      // how loud the two are, of 254, or as they were")
        for n in states:
            v = [STATES[n].get(k, (254, 0)) or (255, 255) for k in range(8)]; say("    {%s},   // %s" % (", ".join("{%d, %d}" % x for x in v), n))
        say("};")
    print("music: %d tracks, %d MB; nothing in %s; too loud: %s" % (len(order), at >> 20, [n for n in done if not done[n][0]], [k for m, _ in done.values() for k, v in m if v > 2047]))
    for n in order: print("  %-20s %s %s" % (n, ["%d" % v for _, v in done[n][0]], done[n][1]))


if __name__ == "__main__": main()
