#!/usr/bin/env python3
# dod3-save-editor -- MIT License.
# Cuts the user's emotion sprite sheets in design/ into keyed, normalized
# frames and packs one atlas per mascot into assets/mascot/:
#   zero_atlas.png, bloom_atlas.png, zero_pixel.png, sprites_meta.h
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
D = ROOT / "design"
OUT = ROOT / "assets" / "mascot"
FRAME_H = 200          # canvas height of one frame in the atlas


def bg_colour(a):
    c = np.concatenate([a[:8, :8].reshape(-1, 3), a[-8:, -8:].reshape(-1, 3), a[:8, -8:].reshape(-1, 3)])
    return np.median(c, axis=0)


def components(mask):
    h, w = mask.shape
    lab = np.zeros((h, w), np.int32)
    comps = []
    n = 0
    for y in range(h):
        for x in range(w):
            if mask[y, x] and not lab[y, x]:
                n += 1
                q = deque([(y, x)])
                lab[y, x] = n
                ys = [y]; xs = [x]; cnt = 0
                while q:
                    cy, cx = q.popleft()
                    cnt += 1
                    ys.append(cy); xs.append(cx)
                    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        ny, nx = cy + dy, cx + dx
                        if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not lab[ny, nx]:
                            lab[ny, nx] = n
                            q.append((ny, nx))
                comps.append((cnt, min(ys), min(xs), max(ys), max(xs)))
    return comps


def flood_bg(bgmask):
    """True where background is connected to the border (binary propagation)."""
    out = np.zeros_like(bgmask)
    out[0, :] = bgmask[0, :]; out[-1, :] = bgmask[-1, :]
    out[:, 0] = bgmask[:, 0]; out[:, -1] = bgmask[:, -1]
    while True:
        g = out.copy()
        g[1:, :] |= out[:-1, :]; g[:-1, :] |= out[1:, :]
        g[:, 1:] |= out[:, :-1]; g[:, :-1] |= out[:, 1:]
        g &= bgmask
        if (g == out).all():
            return out
        out = g


def cut(sheet, rows, cols, r, c, pad=6, margin=48):
    im = Image.open(D / sheet).convert("RGB")
    W, H = im.size
    cw, ch = W / cols, H / rows
    # a little wider than the grid cell: effects (the kick's impact lines)
    # may cross the boundary; strays far from the character are dropped below
    box = (max(0, int(c * cw) - margin), int(r * ch), min(W, int((c + 1) * cw) + margin), int((r + 1) * ch))
    cell = np.array(im.crop(box)).astype(np.int16)
    bg = bg_colour(np.array(im).astype(np.int16))
    dist = np.abs(cell - bg).sum(axis=2)
    # drop the label/emoji: small-scale components above the character
    k = 4
    small = dist[::k, ::k] > 40
    comps = components(small)
    comps.sort(reverse=True)
    main = comps[0]
    for cnt, y0, x0, y1, x1 in comps[1:]:
        if y1 < main[1] + 2:   # entirely above the character's top
            cell[y0 * k:(y1 + 1) * k + k, x0 * k:(x1 + 1) * k + k] = bg
        elif cnt < 3:
            cell[y0 * k:(y1 + 1) * k + k, x0 * k:(x1 + 1) * k + k] = bg   # specks
        else:
            gap = max(main[2] - x1, x0 - main[4], 0)
            if gap > 10:   # belongs to the neighbouring cell
                cell[y0 * k:(y1 + 1) * k + k, x0 * k:(x1 + 1) * k + k] = bg
    dist = np.abs(cell - bg).sum(axis=2)
    outside = flood_bg(dist <= 24)
    alpha = np.where(outside, 0, 255).astype(np.uint8)
    alpha[:max(0, main[1] * k - k)] = 0        # nothing above the character's top survives
    am = Image.fromarray(alpha).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(1.0))
    rgba = np.dstack([np.clip(cell, 0, 255).astype(np.uint8), np.array(am)])
    img = Image.fromarray(rgba, "RGBA")
    a = np.array(img)[:, :, 3]
    ys, xs = np.where(a > 10)
    img = img.crop((max(0, xs.min() - pad), max(0, ys.min() - pad), xs.max() + pad + 1, ys.max() + pad + 1))
    return img


def body_width(img):
    a = np.array(img)[:, :, 3] > 128
    return float(a.sum(axis=1).max())


def head_anchor(img):
    """x of the head centre (upper 55% of opaque pixels), bottom y."""
    a = np.array(img)[:, :, 3] > 128
    ys, xs = np.where(a)
    top, bot = ys.min(), ys.max()
    sel = ys < top + (bot - top) * 0.55
    return float(np.median(xs[sel])), float(bot)


