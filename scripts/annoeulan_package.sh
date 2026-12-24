#!/bin/sh
# Makes the portable Windows zip.
# Usage: scripts/annoeulan_package.sh <mingw build directory> <output directory>
# The libraries have to be in other/sdl and other/freetype,
# see https://github.com/teeworlds/teeworlds-libs
set -e
cd "$(dirname "$0")/.."
BUILD=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
NAME=Teeworlds-AnnoeuLan
[ ! -e "$OUT/$NAME" ] || { echo "$OUT/$NAME already exists"; exit 1; }
mkdir -p "$OUT/$NAME/licences"
cp -r other/annoeulan/portable/. "$OUT/$NAME/"
cp -r "$BUILD/data" "$OUT/$NAME/data"
cp "$BUILD/teeworlds.exe" "$BUILD/teeworlds_srv.exe" "$OUT/$NAME/"
x86_64-w64-mingw32-strip "$OUT/$NAME/teeworlds.exe" "$OUT/$NAME/teeworlds_srv.exe"
cp other/sdl/windows/lib64/SDL2.dll other/freetype/windows/lib64/freetype.dll "$OUT/$NAME/"
cp license.txt "$OUT/$NAME/licences/teeworlds.txt"
cp other/sdl/COPYING.txt "$OUT/$NAME/licences/SDL2.txt"
cp other/freetype/LICENSE.TXT "$OUT/$NAME/licences/freetype.txt"
cp other/freetype/FTL.TXT "$OUT/$NAME/licences/freetype-FTL.txt"
cd "$OUT/$NAME"
sed -i 's/$/\r/' ./*.bat ./*.cfg LISEZ-MOI.txt
sed -i '1s/^/\xef\xbb\xbf/' LISEZ-MOI.txt # so that Notepad shows the accents
cd ..
rm -f "$NAME-windows.zip"
zip -q -r "$NAME-windows.zip" "$NAME"
