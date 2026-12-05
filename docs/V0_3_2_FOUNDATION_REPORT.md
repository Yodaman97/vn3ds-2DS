# VN3DS-2DS v0.3.2 foundation report

Date: December 5, 2026. Scope: v0.3.2 only.
Repository: https://github.com/Yodaman97/vn3ds-2DS
Review: https://github.com/Yodaman97/vn3ds-2DS/pull/1
Branch: `codex/v0.3.2-foundation`.

## Completed work

1. Inventoried all 2,095 files in the starting repository and reviewed the build,
   update, game/save, delivery, test and documentation paths across its components.
   Updated `FORK.md` with the exact v0.3.2 through v0.4.0 roadmap and its authorization
   limit. No later milestone was implemented.
2. Verified the retained low-memory executable against the official v0.3.1 binary,
   including both SHA-256 hashes and every byte. Exactly three 32-bit constants
   differ, matching the source threshold of 2000 and adaptive bounds of 1000/16000.
   Added a repeatable verifier and real PocketPy allocation/collection tests.
3. Established a pinned devkitARM environment with bundled portlibs, a clean-build
   wrapper, source and SDK path normalization, commit/package provenance, checksums,
   and two-build comparisons. Kept original-hardware ARMv6K/MPCore flags.
4. Replaced inherited release publishing with read-only Foundation CI for pushes,
   pull requests and manual runs. Pinned Actions revisions and the SDK image;
   added engine artifacts and host regression jobs. Disabled the fork's inherited
   Pages deployment while its site/installers still point to upstream.
5. Disabled self-updating for every v0.3.2 version. Removed the update thread,
   configuration reader, upstream requests, download and executable replacement
   implementation. Kept the public API as no-ops; old `update.cfg` files and
   release-like version numbers cannot re-enable updating.
6. Preserved game/save formats, SD locations and player behavior outside the
   updater. Added a converter fallback for one-pixel-wide/tall JPEG assets that
   FFmpeg 6.x encoded with incorrect colors; asset dimensions/formats are retained. Retained MIT licensing, original attribution and
   third-party notices. Added fork identification to Homebrew Launcher metadata.
7. Investigated and repaired inherited test fixture failures: Linux netloader
   socket teardown and the route runner's missing SD layout. Route checks now
   honor process failure and skip software drawing that their transcript-only
   assertions do not inspect. Updated CLI checks to the existing balanced preset
   and the documented separation of game content from transfer/save-map metadata.

## Repository review coverage

| Area | Findings and disposition |
|---|---|
| `engine/` | 3DS and host build paths, vendored decoders/PocketPy, VM and save interfaces, app startup, receiver and updater reviewed. Built every production C translation unit for host and 3DS. Only updater behavior and build metadata changed. |
| `tools/` | Converter, game/save packaging, Wi-Fi/SD delivery, standalone apps and CLI packaging inspected. Existing engine delivery remains explicit; upstream bundled tools can still overwrite a fork if asked to send their player. Documented `--no-engine` and `VN3DS_ENGINE`; fixed FFmpeg tiny-image fallback. |
| `tests/` | Main suite plus standalone route, tempo, CLI-delivery and foundation checks examined and exercised. Fixed fixtures instead of weakening runtime assertions. |
| `server/` | Relay/worker, browser conversion and leaderboard boundaries inspected. No service deployed or upstream endpoint changed. Leaderboard unit tests run locally. |
| `apps/mac/` | Swift application and packaging entry points inspected for engine delivery. No macOS binary built or published. |
| `site/` | Inherited site and installers still advertise upstream downloads. Fork deployment disabled; links remain attributed upstream documentation. |
| `examples/` | Snapshot, syntax and ported-game fixtures used for regression testing. Existing creative content, assets and credits retained. |
| `docs/`, root notices and `.github/` | Format/install documentation and licensing retained; fork build instructions, roadmap, CI and this report added or revised. |

Python sources under tools/tests/server/examples/apps/mac passed compilation checks;
12 shell scripts passed syntax checks; 8 JavaScript modules passed `node --check`.
Both workflows passed actionlint 1.7.7 syntax/expression validation. ShellCheck was
not installed for that actionlint run. This review is not a physical-device test.

## Binary verification and reproducibility

