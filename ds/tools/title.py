"""Makes the title logo from the original layout on the disc: sprites of 32x32 pixels, 16 colours each, 16 palettes in all.
usage: title.py <smg-gba folder> <output folder>
Writes title.bin (number of sprites; x, y, palette of each; the palettes; the pixels) and title.s, which puts it into the cartridge window."""
import os, struct, sys

GBA, OUT = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(GBA, "tools/asset_construction"))
import ui_img, ui_lyt
from common import Dump

SIZE, PALETTES = 32, 16
LOGO = 0.43, 128, 16                  # size, middle and top on the 256x192 screen
RIGHTS = 0.56, 128, 172               # the line with the year


def picture(layout, scale, hidden):
    """rows of (r, g, b) or None for what is see-through"""
    lay = ui_lyt.apply_language(layout["layout"], "UsEn")
    for pane in list(ui_lyt.iter_panes(lay["root"])): pane["children"] = [c for c in pane["children"] if c["name"] not in hidden]
    states = [(layout["anims"][a], max(layout["anims"][a]["frame_size"] - 1, 0)) for a in ("appear", "wait")]
    canvas = ui_lyt.render(layout, FONTS, states, lang=None, layout=lay)
    im = ui_img.shrink(canvas, ui_img.bbox(canvas, 0.3), scale); d = im.d
    return [[tuple(min(max(d[(y * im.w + x) * 4 + k], 0), 1) * 31 for k in range(3)) if d[(y * im.w + x) * 4 + 3] > 0.5 else None
             for x in range(im.w)] for y in range(im.h)]


def apart(a, b): return 3 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 2 * (a[2] - b[2]) ** 2


def choose(pixels, n):
    """n colours for the pixels: split where they differ most, then moved to the middle of what they stand for"""
    boxes = [pixels]
    while len(boxes) < n:
        spread = lambda b, k: max(p[k] for p in b) - min(p[k] for p in b)
        i, k = max(((i, k) for i in range(len(boxes)) for k in range(3)), key=lambda t: spread(boxes[t[0]], t[1]) * len(boxes[t[0]]) ** 0.4)
        b = sorted(boxes[i], key=lambda p: p[k])
        if spread(b, k) == 0: break
        boxes[i:i + 1] = [b[:len(b) // 2], b[len(b) // 2:]]
    colours = [tuple(sum(p[k] for p in b) / len(b) for k in range(3)) for b in boxes]
    for _ in range(4):
        near = [[] for _ in colours]
        for p in pixels: near[min(range(len(colours)), key=lambda i: apart(p, colours[i]))].append(p)
        colours = [tuple(sum(p[k] for p in b) / len(b) for k in range(3)) if b else c for b, c in zip(near, colours)]
    return [tuple(round(v) for v in c) for c in colours]


ui_lyt.open_lib(os.path.join(GBA, "build/constructed/.bin"))
dump = Dump(os.path.join(GBA, "build/orig/files"))
layout = ui_lyt.load_layout(dump.arc("LayoutData/TitleLogo.arc"))
FONTS = ui_lyt.load_fonts(dump.arc("LayoutData/Font.arc"))
sprites = []                              # x, y, rows
for (scale, middle, top), hidden in ((LOGO, ["PicNintendo"]), (RIGHTS, ["PicLogoGalaxy", "PicLogoShine", "PicBloomA", "PicBloomB", "PicTM"])):
    rows = picture(layout, scale, hidden); left = middle - len(rows[0]) // 2
    for y in range(0, len(rows), SIZE):
        for x in range(0, len(rows[0]), SIZE):
            part = [(row[x:x + SIZE] + [None] * SIZE)[:SIZE] for row in rows[y:y + SIZE]]
            part += [[None] * SIZE] * (SIZE - len(part))
            if any(p for row in part for p in row): sprites.append((left + x, top + y, part))
if len(sprites) > 32: sys.exit("title.py: %d sprites, but there is room for 32" % len(sprites))


def share(pixels):                        # how much of it has which colour, roughly
    out = {}
    for p in pixels: k = tuple(int(v) >> 3 for v in p); out[k] = out.get(k, 0) + 1 / len(pixels)
    return out


groups = [([i], [p for row in s[2] for p in row if p]) for i, s in enumerate(sprites)]
while len(groups) > PALETTES:             # those with the most similar colours share a palette
    shares = [share(g[1]) for g in groups]
    alike = lambda a, b: sum(abs(shares[a].get(k, 0) - shares[b].get(k, 0)) for k in set(shares[a]) | set(shares[b])) * min(len(groups[a][1]), len(groups[b][1]))
    a, b = min(((a, b) for b in range(len(groups)) for a in range(b)), key=lambda t: alike(*t))
    groups[a] = groups[a][0] + groups[b][0], groups[a][1] + groups[b][1]; del groups[b]
palettes = [choose(g[1], 15) for g in groups]
which = {i: n for n, g in enumerate(groups) for i in g[0]}
head = struct.pack("<I", len(sprites)); pixels = b""
for i, (x, y, rows) in enumerate(sprites):
    head += struct.pack("<hBB", x, y, which[i]); colours = palettes[which[i]]
    index = [[1 + min(range(len(colours)), key=lambda c: apart(p, colours[c])) if p else 0 for p in row] for row in rows]
    for ty in range(0, SIZE, 8):
        for tx in range(0, SIZE, 8):
            for r in index[ty:ty + 8]: pixels += bytes(r[tx + k] | r[tx + k + 1] << 4 for k in range(0, 8, 2))
for p in palettes + [[]] * (PALETTES - len(palettes)):
    p = [(0, 0, 0)] + p; p += [(0, 0, 0)] * (16 - len(p))
    head += struct.pack("<16H", *(r | g << 5 | b << 10 for r, g, b in p))
open(os.path.join(OUT, "title.bin"), "wb").write(head + pixels)
open(os.path.join(OUT, "title.s"), "w").write('    .section .rodata.assets.title, "a"\n    .balign 4\n    .global title_logo\ntitle_logo:\n    .incbin "title.bin"\n')
print("title: %d sprites, %d palettes" % (len(sprites), len(palettes)))
