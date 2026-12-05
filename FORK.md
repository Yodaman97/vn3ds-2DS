# VN3DS-2DS

A community fork of [VN3DS](https://github.com/arminjamak/vn3ds), focused on stability, fidelity and native dual-screen integration on Nintendo 3DS-family systems, with the original 2DS as the minimum hardware target.

## Baseline

Upstream v0.3.1, commit `a0ca59cb69634465b16b4eef31b8d89fb356a893`. Preserve upstream MIT license, third-party notices, attribution and history.

PocketPy's default `PK_GC_MIN_THRESHOLD` is reduced from 20000 to 2000. Adaptive minimum/maximum become 1000/16000 instead of 10000/160000. This currently applies to all models and matches the initial binary patch. No intentional change to game or save formats.

An original 2DS user reported stable play with the patched v0.3.1 executable after frequent crashes on the stock version. The underlying cause of allocation failure remains unconfirmed. A fresh source-built 3DS executable needs hardware testing. Known-good experimental binary SHA-256: `ba27a737f0d6b7c2cc724d5ac229d9d647c1a2afba377b13afb0f4c99a358aff`.

## Build and release safety

Build with `make -C engine VERSION=dev` using devkitARM and upstream dependencies. Development builds are preferred until updater isolation is verified. Do not publish tagged builds until the fork's update endpoint is isolated or upstream automatic updates are disabled. Keep the working binary and save backups for regression testing.

## Proposed roadmap

1. Reproduce the low-memory binary from source and test original and New hardware; improve allocation diagnostics.
2. Implement bounded B-button rollback with script and scene-state restoration.
3. Preserve original menus, maps and other interfaces; route suitable controls to the touchscreen.
4. Add convenient Universal-Updater installation and a catalog of games explicitly licensed for redistribution.
5. Expand animation, video, screen-language and scripting compatibility.

Preserve offline use, existing game/save compatibility and original hardware support wherever feasible. Submit general fixes upstream separately from experimental fork features.