def pack(frames, scale_ref_h, name):
    """frames: list of (key, img, rel_scale). Normalize to one canvas, bottom/head aligned."""
    scaled = []
    for key, img, rel in frames:
        s = FRAME_H * 0.90 / scale_ref_h * rel
        im = img.resize((max(1, round(img.width * s)), max(1, round(img.height * s))), Image.LANCZOS)
        ax, by = head_anchor(im)
        scaled.append((key, im, ax, by))
    left = max(ax for _, _, ax, _ in scaled)
    right = max(im.width - ax for _, im, ax, _ in scaled)
    fw = int(np.ceil(left + right)) + 4
    fh = max(FRAME_H, int(np.ceil(max(by for *_, by in scaled))) + 4)
    ax_canvas = left + 2
    atlas = Image.new("RGBA", (fw * len(scaled), fh), (0, 0, 0, 0))
    for i, (key, im, ax, by) in enumerate(scaled):
        x = round(i * fw + ax_canvas - ax)
        y = round(fh - 2 - by)
        assert x >= i * fw and y >= 0, (key, x, y)
        atlas.alpha_composite(im, (x, y))
    atlas.save(OUT / f"{name}_atlas.png", optimize=True)
    return [k for k, *_ in scaled], fw, fh, ax_canvas / fw


def filled(mask):
    """Binary hole filling (background = connected to the padded border)."""
    pad = np.pad(mask, 1)
    out = flood_bg(~pad)
    return ~out[1:-1, 1:-1]


def iris_split(cell, y_max=150):
    """Remove the pupils of the two round eyes from `cell` (RGBA array).
    Returns (base, pupil_layer, eyes) where eyes = [(x0,y0,x1,y1,mx,my)] per eye."""
    c = cell.astype(int)
    r, g, b, a = c[..., 0], c[..., 1], c[..., 2], c[..., 3]
    gold = (a > 200) & (r > 170) & (g > 130) & (b > 60) & (r - b > 40)
    gold[y_max:] = False
    comps = components(gold)
    comps.sort(reverse=True)
    comps = sorted(comps[:2], key=lambda t: t[2])          # left eye, right eye
    base = cell.copy()
    layer = np.zeros_like(cell)
    eyes = []
    for cnt, y0, x0, y1, x1 in comps:
        box = np.zeros(gold.shape, bool)
        box[y0:y1 + 1, x0:x1 + 1] = True
        ring = gold & box
        fill = filled(ring)
        hole = fill & ~ring
        ys, xs = np.where(hole)
        px0, px1, py0, py1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        avg = np.median(c[ring][:, :3], axis=0).astype(np.uint8)
        layer[hole] = cell[hole]
        base[hole] = (*avg, 255)
        ix0, ix1, iy0, iy1 = x0, x1 + 1, y0, y1 + 1
        mx = max(0.0, min(px0 - ix0, ix1 - px1) + 0.5)
        my = max(0.0, min(py0 - iy0, iy1 - py1) + 0.5)
        eyes.append((px0 - 1, py0 - 1, px1 + 1, py1 + 1, mx, my))
    return base, layer, eyes


def body_circle(cell):
    a = cell[..., 3] > 96
    rows = a[100:].sum(axis=1)
    cy = 100 + int(np.argmax(rows))
    xs = np.where(a[cy])[0]
    return (xs.min() + xs.max() + 1) / 2.0, float(cy), (xs.max() - xs.min() + 1) / 2.0


def soft_smile(calm, cx=96.0, cy=150.5, hw=8.0, depth=3.4, thick=2.5):
    """A copy of the calm frame whose little frown is replaced by a gentle closed-mouth smile."""
    out = calm.copy()
    H, W = out.shape[:2]
    y0, y1, x0, x1 = 146, 160, 84, 110
    dark = (out[..., 3] > 100) & (out[..., :3].astype(int).sum(axis=2) < 150)
    m = np.zeros((H, W), bool)
    m[y0:y1, x0:x1] = dark[y0:y1, x0:x1]
    # grow by one pixel to take the anti-aliased rim with it
    g = m.copy()
    g[1:] |= m[:-1]; g[:-1] |= m[1:]; g[:, 1:] |= m[:, :-1]; g[:, :-1] |= m[:, 1:]
    top, bot = 143, 163
    for x in range(x0, x1):
        col = g[:, x]
        if not col.any():
            continue
        for y in range(y0, y1):
            if g[y, x]:
                t = (y - top) / float(bot - top)
                out[y, x] = np.round(out[top, x] * (1 - t) + out[bot, x] * t).astype(np.uint8)
    # the smile: a supersampled parabola with round ends, outline colour
    ss = 8
    yy, xx = np.mgrid[y0 * ss:y1 * ss, x0 * ss:x1 * ss]
    X = (xx + 0.5) / ss; Y = (yy + 0.5) / ss
    curve = cy + depth * (1.0 - ((X - cx) / hw) ** 2)
    ink = (np.abs(Y - curve) < thick / 2) & (np.abs(X - cx) <= hw)
    for ex in (cx - hw, cx + hw):
        ink |= (X - ex) ** 2 + (Y - (cy)) ** 2 < (thick / 2) ** 2
    cov = ink.reshape(y1 - y0, ss, x1 - x0, ss).mean(axis=(1, 3))
    col = np.array([14, 12, 18], float)
    for y in range(y0, y1):
        for x in range(x0, x1):
            a = cov[y - y0, x - x0]
            if a > 0.0:
                out[y, x, :3] = np.round(out[y, x, :3] * (1 - a) + col * a).astype(np.uint8)
    return out


