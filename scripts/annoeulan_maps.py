#!/usr/bin/env python3
"""AnnoeuLan Edition - builds the maps Givrefolie, Cactorama and Lianapolis.

usage: python3 scripts/annoeulan_maps.py [output directory]

Each map is a list of solid boxes, items and decorations. The borders of the tiles are chosen with
the same rules as in the map editor (datasrc/editor/automap). The result is an ordinary map which
can be opened and changed in the editor of the game."""
import json, os, random, re, struct, sys, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "datasrc")
VFLIP, HFLIP, ROTATE = 1, 2, 8
ENTITY = 191
SPAWN, RED, BLUE, FLAG_RED, FLAG_BLUE, ARMOR, HEALTH, SHOTGUN, GRENADE, NINJA, LASER = range(1, 12)


def rules(tileset, name):
	text = open(os.path.join(ROOT, "editor", "automap", tileset + ".json")).read()
	data = json.loads(re.sub(r",(\s*[}\]])", r"\1", text))
	for entry in data["tileset"]:
		if name in entry:
			return entry[name]
	raise KeyError(name + " in " + str([list(e)[0] for e in data["tileset"]]))


def automap(grid, conf, rnd):
	"""the same steps as CTilesetMapper::Proceed"""
	h, w = len(grid), len(grid[0])
	idx = [[1 if c else 0 for c in row] for row in grid]
	flags = [[0]*w for _ in range(h)]
	for y in range(h):
		for x in range(w):
			if not idx[y][x]:
				continue
			idx[y][x] = conf["basetile"]
			for r in conf["rules"]:
				ok = True
				for c in r.get("condition", []):
					v = idx[min(max(y+c["y"], 0), h-1)][min(max(x+c["x"], 0), w-1)]
					want = c["value"]
					if (want == "empty" and v) or (want == "full" and not v) or (isinstance(want, int) and v != want):
						ok = False
						break
				chance = r.get("random", 0)
				if ok and (chance <= 1 or int(rnd.random()*chance) == 1):
					idx[y][x] = r["index"]
					f = {90: ROTATE, 180: HFLIP | VFLIP, 270: HFLIP | VFLIP | ROTATE}.get(r.get("rotate", 0), 0)
					# the names of the flags are swapped in the editor as well
					if r.get("hflip"):
						f ^= HFLIP if f & ROTATE else VFLIP
					if r.get("vflip"):
						f ^= VFLIP if f & ROTATE else HFLIP
					flags[y][x] = f
	return [[(idx[y][x], flags[y][x]) for x in range(w)] for y in range(h)]


def ints(text, num):
	raw = text.encode().ljust(num*4, b"\0")
	v = list(struct.unpack(">%di" % num, bytes((c+128) % 256 for c in raw)))
	v[-1] &= ~0xff
	return v


def fx(v):
	return int(round(v*1024))


