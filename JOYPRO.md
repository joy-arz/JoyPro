# JoyPro native client

Client fork of `edo9300/edopro` at `757987014ac2a735d76e37dcda5723588573d7fa` (41.0.2).
The `design-preview` folder is a separate synthetic comparison tool. Neither
the app nor the executable loads its HTML, CSS, JS or screenshots.

## Downloads and first launch

Extract the entire macOS arm64 or Windows x86 ZIP from
[Releases](https://github.com/joy-arz/JoyPro/releases) into a new writable
folder. Keep the executable in place. The Mac app is ad-hoc signed, not
notarized. Windows builds are unsigned. The first launch requires internet:
the existing EDOPro updater fetches BabelCDB, the matching Project Ignis
Delta feed, LFLists and Puzzles. Wait for Repositories to finish and restart
if needed. Updates do not install new JoyPro executables. This early release
has a custom normal summon marker, not every effect from the design study.

## Use your EDOPro decks and pictures

For manual imports, use **Decks → Open folder** or **Settings / Profile →
EDOPro files → Open deck folder**. Drop `.ydk` files there and reopen Decks.
This opens JoyPro's active deck directory, not the external import path.

1. Open **Settings / Profile → EDOPro files**. Enter the full path to the
   directory containing `deck` and `pics`, not the executable or `.app`.
2. **Import missing decks** copies top-level `.ydk` files into JoyPro's own
   `deck` folder. Existing names are skipped. Reopen Decks to refresh.
   Alternatively, copy a `.ydk` into `deck` yourself or drop it on the menu.
   Custom cards still need their own compatible database and scripts.
3. **Save picture sources**, quit normally and reopen JoyPro. The native
   loader reads `pics/<card-id>.png` or `.jpg` directly from the selected
   folder when a local image isn't present. It never writes into EDOPro.
4. For missing images you can supply an authorized HTTPS URL template
   such as `https://example.org/pics/{}.jpg` (illustrative, not a provider).
   Requests include card IDs; use only a trusted provider. Downloads are
   cached under JoyPro's `pics/`. Use no credentials. EDOPro's private
   default picture endpoint is not included. Blank both fields and save
   to disconnect these sources. No profile, deck or picture is published.

## Run locally

- macOS: open `bin/JoyPro-mac/JoyPro.app`. This arm64 development bundle is
  ad-hoc signed, not notarized. Check the bundle's `LSMinimumSystemVersion`
  for its SDK deployment target.
- Windows: copy **all** of `bin/JoyPro-windows` to a user-writable directory,
  including the update repositories, and start `JoyPro.exe`. This is a
  cross-compiled x86 OpenGL build. See the release workflow for test results.
- Keep each executable beside its own `config`, `fonts`, `textures`, `script`,
  `expansions`, `repositories` and `puzzles` directories. Never use your
  other EDOPro installation or a working Git checkout as a data directory.
- Settings / Profile → JoyPro changes the board, local emblem, motion and name.
  Leave the Client skin on **none** for JoyPro's flat controls; externally
  installed skins can override the standard controls. Select Top-down view
  in the duel settings for a flatter field. Existing user preferences are not
  reset when replacing the development binary.
- No copyrighted card art is bundled by this project. The upstream loader can
  read locally supplied images in the build's `pics/` by card ID. Known cards
  without pictures use original generic illustrations, not the real card art.
  The name, rules text and statistics come from the actual databases.
- The standalone Go downloader and WindBot are not included. Missing WindBot
  config can produce a log entry. This does not prevent puzzle play.

## Rebuild on the development Mac

`git submodule update --init --recursive` pins the client's Irrlicht,
ocgcore and Lua sources. Premake produces the `ygoprodll` target with the
bundled core and the existing compatible dynamic-core loading path.

The local `build-local/` directory is ignored. `bash tools/joypro-ci.sh` on a
fresh Apple Silicon checkout provisions the inputs below (requires Rosetta,
`7zz`, curl, git and unzip). To provision manually:

- `premake5` from Premake v5.0.0-beta2 macOS (requires Rosetta here).
- `vcpkg/installed/arm64-osx` and `win/installed/x86-mingw-static` from
  `edo9300/edopro-vcpkg-cache` release `20261214`, respectively
  `installed_aarch64-osx-cctools.7z` and `installed_x86-windows-mingw-static.zip`.
  The Mac cache supplies the forked Irrlicht library; Windows builds it from
  the submodule. The installed 7z did not extract two unused bzip2 executables.
- `format.cc` from `fmtlib/fmt` tag `12.1.0`, `src/format.cc`, for the
  matching MinGW C++ exception ABI. Use Apple command-line tools and Homebrew
  `i686-w64-mingw32` (GCC 16.2.0 on this host).
- `dist`: ProjectIgnis/Distribution `54a6e2395c532648ff762540e9615319fac4f51b`
  with **only** the pinned `script` and `expansions` submodules initialized.
  Stage independent Git checkouts of ProjectIgnis/DeltaBagooska as `delta`,
  ProjectIgnis/LFLists as `lists` and ProjectIgnis/Puzzles as `puzzles`.
  Initial snapshots `fcb4d94`, `b5f54ce`, `1177a18` respectively. The
  distribution's configured data updater is preserved. Its update folders
  are disposable and must not contain personal edits. This is not an
  automatic updater for the JoyPro executable or Git fork.

From the clone root run `bash tools/joypro-build.sh mac` or substitute
`windows`, then `bash tools/joypro-stage.sh mac` or `windows` on a fresh
destination. Staging refuses to overwrite an existing folder. The original
artwork is provided as ready-to-use textures. The icon generator uses Pillow.

`python3 tools/joypro-smoke.py` compiles a private test-only entry into a copy
of `game.cpp` and uses an isolated runtime with read-only updates. Its offline
puzzle requests a normal summon, ends the turn, saves an actual `.yrpX`,
reopens the replay, and checks for the marked zone in both runs. Test input
and screenshot capture are not compiled into the packaged programs.

The release workflow verifies the downloaded dependencies and runs the
test harness on both platforms before publishing. Release ZIPs come from a
fresh workspace, not a working install. They omit the upstream app icon,
card pictures, personal content, BGM, WindBot and third-party skins.
Upstream licensing and credits remain in `COPYING`, `LICENSE`, `notices/`
and the resource directories. Download `JoyPro-source.tar.gz` from the
same release for corresponding source with pinned submodules. In that
archive skip the submodule checkout step. JoyPro changes and original art
are available under AGPL-3.0-or-later.
