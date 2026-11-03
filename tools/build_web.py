#!/usr/bin/env python3
"""Embute o editor web (web/editor.html) no firmware/simulador: gzip -> array C em lib/civic_web/src/web_assets.cpp.
Rode apos editar web/editor.html:  python tools/build_web.py"""
import gzip
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
src = (ROOT / "web" / "editor.html").read_bytes()
gz = gzip.compress(src, compresslevel=9, mtime=0)
rows = []
for i in range(0, len(gz), 20):
    rows.append("  " + ",".join(f"0x{b:02x}" for b in gz[i:i + 20]))
out = ROOT / "lib" / "civic_web" / "src" / "web_assets.cpp"
out.write_text(
    "// GERADO por tools/build_web.py a partir de web/editor.html - nao edite.\n"
    '#include "civic/webasset.h"\n\nnamespace civic {\nnamespace {\n'
    f"const uint8_t kEditorGz[{len(gz)}] = {{\n" + ",\n".join(rows) + "\n};\n}  // namespace\n\n"
    f"WebAsset webEditorAsset() {{\n  WebAsset a;\n  a.data = kEditorGz;\n  a.len = {len(gz)};\n  a.gzip = true;\n  return a;\n}}\n\n}}  // namespace civic\n"
)
print(f"editor.html {len(src)} B -> gzip {len(gz)} B ({out.relative_to(ROOT)})")
