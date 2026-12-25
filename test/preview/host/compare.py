#!/usr/bin/env python3
# Compares two output folders, for seeing what a UI change did:  compare.py <before> <after> [diff dir]
# Prints the screens that differ and writes before | after | changed pixels for each. Needs Pillow.
# Screens with the file browser or a pulsing selection can differ by a frame: look before believing.
import os, sys
from PIL import Image, ImageChops

before, after = sys.argv[1], sys.argv[2]
out = sys.argv[3] if len(sys.argv) > 3 else 'diff'
names = lambda root: {os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs if f.endswith('.png')}
a, b = names(before), names(after)
changed = 0
for n in sorted(a | b):
    if n not in a or n not in b:
        print(('added   ' if n in b else 'removed ') + n); changed += 1; continue
    x, y = (Image.open(os.path.join(r, n)).convert('RGB') for r in (before, after))
    if x.size == y.size and not ImageChops.difference(x, y).getbbox():
        continue
    changed += 1
    print('changed ' + n)
    w, h = max(x.width, y.width), max(x.height, y.height)
    sheet = Image.new('RGB', (w * 3 + 16, h), (255, 0, 255))
    sheet.paste(x, (0, 0)); sheet.paste(y, (w + 8, 0))
    if x.size == y.size:
        mask = ImageChops.difference(x, y).convert('L').point(lambda v: 255 if v else 0)
        sheet.paste(Image.composite(Image.new('RGB', y.size, (255, 0, 0)), y.point(lambda v: v // 3), mask), (2 * w + 16, 0))
    os.makedirs(os.path.join(out, os.path.dirname(n)), exist_ok=True)
    sheet.save(os.path.join(out, n))
print(f'{changed} of {len(a | b)} screens differ')
