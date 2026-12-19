"""Test after staging. Reuse production objects except a test-only game.o."""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import tempfile
import sys
import json

root = Path(__file__).resolve().parents[1]
windows = "--windows" in sys.argv
linux = sys.platform.startswith("linux")
software_gl = "--software-gl" in sys.argv
art_test = "--test-ignis" in sys.argv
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
    if art_test:
        # One real on-demand lookup, never run by CI. Avoid update traffic.
        (work / "config/configs.json").write_text(json.dumps({"repos": [], "urls": [{"type": "pic", "url": "default"}]}))
    shutil.copy(root / "tools/joypro-smoke.lua", work / "puzzles")
    shutil.copytree(root / "textures/joypro", work / "textures/joypro", dirs_exist_ok=True)
    shutil.copy(root / "build-local/dist/config/system.conf", work / "config/system.conf")
    library = work / "EDOPro test files"
    (library / "pics").mkdir(parents=True)
    shutil.copy(root / "textures/joypro/proxy-dragon.png", library / "pics/1184620.png")
    with (work / "config/system.conf").open("a") as conf:
        conf.write("\nskin = none\njoyTheme = 0\nshowFPS = 0\ntopdown_view = 1\nantialias = 0\nuseWayland = 0\n")
        conf.write(f"joyLibrary = {library}\n")
        conf.write("noClientUpdates = 1\n")
source = (root / "gframe/game.cpp").read_text()
source = source.replace('#include "fmt.h"', '#include "fmt.h"\n#include "joypro-discord-test.inc"', 1)
if art_test:
    source = "#define JOY_TEST_ART\n" + source
anchor = "driver->endScene();"
assert source.count(anchor) == 1
(work / "test.cpp").write_text(source.replace(anchor, anchor + '\n#include "joypro-smoke.inc"'))
game = "../../../gframe/game.cpp" if windows else "../gframe/game.cpp"
options = ["config=release_win32", "CXX=i686-w64-mingw32-g++",
           "LDFLAGS=-L../../rpc ../../format.o -Wl,--undefined=__imp___vsnprintf -lmsvcrt-os"] if windows else ["config=release_arm64", "AR=ar"]
if linux:
    options = ["config=release_x64", "AR=gcc-ar"]
commands = subprocess.check_output(["make", "-n", "-W", game, "-f", "ygoprodll.make",
                                    "verbose=1", *options], text=True)
exe = root / "build-local/smoke.exe" if windows else work / "smoke"
target = "../bin/release/ygoprodll.exe" if windows else "../bin/arm64/release/ygoprodll.app"
platform = "Win32" if windows else "arm64"
if linux:
    target = "../bin/x64/release/ygoprodll"
    platform = "x64"
if software_gl:
    # GitHub's virtual Macs do not guarantee an accelerated NSOpenGL pixel
    # format. Use Apple's CPU renderer in the test process only.
    irr = root / "subprojects/Irrlicht/source/Irrlicht"
    context = (irr / "CNSOGLManager.mm").read_text()
    context = context.replace("NSOpenGLPFANoRecovery,", "NSOpenGLPFARendererID,").replace(
        "NSOpenGLPFAAccelerated,", "static_cast<NSOpenGLPixelFormatAttribute>(kCGLRendererGenericFloatID),")
    (work / "software.mm").write_text(context)
    subprocess.run(["clang++", "-std=c++17", "-fno-rtti", "-Wno-deprecated-declarations", "-c",
                    "-include", "OpenGL/CGLRenderers.h", "-I../build-local/vcpkg/installed/arm64-osx/include/irrlicht",
                    f"-I{irr}", work / "software.mm", "-o", work / "software.o"], check=True)
for line in commands.splitlines():
    if not line.startswith(("clang++ ", "g++ ", "i686-w64-mingw32-g++ ")):
        continue
    args = shlex.split(line)
    if "-c" in args and game not in args:
        raise RuntimeError("Rebuild the production binary first")
    replace = {game: work / "test.cpp", target: exe}
    for suffix in ("o", "d"):
        replace[f"../obj/{platform}/Release/ygoprodll/game.{suffix}"] = work / f"game.{suffix}"
    if args[args.index("-o") + 1] not in replace:
        raise RuntimeError("Unexpected output in Premake command")
    if software_gl and "-c" not in args:
        args.insert(1, str(work / "software.o"))
    subprocess.run([replace.get(arg, arg) for arg in args] + [f"-I{root}/gframe", f"-I{root}/tools"], check=True)
if windows:
    subprocess.run(["i686-w64-mingw32-strip", exe], check=True)
else:
    try:
        launch = [exe, "-C", str(work), "-m"] + ([] if art_test else ["-r"])
        if "--xvfb-capture" in sys.argv:
            # Mesa's GL_FRONT can read as a solid color under Xvfb. Capture
            # the dedicated CI virtual display, never a local user's desktop.
            assert linux and os.environ.get("GITHUB_ACTIONS") == "true"
            import threading
            with subprocess.Popen(launch, cwd=work, stderr=subprocess.PIPE, text=True) as proc:
                timeout = threading.Timer(90, proc.kill)
                timeout.start()
                try:
                    for line in proc.stderr:
                        print(line.rstrip(), flush=True)
                        if line.startswith("capture "):
                            name = Path(line.split()[1]).name
                            subprocess.run(["import", "-window", "root", str(work / name)],
                                           check=True, timeout=10)
                    if proc.wait() != 0:
                        raise RuntimeError("Linux smoke failed")
                finally:
                    timeout.cancel()
                    if proc.poll() is None:
                        proc.kill()
            for name in ("home.png", "deck.png", "arena.png"):
                if (work / name).stat().st_size < 10000:
                    raise RuntimeError(f"Empty Xvfb capture: {name}")
        else:
            subprocess.run(launch, cwd=work, timeout=90, check=True)
    finally:
        if (work / "error.log").exists():
            print((work / "error.log").read_text(errors="replace")[-1200:])
