#!/bin/sh
# Makes the zip that adds the browser game to the Panneau LAN (server PC only, no client program).
# Usage: scripts/annoeulan_panneau.sh <mingw build directory> <output directory> <Teeworlds-Web.exe>
set -e
WEB=$(realpath "$3")
cd "$(dirname "$0")/.."
BUILD=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
NAME=Teeworlds-Web-PanneauLAN
[ ! -e "$OUT/$NAME" ] || { echo "$OUT/$NAME already exists"; exit 1; }
D="$OUT/$NAME"
cp -r web/panneau "$D"
mkdir -p "$D/jeu/data/ui" "$D/jeu/data/licences" "$D/jeu/utilisateur"
cp "$WEB" "$D/jeu/Teeworlds-Web.exe"
# another name than teeworlds_srv.exe: the panel must not take this folder for the normal game
cp "$BUILD/teeworlds_srv.exe" "$D/jeu/teeworlds_partie.exe"
x86_64-w64-mingw32-strip "$D/jeu/teeworlds_partie.exe"
cp -r datasrc/maps datasrc/mapres "$D/jeu/data/" # mapres: for the map pictures of the panel
sed -n 's/^#define AE_BUILD \([0-9]*\).*/\1/p' src/game/version.h > "$D/jeu/data/teeworlds-web.txt"
[ -s "$D/jeu/data/teeworlds-web.txt" ] || { echo "AE_BUILD missing in src/game/version.h"; exit 1; }
cp other/annoeulan/portable/storage.cfg "$D/jeu/data/"
echo "Fichiers du serveur de jeu." > "$D/jeu/utilisateur/LISEZ-MOI.txt"
cp license.txt "$D/jeu/data/licences/teeworlds.txt"
cp web/pont/site/licences/* "$D/jeu/data/licences/"
rmdir "$D/jeu/data/ui"
cd "$D"
sed -i 's/$/\r/' INSTALLER.bat installer.ps1 LISEZ-MOI.txt jeu/data/storage.cfg jeu/utilisateur/LISEZ-MOI.txt
sed -i '1s/^/\xef\xbb\xbf/' installer.ps1 LISEZ-MOI.txt # Windows reads the accents
cd ..
rm -f "$NAME.zip"
zip -q -r "$NAME.zip" "$NAME"
