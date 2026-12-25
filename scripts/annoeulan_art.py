"""The weapons, objects and light effects of AnnoeuLan as vector drawings.
annoeulan_assets.py puts them into datasrc/annoeulan.png."""
import math

OUT = "#0b0d14"
# metal and plastic, from the top to the bottom
MATERIALS = {
	"steel": ("#aeb5c4", "#7c8393", "#565c6a", "#3b404c"),
	"tube": ("#4a505e", "#a9b1c2", "#5d6373", "#2b2f3a", "#4b5262"),
	"dark": ("#6b7180", "#474c59", "#31353f", "#20232b"),
	"darktube": ("#30343f", "#767d8e", "#3d424f", "#1b1e26", "#363b48"),
	"rubber": ("#4c515e", "#343843", "#252831", "#191b22"),
	"white": ("#ffffff", "#f3f6fb", "#d5dbe8", "#a3acc2"),
	"red": ("#ff8a7a", "#f2352f", "#cc1822", "#8a0c1c"),
	"orange": ("#ffd27a", "#ff9f24", "#ee7a0c", "#a94a06"),
	"yellow": ("#ffef9a", "#ffcb2b", "#f3a30e", "#b06a05"),
	"green": ("#c4ff8a", "#5fdc3a", "#2bab2e", "#126b2a"),
	"blue": ("#bfe6ff", "#4fb2ff", "#1f7fe8", "#0f4aa6"),
	"wood": ("#dca06a", "#b3713c", "#8a4f25", "#5b3015"),
	"glass": ("#22300f", "#16240c", "#0f1a09", "#1b2a10"),
	"night": ("#1b1e29", "#12141c", "#0c0e15", "#171a24"),
}


class Drawing:
	"""Parts with a dark outline, a gradient and light edges."""

	uid = 0

	def __init__(self, w, h, outline=19):
		self.w, self.h, self.outline = w, h, outline
		self.defs, self.body, self.back = [], [], []

	def id(self):
		Drawing.uid += 1
		return "i%d" % Drawing.uid

	def gradient(self, colours, x2=0, y2=1):
		i = self.id()
		n = len(colours)-1
		stops = "".join('<stop offset="%.3f" stop-color="%s"/>' % (k/n, c) for k, c in enumerate(colours))
		self.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="%g" y2="%g">%s</linearGradient>' % (i, x2, y2, stops))
		return "url(#%s)" % i

	def radial(self, stops, cx=.5, cy=.5, r=.5):
		i = self.id()
		self.defs.append('<radialGradient id="%s" cx="%g" cy="%g" r="%g">%s</radialGradient>' % (i, cx, cy, r, "".join(
			'<stop offset="%g" stop-color="%s" stop-opacity="%g"/>' % s for s in stops)))
		return "url(#%s)" % i

	def raw(self, s):
		self.body.append(s)

	def part(self, d, material="steel", line=7, rim=1.0, back=True, side=False, inside=""):
		"""inside: drawings which are cut off at the edge of the part"""
		colours = MATERIALS[material] if isinstance(material, str) else material
		fill = self.gradient(colours, 1 if side else 0, 0 if side else 1)
		clip = self.id()
		self.defs.append('<clipPath id="%s"><path d="%s"/></clipPath>' % (clip, d))
		if back:
			self.back.append(d)
		s = '<path d="%s" fill="%s"/><g clip-path="url(#%s)">%s' % (d, fill, clip, inside)
		if rim:
			s += '<path d="%s" fill="none" stroke="#04050c" stroke-opacity="%.2f" stroke-width="%g" transform="translate(-2,-5)"/>' % (d, .38*rim, line+7)
			s += '<path d="%s" fill="none" stroke="#fff" stroke-opacity="%.2f" stroke-width="%g" transform="translate(1.5,4)"/>' % (d, .62*rim, line+2)
			s += '<path d="%s" fill="none" stroke="%s" stroke-width="%g"/>' % (d, OUT, line+1.5)
		s += "</g>"
		s += '<path d="%s" fill="none" stroke="%s" stroke-width="%g" stroke-linejoin="round"/>' % (d, OUT, line)
		self.raw(s)

	def shape(self, d, fill, opacity=1, extra=""):
		self.raw('<path d="%s" fill="%s" opacity="%g" %s/>' % (d, fill, opacity, extra))

	def line(self, d, colour, width, opacity=1, back=False):
		self.raw('<path d="%s" fill="none" stroke="%s" stroke-width="%g" opacity="%g" stroke-linecap="round" stroke-linejoin="round"/>' % (d, colour, width, opacity))

	def shine(self, x, y, w, h=7, opacity=.8, angle=0):
		self.raw('<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="#fff" opacity="%g" transform="rotate(%g %g %g)"/>' % (x, y, w, h, min(w, h)/2, opacity, angle, x, y))

	def screw(self, x, y, r=8):
		g = self.gradient(("#d5dbe6", "#5c6270"))
		self.raw('<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="%s" stroke-width="3.5"/>' % (x, y, r, g, OUT))
		self.line("M%g %gL%g %g" % (x-r*.5, y+r*.4, x+r*.5, y-r*.4), OUT, 2.6)

	def tubeline(self, d, colour, width):
		"""a bent bar with an outline"""
		self.back.append(("line", d, width))
		self.line(d, OUT, width+13)
		self.line(d, colour, width)
		self.raw('<path d="%s" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="%g" transform="translate(-1,%g)" stroke-linecap="round"/>' % (d, width*.25, -width*.2))

	def light(self, x, y, rx, ry, inner, middle, outer):
		"""a lamp or a lens which shines by itself"""
		f = self.radial(((0, "#ffffff", 1), (.28, inner, 1), (.68, middle, 1), (1, outer, 1)), .42, .36, .66)
		self.raw('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="%s" stroke="%s" stroke-width="7"/>' % (x, y, rx, ry, f, OUT))
		self.raw('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#fff" opacity=".85" transform="rotate(-25 %g %g)"/>' % (x-rx*.3, y-ry*.42, rx*.28, ry*.16, x-rx*.3, y-ry*.42))

	def halo(self, x, y, rx, ry, colour, opacity=.8):
		self.raw('<ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="%s"/>' % (x, y, rx, ry, self.radial(((0, colour, opacity), (.45, colour, opacity*.38), (1, colour, 0)))))

	def svg(self):
		"""the content, to be placed with fit()"""
		b = ""
		for d in self.back:
			if isinstance(d, tuple):
				b += '<path d="%s" fill="none" stroke-width="%g"/>' % (d[1], d[2]+13+self.outline*.62)
			else:
				b += '<path d="%s"/>' % d
		b = '<g fill="%s" stroke="%s" stroke-width="%g" stroke-linejoin="round" stroke-linecap="round">%s</g>' % (OUT, OUT, self.outline, b)
		return "<defs>%s</defs>%s%s" % ("".join(self.defs), b, "".join(self.body))


