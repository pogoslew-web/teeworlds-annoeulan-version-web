#!/usr/bin/env python3
"""Generates datasrc/annoeulan.png and annoeulan2.png from the drawings in annoeulan_art.py and
datasrc/ui/gui_logo.png from the concept art in other/annoeulan.
Needs Pillow, numpy and Chromium, which renders the drawings.
Usage: annoeulan_assets.py [path of Chromium]"""
import math, os, struct, subprocess, sys, tempfile, zlib
from collections import deque
import numpy as np
from PIL import Image, ImageFilter
import annoeulan_art as art

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "other", "annoeulan")
CELL = 64 # the grid of 32x32 cells in datasrc/content.py
BANNER = Image.open(os.path.join(SRC, "banniere.jpg")).convert("RGB")


def flood(passable, seeds):
	h, w = passable.shape
	seen = np.zeros_like(passable)
	q = deque()
	for y, x in seeds:
		if 0 <= y < h and 0 <= x < w and passable[y, x] and not seen[y, x]:
			seen[y, x] = True
			q.append((y, x))
	while q:
		y, x = q.popleft()
		for ny, nx in ((y-1, x), (y+1, x), (y, x-1), (y, x+1)):
			if 0 <= ny < h and 0 <= nx < w and passable[ny, nx] and not seen[ny, nx]:
				seen[ny, nx] = True
				q.append((ny, nx))
	return seen


def cut(im, box, holes=(), limit=95, scale=3, by_saturation=False, keep=None, erase=(), solid_ellipse=None):
	"""Cuts an outlined object out of its background, returns a trimmed RGBA image."""
	im = im.crop(box)
	im = im.resize((im.width*scale, im.height*scale), Image.LANCZOS)
	a = np.asarray(im).astype(float)
	lum = a @ np.array([.299, .587, .114])
	if by_saturation:
		sat = a.max(2)-a.min(2)
		solid = np.clip((sat-35)/45, 0, 1)
	else:
		solid = np.clip((limit+45-lum)/75, 0, 1)
	h, w = lum.shape
	if solid_ellipse:  # glowing muzzles have no dark outline
		cx, cy, rx, ry = (v*scale for v in solid_ellipse)
		yy, xx = np.mgrid[0:h, 0:w]
		solid[((xx-cx)/rx)**2+((yy-cy)/ry)**2 <= 1] = 1
	passable = solid < .55
	for x0, y0, x1, y1 in erase:
		passable[int(y0*scale):int(y1*scale), int(x0*scale):int(x1*scale)] = True
		solid[int(y0*scale):int(y1*scale), int(x0*scale):int(x1*scale)] = 0
	border = [(0, x) for x in range(w)]+[(h-1, x) for x in range(w)]+[(y, 0) for y in range(h)]+[(y, w-1) for y in range(h)]
	bg = flood(passable, border+[(int(y*scale), int(x*scale)) for x, y in holes])
	# only keep the biggest object
	fg = ~bg
	if keep is None:
		best, left = None, fg.copy()
		while left.any():
			y, x = np.argwhere(left)[0]
			part = flood(left, [(y, x)])
			if best is None or part.sum() > best.sum():
				best = part
			left &= ~part
			if best.sum() > left.sum():
				break
		fg = best
	alpha = fg.astype(float)
	# soft edge just outside of the outline
	near = np.asarray(Image.fromarray((fg*255).astype("uint8")).filter(ImageFilter.MaxFilter(2*scale-1))) > 0
	edge = near & bg
	alpha[edge] = solid[edge]
	if not by_saturation:
		a[edge] = (16, 16, 20)
	else:
		a[edge] = np.minimum(a[edge], (90, 190, 40))
	out = Image.fromarray(np.dstack([a, alpha*255]).clip(0, 255).astype("uint8"), "RGBA")
	return trim(out)


