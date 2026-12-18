"""Test after staging. Reuse production objects except a test-only game.o."""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import tempfile
import sys

root = Path(__file__).resolve().parents[1]
windows = "--windows" in sys.argv
os.chdir(root / ("build-local/win-src/build" if windows else "build"))
work = Path(tempfile.mkdtemp(prefix="smoke-", dir=root / "build-local"))
print("Test runtime:", work, flush=True)
if not windows:
    # Never clone an app bundle or copy personal decks and pictures into tests.
    for name in ("config", "fonts", "textures", "script", "deck", "expansions"):
        shutil.copytree(root / "build-local/dist" / name, work / name, ignore=shutil.ignore_patterns(".git*"))
    for source, target in [("delta", "repositories/delta-bagooska"), ("lists", "repositories/lflists"),
                           ("puzzles", "puzzles/Canon collection")]:
        shutil.copytree(root / "build-local" / source, work / target, ignore=shutil.ignore_patterns(".git*"))
    (work / "skin").mkdir()
    (work / "sound").mkdir()
    shutil.copy(root / "tools/joypro-smoke.lua", work / "puzzles")
    shutil.copytree(root / "textures/joypro", work / "textures/joypro", dirs_exist_ok=True)
    shutil.copy(root / "build-local/dist/config/system.conf", work / "config/system.conf")
    library = work / "EDOPro test files"
    (library / "pics").mkdir(parents=True)
    shutil.copy(root / "textures/joypro/proxy-dragon.png", library / "pics/1184620.png")
    with (work / "config/system.conf").open("a") as conf:
        conf.write("\nskin = none\njoyTheme = 0\nshowFPS = 0\ntopdown_view = 1\n")
        conf.write(f"joyLibrary = {library}\n")
source = (root / "gframe/game.cpp").read_text()
anchor = "driver->endScene();"
assert source.count(anchor) == 1
(work / "test.cpp").write_text(source.replace(anchor, anchor + '\n#include "joypro-smoke.inc"'))
game = "../../../gframe/game.cpp" if windows else "../gframe/game.cpp"
options = ["config=release_win32", "CXX=i686-w64-mingw32-g++",
           "LDFLAGS=../../format.o -Wl,--undefined=__imp___vsnprintf -lmsvcrt-os"] if windows else ["config=release_arm64", "AR=ar"]
commands = subprocess.check_output(["make", "-n", "-W", game, "-f", "ygoprodll.make",
                                    "verbose=1", *options], text=True)
exe = root / "build-local/smoke.exe" if windows else work / "smoke"
target = "../bin/release/ygoprodll.exe" if windows else "../bin/arm64/release/ygoprodll.app"
platform = "Win32" if windows else "arm64"
for line in commands.splitlines():
    if not line.startswith(("clang++ ", "i686-w64-mingw32-g++ ")):
        continue
    args = shlex.split(line)
    if "-c" in args and game not in args:
        raise RuntimeError("Rebuild the production binary first")
    replace = {game: work / "test.cpp", target: exe}
    for suffix in ("o", "d"):
        replace[f"../obj/{platform}/Release/ygoprodll/game.{suffix}"] = work / f"game.{suffix}"
    if args[args.index("-o") + 1] not in replace:
        raise RuntimeError("Unexpected output in Premake command")
    subprocess.run([replace.get(arg, arg) for arg in args] + [f"-I{root}/gframe", f"-I{root}/tools"], check=True)
if windows:
    subprocess.run(["i686-w64-mingw32-strip", exe], check=True)
else:
    subprocess.run([exe, "-C", str(work), "-r", "-m"], cwd=work, timeout=50, check=True)