def rr(x, y, w, h, r):
	r = min(r, w/2, h/2)
	return poly(((x, y), (x+w, y), (x+w, y+h), (x, y+h)), r)


def poly(points, r=10):
	"""polygon with round corners"""
	s, n = "", len(points)
	for i in range(n):
		p, a, b = points[i], points[i-1], points[(i+1) % n]
		da, db = math.dist(p, a), math.dist(p, b)
		ra, rb = min(r, da/2), min(r, db/2)
		q = (p[0]+(a[0]-p[0])*ra/da, p[1]+(a[1]-p[1])*ra/da)
		t = (p[0]+(b[0]-p[0])*rb/db, p[1]+(b[1]-p[1])*rb/db)
		s += "%s%.1f %.1fQ%.1f %.1f %.1f %.1f" % ("L" if i else "M", q[0], q[1], p[0], p[1], t[0], t[1])
	return s+"Z"


def ell(x, y, rx, ry):
	return "M%g %gA%g %g 0 1 1 %g %gA%g %g 0 1 1 %g %gZ" % (x-rx, y, rx, ry, x+rx, y, rx, ry, x-rx, y)


def plus(x, y, a, t, r):
	return poly(((x-t, y-a), (x+t, y-a), (x+t, y-t), (x+a, y-t), (x+a, y+t), (x+t, y+t), (x+t, y+a), (x-t, y+a), (x-t, y+t), (x-a, y+t), (x-a, y-t), (x-t, y-t)), r)


def stripes(d, x0, x1, y0, y1, width, slant, step=2):
	s = ""
	for k, x in enumerate(range(int(x0), int(x1), int(width*step))):
		s += '<path d="M%g %gL%g %gL%g %gL%g %gZ" fill="%s"/>' % (x+slant, y0, x+slant+width, y0, x+width, y1, x, y1, d.gradient(MATERIALS["yellow"]))
	return s


# --- weapons, all of them look to the right ---------------------------------


def sniper():
	d = Drawing(760, 262, 17)
	# barrel
	d.part(rr(470, 112, 190, 26, 5), "tube", 6)
	for x in (500, 520, 540):
		d.line("M%g 117v16" % x, OUT, 4, .55)
	# stock
	d.part(poly(((66, 100), (118, 108), (150, 98), (170, 104), (170, 172), (140, 164), (110, 186), (66, 200)), 10), "steel", 6)
	d.part(poly(((36, 92), (84, 92), (100, 114), (96, 164), (74, 214), (36, 218)), 9), "red", 6)
	d.line("M62 112v78", OUT, 4, .4)
	d.part(rr(12, 86, 32, 140, 10), "rubber", 6)
	for y in range(106, 214, 17):
		d.line("M20 %gh15" % y, OUT, 4, .7)
	# grip
	d.part(poly(((150, 164), (212, 164), (198, 242), (138, 230)), 10), "rubber", 6)
	for k in range(4):
		d.line("M%g %gl38 7" % (152-k*2.6, 184+k*13), "#6a7080", 4, .8)
	d.tubeline("M214 170v22q0 16 16 16h26", "#4a4f5c", 8)
	d.line("M228 174q8 8 2 20", "#f2352f", 7)
	# body
	d.part(poly(((144, 106), (420, 98), (420, 164), (330, 172), (304, 224), (268, 224), (246, 178), (150, 172)), 10), "steel", 6)
	d.line("M262 176l16 32h16l20 -40", "#22252e", 4, .55)
	d.part(poly(((210, 112), (296, 106), (278, 134), (252, 152), (212, 150)), 7), "red", 5, back=False)
	d.part(rr(312, 118, 92, 17, 8), "night", 4, 0, False)
	d.line("M322 126h70", "#ff4b3a", 5, .95)
	d.line("M322 125h70", "#ffd0c0", 1.8, .9)
	d.screw(398, 150, 7); d.screw(322, 152, 6)
	d.light(182, 138, 13, 13, "#ff9a8a", "#f3222a", "#80081a")
	# hand guard
	d.part(poly(((412, 104), (490, 102), (504, 114), (500, 152), (484, 160), (412, 162)), 8), "red", 6)
	for x in (430, 448, 466):
		d.line("M%g 142v12" % x, OUT, 5, .55)
	d.shine(424, 112, 58, 6, .7)
	# muzzle brake
	d.part(rr(646, 92, 28, 66, 7), "dark", 6)
	d.part(rr(668, 84, 80, 82, 12), "tube", 6)
	for x in (686, 704, 722):
		d.part(rr(x, 104, 9, 40, 4), "night", 2, 0, False)
	d.part(rr(686, 74, 48, 15, 5), "red", 5)
	# scope
	for x in (226, 300):
		d.part(rr(x, 72, 30, 38, 5), "dark", 5)
		d.screw(x+15, 96, 5)
	d.part(rr(186, 38, 170, 42, 6), "tube", 6)
	for x in (222, 296):
		d.part(rr(x, 32, 36, 54, 7), "dark", 5)
	d.part(rr(256, 14, 40, 26, 7), "steel", 5)
	for x in (266, 276, 286):
		d.line("M%g 20v14" % x, OUT, 3, .6)
	d.part(poly(((340, 36), (392, 20), (412, 18), (412, 100), (392, 98), (340, 82)), 8), "tube", 6)
	d.part(rr(400, 12, 40, 94, 10), "red", 6)
	d.shine(408, 24, 24, 7, .65)
	d.light(441, 59, 13, 39, "#ffd9b0", "#ff4a3a", "#7a0818")
	d.part(rr(138, 32, 52, 54, 11), "red", 6)
	d.shine(148, 41, 30, 6, .65)
	d.part(rr(126, 38, 18, 42, 7), "rubber", 5)
	return d


