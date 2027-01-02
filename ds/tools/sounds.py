"""Sound effects of the original by their own names, as the DS game asks for them: made from its instruments and waves on the disc.
   sounds.py <project folder> <nitrofs> <disc folder> <sound_pack>   reads ds/sounds.json, writes sounds.s, sounds.h and sounds/
sounds.json says which: "sounds" gives the original's number to each name, "cues" names figures whose animations have sounds of
their own on the disc (they lie next to them, with the picture at which each is heard). LV in a name: a sound that lasts."""
import json, multiprocessing, os, struct, sys
from array import array
import menu_sounds as S
from menu_sounds import J

RATE, LOUD, LONGEST, LASTS = 22050, 1100, 8.0, 4.0          # LOUD as in music.py; seconds of a sound, and of one that goes round
FADE = 0.4                                                  # of a lasting one: its end goes over into its beginning


def cues(dump, figure, model, clips):
    """[(animation, tick, last tick, number, pitch, volume)]"""
    out = []; files = {p.split("/")[-1].lower(): b for p, b in dump.arc("ObjectData/%s.arc" % model).files}
    for name, disc, *_ in clips:
        b = files.get(disc + ".bas")
        for i in range(struct.unpack_from(">H", b, 0)[0] if b else 0):
            sid, first, last, pitch = struct.unpack_from(">I3f", b, 8 + 32 * i); out.append((name, round(first), round(last), sid, pitch, b[8 + 32 * i + 20]))
    return out


def one(job):
    key, sid, lasts, folder, tool = job; b = S.sounds(); b.snd.pow2 = S.Powers(); t = b.snd.arc.bst; w = lambda o: struct.unpack_from(">I", t, o)[0]
    s, g, i = J.sid_parts(sid); volume = t[(w(w(w(w(12) + 4 + 4 * s) + 4 + 4 * g) + 8 + 4 * i) & 0xFFFFFF) + 1] / 127
    b.snd.adsr = True; found = b.snd.variants(sid, None, 0)[0]
    if not found: return key, None, 0, 0
    if not lasts:
        pcm, rate = b.render(found, 32000, LONGEST, 1, 0); loop = -1
    else:                                                    # from where it has settled
        n, fade = round(LASTS * 32000), round(FADE * 32000); pcm, rate = b.render(found, 32000, LASTS + 1 + FADE, 0, 0); pcm = array("h", pcm) + array("h", bytes(2 * max(0, n + fade + 32000 - len(pcm))))
        settled = 32000 if any(pcm[32000 + n // 2:32000 + n]) else 0
        if not any(pcm[n // 2:n]):                           # over sooner: again and again
            last = max(k for k, v in enumerate(pcm) if v) + 1 if any(pcm) else 1; pcm = pcm[:last]
        else:
            x = pcm[settled:settled + n + fade]; pcm = array("h", x[:n])
            for k in range(fade): pcm[k] = round(x[k] * k / fade + x[n + k] * (1 - k / fade))
        loop = 0
    if not len(pcm) or not any(pcm): return key, None, 0, 0
    pcm, was = S.full(pcm); S.packed((key, pcm, rate, RATE, loop, folder, tool)); return key, 1.414 * LOUD * volume * was, len(pcm) / rate, loop


def main():
    root, out, disc, tool = sys.argv[1:5]; folder = os.path.join(out, "effects"); os.makedirs(folder, exist_ok=True)
    asked = json.load(open(os.path.join(root, "ds", "sounds.json"))); names = {n: int(v, 16) for n, v in asked["sounds"].items()}
    import bosses, scenes
    from common import Dump
    dump = Dump(disc); figures = {**scenes.figures(), **bosses.BOSSES}; heard = {f: cues(dump, f, figures[f]["model"], figures[f]["clips"]) for f in asked["cues"]}
    lasting = {sid for n, sid in names.items() if "_LV_" in n} 
    numbers = sorted(set(names.values()) | {c[3] for l in heard.values() for c in l}); kept = os.path.join(folder, "loud.json"); tag = [os.path.getmtime(__file__)]
    known = json.load(open(kept)) if os.path.exists(kept) else {}
    if known.get("tag") != tag: known = {"tag": tag}
    jobs = [("%05x" % n, n, n in lasting, folder, tool) for n in numbers if "%05x" % n not in known]
    if jobs:
        with multiprocessing.Pool(max(1, min(len(jobs), (os.cpu_count() or 2) // 2))) as pool:
            for key, *rest in pool.imap_unordered(one, jobs): known[key] = rest
        json.dump(known, open(kept, "w"))
    there = [n for n in numbers if known["%05x" % n][0]]; at = {n: i for i, n in enumerate(there)}
    with open(os.path.join(out, "sounds.s"), "w", newline="\n") as f:
        f.write('    .section .rodata.assets.sounds, "a"\n')
        for n in there: f.write("    .balign 4\n    .global sound_%05x\nsound_%05x:\n    .incbin \"effects/%05x.snd\"\n" % (n, n, n))
    with open(os.path.join(out, "sounds.h"), "w", newline="\n") as f:
        say = lambda x: f.write(x + "\n"); say("// Made by tools/sounds.py from sounds.json")
        for n in there: say("extern const uint8_t sound_%05x[];" % n)
        say("static const struct { const void* blob; uint16_t loud; bool lasts; } sound_table[] = {")
        for n in there: say("    {sound_%05x, %d, %d}," % (n, min(2047, round(known["%05x" % n][0])), known["%05x" % n][2] >= 0))
        say("};\n#define SOUND_COUNT %d" % len(there)); say("enum { SOUND_NONE = -1, %s };" % ", ".join("%s = %d" % (n, at.get(v, -1)) for n, v in names.items()))
        say("typedef struct { int16_t anim, from, to, sound; uint8_t pitch, loud; } SoundCue;       // ticks of an animation; pitch: 128 = as it is")
        for fig, list_ in heard.items():
            say("static const SoundCue %s_cues[] = {" % fig)
            for name, a, b, sid, pitch, loud in list_:
                if sid in at: say("    {ANIM_%s_%s, %d, %d, %d, %d, %d}," % (fig.upper(), name.upper(), a, b if b > a + 1 else a, at[sid], round(pitch * 128), loud))
            say("    {-1, 0, 0, 0, 0, 0}};")
    size = sum(os.path.getsize(os.path.join(folder, "%05x.snd" % n)) for n in there); of = {v: k for k, v in names.items()}
    print("sounds: %d, %d KB; silent: %s; too loud: %s" % (len(there), size >> 10, [of.get(n, hex(n)) for n in numbers if n not in at], [of.get(n, hex(n)) for n in there if known["%05x" % n][0] > 2047]))
    for n in there: print("  %-36s %s" % (of.get(n, hex(n)), ["%.1f" % x for x in known["%05x" % n]]))


if __name__ == "__main__": main()
