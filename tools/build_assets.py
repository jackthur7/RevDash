#!/usr/bin/env python3
"""Converte as artes PNG de assets/ em imagens LVGL (C) em lib/civic_assets/src/images/.

  assets/boot/honda.png, assets/boot/gengar.png  -> RGB565A8 (com transparencia)
  assets/rpm_frames/frame_NN.png (ordem alfabetica) -> RGB565 opaco

As imagens ficam na FLASH (arrays const lidos direto pelo LVGL): nenhum quadro e carregado/decodificado
na RAM. Depois de trocar os PNGs rode:  python tools/build_assets.py
Requer: pip install Pillow pypng lz4  (a ferramenta oficial LVGLImage.py v9.2.2 e baixada e fixada)."""
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT / "tools" / ".cache" / "LVGLImage.py"
TOOL_URL = "https://raw.githubusercontent.com/lvgl/lvgl/v9.2.2/scripts/LVGLImage.py"
OUT = ROOT / "lib" / "civic_assets" / "src" / "images"


def ensure_tool():
    if TOOL.exists():
        return
    TOOL.parent.mkdir(parents=True, exist_ok=True)
    print("Baixando LVGLImage.py (LVGL v9.2.2)...")
    urllib.request.urlretrieve(TOOL_URL, TOOL)


def convert(png: Path, symbol: str, cf: str):
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / f"{symbol}.png"
        shutil.copy(png, src)
        out = Path(tmp) / "out"
        subprocess.run([sys.executable, str(TOOL), "--ofmt", "C", "--cf", cf, "--align", "1",
                        "-o", str(out), str(src)], check=True, stdout=subprocess.DEVNULL)
        shutil.copy(out / f"{symbol}.c", OUT / f"{symbol}.c")
    print(f"  {png.relative_to(ROOT)} -> {symbol}.c ({cf})")


def main():
    ensure_tool()
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.c"):
        old.unlink()
    convert(ROOT / "assets/boot/honda.png", "img_boot_honda", "RGB565A8")
    convert(ROOT / "assets/boot/gengar.png", "img_boot_gengar", "RGB565A8")
    frames = sorted((ROOT / "assets/rpm_frames").glob("frame_*.png"))
    if len(frames) < 2:
        sys.exit("Sao necessarios ao menos 2 quadros em assets/rpm_frames/")
    names = []
    for i, f in enumerate(frames):
        name = f"img_rpm_frame_{i:02d}"
        convert(f, name, "RGB565")
        names.append(name)
    with open(OUT / "rpm_frames_table.c", "w") as fh:
        fh.write("// GERADO por tools/build_assets.py - nao edite.\n")
        fh.write('#include "civic_assets/assets.h"\n\n')
        for n in names:
            fh.write(f"extern const lv_image_dsc_t {n};\n")
        fh.write("\nconst lv_image_dsc_t * const kRpmFrames[] = {\n")
        for n in names:
            fh.write(f"    &{n},\n")
        fh.write("};\n")
        fh.write(f"const uint8_t kRpmFrameCount = {len(names)};\n")
    print(f"{len(names)} quadros de RPM registrados.")


if __name__ == "__main__":
    main()