def medic():
	d = Drawing(760, 500, 24)
	# hammer
	d.part(rr(138, 84, 70, 100, 18), "orange", 8)
	for y in (108, 126, 144):
		d.line("M146 %gh20" % y, OUT, 5, .6)
	# grip
	d.part("M188 178C160 262 40 330 34 416C30 474 84 494 126 486C176 476 170 424 196 390C224 354 262 330 262 292Z", "rubber", 9)
	d.part("M200 200C176 280 96 322 80 384C72 424 100 446 130 436C156 424 152 384 178 354C204 324 238 312 246 262Z", "red", 7, back=False)
	d.line("M190 232C168 288 112 326 98 372", "#ffb0a4", 9, .75)
	for x, y in ((176, 298), (156, 326), (138, 356), (126, 388)):
		d.raw('<circle cx="%g" cy="%g" r="6" fill="#7a0a18"/>' % (x+20, y+10))
	d.tubeline("M236 340q34 46 96 38q48 -6 48 -70", "#3d424f", 17)
	d.line("M296 318q-20 24 -4 46", OUT, 24)
	d.line("M296 318q-20 24 -4 46", "#f2352f", 12)
	# muzzle
	d.part(rr(694, 88, 52, 206, 18), "dark", 8)
	d.light(735, 190, 14, 70, "#c8ffe8", "#2ef0a4", "#066a4c")
	# body
	d.part(poly(((182, 172), (276, 74), (466, 62), (466, 310), (286, 310)), 18), "white", 8)
	d.line("M288 94l160 -10", "#ffffff", 10, .95)
	d.line("M212 184l84 106h150", "#8f9ab4", 6, .7)
	d.shape(plus(344, 190, 70, 25, 7), OUT)
	d.shape(plus(344, 190, 63, 18, 4), d.gradient(MATERIALS["red"]))
	d.line("M334 136h20M290 182h34", "#ffc3b8", 6, .85)
	d.screw(436, 112); d.screw(436, 282); d.screw(292, 286)
	# front
	d.part(poly(((466, 74), (690, 74), (706, 92), (706, 288), (690, 304), (466, 304)), 12), "white", 8)
	d.line("M486 94h196", "#ffffff", 10, .95)
	d.line("M650 84v210", "#8f9ab4", 5, .8)
	d.part(rr(666, 122, 24, 130, 10), "red", 5, .7, False)
	d.part(rr(492, 58, 74, 64, 12), "dark", 7)
	d.shine(504, 70, 48, 8, .55)
	# bottle with the medicine
	d.part(rr(478, 206, 172, 132, 22), "dark", 8)
	d.part(rr(498, 226, 132, 80, 26), ("#083d30", "#0d5a45", "#0a4838", "#06281f"), 6, .4, False,
		inside='<path d="M490 262q18 -14 36 0t36 0t36 0t36 0V320H490Z" fill="%s"/>' % d.gradient(("#a8ffdc", "#22e39a", "#0a9a68")))
	for x, y, r in ((524, 286, 6), (556, 278, 8), (590, 290, 5), (608, 274, 6)):
		d.raw('<circle cx="%g" cy="%g" r="%g" fill="#eafff6" opacity=".85"/>' % (x, y, r))
	d.shine(514, 236, 88, 9, .85)
	# sight
	d.part(rr(612, 40, 104, 40, 9), "dark", 7)
	d.part(rr(628, 14, 74, 42, 11), "red", 7)
	d.shine(640, 23, 44, 7, .8)
	return d


def remote():
	d = Drawing(330, 480, 20)
	d.part(rr(206, 40, 34, 130, 10), "darktube", 7, side=False)
	d.light(223, 36, 27, 27, "#ff9a8a", "#f3222a", "#80081a")
	d.back.append(ell(223, 36, 27, 27))
	d.part(rr(14, 178, 52, 170, 16), "rubber", 8)
	for y in range(204, 330, 22):
		d.line("M24 %gh24" % y, "#666c7b", 5, .8)
	d.part(rr(44, 120, 262, 340, 34), "dark", 8)
	d.part(rr(60, 140, 206, 304, 24), "orange", 7, back=False)
	d.part(rr(176, 118, 94, 46, 12), "rubber", 6, back=False)
	d.shine(188, 128, 58, 7, .45)
	# screen with a wrench
	d.part(rr(80, 184, 166, 162, 16), ("#1a2436", "#101827", "#0a101c", "#16243a"), 7, .5, False)
	for y in range(204, 340, 14):
		d.line("M92 %gh142" % y, "#3a78b8", 1.6, .35)
	w = '<g transform="translate(163 265) rotate(45) scale(1.05)"><path d="M-13 62V-6C-34 -14 -42 -36 -34 -56L-14 -38L14 -38L34 -56C42 -36 34 -14 13 -6V62Q0 74 -13 62Z" %s/></g>'
	d.raw(w % 'fill="#ff9f24" stroke="#ff9f24" stroke-opacity=".28" stroke-width="15"')
	d.raw(w % ('fill="%s"' % d.gradient(("#fff0c0", "#ffb03a", "#ff8a14"))))
	d.part(rr(84, 364, 98, 40, 11), "night", 6, .4, False)
	for k, c in enumerate(("#5cf07a", "#5cf07a", "#5cf07a", "#2b4a38")):
		d.raw('<rect x="%g" y="375" width="14" height="18" rx="3" fill="%s"/>' % (96+k*20, c))
	d.light(220, 384, 18, 18, "#ff9a8a", "#f3222a", "#80081a")
	d.shine(76, 152, 84, 8, .75)
	return d


def turret_head(d=None):
	d = d or Drawing(760, 480, 24)
	d.part(rr(612, 176, 130, 156, 20), "darktube", 9)
	d.part(rr(690, 166, 56, 176, 18), "orange", 9)
	d.shape(ell(742, 254, 9, 58), "#1a0d04")
	d.part(rr(20, 214, 90, 124, 18), "orange", 9)
	d.part(rr(96, 222, 60, 108, 10), "darktube", 8)
	# lamp on the top
	d.part(rr(276, 104, 196, 56, 12), "darktube", 8)
	d.part(rr(290, 20, 168, 98, 22), "orange", 9)
	d.shine(312, 34, 110, 11, .85)
	d.line("M374 34v70", OUT, 4, .35)
	# box
	d.part(poly(((140, 166), (400, 146), (400, 420), (150, 404), (124, 370), (120, 200)), 24), "steel", 9)
	d.line("M164 190l210 -16", "#ffffff", 9, .5)
	d.part(poly(((396, 146), (590, 160), (628, 206), (628, 364), (590, 406), (396, 420)), 22), "white", 9)
	d.line("M420 170l150 10", "#ffffff", 10, .95)
	d.line("M420 392l146 -10", "#8f9ab4", 6, .8)
	d.part(rr(128, 224, 170, 112, 18), "orange", 8, back=False)
	d.shine(146, 236, 122, 9, .7)
	for x in (164, 190, 216, 242):
		d.line("M%g 268l-14 48" % (x+14), OUT, 8, .55)
	d.screw(348, 198, 9); d.screw(348, 372, 9); d.screw(176, 378, 9); d.screw(436, 366, 8)
	d.part(ell(522, 268, 66, 82), "dark", 8, back=False)
	d.light(522, 268, 46, 60, "#ff9a7a", "#f3222a", "#70061a")
	return d


def turret_legs():
	d = Drawing(700, 330, 24)
	for m in (1, -1):
		def q(x):
			return 350+m*x
		d.part(poly(((q(60), 34), (q(120), 20), (q(208), 92), (q(172), 148), (q(76), 104)), 14), "dark", 8)
		d.part(poly(((q(196), 70), (q(300), 200), (q(236), 254), (q(140), 132)), 18), "steel", 8)
		d.part(poly(((q(212), 118), (q(258), 178), (q(232), 200), (q(186), 142)), 8), "orange", 5, .8, False)
		d.part(poly(((q(302), 190), (q(336), 238), (q(326), 268), (q(262), 290), (q(222), 246)), 14), "rubber", 8)
	d.part(rr(250, 8, 200, 100, 20), "darktube", 9)
	d.part(rr(270, 20, 62, 78, 14), "orange", 6, back=False)
	d.screw(414, 56, 11)
	d.part(rr(304, 70, 92, 90, 18), "dark", 8)
	d.part(rr(298, 138, 104, 120, 18), "steel", 8)
	d.part(rr(324, 154, 52, 78, 9), "orange", 6, .8, False)
	d.part(rr(284, 238, 132, 76, 16), "rubber", 8)
	return d


