# make-images.py FONT_DIR: makes the README's title and menu pictures into docs/.
#   docs/x3gps-title.png  the title, in Chakra Petch and Barlow (x3Vice's fonts, SIL OFL; FONT_DIR
#                         is x3Vice's assets/fonts, the fonts themselves are not copied here)
#   docs/x3gps-menu.png (Routes), docs/x3gps-menu-<tab>.png  the menu's tabs, from build/Release/menu_test.exe
# Needs Pillow and a Release build. Run again after changing the menu's rows or colours.
import os, shutil, subprocess, sys, tempfile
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

# --- the menu, drawn by its own code ---
root = os.path.dirname(docs)
with tempfile.TemporaryDirectory() as folder:
    subprocess.run([os.path.join(root, 'build', 'Release', 'menu_test.exe'), folder], check=True)
    for tab, name in (('Routes', 'x3gps-menu.png'), ('Stops', 'x3gps-menu-stops.png'),
                      ('Arrows', 'x3gps-menu-arrows.png'), ('Style', 'x3gps-menu-style.png'),
                      ('Turns', 'x3gps-menu-turns.png'), ('Minimap', 'x3gps-menu-minimap.png')):
        shutil.copy(os.path.join(folder, f'x3gps-menu-{tab}.png'), os.path.join(docs, name))
print('wrote', docs)
