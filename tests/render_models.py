import sys
import numpy as np
from PIL import Image, ImageDraw

W, H = 760, 700
def draw(spec):
    file, eye, to, zoom = spec.split(':'); eye, to = (np.array([float(v) for v in x.split(',')]) for x in (eye, to)); zoom = float(zoom)
    f = to - eye; f /= np.linalg.norm(f); x = np.cross([0, 1, 0], f); x /= np.linalg.norm(x); y = np.cross(f, x)
    img, depth = np.full((H, W, 3), (70, 76, 86), np.uint8), np.full((H, W), 1e9)
    data, o = open(file, 'rb').read(), 0
    while o < len(data):
        n, m, pw, ph = np.frombuffer(data, 'u4', 4, o).astype(int); tint = np.frombuffer(data, 'f4', 4, o + 16)[:3]; o += 32
        at = np.frombuffer(data, 'f4', n * 3, o).reshape(-1, 3); o += n * 12; uv = np.frombuffer(data, 'f4', n * 2, o).reshape(-1, 2); o += n * 8
        tri = np.frombuffer(data, 'i4', m, o).reshape(-1, 3); o += m * 4; pic = np.frombuffer(data, 'u1', pw * ph * 4, o).reshape(ph, pw, 4); o += pw * ph * 4
        d = at - eye; z = d @ f; sx, sy = W / 2 + d @ x / z * zoom, H / 2 - d @ y / z * zoom
        for a, b, c in tri:
            X, Y = sx[[a, b, c]], sy[[a, b, c]]; area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0])
            if area <= 0 or min(z[[a, b, c]]) < .02: continue
            x0, x1, y0, y1 = max(0, int(X.min())), min(W - 1, int(X.max()) + 1), max(0, int(Y.min())), min(H - 1, int(Y.max()) + 1)
            if x0 > x1 or y0 > y1: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
            u = ((gx - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (gy - Y[0])) / area; v = ((X[1] - X[0]) * (gy - Y[0]) - (gx - X[0]) * (Y[1] - Y[0])) / area; w = 1 - u - v
            q = (u >= -1e-6) & (v >= -1e-6) & (w >= -1e-6); zz = w * z[a] + u * z[b] + v * z[c]; part = depth[y0:y1+1, x0:x1+1]; q &= zz < part
            if not q.any(): continue
            part[q] = zz[q]; t = w[..., None] * uv[a] + u[..., None] * uv[b] + v[..., None] * uv[c]
            col = pic[np.clip((t[..., 1] * ph).astype(int), 0, ph - 1), np.clip((t[..., 0] * pw).astype(int), 0, pw - 1), :3] * tint
            img[y0:y1+1, x0:x1+1][q] = np.clip(col, 0, 255)[q]
    return Image.fromarray(img)
pics = [draw(s) for s in sys.argv[2:]]
out = Image.new('RGB', (W * min(3, len(pics)), H * ((len(pics) + 2) // 3)))
for i, p in enumerate(pics): out.paste(p, (i % 3 * W, i // 3 * H))
out.save(sys.argv[1])