class Map:
	def __init__(self, name, w, h, seed, mirror=False):
		self.name, self.w, self.h, self.mirror = name, w, h, mirror
		self.rnd = random.Random(seed)
		self.solid = [[0]*w for _ in range(h)]
		self.back = [[0]*w for _ in range(h)]
		self.items = {}
		self.images, self.data, self.groups, self.layers = [], [], [], []
		self.envs, self.points = [], []
		self.deco = {}

	# layout
	def fill(self, x, y, w, h, value=1, grid=None):
		grid = self.solid if grid is None else grid
		for yy in range(max(y, 0), min(y+h, self.h)):
			for xx in range(max(x, 0), min(x+w, self.w)):
				grid[yy][xx] = value
				if self.mirror:
					grid[yy][self.w-1-xx] = value

	def carve(self, x, y, w, h):
		self.fill(x, y, w, h, 0)

	def cave(self, x, y, w, h):
		self.fill(x, y, w, h, 1, self.back)

	def item(self, kind, *places):
		for x, y in places:
			assert not self.solid[y][x], "%s: item %d in a wall at %d %d" % (self.name, kind, x, y)
			assert (x, y) not in self.items, "%s: two items at %d %d" % (self.name, x, y)
			self.items[x, y] = kind
			if self.mirror:
				other = {RED: BLUE, BLUE: RED, FLAG_RED: FLAG_BLUE, FLAG_BLUE: FLAG_RED}.get(kind, kind)
				self.items.setdefault((self.w-1-x, y), other)

	def doodad(self, layer, box, x, floor):
		"""box: x y w h in tiles of the image. Stands on the row floor"""
		grid = self.deco.setdefault(layer, [[(0, 0)]*self.w for _ in range(self.h)])
		bx, by, bw, bh = box
		for yy in range(bh):
			for xx in range(bw):
				px, py = x+xx, floor-bh+yy
				if 0 <= px < self.w and 0 <= py < self.h:
					grid[py][px] = ((by+yy)*16+bx+xx, 0)

	# file
	def blob(self, raw):
		self.data.append(raw)
		return len(self.data)-1

	def image(self, name, w, h):
		self.images.append((2, w, h, 1, self.blob(name.encode()+b"\0"), -1, 1))
		return len(self.images)-1

	def group(self, para_x, para_y, off_x=0, off_y=0, name=""):
		self.groups.append([3, off_x, off_y, para_x, para_y, len(self.layers), 0, 0, 0, 0, 0, 0]+ints(name, 3))

	def tiles(self, grid, image, color=(255, 255, 255, 255), game=False, detail=False, name=""):
		raw = b"".join(struct.pack("4B", i, f, 0, 0) for row in grid for i, f in row)
		self.layers.append([0, 2, int(detail), 3, self.w, self.h, int(game)]+list(color)+[-1, 0, image, self.blob(raw)]+ints(name, 3))
		self.groups[-1][6] += 1

	def quads(self, quads, image, detail=True, name=""):
		raw = b"".join(struct.pack("<38i", *q) for q in quads)
		self.layers.append([0, 3, int(detail), 2, len(quads), self.blob(raw), image]+ints(name, 3))
		self.groups[-1][6] += 1

	def quad(self, x, y, w, h, colors=None, env=-1, env_offset=0):
		"""x y: middle, colors: top left, top right, bottom left, bottom right"""
		colors = colors or [(255, 255, 255, 255)]*4
		v = []
		for px, py in ((x-w/2, y-h/2), (x+w/2, y-h/2), (x-w/2, y+h/2), (x+w/2, y+h/2), (x, y)):
			v += [fx(px), fx(py)]
		for c in colors:
			v += list(c)
		return v+[0, 0, 1024, 0, 0, 1024, 1024, 1024]+[env, env_offset, -1, 0]

	def envelope(self, points):
		"""position: (ms, x, y, degrees), linear"""
		self.envs.append([2, 3, len(self.points), len(points)]+ints("", 8)+[1])
		for t, x, y, a in points:
			self.points.append((t, 1, fx(x), fx(y), fx(a), 0))
		return len(self.envs)-1

	def game(self):
		grid = [[(1, 0) if self.solid[y][x] else (0, 0) for x in range(self.w)] for y in range(self.h)]
		for (x, y), kind in self.items.items():
			grid[y][x] = (ENTITY+kind, 0)
		self.tiles(grid, -1, game=True, name="Game")

	def check(self):
		"""everything that can be collected has to be reachable, and nobody may leave the map"""
		start = next(iter(self.items))
		seen, todo = {start}, [start]
		while todo:
			x, y = todo.pop()
			for nx, ny in ((x+1, y), (x-1, y), (x, y+1), (x, y-1)):
				if 0 <= nx < self.w and 0 <= ny < self.h and not self.solid[ny][nx] and (nx, ny) not in seen:
					seen.add((nx, ny))
					todo.append((nx, ny))
		assert set(self.items) <= seen, "%s: unreachable %s" % (self.name, set(self.items)-seen)
		for y in range(self.h):
			assert self.solid[y][0] and self.solid[y][-1], "%s: open side" % self.name
		assert all(self.solid[-1]), "%s: open floor" % self.name
		for (x, y), kind in self.items.items():
			if kind <= FLAG_BLUE:
				assert self.solid[y+1][x], "%s: spawn or flag without floor at %d %d" % (self.name, x, y)
		air = sum(1 for row in self.solid for c in row if not c)
		assert len(seen) == air, "%s: %d closed tiles" % (self.name, air-len(seen))

	def save(self, folder):
		self.check()
		items = [(0, 0, [1]), (1, 0, [1, -1, -1, -1, -1])]
		for kind, entries in ((2, self.images), (3, self.envs), (4, self.groups), (5, self.layers)):
			items += [(kind, i, e) for i, e in enumerate(entries)]
		items.append((6, 0, [v for p in self.points for v in p]))
		types, offsets, body = [], [], b""
		for i, (kind, ident, values) in enumerate(items):
			if not types or types[-1][0] != kind:
				types.append([kind, i, 0])
			types[-1][2] += 1
			offsets.append(len(body))
			raw = struct.pack("<%di" % len(values), *values)
			body += struct.pack("<2i", kind << 16 | ident, len(raw))+raw
		packed = [zlib.compress(d, 9) for d in self.data]
		starts, pos = [], 0
		for p in packed:
			starts.append(pos)
			pos += len(p)
		head = b"".join(struct.pack("<3i", *t) for t in types)
		head += struct.pack("<%di" % len(offsets), *offsets)
		head += struct.pack("<%di" % len(starts), *starts)
		head += struct.pack("<%di" % len(self.data), *[len(d) for d in self.data])
		size = 36+len(head)+len(body)+pos
		out = struct.pack("<4s8i", b"DATA", 4, size-16, size-pos-16, len(types), len(items), len(self.data), len(body), pos)
		path = os.path.join(folder, self.name+".map")
		with open(path, "wb") as f:
			f.write(out+head+body+b"".join(packed))
		print(path, size, "bytes")


