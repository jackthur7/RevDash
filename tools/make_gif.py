#!/usr/bin/env python3
"""Monta um GIF a partir dos quadros gravados por:  revdash_sim --record DIR
Uso: python tools/make_gif.py DIR saida.gif"""
import sys
from pathlib import Path
from PIL import Image

d, out = Path(sys.argv[1]), sys.argv[2]
frames = [Image.open(f).convert("P", palette=Image.ADAPTIVE, colors=64) for f in sorted(d.glob("f_*.png"))]
frames[0].save(out, save_all=True, append_images=frames[1:], duration=100, loop=0, optimize=True)
print(len(frames), "quadros ->", out)
