"""Makes the small films from those on the disc, their subtitles, and the credits, for nitro:/films (source/ds/film.c plays them).
usage: films.py <project folder> <disc folder or -> <output folder> <film encoder> <name>
A film may be left out: the game goes on without it. Names: see FILMS, and Credits.
<name>.flm: tools/film.c. <name>.txt: text as pictures in 4 shades: u16 rolls, rows, count, from, to (1/60 s), 0; for each text u16 start,
length, first row, rows; then for each row u8 first byte that is not empty, u8 how many, they (4 pixels each)."""
import os, struct, subprocess, sys

ROOT, DISC, OUT, ENCODER, NAME = sys.argv[1:6]
if DISC == "-": DISC = os.path.join(ROOT, "build/orig/files")
sys.path[:0] = [os.path.join(ROOT, "tools/asset_construction")]
import ui_data, ui_img, ui_lyt
from ui_data import arc_get

QUALITY, SOUND = 38, 10               # larger = smaller files: 6 more halve the size of the pictures. Every 4th picture of 60 a second
FILMS = {                             # the subtitles' times are those of the original (Petari: MovieSubtitlesDataTable)
    "FinalBattle": [("RosettaTalk000", 2970, 159), ("RosettaTalk006", 3130, 180)],
    "EpilogueA": [("KoopaTalk005", 4607, 187), ("KoopaTalk006", 4795, 226)],
    "EndingA": [("RosettaTalk001", 4980, 119), ("RosettaTalk002", 5100, 149), ("RosettaTalk003", 5250, 120)],
    "EndingB": [("RosettaTalk004", 1860, 134), ("RosettaTalk005", 1995, 275)],
}
# When the credits' photos come and go, by the original's timing. Two at a time take turns here: each fills the upper screen.
PHOTOS = [(1100, 1900, 0), (2000, 2800, 1), (2900, 3700, 2), (3800, 4600, 3), (4700, 5500, 4), (6100, 6600, 5, 6), (6700, 7200, 7, 8), (7300, 7800, 9, 10),
          (7900, 8300, 11, 12), (8500, 8900, 13, 14), (9400, 10200, 15), (10300, 11100, 16), (11200, 12000, 17), (12090, 12890, 18), (12990, 13390, 19)]
LOGO, THE_END, ROLL, LENGTH = (60, 1000), (13500, 14390), (300, 13450), 14400
W, H = 256, 144

ctx = ui_data.Context(DISC)
ui_lyt.open_lib(os.path.join(ROOT, "build/constructed/.bin"))
fonts = ui_lyt.load_fonts(ctx.arc("LayoutData/Font.arc")); font = fonts["messagefont26.brfnt"]


def width(text): return sum(font.width_of(font.char_index(c))[2] for c in text)


def draw(rows, text, middle, top, scale):
    """adds the text to rows of brightness, each pixel the average of what it covers"""
    x = middle / scale - width(text) / 2
    for ch in text:
        gi = font.char_index(ch); left, w, step = font.width_of(gi); g = font.glyph(gi)
        if g and w > 0 and ch != " ":
            sheet = font.sheet(g[0]); fine = 3
            for y in range(int(font.cell_height * scale * fine) + 1):
                sy = int((y + 0.5) / scale / fine)
                if sy >= font.cell_height: continue
                for k in range(int(w * scale * fine) + 1):
                    sx = int((k + 0.5) / scale / fine)
                    if sx >= w: continue
                    p = ((g[2] + sy) * font.sheet_width + g[1] + sx) * 4; v = sheet[p] * sheet[p + 3] / 65025
                    if v <= 0: continue
                    at, line = int((x + left) * scale + k / fine), int(top + y / fine)
                    if 0 <= at < W and 0 <= line < len(rows): rows[line][at] += v / fine / fine
        x += step


def shades(rows):
    out = b""
    for r in rows:
        v = [min(int(min(p, 1) ** 0.8 * 3 + 0.5), 3) for p in r]
        b = bytes(v[i] | v[i + 1] << 2 | v[i + 2] << 4 | v[i + 3] << 6 for i in range(0, W, 4))
        full = b.rstrip(b"\0"); first = len(full) - len(full.lstrip(b"\0")) if full else 0
        out += bytes((first, len(full) - first)) + full[first:]
    return out


def text_of(name): return "".join(p for p in ctx.messages().get(name).parts if isinstance(p, str))


def subtitles(name):
    """one or two lines in the bar below the picture"""
    rows, entries = [], []
    for message, start, length in FILMS[name]:
        lines = [l.strip() for l in text_of("Layout_StoryDemo" + message).split("\n") if l.strip()]
        scale = min([0.5 if len(lines) < 2 else 0.42] + [250 / width(l) for l in lines]); step = int(font.cell_height * scale + 0.5)
        part = [[0.0] * W for _ in range(min(step * len(lines) + 1, 24))]
        for i, l in enumerate(lines): draw(part, l, W / 2, i * step, scale)
        entries.append((start, length, len(rows), len(part))); rows += part
    return struct.pack("<6H", 0, len(rows), len(entries), 0, 0, 0) + b"".join(struct.pack("<4H", *e) for e in entries) + shades(rows)