def sky(m, top, bottom):
	m.group(0, 0)
	m.quads([m.quad(0, 0, 3000, 2000, [top, top, bottom, bottom])], -1, detail=False, name="Sky")


def row_of(m, image, y, w, h, count, color, start):
	m.quads([m.quad(start+i*(w-2), y, w, h, [color]*4) for i in range(count)], image)


# ---------------------------------------------------------------------------------------------
def givrefolie():
	m = Map("Givrefolie", 78, 48, 1)
	f, c = m.fill, m.carve
	f(0, 0, 8, 48); f(70, 0, 8, 48); f(0, 40, 78, 8)
	# hills at the sides, frozen cave in the middle
	f(8, 37, 13, 3); f(8, 34, 6, 3); f(57, 37, 13, 3); f(64, 34, 6, 3)
	f(27, 34, 24, 3); c(36, 34, 6, 3)
	c(22, 40, 34, 3)
	# platforms
	f(15, 28, 11, 2); f(52, 28, 11, 2)
	f(32, 27, 14, 2)
	f(8, 22, 7, 3); f(63, 22, 7, 3)
	f(23, 21, 8, 1); f(47, 21, 8, 1)
	f(35, 17, 8, 2)
	f(15, 14, 9, 2); f(54, 14, 9, 2)
	m.cave(24, 35, 30, 8); m.cave(8, 23, 5, 12); m.cave(65, 23, 5, 12)
	m.cave(36, 18, 6, 10)
	m.item(SPAWN, (10, 33), (17, 36), (67, 33), (59, 36), (30, 42), (47, 42), (18, 27), (59, 27), (9, 21), (68, 21), (37, 26), (40, 26), (17, 13), (60, 13), (29, 33), (48, 33))
	m.item(RED, (11, 33), (19, 36), (20, 27), (10, 21), (19, 13), (25, 42))
	m.item(BLUE, (66, 33), (57, 36), (57, 27), (67, 21), (58, 13), (52, 42))
	m.item(GRENADE, (39, 16)); m.item(LASER, (38, 41)); m.item(SHOTGUN, (12, 21), (65, 21))
	m.item(NINJA, (39, 10))
	m.item(HEALTH, (27, 20), (50, 20), (23, 27), (54, 27), (34, 42), (43, 42), (31, 33), (46, 33))
	m.item(ARMOR, (16, 33), (61, 33), (21, 13), (56, 13), (37, 32), (40, 32), (33, 25), (44, 25), (36, 15), (41, 15))
	tree, small, high, round_, pine = (0, 0, 3, 6), (3, 1, 3, 5), (6, 0, 3, 6), (9, 0, 3, 5), (12, 0, 3, 5)
	igloo, snowman, statue, post = (0, 6, 6, 4), (6, 6, 3, 4), (9, 9, 5, 7), (14, 12, 2, 4)
	for box, x, y in ((tree, 32, 27), (snowman, 42, 27), (igloo, 15, 37), (high, 60, 37), (small, 57, 37),
		(pine, 19, 28), (round_, 53, 28), (post, 23, 28), (small, 8, 22), (tree, 67, 22), (post, 16, 14), (snowman, 57, 14),
		(statue, 44, 34), (high, 28, 34), (round_, 9, 34), (small, 65, 34), (post, 36, 17), (post, 26, 43), (post, 51, 43)):
		m.doodad("back", box, x, y)
	m.doodad("back", (0, 10, 8, 2), 35, 21)
	m.doodad("back", (0, 12, 8, 2), 28, 39); m.doodad("back", (0, 10, 8, 2), 42, 39)

	main, dood = m.image("winter_main", 1024, 1024), m.image("winter_doodads", 1024, 1024)
	hills = [m.image("winter_mountains"+n, 1024, 512) for n in ("3", "2", "")]
	moon, snow = m.image("moon", 1024, 1024), m.image("snow", 64, 64)
	sky(m, (14, 40, 84, 255), (122, 168, 204, 255))
	m.group(5, 5); m.quads([m.quad(380, -170, 420, 420)], moon)
	m.group(12, 8); row_of(m, hills[0], 180, 1300, 650, 4, (120, 150, 190, 255), -1200)
	m.group(22, 14); row_of(m, hills[1], 330, 1200, 600, 4, (190, 210, 235, 255), -900)
	m.group(34, 24); row_of(m, hills[2], 560, 1100, 550, 5, (215, 230, 250, 255), -1000)
	fall = [m.envelope([(0, 0, 0, 0), (t//2, d, 850, 0), (t, 0, 1700, 0)]) for t, d in ((13000, 60), (17000, -50), (21000, 80))]
	for para, size, alpha in ((60, 14, 150), (100, 20, 210)):
		m.group(para, 100)
		m.quads([m.quad(m.rnd.uniform(0, 78*32), -60, s, s, [(255, 255, 255, alpha)]*4, m.rnd.choice(fall), m.rnd.randrange(21000))
			for s in [m.rnd.uniform(size*0.6, size*1.3) for _ in range(90)]], snow, name="Snow")
	finish(m, main, dood, "winter_main", "winter", "winter dark", (150, 175, 205, 255), (235, 242, 255, 255))
	return m


def cactorama():
	m = Map("Cactorama", 84, 46, 2)
	f, c = m.fill, m.carve
	f(0, 0, 8, 46); f(76, 0, 8, 46); f(0, 38, 84, 8)
	# western mesa with a mine
	f(15, 26, 14, 12); c(15, 33, 14, 5);
	f(8, 31, 4, 2)
	# canyon with a stone arch
	c(33, 38, 16, 4)
	f(33, 25, 18, 2); f(33, 27, 2, 5); f(49, 27, 2, 5)
	f(38, 33, 8, 2)
	# eastern mesa, higher
	f(56, 22, 13, 16); c(56, 33, 13, 5); c(59, 26, 10, 4)
	f(72, 29, 4, 2)
	# flying rocks
	f(8, 19, 6, 3); f(20, 17, 9, 2); f(37, 17, 9, 2); f(70, 16, 6, 3); f(54, 13, 8, 2); f(30, 10, 7, 2)
	m.cave(16, 27, 12, 11); m.cave(57, 23, 11, 15); m.cave(35, 26, 14, 9); m.cave(8, 20, 4, 12); m.cave(73, 17, 3, 13)
	m.item(SPAWN, (10, 37), (17, 37), (26, 37), (36, 41), (46, 41), (53, 37), (66, 37), (73, 37), (17, 25), (26, 25), (41, 24), (61, 29), (58, 21), (66, 21), (10, 18), (73, 15))
	m.item(RED, (12, 37), (19, 25), (22, 16), (11, 18), (24, 37), (9, 30))
	m.item(BLUE, (71, 37), (64, 21), (57, 12), (72, 15), (59, 37), (74, 28))
	m.item(GRENADE, (42, 32)); m.item(LASER, (33, 9)); m.item(SHOTGUN, (21, 36), (63, 28))
	m.item(NINJA, (42, 10))
	m.item(HEALTH, (22, 24), (38, 24), (46, 24), (61, 20), (39, 41), (43, 41), (10, 28), (73, 26), (60, 12))
	m.item(ARMOR, (24, 15), (27, 15), (40, 15), (43, 15), (56, 11), (30, 36), (54, 35), (66, 28), (40, 31), (44, 31), (31, 8), (35, 8))
	cactus, cactus2, pair, tall, tall2 = (5, 9, 2, 3), (7, 10, 2, 2), (9, 10, 2, 2), (11, 8, 2, 4), (13, 9, 3, 3)
	skull, dune, rock, rock2, tipi, fence, fence2 = (0, 3, 3, 2), (0, 6, 3, 1), (8, 5, 3, 2), (11, 5, 2, 2), (13, 4, 3, 3), (3, 1, 4, 2), (7, 1, 4, 2)
	for box, x, y in ((tall, 12, 38), (dune, 8, 38), (rock, 29, 38), (tall2, 50, 38), (dune, 52, 38), (cactus, 70, 38), (rock2, 74, 38),
		(tipi, 19, 26), (fence2, 23, 26), (cactus, 27, 26), (tall2, 34, 25), (skull, 40, 25), (tall, 48, 25),
		(tall, 57, 22), (fence, 60, 22), (tall2, 66, 22), (cactus2, 8, 19), (pair, 21, 17), (skull, 26, 17), (tall, 38, 17), (pair, 43, 17),
		(cactus, 71, 16), (tall2, 55, 13), (rock, 58, 13), (cactus2, 31, 10), (rock2, 34, 10),
		(rock, 34, 42), (skull, 44, 42), (rock2, 65, 30), (cactus2, 9, 31), (pair, 74, 29)):
		m.doodad("back", box, x, y)

	main, dood = m.image("desert_main", 1024, 1024), m.image("desert_doodads", 1024, 1024)
	far, near = m.image("desert_mountains2", 1024, 512), m.image("desert_mountains", 1024, 512)
	sun = m.image("desert_sun", 1024, 1024)
	sky(m, (232, 112, 66, 255), (255, 214, 140, 255))
	m.group(5, 5); m.quads([m.quad(-250, -60, 460, 460, [(255, 255, 255, 235)]*4)], sun)
	m.group(15, 10); row_of(m, far, 250, 1300, 650, 4, (232, 150, 92, 255), -1200)
	m.group(30, 20); row_of(m, near, 480, 1200, 600, 5, (255, 225, 190, 255), -1000)
	finish(m, main, dood, "desert_main", None, None, (190, 170, 150, 255), (255, 255, 255, 255))
	return m


def lianapolis():
	m = Map("Lianapolis", 120, 50, 3, mirror=True)
	f, c = m.fill, m.carve
	f(0, 0, 8, 50); f(0, 43, 60, 7)
	# temple of the flag
	f(8, 32, 20, 3); f(8, 21, 17, 4); f(8, 25, 2, 7)
	f(23, 25, 2, 2)
	# way below the temple
	f(18, 40, 10, 3); f(8, 37, 5, 6)
	# jungle
	f(33, 36, 9, 3); f(31, 27, 8, 2); f(43, 31, 8, 2); f(41, 22, 9, 2)
	f(29, 17, 8, 2); f(14, 13, 9, 2); f(46, 12, 7, 2)
	f(47, 40, 13, 3)
	# pyramid in the middle
	f(54, 37, 6, 3); f(56, 34, 4, 3); f(55, 24, 5, 2); f(57, 16, 3, 2)
	m.cave(8, 23, 18, 11); m.cave(8, 33, 14, 10); m.cave(35, 28, 4, 9); m.cave(45, 23, 5, 9); m.cave(57, 25, 3, 10)
	m.item(FLAG_RED, (13, 31))
	m.item(RED, (11, 31), (17, 31), (21, 31), (10, 20), (16, 20), (21, 20), (10, 36), (16, 42), (17, 12))
	m.item(SPAWN, (12, 20), (19, 31), (23, 39), (36, 35), (34, 26), (47, 30), (50, 39), (32, 16), (45, 21))
	m.item(GRENADE, (33, 25)); m.item(SHOTGUN, (22, 38)); m.item(LASER, (48, 10))
	m.item(HEALTH, (25, 31), (14, 42), (39, 35), (45, 30), (49, 21), (35, 16), (57, 23))
	m.item(ARMOR, (20, 11), (16, 11), (31, 41), (33, 41), (36, 25), (49, 30), (43, 20), (51, 38), (57, 14), (14, 19))
	owl, tee, hut, chest, bush, bush2, grass, fern = (8, 5, 4, 6), (12, 4, 4, 8), (0, 11, 6, 5), (7, 14, 4, 2), (6, 0, 9, 3), (8, 3, 4, 2), (0, 0, 2, 5), (0, 10, 6, 1)
	low, reed, skull = (0, 7, 5, 1), (4, 1, 2, 4), (12, 3, 2, 1)
	for box, x, y in ((owl, 18, 21), (hut, 9, 21), (tee, 14, 32), (chest, 10, 32), (bush2, 21, 32), (fern, 21, 32),
		(bush, 28, 43), (low, 37, 43), (grass, 42, 43), (skull, 45, 43), (fern, 19, 40), (bush2, 33, 36), (reed, 39, 36),
		(low, 32, 27), (grass, 31, 27), (bush2, 44, 31), (reed, 49, 31), (bush2, 42, 22), (grass, 47, 22),
		(hut, 30, 17), (bush2, 15, 13), (reed, 21, 13), (owl, 47, 12), (fern, 47, 40), (chest, 55, 24), (low, 52, 40)):
		m.doodad("back", box, x, y)
		m.doodad("back", box, m.w-x-box[2], y)
	m.doodad("back", (12, 4, 4, 8), 58, 34)

	main, dood = m.image("jungle_main", 1024, 1024), m.image("jungle_doodads", 1024, 1024)
	back, moon = m.image("jungle_background", 809, 1312), m.image("moon", 1024, 1024)
	sky(m, (22, 58, 74, 255), (150, 196, 128, 255))
	m.group(5, 5); m.quads([m.quad(260, -210, 300, 300, [(255, 255, 255, 210)]*4)], moon)
	m.group(20, 14); row_of(m, back, 240, 900, 1460, 6, (62, 116, 92, 255), -1500)
	m.group(38, 28); row_of(m, back, 520, 809, 1312, 8, (36, 80, 62, 255), -1300)
	finish(m, main, dood, "jungle_main", "jungle", "jungle dark", (190, 205, 185, 255), (255, 255, 255, 255))
	return m


def around(m, x, y):
	return [(xx, yy) for yy in range(max(y-1, 0), min(y+2, m.h)) for xx in range(max(x-1, 0), min(x+2, m.w))]


def finish(m, main, dood, tileset, name, dark, dark_color, deco_color):
	# the walls of the caves go on behind the ground, so that there's no gap at the edges
	edge = [(x, y) for y in range(m.h) for x in range(m.w) if m.solid[y][x] and not m.back[y][x] and any(
		m.back[yy][xx] and not m.solid[yy][xx] for xx, yy in around(m, x, y)) and not any(
		not m.back[yy][xx] and not m.solid[yy][xx] for xx, yy in around(m, x, y))]
	for x, y in edge:
		m.back[y][x] = 1
	names = [list(e)[0] for e in json.loads(re.sub(r",(\s*[}\]])", r"\1", open(os.path.join(ROOT, "editor", "automap", tileset+".json")).read()))["tileset"]]
	name, dark = name or names[0], dark or names[-1]
	m.group(100, 100, name="Game")
	m.tiles(automap(m.back, rules(tileset, dark), m.rnd), main, dark_color, detail=True, name="Cave")
	for grid in m.deco.values():
		m.tiles(grid, dood, deco_color, detail=True, name="Doodads")
	m.game()
	ground = automap(m.solid, rules(tileset, name), m.rnd)
	# the outer tiles go on endlessly, so they have no decoration
	for y in range(m.h):
		for x in range(m.w):
			if m.solid[y][x] and (x in (0, m.w-1) or y == m.h-1):
				ground[y][x] = (rules(tileset, name)["basetile"], 0)
	m.tiles(ground, main, name="Ground")


if __name__ == "__main__":
	folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "maps")
	for build in (givrefolie, cactorama, lianapolis):
		build().save(folder)
