#!/usr/bin/env python3
"""Converte um GIF / WebP animado / APNG / vídeo (MP4, WebM...) / pasta de imagens em um PACOTE DE TEMA do RevDash
(.revdash.json) cuja tela de inicialização toca a animação. O pacote é importado no editor (aba "Temas" > "Importar pacote").

O RevDash NÃO reproduz GIF/MP4: a animação vira uma sequência de quadros .bin (RGB565, ou RGB565A8 se transparente) que o
firmware lê um a um da memória flash. Para caber (LittleFS ~1 MiB, <= 24 quadros, <= 96 kB por quadro, <= 15 q/s) alguns
quadros são cortados — como o editor faz no navegador ("Importar GIF / vídeo…").

Exemplos:
  python3 tools/video2frames.py gato.webp --name gato --frames 20 --fps 8 --size 96x136 --bg "#E6E9EF" --text RevDash
  python3 tools/video2frames.py clipe.mp4 --mode sum --frames 16 --size 140x140 --alpha

Requisitos: Python 3 + Pillow; ffmpeg (só para vídeo).
"""
import argparse
import base64
import datetime
import json
import math
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
MAX_FRAMES, MAX_FPS, MAX_FRAME_BYTES = 24, 15, 96 * 1024


def hex_rgb(s):
    s = s.lstrip("#")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


