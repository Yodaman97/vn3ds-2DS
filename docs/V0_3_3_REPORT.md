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
- GC regression passes with the original low-memory policy.
- Full regression/CI acceptance and final hashes are recorded below after runs
  finish. v0.3.4 must not begin before these acceptance checks pass.

The texture cache remains 20 MiB with an 8 MiB preload limit. The updater streams
files rather than buffering entire executables; hash scratch is 8 KiB, manifests
are limited to 4 KiB, and its worker stack is 64 KiB. HTTPS libraries/certificates
add code and read-only data, plus temporary TLS heap usage. The initial linked
build adds about 0.9 MiB to executable text/data and about 15 KiB to static BSS;
final ELF measurements will be recorded with the checkpoint. These are linked
sizes, not measurements of peak memory or frame time on an original 2DS.

## Remaining verification

At v0.3.6: original-2DS offline startup, existing saves, repeated game switching,
low-memory recovery, GPU/NDSP resource cleanup, long sessions, TLS with correct
and incorrect clocks, Wi-Fi failures, SD-full conditions, interrupted installs,
launching the recovery backup and restart behavior. Preserve a computer-side
backup before destructive SD fault tests. Hardware outcomes are not claimed.
