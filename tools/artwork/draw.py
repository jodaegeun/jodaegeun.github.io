#!/usr/bin/env python3
"""Renders the three research illustrations into images/.
Needs gcc and Pillow. Run from the site folder: python3 tools/artwork/draw.py"""
import os, subprocess, tempfile
from pathlib import Path
import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / "images"
W, H, SAMPLES = 1320, 1100, 3
THEMES = [("", {}, (255, 255, 255)), ("-dark", {"DARK": "1"}, (28, 34, 39))]   # file ending, setting, page colour

with tempfile.TemporaryDirectory() as tmp:
    binary = f"{tmp}/render"
    subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", str(HERE / "render.c"), "-o", binary, "-lm"], check=True)
    for ending, setting, page in THEMES:
        for scene, name, extra in [(1, "orbitronics", []), (2, "altermagnets", ["sheet"]), (3, "multipoles", [])]:
            with open(f"{tmp}/out.ppm", "wb") as f:
                subprocess.run([binary, str(scene), str(W), str(H), str(SAMPLES), *extra], stdout=f, env=dict(os.environ, **setting), check=True)
            picture = np.asarray(Image.open(f"{tmp}/out.ppm")).astype(np.float32)
            if scene != 2:  # let the picture run out softly into the page
                ramp = lambda n: np.clip(np.minimum(np.arange(n), np.arange(n)[::-1]) / (0.09 * W), 0, 1) ** 1.3
                mask = (ramp(W)[None, :] * ramp(H)[:, None])[..., None]
                picture = np.array(page, np.float32) * (1 - mask) + picture * mask
            Image.fromarray(np.uint8(np.clip(picture + 0.5, 0, 255))).save(OUT / f"{name}{ending}.jpg", quality=92, progressive=True)
