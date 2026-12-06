# VN3DS-2DS v0.3.3 development builds

## Install the test player

Use the fork's CI artifact or supplied test ZIP. In the Homebrew Launcher route,
copy `vn3ds.3dsx` to `sdmc:/3ds/vn3ds.3dsx`, replacing the player only. The test ZIP
has that directory structure already. Games and saves remain under
`sdmc:/3ds/vn3ds/`; do not delete or move that folder. If you previously installed
the player at `sdmc:/3ds/vn3ds/vn3ds.3dsx`, replace that copy too so an old launcher
entry cannot start the upstream player. Back up saves and the working player first.

A 3DSX is launched through Homebrew Launcher, not installed through FBI. CIA
packaging is planned for v0.3.7. This build has not been tested on physical hardware.

v0.3.2 self-updates remain disabled in its preserved checkpoint. v0.3.3 adds
the [fork-only updater](UPDATER.md), with checks off by default and explicit
installation confirmation. Manual replacement still works. Upstream Mac/Windows installers bundle an upstream
player; do not use them to install the fork. For game transfers with an upstream
CLI, pass `--no-engine`, or explicitly set `VN3DS_ENGINE` to the fork's 3DSX.
The inherited Mac UI has no equivalent guarantee. SD copying is the simplest
way to retain the fork. Existing standalone game apps embed their own player;
re-export them with this fork if they should receive its fixes.

## Reproduce the 3DS build

On Linux with Docker, from a clean checkout:

```sh
. tools/build/toolchain.env
docker run --rm --platform linux/amd64 \
  -v "$PWD:/work" -w /work "$VN3DS_BUILD_IMAGE" \
  sh tools/build/build_3ds.sh
```

The image is pinned to the linux/amd64 manifest
`sha256:15b79ce75822c289538d8153da5fa7aafe5e6adc32ad8a575a197beca0f0761b`.
It includes devkitARM r68 (GCC 16.1.0), libctru 2.7.0, citro2d 1.7.0,
citro3d 1.7.1, 3ds-zlib 1.3.1, 3ds-libogg 1.3.6 and 3ds-libvorbisidec 1.2.1.
Do not run `dkp-pacman -Sy` or upgrade packages inside this image. Vendored Opus,
opusfile and PocketPy are supplied by the repository commit.

The image may require an initial network download. Compilation then needs no
network. For a rootless environment without Docker, the same verified image
layers' `opt/devkitpro` directory can be extracted into a writable directory.
Set `DEVKITPRO` to that directory and run the same script. Linux host compatibility
is required for these tools; the Docker method is the canonical environment.

`VERSION` defaults to `v0.3.3-test`; this branch accepts that, `dev` or `v0.3.3`.
To reproduce v0.3.2, check out `checkpoints/v0.3.2` and use its own build script.
The script cleans before compiling, normalizes source and SDK paths in debug info, sets
`SOURCE_DATE_EPOCH` from the source commit, and compares two clean 3DSX, ELF and
SMDH builds. `VERIFY_REPRODUCIBLE=0` skips the second build for local iteration.
`JOBS` defaults to 2. The architecture remains ARMv6K/MPCore for original hardware.

Outputs under `build/artifacts/`:

- `vn3ds.3dsx`: Homebrew Launcher player.
- `vn3ds.elf`: symbols for debugging; do not install this file.
- `vn3ds.smdh`: embedded icon/title metadata, also supplied separately.
- `SHA256SUMS`: output hashes.
- `build-info.txt`: commit, dirty-tree flag, version, image and package inventory.

For direct `make -C engine VERSION=...`, clean first when changing versions or
flags. The wrapper handles that automatically. No leaderboard secret is needed
or injected for these builds.

## Automated validation

Milestone CI runs on pushes, pull requests and manual dispatches with read-only
repository permissions. Action revisions and the engine container are pinned.
The engine job uploads artifacts; the host job downloads the matching 3DSX, then
checks existing converter/engine functionality. There is no automatic release
publication. The inherited Pages deployment is disabled for this fork because
its site and installers still direct users to upstream.

Host requirements: C compiler, make, pkg-config, zlib, libogg, libvorbis, libcurl, OpenSSL, FFmpeg,
Python 3.12 and `python -m pip install -r tests/requirements.txt`.
Confirm `pkg-config --exists ogg vorbisfile` before building: without these the
host engine silently omits decoders and audio tests lose coverage.

```sh
python3 tests/test_foundation.py
python3 tests/test_update.py
python3 tests/test_stability.py
python3 tests/test_gfx_init.py
python3 tests/test_audio_init.py
sh tests/run_tests.sh
sh tests/run_routes.sh
python3 tests/test_tempo.py
python3 -m unittest discover -s server/leaderboard -p 'test_*.py'
sh tests/test_cli_delivery.sh
```

The foundation harnesses run the real PocketPy collector through allocation
churn and both adaptive bounds, and check the updater against controlled HTTPS and filesystem fixtures.
The allocation harness runs ASan, UBSan and (in CI) leak detection. The main suite covers scripts, save/load, packs,
standalone apps, save sync, receiver timeouts, netloader transfers, JPEG,
stereo/video encoding, archives, CG patches, minigames and Python screens.

Browser/relay tests remain on hold as documented in upstream's main test runner:
the player no longer initiates the relay connection. Mac/Windows bundled installer
tests and CIA tests are outside this milestone. Desktop timings are not evidence
of original-2DS performance. Refer to [the v0.3.3 report](V0_3_3_REPORT.md) for current outcomes,
including failures and any omitted checks.

## Compare the known hardware reference

Given the official v0.3.1 player and the saved low-memory binary:

```sh
python3 tools/build/verify_low_memory_patch.py \
  vn3ds-stock-0.3.1.3dsx vn3ds-0.3.1-low-memory.3dsx
```

This is a verification tool, not a patcher. It requires exact known hashes and
compares every byte. A new source build will have a different hash.

## Hardware acceptance still required

Comprehensive physical testing is deferred to v0.3.6 by user authorization.
At that milestone, on an original 2DS, compare this test build with the working low-memory reference:
boot offline, open the same converted game, load a copied existing save, exercise
menus/choices and repeated scene changes, save/restart/load, and play a longer
session. Repeat with Wi-Fi enabled and an old `update.cfg` present. Record the
build hash, game/conversion version, duration and any crash log. New 3DS testing
is useful additional coverage but does not replace original-2DS testing.
