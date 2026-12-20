#!/bin/bash
# Provision a clean runner. Never read a user's game directories.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir build-local
cd build-local
fetch() {
  curl --retry 4 -fsSL "$1" -o "$2"
  echo "$3  $2" | shasum -a 256 -c -
}
cache=https://github.com/edo9300/edopro-vcpkg-cache/releases/download/20261214
if [[ "$(uname -s)" = Linux ]]; then
  test "$(uname -m)" = x86_64
  fetch https://github.com/premake/premake-core/releases/download/v5.0.0-beta2/premake-5.0.0-beta2-linux.tar.gz premake.tar.gz \
    4186b8fd66b55df935280f55663c6e46fd568799d89b7ff6a3cfb20d58ff6224
  if [[ ${1:-linux} == windows ]]; then
    # The static Windows libgit2 and curl use OpenSSL, not the OS trust store.
    fetch https://curl.se/ca/cacert-2026-12-03.pem cacert.pem \
      e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12
    fetch "$cache/installed_x86-windows-mingw-static.zip" win.zip \
      ef71a240c89a2f5d12dea4e1671ae619c830b9a460fa22b24638160afc9e97c2
    unzip -q win.zip -d win
    fetch https://github.com/redpanda-cpp/mingw-lite/releases/download/16.1.0-r0/x-mingw32-msvcrt-16.1.0-r0.tar.zst mingw.tar.zst \
      7d0b2790ccca8fd80592972f5ec24327d43ec1200910c1c978949f587f95c6cd
    tar --zstd -xf mingw.tar.zst
    mkdir mingw
    for part in binutils crt-target gcc gcc-lib headers mcfgthread winpthreads; do
      cp -a "mingw32-msvcrt-16/AAB/$part/usr/local/." mingw/
    done
    echo "$PWD/mingw/bin" >> "${GITHUB_PATH:-/dev/null}"
  else
    fetch "$cache/installed_x64-linux.7z" linux.7z \
      1e98f70db384e8e115dcfbbc7c309d62227978fcc1c9469df9ace9ed7a2614a1
    archiver=$(command -v 7zz || command -v 7z)
    "$archiver" x linux.7z -ovcpkg '-xr!tools'
  fi
else
test "$(uname -m)" = arm64
fetch https://github.com/premake/premake-core/releases/download/v5.0.0-beta2/premake-5.0.0-beta2-macosx.tar.gz premake.tar.gz \
  620778e24847d4f8e2380cd98922977afec77cc8e805a77edcae1c05e0f6d44a
fetch "$cache/installed_aarch64-osx-cctools.7z" mac.7z \
  525afe8ff408127f4954913ab9e3d0ad11c97ec71fb644afa15ab6029b28fcb6
fetch "$cache/installed_x86-windows-mingw-static.zip" win.zip \
  ef71a240c89a2f5d12dea4e1671ae619c830b9a460fa22b24638160afc9e97c2
fetch https://raw.githubusercontent.com/fmtlib/fmt/12.1.0/src/format.cc format.cc \
  f349197184b097403798c08b1758f4f7405916157cc7bcd070ea331f9f6604d5
curl -fsSL --retry 4 https://codeload.github.com/edo9300/discord-rpc/tar.gz/eeedcfced6751b4025100bbc89808f2987d48934 -o discord-src.tar.gz
echo '253094644a31dd9253b155f96408cd1e7adbb502ab5382cce2acf52b70bcdbe72a8915a658f3d39f5d0a7e4c4120f6fb2939b1f334ed1597ff0044c0654a1bbb  discord-src.tar.gz' | shasum -a 512 -c -
mkdir discord-src
tar xf discord-src.tar.gz --strip-components=1 -C discord-src
unzip -q win.zip -d win
7zz x mac.7z -ovcpkg '-xr!tools'
fi
tar xf premake.tar.gz
./premake5 --version
checkout() {
  git init -q "$2"
  git -C "$2" remote add origin "https://github.com/ProjectIgnis/$1.git"
  git -C "$2" fetch -q --depth=1 origin "$3"
  git -C "$2" checkout -q --detach FETCH_HEAD
}
checkout Distribution dist 54a6e2395c532648ff762540e9615319fac4f51b
git -C dist submodule update --init --depth 1 script expansions
checkout LFLists lists b5f54cec10de728219988a58c7cb5e24c01867dd
checkout Puzzles puzzles 1177a180dd237da7f9703c846d533c2116ca1439
checkout DeltaBagooska delta fcb4d94aa62722d52fe7afb9e09e545ec8672e6c
