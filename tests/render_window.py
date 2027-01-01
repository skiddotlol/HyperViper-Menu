import struct, sys
from multiprocessing import Pool
from pathlib import Path
import numpy as np
from PIL import Image

out = Path(sys.argv[1])
w, h = map(int, (out / "letters.txt").read_text().split())
letters = np.frombuffer((out / "letters.raw").read_bytes(), np.uint8).reshape(h, w, 4) / 255.0
W, H = 1200, 860
def draw(path):
    data, at, parts = path.read_bytes(), 0, []
    for kind, n in (("f4", 3), ("f4", 2), ("f4", 4), ("i4", 3)):
        count = struct.unpack_from("<I", data, at)[0]
        per = 1 if kind == "i4" else n
        parts.append(np.frombuffer(data, kind, count * per, at + 4).reshape(-1, n))
        at += 4 + count * per * 4
    pos, uv, col, tri = parts
    img = np.zeros((H, W, 3)) + (0.35, 0.45, 0.4)
    p = np.stack([(pos[:, 0] + 0.5) * W, H / 2 - pos[:, 1] * W], 1)
    for a, b, c in tri:
        if a == b: continue
        A, B, C = p[a], p[b], p[c]
        area = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])
        if abs(area) < 1e-6: continue
        x0, x1 = max(0, int(min(A[0], B[0], C[0]) - 0.5)), min(W, int(max(A[0], B[0], C[0]) + 1.5))
        y0, y1 = max(0, int(min(A[1], B[1], C[1]) - 0.5)), min(H, int(max(A[1], B[1], C[1]) + 1.5))
        if x0 >= x1 or y0 >= y1: continue
        X, Y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        v = ((X - A[0]) * (C[1] - A[1]) - (Y - A[1]) * (C[0] - A[0])) / area
        t = ((B[0] - A[0]) * (Y - A[1]) - (B[1] - A[1]) * (X - A[0])) / area
        u = 1 - v - t
        e = 1e-9 if area > 0 else -1e-9
        inside = (u >= -abs(e)) & (v >= -abs(e)) & (t > abs(e))
        if not inside.any(): continue
        mix = lambda q: u[..., None] * q[a] + v[..., None] * q[b] + t[..., None] * q[c]
        T = mix(uv)
        tx, ty = T[..., 0] * w - 0.5, T[..., 1] * h - 0.5
        ix, iy = np.floor(tx).astype(int), np.floor(ty).astype(int)
        fx, fy = (tx - ix)[..., None], (ty - iy)[..., None]
        g = lambda i, j: letters[np.clip(j, 0, h - 1), np.clip(i, 0, w - 1)]
        s = (g(ix, iy) * (1 - fx) + g(ix + 1, iy) * fx) * (1 - fy) + (g(ix, iy + 1) * (1 - fx) + g(ix + 1, iy + 1) * fx) * fy
        color = s * mix(col)
        alpha = np.clip(color[..., 3:], 0, 1) * inside[..., None]
        part = img[y0:y1, x0:x1]
        part[:] = part * (1 - alpha) + np.clip(color[..., :3], 0, 1) * alpha
    Image.fromarray((np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)).save(path.with_suffix(".png"))

if __name__ == "__main__":
    with Pool() as pool:
        pool.map(draw, sorted(out.glob("*.mesh")))
