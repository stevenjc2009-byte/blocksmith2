"""Row 9-13: reads the game's QR codes with two decoders that share no code
with it (OpenCV's QRCodeDetectorAruco (the older QRCodeDetector misses a few valid version-2 codes that zbar, quirc and the Aruco one all read) and zbar through pyzbar).

  py -3 -P tools/qr_check.py codes <workdir> [count]
      builds tools/qr_render.c, writes count (200) seeds' codes three ways
      (normal, damage, badformat) and checks: every normal and damaged code
      reads back as exactly its text in BOTH decoders; no code with wrong
      format bits reads as its text in either. Exit 1 on any miss.

  py -3 -P tools/qr_check.py shot <png> [x y w h]
      reads a screenshot (or a region of it) and prints what each decoder
      sees. Exit 1 if neither reads anything.

Needs: opencv-python, numpy, pillow, pyzbar (py -3 -m pip install --user ...).
"""
import os
import subprocess
import sys

import cv2
import numpy as np
from PIL import Image
from pyzbar import pyzbar

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = ["tools/qr_render.c", "source/qr.c", "source/qr_data.c", "source/qr_penalty.c",
       "source/seedqr.c", "source/font.c", "source/framebuffer.c", "source/seed.c",
       "source/png_write.c", "source/save_crc.c"]


def read_cv(img_bgr):
    text, _pts, _ = cv2.QRCodeDetectorAruco().detectAndDecode(img_bgr)
    return text or None


def read_zbar(img_bgr):
    rgb = Image.fromarray(cv2.cvtColor(img_bgr, cv2.COLOR_BGR2RGB))
    found = pyzbar.decode(rgb, symbols=[pyzbar.ZBarSymbol.QRCODE])
    return found[0].data.decode("latin-1") if found else None


def build(workdir):
    exe = os.path.join(workdir, "qr_render.exe")
    cmd = ["gcc", "-std=c11", "-O1", "-Wall", "-Iinclude"] + SRC + ["-o", exe]
    subprocess.run(cmd, cwd=ROOT, check=True)
    return exe


def render(exe, workdir, mode, count, scale):
    out = os.path.join(workdir, mode)
    os.makedirs(out, exist_ok=True)
    subprocess.run([exe, out, str(count), mode, str(scale)], check=True)
    items = []
    with open(os.path.join(out, "manifest.txt")) as f:
        for line in f:
            name, text = line.rstrip("\n").split(" ", 1)
            items.append((os.path.join(out, name), text))
    return items


def run_set(items):
    hit = {"opencv": 0, "zbar": 0}
    wrong = {"opencv": 0, "zbar": 0}
    for path, text in items:
        img = cv2.imread(path)
        for name, fn in (("opencv", read_cv), ("zbar", read_zbar)):
            got = fn(img)
            if got == text:
                hit[name] += 1
            elif got is not None:
                wrong[name] += 1
    return hit, wrong


def codes(workdir, count):
    os.makedirs(workdir, exist_ok=True)
    exe = build(workdir)
    ok = True
    for mode in ("normal", "damage"):
        items = render(exe, workdir, mode, count, 8)
        hit, wrong = run_set(items)
        print(f"{mode:9} {len(items)} codes: " + ", ".join(f"{k} read {v}" for k, v in hit.items())
              + f" (read as something else: {sum(wrong.values())})")
        if any(v != len(items) for v in hit.values()):
            ok = False
    items = render(exe, workdir, "badformat", count, 8)
    hit, wrong = run_set(items)
    print(f"badformat {len(items)} codes: " + ", ".join(f"{k} read as the text {v}" for k, v in hit.items()))
    if any(v != 0 for v in hit.values()):
        ok = False
    return ok


def shot(path, box):
    img = cv2.imread(path)
    if box:
        x, y, w, h = box
        img = img[y:y + h, x:x + w]
    got = False
    for name, fn in (("opencv", read_cv), ("zbar", read_zbar)):
        text = fn(img)
        print(f"{name}: {text!r}")
        got = got or text is not None
    return got


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "codes":
        sys.exit(0 if codes(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 200) else 1)
    if len(sys.argv) >= 3 and sys.argv[1] == "shot":
        rest = [int(v) for v in sys.argv[3:7]]
        sys.exit(0 if shot(sys.argv[2], rest or None) else 1)
    print(__doc__)
    sys.exit(2)
