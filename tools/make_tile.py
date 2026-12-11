#!/usr/bin/env python3
"""Draws the radio wheel tile (a ghost with a music note) as a 256x256 RGBA PNG.

Original artwork generated from code, standard library only:
    python3 tools/make_tile.py assets/station_tile.png
"""
import math
import struct
import sys
import zlib

W = H = 256
SS = 4  # supersampling per axis, for smooth edges


def ghost(x, y):
    """Signed test: True inside the ghost body (head circle + body + wavy hem)."""
    cx, cy, r = 128.0, 104.0, 62.0
    if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
        return True
    if cx - r <= x <= cx + r and cy <= y:
        hem = 196.0 + 10.0 * math.cos((x - (cx - r)) / (2 * r) * 3 * 2 * math.pi)
        return y <= hem
    return False


def eye(x, y):
    for ex in (106.0, 150.0):
        if ((x - ex) / 9.0) ** 2 + ((y - 102.0) / 14.0) ** 2 <= 1.0:
            return True
    return False


def note(x, y):
    # A beamed eighth-note pair, upper right, drawn in the accent colour.
    heads = [(176.0, 214.0), (214.0, 202.0)]
    for hx, hy in heads:
        dx, dy = x - hx, y - hy
        a = math.radians(-20)
        u = dx * math.cos(a) - dy * math.sin(a)
        v = dx * math.sin(a) + dy * math.cos(a)
        if (u / 12.0) ** 2 + (v / 8.5) ** 2 <= 1.0:
            return True
    if 185.0 <= x <= 190.0 and 150.0 <= y <= 212.0:
        return True
    if 223.0 <= x <= 228.0 and 138.0 <= y <= 200.0:
        return True
    # beam from (185,150) to (228,138), 9 px thick
    if 185.0 <= x <= 228.0:
        top = 150.0 + (x - 185.0) * (138.0 - 150.0) / (228.0 - 185.0)
        if top <= y <= top + 9.0:
            return True
    return False


def background(x, y):
    # Rounded square, deep violet to midnight blue.
    rr, m = 36.0, 4.0
    qx = max(m + rr - x, 0.0, x - (W - m - rr))
    qy = max(m + rr - y, 0.0, y - (H - m - rr))
    if qx * qx + qy * qy > rr * rr:
        return None
    t = y / H
    return (int(74 + (18 - 74) * t), int(32 + (24 - 32) * t), int(140 + (72 - 140) * t))


def pixel(px, py):
    acc = [0.0, 0.0, 0.0, 0.0]
    for sy in range(SS):
        for sx in range(SS):
            x = px + (sx + 0.5) / SS
            y = py + (sy + 0.5) / SS
            bg = background(x, y)
            if bg is None:
                continue
            col = bg
            if ghost(x, y):
                col = (24, 18, 48) if eye(x, y) else (244, 242, 255)
            if note(x, y):
                col = (255, 196, 64)
            acc[0] += col[0]
            acc[1] += col[1]
            acc[2] += col[2]
            acc[3] += 255
    n = SS * SS
    a = acc[3] / n
    if a == 0:
        return (0, 0, 0, 0)
    k = 255.0 / acc[3]
    return (int(acc[0] * k), int(acc[1] * k), int(acc[2] * k), int(a))


def main(path):
    rows = bytearray()
    for y in range(H):
        rows.append(0)
        for x in range(W):
            rows.extend(pixel(x, y))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "station_tile.png")
