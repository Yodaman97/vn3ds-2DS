# VN3DS-2DS

A community fork of [VN3DS](https://github.com/arminjamak/vn3ds), focused on
stability, game compatibility, visual fidelity and native dual-screen integration.
The **original Nintendo 2DS is the minimum hardware target**.

## Baseline and constraints

Upstream v0.3.1, commit `a0ca59cb69634465b16b4eef31b8d89fb356a893`.
Original authors retain their attribution; the MIT license, third-party notices
and upstream history remain intact. Development happens in
[Yodaman97/vn3ds-2DS](https://github.com/Yodaman97/vn3ds-2DS), not upstream.

- Prioritize stability over features and preserve offline play.
- Preserve existing converted games and saves, including their SD paths.
- Preserve original visual novel interfaces and behavior wherever possible.
- Implement one milestone at a time. This development pass stops at **v0.3.4**, after separate v0.3.3 acceptance.
- **Do not advance beyond v0.4.0 without explicit user authorization.**
- Never claim physical hardware testing without user confirmation.

## Low-memory foundation

PocketPy's default `PK_GC_MIN_THRESHOLD` is 2000 instead of 20000; its adaptive
limits are 1000 and 16000 instead of 10000 and 160000. This applies to every model.
It changes collection frequency, not a byte-based heap limit or game/save format.
The original allocation failure's root cause remains unconfirmed.

The user reported significantly improved stability on an original 2DS using the
experimental binary-patched v0.3.1 player. That report applies only to that binary,
not to fresh source builds. Reference SHA-256:
`ba27a737f0d6b7c2cc724d5ac229d9d647c1a2afba377b13afb0f4c99a358aff`.

The reference and official upstream binary differ only at three 32-bit words:

| File offset | Upstream | Patched | Role |
|---|---:|---:|---|
| `0x0b0e30` | 20000 | 2000 | Initial threshold and collection-history initialization |
| `0x0fa380` | 10000 | 1000 | Adaptive lower limit |
| `0x0fa384` | 160000 | 16000 | Adaptive upper limit |

`tools/build/verify_low_memory_patch.py` verifies both hashes and proves that all
other bytes match. The source macro supplies these same values in
`ManagedHeap__ctor` and `ManagedHeap__collect_hint`. A source build also updates
PocketPy's reported configuration macro; the old binary patch changed only the
three operational constants. New compiler output and updater removal mean the
v0.3.2 test build is intentionally not byte-identical to the v0.3.1 reference.

## Build and update safety

See [docs/BUILD_2DS.md](docs/BUILD_2DS.md). The toolchain image is pinned by immutable
digest, with all portlibs included. CI compares two clean builds and uploads the
3DSX, ELF, SMDH, checksums and build provenance. Builds are test artifacts;
this workflow does not publish releases or build future CIA/CLI milestones.

Self-updates are disabled for **all** v0.3.2 builds, including tagged versions.
The updater cannot read `update.cfg`, start a thread, contact upstream or replace
the executable. Old configuration files cannot re-enable it. v0.3.3 implements a separate, opt-in fork updater; see
[UPDATER.md](docs/UPDATER.md). Upstream installers/converters may still replace
the executable if explicitly used to install or send an engine: use this fork's
engine or `--no-engine` for game transfers. Keep the working reference and save
backups for hardware comparisons.

The v0.3.2 foundation implementation and automated validation are documented in
[the foundation report](docs/V0_3_2_FOUNDATION_REPORT.md). Physical-device acceptance
of the new source build remains outstanding and is scheduled for v0.3.6.
The v0.3.2 source and artifacts are preserved as a separate checkpoint.

## Development roadmap

| Version | Scope |
|---|---|
| **v0.3.2** | Low-memory optimization and reproducible builds. Establish the source baseline, validate CI/tests, disable upstream self-updates and produce a 3DSX test build. |
| **v0.3.3** | Crash prevention and independent updater. Automated acceptance passed; separate development checkpoint preserved. See [report](docs/V0_3_3_REPORT.md). |
| v0.3.4 | B-button rollback and dialogue history improvements. |
| v0.3.5 | Original game menus and screen-language support. |
| v0.3.6 | Dynamic dual-screen integration. |
| v0.3.7 | CIA packaging and Universal-Updater integration. |
| v0.3.8 | Downloadable game catalog containing legally redistributable titles. |
| v0.3.9 | Animation, video and scripting improvements. |
| v0.4.0 | Consolidated stable release, regression testing, performance optimization and documentation. |

The roadmap is a plan, not a claim that the milestones are implemented. Hardware
regression testing is deferred to **v0.3.6** by user authorization. Intermediate
builds must pass automated acceptance and remain development checkpoints. No
unverified build may enter the stable update channel.
