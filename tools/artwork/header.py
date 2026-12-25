#!/usr/bin/env python3
"""Header art: two streams of electrons with opposite orbital motion separating,
an abstract take on the orbital Hall effect. Needs numpy and cairocffi."""
import sys
import numpy as np, cairocffi as cairo
RED, BLUE, WINE = (0.76,0.55,0.24), (0.16,0.38,0.52), (0.38,0.45,0.50)

def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * t * (t * (6 * t - 15) + 10)

def draw(name, W, H, spread, radius, x0, pitch, mid):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H); c = cairo.Context(s)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    x = np.linspace(-0.05 * W, 1.1 * W, 2600)
    n = 18
    for sign, color in ((1, BLUE), (-1, RED)):
        split = smooth(x, (x0 - 0.04) * W, 0.98 * W)
        grow = smooth(x, (x0 - 0.12) * W, 0.90 * W)
        cy = H * mid + sign * spread * H * split + 0.02 * H * np.sin(x / W * 7)
        R = H * (0.012 + radius * grow)
        phase = 2 * np.pi * (x / pitch) * (0.35 + 0.65 * grow)
        for i in range(n):
            a = sign * phase + 2 * np.pi * i / n
            px = x + 0.55 * R * np.cos(a)
            py = cy + R * np.sin(a)
            depth = 0.5 + 0.5 * np.cos(a + 0.9)
            fade = smooth(x, (x0 - 0.16) * W, (x0 + 0.24) * W)
            k = 13
            for j in range(0, len(x) - k, k):
                al = fade[j] * (0.10 + 0.42 * depth[j] ** 2)
                if al < 0.01: continue
                mix = grow[j]
                c.set_source_rgba(*[WINE[q] * (1 - mix) + color[q] * mix for q in range(3)], al)
                c.set_line_width((0.6 + 1.0 * depth[j]) * 1.25)
                c.move_to(px[j], py[j])
                for m in range(j + 1, j + k + 1): c.line_to(px[m], py[m])
                c.stroke()
    s.write_to_png(name)
draw("header.png", 2880, 640, 0.215, 0.165, 0.65, 520, 0.57)
