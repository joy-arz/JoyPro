#!/bin/bash
# Stage fresh, isolated development folders. Never run over an existing game.
set -euo pipefail
cd "$(dirname "$0")/.."
platform=${1:?use mac or windows}
case "$platform" in
  mac) src=bin/arm64/release/ygoprodll.app ;;
  windows) src=build-local/win-src/bin/release/ygoprodll.exe ;;
  *) exit 2 ;;
esac
dst="bin/JoyPro-$platform"
test -f "$src"
test -f build-local/dist/script/utility.lua
test -f build-local/dist/expansions/cards.cdb
test -f textures/joypro/marks.png
mkdir "$dst"
rsync -a --exclude=.git --exclude=update.sh build-local/dist/ "$dst/"
mkdir "$dst/repositories"
cp -R build-local/delta "$dst/repositories/delta-bagooska"
cp -R build-local/lists "$dst/repositories/lflists"
rmdir "$dst/puzzles/Canon collection"
cp -R build-local/puzzles "$dst/puzzles/Canon collection"
cp -R textures/joypro "$dst/textures/"
mkdir "$dst/client-notices"
cp -R LICENSE COPYING notices "$dst/client-notices/"
# Keep all official repository settings. Change only first-run UI defaults.
sed -i '' -e 's/^skin = .*/skin = none/' -e 's/^showFPS = .*/showFPS = 0/' "$dst/config/system.conf"
printf '\ntopdown_view = 1\n' >> "$dst/config/system.conf"
if [ "$platform" = mac ]; then
  app="$dst/JoyPro.app"
  mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
  cp "$src" "$app/Contents/MacOS/JoyPro"
  cp gframe/joypro.icns "$app/Contents/Resources/joypro.icns"
  plist="$app/Contents/Info.plist"
  cp gframe/Info.plist "$plist"
  plutil -replace CFBundleIconFile -string joypro.icns "$plist"
  plutil -replace CFBundleIdentifier -string io.github.joy-arz.JoyPro "$plist"
  version=$(awk -F'"' '/^#define JOYPRO_VERSION / { print substr($2,2) }' gframe/joy_maintenance.cpp)
  plutil -replace CFBundleVersion -string "${version:?}" "$plist"
  plutil -replace CFBundleShortVersionString -string "$version" "$plist"
  for field in CFBundleName CFBundleDisplayName CFBundleExecutable; do
    plutil -replace "$field" -string JoyPro "$plist"
  done
  minimum=$(vtool -show-build "$src" | awk '/minos/{print $2; exit}')
  plutil -replace LSMinimumSystemVersion -string "${minimum:?}" "$plist"
  codesign --force --sign - "$app"
else
  i686-w64-mingw32-strip -o "$dst/JoyPro.exe" "$src"
fi
