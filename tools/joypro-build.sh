#!/bin/bash
# Local incremental build on an arm64 Mac with pre-provisioned toolchains.
# No deployment, network, copying into installed games, or modification of prefs.
set -euo pipefail
cd "$(dirname "$0")/.."
# Public EDOPro Rich Presence application ID. No bot or OAuth credentials.
discord='--discord="694795560288256021"'
case ${1:-} in
  linux)
    build-local/premake5 gmake2 "$discord" --architecture=x64 --no-core=true \
      --vcpkg-root=build-local/vcpkg --no-direct3d --no-joystick=true --sound=miniaudio
    make -C build -j"${JOBS:-3}" config=release_x64 AR=gcc-ar ygoprodll
    ;;
  mac)
    build-local/premake5 gmake2 "$discord" --architecture=arm64 --no-core=true \
      --vcpkg-root=build-local/vcpkg --no-direct3d --no-joystick=true --sound=miniaudio
    # Irrlicht already includes JPEG 9; linking an external JPEG 6 breaks loading.
    make -C build -j"${JOBS:-4}" config=release_arm64 AR=ar ygoprodll
    ;;
  windows)
    cd build-local
    export PATH="$PWD/mingw/bin:$PATH"
    mkdir -p win-src
    for path in premake5.lua gframe sfAudio subprojects tools; do
      test -e "win-src/$path" || ln -s "../../$path" "win-src/$path"
    done
    flags=""
    if [[ "$(uname -s)" == Darwin ]]; then
      # The cache uses a different C++ exception ABI from Homebrew MinGW.
      i686-w64-mingw32-g++ -std=c++17 -Os -Iwin/installed/x86-mingw-static/include \
        -c format.cc -o format.o
      mkdir -p rpc
      for unit in connection_win discord_register_win discord_rpc rpc_connection serialization; do
        i686-w64-mingw32-g++ -std=c++17 -Os -DDISCORD_WINDOWS -Idiscord-src/include \
          -isystem win/installed/x86-mingw-static/include -c "discord-src/src/$unit.cpp" -o "rpc/$unit.o"
      done
      i686-w64-mingw32-ar rcs rpc/libdiscord-rpc.a rpc/*.o
      flags='-L../../rpc ../../format.o -Wl,--undefined=__imp___vsnprintf -lmsvcrt-os'
    fi
    cd win-src
    ../premake5 gmake2 "$discord" --os=windows --architecture=x86 --no-core=true \
      --vcpkg-root=../win --no-direct3d --no-irrlicht-vendored-deps --no-joystick=true --sound=miniaudio
    # Premake's generated windres rule tracks the .rc but not its .ico.
    resource=obj/Win32/Release/ygoprodll/ygopro_rc.o
    if [[ gframe/joypro.ico -nt "$resource" ]]; then rm -f "$resource"; fi
    make -C build -j"${JOBS:-3}" config=release_win32 CC=i686-w64-mingw32-gcc \
      CXX=i686-w64-mingw32-g++ AR=i686-w64-mingw32-ar RESCOMP=i686-w64-mingw32-windres \
      LDFLAGS="$flags" ygoprodll
    ;;
  *) echo "Use: bash tools/joypro-build.sh mac|windows|linux" >&2; exit 2 ;;
esac
