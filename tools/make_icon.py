#!/usr/bin/env python3
# dod3-save-editor -- MIT License.
# Draws assets/app.ico: the same six-petal flower the UI draws (ui_theme.cpp),
# on an obsidian rounded square. Needs Pillow. The .ico is committed; run this
# only to change it.
import math, os, sys
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "app.ico")
S = 1024  # drawn large, scaled down

def bezier(p0, p1, p2, p3, n=40):
    pts = []
    for i in range(n + 1):
        t = i / n
        u = 1 - t
        pts.append((u**3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t**3 * p3[0],
                    u**3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t**3 * p3[1]))
    return pts

def petal(c, r0, r1, hw, a):
    ca, sa = math.cos(a), math.sin(a)
    P = lambda al, ac: (c[0] + ca * al - sa * ac, c[1] + sa * al + ca * ac)
    mid = r0 + (r1 - r0) * 0.45
    return (bezier(P(r0, 0), P(mid * 0.85, hw), P(r1 * 0.85, hw * 0.9), P(r1, 0)) +
            bezier(P(r1, 0), P(r1 * 0.85, -hw * 0.9), P(mid * 0.85, -hw), P(r0, 0)))

def main():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img, "RGBA")
    d.rounded_rectangle((24, 24, S - 24, S - 24), radius=200, fill=(14, 14, 18, 255), outline=(184, 37, 56, 255), width=18)
    c, r = (S / 2, S / 2), S * 0.40
    for i in range(6):
        a = (i + 0.5) * math.pi / 3 - math.pi / 2
        d.polygon(petal(c, r * 0.18, r * 0.82, r * 0.26, a), fill=(132, 26, 42, 255))
    for i in range(6):
        a = i * math.pi / 3 - math.pi / 2
        d.polygon(petal(c, r * 0.14, r, r * 0.30, a), fill=(214, 52, 71, 235), outline=(240, 110, 120, 255))
    d.ellipse((c[0] - r * 0.17, c[1] - r * 0.17, c[0] + r * 0.17, c[1] + r * 0.17), fill=(201, 164, 92, 255))
    sizes = [(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)]
    img.resize((256, 256), Image.LANCZOS).save(OUT, sizes=sizes)
    print("wrote", os.path.normpath(OUT))

if __name__ == "__main__":
    sys.exit(main())