def bloom_extras(bw, bh, bk):
    """Append cheerful idle, feet-less carried frames, the feet, and pupil layers to the Bloom atlas."""
    path = OUT / "bloom_atlas.png"
    atlas = np.array(Image.open(path))
    cells = [atlas[:, i * bw:(i + 1) * bw].copy() for i in range(len(bk))]
    calm, smile, cat, scared = (cells[bk.index(n)] for n in ("calm", "smile", "cat", "scared"))
    # soft smile (like the emoji): calm eyes, the frown erased, a small closed-mouth smile line drawn in her style
    cheer = soft_smile(calm)
    # feet-less bodies and a feet band
    ccx, ccy, cr = body_circle(smile)
    yy, xx = np.mgrid[0:bh, 0:bw]
    d = np.sqrt((xx - ccx) ** 2 + (yy - ccy) ** 2)
    outside = (d > cr + 2.0) & (yy > ccy)
    def nofeet(cell):
        o = cell.copy()
        o[outside & (yy > ccy + 0.55 * cr)] = 0
        return o
    band = smile.copy()
    band[yy <= ccy + 0.70 * cr] = 0
    # pupils
    base_c, lay_c, eyes_c = iris_split(calm)
    cheer_b, _, _ = iris_split(cheer)
    base_s, lay_s, eyes_s = iris_split(scared)
    cells[bk.index("calm")] = base_c
    cells[bk.index("scared")] = base_s
    angry = cells[bk.index("angry")]
    extra = [("cheer", cheer_b), ("smile_nf", nofeet(smile)), ("cat_nf", nofeet(cat)), ("feet", band),
             ("pup_calm", lay_c), ("pup_scared", lay_s), ("angry_nf", nofeet(angry)), ("scared_nf", nofeet(base_s))]
    # the flower and stem (above the body circle): where a press grabs her by the flower
    fcx, fcy, fr = body_circle(calm)
    fa = calm[..., 3] > 96
    top = int(round(fcy - fr))
    ys, xs = np.where(fa[:top + 6])
    flower = (float(xs.min()), float(ys.min()), float(xs.max() + 1), float(top + 6))
    names = list(bk) + [n for n, _ in extra]
    cells += [c for _, c in extra]
    out = np.concatenate(cells, axis=1)
    Image.fromarray(out, "RGBA").save(path, optimize=True)
    return names, eyes_c, eyes_s, flower


def key_screenshot(path):
    a = np.array(Image.open(path).convert("RGB")).astype(np.int16)
    bg = np.median(np.concatenate([a[:, :3].reshape(-1, 3), a[:3, :].reshape(-1, 3)]), axis=0)
    dist = np.abs(a - bg).sum(axis=2)
    outside = flood_bg(dist <= 26)
    alpha = np.where(outside, 0, 255).astype(np.uint8)
    comps = components(alpha > 0)
    comps.sort(reverse=True)
    _, y0, x0, y1, x1 = comps[0]                          # keep the character, drop stray letter strokes
    a, alpha = a[y0:y1 + 1, x0:x1 + 1], alpha[y0:y1 + 1, x0:x1 + 1]
    img = Image.fromarray(np.dstack([a.astype(np.uint8), alpha]), "RGBA")
    return img.crop(img.getbbox())