def turret():
	"""the whole turret, for menus"""
	h, l = turret_head(), turret_legs()
	d = Drawing(760, 700)
	d.svg = lambda: '<g transform="translate(24 392) scale(.94)">%s</g>%s' % (l.svg(), h.svg())
	return d


def support():
	d = Drawing(760, 470, 24)
	# butt
	d.part(rr(16, 178, 66, 160, 18), "yellow", 8)
	d.line("M34 200v110", "#fff3b0", 8, .7)
	d.part(rr(66, 196, 38, 118, 8), "rubber", 7)
	# grips
	d.part(poly(((160, 312), (252, 316), (236, 420), (142, 402)), 14), "rubber", 8)
	for k in range(4):
		d.line("M%g %gl58 9" % (168-k*4, 338+k*17), "#666c7b", 5, .8)
	d.part(poly(((330, 330), (440, 316), (440, 446), (340, 450)), 14), "rubber", 8)
	for k in range(4):
		d.line("M356 %gl64 -3" % (380+k*17), "#666c7b", 5, .8)
	d.part(rr(400, 262, 190, 46, 18), "darktube", 8)
	# carrying handle
	d.tubeline("M286 74l24 -48h76l26 44", "#5a606e", 20)
	# warning light
	d.part(poly(((78, 82), (124, 74), (124, 150), (78, 160)), 9), "dark", 7)
	d.part(rr(112, 70, 126, 80, 18), "red", 8)
	d.line("M132 86h80", "#ffe0d8", 9, .85)
	# box
	d.part(poly(((92, 140), (262, 126), (262, 326), (104, 326), (92, 306)), 16), "steel", 9)
	d.line("M112 162l130 -11", "#fff", 8, .45)
	d.part(ell(168, 226, 38, 38), "dark", 7, back=False)
	d.light(168, 226, 21, 21, "#fff2a8", "#ffb81c", "#8a4a04")
	d.screw(116, 296, 8); d.screw(236, 296, 8); d.screw(236, 176, 8)
	# barrel
	tube = rr(330, 60, 360, 214, 16)
	d.part(tube, "darktube", 9, inside=stripes(d, 316, 560, 60, 274, 52, 74, 2.05)+
		'<rect x="330" y="60" width="360" height="214" fill="%s" opacity=".55"/><rect x="330" y="96" width="360" height="20" fill="#fff" opacity=".30"/>' % d.radial(((0, "#ffffff", 0), (.6, "#000000", 0), (1, "#000000", .95)), .5, .38, .7))
	d.line("M612 68v198", OUT, 5, .7)
	d.line("M618 70v194", "#fff", 3, .25)
	d.part(rr(246, 50, 98, 236, 22), "tube", 9)
	d.line("M268 68v200M322 68v200", OUT, 4, .45)
	d.screw(295, 92, 9); d.screw(295, 246, 9)
	# mouth
	d.part(ell(690, 167, 56, 122), "steel", 9)
	d.part(ell(698, 167, 39, 96), "night", 6, 0, False)
	d.raw('<ellipse cx="690" cy="167" rx="25" ry="74" fill="%s"/>' % d.radial(((0, "#ffb42a", .9), (.5, "#e0621a", .5), (1, "#e0621a", 0))))
	d.line("M658 84q-16 40 -16 82", "#fff", 7, .6)
	# hinge
	d.part(ell(354, 310, 56, 56), "steel", 9)
	d.part(ell(354, 310, 34, 34), "dark", 6, back=False)
	d.light(354, 310, 19, 19, "#fff2a8", "#ffb81c", "#8a4a04")
	return d


def chemist():
	d = Drawing(760, 520, 24)
	# butt
	d.part(rr(88, 270, 60, 100, 9), "darktube", 8)
	d.part(rr(20, 226, 82, 206, 24), "green", 9)
	d.line("M42 256v140", "#e6ffc8", 9, .7)
	# grip
	d.part(poly(((176, 358), (290, 358), (252, 506), (134, 490)), 18), "green", 9)
	d.part(poly(((234, 366), (292, 366), (254, 498), (206, 494)), 9), "rubber", 6, back=False)
	for k in range(4):
		d.line("M%g %gl32 5" % (238-k*6, 394+k*24), "#666c7b", 5, .8)
	# tank
	t = "translate(228 154) rotate(-21)"
	i = Drawing(1, 1, 24)
	liquid = i.gradient(("#efff9a", "#a6ff2c", "#54d812", "#1f9a14"))
	i.part(rr(-112, -92, 224, 214, 22), "glass", 9, .4, inside=
		'<g transform="rotate(21)"><path d="M-190 -34q24 -18 48 0t48 0t48 0t48 0t48 0t48 0t48 0V240H-190Z" fill="%s"/></g>' % liquid)
	for x, y, r in ((-66, 60, 13), (-20, 88, 9), (22, 44, 17), (62, 82, 10), (-34, 20, 8), (52, 14, 7), (-76, 96, 7)):
		i.raw('<circle cx="%g" cy="%g" r="%g" fill="#f4ffc8" opacity=".5"/><circle cx="%g" cy="%g" r="%g" fill="#fff" opacity=".9"/>' % (x, y, r, x-r*.3, y-r*.35, r*.32))
	i.line("M82 -56v140", "#ffffff", 15, .82)
	i.line("M58 -56v50", "#ffffff", 7, .6)
	i.line("M-92 -50v120", "#eaffb0", 6, .5)
	i.part(rr(-126, -146, 252, 72, 18), "darktube", 9)
	for x in range(-92, 110, 30):
		i.line("M%g -128v36" % x, OUT, 6, .5)
	d.back.append(None)
	tank = '<g transform="%s">%s</g>' % (t, i.svg())
	d.raw(tank)
	# body
	d.part(poly(((132, 262), (292, 262), (372, 212), (412, 212), (412, 372), (376, 430), (326, 430), (290, 372), (132, 372)), 16), "steel", 9)
	d.line("M152 284h144l70 -44", "#fff", 8, .5)
	d.part(rr(190, 298, 116, 32, 14), "night", 6, .3, False)
	d.line("M206 314h84", "#9dff3a", 11, .95); d.line("M208 312h60", "#f0ffc0", 4, .95)
	d.screw(162, 314, 10); d.screw(348, 396, 9)
	d.part(poly(((376, 200), (440, 192), (440, 388), (376, 380)), 12), "tube", 9)
	# green ring
	d.part(poly(((434, 196), (474, 202), (506, 246), (506, 334), (474, 378), (434, 386)), 18), "green", 9)
	d.line("M448 222l22 6l20 28", "#eaffc8", 9, .8)
	# neck and nozzle
	d.part(rr(498, 246, 78, 92, 8), "darktube", 8)
	for x in (522, 544):
		d.line("M%g 254v76" % x, OUT, 5, .5)
	for y in (196, 382):
		d.part(ell(676, y, 25, 22), "orange", 8)
	d.part(poly(((566, 234), (690, 200), (690, 384), (566, 350)), 13), "steel", 9)
	d.line("M586 254l86 -23", "#fff", 7, .5)
	d.light(624, 292, 21, 21, "#eaffa0", "#6fe81e", "#1a6a14")
	d.part(rr(680, 188, 62, 208, 24), "green", 9)
	d.part(ell(722, 292, 24, 78), "night", 6, 0, False)
	d.raw('<ellipse cx="722" cy="292" rx="18" ry="62" fill="%s"/>' % d.radial(((0, "#f6ffc0", 1), (.45, "#9dff2a", .95), (1, "#2a8a10", .25))))
	d.back = [b for b in d.back if b]
	# the cap of the tank is above the top
	d.h += 44
	content = d.svg()
	d.svg = lambda: '<g transform="translate(0 44)">%s</g>' % content
	return d