def trim(im):
	box = im.getchannel("A").point(lambda v: 255 if v > 12 else 0).getbbox()
	return im.crop(box)


def premul_resize(im, size):
	a = np.asarray(im).astype(float)
	al = a[..., 3:]/255
	chans = [Image.fromarray((a[..., i]*al[..., 0]).astype("float32"), "F").resize(size, Image.LANCZOS) for i in range(3)]
	al = np.asarray(Image.fromarray(a[..., 3].astype("float32"), "F").resize(size, Image.LANCZOS)).clip(0, 255)
	rgb = np.dstack([np.asarray(c) for c in chans])/np.maximum(al/255, 1e-3)[..., None]
	return Image.fromarray(np.dstack([rgb, al]).clip(0, 255).astype("uint8"), "RGBA")


def save_fast(im, path):
	"""PNG without line filters: a bit bigger, but the game reads it in half the time"""
	def chunk(kind, data):
		return struct.pack(">I", len(data))+kind+data+struct.pack(">I", zlib.crc32(kind+data))
	pixels = np.asarray(im.convert("RGBA"))
	lines = np.concatenate([np.zeros((im.height, 1), np.uint8), pixels.reshape(im.height, -1)], axis=1)
	with open(path, "wb") as f:
		f.write(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR", struct.pack(">IIBBBBB", im.width, im.height, 8, 6, 0, 0, 0))+
			chunk(b"IDAT", zlib.compress(lines.tobytes(), 9))+chunk(b"IEND", b""))


CHROMIUM = sys.argv[1] if len(sys.argv) > 1 else "chromium"
page = []


def put(d, x, y, w, h, pad=6, **more):
	page.append(art.place(d, x*CELL, y*CELL, w*CELL, h*CELL, pad, **more))


def raw(svg, x, y, w, h, vw, vh):
	page.append('<svg x="%d" y="%d" width="%d" height="%d" viewBox="0 0 %g %g">%s</svg>' % (x*CELL, y*CELL, w*CELL, h*CELL, vw, vh, svg))


# --- weapons and objects ---------------------------------------------------
put(art.sniper(), 0, 0, 8, 3)
put(art.medic(), 8, 0, 6, 4)
put(art.remote(), 14, 0, 3, 4, angle=16)
put(art.support(), 17, 0, 6, 4)
put(art.chemist(), 23, 0, 6, 4)
put(art.assault(), 0, 4, 6, 4)
put(art.turret_head(), 6, 4, 5, 4)
put(art.turret_legs(), 11, 4, 5, 2.45, pad=4, align=1)
put(art.mine(), 16, 4, 3, 2.72, pad=4, align=1)
put(art.crate(), 19, 4, 4, 4)
put(art.hammer(), 23, 4, 4, 3)
put(art.pistol(), 27, 4, 4, 2)
put(art.blob(), 0, 8, 3, 2)
put(art.puddle(), 3, 8, 6, 2, pad=3, stretch=True)
put(art.cross_shape(), 9, 8, 2, 2)
put(art.bullet(), 0, 10, 2, 2)
put(art.cross_shape(), 2, 10, 2, 2)
put(art.turret(), 4, 10, 2, 2)
put(art.mine(), 6, 10, 2, 2)
put(art.drop(), 8, 10, 2, 2)

# --- light effects, white, the game gives them their colour -----------------


def fade(i, stops, more=""):
	return '<radialGradient id="%s" %s>%s</radialGradient>' % (i, more, "".join('<stop offset="%g" stop-color="#fff" stop-opacity="%g"/>' % s for s in stops))


