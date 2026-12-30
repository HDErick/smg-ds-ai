"""One picture for a whole model, painted from straight above as the console draws it: for plates on the ground, whose layers of
glass, metal and lava are more than the DS can lay over each other. Used by objects.py for the figures with "above" in galaxies.json."""
import math, os, struct
import hires as H
import menu

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "build", "sky")
TILT = math.cos(math.radians(32)), math.sin(math.radians(32))      # what mirrors its surroundings is seen at an angle in the game
CORNER, HIGH = 19 * 4, 20000            # bytes of a corner in menu.scene's list; how far up the eye is


def painted(name, leave, reach, size, scratch):
    """size x size of (r, g, b, 255); it covers -reach to reach. leave: materials that are not drawn"""
    materials = sorted({m for m, _, _ in H.J.Model(menu.model_of(name)).shapes}); data, info, what = menu.scene(name, tuple(m for m in materials if m not in leave)); data = bytearray(data)
    pictures, count = struct.unpack_from("<4i", data)[0::3]; at = 16
    for _ in range(pictures): w, h = struct.unpack_from("<2i", data, at); at += 16 + 4 * w * h
    for m in range(len(info)):
        for stage in range(struct.unpack_from("<i", data, at + 4)[0]):
            q = at + 212 + 120 * stage
            if struct.unpack_from("<i", data, q + 16)[0] >= 8: struct.pack_into("<3i", data, q, 15, 15, 15); struct.pack_into("<2i", data, q + 16, 0, 0)      # adds a flash as long as something is compared: only while it moves
        at += 212 + 120 * 8
    at = len(data) - CORNER * count
    for m, tris in what:
        shine = [k for k, (g, _) in enumerate(info[m]["coords"]) if g[1] == 1]                     # a picture of the surroundings: laid by the direction of the surface
        normal = {}; place = lambda c: tuple(round(x, 1) for x in c[:3])
        for t in tris if shine else ():
            a, b, c = (p[:3] for p in t); n = H.cross(H.sub(b, a), H.sub(c, a)); n = [-x for x in n] if n[1] < 0 else n
            for p in t: s = normal.setdefault(place(p), [0.0] * 3); s[:] = [x + y for x, y in zip(s, n)]
        for t in tris:
            for p in t:
                if shine:
                    n = H.unit(normal[place(p)]); n = n[0], 0.0, TILT[0] * n[2] - TILT[1] * n[1]
                    for k in shine: struct.pack_into("<3f", data, at + 28 + 12 * k, 0.5 + 0.5 * n[0], 0.5 + 0.5 * n[2], 1.0)
                struct.pack_into("<3f", data, at, p[0], p[1] - HIGH, p[2]); at += CORNER
    matrix = menu.view(((1, 0, 0), (0, 0, -1), (0, 1, 0)), size / 2 * HIGH / reach, size, size)
    px = menu.paint(TOOL, scratch, bytes(data), [(matrix, size, size, 3)])[0]; px = [tuple(px[3 * i:3 * i + 3]) for i in range(size * size)]
    empty = {i for i, p in enumerate(px) if max(p) <= 0.0}                                        # what is beside the model takes the colour of its rim
    while empty and len(empty) < len(px):
        new = {}
        for i in empty:
            near = [px[j] for j in ((i - 1) if i % size else -1, (i + 1) if (i + 1) % size else -1, i - size, i + size) if 0 <= j < len(px) and j not in empty]
            if near: new[i] = tuple(sum(p[k] for p in near) / len(near) for k in range(3))
        for i, p in new.items(): px[i] = p
        empty -= set(new)
    return [(*(min(255, max(0, round(255 * v))) for v in p), 255) for p in px]
