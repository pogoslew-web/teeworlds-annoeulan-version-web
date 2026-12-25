#!/usr/bin/env python3
"""Fabrique la version navigateur de Teeworlds AnnoeuLan.

Usage : web/fabriquer.py <dossier emscripten> <dossier de sortie>
Demande Emscripten 5 ou plus (emcc) et ninja. Le résultat (index.html, teeworlds.js, .wasm, .data)
va dans web/pont/site, où le programme du PC serveur l'embarque : voir web/LISEZ-MOI.md.
"""
import glob, os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) != 3:
	sys.exit(__doc__)
EMCC = os.path.join(os.path.abspath(sys.argv[1]), "emcc")
OUT = os.path.abspath(sys.argv[2])
GEN = os.path.join(OUT, "gen", "generated")
os.makedirs(GEN, exist_ok=True)


def write(path, data):
	"""without changes the file keeps its date, nothing is compiled again"""
	if not os.path.exists(path) or open(path, "rb").read() != data:
		open(path, "wb").write(data)


def generate(name, *command):
	write(os.path.join(GEN, name), subprocess.run([sys.executable]+list(command), cwd=ROOT, check=True, stdout=subprocess.PIPE).stdout)


for name, what in (("client_data.cpp", "client_content_source"), ("client_data.h", "client_content_header"),
	("protocol.cpp", "network_source"), ("protocol.h", "network_header"),
	("server_data.cpp", "server_content_source"), ("server_data.h", "server_content_header")):
	generate(name, "datasrc/compile.py", what)
# the same files as chash() in CMakeLists.txt, otherwise the version of the network differs
cmake = open(os.path.join(ROOT, "CMakeLists.txt")).read()
hashed = [f.replace("${PROJECT_BINARY_DIR}/src/generated", GEN).strip('"')
	for f in cmake.split('chash("src/generated/nethash.cpp"')[1].split(")")[0].split()]
generate("nethash.cpp", "scripts/cmd5.py", *hashed)
generate("git_revision.cpp", "scripts/git_revision.py")

sources = []
for pattern in ("src/base/*.c", "src/engine/shared/*.cpp", "src/engine/client/*.cpp", "src/game/*.cpp", "src/game/client/*.cpp",
	"src/game/client/components/*.cpp", "src/game/editor/*.cpp", "src/engine/external/json-parser/*.c",
	"src/engine/external/md5/*.c", "src/engine/external/pnglite/*.c", "src/engine/external/wavpack/*.c"):
	sources += glob.glob(os.path.join(ROOT, pattern))
sources += [os.path.join(GEN, f) for f in ("client_data.cpp", "protocol.cpp", "nethash.cpp", "git_revision.cpp")]

PORTS = "-sUSE_SDL=2 -sUSE_FREETYPE=1 -sUSE_ZLIB=1"
flags = "-O3 -flto %s -I%s/gen -I%s/src -I%s" % (PORTS, OUT, ROOT, " -I".join(
	os.path.join(ROOT, "src/engine/external", d) for d in ("json-parser", "md5", "pnglite", "wavpack")))
link = " ".join(["-O3 -flto", PORTS, "-sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2",
	"-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=192MB -sSTACK_SIZE=8MB",
	"-sMODULARIZE=1 -sEXPORT_NAME=Teeworlds -sINVOKE_RUN=0 -sENVIRONMENT=web",
	"-sEXPORTED_RUNTIME_METHODS=callMain -sEXPORTED_FUNCTIONS=_main,_ae_web_hidden_tick,_ae_web_leave",
	"--preload-file %s@/data" % os.path.join(ROOT, "datasrc"),
	"--exclude-file '*.py' --exclude-file '*__pycache__*'"])

with open(os.path.join(OUT, "build.ninja"), "w") as f:
	f.write("rule cc\n  command = %s %s -MMD -MF $out.d $std -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n  description = $in\n" % (EMCC, flags))
	f.write("rule link\n  command = %s %s -o $out @$out.rsp\n  rspfile = $out.rsp\n  rspfile_content = $in\n" % (os.path.join(os.path.dirname(EMCC), "em++"), link))
	objects = []
	for s in sorted(sources):
		o = "obj/"+os.path.relpath(s, GEN if s.startswith(GEN) else ROOT).replace("/", "_")+".o"
		objects.append(o)
		f.write("build %s: cc %s\n  std = %s\n" % (o, s, "-std=gnu++11" if s.endswith("cpp") else
			"-std=gnu11"+(" -fno-lto" if s.endswith("web_net.c") else ""))) # EM_JS doesn't work with LTO
	data = [p for p in glob.glob(os.path.join(ROOT, "datasrc", "**"), recursive=True) if os.path.isfile(p) and "__pycache__" not in p]
	f.write("build teeworlds.js: link %s | %s\n" % (" ".join(objects), " ".join(p.replace(" ", "$ ") for p in data)))

subprocess.run(["ninja", "-C", OUT, "teeworlds.js"], check=True)
site = os.path.join(ROOT, "web", "pont", "site")
os.makedirs(site, exist_ok=True)
for name in ("teeworlds.js", "teeworlds.wasm", "teeworlds.data"):
	shutil.copy(os.path.join(OUT, name), site)
	print("%-16s %6.1f Mo" % (name, os.path.getsize(os.path.join(OUT, name))/1e6))
shutil.copy(os.path.join(ROOT, "license.txt"), os.path.join(site, "licences", "teeworlds.txt")) # ignored by .gitignore
