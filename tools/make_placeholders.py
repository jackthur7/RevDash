#!/usr/bin/env python3
"""Gera as artes PLACEHOLDER (provisorias). Substitua os PNGs em assets/ pelas artes finais e rode
tools/build_assets.py. Nenhum texto aparece na apresentacao inicial; os quadros da animacao trazem
o numero do quadro apenas para facilitar a validacao dos testes."""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SS = 4  # super-amostragem para suavizar as bordas

BG = (0x0B, 0x0E, 0x14)  # mesmo fundo do painel (quadros da animacao sao opacos)


def new_canvas(w, h, rgba=(0, 0, 0, 0)):
    return Image.new("RGBA", (w * SS, h * SS), rgba)


def finish(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def honda_placeholder():
    """Distintivo vermelho com um 'H' geometrico (placeholder, NAO e o logo oficial)."""
    w, h = 150, 110
    im = new_canvas(w, h)
    d = ImageDraw.Draw(im)
    s = SS
    d.rounded_rectangle((4 * s, 4 * s, (w - 4) * s, (h - 4) * s), radius=14 * s, fill=(0xCC, 0x00, 0x00, 255))
    white = (255, 255, 255, 255)
    d.rectangle((38 * s, 24 * s, 56 * s, 86 * s), fill=white)
    d.rectangle((94 * s, 24 * s, 112 * s, 86 * s), fill=white)
    d.rectangle((38 * s, 48 * s, 112 * s, 62 * s), fill=white)
    return finish(im, w, h)


def gengar_placeholder():
    """Silhueta roxa com orelhas, olhos vermelhos e sorriso (placeholder generico)."""
    w, h = 130, 130
    im = new_canvas(w, h)
    d = ImageDraw.Draw(im)
    s = SS
    purple = (0x5E, 0x3F, 0x93, 255)
    dark = (0x3E, 0x28, 0x66, 255)
    d.ellipse((14 * s, 30 * s, 116 * s, 124 * s), fill=purple)            # corpo
    for x0 in (22, 54, 86):                                               # espinhos da cabeca
        d.polygon([(x0 * s, 44 * s), ((x0 + 10) * s, 4 * s), ((x0 + 22) * s, 44 * s)], fill=purple)
    d.polygon([(8 * s, 70 * s), (-2 * s, 52 * s), (22 * s, 62 * s)], fill=dark)   # bracos
    d.polygon([(122 * s, 70 * s), (132 * s, 52 * s), (108 * s, 62 * s)], fill=dark)
    red, white = (0xE8, 0x1E, 0x3C, 255), (255, 255, 255, 255)
    d.polygon([(30 * s, 62 * s), (58 * s, 72 * s), (54 * s, 84 * s), (28 * s, 74 * s)], fill=red)  # olhos
    d.polygon([(100 * s, 62 * s), (72 * s, 72 * s), (76 * s, 84 * s), (102 * s, 74 * s)], fill=red)
    pts = [(28 * s, 94 * s), (40 * s, 108 * s), (52 * s, 94 * s), (65 * s, 108 * s), (78 * s, 94 * s),
           (90 * s, 108 * s), (102 * s, 94 * s)]
    d.line(pts, fill=white, width=5 * s, joint="curve")                   # sorriso
    return finish(im, w, h)


def figure_frame(k, n, w=150, h=170):
    """Figura-palito em poses progressivas (quadro k de n). Placeholder demonstrativo."""
    t = k / (n - 1)
    im = new_canvas(w, h, BG + (255,))
    d = ImageDraw.Draw(im)
    s = SS
    col = (int(80 + 175 * t), int(170 - 100 * t), int(255 - 205 * t), 255)
    lw = 9 * s
    hip = (75 * s, 108 * s)
    lean = math.radians(-4 - 20 * t)                                      # inclina para frente
    torso_len = 46 * s
    sh = (hip[0] + math.sin(lean) * torso_len * -1, hip[1] - math.cos(lean) * torso_len)
    head = (sh[0] + math.sin(lean) * -14 * s, sh[1] - 20 * s)

    def seg(p, ang_deg, length):
        a = math.radians(ang_deg)
        return (p[0] + math.sin(a) * length, p[1] + math.cos(a) * length)

    # pernas: dobram mais com o aumento da rotacao
    bend = 8 + 38 * t
    for side in (-1, 1):
        knee = seg(hip, side * (10 + 8 * t), 30 * s)
        foot = seg(knee, side * (10 + 8 * t) - side * bend * (1 if side > 0 else 0.6), 30 * s)
        d.line([hip, knee, foot], fill=col, width=lw, joint="curve")
    d.line([hip, sh], fill=col, width=lw)
    # bracos: de pendurados (0 graus = para baixo) a levantados (170 graus)
    up = 10 + 160 * t
    for side in (-1, 1):
        elbow = seg(sh, side * (up * 0.55), 24 * s)
        hand = seg(elbow, side * up, 24 * s)
        d.line([sh, elbow, hand], fill=col, width=lw, joint="curve")
    r = 14 * s
    d.ellipse((head[0] - r, head[1] - r, head[0] + r, head[1] + r), fill=col)
    d.line([(14 * s, 158 * s), ((w - 14) * s, 158 * s)], fill=(60, 70, 90, 255), width=3 * s)
    out = finish(im, w, h).convert("RGB")
    ImageDraw.Draw(out).text((6, 4), f"{k + 1}/{n}", fill=(160, 170, 190), font=ImageFont.load_default(size=14))
    return out


def main():
    boot = ROOT / "assets" / "boot"
    frames = ROOT / "assets" / "rpm_frames"
    boot.mkdir(parents=True, exist_ok=True)
    frames.mkdir(parents=True, exist_ok=True)
    honda_placeholder().save(boot / "honda.png")
    gengar_placeholder().save(boot / "gengar.png")
    n = 6
    for k in range(n):
        figure_frame(k, n).save(frames / f"frame_{k:02d}.png")
    print("Placeholders gravados em", boot, "e", frames)


if __name__ == "__main__":
    main()
