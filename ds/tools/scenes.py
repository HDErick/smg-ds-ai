"""The scenes inside the game, from the disc: where the camera and the two figures are in every tick, how long the parts last, what is
said in them and when the music changes (the original's DemoSheet tables, .canm and .bck files).
   python3 scenes.py <repository> <build/galaxies> <disc files>   reads scenes.json, writes gen/scenes_gen.h and gen/ui/talk_gen.h
scenes.json: figure and its clip (both in bosses.py), the original's name of the scene, Mario's clip (its name; ticks per pose; poses), the messages.
Both figures stay in the middle of their own models, whose points could not go that far; their places are in the table instead."""
import functools, json, math, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__)); DS = os.path.dirname(HERE); ROOT = os.path.dirname(DS)
sys.path[:0] = [HERE, os.path.join(ROOT, "tools", "asset_construction")]
LENS = 1024                                                          # as gx_view() takes it: LENS / tan(half the horizontal field of view)


@functools.lru_cache(None)
def settings():
    with open(os.path.join(DS, "scenes.json"), encoding="utf-8") as f: return json.load(f)


def clips():
    """The animations whose figures are kept in the middle"""
    return {s["sheet"] for s in settings().values()}


def mario_clips():
    """[name, animation, ticks per pose, poses] for galaxy.py"""
    return [[s["mario"][0], s["sheet"], *s["mario"][1:]] for s in settings().values()]


def joints(skeleton, clip, frame):
    import figures_j3d as J
    if clip not in skeleton.moves: skeleton.moves[clip] = J.BCK(skeleton.files[clip + ".bck"])
    b = skeleton.moves[clip]
    m = skeleton.model.world_matrices([b.sample(j, frame) if j < b.joint_count else (t.scale, t.rot, t.trans) for j, t in enumerate(skeleton.model.joints)])
    return [[m[j][k][3] for k in range(3)] for j in (0, 1)]


def place(skeleton, clip, frame, mario):
    """Where the figure is in that frame, seen from the middle of the scene; Mario's feet stay on the ground until he flies"""
    root, body = joints(skeleton, clip, frame)
    return (root[0], root[1] + max(0.0, body[1] - root[1] - 150), root[2]) if mario else tuple(root)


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
        if what: music.append((at + max(fades, 0), re.sub(r"^\w+?BGM_|^STM_", "", what), 0))
    return parts, sorted(music, key=lambda m: m[0])


def talk_header(names, disc, out):
    """The game's own texts and, after them, what is said in the scenes. Returns the number of the first"""
    import ui_headers, ui_headers_talk as T, ui_lyt
    made = os.path.join(ROOT, "build", "constructed"); ui_lyt.open_lib(os.path.join(made, ".bin"))

    class Talk(T.Talk):
        def npc_list(self): self.npcs = []
        def flows(self): self.msg_ids = list(names); self.msg_index = {n: i for i, n in enumerate(names)}; self.nodes = []
        def output(self): return self
    talk = Talk(ui_headers.Ctx(disc, made, {})).run()
    with open(os.path.join(made, "src", "ui", "talk_gen.h"), encoding="utf-8") as f: text = f.read()

    def table(name, rows, size=None):
        """Adds rows to a table and returns how many it had"""
        nonlocal text
        m = re.search(r"static const \w+ %s\[(\d*)\] = \{\n(.*?)\n\};" % name, text, re.S); body = m.group(2).rstrip()
        had = int(m.group(1)) if m.group(1) else len(re.findall(r"\{", body)); size = "" if not m.group(1) else str(had + size)
        text = text[:m.start()] + m.group(0).split("[")[0] + "[%s] = {\n" % size + body + ("" if body.endswith(",") else ",") + "\n" + "\n".join(rows) + "\n};" + text[m.end():]; return had
    glyphs, data, where = [], [], re.search(r"talk_glyph_data\[(\d+)\]", text); at = int(where.group(1))
    for g in talk.glyphs:
        if g["kind"] == 1: sys.exit("a scene's text has a picture in it")
        pix = g["pix"]; glyphs.append("    { %d, %d, %d, %d, 0, 0, 0, %d }," % (pix.w, pix.h, g["ox"], g["oy"], at + len(data))); data += [int(v) for v in pix.d]
    first = table("talk_glyphs", glyphs); table("talk_glyph_data", ["    " + ",".join(map(str, data)) + ","], len(data))
    palette = [int(v, 16) for v in re.search(r"talk_palette\[16\] = \{(.*?)\}", text).group(1).split(",")]; ink = {0: 2}
    for k in {c[3] for c in talk.talk_chars} - {0}:                      # the colour of a word: one that the game's own texts use too
        word = T.Palette([tuple(a * b for a, b in zip(T.TAG_COLOURS[k], T.TEXT_GREY))]).words(); ink[k] = palette.index(next(w for w in word if w))
    chars = table("talk_chars", ["    { %d, %d, %d, %d, %d }," % (first + g, x, y, ink[c], wait) for g, x, y, c, wait in talk.talk_chars])
    pages = table("talk_pages", ["    { %d, %d, 0 }," % (chars + a, n) for a, n in talk.talk_pages])
    messages = table("talk_messages", ["    { %d, %d, %d, %d, TALK_IMG_EVENT_BALLOON, -1, 0, 0, 0, 0 }," % (pages + t["first_page"], t["pages"], t["talk_type"], t["balloon"]) for t in talk.talk_messages])
    text = re.sub(r"#define TALK_MESSAGE_COUNT \d+", "#define TALK_MESSAGE_COUNT %d" % (messages + len(names)), text)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f: f.write(text)
    return messages


