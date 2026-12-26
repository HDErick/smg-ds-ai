"""Lists the levels made by galaxy.py in the game's tables: their data and names, the pictures of those names, the opening
flights, and the new objects. The GBA build's own tables are copied and get longer.
usage: tables.py <project folder> <build folder> <symbols of the GBA build> [disc folder]     writes <build folder>/gen/"""
import os, re, struct, sys

ROOT, OUT = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(ROOT, "tools", "asset_construction"))
import ui_lyt                                                                                # noqa: E402
from common import Dump                                                                      # noqa: E402
from galaxy import ORIG, settings                                                            # noqa: E402
from stages_galaxy import Galaxy                                                             # noqa: E402
from ui_art import SHAPES, UI, ArtList, index_px, name_plate, only, pieces_loose, pieces_strict, tiles_of, unit_cols   # noqa: E402
from ui_data import Context                                                                  # noqa: E402
from ui_headers_anim import CameraAnim, arc_find_name, cam_samples                           # noqa: E402

DISC = sys.argv[4] if len(sys.argv) > 4 else os.path.join(ROOT, ORIG)
MADE, GEN = os.path.join(ROOT, "build", "constructed", "src"), os.path.join(OUT, "gen")
KINDS = {None: "NORMAL", "": "NORMAL", "Red": "COMET_RED", "Dark": "COMET_DARK", "Ghost": "COMET_GHOST", "Quick": "COMET_QUICK",
         "Purple": "COMET_PURPLE", "Black": "COMET_PURPLE"}
MOST_MISSIONS = 6                                # GalaxyInfo has room for these


def read(path):
    with open(path) as f: return f.read()


def write(path, data):
    path = os.path.join(GEN, path); os.makedirs(os.path.dirname(path), exist_ok=True); data = data if isinstance(data, bytes) else data.encode()
    if os.path.exists(path) and open(path, "rb").read() == data: return
    with open(path, "wb") as f: f.write(data)


def macro(text, name):
    m = re.search(r"^#define %s (.*)$" % name, text, re.M); return m.group(1).strip() if m else None


def before(text, table, rows):
    """Adds rows at the end of a C table (or of an enum, whose last name then stays last)"""
    i = text.index(table); i = text.index("\n}", i) + 1
    return text[:i] + rows + text[i:]


class TextBank:
    """Tiles of the texts in the form ui_text_copy_tiles reads: magic, number of references, number of tiles, references, tiles"""
    def __init__(self, rom, at):
        self.magic, refs, tiles = struct.unpack_from("<3I", rom, at); start = at + (12 + refs * 2 + 3 & ~3)
        self.refs = list(struct.unpack_from("<%dH" % refs, rom, at + 12)); self.tiles = [rom[start + 32 * i:start + 32 * i + 32] for i in range(tiles)]
        self.known = {t: i for i, t in enumerate(self.tiles)}

    def add(self, data):
        for i in range(0, len(data), 32):
            t = bytes(data[i:i + 32])
            if t not in self.known: self.known[t] = len(self.tiles); self.tiles.append(t)
            self.refs.append(self.known[t])

    def data(self):
        head = struct.pack("<3I", self.magic, len(self.refs), len(self.tiles)) + struct.pack("<%dH" % len(self.refs), *self.refs)
        return head.ljust(len(head) + 3 & ~3, b"\0") + b"".join(self.tiles)


def without_boxes(text):
    """The GBA build's pictures of the race (3, 2, 1, GO!, lost) end with a box of plain colour. Their last pieces hold only that"""
    for name, pieces, kept in (("RACE3", 6, 4), ("RACE2", 6, 4), ("RACE1", 6, 4), ("RACEGO", 6, 4), ("RACELOSE", 12, 6)):
        text, n = re.subn(r"(\[HUD_ART_%s\] = \{ \d+, )%d," % (name, pieces), r"\g<1>%d," % kept, text)
        if n != 1: sys.exit("HUD_ART_%s has changed" % name)
    return text


