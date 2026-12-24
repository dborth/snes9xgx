#!/usr/bin/env python3
"""Renders data/svg/*.svg to the tile icons in data/images (1x) and data/images_hd (2.25x),
and data/svg/buttons/*.svg to the 20x20 icons of the small buttons.
Needs: pip install resvg-py pillow"""
import glob, io, os, re
import resvg_py
from PIL import Image

ACCENT = "#1E64A4"		# replaces the art's red, to match the theme (menupalette.h)
W, H = 72, 60			# MENU_TILE_ICON_W / _H
SCALE = 1.2				# design pixels per SVG unit, the same for every icon
PAD_SCALE = 1.3			# the controllers are wide and short, so they are drawn a bit larger

data = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

def render(svg, viewbox, w, h):
	head = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="%s" width="%d" height="%d"' % (viewbox, w, h)
	svg = re.sub(r'<svg[^>]*?viewBox="0 0 64 64" width="64" height="64"', head, svg, count=1)
	return Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg)))).convert("RGBA")

for path in sorted(glob.glob(os.path.join(data, "svg", "*.svg"))):
	name = os.path.splitext(os.path.basename(path))[0]
	svg = open(path).read().replace("#C43C3C", ACCENT)
	# centre what is drawn, not the 64x64 grid it was drawn on
	l, t, r, b = render(svg, "0 0 64 64", 640, 640).getchannel("A").getbbox()
	cx, cy = (l + r) / 20.0, (t + b) / 20.0
	s = PAD_SCALE if name == "icon_settings_mappings" else SCALE
	viewbox = "%f %f %f %f" % (cx - W / s / 2, cy - H / s / 2, W / s, H / s)
	for folder, k in (("images", 1.0), ("images_hd", 2.25)):
		render(svg, viewbox, round(W * k), round(H * k)).save(os.path.join(data, folder, name + ".png"), optimize=True)
	print(name)

# the small button icons are drawn on their final 20x20 grid, in black
for path in sorted(glob.glob(os.path.join(data, "svg", "buttons", "*.svg"))):
	name = os.path.splitext(os.path.basename(path))[0]
	svg = open(path).read()
	for folder, size in (("images", 20), ("images_hd", 45)):
		sized = svg.replace('width="20" height="20" fill="none"', 'width="%d" height="%d" fill="none"' % (size, size), 1)
		Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=sized)))).convert("RGBA").save(
			os.path.join(data, folder, name + ".png"), optimize=True)
	print(name)
