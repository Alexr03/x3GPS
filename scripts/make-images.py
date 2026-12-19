# make-images.py FONT_DIR: draws the README's title picture into docs/.
#   docs/x3gps-title.png  the title, in Chakra Petch and Barlow (x3Vice's fonts, SIL OFL; FONT_DIR
#                         is x3Vice's assets/fonts, the fonts themselves are not copied here)
# Needs Pillow.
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

print('wrote', docs)