def bank_colours(palette, bank): return unit_cols([tuple((c >> k & 31) * 255 / 31 for k in (0, 5, 10)) for c in palette[bank * 16 + 1:bank * 16 + 16]])


class Pictures:
    """New texts next to one of the GBA build's lists of them, in the colours of a text that is already there"""
    def __init__(self, header, prefix, struct_name, rom, sym, text, palette, split, relative):
        self.header, self.prefix, self.row, self.split, self.relative = header, prefix, struct_name, split, relative
        self.bank, self.palette = TextBank(rom, sym[text]), struct.unpack_from("<256H", rom, sym[palette]); self.names, self.pieces, self.arts = [], [], []
        i = header.index("static const %sPiece " % prefix); self.first = header[i:header.index("\n};", i)].count("\n    {")

    def fields(self, name): return [int(v) for v in re.search(r"\[%s\] = \{ (.*?) \}" % re.escape(name), self.header).group(1).split(",")]

    def add(self, name, art, like):
        """like: the numbers of an existing text; the new one gets its bank and slot"""
        idx = index_px(art, bank_colours(self.palette, like[2])); start, first = len(self.bank.refs), self.first + len(self.pieces)
        for x, y, w, h in self.split(art.w, art.h):
            shape, size = SHAPES[w, h]; tile = len(self.bank.refs) - (start if self.relative else 0)
            self.pieces.append("    { %d, %d, 0, %d, %d },\n" % (tile, shape << 2 | size, x, y)); self.bank.add(tiles_of(idx, art.w, art.h, x, y, w, h))
        count = len(self.bank.refs) - start; self.names.append("    %s,\n" % name)
        self.arts.append("    [%s] = { %d, %d, %d, %d, %d, %d, %d, %d },\n" % (name, first, len(self.pieces) + self.first - first, like[2], like[3], art.w, art.h, count, start * 32))
        return count

    def text(self):
        t, count = self.header, self.prefix.upper() + "_ART_COUNT"
        t = t.replace("    %s\n" % count, "".join(self.names) + "    %s\n" % count, 1)
        t = before(t, "static const %sPiece " % self.prefix, "".join(self.pieces)); return before(t, "static const %sArt " % self.prefix, "".join(self.arts))


def figure(folder, path, name):
    """A model as the game wants it: with the addresses of its pictures (tools/assets/textures.py does this for the GBA build)"""
    with open(os.path.join(folder, name + ".bin"), "rb") as f: data = f.read()
    count, at = struct.unpack_from("<H", data, 4)[0], struct.unpack_from("<I", data, 24)[0]
    if at + 2048 * count != len(data): sys.exit(name + " does not end with its pictures")
    words = "".join("    .word %s_pictures + %d, %s_pictures + %d\n" % (name, 2048 * i, name, 2048 * i + 1024) for i in range(count))
    file = '    .incbin "%s/%s.bin", ' % (path, name)
    return "    .global %s\n    .balign 4\n%s:\n%s0, %d\n%s%s_pictures:\n%s%d\n" % (name, name, file, at, words, name, file, at)


