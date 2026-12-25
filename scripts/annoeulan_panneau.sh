#!/bin/sh
# Makes the "teeworlds-web" folder of the Panneau LAN: the game server and the page of the browser game.
# The panel (annoeulan-mods/serveurs) opens the page itself: no other program, no client program.
# Usage: scripts/annoeulan_panneau.sh <mingw build directory> <output directory>
# web/fabriquer.py has to be run before.
set -e
cd "$(dirname "$0")/.."
BUILD=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
NAME=teeworlds-web
[ ! -e "$OUT/$NAME" ] || { echo "$OUT/$NAME already exists"; exit 1; }
[ -s web/pont/site/teeworlds.wasm ] || { echo "run web/fabriquer.py first"; exit 1; }
D="$OUT/$NAME"
mkdir -p "$D/data/licences" "$D/utilisateur"
cp -r web/pont/site "$D/page"
chmod -x "$D/page/teeworlds.wasm"
# another name than teeworlds_srv.exe: the panel must not take this folder for the normal game
cp "$BUILD/teeworlds_srv.exe" "$D/teeworlds_partie.exe"
x86_64-w64-mingw32-strip "$D/teeworlds_partie.exe"
cp -r datasrc/maps datasrc/mapres "$D/data/" # mapres: for the map pictures of the panel
cp other/annoeulan/portable/storage.cfg "$D/data/"
cp license.txt "$D/data/licences/teeworlds.txt"
echo "Fichiers du serveur de jeu." > "$D/utilisateur/LISEZ-MOI.txt"
echo "Teeworlds web, lancé par « Teeworlds Web » ou par le Panneau LAN. Rien à ouvrir ici." > "$D/LISEZ-MOI.txt"
cd "$D"
sed -i 's/$/\r/' data/storage.cfg utilisateur/LISEZ-MOI.txt LISEZ-MOI.txt
sed -i '1s/^/\xef\xbb\xbf/' LISEZ-MOI.txt
cd ..
rm -f Teeworlds-Web-PanneauLAN.zip
zip -q -r Teeworlds-Web-PanneauLAN.zip "$NAME"
