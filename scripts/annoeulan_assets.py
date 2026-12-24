#!/usr/bin/env python3
"""Generates datasrc/annoeulan.png and datasrc/ui/gui_logo.png from the concept
art in other/annoeulan. Needs Pillow and numpy. Usage: annoeulan_assets.py"""
import math, os
from collections import deque
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "other", "annoeulan")
CELL = 32
ARMES = Image.open(os.path.join(SRC, "armes_de_classes.jpg")).convert("RGB")
RESUME = Image.open(os.path.join(SRC, "resume_du_projet.jpg")).convert("RGB")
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


def rot(im, angle):
	pad = Image.new("RGBA", (im.width+20, im.height+20))
	pad.paste(im, (10, 10))
	return trim(pad.rotate(angle, Image.BICUBIC, expand=True))


atlas = Image.new("RGBA", (32*CELL, 32*CELL))


def put(im, x, y, w, h, pad=3, stretch=False):
	bw, bh = w*CELL-2*pad, h*CELL-2*pad
	s = min(bw/im.width, bh/im.height)
	size = (bw, bh) if stretch else (max(1, round(im.width*s)), max(1, round(im.height*s)))
	im = premul_resize(im, size)
	atlas.paste(im, (x*CELL+pad+(bw-size[0])//2, y*CELL+pad+(bh-size[1])//2))


def canvas(w, h, s=4):
	im = Image.new("RGBA", (w*CELL*s, h*CELL*s))
	return im, ImageDraw.Draw(im)


DARK = (16, 16, 20, 255)

# --- weapons ---------------------------------------------------------------
sniper = cut(ARMES, (28, 260, 474, 418), holes=[(107, 110), (128, 108)], erase=[(308, 80, 446, 158)])
medic = cut(ARMES, (524, 283, 722, 416), holes=[(63, 76)])
turret = cut(ARMES, (1000, 254, 1197, 432), holes=())
remote = cut(ARMES, (1282, 295, 1398, 438))
launcher = cut(ARMES, (30, 602, 242, 738))
toxic = cut(ARMES, (524, 582, 748, 738), solid_ellipse=(210, 85, 9.5, 26))
cannon = cut(ARMES, (984, 600, 1190, 734), solid_ellipse=(177, 48, 18.5, 41))
hammer = rot(cut(ARMES, (822, 858, 945, 980)), -47)
pistol = rot(cut(ARMES, (1165, 865, 1268, 970)), -15)
mine = cut(RESUME, (512, 1024, 612, 1124))
crate = cut(RESUME, (36, 1012, 172, 1146))

put(sniper, 0, 0, 8, 3)
put(medic, 8, 0, 6, 4)
put(remote, 14, 0, 3, 4)
put(rot(launcher, -8), 17, 0, 6, 4)
put(toxic, 23, 0, 6, 4)
put(rot(cannon, -8), 0, 4, 6, 4)
# the turret is split so that the head can aim on its own
neck = int(turret.height*.655)
head = turret.crop((0, 0, turret.width, neck))
legs = turret.crop((0, neck-int(turret.height*.03), turret.width, turret.height))
put(head, 6, 4, 5, 4)
put(trim(legs), 11, 4, 5, 3)
put(mine, 16, 4, 3, 3)
put(crate, 19, 4, 4, 4)
put(hammer, 23, 4, 4, 3)
put(pistol, 27, 4, 4, 2)

# --- effects ---------------------------------------------------------------
put(cut(ARMES, (816, 606, 912, 680), by_saturation=True), 0, 8, 3, 2)
put(cut(ARMES, (782, 680, 954, 742), by_saturation=True), 3, 8, 6, 2, stretch=True)


def cross(d, cx, cy, r, t, fill):
	d.rounded_rectangle((cx-r, cy-t, cx+r, cy+t), t*.35, fill=fill)
	d.rounded_rectangle((cx-t, cy-r, cx+t, cy+r), t*.35, fill=fill)


def heal_cross(size=256):
	im = Image.new("RGBA", (size, size))
	d = ImageDraw.Draw(im)
	c = size/2
	cross(d, c, c, size*.46, size*.20, (60, 214, 150, 255))
	cross(d, c, c, size*.38, size*.12, (240, 255, 248, 255))
	return im


put(heal_cross(), 9, 8, 2, 2, pad=2)

im, d = canvas(2, 4)
for r, t, col in ((1.0, .13, (92, 190, 255, 235)), (.86, .07, (205, 240, 255, 255)), (.70, .05, (120, 205, 255, 150))):
	R = 62*4*r
	box = (-R*1.02+4*2, 64*4-R, R*.98, 64*4+R)
	d.arc(box, -62, 62, fill=col, width=int(R*t))
put(im, 11, 8, 2, 4, pad=0)

# --- cursors ---------------------------------------------------------------
RED, GREEN, ORANGE, YELLOW, LIME, BLUE = (240, 52, 60, 255), (70, 220, 140, 255), (255, 145, 40, 255), (255, 205, 50, 255), (130, 225, 40, 255), (85, 175, 255, 255)
COLORS = (RED, GREEN, ORANGE, YELLOW, LIME, BLUE)
for i, col in enumerate(COLORS):
	im, d = canvas(2, 2)
	c = 128
	for grow, colour in ((13, DARK), (0, col)):
		if i == 0:  # scope: ring and fine cross with an open centre
			d.ellipse((22-grow, 22-grow, 234+grow, 234+grow), outline=colour, width=16+2*grow)
			for a, b in (((34, c), (96, c)), ((160, c), (222, c)), ((c, 34), (c, 96)), ((c, 160), (c, 222))):
				d.line((a, b), fill=colour, width=10+2*grow)
			d.ellipse((c-8-grow/2, c-8-grow/2, c+8+grow/2, c+8+grow/2), fill=colour)
		elif i == 1:
			cross(d, c, c, 50+grow, 16+grow, colour)
			d.arc((26-grow, 26-grow, 230+grow, 230+grow), 20-grow/2.2, 70+grow/2.2, colour, 22+2*grow)
			d.arc((26-grow, 26-grow, 230+grow, 230+grow), 110-grow/2.2, 160+grow/2.2, colour, 22+2*grow)
			d.arc((26-grow, 26-grow, 230+grow, 230+grow), 200-grow/2.2, 250+grow/2.2, colour, 22+2*grow)
			d.arc((26-grow, 26-grow, 230+grow, 230+grow), 290-grow/2.2, 340+grow/2.2, colour, 22+2*grow)
		else:
			# the push cannon has a wave to both sides, the others 3 to 5 arcs
			n = {2: 4, 3: 3, 4: 5, 5: 2}[i]
			for k in range(n):
				s = 360/n*k-90+{2: 45, 5: 90}.get(i, 0)
				d.arc((26-grow, 26-grow, 230+grow, 230+grow), s-110/n-grow/2.2, s+110/n+grow/2.2, colour, 24+2*grow)
				if i == 5:
					d.arc((68-grow, 68-grow, 188+grow, 188+grow), s-40-grow/1.2, s+40+grow/1.2, colour, 18+2*grow)
			d.ellipse((c-15-grow, c-15-grow, c+15+grow, c+15+grow), fill=colour)
	put(im, 13+2*i, 8, 2, 2, pad=1)

# --- ammo icons ------------------------------------------------------------
im, d = canvas(2, 2)
for g, cbody, ctip in ((12, DARK, DARK), (0, (242, 176, 46, 255), (255, 214, 96, 255))):
	d.rounded_rectangle((86-g, 96-g, 170+g, 222+g), 10, fill=cbody)
	d.pieslice((86-g, 24-g, 170+g, 170+g), 180, 360, fill=ctip)
d.rectangle((86, 186, 170, 198), fill=(150, 98, 20, 255))
put(im, 0, 10, 2, 2, pad=1)
put(heal_cross(), 2, 10, 2, 2)
put(turret, 4, 10, 2, 2)
put(mine, 6, 10, 2, 2)
im, d = canvas(2, 2)
for g, col in ((12, (28, 70, 14, 255)), (0, (120, 214, 36, 255))):
	d.ellipse((60-g, 96-g, 196+g, 232+g), fill=col)
	d.polygon(((128, 14-g*1.5), (66-g, 140), (190+g, 140)), fill=col)
d.ellipse((92, 140, 122, 184), fill=(214, 255, 150, 255))
put(im, 8, 10, 2, 2, pad=1)
im, d = canvas(2, 2)
for g, col in ((10, (14, 40, 78, 255)), (0, (100, 195, 255, 255))):
	for k, r in enumerate((60, 120, 180)):
		d.arc((30-r, 128-r, 30+r, 128+r), -40-g/4, 40+g/4, fill=col, width=26+2*g)
put(im, 13, 10, 2, 2, pad=1)

# --- HUD tiles and class symbols -------------------------------------------


def rounded(im, radius):
	im = im.resize((im.width*4, im.height*4), Image.LANCZOS).convert("RGBA")
	mask = Image.new("L", im.size)
	ImageDraw.Draw(mask).rounded_rectangle((0, 0, im.width-1, im.height-1), radius*4, fill=255)
	im.putalpha(mask)
	return im


TILES = ((51, 867, 138, 939), (163, 867, 254, 939), (278, 867, 371, 939), (395, 867, 491, 939), (521, 867, 621, 939), (650, 867, 746, 939))
for i, box in enumerate(TILES):
	put(rounded(ARMES.crop(box), 11), 4*i, 13, 4, 3, pad=2, stretch=True)
BADGES = ((36, 202, 85, 248), (524, 202, 573, 248), (993, 202, 1042, 248), (38, 530, 88, 575), (524, 530, 573, 575), (992, 530, 1041, 575))
for i, box in enumerate(BADGES):
	put(rounded(ARMES.crop(box), 11), 2*i, 16, 2, 2, pad=2, stretch=True)

atlas.save(os.path.join(ROOT, "datasrc", "annoeulan.png"), optimize=True)

# --- logo ------------------------------------------------------------------
logo = cut(BANNER, (40, 200, 985, 506), limit=62, scale=2, holes=[(285, 210), (310, 209), (378, 196), (478, 190), (635, 198), (770, 222), (775, 221), (408, 197), (300, 212), (285, 212)])
size = (1016, round(logo.height*1016/logo.width))
out = Image.new("RGBA", (1024, 512))
out.paste(premul_resize(logo, size), (4, (512-size[1])//2))
out.save(os.path.join(ROOT, "datasrc", "ui", "gui_logo.png"), optimize=True)
print("logo", size)