def assault():
	d = Drawing(760, 490, 24)
	d.part(rr(16, 142, 110, 220, 26), "darktube", 9)
	for y in (190, 222, 254, 286):
		d.line("M34 %gh40" % y, OUT, 7, .6)
	# grip
	d.part(poly(((170, 380), (290, 380), (280, 476), (160, 470)), 14), "rubber", 9)
	d.line("M182 452h84", "#4fb2ff", 7, .9)
	d.line("M186 404h82M184 424h82", "#666c7b", 5, .8)
	d.tubeline("M290 392h44q12 0 12 -20", "#3d424f", 10)
	# rails
	d.part(rr(140, 52, 148, 62, 16), "steel", 8)
	d.part(poly(((292, 92), (318, 46), (430, 40), (446, 92)), 14), "dark", 8)
	d.part(rr(338, 28, 86, 26, 9), "red", 6)
	d.shine(350, 34, 46, 6, .7)
	# front tube
	d.part(rr(372, 98, 200, 250, 12), "darktube", 9)
	for y in (150, 196, 242, 288):
		d.line("M392 %gh160" % y, OUT, 6, .55); d.line("M392 %gh160" % (y+5), "#4fb2ff", 2.5, .5)
	# body
	d.part(poly(((112, 112), (346, 92), (346, 384), (140, 384), (104, 340), (96, 170)), 24), "steel", 9)
	d.line("M130 138l196 -17", "#fff", 9, .5)
	d.part(rr(152, 166, 136, 138, 22), "night", 8, .3, False)
	d.part(rr(168, 182, 104, 106, 14), "blue", 5, .9, False)
	d.halo(220, 236, 60, 60, "#dff4ff", .85)
	d.line("M184 200h50", "#ffffff", 9, .85)
	d.line("M118 336h222", OUT, 17); d.line("M118 336h222", "#ffcb2b", 9)
	d.screw(128, 178, 8); d.screw(320, 150, 8); d.screw(316, 292, 8)
	# energy ring
	d.part(poly(((338, 84), (380, 80), (404, 130), (404, 340), (380, 392), (338, 392)), 16), "blue", 9)
	d.line("M354 108q22 60 22 130", "#e8f7ff", 10, .85)
	# cell below
	d.part(rr(486, 330, 110, 66, 18), "dark", 8)
	d.part(poly(((372, 346), (494, 334), (520, 400), (486, 446), (398, 452), (366, 400)), 18), "blue", 9)
	d.line("M396 368l84 -8", "#e8f7ff", 10, .85)
	# mouth
	d.part(poly(((556, 40), (640, 26), (640, 436), (556, 416)), 24), "white", 9)
	d.line("M580 64v320", "#ffffff", 11, .95); d.line("M612 60v330", "#8f9ab4", 5, .8)
	d.part(ell(662, 231, 78, 206), "white", 9)
	d.part(ell(674, 231, 57, 164), "night", 7, 0, False)
	d.raw('<ellipse cx="676" cy="231" rx="47" ry="146" fill="%s"/>' % d.radial(((0, "#ffffff", 1), (.35, "#9fdcff", 1), (.72, "#2f8dff", 1), (1, "#0c3d9c", 1))))
	d.raw('<ellipse cx="674" cy="231" rx="30" ry="98" fill="none" stroke="#e8f8ff" stroke-width="6" opacity=".8"/>')
	d.line("M610 92q-20 60 -20 136", "#fff", 8, .9)
	return d


# --- objects ----------------------------------------------------------------


def mine():
	d = Drawing(560, 540, 24)
	for m in (1, -1):
		def q(x):
			return 280+m*x
		d.part(poly(((q(70), 400), (q(186), 384), (q(262), 500), (q(232), 526), (q(112), 508)), 20), "dark", 9)
		d.part(poly(((q(156), 430), (q(196), 424), (q(230), 484), (q(178), 488)), 8), "orange", 6, .7, False)
	body = "M24 316C24 200 130 142 280 142C430 142 536 200 536 316C536 404 430 458 280 458C130 458 24 404 24 316Z"
	band = "M10 300Q280 350 550 300L550 392Q280 450 10 392Z"
	b = d.id()
	d.defs.append('<clipPath id="%s"><path d="%s"/></clipPath>' % (b, band))
	d.part(body, "steel", 10, inside='<g clip-path="url(#%s)"><rect y="280" width="560" height="190" fill="#1b1e26"/>%s<rect y="300" width="560" height="14" fill="#fff" opacity=".22"/></g><path d="%s" fill="none" stroke="%s" stroke-width="8"/><path d="M96 230Q180 178 270 176" fill="none" stroke="#fff" stroke-opacity=".65" stroke-width="13" stroke-linecap="round"/>' % (
		b, stripes(d, -20, 600, 280, 470, 58, 66, 2.05), band, OUT))
	d.screw(112, 268, 10); d.screw(446, 268, 10)
	d.part(poly(((158, 132), (402, 132), (428, 178), (400, 206), (160, 206), (132, 178)), 18), "tube", 9)
	d.part("M182 146C182 60 220 22 280 22C340 22 378 60 378 146Z", ("#ffc0b4", "#ff4a40", "#e0141f", "#8a0818"), 9)
	d.raw('<path d="M214 118C214 74 234 50 262 46" fill="none" stroke="#fff" stroke-width="15" stroke-linecap="round" opacity=".9"/>')
	return d