def q565(rgb):
    """Cor exatamente representável em RGB565 (assim o fundo cozido nos quadros é idêntico ao fundo da tela)."""
    r, g, b = (rgb[0] >> 3, rgb[1] >> 2, rgb[2] >> 3)
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def lum(rgb):
    def ch(v):
        v /= 255
        return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
    r, g, b = (ch(v) for v in rgb)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    la, lb = lum(a), lum(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def load_source(path, src_fps, start, span):
    """Devolve (lista de (tempo_s, imagem RGBA), duração total)."""
    p = Path(path)
    if p.is_dir():
        files = sorted([f for f in p.iterdir() if f.suffix.lower() in (".png", ".jpg", ".jpeg", ".webp", ".bmp")],
                       key=lambda f: [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", f.name)])
        if len(files) < 2:
            sys.exit("a pasta precisa de ao menos 2 imagens")
        return [(i / src_fps, Image.open(f).convert("RGBA")) for i, f in enumerate(files)], len(files) / src_fps
    if p.suffix.lower() in (".mp4", ".webm", ".mov", ".m4v", ".mkv", ".avi"):
        tmp = tempfile.mkdtemp(prefix="v2f_")
        cmd = ["ffmpeg", "-v", "error", "-ss", str(start), "-i", str(p)]
        if span:
            cmd += ["-t", str(span)]
        cmd += ["-vf", "fps=%g" % src_fps, "-y", os.path.join(tmp, "%05d.png")]
        subprocess.run(cmd, check=True)
        files = sorted(Path(tmp).glob("*.png"))
        if not files:
            sys.exit("o ffmpeg não extraiu quadros (arquivo inválido?)")
        return [(start + i / src_fps, Image.open(f).convert("RGBA")) for i, f in enumerate(files)], start + len(files) / src_fps
    im = Image.open(p)
    n = getattr(im, "n_frames", 1)
    if n < 2:
        sys.exit("o arquivo tem um só quadro")
    out, t = [], 0.0
    for i in range(n):
        im.seek(i)
        d = im.info.get("duration") or (1000.0 / src_fps)
        out.append((t, im.convert("RGBA").copy()))
        t += d / 1000.0
    return out, t


def pick(frames, total, mode, n, fps, start):
    span = max(0.05, total - start)
    if mode == "cut":
        n = min(n, int(span * fps + 1e-6))
        times = [start + i / fps for i in range(n)]
    else:
        n = min(n, len(frames))
        times = [start + span * i / n for i in range(n)]
        fps = max(1, min(MAX_FPS, round(n / span)))
    out = []
    for t in times:
        best = max((f for f in frames if f[0] <= t + 1e-9), key=lambda f: f[0], default=frames[0])
        out.append(best[1])
    return out, fps


def to_bin(img, alpha):
    w, h = img.size
    px = img.load()
    rgb = bytearray()
    a8 = bytearray()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            rgb += bytes((v & 255, v >> 8))
            a8.append(a)
    head = bytes([0x19, 0x14 if alpha else 0x12, 0, 0, w & 255, w >> 8, h & 255, h >> 8, (w * 2) & 255, (w * 2) >> 8, 0, 0])
    return head + bytes(rgb) + (bytes(a8) if alpha else b"")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("entrada", help="GIF, WebP/APNG animado, vídeo ou pasta de imagens numeradas")
    ap.add_argument("--name", help="nome da animação (a-z 0-9 -, até 12); padrão: nome do arquivo")
    ap.add_argument("--out", help="pacote de saída (padrão: <nome>.revdash.json)")
    ap.add_argument("--frames", type=int, default=16, help="máximo de quadros (2-%d)" % MAX_FRAMES)
    ap.add_argument("--fps", type=int, default=10, help="quadros por segundo na tela (1-%d)" % MAX_FPS)
    ap.add_argument("--mode", choices=("cut", "sum"), default="cut",
                    help="cut: usa só um trecho mantendo a velocidade; sum: espalha os quadros por todo o clipe")
    ap.add_argument("--start", type=float, default=0.0, help="início do trecho (s)")
    ap.add_argument("--src-fps", type=float, default=25.0, help="velocidade assumida quando a fonte não informa tempo (WebP sem duração, pasta, vídeo)")
    ap.add_argument("--size", default="100x140", help="tamanho máximo LxA (px); mantém a proporção, nunca aumenta")
    ap.add_argument("--bg", default="#000000", help="cor de fundo cozida nos quadros (opaco = arquivo menor)")
    ap.add_argument("--alpha", action="store_true", help="mantém a transparência (RGB565A8, 50%% maior) em vez de pintar o fundo")
    ap.add_argument("--budget-kb", type=int, default=560, help="espaço máximo da animação na memória do RevDash")
    ap.add_argument("--ms", type=int, help="duração da inicialização (ms); padrão: uma volta da animação")
    ap.add_argument("--splash-bg", help="cor de fundo da tela de inicialização (padrão: igual a --bg)")
    ap.add_argument("--text", help="texto sob a animação (ex.: RevDash)")
    ap.add_argument("--text-color", help="cor do texto (padrão: preto ou branco conforme o fundo)")
    ap.add_argument("--base", default=str(HERE / "default_layout.json"), help="tema base (padrão: tema padrão do RevDash)")
    ap.add_argument("--theme-name", help="nome do tema")
    ap.add_argument("--preview", help="grava uma folha de contato PNG dos quadros convertidos")
    a = ap.parse_args()

    n = max(2, min(MAX_FRAMES, a.frames))
    fps = max(1, min(MAX_FPS, a.fps))
    name = a.name or re.sub(r"[^a-z0-9]+", "-", Path(a.entrada).stem.lower()).strip("-")[:12].strip("-") or "anim"
    if not re.fullmatch(r"[a-z0-9-]{1,12}", name):
        sys.exit("--name deve ter 1 a 12 caracteres: a-z, 0-9 e -")
    mw, mh = (int(v) for v in a.size.lower().split("x"))

    span = (n / fps if a.mode == "cut" else None)
    frames, total = load_source(a.entrada, a.src_fps, a.start, span)
    is_video = Path(a.entrada).suffix.lower() in (".mp4", ".webm", ".mov", ".m4v", ".mkv", ".avi")
    imgs, fps = pick(frames, total, a.mode, n, fps, frames[0][0] if is_video else a.start)  # o ffmpeg já aplicou --start
    n = len(imgs)
    if n < 2:
        sys.exit("poucos quadros: aumente --frames, reduza --start ou --fps")

    bpp = 3 if a.alpha else 2
    sw, sh = imgs[0].size
    k = min(mw / sw, mh / sh, 1.0)
    k = min(k, math.sqrt(MAX_FRAME_BYTES / (bpp * sw * sh + 1)), math.sqrt(a.budget_kb * 1024 / (n * bpp * sw * sh + 1))) * 0.985
    w, h = max(8, int(sw * k)), max(8, int(sh * k))
    bg = q565(hex_rgb(a.bg))
    bins = []
    for im in imgs:
        im = im.resize((w, h), Image.LANCZOS)
        if not a.alpha:
            base = Image.new("RGBA", (w, h), bg + (255,))
            base.alpha_composite(im)
            im = base
        bins.append(to_bin(im, a.alpha))
    total_kb = sum(len(b) for b in bins) / 1024
    print(f"{n} quadros de {w}x{h} a {fps} q/s ({n / fps:.1f} s por volta), {len(bins[0]) / 1024:.1f} kB cada, total {total_kb:.0f} kB")

    layout = json.load(open(a.base, encoding="utf-8"))
    if a.theme_name:
        layout["name"] = a.theme_name
    splash_bg = a.splash_bg or "#%02X%02X%02X" % bg  # sem --splash-bg: o mesmo fundo (já ajustado ao RGB565) dos quadros
    ms = a.ms or max(500, min(10000, int(n / fps * 1000 / 100 + 0.5) * 100))
    widgets = []
    ty = 0
    if a.text:
        ty = 240 - 56
        top = max(8, (ty - h) // 2)
    else:
        top = (240 - h) // 2
    widgets.append({"t": "seq", "x": (320 - w) // 2, "y": top, "w": w, "h": h, "anim": {"name": name, "fps": fps, "n": n}})
    if a.text:
        tc = a.text_color or ("#000000" if contrast(hex_rgb(splash_bg), (0, 0, 0)) >= contrast(hex_rgb(splash_bg), (255, 255, 255)) else "#FFFFFF")
        if contrast(hex_rgb(splash_bg), hex_rgb(tc)) < 3.0:
            sys.exit(f"contraste insuficiente entre o texto {tc} e o fundo {splash_bg}")
        widgets.append({"t": "text", "x": 0, "y": ty, "w": 320, "h": 32, "label": a.text, "size": 3, "align": 1, "color": tc})
    layout["splash"] = {"ms": ms, "bg": splash_bg.upper() if splash_bg.startswith("#") else splash_bg, "w": widgets}

    files = {f"{name}_{i:02d}.bin": base64.b64encode(b).decode() for i, b in enumerate(bins)}
    pkg = {"format": "revdash-theme", "version": 1, "app": "RevDash",
           "created": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.000Z"), "layout": layout, "files": files}
    out = a.out or f"{name}.revdash.json"
    with open(out, "w", encoding="utf-8") as fh:
        json.dump(pkg, fh, ensure_ascii=False, separators=(",", ":"))
    print("pacote:", out, f"({os.path.getsize(out) / 1024:.0f} kB) — importe em Temas > Importar pacote…")

    if a.preview:
        cols = min(n, 10)
        rows = (n + cols - 1) // cols
        sheet = Image.new("RGB", (cols * (w + 4) + 4, rows * (h + 4) + 4), (60, 60, 60))
        for i, b in enumerate(bins):
            tile = Image.new("RGB", (w, h))
            px = tile.load()
            for y in range(h):
                for x in range(w):
                    o = 12 + (y * w + x) * 2
                    v = b[o] | (b[o + 1] << 8)
                    px[x, y] = (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)
            sheet.paste(tile, (4 + (i % cols) * (w + 4), 4 + (i // cols) * (h + 4)))
        sheet.save(a.preview)
        print("folha de contato:", a.preview)


if __name__ == "__main__":
    main()
