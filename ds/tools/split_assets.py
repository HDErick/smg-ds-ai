"""Gives each lookup table at the start of the GBA asset source a section of its own, so that the linker keeps the small
ones in RAM, drops unused ones, and puts everything else in the cartridge window.
usage: split_assets.py <assets.s> <output.s>"""
import re, sys

source = open(sys.argv[1]).read()
first_asset = source.index("    .global stage_observatory\n")
tables = re.sub(r"    \.global (\w+)\n", r'    .section .rodata.\1, "a"\n    .balign 4\n    .global \1\n', source[:first_asset])
# lut_project and lut_recip_area are one table with two names
tables = tables.replace('lut_project:\n    .section .rodata.lut_recip_area, "a"\n    .balign 4\n', "lut_project:\n")
tables = tables.replace(".rodata.lut_project,", ".rodata.assets.lut_project,")     # 256 KB, rarely used
# the music is made anew (music.py): a section for each piece, so that the linker drops them
rest, music = source[first_asset:], []
pieces = re.split(r"(?=^    \.(?:balign|align|global)[^\n]*\n)", rest, flags=re.M)
rest = re.sub(r"(    \.global (music_\w+)\n)", r'    .section .rodata.assets.\2, "a"\n    .balign 4\n\1', rest)
rest = re.sub(r"(    \.global (?!music_)\w+\n)", r'    .section .rodata.assets, "a"\n    .balign 4\n\1', rest)
open(sys.argv[2], "w").write(tables + '    .section .rodata.assets, "a"\n    .balign 4\n' + rest)
