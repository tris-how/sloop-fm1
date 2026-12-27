#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The Easy Mode with Bluetooth installer: this repository's installer page with bluetooth/'s package inside.
   python3 bluetooth/make.py OUT_DIR        (OUT_DIR/index.html, one file; its source is the branch easy-bluetooth)"""
import base64, hashlib, json, re, sys
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "web"))
import make_site as m
pkg = next(here.glob("*.fwsc"))
raw = pkg.read_bytes()
product = m.product_of(raw)
assert product == "FM-1_700" and b"FELUCCA-LOADER-1" in raw, product
h = (here.parent / "web" / "index_pkg.html").read_text(encoding="utf-8")
def one(a, b, n=1):
    global h
    assert h.count(a) == n, (h.count(a), a)
    h = h.replace(a, b)
lib = "\n".join(m.strip_module((here.parent / "web" / f).read_text(encoding="utf-8")) for f in ("fm1pkg.js", "fm1ota.js"))
one("/*LIB*/", lib)
one("/*META*/", json.dumps({"version": "Easy + Bluetooth", "product": product, "pkg": pkg.name, "sha256": hashlib.sha256(raw).hexdigest()}))
one("<!--LOGO-->", '<b style="font-size:22px">Easy Mode + Bluetooth</b>')
one("<!--STUDIO_GUIDE-->", "")
one("<!--BANNER-->", (here / "banner.html").read_text(encoding="utf-8"))
one("<title>SLOOP installer</title>", "<title>Easy Mode + Bluetooth installer</title>")
one("say(`SLOOP ${meta.version}`)", "say(meta.version)")
h = re.sub(r'  <p class="lead">.*?</p>\n  <div class="tiles">.*?\n  </div>\n', "", h, count=1, flags=re.S)      # (SLOOP's own numbers)
h = re.sub(r'  <a class="ed" href="\.\./editor/".*?</a>\n  <p class="small"><a href="\.\./editor/.*?</p>\n', "", h, count=1, flags=re.S)
h = h.replace('  <p><button id="app" class="ed" hidden data-t="appInstall"></button></p>\n', '  <button id="app" hidden></button>\n')
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
(out / "index.html").write_text(h, encoding="utf-8")
(out / pkg.name).write_bytes(raw)
print("bluetooth:", out, len(h), product)
