"""Riverfold: draws the vehicles for the shop: vehicles.py PROGRAM PYTHON FOLDER [NAME ...]. PROGRAM is rvart_choices, PYTHON has bpy and numpy. Needs Pillow and numpy itself.

One file holds three pictures of 480 x 200 below each other: the vehicle in black, and the light that white would add where a company has its first and its
second colour. The game multiplies them by those colours, see rvui/ride.h. So one file is enough for all colours.
"""
import os
import subprocess
import sys
import tempfile
import numpy as np
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

program, python, target = sys.argv[1:4]
names = sys.argv[4:] or [n for n in subprocess.run([program], capture_output=True, text=True, check=True).stdout.split() if n[-1].isdigit() or n.endswith("Toy")]
here = os.path.dirname(os.path.abspath(__file__))
WHITE = .5  # Brighter would burn out.


def light(v): return np.where(v < .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
def shown(v): return np.where(v < .0031308, v * 12.92, 1.055 * np.maximum(v, 1e-9) ** (1 / 2.4) - .055)


def draw(some):
    with tempfile.TemporaryDirectory() as work:
        every = [f"{n}-{k}" for n in some for k in "bws"]
        for n in some:
            for k, one, two in (("b", "0", "0"), ("w", WHITE, "0"), ("s", "0", WHITE)): subprocess.run([program, n, f"{work}/{n}-{k}.bin", str(one), str(two)], check=True)
        subprocess.run([python, "-I", here + "/choices.py", work, work, "480", "200", os.environ.get("SAMPLES", "64"), *every], check=True, stdout=subprocess.DEVNULL, env={**os.environ, "PLAIN": "1", "THREADS": "1"})
        for n in some:
            b, *both = (np.asarray(Image.open(f"{work}/{n}-{k}.png").convert("RGBA")) / 255 for k in "bws")
            layers = [np.where(b[..., 3:] > 0, b, 0)]
            for w in both:
                more = (light(w[..., :3]) - light(b[..., :3])) / WHITE
                more[(more.max(2) < .012) | (b[..., 3] == 0)] = 0  # Only noise: it would make the file larger.
                layers.append(np.dstack([shown(np.clip(more, 0, 1)), np.ones(more.shape[:2])]))
            Image.fromarray(np.rint(np.vstack(layers) * 255).astype(np.uint8)).quantize(256, Image.Quantize.FASTOCTREE, dither=0).save(f"{target}/{n}.png", optimize=True)


os.makedirs(target, exist_ok=True)
with ThreadPoolExecutor(4) as all_of: list(all_of.map(draw, [names[i:i + 6] for i in range(0, len(names), 6)]))
