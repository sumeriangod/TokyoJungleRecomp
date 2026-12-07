"""Tokyo Jungle Recompiled app icon (original art, no game assets): a cream paw print whose main pad
holds a ruined city skyline, on the launcher's green. Drawn at 1024 px and scaled down for each size.
Needs Pillow (pip install pillow); only run it to change the icon, the build uses the files it wrote.
Usage: python tools/app_icon.py   (writes assets/app-icon.ico and assets/app-icon.png, 256 px)"""
import math, os
from PIL import Image, ImageChops, ImageDraw

S = 1024
GREEN_TOP = (155, 204, 80)     # the launcher's accent, lighter at the top
GREEN_BOTTOM = (96, 140, 40)
CITY = (62, 98, 30)
CREAM = (242, 238, 226)
ICO_SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
# Building tops (x0, x1, top) of the skyline, before it is scaled into the pad.
TOWERS = [(60, 210, 640), (190, 330, 520), (310, 420, 600), (400, 560, 430), (540, 660, 560),
          (640, 800, 470), (780, 900, 610), (880, 990, 540)]
BROKEN_TOP = [(400, 430), (450, 390), (500, 420), (560, 380), (560, 430)]

def ellipse(cx, cy, rx, ry, angle=0, n=96):
    a = math.radians(angle)
    return [(cx + rx * math.cos(t) * math.cos(a) - ry * math.sin(t) * math.sin(a),
             cy + rx * math.cos(t) * math.sin(a) + ry * math.sin(t) * math.cos(a))
            for t in (2 * math.pi * i / n for i in range(n))]

def draw():
    img = Image.new('RGBA', (S, S))
    d = ImageDraw.Draw(img)
    for y in range(S):   # vertical gradient
        t = y / (S - 1)
        d.line([(0, y), (S, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip(GREEN_TOP, GREEN_BOTTOM)))
    k, cx, cy = 1.35, 512, 540
    pads = [(cx, cy + 70 * k, 165 * k, 135 * k, 0),
            (cx - 175 * k, cy - 95 * k, 62 * k, 80 * k, -22), (cx - 62 * k, cy - 165 * k, 64 * k, 84 * k, -6),
            (cx + 62 * k, cy - 165 * k, 64 * k, 84 * k, 6), (cx + 175 * k, cy - 95 * k, 62 * k, 80 * k, 22)]
    for x, y, rx, ry, a in pads:
        d.polygon(ellipse(x, y, rx, ry, a), fill=CREAM)
    # The skyline inside the main pad, inset from its edge.
    x, y, rx, ry, _ = pads[0]
    inside = Image.new('L', (S, S), 0)
    ImageDraw.Draw(inside).polygon(ellipse(x, y, rx - 26, ry - 26), fill=255)
    city = Image.new('L', (S, S), 0)
    cd = ImageDraw.Draw(city)
    f = 0.42
    ox, oy = x - f * 525, y - 92 - f * 380
    for x0, x1, top in TOWERS:
        cd.rectangle([ox + x0 * f, oy + top * f, ox + x1 * f, S], fill=255)
    cd.polygon([(ox + px * f, oy + py * f) for px, py in BROKEN_TOP], fill=255)
    img.paste(CITY, (0, 0), ImageChops.multiply(inside, city))
    # Rounded square.
    mask = Image.new('L', (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([24, 24, S - 25, S - 25], radius=200, fill=255)
    img.putalpha(mask)
    return img

def main():
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets')
    big = draw()
    icons = [big.resize((n, n), Image.LANCZOS) for n in ICO_SIZES]
    icons[-1].save(os.path.join(out, 'app-icon.png'))
    icons[-1].save(os.path.join(out, 'app-icon.ico'), format='ICO', sizes=[(n, n) for n in ICO_SIZES],
                   append_images=icons[:-1])
    print('wrote assets/app-icon.ico and assets/app-icon.png')

if __name__ == '__main__':
    main()