def main():
    ui_lyt.open_lib(os.path.join(ROOT, "build", "constructed", ".bin")); choice = settings(); sym = {p[2]: int(p[0], 16) - 0x8000000 for p in map(str.split, open(sys.argv[3])) if len(p) == 3}
    with open(os.path.join(ROOT, "build", "galaxy.gba"), "rb") as f: rom = f.read()
    main_header = read(os.path.join(ROOT, "build", "assets", "assets_gen.h")); ui = UI(Context(DISC)); arts = ArtList(ui); dump = Dump(DISC)
    hud = Pictures(read(os.path.join(MADE, "ui", "hud_tiles_gen.h")), "Hud", "HudArt", rom, sym, "hud_text", "hud_palette", pieces_strict, False)
    ss = Pictures(read(os.path.join(MADE, "ui", "scenario_select_gen.h")), "Ss", "SsArt", rom, sym, "ss_text", "ss_palette", pieces_loose, True)
    debug, intro = read(os.path.join(MADE, "ui", "debug_points_gen.h")), read(os.path.join(MADE, "game", "scenario_intro_gen.h"))
    stages = int(macro(main_header, "STAGE_COUNT")); lists = {k: macro(main_header, k).strip("{} ").split(", ") for k in ("STAGE_BLOBS", "STAGE_FAR_BLOBS", "STAGE_ROCK_DROPS", "STAGE_OCCLUDERS")}
    most = {k: int(macro(main_header, k)) for k in ("STAGE_MAX_TRIS", "STAGE_MAX_RANKS", "STAGE_MAX_POINTS", "STAGE_FAR_MAX_POINTS", "STAGE_MAX_OBJECTS", "STAGE_TEXTURE_LIMIT", "STAGE_MAX_LEAVES", "STAGE_MAX_HOME_LEAVES")}
    lines, blobs, externs, slots = [], [], [], {1: 0, 2: 0}
    rows = {k: [] for k in ("galaxies", "missions", "names", "scenarios", "hooks", "levels", "render", "debug", "titles", "intros", "samples")}
    first_sample, intro_n = intro[intro.index("intro_samples[] = {"):].count("\n    {"), int(macro(intro, "INTRO_CAMERA_COUNT"))

    def take(folder, wanted):
        """The data the asset compiler wrote for a level or for the objects"""
        source = read(os.path.join(folder, "assets.s")); header = read(os.path.join(folder, "assets_gen.h"))
        for block in source.split("    .global ")[1:]:
            name = block.split("\n", 1)[0]
            if not name.startswith(wanted): continue
            path = os.path.relpath(folder, os.path.join(OUT, "..")).replace("\\", "/"); externs.append("extern const uint8_t %s[];" % name)
            blobs.append(figure(folder, path, name) if name.startswith("figure_") else "    .global " + block.replace('.incbin "', '.incbin "%s/' % path).rstrip() + "\n")
        return header

    stage_art = [ui.anim("StageTitle", "Appear")]; select = [ui.anim("ScenarioSelect", "Appear", 30), ui.anim("ScenarioSelect", "SelectIn", 20)]

    def picture(layout, pane, text, states, clear=()):
        lay = ui.shadowed(layout) if clear else only(ui.shadowed(layout), [pane])
        for p in clear: ui_lyt.set_text_recursive(lay, p, "")
        ui_lyt.set_text_recursive(lay, pane, text); return arts.add_canvas("text", ui.render(layout, lay, states), "text")

    hud_name, hud_plate, ss_name, ss_title = hud.fields("HUD_ART_T_HONEYHIVE_NAME"), hud.fields("HUD_ART_T_HONEYHIVE_PLATE"), ss.fields("SS_ART_G_HONEYHIVE"), ss.fields("SS_ART_S_HONEYHIVE_1")
    for i, (name, what) in enumerate(choice["levels"].items()):
        up, disc = name.upper(), what["galaxy"]; folder = os.path.join(OUT, name, "bin")
        header = take(folder, ("stage_%s" % name, "occl_", "rock_drops_"))
        for k in lists: lists[k] += macro(header, k).strip("{} ").split(", ")
        for k in most: most[k] = max(most[k], int(macro(header, k)))
        lines += ["#define STAGE_%s %d" % (up, stages + i), "#define GALAXY_%s (GALAXY_OF_GBA + %d)" % (up, i)]
        found = {r["ScenarioNo"]: r for r in Galaxy(dump, disc).scenario_rows if r.get("ScenarioNo")}; n = max(found)
        if n > MOST_MISSIONS: sys.exit("%s has %d missions, the game's tables hold %d" % (name, n, MOST_MISSIONS))
        kinds = what.get("missions") or ["HIDDEN" if r.get("IsHidden") else KINDS[r.get("Comet")] for r in map(found.get, range(1, n + 1))]
        title = ui.msg["GalaxyName_" + disc]; titles = [ui.msg_text("ScenarioName_%s%d" % (disc, m), [ui.player]) for m in range(1, n + 1)]

        hud.add("HUD_ART_T_%s_NAME" % up, picture("StageTitle", "Galaxy", title, stage_art, ("Scenario",)), hud_name)
        slots[1] = max(slots[1], ss.add("SS_ART_G_%s" % up, picture("ScenarioSelect", "Galaxy", title, select), ss_name))
        for m, text in enumerate(titles, 1):
            hud.add("HUD_ART_T_%s_M%d" % (up, m), picture("StageTitle", "Scenario", text, stage_art, ("Galaxy",)), hud_name)
            slots[2] = max(slots[2], ss.add("SS_ART_S_%s_%d" % (up, m), picture("ScenarioSelect", "Scenario", text, select), ss_title))
        hud.add("HUD_ART_T_%s_PLATE" % up, arts.add_canvas("plate", name_plate(ui, ui.msg["GalaxyNameShort_" + disc], 2), "plate"), hud_plate)

        numbers = lambda values: "{" + ", ".join(map(str, values)) + "}"
        rows["galaxies"].append("[GALAXY_%s] = {HUD_ART_T_%s_NAME, STAGE_%s, %d, %s, %s, {0}, HUD_ART_T_%s_PLATE}," % (
            up, up, up, n, numbers("HUD_ART_T_%s_M%d" % (up, m) for m in range(1, n + 1)), numbers(range(1, n + 1)), up))
        rows["missions"].append("[GALAXY_%s] = %s," % (up, numbers("MISSION_" + k for k in kinds)))
        rows["names"].append("[GALAXY_%s] = SS_ART_G_%s," % (up, up)); rows["scenarios"].append("[GALAXY_%s] = SS_ART_S_%s_1," % (up, up))
        more = "".join(", .%s = %s" % kv for kv in what.get("hooks", {}).items())
        rows["hooks"].append("static const LevelHooks level_%s = {.galaxy_stage = STAGE_%s, .load_before_actors = dyncol_clear, .before_actors = new_objects_solid%s};" % (name, up, more))
        rows["levels"].append("[STAGE_%s] = &level_%s," % (up, name)); rows["render"].append('{"%s", %d, %d},' % (name, what.get("cut", 3500), what.get("water", 31)))
        c_text = lambda s: '"%s"' % s.replace("\\", "").replace('"', '\\"')
        rows["debug"].append(" [STAGE_%s] = %s,\n" % (up, c_text(title))); rows["titles"].append(" [STAGE_%s] = %s,\n" % (up, numbers(map(c_text, titles))))
        arc = ui.ctx.arc("StageData/%s.arc" % disc)
        for m in range(1, n + 1):
            data = arc_find_name(arc, "StartScenario%d.canm" % m)
            if data is None: continue
            anim = CameraAnim(data); found_samples = cam_samples(anim, int(macro(intro, "INTRO_STEP")))
            rows["intros"].append("    { STAGE_%s, %d, 0, %d, %d, %d },\n" % (up, m, anim.frames, first_sample + len(rows["samples"]), len(found_samples)))
            rows["samples"] += ["    { { %d, %d, %d }, { %d, %d, %d } },\n" % s for s in found_samples]

    header = take(os.path.join(OUT, "figures", "bin"), "figure_")
    for kind in dict.fromkeys(choice["types"].values()): lines.append("#define OBJ_%s %s" % (kind.upper(), macro(header, "OBJ_" + kind.upper())))
    for k, v in [("OBJ_TYPE_COUNT", macro(header, "OBJ_TYPE_COUNT")), ("STAGE_COUNT", len(lists["STAGE_BLOBS"]))] + list(most.items()) + [(k, "{ %s }" % ", ".join(v)) for k, v in lists.items()]:
        lines += ["#undef " + k, "#define %s %s" % (k, v)]
    limit = int(macro(main_header, "FIGURE_SCREEN_POINT_LIMIT")); assert int(macro(header, "FIGURE_SCREEN_POINT_LIMIT")) <= limit
    lines += ["#define NEW_GALAXY_COUNT %d" % len(choice["levels"]), "extern const uint8_t hud_text_all[], ss_text_all[];", "#define hud_text hud_text_all", "#define ss_text ss_text_all"] + externs
    drawn = {name: what.get("figures", 24) for name, what in choice["levels"].items()}                  # objects drawn at once
    lines += ["#define NEW_FIGURES(stage) (%s24)" % "".join("(stage) == STAGE_%s ? %d : " % (n.upper(), v) for n, v in drawn.items() if v != 24), "#define NEW_FIGURES_MOST %d" % max([24, *drawn.values()])]
    for k in ("galaxies", "missions", "names", "scenarios", "hooks", "levels"): lines.append("#define NEW_%s %s" % (k.upper(), " \\\n    ".join([""] + rows[k])))
    write("galaxies_gen.h", "// Made by tools/tables.py from galaxies.json. Goes right after assets_gen.h.\n" + "\n".join(lines) + "\n")
    write("levels_gen.h", "// Made by tools/tables.py: the new levels for render.c\n#define NEW_LEVELS %s\n" % " ".join(rows["render"]))

    text = ss.text().replace("uint8_t first, count, bank, slot;", "uint16_t first; uint8_t count, bank, slot;")
    sizes = [int(v) for v in re.search(r"ss_slot_size\[SS_SLOT_COUNT\] = \{ (.*?) \}", text).group(1).split(",")]; bases = [int(v) for v in re.search(r"ss_slot_base\[SS_SLOT_COUNT\] = \{ (.*?) \}", text).group(1).split(",")]
    for k in slots: sizes[k] = max(sizes[k], slots[k])
    for k in range(2, len(sizes)): bases[k] = bases[k - 1] + sizes[k - 1]
    if bases[-1] + sizes[-1] > 512: sys.exit("the names in the star list take too many tiles")
    for k, v in (("base", bases), ("size", sizes)): text = re.sub(r"(ss_slot_%s\[SS_SLOT_COUNT\] = \{ ).*?( \})" % k, lambda m: m.group(1) + ", ".join(map(str, v)) + m.group(2), text)
    write("ui/scenario_select_gen.h", text); write("ui/hud_tiles_gen.h", without_boxes(hud.text()))
    write("ui/debug_points_gen.h", before(before(debug, "debug_stage_names", "".join(rows["debug"])), "debug_mission_names", "".join(rows["titles"])))
    intro = before(before(intro, "intro_cameras[] = {", "".join(rows["intros"])), "intro_samples[] = {", "".join(rows["samples"]))
    write("game/scenario_intro_gen.h", intro.replace("#define INTRO_CAMERA_COUNT %d" % intro_n, "#define INTRO_CAMERA_COUNT %d" % (intro_n + len(rows["intros"]))))
    write("hud_text.bin", hud.bank.data()); write("ss_text.bin", ss.bank.data())
    path = os.path.relpath(GEN, os.path.join(OUT, "..")).replace("\\", "/")
    for s in ("hud_text", "ss_text"): blobs.append('    .global %s_all\n    .balign 4\n%s_all:\n    .incbin "%s/%s.bin"\n' % (s, s, path, s))
    write("galaxies.s", '    .section .rodata.assets, "a"\n' + "\n".join(blobs))
    print("tables: %d new levels, %d opening flights, texts %d + %d tiles" % (len(choice["levels"]), len(rows["intros"]), len(hud.bank.tiles), len(ss.bank.tiles)))


main()
