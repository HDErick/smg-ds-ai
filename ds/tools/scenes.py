"""The scenes inside the game, from the disc: where the camera and the two figures are in every tick, how long the parts last, what is
said in them and when the music changes (the original's DemoSheet tables, .canm and .bck files).
   python3 scenes.py <repository> <build/galaxies> <disc files>   reads scenes.json, writes gen/scenes_gen.h and gen/ui/talk_gen.h
scenes.json: figure and its clip (both in bosses.py), the original's name of the scene, Mario's clip (its name; ticks per pose; poses), the messages;
tables: the scene whose tables count, where another one has only its animations;
parts: [ticks, first tick of the loop or 0] for scenes without such tables, or where they say less than there is to see; music: [tick, track or null, ticks to fade] likewise;
camera: the model that brings the camera's path, if it is not the figure's; others: more figures of galaxies.json with their clips, {name: clip}, "name number" where there are more of a kind;
at: the figure stands still there, in the middle or at another place.
quiet: the music fades in the first so many ticks (the original does that in its code).
All figures stay in the middle of their own models, whose points could not go that far; their places are in the table instead."""
import functools, json, math, os, re, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__)); DS = os.path.dirname(HERE); ROOT = os.path.dirname(DS)
sys.path[:0] = [HERE, os.path.join(ROOT, "tools", "asset_construction")]
LENS = 1024                                                          # as gx_view() takes it: LENS / tan(half the horizontal field of view)


@functools.lru_cache(None)
def settings():
    with open(os.path.join(DS, "scenes.json"), encoding="utf-8") as f: return json.load(f)


@functools.lru_cache(None)
def figures():
    with open(os.path.join(DS, "galaxies.json"), encoding="utf-8") as f: return json.load(f)["figures"]


def clips():
    """The animations whose figures are kept in the middle"""
    return {s["sheet"] for s in settings().values()} | {"demokoopavs3wait"}


def mario_clips():
    """[name, animation, ticks per pose, poses] for galaxy.py"""
    return list({s["mario"][0]: [s["mario"][0], s["sheet"], *s["mario"][1:]] for s in settings().values() if "mario" in s}.values())


def joints(skeleton, clip, frame):
    import figures_j3d as J
    if clip not in skeleton.moves: skeleton.moves[clip] = J.BCK(skeleton.files[clip + ".bck"])
    b = skeleton.moves[clip]
    m = skeleton.model.world_matrices([b.sample(j, frame) if j < b.joint_count else (t.scale, t.rot, t.trans) for j, t in enumerate(skeleton.model.joints)])
    return [[m[min(j, len(m) - 1)][k][3] for k in range(3)] for j in (0, 1, 2)]


def still(skeleton, clip):
    known = skeleton.__dict__.setdefault("still_clips", {})
    if clip not in known: known[clip] = not any(abs(v) > 0.01 for t in range(0, 200, 20) for v in joints(skeleton, clip, t)[0])
    return known[clip]


def flies(skeleton, clip):
    """No ground in this scene: it goes far below its middle"""
    known = skeleton.__dict__.setdefault("flying_clips", {})
    if clip not in known: known[clip] = any(p[1] < -500 for t in range(0, 600, 20) for p in joints(skeleton, clip, t)[1:])
    return known[clip]


def place(skeleton, clip, frame, mario):
    """Where the figure is in that frame, seen from the middle of the scene; Mario's feet stay on the ground until he flies"""
    root, body, hip = joints(skeleton, clip, frame)
    if skeleton.name in ("Peach", "KoopaJr", "KoopaJrShip"): return tuple(body)          # they float
    if still(skeleton, clip):                                        # the root stays in the middle of the scene, only the body moves
        x, y, z = body if mario else hip; return x, y if flies(skeleton, clip) else max(0.0, y - (150 if mario else 300)), z
    return (root[0], root[1] + max(0.0, body[1] - root[1] - 150), root[2]) if mario else tuple(root)


def gone(files, clip, ticks):
    """The tick from which none of the figure is to be seen (.bva), or the end"""
    b = files.get(clip + ".bva")
    if not b: return ticks
    shapes, _, table, data = struct.unpack_from(">HHII", b, 32 + 12); at = ticks
    rows = [struct.unpack_from(">HH", b, 32 + table + 4 * k) for k in range(shapes)]
    while at and not any(b[32 + data + first + min(at - 1, n - 1)] for n, first in rows): at -= 1
    return at