soft = [(k/16, max(0, (math.exp(-(k/16)**2*4.2)-math.exp(-4.2))/(1-math.exp(-4.2)))) for k in range(17)]
raw('<defs>%s</defs><circle cx="50" cy="50" r="48" fill="url(#glow)"/>' % fade("glow", soft), 24, 13, 4, 4, 100, 100)
raw('<defs>%s</defs><circle cx="50" cy="50" r="48" fill="url(#ring)"/>' % fade("ring", ((0, 0), (.45, 0), (.70, .10), (.82, .42), (.88, 1), (.915, .9), (.95, .25), (1, 0))), 28, 13, 4, 4, 100, 100)
rays = "".join('<path d="M50 50L%.2f %.2fL%.2f %.2fZ"/>' % (50+60*math.cos(a-w), 50+60*math.sin(a-w), 50+60*math.cos(a+w), 50+60*math.sin(a+w))
	for a, w in ((k*math.pi/7, (.10, .055)[k % 2]) for k in range(14)))
raw('<defs>%s</defs><g fill="url(#rays)">%s</g>' % (fade("rays", ((0, .9), (.25, .62), (.6, .26), (1, 0)), 'gradientUnits="userSpaceOnUse" cx="50" cy="50" r="48"'), rays), 25, 8, 4, 4, 100, 100)
star = "".join('<path d="M50 50m%.2f %.2fL%.2f %.2fL%.2f %.2fZ"/>' % (7*math.cos(a-1.4), 7*math.sin(a-1.4), 50+r*math.cos(a), 50+r*math.sin(a), 50+7*math.cos(a+1.4), 50+7*math.sin(a+1.4))
	for a, r in ((k*math.pi/5+(.12, -.1, .05)[k % 3], (47, 27, 39, 24)[k % 4]) for k in range(10)))
raw('<defs>%s%s</defs><circle cx="50" cy="50" r="34" fill="url(#fglow)"/><g fill="url(#flash)">%s</g>' % (fade("fglow", [(o, a*.8) for o, a in soft]),
	fade("flash", ((0, 1), (.5, .95), (1, .25)), 'gradientUnits="userSpaceOnUse" cx="50" cy="50" r="48"'), star), 15, 10, 3, 3, 100, 100)
raw('<defs>%s</defs><ellipse cx="96" cy="32" rx="92" ry="24" fill="url(#spark)"/><path d="M8 32Q96 22 184 32Q96 42 8 32Z" fill="#fff"/>' % fade("spark", [(o, a*.65) for o, a in soft]), 18, 10, 3, 1, 192, 64)
raw('<defs><linearGradient id="beam" x2="0" y2="1">%s</linearGradient></defs><rect y="3" width="192" height="58" fill="url(#beam)"/>' % "".join(
	'<stop offset="%g" stop-color="#fff" stop-opacity="%g"/>' % ((k+16)/32, soft[abs(k)][1]) for k in range(-16, 17)), 18, 11, 3, 1, 192, 64)
raw('<defs>%s</defs><ellipse cx="128" cy="32" rx="126" ry="28" fill="url(#flare)"/><path d="M4 32Q128 27 252 32Q128 37 4 32Z" fill="#fff"/>' % fade("flare", [(o, a**2) for o, a in soft]), 25, 12, 4, 1, 256, 64)
raw('<path d="M14 34L28 12L50 24L46 46L26 52Z" fill="#8b93a4" stroke="#0b0d14" stroke-width="6" stroke-linejoin="round"/><path d="M22 32L30 19L41 25" stroke="#fff" stroke-width="4" fill="none" opacity=".8"/>', 18, 12, 1, 1, 64, 64)
raw('<defs>%s</defs><ellipse cx="64" cy="32" rx="62" ry="26" fill="url(#shadow)"/>' % fade("shadow", soft), 19, 12, 2, 1, 128, 64)
raw('<defs>%s</defs><circle cx="64" cy="64" r="52" fill="url(#bubble)"/><circle cx="64" cy="64" r="51" fill="none" stroke="#fff" stroke-width="6" opacity=".9"/><ellipse cx="44" cy="40" rx="15" ry="9" fill="#fff" transform="rotate(-40 44 40)"/><path d="M92 88q-10 12 -24 14" stroke="#fff" stroke-width="6" stroke-linecap="round" fill="none" opacity=".7"/>' % fade("bubble", ((0, .10), (.6, .18), (1, .55))), 29, 8, 2, 2, 128, 128)
# smoke: soft balls which are lighter at the top
for n, (x, balls) in enumerate(((21, ((96, 96, 54), (60, 84, 38), (130, 78, 42), (70, 126, 40), (128, 124, 42), (98, 58, 36))),
		(29, ((92, 100, 52), (56, 104, 34), (136, 106, 36), (74, 66, 40), (120, 68, 44), (100, 138, 36))))):
	raw('<defs><filter id="s%d" x="-20%%" y="-20%%" width="140%%" height="140%%"><feGaussianBlur stdDeviation="5"/></filter><linearGradient id="sg%d" x2="0" y2="1"><stop offset="0" stop-color="#fff"/><stop offset="1" stop-color="#a9afbd"/></linearGradient></defs><g filter="url(#s%d)" opacity=".9">%s</g>' % (
		n, n, n, "".join('<circle cx="%d" cy="%d" r="%d" fill="url(#sg%d)"/>' % (b+(n,)) for b in balls)), x, 10, 3, 3, 192, 192)

