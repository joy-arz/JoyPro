"""Assemble clean public packages exclusively from an Actions checkout."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
os.chdir(root)
local = "--stage-inputs" in sys.argv
scratch = tempfile.TemporaryDirectory(dir=root / "build-local") if local else None
output = Path(scratch.name) if local else root / "build-local"
release = output / "release"
release.mkdir()
dist = root / "build-local/dist"
sha = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
if local:
    if sys.platform != "darwin" or subprocess.check_output(["git", "status", "--porcelain", "-uno"]):
        raise RuntimeError("Stage from a clean Mac checkout only")
    for checkout in (dist, dist / "script", dist / "expansions"):
        if subprocess.check_output(["git", "-C", checkout, "status", "--porcelain"]):
            raise RuntimeError(f"Unexpected files in {checkout}")
    mac_build = Path(os.environ["JOYPRO_MAC_BUILD"]).resolve()
    if not mac_build.is_relative_to(root / "build-local"):
        raise ValueError("Use a fresh isolated release build, not the installed app")
    mac_log = (mac_build / "test.log").read_text()
    if "Replay end: live=1 replay=1" not in mac_log or "Discord RPC fixture:" not in mac_log:
        raise RuntimeError("Mac fixture did not pass")

def tree(src, dest, *exclude):
    shutil.copytree(src, dest, ignore=shutil.ignore_patterns(
        ".git*", ".DS_Store", ".editorconfig", "*.md", "*.markdown", *exclude))

def public_member(member):
    # Tar defaults to the packager's local user and group.
    member.uid = member.gid = 0
    member.uname = member.gname = ""
    return member

windows = "--windows" in sys.argv
linux = sys.platform.startswith("linux") and not windows
targets = ([("linux", "vcpkg/installed/x64-linux")] if linux else
           [("windows", "win/installed/x86-mingw-static")] if windows else
           [("mac", "vcpkg/installed/arm64-osx")])
for platform, triplet in targets:
    folder = {"mac":"JoyPro-macOS-arm64","windows":"JoyPro-Windows-x86","linux":"JoyPro-Linux-x86_64"}[platform]
    out = output / folder
    out.mkdir()
    if platform == "mac":
        app = (mac_build if local else root) / "bin/JoyPro-mac/JoyPro.app"
        tree(app, out / "JoyPro.app")
        subprocess.run(["codesign", "--verify", "--deep", "--strict", out / "JoyPro.app"], check=True)
    elif linux:
        subprocess.run(["strip", "-o", out / "JoyPro", "bin/x64/release/ygoprodll"], check=True)
        (out / "JoyPro").chmod(0o755)
    else:
        subprocess.run(["i686-w64-mingw32-strip", "-o", out / "JoyPro.exe",
                        "build-local/win-src/bin/release/ygoprodll.exe"], check=True)
        shutil.copy("build-local/cacert.pem", out)
    # Do not publish personal preferences, update checkouts, pictures, BGM,
    # third-party skins, official icons, cached binaries or replay files.
    for sub in ("config", "fonts", "deck", "script"):
        tree(dist / sub, out / sub)
    tree(dist / "textures", out / "textures", "AppIcon.png", "Backup", "roombrowser")
    tree("textures/joypro", out / "textures/joypro")
    tree(dist / "sound", out / "sound", "BGM", "activate.wav", "destroyed.wav", "specialsummon.wav")
    for foldername in ("skin", "expansions", "puzzles", "pics"):
        (out / foldername).mkdir()
    conf = out / "config/system.conf"
    lines = [line for line in conf.read_text().splitlines() if not line.startswith(("skin =", "showFPS =", "topdown_view =", "enable_music ="))]
    if windows:
        # -c runs before the GUI initializes Utils::GetWorkingDirectory().
        # Resolve the bundle relative to the same directory as ./config.
        lines.append("override_ssl_certificate_path = ./cacert.pem")
    conf.write_text("\n".join(lines + ["skin = none", "showFPS = 0", "topdown_view = 1", "enable_music = 0", ""]))
    # EDOPro processes repos in reverse order. Load the base database first,
    # then the release's official Delta overrides. Fetch it from Ignis rather
    # than republishing third-party card text in this archive.
    config = out / "config/configs.json"
    data = json.loads(config.read_text())
    data["repos"].append({"url": "https://github.com/ProjectIgnis/BabelCDB",
                          "repo_name": "Project Ignis card database",
                          "repo_path": "./repositories/joypro-cdb", "data_path": "",
                          "should_update": True, "should_read": True})
    config.write_text(json.dumps(data, indent=2) + "\n")
    tree("notices", out / "notices")
    for f in ("LICENSE", "COPYING"):
        shutil.copy(f, out)
    # Preserve attribution separately from the upstream development guides.
    for resource in ("sound", "textures"):
        credits = (dist / resource / "CREDITS.md").read_text()
        (out / "notices" / f"CREDITS.{resource}").write_text(
            credits.replace("```", "").replace("# ", ""))
    license_text = (dist / "script/README.md").read_text().split("## Copyright notice and license", 1)[1]
    (out / "notices/LICENSE.scripts").write_text(license_text.replace("```", "").strip() + "\n")
    for dep in ("Irrlicht", "ocgcore"):
        shutil.copy(f"subprojects/{dep}/LICENSE", out / "notices" / f"LICENSE.{dep}")
    for notice in (root / "build-local" / triplet / "share").glob("*/copyright"):
        shutil.copy(notice, out / "notices" / f"copyright.{notice.parent.name}")
    (out / "notices/SOURCE").write_text(
        "JoyPro, an unofficial EDOPro fork. GNU AGPL v3 or later.\n"
        f"Source: https://github.com/joy-arz/JoyPro/tree/{sha}\n"
        "Corresponding source including submodules: JoyPro-source.tar.gz in this release.\n")
    with zipfile.ZipFile(release / f"{folder}.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for path in sorted(out.rglob("*")):
            if path.is_symlink() or ".git" in path.parts or path.suffix.lower() in {".md", ".markdown"}:
                raise ValueError(path)
            z.write(path, path.relative_to(out.parent))
    # Update payload: never ship a config, a deck or an arbitrary script to
    # the self-updater. The client checks GitHub's SHA-256 before parsing.
    program = out / {"mac":"JoyPro.app","windows":"JoyPro.exe","linux":"JoyPro"}[platform]
    files = list(program.rglob("*")) if platform == "mac" else [program]
    files.extend((out / "textures/joypro").glob("*"))
    with (release / f"{folder}.jpu").open("xb") as package:
        package.write(b"JPU1\n")
        for path in sorted(files):
            if not path.is_file():
                continue
            name = path.relative_to(out).as_posix()
            package.write(f"{name}\n{path.stat().st_size}\n".encode("ascii"))
            with path.open("rb") as src:
                shutil.copyfileobj(src, package)

if linux or windows:
    sys.exit(0)  # Shared corresponding source is generated by the Mac job.

# GitHub's automatic source download omits the vendored submodule contents.
# Use Git's tracked paths only, including the pinned nested Lua checkout.
with tarfile.open(release / "JoyPro-source.tar.gz", "w:gz") as archive:
    for folder in (".", "subprojects/Irrlicht", "subprojects/ocgcore", "subprojects/ocgcore/lua/src"):
        paths = subprocess.check_output(["git", "-C", folder, "ls-files", "-z"]).decode().split("\0")
        for name in paths:
            file = Path(folder) / name
            if not name or file.is_dir() or str(file).startswith("ios-assets/") or file.name in {"ygopro.ico", "ygopro.icns"}:
                continue
            if file.suffix.lower() in {".md", ".markdown"} or "Irrlicht.pmdoc" in file.parts:
                continue
            archive.add(file, arcname=Path("JoyPro-source") / file, recursive=False, filter=public_member)
with (release / "SHA256SUMS.txt").open("w") as sums:
    for path in sorted(release.iterdir()):
        if path.name != "SHA256SUMS.txt":
            sums.write(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n")

if local:
    import re
    version = re.search(r'^#define JOYPRO_VERSION "(v[\d.]+)"$', Path("gframe/joy_maintenance.cpp").read_text(), re.M)[1]
    for binary in (output / "JoyPro-macOS-arm64/JoyPro.app/Contents/MacOS/JoyPro",):
        data = binary.read_bytes()
        if version.encode() not in data or str(Path.home()).encode() in data:
            raise RuntimeError(f"Wrong version or local path in {binary.name}")
    with tempfile.TemporaryDirectory(dir=output) as fixture:
        subprocess.run(["build-local/update-test", fixture, release / "JoyPro-macOS-arm64.jpu"], check=True)
        subprocess.run(["codesign", "--verify", "--deep", "--strict", Path(fixture) / "JoyPro.app"], check=True)
    for name, value in (("revision", sha), ("version", version)):
        (output / name).write_text(value)
    staged = root / "build-local" / f"ci-{sha[:12]}.tar.gz"
    with tarfile.open(staged, "x:gz") as bundle:
        for name in ("revision", "version"):
            bundle.add(output / name, arcname=name, filter=public_member)
        for file in sorted(release.iterdir()):
            bundle.add(file, arcname=f"build-local/release/{file.name}", filter=public_member)
    print(staged.name, hashlib.sha256(staged.read_bytes()).hexdigest())
    scratch.cleanup()
