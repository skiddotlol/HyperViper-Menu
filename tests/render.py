import re, sys
from PIL import Image, ImageDraw, ImageFont

S, W = 3000, 1440
for path in sys.argv[1:]:
    rows = [l.rstrip("\n").split("\t") for l in open(path, encoding="utf8")]
    rows = [r for r in rows if abs(float(r[2])) < 0.5 and abs(float(r[3])) < 0.6]
    top = max(0.26, max(float(r[3]) + float(r[6]) / 2 for r in rows if r[0] != "text") + 0.02)
    low = min(-0.26, min(float(r[3]) - float(r[6]) / 2 for r in rows if r[0] != "text") - 0.02)
    H = int((top - low) * S)
    img = Image.new("RGB", (W, H), (60, 75, 90))
    d = ImageDraw.Draw(img)
    for r in sorted(rows, key=lambda r: (r[0] == "text", float(r[1]) + float(r[4]) / 2)):
        x, y, z, a, b, c = map(float, r[1:7])
        col = tuple(int(255 * float(v)) for v in r[7:10])
        cx, cy = W / 2 - y * S, (top - z) * S
        if r[0] != "text":
            if r[0] == "cube" and abs(b - 0.0026) < 1e-5 and abs(c - 0.0085) < 1e-5:
                w, h = b * S / 2, c * S / 2
                d.polygon([(cx + (i + j) * 0.70711, cy + (j - i) * 0.70711) for i, j in ((-w, -h), (w, -h), (w, h), (-w, h))], fill=col)
                continue
            shape = d.rectangle if r[0] == "cube" else d.ellipse
            shape([cx - b * S / 2, cy - c * S / 2, cx + b * S / 2, cy + c * S / 2], fill=col)
        else:
            text = re.sub("<[^>]*>", "", r[10])
            if "|" in text and len(text) > 12:
                step = b * S / (text.count("|") + 1)
                f = ImageFont.truetype("arial.ttf", int(step / 1.15))
                for i, part in enumerate(r[10].split("|")):
                    colored = re.search("<color=(#[0-9A-F]{6})>", part)
                    d.text((cx - a * S / 2, cy - b * S / 2 + i * step), re.sub("<[^>]*>", "", part), font=f, fill=colored[1] if colored else col)
                continue
            for size in range(160, 8, -1):
                f = ImageFont.truetype("arial.ttf", size)
                l, t, rr, bb = d.textbbox((0, 0), text, font=f)
                if rr - l <= a * S and size * 1.15 <= b * S: break
            d.text((cx, cy), text, font=f, fill=col, anchor="mm")
    img.resize((W // 2, H // 2), Image.LANCZOS).save(path[:-4] + ".png")