| Item | SHA-256 |
|---|---|
| Official v0.3.1 reference | `8fad0fc5c9b234499a7fd3316087fd56d9bd7598cd269684e425ea9e8e070219` |
| User-tested low-memory v0.3.1 reference | `ba27a737f0d6b7c2cc724d5ac229d9d647c1a2afba377b13afb0f4c99a358aff` |
| Source-built v0.3.2-test 3DSX | `fd20c60255feaeeadfb19046b52eca6310457a9f81f4af2abe8d08cd81b63e28` |

The patch changes file offsets `0x0b0e30`, `0x0fa380`, `0x0fa384`, respectively
20000→2000, 10000→1000 and 160000→16000. The source patch also makes PocketPy's
configuration introspection report the new macro. The reference binary patch
changes only operational constants. This is semantic policy equivalence, not a
claim that the new executable equals the old binary byte for byte.

The SDK is the immutable linux/amd64 image
`devkitpro/devkitarm@sha256:15b79ce75822c289538d8153da5fa7aafe5e6adc32ad8a575a197beca0f0761b`.
Local builds used its verified extracted SDK because Docker/root installation was
unavailable in the workspace. GitHub Actions used the actual pinned container.
Two clean local builds matched at the final code commit `693f613`. An
independent checkout in another directory matched at `32b5159`; the later changes
affect only converter/test code and leave all player artifacts unchanged. The CI 3DSX and SMDH matched local output; after normalizing SDK paths,
the ELF debug file also matched CI. The original mismatch was confined to SDK
paths in debug information, not executable code.

## Validation results

| Check | Result |
|---|---|
| Exact v0.3.1 binary patch verification | PASS: only the three expected GC words changed |
| PocketPy foundation harness | PASS: 90,000 allocation iterations, reachable objects preserved, initial/adaptive thresholds checked |
| Disabled-updater harness | PASS: inert for development and release-like versions; no networking/filesystem/platform link dependencies |
| Two clean 3DS builds | PASS: 3DSX, ELF and SMDH byte-identical |
| Local versus GitHub build at `693f613` | PASS: all three artifacts byte-identical |
| Full engine/converter suite with pinned Python dependencies and audio decoders | PASS locally and in both GitHub runs |
| Music timing and splices | PASS: 1,667 checked advance/after frames, no frame over the 8 ms host test budget; 15 changes and 15 splices without gaps/clicks |
| Snapshot routes | PASS locally and in both GitHub runs: all 21 route labels reach their expected ending |
| Native netloader comparison | PASS: Python and devkitPro send identical bytes for synthetic and actual player files |
| Tempo analysis | PASS: 56 tracks; exact BPM 88%, octave-tolerant BPM 93%, meter 98%, bars 89%, full entry 88%, wrong-bar entries 0% |
| Leaderboard unit tests | PASS: 6 tests |
| CLI delivery | PASS locally and in both GitHub runs: fake SD, host Wi-Fi receiver and fake Homebrew netloader; byte-identical game/player delivery, repeat transfers skip unchanged content |
| Tiny JPEG regression | PASS locally and in CI: 1×1, 1×17 and 17×1 fallback plus existing decoder/encoder robustness suite |
| Repository syntax and workflow lint | PASS: Python compilation, 12 shell scripts, 8 JavaScript modules, actionlint |

