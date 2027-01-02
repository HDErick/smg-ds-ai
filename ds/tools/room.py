"""Who gets how much of the texture memory (banks A and B, see model_load in source/ds/render.c).
usage: room.py <folder with stages and models>      fails if any level does not fit together with the models that it loads"""
import os, struct, sys

CORE_AT = 0x3D000                               # the energy ball's pictures; as in render.c
RAMPS_AT, MODEL_PALETTES_AT, OBJECT_PALETTES_AT = 0xF800, 0xF000, 0x4000      # palettes: the level's come first
ALWAYS = "mario", "mariobee", "ghostmario", "pipe"
LUIGI = "luigi", "luigibee", "ghostluigi"       # in the place of the first three
# the models of their own that levels load, one at a time: models[] in source/game/world/stage.c, by the objects of the level
LOCAL = {"observatory": ["rosetta"], "goodegg": ["dinopackun", "otaking"], "honeyhive": ["stinkbugparent", "bossstinkbug"], "honeyhive_tower": ["stinkbugparent", "bossstinkbug"],
         "freezeflame": ["icemerameraking"], "gustygarden": ["dodoryu"], "deepdark": ["kamella"], "spacejunk": ["kamella", "tarantox"], "lavareactor": ["otaking", "otakinglv2"],
         "starreactor": ["bowser"], "darkmatter": ["bowser"], "galaxyreactor": ["bowser"], "meltymolten": ["dinopackun"], "airshiparmada": ["bowserjr"], "loopdeeloop": ["surfray"], "loopdeeswoop": ["surfray"],
         "bonefin": ["kingfin"], "ghostly": ["marioboo"], "sandspiral": ["marioboo"], "boneyard": ["marioboo"], "toytime": ["mariospring"], "matter": ["mariospring"]}      # Luigi's are as large
RINGS, RING_TEXELS = ("loopdeeloop", "loopdeeswoop"), 0x7000      # levels with rings of water, and their pictures, right below the energy ball's
SHARED_MOST = 0x12800                           # texels of the models that are always there
LOCAL_MOST = {None: 0, "rosetta": 0xA000, "bowser": 0xF000, "bowserjr": 0xC000, "kingfin": 0x9000}      # others: 0x6000


def local_most(name): return max([LOCAL_MOST.get(m, 0x6000) for m in LOCAL.get(name, [None])]) + RING_TEXELS * (name in RINGS)
def for_level(name): return CORE_AT - SHARED_MOST - local_most(name)


def sizes(path):
    """Bytes of texels and palettes of a model or a level"""
    with open(path, "rb") as f: b = f.read(100)
    if b[:4] == b"SMHD": v = struct.unpack_from("<6I", b, 12); return v[4] - v[3], v[5] - v[4]
    return struct.unpack_from("<2I", b, 60)[::-1]


def main():
    folder, wrong = sys.argv[1], []; model = lambda n: sizes(os.path.join(folder, "models", n + ".bin"))
    shared = [sum(v) for v in zip(*map(model, ALWAYS))]
    for a, b in zip(ALWAYS, LUIGI):
        if model(a) != model(b): wrong.append("%s and %s: pictures of different sizes" % (a, b))
    if shared[0] > SHARED_MOST: wrong.append("the models that are always there: %d bytes of textures, %d planned" % (shared[0], SHARED_MOST))
    for f in sorted(os.listdir(os.path.join(folder, "stages"))):
        name = f[:-4]; texels, palettes = sizes(os.path.join(folder, "stages", f)); texels += RING_TEXELS * (name in RINGS)
        for m in LOCAL.get(name, []) or [None]:
            t, p = model(m) if m else (0, 0)
            if texels + t + shared[0] > CORE_AT: wrong.append("%s with %s: %d bytes of textures, %d too many" % (name, m, texels + t + shared[0], texels + t + shared[0] - CORE_AT))
            if palettes > OBJECT_PALETTES_AT or MODEL_PALETTES_AT + shared[1] + p > RAMPS_AT: wrong.append("%s with %s: too many palettes" % (name, m))
    if wrong: sys.exit("texture memory:\n  " + "\n  ".join(wrong))


if __name__ == "__main__": main()
