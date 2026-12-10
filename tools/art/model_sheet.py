#!/usr/bin/env python3
"""Model sheets: the game's voxel models drawn side by side, for looking them over.

Run the game once with PIONEER_DUMP_VOXELS=<dir> (every unit and building model
it builds is written there as <name>@<look>.vxl), then:

    python3 tools/art/model_sheet.py <dir> out.png [--match TEXT] [--cols N] [--scale S] [--yaw DEG]

Each model is drawn from the game's usual view (from the south-east, 30 degrees
up), faces shaded by a fixed sun, the turret put on the hull at its pivot, with
its name under it. Needs numpy and Pillow.
"""
import argparse
import glob
import math
import os
import struct

import numpy as np
from PIL import Image, ImageDraw


def read_vxl(path):
    b = open(path, 'rb').read()
    o = 0

    def model():
        nonlocal o
        sx, sy, sz = struct.unpack_from('<3i', b, o)
        o += 12
        n = sx * sy * sz
        a = np.frombuffer(b, np.uint8, n, o).reshape(sz, sy, sx) if n else np.zeros((0, 0, 0), np.uint8)
        o += n
        return a

    body = model()
    turret = model()
    px, py = struct.unpack_from('<2f', b, o)
    o += 8
    pal = np.frombuffer(b, np.uint8, 1024, o).reshape(256, 4)
    return body, turret, px, py, pal


def merge(body, turret):
    if turret.size == 0:
        return body
    sz = max(body.shape[0], turret.shape[0])
    sy = max(body.shape[1], turret.shape[1])
    sx = max(body.shape[2], turret.shape[2])
    m = np.zeros((sz, sy, sx), np.uint8)
    m[:body.shape[0], :body.shape[1], :body.shape[2]] = body
    t = turret
    sel = t > 0
    m[:t.shape[0], :t.shape[1], :t.shape[2]][sel] = t[sel]
    return m


def render(vox, pal, scale=4, yaw=-45.0, pitch=30.0):
    """Painter's splat of every visible voxel's three faces (top, two sides) seen from yaw/pitch."""
    zs, ys, xs = np.nonzero(vox)
    if len(xs) == 0:
        return Image.new('RGBA', (8, 8))
    cols = vox[zs, ys, xs]
    # Only voxels with an empty neighbour can be seen.
    pad = np.pad(vox, 1)
    exposed = np.zeros(len(xs), bool)
    for dz, dy, dx in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):
        exposed |= pad[zs + 1 + dz, ys + 1 + dy, xs + 1 + dx] == 0
    zs, ys, xs, cols = zs[exposed], ys[exposed], xs[exposed], cols[exposed]
    a = math.radians(yaw)
    p = math.radians(pitch)
    cx, cy = vox.shape[2] / 2, vox.shape[1] / 2
    X = xs - cx + 0.5
    Y = ys - cy + 0.5
    Z = zs + 0.5
    # Rotate about z, then view: screen u to the right, v down; depth toward the viewer.
    rx = X * math.cos(a) - Y * math.sin(a)
    ry = X * math.sin(a) + Y * math.cos(a)
    u = rx
    v = -Z * math.cos(p) + ry * math.sin(p)
    depth = ry * math.cos(p) + Z * math.sin(p)
    order = np.argsort(depth)
    u0, v0 = u.min() - 1, v.min() - 1
    W = int((u.max() - u0 + 2) * scale)
    H = int((v.max() - v0 + 2) * scale)
    img = np.zeros((H, W, 4), np.uint8)
    zbuf = np.full((H, W), -1e9)
    # Light: the face the voxel shows most (top or a side), shaded.
    pal = pal.copy()
    pal[1, :3], pal[2, :3], pal[3, :3] = (60, 90, 190), (40, 60, 140), (90, 130, 230)  # team colours, as in a game
    rgb = pal[cols, :3].astype(np.float32)
    r = int(math.ceil(scale * 0.75))
    for i in order:
        x0 = int((u[i] - u0) * scale)
        y0 = int((v[i] - v0) * scale)
        z = zs[i]
        top = z + 1 >= vox.shape[0] or vox[z + 1, ys[i], xs[i]] == 0
        shade = 1.0 if top else 0.72 + 0.12 * math.sin(a + (xs[i] % 2) * 0.0)
        c = np.clip(rgb[i] * shade, 0, 255)
        img[max(0, y0 - r):y0 + r, max(0, x0 - r):x0 + r, :3] = c
        img[max(0, y0 - r):y0 + r, max(0, x0 - r):x0 + r, 3] = 255
    return Image.fromarray(img)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dir')
    ap.add_argument('out')
    ap.add_argument('--match', default='')
    ap.add_argument('--only', default='', help='comma list of model names (before the @)')
    ap.add_argument('--cols', type=int, default=6)
    ap.add_argument('--scale', type=float, default=4)
    ap.add_argument('--yaw', type=float, default=-45)
    ap.add_argument('--cell', type=int, default=300)
    a = ap.parse_args()
    files = sorted(f for f in glob.glob(os.path.join(a.dir, '*.vxl')) if all(t in os.path.basename(f) for t in a.match.split(',')))
    if a.only:
        keep = a.only.split(',')
        files = sorted((f for f in files if os.path.basename(f).split('@')[0] in keep),
                       key=lambda f: keep.index(os.path.basename(f).split('@')[0]))
    tiles = []
    for f in files:
        body, turret, _, _, pal = read_vxl(f)
        im = render(merge(body, turret), pal, a.scale, a.yaw)
        im.thumbnail((a.cell - 8, a.cell - 24))
        tiles.append((os.path.basename(f)[:-4], im))
    cols = min(a.cols, max(1, len(tiles)))
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * a.cell, rows * a.cell), (58, 64, 58))
    d = ImageDraw.Draw(sheet)
    for k, (name, im) in enumerate(tiles):
        x, y = (k % cols) * a.cell, (k // cols) * a.cell
        sheet.paste(im, (x + (a.cell - im.width) // 2, y + (a.cell - 20 - im.height) // 2), im)
        d.text((x + 6, y + a.cell - 16), name, fill=(235, 235, 220))
    sheet.save(a.out)
    print(len(tiles), 'models')


if __name__ == '__main__':
    main()