The final [pull-request CI run](https://github.com/Yodaman97/vn3ds-2DS/actions/runs/47543711035)
passed every job. The [push run](https://github.com/Yodaman97/vn3ds-2DS/actions/runs/47543703584)
also passed every job and provides the canonical downloadable engine artifact
for `693f613`. The final documentation-only follow-up records these results with
`[skip ci]`; executable and converter validation refers to `693f613`.
The local full suite ran at `32b5159`; final commit `693f613` additionally passed
the focused JPEG and CLI delivery checks locally and the full suite in CI.
The local full-suite run used Python 3.12, Pillow 10.4.0, numpy 1.26.4,
libogg 1.3.5 and libvorbis 1.3.7. The 3DS build uses its pinned SDK versions.
Final 3DSX size: 1,676,216 bytes. Matching ELF SHA-256:
`76958db222face737cfa4f4b69e870116f94b94f792c4ae4ddc695e96bd19fb9`.
Matching SMDH SHA-256:
`a7a5738c869037e8b8e8c50cf24f1f8ffe435bc62673a95a3fa4b53a4523bd81`.

## Failures investigated

- The preliminary host environment lacked libogg/libvorbis development files.
  Upstream's Makefile silently disabled decoders. That preliminary suite passed
  but skipped music splice coverage, so it was not accepted as audio validation.
  Installed/extracted the dependencies and reran with real decoders. The
  audio-enabled run checked 15 musical splices with no detected gap or click.
- Enabling devkitPro's optional native `3dslink` comparison exposed a Linux
  fixture bug: closing sockets did not wake worker threads blocked in accept or
  recvfrom. Rebinding the fixed port raised `EADDRINUSE`. Added bounded socket
  waits, worker joins and repeated-port regression checks. Native/Python transfer
  bytes now match for both synthetic input and the actual source-built player.
- Five route tests logged failure to write `host_sdmc/3ds/vn3ds/reading.cfg` because
  the fixture did not create that directory or pass a private SD root. Added the
  isolated SD layout. All 21 route labels then reached their expected endings.
- Transcript route tests rendered every software frame unnecessarily. Running
  them with the existing `--no-draw` host option keeps script/state assertions
  while making the suite practical in CI. Existing rendering tests still run.
- ELF debug files originally recorded the extracted SDK's absolute path.
  Normalized SDK paths in addition to source paths; all three artifact types now
  match the canonical CI output.

- GitHub Ubuntu's FFmpeg 6.1.1 produced incorrect colors for 1×1 JPEG assets,
  despite a structurally valid JPEG that both decoders agreed on. The original
  [failed run](https://github.com/Yodaman97/vn3ds-2DS/actions/runs/47499122015)
  recorded source PSNR 1.9 dB versus Pillow's 49.9 dB. Local FFmpeg
  7.1.5 did not reproduce it. Routed images with a one-pixel axis through the
  existing Pillow encoder; regression coverage includes 1×1, 1×17 and 17×1.
- CLI delivery tests expected old SD/Wi-Fi quality defaults. The converter already
  uses balanced quality for both, so reference conversions and assertions were
  corrected. Comparisons still check every game byte while excluding only
  `prune.flag`, computer-only `savemap.json` and receiver-generated `files.crc`.
  They also explicitly reject delivery of the computer-only save map.

## Outstanding issues and limits

- The fresh source-built player still needs original-2DS hardware acceptance.
  Only the retained v0.3.1 binary patch has user-confirmed hardware stability.
- The original allocation failure's root cause and worst-case GC frame latency
  remain unconfirmed. Passing desktop tests is not a performance measurement on
  an original 2DS, nor proof that all games are compatible.
- Existing host compiler warnings, primarily bounded-string truncation warnings,
  remain outside this foundation. No 3DS compiler warnings were observed in the
  build log. Broader crash diagnostics belong to v0.3.3.
- Upstream installers and Mac UI bundles are not fork-aware. Explicit engine
  delivery can still replace the player. Use the supplied SD build, the fork's
  engine, or `--no-engine` for game-only transfers. Existing standalone game apps
  must be re-exported if they should embed the new player.
- Browser/relay integration remains disabled in upstream's main runner; the
  player does not initiate that relay connection. Browser end-to-end checks were
  not run. No macOS/Windows installer or CIA build was validated in this session.
- No release tag was created and no stable release was published. This is a test
  build. An independent updater, rollback, new screen support, CIA packaging,
  catalog and other later milestones are deliberately deferred.

## Commits and artifacts

- `edabe4bbd1ada42339e9e4ffefd0465e78b17196`: establish the foundation, pinned CI,
  build wrapper, updater safeguard, regressions, roadmap and instructions.
- `32b5159ef1d52f26256ceb9c18cbcad236a8e6df`: normalize SDK debug paths and repair
  Linux regression fixtures, including netloader cleanup and route SD setup.

- `693f61392fdcfafaf4f0743ccdb1add900c4c2b6`: fix tiny JPEG encoding across
  FFmpeg versions and align CLI delivery regressions with existing behavior.

The supplied test ZIP contains the SD-ready `3ds/vn3ds.3dsx`, debugging symbols,
metadata, checksums, build provenance, installation instructions, validation logs
and notices. Its `build-info.txt` comes from the canonical GitHub container build
at `693f613`, with a clean working tree. The supplied raw player is identical to
that build, at 1,676,216 bytes.
Copy the player to the SD card, retain the existing `3ds/vn3ds/` games/saves folder,
and launch through Homebrew Launcher. See `BUILD_2DS.md` for the alternate player
location and the hardware acceptance checklist.
