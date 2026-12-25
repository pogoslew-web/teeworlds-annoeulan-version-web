#!/bin/sh
# Makes the portable Windows zip.
# Usage: scripts/annoeulan_package.sh <mingw build directory> <output directory> <Teeworlds-Web.exe>
# The libraries have to be in other/sdl and other/freetype,
# see https://github.com/teeworlds/teeworlds-libs
set -e
WEB=$(realpath "$3")
cd "$(dirname "$0")/.."
BUILD=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
NAME=Teeworlds-AnnoeuLan
[ ! -e "$OUT/$NAME" ] || { echo "$OUT/$NAME already exists"; exit 1; }
mkdir -p "$OUT/$NAME"
cp -r other/annoeulan/portable/. "$OUT/$NAME/"
cmake "$BUILD" > /dev/null 2>&1 # copies the data again, a build alone does not
cp -r "$BUILD/data" "$OUT/$NAME/data"
mkdir "$OUT/$NAME/data/licences"
mv "$OUT/$NAME/storage.cfg" "$OUT/$NAME/data/"
cp "$BUILD/teeworlds.exe" "$BUILD/teeworlds_srv.exe" "$OUT/$NAME/"
# the release number, read by the Panneau LAN to tell the players with an older zip
sed -n 's/^#define AE_BUILD \([0-9]*\).*/\1/p' src/game/version.h > "$OUT/$NAME/data/annoeulan-version.txt"
[ -s "$OUT/$NAME/data/annoeulan-version.txt" ] || { echo "AE_BUILD missing in src/game/version.h"; exit 1; }
x86_64-w64-mingw32-strip "$OUT/$NAME/teeworlds.exe" "$OUT/$NAME/teeworlds_srv.exe"
cp "$WEB" "$OUT/$NAME/Teeworlds-Web.exe"
cp other/sdl/windows/lib64/SDL2.dll other/freetype/windows/lib64/freetype.dll "$OUT/$NAME/"
cp datasrc/fonts/Nunito-LICENSE "$OUT/$NAME/data/licences/Nunito.txt"
cp license.txt "$OUT/$NAME/data/licences/teeworlds.txt"
cp other/sdl/COPYING.txt "$OUT/$NAME/data/licences/SDL2.txt"
cp other/freetype/LICENSE.TXT "$OUT/$NAME/data/licences/freetype.txt"
cp other/freetype/FTL.TXT "$OUT/$NAME/data/licences/freetype-FTL.txt"
cd "$OUT/$NAME"
sed -i 's/$/\r/' data/storage.cfg LISEZ-MOI.txt
sed -i '1s/^/\xef\xbb\xbf/' LISEZ-MOI.txt # so that Notepad shows the accents
cd ..
rm -f "$NAME-windows.zip"
zip -q -r "$NAME-windows.zip" "$NAME"
