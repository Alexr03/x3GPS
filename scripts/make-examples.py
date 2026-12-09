# make-examples.py IMAGES_DIR FONT_DIR OUT_DIR: the README's two example pictures, each made from two
# screenshots of the map (the game's route, then x3GPS's) laid over one another, with the game's route
# turned red. IMAGES_DIR holds 2.png to 8.png: default and shortest for example 1, then for example 2,
# then the minimap at 100 %, at 30 % and at 30 % at speed, which become docs/x3gps-minimap.png.
# The screenshots themselves are not kept in the repository. Needs Pillow and numpy.
import os, sys, colorsys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

src, fonts, out = sys.argv[1:4]
BACK, ACCENT, TEXT, DIM = (8, 10, 14), (0, 140, 255), (235, 240, 248), (130, 142, 160)
GAME = (255, 92, 72)      # the game's route, recoloured
OURS = (40, 232, 214)     # the route colour the game draws

def load(n):
    return np.asarray(Image.open(os.path.join(src, '%d.png' % n)).convert('RGB')).astype(np.float32)

def route_mask(a):
    """How much of each pixel is the route's cyan, 0..1."""
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    mx, mn = a.max(-1), a.min(-1)
    sat = (mx - mn) / np.maximum(mx, 1)
    cyan = (g > r + 40) & (b > r + 30) & (np.abs(g - b) < 60) & (mx > 120)
    return np.where(cyan, np.clip((sat - 0.25) / 0.45, 0, 1), 0)

def gray_no_route(a):
    g = a.mean(-1)
    g[route_mask(a) > 0] = np.nan
    return g

def register(base, other, guess, reach=14):
    """The whole-pixel shift (dx, dy) near `guess` that puts `other` best over `base`."""
    gb, go = gray_no_route(base), gray_no_route(other)
    best = None
    for dy in range(guess[1] - reach, guess[1] + reach + 1):
        for dx in range(guess[0] - reach, guess[0] + reach + 1):
            # other[y, x] lies at base[y + dy, x + dx]
            x0, y0 = max(0, dx), max(0, dy)
            x1, y1 = min(gb.shape[1], go.shape[1] + dx), min(gb.shape[0], go.shape[0] + dy)
            p = gb[y0:y1:3, x0:x1:3] - go[y0 - dy:y1 - dy:3, x0 - dx:x1 - dx:3]
            err = np.nanmean(np.abs(p))
            if best is None or err < best[0]:
                best = (err, dx, dy)
    return best

def recolour(a, mask, colour):
    """The route's pixels in another colour, keeping their brightness and soft edge."""
    lum = (a.max(-1) / 255.0)[..., None]
    painted = np.array(colour, np.float32)[None, None, :] * np.clip(lum * 1.08, 0, 1)
    m = mask[..., None]
    return a * (1 - m) + painted * m

def compose(base, other, shift, crop, name, caption, game_len=None):
    err, dx, dy = shift
    canvas = recolour(base, route_mask(base), GAME)
    om = route_mask(other)
    h, w = other.shape[:2]
    x0, y0 = max(0, dx), max(0, dy)
    x1, y1 = min(canvas.shape[1], w + dx), min(canvas.shape[0], h + dy)
    m = om[y0 - dy:y1 - dy, x0 - dx:x1 - dx][..., None]
    canvas[y0:y1, x0:x1] = canvas[y0:y1, x0:x1] * (1 - m) + other[y0 - dy:y1 - dy, x0 - dx:x1 - dx] * m
    img = Image.fromarray(canvas.clip(0, 255).astype(np.uint8)).crop(crop)
    W = 1200
    img = img.resize((W, round(img.height * W / img.width)), Image.LANCZOS)
    bar = 84
    page = Image.new('RGB', (W, img.height + bar), BACK)
    page.paste(img, (0, bar))
    d = ImageDraw.Draw(page)
    d.rectangle([0, 0, 7, bar], fill=ACCENT)
    d.rectangle([0, bar - 3, W, bar - 1], fill=ACCENT)
    head = ImageFont.truetype(os.path.join(fonts, 'ChakraPetch-Bold.ttf'), 30)
    body = ImageFont.truetype(os.path.join(fonts, 'Barlow-SemiBold.ttf'), 26)
    d.text((28, 22), caption, font=head, fill=TEXT)
    x = W - 28
    for label, colour in (('x3GPS, Shortest', OURS), ("The game's own", GAME)):
        x -= d.textlength(label, font=body)
        d.text((x, 25), label, font=body, fill=TEXT)
        x -= 44
        d.rounded_rectangle([x, 34, x + 32, 46], radius=6, fill=colour)
        x -= 34
    page.save(os.path.join(out, name))
    print(name, 'shift', (dx, dy), 'error %.2f' % err, page.size)

# Example 1: picture 2 is the whole screen (default), picture 3 a closer crop of the same place (shortest).
full, close = load(2), load(3)
k = 1.3388  # picture 3's scale against picture 2, from the pin and the player's arrow in each
h, w = close.shape[:2]
small = np.asarray(Image.fromarray(close.astype(np.uint8)).resize((round(w / k), round(h / k)), Image.LANCZOS)).astype(np.float32)
s1 = register(full, small, (845, 95))
compose(full, small, s1, (s1[1] + 60, s1[2] + 70, s1[1] + small.shape[1] - 150, s1[2] + small.shape[0] - 40),
        'x3gps-example-1.png', 'Round the block, or straight there')

# Example 2: pictures 4 (default) and 5 (shortest) are at one scale, a few pixels apart.
a, b = load(4), load(5)
s2 = register(a, b, (8, -1))
compose(a, b, s2, (60, 40, 1500, 1250), 'x3gps-example-2.png', 'Motorway loop, or the slip road')

# The minimap at three zooms: pictures 6 (100 %), 7 (30 %) and 8 (30 %, driving at speed), side by side.
shots = [(6, '100%', "the game's own"), (7, '30%', 'stopped'), (8, '30%', 'driving at speed')]
W, GAP, BAR, FOOT = 1200, 18, 84, 64
cell = (W - GAP * 4) // 3
tiles = []
for n, _, _ in shots:
    im = Image.open(os.path.join(src, '%d.png' % n)).convert('RGB')
    side = min(im.width, round(im.height * cell / 250))  # one shape for all three, cut from the middle
    tall = round(side * 250 / cell)
    left, top = (im.width - side) // 2, (im.height - tall) // 2
    tiles.append(im.crop((left, top, left + side, top + tall)).resize((cell, 250), Image.LANCZOS))
page = Image.new('RGB', (W, BAR + GAP + 250 + FOOT), BACK)
d = ImageDraw.Draw(page)
d.rectangle([0, 0, 7, BAR], fill=ACCENT)
d.rectangle([0, BAR - 3, W, BAR - 1], fill=ACCENT)
head = ImageFont.truetype(os.path.join(fonts, 'ChakraPetch-Bold.ttf'), 30)
body = ImageFont.truetype(os.path.join(fonts, 'Barlow-SemiBold.ttf'), 26)
d.text((28, 22), 'Minimap zoom', font=head, fill=TEXT)
for i, (tile, (_, percent, note)) in enumerate(zip(tiles, shots)):
    x = GAP + i * (cell + GAP)
    page.paste(tile, (x, BAR + GAP))
    d.text((x + 4, BAR + GAP + 250 + 14), percent, font=head, fill=ACCENT)
    d.text((x + 4 + d.textlength(percent + '  ', font=head), BAR + GAP + 250 + 18), note, font=body, fill=DIM)
page.save(os.path.join(out, 'x3gps-minimap.png'))
print('x3gps-minimap.png', page.size)