def picture(layout, show, scale):
    """a part of the credits' own layout, on black"""
    lay = ui_lyt.apply_language(layout["layout"], "UsEn")
    for pane in lay["root"]["children"]: strip(pane, show)
    anims = layout["anims"]; states = [(anims["allrights"], 200)] if show == "TheEnd" else [(anims["titlelogoappear"], 150), (anims["titlelogowait"], 0)]
    canvas = ui_lyt.render(layout, fonts, states, lang=None, layout=lay); box = ui_img.bbox(canvas, 0.1)
    im = ui_img.shrink(canvas, box, min(scale, (W - 8) / (box[2] - box[0]), (H - 8) / (box[3] - box[1]))); out = bytearray(W * H * 3)
    for y in range(im.h):
        for x in range(im.w):
            p = ((y + (H - im.h) // 2) * W + x + (W - im.w) // 2) * 3; a = im.d[(y * im.w + x) * 4 + 3]
            out[p:p + 3] = bytes(int(min(max(im.d[(y * im.w + x) * 4 + k] * a, 0), 1) * 255) for k in range(3))
    return bytes(out)


def strip(pane, show):                  # leaves only the pane with that name, and those it hangs from
    has = lambda p: p["name"] == show or any(has(c) for c in p["children"])
    if pane["name"] != show:
        pane["children"] = [c for c in pane["children"] if has(c)]
        for c in pane["children"]: strip(c, show)


def photo(number):
    b = arc_get(ctx.arc("ObjectData/StaffRollTexture.arc"), "mstaffrolltexture%03d.bti" % number); w, h, at = struct.unpack_from(">HH", b, 2) + struct.unpack_from(">I", b, 28)
    t = ui_lyt.decode_texture(b[0], w, h, b[at:]); d = getattr(t, "rgba", t); out = bytearray(W * H * 3)
    k = max(w / W, h / H, 1)
    for y in range(int(h / k)):
        for x in range(int(w / k)):
            p = ((y + (H - int(h / k)) // 2) * W + x + (W - int(w / k)) // 2) * 3; q = (int(y * k) * w + int(x * k)) * 4; out[p:p + 3] = d[q:q + 3]
    return bytes(out)


def credits_words(times):
    rows = [[0.0] * W for _ in range(8)]; step = 15
    for line in text_of("StaffList000").split("\n"):
        if not line: rows += [[0.0] * W for _ in range(step + 2)]; continue
        parts = line.split("|"); places = {1: [128], 2: [70, 186], 3: [128, 44, 212]}[len(parts)]; room = {1: 250, 2: 114, 3: 82}[len(parts)]
        block = [[0.0] * W for _ in range(step)]
        for text, x in zip(parts, places):
            if text.strip(): draw(block, text.strip(), x, 0, min(0.5, room / width(text.strip())))
        rows += block
    while rows and not any(rows[-1]): rows.pop()
    entries = [(a, b - a, 0, 0) for a, b, _ in times]
    return struct.pack("<6H", 1, len(rows), len(entries), ROLL[0], ROLL[1], 0) + b"".join(struct.pack("<4H", *e) for e in entries) + shades(rows)


os.makedirs(OUT, exist_ok=True); film, words = (os.path.join(OUT, NAME + e) for e in (".flm", ".txt"))
if NAME == "Credits":
    title = ui_lyt.load_layout(ctx.arc("LayoutData/StaffRollTitle.arc"))
    stills = [picture(title, "TitleLogo", 0.5)]; times = [LOGO + (0,)]
    for start, end, *numbers in PHOTOS:
        for i, n in enumerate(numbers):
            each = (end - start) // len(numbers); times.append((start + i * each, start + (i + 1) * each, len(stills))); stills.append(photo(n))
    times.append(THE_END + (len(stills),)); stills.append(picture(title, "TheEnd", 0.42))
    source = os.path.join(OUT, "credits.tmp"); sound = os.path.join(DISC, "AudioRes/Stream/SMG_staffroll_strm.ast").encode()
    with open(source, "wb") as f:       # for tools/film.c
        f.write(b"STIL" + struct.pack("<3I", LENGTH, len(times), len(stills)) + sound.ljust(512, b"\0") + b"".join(struct.pack("<2I", a, n) for a, _, n in times) + b"".join(stills))
    open(words, "wb").write(credits_words(times)); quality = 30
else:
    source = os.path.join(DISC, "MovieData", NAME + ".thp"); quality = QUALITY; open(words, "wb").write(subtitles(NAME))
done = subprocess.run([ENCODER, source, film, str(quality), str(SOUND)])
if NAME == "Credits": os.remove(source)
sys.exit(done.returncode)
