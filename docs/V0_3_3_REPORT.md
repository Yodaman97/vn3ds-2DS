# VN3DS-2DS v0.3.3 development report

Scope: crash prevention and independent updater. No rollback implementation is
included in this checkpoint. Physical testing is deferred to v0.3.6 by explicit
user authorization. This is a development build, not stable-channel approval.

## Foundation consolidation

PR #1 was reviewed, both final CI runs rechecked as successful, and merged into
main at `f9f67fae1ea5ad6fa7ed753d92d1810f5da55d21`. The final documentation-only
changes were verified against tested code `693f613`. Source checkpoint:
`checkpoints/v0.3.2` at `7e993319ac147fd1be97746980aaaa5f321f3e99`.
The distinct v0.3.2 package, executable, ELF, SMDH, checksums and clean-build
provenance remain preserved. Player SHA-256:
`fd20c60255feaeeadfb19046b52eca6310457a9f81f4af2abe8d08cd81b63e28`.
No stable release/channel was published.

## Stability audit and changes

- Game loader: checked allocations and cleanup, section-table overflow, string
  offsets/termination, variable counts, image/layer records, ATL records and
  offsets, labels, voice tables and script entry bounds. Malformed files and
  insufficient allocation space fail through the existing error/library flow.
- Script VM: checked variable allocation and allocating string operations,
  safe cleanup after partial initialization, bounded string repetition before
  integer conversion, and overflow-safe bytecode operand checks. Direct string
  assignment retains its old value on allocation failure and accepts self-aliasing.
- Save loading: checked variable/string allocation before reading into buffers.
  Existing save version and layout remain unchanged.
- Texture cleanup: replaced the reallocating deferred-free pointer array with
  an intrusive list. Enqueuing a free cannot itself run out of memory and leak
  the texture. GPU frees still occur only after frame synchronization. Failed
  capture/snapshot render-target creation releases its allocated texture.
  Required graphics initialization failures clean up and return to the launcher
  instead of dereferencing missing render targets or text buffers.
- Images/video: reject invalid texture dimensions and implausibly large stored
  payloads; validate CVID dimensions, frame counts and compressed-frame bounds
  before allocating/decoding. Existing CVH cleanup paths were reviewed.
- Audio: reviewed decoder ownership and close paths; bounded repeated corrupt
  Ogg-hole responses, checked PCM length arithmetic and memory-reader overflow.
  Failed NDSP buffer allocations are freed and sound is disabled without
  preventing offline play. Music decks already reject unavailable buffers.
- Game transitions/library return: traced stop/close/unload order through audio,
  video, texture jobs, Python, VM and game data. Added lifecycle/error breadcrumbs
  with version, game, script position and heap/linear-memory statistics.
- Compiler warnings: distinguished intentional display truncation from path
  truncation. Save-sync and download paths now reject overlong paths; selected
  display truncations are explicit. Remaining inherited UI/network-message and
  third-party unused-variable warnings are recorded rather than hidden globally.

The PocketPy threshold stays 2000 with adaptive bounds 1000/16000. Its existing
90,000-iteration collection regression still runs. PocketPy's internal allocator
is not made transactionally recoverable in this pass; catastrophic interpreter
OOM and exhaustion in vendor codec internals remain risks. No claim of general
memory safety or complete crash prevention is made.

## Independent updater

See [UPDATER.md](UPDATER.md) for transport trust, channels, publication format,
UI controls, staging, recovery and source-based launcher compatibility review.
The original updater supplied its thread lifecycle/socket-ownership pattern and
streamed-hash approach. Its unauthenticated HTTP, configurable upstream URL,
automatic installation, deleted backup and CIA path were not retained.

Default checks are off. Stable/development channels are separate. All installs
are explicitly confirmed. HTTPS verifies chain and hostname; fork metadata,
checksum, size and executable identity are checked. Installation preserves a
launchable previous-version backup and a recovery journal. The updater only
writes its preferences, staged executable, journal and player backup.

## Validation and memory findings

- Actual game/VM allocation-failure injection, every truncation of the generated
  fixture and 2,000 deterministic mutations pass AddressSanitizer and UBSan.
- Local LeakSanitizer cannot run under the workspace's tracing sandbox; CI runs
  the same harness with leak detection enabled. Local address/undefined checks
  remain enabled and fail on the first sanitizer error.
- Ten updater tests cover manifest policy, malformed/upstream executables,
  SHA mismatch, low storage, staged install, interrupted rename state, damaged
  backup, successful recovery, HTTPS trust failures, blocked HTTP/redirects,
  truncated/network-failed downloads and the actual asynchronous worker flow.
- The same ten updater tests also pass locally with ASan/UBSan enabled.
- Every graphics initialization allocation and every NDSP audio buffer allocation
  has an SDK-boundary fault-injection check. Required graphics failures exit
  cleanly; audio failures preserve play without sound. Missing audio-thread
  creation retains the inherited main-loop fallback.
- The actual cross-built executable passes validation, staged replacement and
  recovery through the production updater core on the host filesystem.
- A complete sanitized host player passes dialogue progression and save/load.
- GC regression passes 90,000 allocation iterations with the original low-memory policy.
- The full existing local engine/converter suite and all 21 routes pass. The
  smoothness fixture records 1,667 post-advance frames, no frames over 8 ms or
  synchronous picture loads, and 15 gapless/click-free music splices. These are
  host fixture results, not device performance claims.