def main():
    import bosses as B
    from actor_headers_lib import CameraAnim
    from common import Dump
    gen, disc = os.path.join(sys.argv[2], "gen"), sys.argv[3]; dump = Dump(disc); mario = B.Skeleton(dump, "Mario", moves="MarioAnime")
    frames, parts, music, scenes, said = [], [], [], [], []
    fx = lambda v: "{%d, %d, %d}" % tuple(round(16 * x) for x in (-v[0], v[2], v[1]))                      # the game's axes
    for name, s in settings().items():
        him = B.Skeleton(dump, B.BOSSES[s["figure"]]["model"]); step = next(c[2] for c in B.BOSSES[s["figure"]]["clips"] if c[0] == s["clip"])
        p, m = sheet(dump, s["sheet"]); ticks = sum(n for n, _ in p); camera = CameraAnim(him.files[s["sheet"] + ".canm"])
        he, she = along(him, s["sheet"], ticks, step, False), along(mario, s["sheet"], ticks, s["mario"][1], True); talks = 0
        scenes.append("{%d, %d, %d, %d, %d, %d, ANIM_%s_%s, ANIM_MARIOSCENE_%s}," % (len(frames), ticks, len(parts), len(p), len(music), len(m), s["figure"].upper(), s["clip"].upper(), s["mario"][0].upper()))
        for t in range(ticks):
            v = camera.sample(t); lens = LENS / (math.tan(math.radians(v[7]) / 2) * 4 / 3)
            frames.append("    {%s, %s, %d, %d, {%s, %s}}," % (fx(v[:3]), fx(v[3:6]), round(16384 * math.sin(math.radians(v[6]))), round(lens), fx(he[t]), fx(she[t])))
        for n, loop in p: parts.append("{%d, %d, %s}" % (n, loop, "SCENE_SAYS + %d" % (len(said) + talks) if loop else "-1")); talks += loop > 0
        said += [s["messages"] % k for k in range(talks)]; music += ["{%d, %s, %d}" % (t, "MUSIC_" + w if w else "-1", fades) for t, w, fades in m]
        print("%s: %d ticks, parts %s, music %s" % (name, ticks, p, m))
    first = talk_header(said, disc, os.path.join(gen, "ui", "talk_gen.h"))
    with open(os.path.join(gen, "scenes_gen.h"), "w", newline="\n") as f:
        f.write("""// Made by tools/scenes.py from scenes.json
typedef struct { int32_t eye[3], watch[3]; int16_t roll, lens; int32_t who[2][3]; } SceneFrame;       // 1/16 units from the middle of the scene; who: the figure, Mario
typedef struct { uint16_t ticks, loop; int16_t says; } ScenePart;                                   // loop: tick from which they go on moving until the text is read
typedef struct { uint16_t tick; int16_t track; uint16_t fades; } SceneMusic;                         // track: -1 = the old one stops
typedef struct { uint16_t first, ticks; uint8_t part, parts, music, musics; int16_t anim, mario; } Scene;
#define SCENE_SAYS %d
static const SceneFrame scene_frames[] = {
%s
};
static const ScenePart scene_parts[] = {%s};
static const SceneMusic scene_music[] = {%s};
static const Scene scenes[] = {
    %s
};
enum { %s };
""" % (first, "\n".join(frames), ", ".join(parts), ", ".join(music), "\n    ".join(scenes), ", ".join("SCENE_" + n.upper() for n in settings())))


if __name__ == "__main__": main()
