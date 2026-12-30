"""The areas of every level that change its music (ChangeBgmCube on the disc).
   music_areas.py <project folder> <build folder> [disc folder]     writes <build folder>/gen/music_areas_gen.h"""
import math, os, sys
import galaxy as G

# what the areas' numbers mean: the music and the states of the two layers, by the original's own table
MUSIC = {
    "OceanRingGalaxy": ([None, "GALAXY_03", "GALAXY_18", "GALAXY_01_TOMB"], []),
    "EggStarGalaxy": (["GALAXY_12", "GALAXY_01", "GALAXY_INTER", "GALAXY_01_TOMB", "GALAXY_18"], [0, 1]),
    "StarDustGalaxy": (["GALAXY_09", "GALAXY_08", "GALAXY_01_TOMB", "GALAXY_12", "GALAXY_13", "KINOPIO_TANKEN"], [0, 1]),
    "PhantomGalaxy": (["GALAXY_INTER", "GALAXY_06", "GALAXY_12", "GALAXY_18"], [0, 1]),
    "BattleShipGalaxy": (["GALAXY_11", "GALAXY_13", "GALAXY_01_TOMB", "GALAXY_18"], [0, 1, 7]),
    "HeavenlyBeachGalaxy": (["GALAXY_03", "GALAXY_13", "GALAXY_18", "GALAXY_17"], []),
    "IceVolcanoGalaxy": (["GALAXY_INTER", "GALAXY_16", "GALAXY_13", "GALAXY_18"], [0, 1, 2]),
    "CannonFleetGalaxy": (["GALAXY_11", "GALAXY_13", "GALAXY_01_TOMB", "GALAXY_18"], [0, 1, 7]),
    "FactoryGalaxy": (["GALAXY_22", "GALAXY_18", "BOSS_MECHA_KOOPA", "GALAXY_27", "BOSS_05_A"], [0, 1, 2]),
    "SandClockGalaxy": (["GALAXY_19", "GALAXY_13", "GALAXY_18"], []),
    "HeavensDoorGalaxy": (["GALAXY_24", "GALAXY_25", "GALAXY_26", "GALAXY_18"], []),
    "HoneyBeeKingdomGalaxy": (["GALAXY_10", "GALAXY_18", "GALAXY_10_HURRY"], []),
    "ReverseKingdomGalaxy": (["GALAXY_10", "GALAXY_18", "GALAXY_INTER", "BOSS_05_A"], []),
    "CosmosGardenGalaxy": (["GALAXY_14", "GALAXY_13", "GALAXY_12", "GALAXY_18"], []),
    "HellProminenceGalaxy": (["GALAXY_02", "GALAXY_18"], []),
    "KoopaBattleVs3Galaxy": (["GALAXY_28"], []),
}
OF_GBA = {"goodegg": "EggStarGalaxy", "honeyhive": "HoneyBeeKingdomGalaxy", "beachbowl": "HeavenlyBeachGalaxy", "freezeflame": "IceVolcanoGalaxy", "gustygarden": "CosmosGardenGalaxy", "buoybase": "OceanFloaterLandGalaxy"}


def main():
    root, out = sys.argv[1:3]; shelf = G.Shelf(sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] else os.path.join(root, "build", "orig", "files")); lines, count = [], {}
    levels = [(k, v, {}) for k, v in OF_GBA.items()] + [(k, v["galaxy"], v) for k, v in G.settings()["levels"].items()]
    for name, galaxy, choice in levels:
        data = G.bring_near(G.Galaxy(shelf.dump, galaxy).build(), choice); tracks, states = MUSIC.get(galaxy, ([], []))
        track = lambda n: "MUSIC_" + tracks[n] if 0 <= n < len(tracks) and tracks[n] else -1
        state = lambda n: states[n] if 0 <= n < len(states) else -1
        for o in data["objects"]:
            if o["name"] != "ChangeBgmCube": continue
            a = (list(o["args"]) + [-1] * 4)[:4]; kind = a[0]
            if kind == 0: what = (0, "MUSIC_COUNT" if a[1] < 0 else track(a[1]), state(a[2]) if a[2] >= 0 else -1, 0)       # MUSIC_COUNT: the level's own
            elif kind == 1: what = (1, track(a[2]) if a[2] >= 0 else -1, -1, a[1] if a[1] >= 0 else 90)
            elif kind == 2: what = (2, -1, 0 if a[1] < 0 else state(a[1]), a[2] if a[2] >= 0 else 30)
            else: continue
            if what[0] != 1 and what[1] == -1 and what[2] == -1: continue
            m = G.pool.placement_world(o, data["zone_placements"]); axis = []
            for k in range(3):
                v = [m[i][k] for i in range(3)]; n = math.sqrt(sum(x * x for x in v)) or 1; axis.append([round(16384 * x / n) for x in G.g2v(v)])
            s = o["world"]["scale"]; at = [round(x) for x in G.g2v([m[i][3] for i in range(3)])]; count[name] = count.get(name, 0) + 1
            lines.append("    {STAGE_%s, %d, %s, %s, %d, %d, {%s}, {%s}, {%d, %d, %d}}," % (name.upper(), *what, G.scen_mask(o["scenarios"]), ", ".join(map(str, at)),
                         ", ".join("{%d, %d, %d}" % tuple(v) for v in axis), round(500 * abs(s[0])), round(1000 * abs(s[1])), round(500 * abs(s[2]))))
    path = os.path.join(out, "gen", "music_areas_gen.h"); os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="\n") as f:
        f.write("// Made by tools/music_areas.py. kind 0: other music and state; 1: fades out, then the other; 2: only the state. size: half, height, half\n"
                "typedef struct { uint8_t stage, kind; int16_t music, state, ticks; uint8_t missions; int32_t at[3]; int16_t axis[3][3]; int32_t size[3]; } MusicArea;\n"
                "static const MusicArea music_areas[] = {\n%s\n};\n" % "\n".join(lines))
    print("music areas:", count)


if __name__ == "__main__": main()