- Local fake-SD, Wi-Fi and Homebrew Launcher netloader CLI delivery all pass,
  including repeat sends with no changes and byte-identical delivered files.
- Tempo fixture: 56 tracks pass its acceptance criteria; six leaderboard tests pass.
- CI's engine job passed two-build reproducibility. Downloaded CI 3DSX, ELF and
  SMDH were compared directly and are byte-identical to the local checkpoint.
- Final push CI passed every job and step at source revision `4487993`:
  https://github.com/Yodaman97/vn3ds-2DS/actions/runs/47592268773 . This includes
  LeakSanitizer, the complete regression suite, 21 routes, CLI delivery, tempo
  and leaderboard tests. The v0.3.3 automated acceptance gate is satisfied.
- Pull-request CI also passed every job and step:
  https://github.com/Yodaman97/vn3ds-2DS/actions/runs/47592272789 .

The texture cache remains 20 MiB with an 8 MiB preload limit. The updater streams
files rather than buffering entire executables; hash scratch is 8 KiB, manifests
are limited to 4 KiB, and its worker stack is 64 KiB. HTTPS libraries/certificates
add code and read-only data, plus temporary TLS heap usage. The linked build adds 920,268 bytes of text/read-only data, 808 bytes of writable
data and 14,568 bytes of static BSS compared with v0.3.2.

| ELF section | v0.3.2 bytes | v0.3.3 bytes |
|---|---:|---:|
| Text/read-only | 1,623,764 | 2,544,032 |
| Data | 24,360 | 25,168 |
| BSS | 1,581,704 | 1,596,272 |

The installable 3DSX is 2,606,072 bytes. Two clean builds produce identical 3DSX,
ELF and SMDH, with `working_tree_dirty=false` in provenance at source commit
`4487993c9e142d8097bea132b0ca175830948b21`. SHA-256 values:

- 3DSX: `5935cf00fc706eb66147b62b1ddbf549814b5a9f5d5db13cab422f001cabb25f`
- ELF: `fa817aaa3dd9e18c34deb554c03872c70ccd90a2b8d13d93bc4cea604c08cf13`
- SMDH: `a7a5738c869037e8b8e8c50cf24f1f8ffe435bc62673a95a3fa4b53a4523bd81`

These are linked sizes, not measurements of peak memory or frame time on an original 2DS.

## Remaining verification

At v0.3.6: original-2DS offline startup, existing saves, repeated game switching,
low-memory recovery, GPU/NDSP resource cleanup, long sessions, TLS with correct
and incorrect clocks, Wi-Fi failures, SD-full conditions, interrupted installs,
launching the recovery backup and restart behavior. Preserve a computer-side
backup before destructive SD fault tests. Hardware outcomes are not claimed.

## Source history and file inventory

- `d6799df61632932e494c8701c27e4ec243cd903f`: loader/VM/save hardening,
  diagnostics, independent updater, transport, UI, controlled fixtures and docs.
- `51e496bfbcb481d94ff0243dbadad07a2086a203`: graphics initialization failure
  recovery and SDK-boundary fault injection.
- `5a7e72880f03358d403ecb8a674221c3d92b297c`: NDSP buffer failure recovery,
  audio fault injection, persistent restart notification.
- `4487993c9e142d8097bea132b0ca175830948b21`: safe string assignment under
  allocation failure and self-aliasing; additional fault-injection assertions.

Changed paths from the merged foundation through the validated source revision:

```text
.github/workflows/release.yml
.gitignore
FORK.md
README.md
docs/BUILD_2DS.md
docs/UPDATER.md
docs/V0_3_3_REPORT.md
engine/Makefile
engine/Makefile.host
engine/source/3ds/audio_3ds.c
engine/source/3ds/gfx_3ds.c
engine/source/3ds/main_3ds.c
engine/source/app.c
engine/source/app.h
engine/source/audio_dec.c
engine/source/common.h
engine/source/diagnostics.c
engine/source/diagnostics.h
engine/source/fetch.c
engine/source/game.c
engine/source/save.c
engine/source/savesync.c
engine/source/story.c
engine/source/ui.c
engine/source/update.c
engine/source/update.h
engine/source/update_core.c
engine/source/update_core.h
engine/source/update_http.c
engine/source/update_http.h
engine/source/update_ui.c
engine/source/video.c
engine/source/vm.c
engine/third_party/curl-COPYING
engine/third_party/mbedtls-LICENSE
engine/third_party/update-ca-NOTICE.md
engine/third_party/update_ca.h
tests/run_routes.sh
tests/stability/alloc_driver.c
tests/stability/game/game/script.rpy
tests/stability/update_driver.c
tests/stability/update_flow.c
tests/stability/update_ui_driver.c
tests/test_audio_init.py
tests/test_foundation.py
tests/test_gfx_init.py
tests/test_stability.py
tests/test_update.py
tools/build/build_3ds.sh
tools/build/make_update_manifest.py
```

The subsequent checkpoint report commit changes documentation only. The binary's
source identity is the clean source revision recorded in `build-info.txt`.
