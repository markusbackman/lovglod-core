#!/usr/bin/env python3
"""Packar adminsidans filer i web/ till src/admin_assets.h.

    python3 tools/embed.py           skriv om headern
    python3 tools/embed.py --check   fel om den inte stämmer med web/

Headern ligger i repot, så att projekten slipper ett extra byggsteg.
"""
import gzip, hashlib, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "src/admin_assets.h"
ASSETS = [
    ("/", "index.html", "text/html; charset=utf-8"),
    ("/admin.css", "admin.css", "text/css; charset=utf-8"),
    ("/admin.js", "admin.js", "text/javascript; charset=utf-8"),
]


def etag(raw):
    return hashlib.sha1(raw).hexdigest()[:16]


def build():
    out = ["#pragma once", "// Genererad av tools/embed.py ur web/. Ändra inte här.", '#include "portal.h"', ""]
    table = []
    for url, name, ctype in ASSETS:
        raw = (ROOT / "web" / name).read_bytes()
        gz = gzip.compress(raw, 9, mtime=0)
        sym = re.sub(r"\W", "_", name).upper() + "_GZ"
        out.append(f"static const uint8_t {sym}[] PROGMEM = {{  // {len(raw)} byte, {len(gz)} packat")
        out += ["  " + ",".join(map(str, gz[i:i + 32])) + "," for i in range(0, len(gz), 32)]
        out.append("};")
        table.append(f'  {{"{url}", "{ctype}", {sym}, sizeof({sym}), "\\"{etag(raw)}\\""}},')
    return "\n".join(out + ["static const WebAsset ADMIN_ASSETS[] = {"] + table + ["};",
                     f"static const size_t ADMIN_ASSET_COUNT = {len(ASSETS)};", ""])


if "--check" in sys.argv:
    # Jämför innehållet, inte byten: gzip skiljer mellan zlib-versioner.
    have = OUT.read_text()
    stale = [n for _, n, _ in ASSETS if etag((ROOT / "web" / n).read_bytes()) not in have]
    if stale:
        sys.exit(f"src/admin_assets.h är gammal ({', '.join(stale)}). Kör python3 tools/embed.py")
else:
    OUT.write_text(build())