def pixelate(img, target_h, block):
    """Low-res nearest-neighbour look, baked so the GPU's linear filter cannot blur it."""
    w = max(1, round(img.width * target_h / img.height))
    small = img.resize((w, target_h), Image.BOX)
    a = np.array(small)
    a[:, :, 3] = np.where(a[:, :, 3] > 110, 255, 0)
    small = Image.fromarray(a, "RGBA")
    return small.resize((w * block, target_h * block), Image.NEAREST)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    zb = "zero-emotions-sheet-b.jpg"
    zero = [("calm", cut(zb, 2, 4, 0, 0)), ("smile", cut(zb, 2, 4, 0, 1)), ("cat", cut(zb, 2, 4, 0, 2)),
            ("tongue", cut(zb, 2, 4, 0, 3)), ("angry", cut(zb, 2, 4, 1, 0)), ("kick", cut(zb, 2, 4, 1, 1)),
            ("sad", cut(zb, 2, 4, 1, 2)), ("scared", cut(zb, 2, 4, 1, 3))]
    ref = zero[0][1].height
    zk, zw, zh, zax = pack([(k, im, 1.0) for k, im in zero], ref, "zero")

    bs = "bloom-emotions-sheet.jpg"
    bloom = [("calm", cut(bs, 2, 4, 0, 0)), ("smile", cut(bs, 2, 4, 0, 1)), ("cat", cut(bs, 2, 4, 0, 2)),
             ("tongue", cut(bs, 2, 4, 0, 3)), ("angry", cut(bs, 2, 4, 1, 0)), ("kick", cut(bs, 2, 4, 1, 1)),
             ("sad", cut(bs, 2, 4, 1, 2)), ("scared", cut(bs, 2, 4, 1, 3))]
    bx = "bloom-extra-dead-plea-dizzy.jpg"
    extra = [("dead", cut(bx, 1, 3, 0, 0)), ("plea", cut(bx, 1, 3, 0, 1)), ("dizzy", cut(bx, 1, 3, 0, 2))]
    bref = bloom[0][1].height
    frames = [(k, im, 1.0) for k, im in bloom]
    for k, im in extra:   # different sheet resolution: match the calm frame's height
        frames.append((k, im, im.height and bref / im.height * 1.0))
    # different sheet resolution: match the calm frame's body width
    bwid = body_width(bloom[0][1])
    frames = [(k, im, r if k not in ("dead", "plea", "dizzy") else bwid / body_width(im))
              for k, im, r in frames]
    bk, bw, bh, bax = pack(frames, bref, "bloom")

    bk, eyes_c, eyes_s, flower = bloom_extras(bw, bh, bk)

    # pixel easter eggs: the v1.2 "stoned" Zero (a screenshot crop of 1.2.0) and Bloom's x_x frame
    zp = key_screenshot(D / "zero-v120-full.png")
    pixelate(zp, 36, 5).save(OUT / "zero_pixel.png", optimize=True)
    dead = Image.open(OUT / "bloom_atlas.png").crop((bk.index("dead") * bw, 0, (bk.index("dead") + 1) * bw, bh))
    dead = dead.crop(dead.getbbox())
    pixelate(dead, 44, 4).save(OUT / "bloom_pixel.png", optimize=True)

    with open(OUT / "sprites_meta.h", "w") as f:
        f.write("/* Generated by tools/cut_sprites.py. Do not edit by hand. */\n#pragma once\n")
        f.write(f"#define DOD3SE_ZERO_FRAME_W {zw}\n#define DOD3SE_ZERO_FRAME_H {zh}\n#define DOD3SE_ZERO_FRAMES {len(zk)}\n")
        f.write(f"#define DOD3SE_ZERO_ANCHOR_X {zax:.4f}f\n")
        f.write(f"#define DOD3SE_BLOOM_FRAME_W {bw}\n#define DOD3SE_BLOOM_FRAME_H {bh}\n#define DOD3SE_BLOOM_FRAMES {len(bk)}\n")
        f.write(f"#define DOD3SE_BLOOM_ANCHOR_X {bax:.4f}f\n")
        f.write("/* frame order: " + " ".join(zk) + " | " + " ".join(bk) + " */\n")
        def macro(name, eyes):
            body = ",".join("{" + ",".join(f"{v:.1f}f" for v in e) + "}" for e in eyes)
            f.write(f"#define {name} {{{body}}}\n")
        macro("DOD3SE_BLOOM_EYES_CALM", eyes_c)
        macro("DOD3SE_BLOOM_EYES_SCARED", eyes_s)
        f.write("#define DOD3SE_BLOOM_FLOWER {" + ",".join(f"{v:.1f}f" for v in flower) + "}\n")
    for p in ("zero_atlas.png", "bloom_atlas.png", "zero_pixel.png", "bloom_pixel.png"):
        print(p, Image.open(OUT / p).size, (OUT / p).stat().st_size)
    print("zero", zk, zw, zh, zax, "bloom", bk, bw, bh, bax)


if __name__ == "__main__":
    main()
