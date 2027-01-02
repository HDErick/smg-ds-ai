"""The light of the original's buttons, for the file select (menu.py) and for the questions in the levels (tables.py)"""
import ui_lyt as L
from common import u16, u32


def doubled(d):
    """Names of the materials whose last step of mixing colours doubles the light, as on the buttons: the shared tool leaves such steps out"""
    at = d.index(b"mat1"); out = set()
    for k in range(u16(d, at + 8)):
        o = at + u32(d, at + 12 + 4 * k); bits = u32(d, o + 60); steps = bits >> 18 & 31
        size = lambda shift, wide, each: (bits >> shift & (1 << wide) - 1) * each
        q = o + 64 + size(0, 4, 4) + size(4, 4, 20) + size(8, 4, 4) + size(25, 1, 4) + size(27, 1, 4) + size(12, 1, 4) + size(13, 2, 20) + size(15, 3, 4)
        if steps and d[q + 16 * (steps - 1) + 6] >> 6 & 3 == 1: out.add(d[o:o + 20].split(b"\0")[0].decode("latin-1"))
    return out


def corner_colours(mat, colours, alpha, plain=L.ras_colors):
    return [[v * 2 for v in c[:3]] + c[3:] if mat and mat.get("double") else c for c in plain(mat, colours, alpha)]


L.ras_colors = corner_colours