def along(skeleton, clip, frames, step, mario):
    """The place in every tick, in a straight line from pose to pose as the figure itself moves"""
    at = [place(skeleton, clip, min(k * step, frames), mario) for k in range(frames // step + 2)]
    return [[a + (b - a) * (t % step) / step for a, b in zip(at[t // step], at[t // step + 1])] for t in range(frames)]


def sheet(dump, name):
    """The parts [(ticks, first tick of the loop)] and the music [(tick, name or None, ticks that the old one fades)]"""
    import ui_data as U
    files = {p.split("/")[-1].lower(): b for p, b in dump.arc("ObjectData/DemoSheet.arc").files}; rows = {k: U.bcsv(files["%s%s.bcsv" % (name, k)]) for k in ("time", "subpart", "sound")}
    starts, parts, tick = {}, [], 0
    for r in rows["time"]: starts[r.get("PartName")] = tick; tick += r.get("TotalStep")
    loops = {r.get("MainPartName"): r.get("MainPartStep") for r in rows["subpart"] if r.get("SubPartName").startswith("会話アニメループ")}
    parts = [(r.get("TotalStep"), loops.get(r.get("PartName"), 0)) for r in rows["time"]]
    for r in rows["subpart"]: starts[r.get("SubPartName")] = starts[r.get("MainPartName")] + r.get("MainPartStep")
    music = []
    for r in rows["sound"]:
        at, what, fades = starts[r.get("PartName")], r.get("Bgm"), r.get("BgmWipeoutFrame")
        if fades >= 0: music.append((at, None, fades))
        if what: music.append((at + max(fades, 0), re.sub(r"^\w*?BGM_|^STM_", "", what), 0))
    return parts, sorted(music, key=lambda m: m[0])


WIDE = ["ForestHomeZone_Kinopio002"]                              # texts of the game itself with lines that are too wide
TEXT_WIDE, TEXT_LINES = 484, 3                 # width in the original's units, and lines that the balloon has room for


def blank(talk, g): return g is None or talk.glyphs[g]["kind"] != 1 and not any(talk.glyphs[g]["pix"].d)


def fitted(pages, blank):
    """Pages of text with their lines broken anew, at the ends of words, where one is wider than the balloon; what no longer fits goes to one page more"""
    out = []
    for page in pages:
        if max(w for _, w in page) <= TEXT_WIDE: out.append(page); continue
        words = []                                     # (letters from 0 on, width, space after it)
        for line, end in page:
            word, start = [], 0.0
            for i, (g, x, colour, wait) in enumerate(line):
                if blank(g):
                    if word: words.append([word, x - start, (line[i + 1][1] if i + 1 < len(line) else end) - x])
                    word, start = [], line[i + 1][1] if i + 1 < len(line) else end; continue
                word.append((g, x - start, colour, wait))
            if word: words.append([word, end - start, None])
        space = next(s for _, _, s in words if s); lines, line, x = [], [], 0.0
        for word, wide, _ in words:
            if line and x + wide > TEXT_WIDE: lines.append((line, x - space)); line, x = [], 0.0
            line = line + [(g, x + at, colour, wait) for g, at, colour, wait in word]; x += wide + space
        lines.append((line, x - space)); n = -(-len(lines) // TEXT_LINES); each = -(-len(lines) // n)
        out += [lines[i:i + each] for i in range(0, len(lines), each)]
    return out


ROBOTS = ["BombTimeAttackZone_Caretaker%03d", "BombTimeAttack2Zone_Caretaker%03d"]              # what cleanup.c has said: 1 to 9 of each; "before" and "after" in tables.py follow this order


def talk_header(names, disc, out):
    """The game's own texts and, after them, what is said in the scenes. Returns the number of the first"""
    import ui_headers, ui_headers_talk as T, ui_lyt
    made = os.path.join(ROOT, "build", "constructed"); ui_lyt.open_lib(os.path.join(made, ".bin"))

    class Talk(T.Talk):
        def npc_list(self): self.npcs = []
        def flows(self): self.msg_ids = list(names); self.msg_index = {n: i for i, n in enumerate(names)}; self.nodes = []
        def output(self): return self
        def layout_pages(self, m, number=None): return fitted(super().layout_pages(m, 30 if m.name.startswith("BombTimeAttack") else number), lambda g: blank(self, g))
    scenes, names = len(names), list(names) + WIDE
    talk = Talk(ui_headers.Ctx(disc, made, {})).run()
    with open(os.path.join(made, "src", "ui", "talk_gen.h"), encoding="utf-8") as f: text = f.read()

    def table(name, rows, size=None):
        """Adds rows to a table and returns how many it had"""
        nonlocal text
        m = re.search(r"static const \w+ %s\[(\d*)\] = \{\n(.*?)\n\};" % name, text, re.S); body = m.group(2).rstrip()
        had = int(m.group(1)) if m.group(1) else len(re.findall(r"\{", body)); size = "" if not m.group(1) else str(had + size)
        text = text[:m.start()] + m.group(0).split("[")[0] + "[%s] = {\n" % size + body + ("" if body.endswith(",") else ",") + "\n" + "\n".join(rows) + "\n};" + text[m.end():]; return had
    def numbers(name): return [[int(v) for v in re.findall(r"-?\d+", r)] for r in re.search(r"static const \w+ %s\[\d*\] = \{\n(.*?)\n\};" % name, text, re.S).group(1).split("\n")]
    own_chars, own_pages, own_messages = numbers("talk_chars"), numbers("talk_pages"), numbers("talk_messages")
    start = talk.talk_pages[talk.talk_messages[scenes]["first_page"]][0]           # from here on: texts that the game has already, which keep their letters and only move them
    glyphs, data, where = [], [], re.search(r"talk_glyph_data\[(\d+)\]", text); at = int(where.group(1))
    if any(talk.glyphs[c[0]]["kind"] == 1 for c in talk.talk_chars[:start]): sys.exit("a scene's text has a picture in it")
    for g in talk.glyphs[:max(c[0] for c in talk.talk_chars[:start]) + 1]:
        pix = g["pix"]; glyphs.append("    { %d, %d, %d, %d, 0, 0, 0, %d }," % (pix.w, pix.h, g["ox"], g["oy"], at + len(data))); data += [int(v) for v in pix.d]
    first = table("talk_glyphs", glyphs); table("talk_glyph_data", ["    " + ",".join(map(str, data)) + ","], len(data))
    palette = [int(v, 16) for v in re.search(r"talk_palette\[16\] = \{(.*?)\}", text).group(1).split(",")]; ink = {0: 2}
    for k in {c[3] for c in talk.talk_chars[:start]} - {0}:              # the colour of a word: one that the game's own texts use too
        word = T.Palette([tuple(a * b for a, b in zip(T.TAG_COLOURS[k], T.TEXT_GREY))]).words(); ink[k] = palette.index(next(w for w in word if w))
    rows = ["    { %d, %d, %d, %d, %d }," % (first + g, x, y, ink[c], wait) for g, x, y, c, wait in talk.talk_chars[:start]]; place = {}
    for k, name in enumerate(WIDE):
        t = talk.talk_messages[scenes + k]; old = [[c[0] for line, _ in page for c in line if c[0] is not None] for page in T.Talk.layout_pages(talk, talk.md.get(name))]
        found = [i for i, (a, n) in enumerate(r[:2] for r in own_messages) if [r[1] for r in own_pages[a:a + n]] == [len(p) for p in old]]        # by how many letters its pages have
        if len(found) != 1: sys.exit("%s is not in the game's list of texts" % name)
        place[name] = found[0]; letters = own_chars[own_pages[own_messages[found[0]][0]][0]:]
        letters = [r for r, g in zip(letters, (g for page in old for g in page)) if not blank(talk, g)]
        moved = [talk.talk_chars[i] for a, n in talk.talk_pages[t["first_page"]:t["first_page"] + t["pages"]] for i in range(a, a + n)]
        if len(moved) != len(letters): sys.exit("%s has lost letters" % name)
        rows += ["    { %d, %d, %d, %d, %d }," % (r[0], x, y, *r[3:5]) for r, (_, x, y, _, _) in zip(letters, moved)]
    chars = table("talk_chars", rows)
    pages = table("talk_pages", ["    { %d, %d, 0 }," % (chars + a, n) for a, n in talk.talk_pages])
    messages = table("talk_messages", ["    { %d, %d, %d, %d, TALK_IMG_EVENT_BALLOON, -1, 0, 0, 0, 0 }," % (pages + t["first_page"], t["pages"], t["talk_type"], t["balloon"]) for t in talk.talk_messages[:scenes]])
    body = re.search(r"static const \w+ talk_messages\[\d*\] = \{\n(.*?)\n\};", text, re.S); lines = body.group(1).split("\n")
    for k, name in enumerate(WIDE):
        t = talk.talk_messages[scenes + k]; lines[place[name]] = re.sub(r"\{ *\d+, *\d+", "{ %d, %d" % (pages + t["first_page"], t["pages"]), lines[place[name]], count=1)
    text = text[:body.start(1)] + "\n".join(lines) + text[body.end(1):]
    text = re.sub(r"#define TALK_MESSAGE_COUNT \d+", "#define TALK_MESSAGE_COUNT %d" % (messages + scenes), text)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f: f.write(text)
    return messages


def main():
    import bosses as B
    from actor_headers_lib import CameraAnim
    from common import Dump
    gen, disc = os.path.join(sys.argv[2], "gen"), sys.argv[3]; dump = Dump(disc); mario = B.Skeleton(dump, "Mario", moves="MarioAnime"); models = {}
    frames, parts, music, scenes, said, others, tracks = [], [], [], [], [], [], []
    fx = lambda v: "{%d, %d, %d}" % tuple(round(16 * x) for x in (-v[0], v[2], v[1]))                      # the game's axes
    def model(name): return models.setdefault(name, B.Skeleton(dump, name))
    for name, s in settings().items():
        him, sheet_name = model(B.BOSSES[s["figure"]]["model"]), s["sheet"]; step = next(c[2] for c in B.BOSSES[s["figure"]]["clips"] if c[0] == s["clip"])
        if "parts" in s: p, m = s["parts"], [tuple(e) for e in s.get("music", [])]
        else: p, m = sheet(dump, s.get("tables", sheet_name)); m = m or [(0, None, s["quiet"])] * ("quiet" in s)
        ticks = sum(n for n, _ in p); camera = CameraAnim(model(s["camera"]).files[sheet_name + ".canm"] if "camera" in s else him.files[sheet_name + ".canm"]) if not s.get("idle") else None
        he = [s["at"]] * ticks if "at" in s else along(him, sheet_name, ticks, step, False); she = along(mario, sheet_name, ticks, s["mario"][1], True) if "mario" in s else [(0, 0, 0)] * ticks; talks = 0
        more = len(others)
        for who, clip in s.get("others", {}).items():
            what = who.split()[0]; figure = figures()[what]
            if "clips" in figure: moves = next((c for c in figure["clips"] if c[0] == clip)); source, every, anim = moves[1], moves[2], "ANIM_%s_%s" % (what.upper(), clip.upper())
            else: source, every, anim = clip, 4, "-1"
            n = ticks // every + 2; body = model(figure["model"])
            others.append("{figure_%s, %s, %d, %d, %d}" % (what, anim, len(tracks), n, every)); tracks += ["    %s," % fx(place(body, source, min(k * every, ticks), False)) for k in range(n)]
        scenes.append("{%d, %d, %d, %d, %d, %d, %d, ANIM_%s_%s, %s, %d, %d}," % (len(frames), ticks, s.get("gone", gone(him.files, sheet_name, ticks)), len(parts), len(p), len(music), len(m), s["figure"].upper(), s["clip"].upper(),
                      "ANIM_MARIOSCENE_" + s["mario"][0].upper() if "mario" in s else "-1", more, len(others) - more))
        for t in range(ticks if camera else 0):
            v = camera.sample(t); lens = LENS / (math.tan(math.radians(v[7]) / 2) * 4 / 3)
            frames.append("    {%s, %s, %d, %d, {%s, %s}}," % (fx(v[:3]), fx(v[3:6]), round(16384 * math.sin(math.radians(v[6]))), round(lens), fx(he[t]), fx(she[t])))
        for n, loop in p: parts.append("{%d, %d, %s}" % (n, loop, "SCENE_SAYS + %d" % (len(said) + talks) if loop else "-1")); talks += loop > 0
        said += [s["messages"] % k for k in range(talks)]; music += ["{%d, %s, %d}" % (t, "MUSIC_" + w if w else "-1", fades) for t, w, fades in m]
        print("%s: %d ticks, figure gone at %d, parts %s, music %s, %d others" % (name, ticks, gone(him.files, sheet_name, ticks), p, m, len(others) - more))
    robot = len(said); said += [t % k for t in ROBOTS for k in range(1, 10)]
    first = talk_header(said, disc, os.path.join(gen, "ui", "talk_gen.h"))
    with open(os.path.join(gen, "scenes_gen.h"), "w", newline="\n") as f:
        f.write("""// Made by tools/scenes.py from scenes.json
typedef struct { int32_t eye[3], watch[3]; int16_t roll, lens; int32_t who[2][3]; } SceneFrame;       // 1/16 units from the middle of the scene; who: the figure, Mario
typedef struct { uint16_t ticks, loop; int16_t says; } ScenePart;                                   // loop: tick from which they go on moving until the text is read
typedef struct { uint16_t tick; int16_t track; uint16_t fades; } SceneMusic;                         // track: -1 = the old one stops
typedef struct { const uint8_t* model; int16_t anim; uint16_t first, count, every; } SceneOther;       // anim: -1 = it has none; its place in every so many ticks
typedef struct { uint16_t first, ticks, gone; uint8_t part, parts, music, musics; int16_t anim, mario; uint8_t other, others; } Scene;      // mario: -1 = he stays where he is
#define SCENE_SAYS %d
#define ROBOT_SAYS (SCENE_SAYS + %d)
static const SceneFrame scene_frames[] = {
%s
};
static const ScenePart scene_parts[] = {%s};
static const SceneMusic scene_music[] = {%s};
static const int32_t scene_tracks[][3] = {
%s
};
static const SceneOther scene_others[] = {%s};
static const Scene scenes[] = {
    %s
};
enum { %s };
""" % (first, robot, "\n".join(frames), ", ".join(parts), ", ".join(music), "\n".join(tracks), ", ".join(others), "\n    ".join(scenes), ", ".join("SCENE_" + n.upper() for n in settings())))


if __name__ == "__main__": main()