def crate():
	d = Drawing(560, 560, 24)
	d.part(poly(((60, 150), (290, 60), (500, 130), (500, 420), (300, 526), (60, 440)), 12), "wood", 9)
	d.part(poly(((66, 152), (288, 66), (494, 132), (298, 214)), 6), ("#ffd890", "#f3b04c", "#d98d2c"), 8, .8, False)
	d.part(poly(((62, 156), (298, 220), (298, 520), (62, 436)), 6), ("#ffc563", "#e8982f", "#b86c18"), 8, .8, False)
	d.part(poly(((302, 220), (498, 136), (498, 416), (302, 518)), 6), ("#d78b2c", "#b06a1c", "#7e4710"), 8, .6, False)
	d.part(poly(((92, 200), (268, 246), (268, 470), (92, 410)), 8), ("#3a2f2c", "#221c1e", "#17131a"), 7, .4, False)
	for x, y in ((146, 246), (202, 260)):
		d.part("M%g %gc0 -40 10 -56 19 -64c9 8 19 28 19 72v112l-38 -10Z" % (x, y+40), "yellow", 6, .9, False)
		d.line("M%g %gl38 10" % (x, y+128), "#8a4f05", 6, .8)
	c = d.id()
	d.defs.append('<clipPath id="%s"><path d="M332 250L470 192V398L332 468Z"/></clipPath>' % c)
	d.shape("M332 250L470 192V398L332 468Z", "#1b1e26")
	d.raw('<g clip-path="url(#%s)">%s</g>' % (c, "".join('<path d="M%d 480L%d 180h34L%d 480Z" fill="%s"/>' % (x, x+170, x+34, d.gradient(MATERIALS["yellow"])) for x in range(180, 480, 72))))
	d.line("M332 250L470 192V398L332 468Z", OUT, 8)
	d.line("M130 150l150 -56M180 164l160 -62", "#8a4f1a", 5, .7)
	d.line("M76 174l216 60", "#fff0c0", 6, .7)
	for x, y in ((76, 196), (284, 250), (284, 496), (76, 420)):
		d.screw(x, y, 7)
	# no empty border
	d.w, d.h = 464, 490
	content = d.svg()
	d.svg = lambda: '<g transform="translate(-48 -48)">%s</g>' % content
	return d


def hammer():
	d = Drawing(560, 360, 22)
	d.part(rr(14, 156, 400, 54, 20), "wood", 9)
	for x in (70, 160, 250):
		d.line("M%g 184q30 -10 62 0" % x, "#5b3015", 5, .6)
	d.part(rr(22, 146, 116, 74, 20), "rubber", 8)
	for x in (50, 74, 98, 122):
		d.line("M%g 158v50" % (x-6), "#6a7080", 5, .8)
	d.part(rr(356, 32, 152, 296, 20), "steel", 10)
	d.part(rr(344, 20, 176, 74, 16), "tube", 9)
	d.part(rr(344, 266, 176, 74, 16), "tube", 9)
	d.line("M382 110v140", "#fff", 11, .5)
	d.screw(434, 182, 18)
	return d


def pistol():
	d = Drawing(560, 300, 22)
	d.part(poly(((66, 116), (196, 120), (158, 286), (38, 270)), 18), "rubber", 9)
	for k in range(4):
		d.line("M%g %gl66 9" % (76-k*6, 160+k*26), "#666c7b", 6, .8)
	d.tubeline("M186 150q8 54 62 50q36 -4 40 -52", "#3d424f", 14)
	d.line("M226 146q-10 16 0 34", "#f2352f", 9)
	d.part(rr(150, 104, 330, 50, 10), "dark", 8)
	d.part(poly(((40, 34), (520, 34), (534, 50), (534, 118), (190, 124), (52, 124), (30, 94)), 12), "white", 9)
	d.line("M62 54h440", "#fff", 9, .95)
	for x in (74, 98, 122, 146):
		d.line("M%g 62l-10 48" % x, "#6e7890", 8, .9)
	d.part(rr(284, 58, 130, 34, 8), "steel", 6, .7, False)
	d.part(rr(500, 46, 44, 66, 10), "red", 8)
	d.part(rr(470, 16, 44, 24, 7), "dark", 7)
	return d


def shotgun():
	d = Drawing(1024, 256, 22)
	# stock
	d.part("M30 70Q60 34 150 46L250 74L196 118Q168 140 172 158Q178 178 230 170L420 128L430 164L250 212Q206 232 150 222Q92 208 50 158Q20 112 30 70Z", "wood", 10)
	d.line("M64 84q60 -26 130 4M70 122q40 14 60 44", "#5b3015", 6, .55)
	d.line("M64 66q50 -14 104 0", "#ffe0b8", 9, .6)
	d.part("M30 70Q42 52 58 48Q46 112 78 158Q104 196 150 222Q92 208 50 158Q20 112 30 70Z", "rubber", 7)
	# barrels
	d.part(rr(560, 104, 262, 54, 16), "darktube", 9)
	d.part(rr(520, 42, 372, 72, 12), "tube", 10)
	d.line("M540 60h330", "#fff", 9, .65)
	d.part(poly(((224, 30), (560, 38), (560, 142), (300, 150), (196, 112)), 14), "steel", 10)
	d.line("M250 50l290 8", "#fff", 10, .6)
	d.part(rr(330, 74, 132, 40, 10), "night", 7, .4, False)
	d.part(rr(344, 82, 58, 24, 8), "red", 5, .8, False); d.part(rr(400, 82, 34, 24, 5), "yellow", 5, .8, False)
	d.screw(252, 104, 9); d.screw(508, 118, 9)
	# rail and sight
	d.part(rr(292, 14, 252, 28, 9), "dark", 7)
	for x in range(318, 530, 34):
		d.line("M%g 20v14" % x, OUT, 6, .7)
	d.part(poly(((800, 14), (842, 14), (850, 46), (792, 46)), 7), "yellow", 7)
	# pump
	d.part(rr(568, 116, 214, 78, 26), "wood", 10)
	for x in range(606, 764, 34):
		d.line("M%g 136v40" % x, "#5b3015", 9, .8); d.line("M%g 136v40" % (x+6), "#ffe0b8", 3, .45)
	d.line("M596 128h158", "#ffe0b8", 7, .55)
	# mouth
	d.part(poly(((872, 30), (960, 22), (1000, 128), (872, 138)), 14), "dark", 10)
	d.line("M890 48l58 -5", "#fff", 8, .45)
	d.part(rr(846, 28, 36, 128, 9), "steel", 8)
	d.tubeline("M262 146q-14 10 -8 26", "#f2352f", 9)
	d.line("M970 52l16 54", "#ffb42a", 9, .85)
	return d


