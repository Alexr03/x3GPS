# make-images.py FONT_DIR: draws the README's two pictures into docs/.
#   docs/x3gps-title.png  the title, in Chakra Petch and Barlow (x3Vice's fonts, SIL OFL; FONT_DIR
#                         is x3Vice's assets/fonts, the fonts themselves are not copied here)
#   docs/x3gps-menu.png   the menu, laid out as menu.cpp's paint() draws it, in Segoe UI
# Needs Pillow. Run again after changing the menu's rows or colours.
import os, sys
from PIL import Image, ImageDraw, ImageFont

fonts = sys.argv[1]
docs = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'docs')
os.makedirs(docs, exist_ok=True)
BACK, ACCENT, TEXT, DIM = (8, 10, 14), (0, 140, 255), (235, 240, 248), (130, 142, 160)

# --- the title ---
W, H = 1280, 320
big = ImageFont.truetype(os.path.join(fonts, 'ChakraPetch-Bold.ttf'), 170)
small = ImageFont.truetype(os.path.join(fonts, 'Barlow-Medium.ttf'), 34)
word = Image.new('RGBA', (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(word)
x = 96
d.text((x, 44), 'x3', font=big, fill=ACCENT)
d.text((x + d.textlength('x3', font=big), 44), 'GPS', font=big, fill=TEXT)
word = word.transform((W, H), Image.AFFINE, (1, 0.18, -0.18 * 150, 0, 1, 0), Image.BICUBIC)  # x3's slant
title = Image.new('RGB', (W, H), BACK)
title.paste(word, (0, 0), word)
d = ImageDraw.Draw(title)
d.polygon([(0, 0), (14, 0), (14, H), (0, H)], fill=ACCENT)
d.polygon([(W - 360, H - 10), (W, H - 10), (W, H), (W - 372, H)], fill=ACCENT)
d.text((104, 236), 'GPS routes that make sense, and a minimap zoom of your own', font=small, fill=DIM)
title.save(os.path.join(docs, 'x3gps-title.png'))

# --- the menu, at twice its size on a 1080-line screen ---
S = 2
WIDTH, HEADER, ROW, FOOTER = 460, 46, 34, 30
rows = [('Preset', '‹ Smart ›', True), ('Allow wrong-way roads', 'ON', True),
        ('Route to the better side of the pin', 'ON', True), ('Shortest distance, not quickest', 'OFF', False),
        ('Minimap zoom on foot', '‹ 100% ›', True), ('Minimap zoom driving', '‹ 70% ›', True)]
win = os.path.join(os.environ['WINDIR'], 'Fonts')
row_font = ImageFont.truetype(os.path.join(win, 'seguisb.ttf'), 17 * S)
head_font = ImageFont.truetype(os.path.join(win, 'segoeuiz.ttf'), 22 * S)
height = HEADER + len(rows) * ROW + FOOTER
menu = Image.new('RGB', (WIDTH * S, height * S), BACK)
d = ImageDraw.Draw(menu)
px = lambda v: v * S
d.rectangle([0, 0, px(4) - 1, px(height)], fill=ACCENT)
d.rectangle([px(4), px(HEADER) - px(2), px(WIDTH), px(HEADER) - 1], fill=ACCENT)
def middle(text, font, top, bottom, left=None, right=None, fill=TEXT):
    box = d.textbbox((0, 0), text, font=font)
    y = (top + bottom) / 2 - (box[1] + box[3]) / 2
    d.text((left if left is not None else right - box[2], y), text, font=font, fill=fill)
middle('x3GPS', head_font, 0, px(HEADER - 2), left=px(18), fill=ACCENT)
middle('0.1.0', row_font, 0, px(HEADER - 2), right=px(WIDTH - 14), fill=DIM)
for i, (label, value, on) in enumerate(rows):
    top, bottom = px(HEADER + i * ROW), px(HEADER + (i + 1) * ROW)
    if i == 0:
        d.rectangle([px(4), top, px(WIDTH), bottom - 1], fill=ACCENT)
    middle(label, row_font, top, bottom, left=px(18), fill=(0, 0, 0) if i == 0 else TEXT)
    middle(value, row_font, top, bottom, right=px(WIDTH - 14), fill=(0, 0, 0) if i == 0 else ACCENT if on else DIM)
middle('↑↓ move    ←→ change    HOME close', row_font, px(height - FOOTER), px(height), left=px(18), fill=DIM)
menu.save(os.path.join(docs, 'x3gps-menu.png'))
print('wrote', docs)