# the shock wave: a crescent with thin lines behind it
def crescent(r, thick, angle):
	a = math.radians(angle)
	x0, y0, inner = r*math.cos(a), r*math.sin(a), r*1.0
	return 'M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fA%.1f %.1f 0 0 0 %.1f %.1fZ' % (x0, 128-y0, inner, inner, x0, 128+y0, inner+thick*2.4, inner+thick*2.4, x0, 128-y0)


raw('<defs><filter id="wb" x="-50%%" y="-20%%" width="200%%" height="140%%"><feGaussianBlur stdDeviation="6"/></filter></defs><g transform="translate(0 0)">'
	'<path d="%s" fill="#3aa0ff" filter="url(#wb)" opacity=".95"/><path d="%s" fill="#8fd2ff"/><path d="%s" fill="#fff"/><path d="%s" fill="#bfe6ff" opacity=".55"/><path d="%s" fill="#bfe6ff" opacity=".35"/></g>' % (
	crescent(112, 26, 66), crescent(112, 20, 64), crescent(114, 9, 56), crescent(88, 8, 56), crescent(66, 6, 52)), 11, 8, 2, 4, 128, 256)

# --- cursors ---------------------------------------------------------------
COLORS = ("#ff3a42", "#3fe89a", "#ff9430", "#ffd23a", "#8cf02e", "#5cb8ff")


def arc(r, a0, a1):
	a0, a1 = math.radians(a0), math.radians(a1)
	return "M%.2f %.2fA%g %g 0 0 1 %.2f %.2f" % (50+r*math.cos(a0), 50+r*math.sin(a0), r, r, 50+r*math.cos(a1), 50+r*math.sin(a1))


for i, colour in enumerate(COLORS):
	if i == 0: # scope: ring and fine cross with an open centre
		lines = (("M50 11A39 39 0 1 1 49.99 11", 6), ("M50 14V36M50 64V86M14 50H36M64 50H86", 4))
	elif i == 1:
		lines = ((" ".join(arc(38, k*90+20, k*90+70) for k in range(4)), 8), ("M50 32V68M32 50H68", 11))
	else:
		n = {2: 4, 3: 3, 4: 5, 5: 2}[i]
		start = [360/n*k-90+{2: 45, 5: 90}.get(i, 0) for k in range(n)]
		lines = ((" ".join(arc(38, s-110/n, s+110/n) for s in start), 8.5),)
		if i == 5: # the push cannon has a wave to both sides
			lines += ((" ".join(arc(23, s-40, s+40) for s in start), 7),)
	s = ""
	for grow, c in ((8, art.OUT), (0, colour)):
		for path, width in lines:
			s += '<path d="%s" fill="none" stroke="%s" stroke-width="%g" stroke-linecap="round"/>' % (path, c, width+grow)
		if i != 1:
			s += '<circle cx="50" cy="50" r="%g" fill="%s"/>' % ((3.4 if i == 0 else 6)+grow/2, c)
	raw(s, 13+2*i, 8, 2, 2, 100, 100)