def grenade_launcher():
	d = Drawing(896, 256, 22)
	# stock
	d.part("M34 86Q40 34 104 36L236 40Q280 46 306 92L226 126Q170 146 138 182Q104 214 58 204Q26 190 34 86Z", "red", 10)
	d.line("M66 74q60 -26 150 -8", "#ffe0d8", 11, .75)
	d.line("M84 178q34 -10 74 -48", "#5a0713", 7, .45)
	d.part("M34 86Q36 58 54 46Q50 128 62 176Q72 200 104 200Q80 222 50 208Q18 190 34 86Z", "rubber", 7)
	# grip and trigger
	d.part(poly(((300, 168), (404, 172), (380, 238), (322, 236)), 12), "rubber", 8)
	for k in range(3):
		d.line("M%g %gl52 2" % (326+k*3, 190+k*15), "#666c7b", 5, .8)
	# barrel
	d.part(rr(520, 38, 280, 158, 16), "tube", 10)
	d.line("M540 66h230", "#fff", 11, .6)
	d.part(poly(((286, 32), (560, 32), (560, 196), (300, 196), (232, 142)), 20), "steel", 10)
	d.line("M308 54h230", "#fff", 11, .6)
	# drum with grenades
	d.part(ell(438, 122, 78, 78), "dark", 10)
	for k in range(6):
		a = math.radians(60*k+30)
		x, y = 438+47*math.cos(a), 122+47*math.sin(a)
		d.part(ell(x, y, 18, 18), "red" if k % 2 else "orange", 5, .7, False)
		d.raw('<circle cx="%g" cy="%g" r="4.5" fill="#fff" opacity=".85"/>' % (x-6, y-6))
	d.screw(438, 122, 14)
	d.part(rr(586, 38, 54, 158, 8), "night", 7, .4, False)
	d.halo(613, 117, 26, 70, "#ff9f24", .9)
	d.line("M613 66v102", "#ffcb2b", 9, .9)
	d.screw(676, 64, 9); d.screw(676, 170, 9)
	# rail and sight
	d.part(rr(300, 12, 252, 26, 9), "dark", 7)
	for x in range(326, 536, 34):
		d.line("M%g 18v13" % x, OUT, 6, .7)
	d.part(poly(((694, 6), (744, 6), (756, 42), (684, 42)), 8), "red", 7)
	# mouth
	d.part(poly(((754, 26), (816, 18), (872, 206), (754, 210)), 14), "red", 10)
	d.line("M776 46l30 -4", "#ffe0d8", 11, .85)
	d.line("M772 58v130", "#5a0713", 7, .4)
	d.tubeline("M416 206q14 10 4 28", "#f2352f", 9)
	d.part(rr(726, 22, 40, 192, 10), "white", 9)
	d.line("M838 98l22 82", "#5a0713", 9, .5)
	return d


def laser():
	d = Drawing(896, 384, 22)
	# butt
	d.tubeline("M140 292h100l60 -90", "#5a606e", 34)
	d.part(rr(104, 64, 58, 126, 18), "rubber", 8)
	d.part(rr(24, 62, 104, 224, 34), "blue", 10)
	d.line("M52 94v136", "#e8f7ff", 12, .75)
	d.line("M94 102v148", "#0a2f70", 6, .45)
	# grip and trigger
	d.part("M282 120Q330 100 366 136L374 158L318 196L290 270Q276 296 232 290Q196 282 208 246Q230 164 282 120Z", "blue", 10)
	d.line("M286 146q-34 40 -48 100", "#e8f7ff", 10, .7)
	d.screw(308, 146, 13)
	# battery below
	d.part(poly(((520, 246), (690, 250), (664, 318), (534, 350)), 14), "dark", 9)
	d.line("M556 284l90 -10M556 310l76 -14", "#4fb2ff", 8, .9)
	# body
	d.part(poly(((282, 40), (714, 40), (714, 270), (430, 270), (402, 212), (366, 212), (352, 150), (282, 142)), 16), "steel", 10)
	d.line("M306 64h380", "#fff", 11, .6)
	# the light behind glass
	d.part(rr(404, 92, 226, 92, 30), "night", 9, .4, False)
	d.halo(517, 138, 118, 50, "#2f8dff", .95)
	d.line("M432 138q22 -34 44 0t44 0t44 0t38 -4", "#9fdcff", 15, .95); d.line("M432 138q22 -34 44 0t44 0t44 0t38 -4", "#fff", 6)
	d.shine(428, 104, 130, 9, .55)
	d.line("M470 232h206", OUT, 21); d.line("M470 232h206", "#ffcb2b", 11)
	d.screw(676, 78, 10); d.screw(676, 194, 10); d.screw(330, 104, 10)
	# rail
	d.part(poly(((330, 40), (352, 10), (550, 10), (590, 40)), 9), "dark", 8)
	d.line("M372 26h160", "#4fb2ff", 7, .9)
	# rings and mouth
	d.part(rr(640, 20, 26, 60, 8), "blue", 7)
	d.part(poly(((752, 50), (812, 58), (858, 158), (838, 176), (838, 214), (752, 250)), 12), "dark", 10)
	d.line("M776 78l32 4", "#fff", 8, .45)
	d.part(rr(708, 32, 58, 236, 16), "white", 10)
	d.line("M728 58v180", "#fff", 10, .95); d.line("M752 60v180", "#8f9ab4", 5, .8)
	d.tubeline("M386 220q8 16 -12 34", "#f2352f", 10)
	d.light(822, 158, 27, 45, "#dff4ff", "#2f8dff", "#0c3d9c")
	return d


def katana():
	d = Drawing(1024, 256, 20)
	blade = "M412 92Q690 104 1000 58Q960 118 884 150Q650 168 412 160Z"
	d.part(blade, ("#ffffff", "#e6ecf6", "#aeb8cc", "#6d7890"), 9, inside='<path d="M412 134Q470 118 520 134T630 132T740 130T850 118T1000 58L1010 180H412Z" fill="#ffffff" opacity=".62"/>')
	d.line("M432 108Q700 118 950 78", "#69758d", 5, .6)
	d.line("M432 150Q650 156 872 140", "#8fd8ff", 6, .85)
	d.part(rr(400, 84, 48, 84, 9), "yellow", 7)
	# grip
	d.part(rr(208, 88, 186, 74, 24), "rubber", 9)
	for x in range(246, 380, 40):
		d.part(poly(((x, 98), (x+17, 125), (x, 152), (x-17, 125)), 4), "red", 4, .7, False)
	d.line("M232 100h142", "#fff", 5, .35)
	d.part(rr(194, 82, 34, 86, 13), "yellow", 8)
	# guard
	d.part(rr(376, 26, 40, 198, 16), "yellow", 9)
	d.line("M390 48v150", "#fffbe0", 7, .85)
	return d


def blob(liquid=("#f4ff9a", "#9cf52a", "#4fc814", "#1f7e12")):
	d = Drawing(360, 240, 16)
	d.part("M344 128C344 178 292 214 236 214C206 236 150 234 128 212C84 226 30 200 34 158C8 132 20 88 58 82C74 40 138 20 180 42C220 10 296 26 306 70C334 84 344 104 344 128Z", liquid, 8)
	for x, y, r in ((112, 150, 24), (190, 168, 17), (252, 118, 26), (158, 88, 15), (70, 128, 11), (290, 156, 11)):
		d.raw('<circle cx="%g" cy="%g" r="%g" fill="#eaffb0" opacity=".45"/><circle cx="%g" cy="%g" r="%g" fill="#fff" opacity=".9"/>' % (x, y, r, x-r*.3, y-r*.35, r*.3))
	d.line("M96 74q40 -28 82 -12", "#ffffff", 13, .85)
	return d


