"""Makes Game/Content/Splash/Splash.bmp, the picture while the program starts: the loading screen before the train comes. python3 Art/tools/opening.py (needs Pillow)."""
import os
from PIL import Image
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..')
W, H = 1000, 560
S = H / 1080
WIDE = W / S

picture = Image.new('RGBA', (W, H))
for name, x, y, w, h in (  # As OpeningScene in Ui/src/opening.cpp.
        ('pictures/opening/opening-day', (WIDE - 2580) / 2, 0, 2580, 1080),
        ('pictures/opening/opening-station-day', WIDE * .955 - 340, 522, 340, 240),
        ('pictures/opening/opening-ship', WIDE * .1, 846, 230, 106),
        ('logo/riverfold-logo', WIDE / 2 - 430, 28, 860, 523)):
    part = Image.open(f'{ROOT}/Art/{name}.png').convert('RGBA').resize((round(w * S), round(h * S)), Image.LANCZOS)
    layer = Image.new('RGBA', (W, H))
    layer.paste(part, (round(x * S), round(y * S)))
    picture = Image.alpha_composite(picture, layer)
picture.convert('RGB').save(f'{ROOT}/Game/Content/Splash/Splash.bmp')