raw('<g fill="none" stroke-linecap="round"><g stroke="%s" stroke-width="20"><path d="M30 34q12 16 0 32M52 22q22 28 0 56M74 12q30 38 0 76"/></g><g stroke="#64c3ff" stroke-width="11"><path d="M30 34q12 16 0 32M52 22q22 28 0 56M74 12q30 38 0 76"/></g></g>' % art.OUT, 13, 10, 2, 2, 100, 100)

# --- HUD tiles, class symbols and the big pictures of the class menu --------
WEAPONS = (art.sniper, art.medic, art.turret, art.support, art.chemist, art.assault)
for i, weapon in enumerate(WEAPONS):
	c = art.CLASS_COLOURS[i]
	x, y = 4*i*CELL, 13*CELL
	page.append('<defs><radialGradient id="tile%d" cx=".5" cy=".35" r=".8"><stop offset="0" stop-color="%s"/><stop offset=".6" stop-color="%s"/><stop offset="1" stop-color="%s"/></radialGradient></defs>' % (i, *c)+
		'<rect x="%d" y="%d" width="248" height="184" rx="34" fill="url(#tile%d)"/><rect x="%d" y="%d" width="238" height="174" rx="30" fill="none" stroke="#fff" stroke-opacity=".4" stroke-width="4"/>' % (x+4, y+4, i, x+9, y+9))
	put(weapon(), 4*i, 13, 4, 3, pad=13, angle=(-24, -8, 0, -8, -6, -6)[i])
	put(art.badge(i), 2*i, 16, 2, 2, pad=2)
	put(weapon(), 10*(i % 3), 18+7*(i//3), 10, 7, pad=10)

def render(name, w, h):
	"""draws everything in "page" into datasrc/name, w x h cells"""
	w, h = w*CELL, h*CELL
	with tempfile.TemporaryDirectory() as tmp:
		html, png = os.path.join(tmp, "atlas.html"), os.path.join(tmp, "atlas.png")
		with open(html, "w") as f:
			f.write('<body style="margin:0"><svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" style="display:block">%s</svg>' % (w, h, "".join(page)))
		subprocess.run([CHROMIUM, "--headless", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1", "--default-background-color=00000000",
			"--window-size=%d,%d" % (w, h), "--screenshot="+png, "file://"+html], check=True, stderr=subprocess.DEVNULL)
		atlas = Image.open(png).convert("RGBA")
		assert atlas.size == (w, h)
		save_fast(atlas, os.path.join(ROOT, "datasrc", name))


render("annoeulan.png", 32, 32)

# --- weapons of the base game, same proportions as in game.png --------------
page = []
put(art.shotgun(), 0, 0, 8, 2, pad=3)
put(art.grenade_launcher(), 8, 0, 7, 2, pad=3)
put(art.katana(), 0, 2, 8, 2, pad=3)
put(art.laser(), 8, 2, 7, 3, pad=3)
render("annoeulan2.png", 16, 8)

# --- logo ------------------------------------------------------------------
logo = cut(BANNER, (40, 200, 985, 506), limit=62, scale=2, holes=[(285, 210), (310, 209), (378, 196), (478, 190), (635, 198), (770, 222), (775, 221), (408, 197), (300, 212), (285, 212)])
size = (1016, round(logo.height*1016/logo.width))
out = Image.new("RGBA", (1024, 512))
out.paste(premul_resize(logo, size), (4, (512-size[1])//2))
out.save(os.path.join(ROOT, "datasrc", "ui", "gui_logo.png"), optimize=True)
print("logo", size)