def puddle():
	d = Drawing(760, 236, 15)
	# the lower edge lies on the floor
	d.part("M14 196C6 160 54 146 92 150C96 112 146 104 170 124C186 60 236 66 246 112C276 88 316 84 336 104C340 30 396 26 402 96C440 74 492 82 508 118C528 82 580 82 588 130C632 112 690 124 688 156C730 154 760 172 744 200C716 228 40 230 14 196Z",
		("#efff8a", "#9af02c", "#4cc016", "#1d7414"), 8)
	d.shape("M40 196C160 176 560 176 712 194C640 214 130 216 40 196Z", "#165c14", .55)
	for x, y, r in ((130, 168, 17), (222, 146, 13), (300, 158, 23), (372, 78, 12), (438, 150, 18), (560, 158, 21), (646, 170, 12), (500, 172, 9)):
		d.raw('<circle cx="%g" cy="%g" r="%g" fill="#eaffb0" opacity=".5"/><circle cx="%g" cy="%g" r="%g" fill="#fff" opacity=".9"/>' % (x, y, r, x-r*.3, y-r*.35, r*.3))
	d.line("M198 104q8 -22 24 -20M352 84q4 -30 20 -34M534 114q14 -14 30 -4M108 160q14 -20 36 -18", "#ffffff", 8, .85)
	return d


def drop():
	d = Drawing(200, 240, 14)
	d.part("M100 14C116 66 176 104 176 156A76 72 0 0 1 24 156C24 104 84 66 100 14Z", ("#f4ff9a", "#9cf52a", "#4fc814", "#1f7e12"), 8)
	d.line("M58 160q4 30 30 38", "#fff", 11, .85)
	return d


def bullet():
	d = Drawing(220, 240, 14)
	d.part("M58 124C58 60 88 24 110 12C132 24 162 60 162 124Z", ("#ffd9b0", "#f0904a", "#b8561c"), 8)
	d.part(rr(58, 114, 104, 110, 9), "yellow", 8)
	d.line("M62 196h96", "#7a4505", 8, .8)
	d.line("M82 130v54", "#fff8d0", 10, .9)
	return d


def cross_shape():
	d = Drawing(240, 240, 12)
	d.part(plus(120, 120, 100, 37, 12), ("#f4fff9", "#a8ffd8", "#3ce6a0", "#14a870"), 8)
	d.shape(plus(120, 118, 74, 17, 7), "#ffffff", .92)
	return d


# --- class symbols ----------------------------------------------------------
CLASS_COLOURS = (("#ff7a72", "#e02632", "#7c0c1e"), ("#a4ffc8", "#28c878", "#0b6240"), ("#ffc27a", "#f5821a", "#8a3c04"),
	("#ffec8c", "#f6b414", "#8a5604"), ("#d0ff7c", "#58cc22", "#1a6412"), ("#a4dcff", "#2f8ff0", "#0d3c8e"))


def symbol(i, colour="#fff"):
	"""in a square of 100, the centre is 50/50"""
	s = 'fill="none" stroke="%s" stroke-linecap="round" stroke-linejoin="round" stroke-width="8"' % colour
	if i == 0:
		return '<circle cx="50" cy="50" r="24" %s/><path d="M50 14v22M50 64v22M14 50h22M64 50h22" %s/><circle cx="50" cy="50" r="5" fill="%s"/>' % (s, s, colour)
	if i == 1:
		return '<path d="%s" fill="%s"/>' % (plus(50, 50, 33, 12, 4), colour)
	if i == 2:
		return '<path transform="translate(50 52) rotate(45) scale(.62)" d="M-13 56V-6C-34 -14 -42 -36 -34 -56L-14 -38L14 -38L34 -56C42 -36 34 -14 13 -6V56Q0 70 -13 56Z" fill="%s"/>' % colour
	if i == 3:
		spikes = "".join('<path d="M50 50m0 -34v10" transform="rotate(%d 50 50)" %s/>' % (k*45, s) for k in range(8))
		return spikes+'<circle cx="50" cy="50" r="22" fill="%s"/><circle cx="42" cy="46" r="4.5" fill="#5a3604"/><circle cx="58" cy="46" r="4.5" fill="#5a3604"/><path d="M41 57q9 8 18 0" stroke="#5a3604" stroke-width="4.5" fill="none" stroke-linecap="round"/>' % colour
	if i == 4:
		return '<path d="M41 18h18M44 20v22L24 74Q20 84 31 84H69Q80 84 76 74L56 42V20" %s/><path d="M36 62H64L71 75Q73 79 68 79H32Q27 79 29 75Z" fill="%s"/>' % (s, colour)
	return '<path d="M40 32q-12 18 0 36M60 32q12 18 0 36M26 20q-20 30 0 60M74 20q20 30 0 60" %s/>' % s


def badge(i):
	c = CLASS_COLOURS[i]
	d = Drawing(100, 100, 0)
	f = d.radial(((0, c[0], 1), (.5, c[1], 1), (1, c[2], 1)), .5, .22, .95)
	d.raw('<rect x="3" y="3" width="94" height="94" rx="22" fill="%s" stroke="%s" stroke-width="6"/>' % (f, OUT))
	d.raw('<rect x="8.500" y="8.500" width="83" height="83" rx="17" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width="3"/>')
	d.raw('<path d="M12 40V26Q12 12 26 12H74Q88 12 88 26V40Q50 52 12 40Z" fill="#fff" opacity=".20"/>')
	d.raw('<g transform="translate(9 9) scale(.82)"><g transform="translate(0 3)" opacity=".55">%s</g>%s</g>' % (symbol(i, "#05070d"), symbol(i)))
	return d


def place(d, x, y, w, h, pad=0, angle=0, stretch=False, align=.5):
	"""an svg group which fits the drawing into the box"""
	s = d.svg()
	bw, bh = w-2*pad, h-2*pad
	if angle:
		a = math.radians(abs(angle))
		tw, th = d.w*math.cos(a)+d.h*math.sin(a), d.w*math.sin(a)+d.h*math.cos(a)
	else:
		tw, th = d.w, d.h
	k = min(bw/tw, bh/th)
	if stretch:
		return '<g transform="translate(%.2f %.2f) scale(%.4f %.4f)">%s</g>' % (x+pad, y+pad, bw/d.w, bh/d.h, s)
	return '<g transform="translate(%.2f %.2f) rotate(%g) scale(%.4f) translate(%.2f %.2f)">%s</g>' % (x+w/2, y+pad+th*k/2+(bh-th*k)*align, angle, k, -d.w/2, -d.h/2, s)
