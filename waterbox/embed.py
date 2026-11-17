#!/usr/bin/env python3
"""Writes a C file holding a file's bytes: embed.py <input> <output.c> <name>

The game's own pictures (resurrection.h2d, a file of the fheroes2 source)
are built into the core this way, so the project needs no more files than
the game's data."""
import sys

src, dst, name = sys.argv[1:4]
data = open(src, "rb").read()
with open(dst, "w") as f:
    f.write("/* %s, from %s: written by embed.py */\n" % (name, src.rsplit("/", 1)[-1]))
    f.write("const unsigned char %s[] = {\n" % name)
    for i in range(0, len(data), 24):
        f.write("\t" + ",".join("0x%02x" % b for b in data[i:i + 24]) + ",\n")
    f.write("0};\nconst unsigned int %s_size = %d;\n" % (name, len(data)))
