# JoyPro native client

Client fork of `edo9300/edopro` at `757987014ac2a735d76e37dcda5723588573d7fa` (41.0.2).
The `design-preview` folder is a separate synthetic comparison tool. Neither
the app nor the executable loads its HTML, CSS, JS or screenshots.

## Downloads and first launch

Extract the entire macOS arm64, Windows x86 or Linux x86-64 ZIP from
[Releases](https://github.com/joy-arz/JoyPro/releases) into a new writable
folder. Keep the executable in place. The Mac app is ad-hoc signed, not
notarized. Windows builds are unsigned. The first launch requires internet:
the existing EDOPro updater fetches BabelCDB, the matching Project Ignis
Delta feed, LFLists and Puzzles. Wait for Repositories to finish and restart
if needed. These data updates are separate from JoyPro client updates.

**Chat:** use the input at the bottom of the Chat tab and press Enter or
Send in an online room. In solo mode, replays and the deck editor the same
control is labeled Note: it only adds a local note to the current chat log.

**Discord invites:** JoyPro uses the upstream EDOPro Rich Presence protocol
and public activity ID. Discord displays **EDOPro** and its registered icon;
the activity state identifies JoyPro. Use desktop Discord with activity
sharing enabled and check **Settings / Profile → System → Discord invites**.
Keep JoyPro open, close any competing EDOPro instance, and host a server
room (not LAN). The lobby's **Invite via Discord** control opens Discord
or shows why invitations are unavailable. Use Discord's **+ → Invite to Play**
in a DM or channel. If the server withholds a locked room's roster, the
browser shows “Names not shared”.
For the recipient, open JoyPro before accepting. JoyPro intentionally does
not take over EDOPro's OS launch registration. Treat invitations as private:
as in EDOPro, they can grant entry to locked rooms. The test harness checks
the client-side callbacks and synthetic party data without connecting to
Discord. Live acceptance requires a second Discord account.

**Effects:** turn and phase changes, summons, attack paths, damage, recovery,
costs, chain activity, negation and field departures have dedicated HUD cues.
The special summon marker does not guess a summoning method from a card's
type. Some upstream presentation remains, including card movement, reveal
sequences, duel results, dice, coin and rock-paper-scissors.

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
3. **Save settings**, quit normally and reopen JoyPro. The native
   loader reads `pics/<card-id>.png` or `.jpg` directly from the selected
   folder when a local image isn't present. It never writes into EDOPro.
4. The folder is optional. Missing pictures are fetched by card ID from
   `https://pics.projectignis.org:2096/pics/{}.jpg` and cached in JoyPro's
   `pics/`. This is the [public EDOPro packaging default](https://github.com/NixOS/nixpkgs/blob/master/pkgs/by-name/ed/edopro/package.nix).
   No URL entry is required. Turn automatic fetching off in EDOPro files
   and restart for local-only card lookup. A saved `joyPictureURL` override
   in `config/system.conf` takes precedence for both download paths.

### Download art

In **EDOPro files**, use **Download art** to scan all IDs in the loaded
databases. Linked EDOPro images and local files count as available; they
aren't duplicated or uploaded. For missing IDs the button uses the same
source as on-demand loading. The `-r` read-only mode tests the cache without
making requests. The job runs in
the background, supports cancellation, skips existing pictures on retry
and stops on authentication errors, server rate limits or repeated errors.
It can use several GB. The card database includes unofficial cards, tokens,
and alternate formats; providers may not have a picture for every ID.

### JoyPro updates

Settings / Profile → JoyPro → **Auto-update JoyPro on exit** is on by default.
At startup JoyPro queries `https://api.github.com/repos/joy-arz/JoyPro/releases`
for a newer `vX.Y.Z` release with a matching `.jpu` client package. This includes
published prereleases, not drafts or ordinary commits. It downloads the package
in the background and verifies it against the release's GitHub SHA-256 digest.
This trusts the release publisher and GitHub, not an independent signing key.
The files are applied on normal exit; reopening the client loads the new version.
If disconnected or interrupted, the current build remains usable. `-r` skips
the automatic check and `-C` disables installation. Disable the checkbox to
stay on the current client; manual checks still work. No GitHub login is needed.

Only the app/executable and `textures/joypro` are replaced. Keep custom artwork
in `pics/`. The prior version is kept as `.joypro-previous/client` and
`.joypro-previous/art` for manual restoration. If necessary, close JoyPro,
move the new client and `textures/joypro` aside, then copy `client` back under
the original name (`JoyPro.app`, `JoyPro.exe` or `JoyPro`) and `art` to `textures/joypro`.
Full ZIPs are for first installs, `.jpu` files for the updater. Release maintainers
must bump `JOYPRO_VERSION` in `gframe/joy_maintenance.cpp` to the new tag.

## Run locally

- macOS: open `bin/JoyPro-mac/JoyPro.app`. This arm64 development bundle is
  ad-hoc signed, not notarized. Check the bundle's `LSMinimumSystemVersion`
  for its SDK deployment target.
- Windows: copy **all** of `bin/JoyPro-windows` to a user-writable directory,
  including the update repositories, and start `JoyPro.exe`. This is a
  cross-compiled x86 OpenGL build. See the release workflow for test results.
- Linux: target Ubuntu 24.04 x86-64, with OpenGL and X11 or XWayland.
  In the extracted folder, run `chmod +x JoyPro` if necessary and `./JoyPro`.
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

## Rebuild

For Linux, use Ubuntu 24.04 on x86-64 with g++, make, git, curl, 7zip, Xvfb,
xauth and Mesa. In a clean recursive checkout use `bash tools/joypro-ci.sh`,
`bash tools/joypro-build.sh linux`, `xvfb-run -a python3 tools/joypro-smoke.py`
and `python3 tools/joypro-release.py`. The ZIP is under `build-local/release`.

### Apple Silicon and Windows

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
- `discord-src` from `edo9300/discord-rpc` commit
  `eeedcfced6751b4025100bbc89808f2987d48934`, matching the upstream cache.
  As with fmt, recompile for the host's MinGW exception ABI. See
  `tools/joypro-ci.sh` for download and digest verification.
- `dist`: ProjectIgnis/Distribution `54a6e2395c532648ff762540e9615319fac4f51b`
  with **only** the pinned `script` and `expansions` submodules initialized.
  Stage independent Git checkouts of ProjectIgnis/DeltaBagooska as `delta`,
  ProjectIgnis/LFLists as `lists` and ProjectIgnis/Puzzles as `puzzles`.
  Initial snapshots `fcb4d94`, `b5f54ce`, `1177a18` respectively. The
  distribution's configured data updater is preserved. Its update folders
  are disposable and must not contain personal edits. Client updates never
  modify the Git fork or those data checkouts.

From the clone root run `bash tools/joypro-build.sh mac` or substitute
`windows`, then `bash tools/joypro-stage.sh mac` or `windows` on a fresh
destination. Staging refuses to overwrite an existing folder. The original
artwork is provided as ready-to-use textures. The icon generator uses Pillow.

`python3 tools/joypro-smoke.py` compiles a private test-only entry into a copy
of `game.cpp` and uses an isolated runtime with read-only updates. Its offline
puzzle requests a normal summon, ends the turn, saves an actual `.yrpX`,
reopens the replay, and checks for the marked zone in both runs. Test input
and screenshot capture are not compiled into the packaged programs.

### Hosted Mac capacity fallback

If a hosted Mac is unavailable, a maintainer can build the Mac client from
a clean source export under `build-local/` with the same submodules and
dependencies. Set `MACOSX_DEPLOYMENT_TARGET=13.0`, strip local debug paths
before signing, run the native smoke test to `test.log` and stage the app
there. Windows builds separately on Ubuntu with pinned MinGW Lite and
runs its tests on Windows Server. Windows bundles the public Mozilla CA
roots from [curl's CA extract](https://curl.se/docs/caextract.html)
(MPL 2.0) for OpenSSL certificate validation. With a clean
Git index, set `JOYPRO_MAC_BUILD` to the Mac export and run
`python3 tools/joypro-release.py --stage-inputs`. This verifies the app,
replay test report, update package, versions and absence of home-directory
paths. Upload the generated CI tarball to a **separate, unpublished draft**.
Pass its numeric asset ID and the printed SHA-256 as `staged_asset` and
`staged_sha256` to the normal release workflow at the same commit. Actions
verifies the digest, revision and version, runs the Windows tests and a
fresh Linux build and test, and publishes only the listed release artifacts.
Delete the temporary draft after the run. Do not publish the CI tarball.

The release workflow verifies the downloaded dependencies and runs the
test harness on both platforms before publishing. Release ZIPs come from a
fresh workspace, not a working install. They omit the upstream app icon,
card pictures, personal content, BGM, WindBot and third-party skins.
Upstream licensing and credits remain in `COPYING`, `LICENSE`, `notices/`
and the resource directories. Download `JoyPro-source.tar.gz` from the
same release for corresponding source with pinned submodules. In that
archive skip the submodule checkout step. JoyPro changes and original art
are available under AGPL-3.0-or-later.
