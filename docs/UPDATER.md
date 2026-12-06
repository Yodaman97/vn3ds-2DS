# VN3DS-2DS independent updater

Implemented in v0.3.3. Open **Updates** in the library, or press SELECT there.
The screen shows installed/available versions, release notes (L/R pages), progress,
automatic-check preference and channel. Automatic checks default **off** and the
channel defaults to **stable**. Checks never install anything. Installation and
previous-version recovery each require a second explicit confirmation.

Development builds require selecting Development and manually installing. No
untested builds are published to the stable channel. An absent channel manifest
reports that no update is published; offline play remains available. The old
upstream `update.cfg` is ignored. Only the new `fork-update.cfg` stores preferences.
No arbitrary update URL is accepted by production builds.

## Trust and publication

The only manifest URLs are:

- `https://github.com/Yodaman97/vn3ds-2DS/releases/download/updates-stable/update.txt`
- `https://github.com/Yodaman97/vn3ds-2DS/releases/download/updates-development/update.txt`

The strict text manifest identifies the fork, channel, version, size, SHA-256,
hardware-acceptance flag and release notes. The binary URL is derived from the
validated version, under this fork's releases; manifests cannot supply URLs or
paths. Only `github.com`, `release-assets.githubusercontent.com` and
`objects.githubusercontent.com` HTTPS redirects are accepted. TLS certificate
chains and hostnames must verify. The 3DS build embeds the reviewed Mozilla CA
bundle; expired/untrusted certificates fail closed. The console clock must be
correct. HTTP, custom hosts, credentials in URLs and non-443 ports are rejected.
The host test-only loopback/CA overrides are excluded from production builds.

The checksum is delivered over authenticated HTTPS in the manifest. This is not
an independent signing-key system: compromise of the fork's release-publishing
account remains a trust risk. The player also validates 3DSX bounds and a fork
identity marker, rejecting a stock upstream executable. Versions are bounded to
the authorized roadmap, v0.3.3 through v0.4.0; future authorization requires a
source change. Save and game formats are not changed by updating the player.

After automated acceptance, prepare (but do not automatically publish) assets:

```sh
python tools/build/make_update_manifest.py build/artifacts/vn3ds.3dsx \
  --version v0.3.3-test --channel development --notes release-notes.txt \
  --output update.txt
```

Upload the executable as `vn3ds-2DS-v0.3.3-test.3dsx` on the `v0.3.3-test`
prerelease only when development distribution is intended. Upload `update.txt`
to the separate `updates-development` channel release only after that binary is
available. Stable publication additionally requires user-confirmed hardware
acceptance, a version without `-test`, and `--hardware-verified`. No channel
release is created by CI or by this development pass. CI remains read-only.

## Installation and recovery

Downloads stream into `<launched-player>.download` beside the executable. Free SD
space is checked first, writes are bounded, and the complete size, SHA-256 and
3DSX identity are verified before touching the current file. A flushed journal
records both hashes. The current player is renamed to
`<launched-player>.previous.3dsx`, then the staged file takes its original name.
The backup is retained. A failed second rename attempts to restore it immediately.
An interrupted download is discarded and retried from the beginning, preventing
accidental combination of bytes from different releases.

Recovery verifies the backup against the journal before replacing anything. If
power loss leaves the usual player missing, launch its `.previous.3dsx` backup
from Homebrew Launcher. It restores the original path, then asks for a restart.
If the card or journal itself is damaged, retain all files and restore the backup
manually on a computer. No software can promise power-loss atomicity of the SD
card controller or filesystem. Games, saves and their settings are never moved.

Installation is only allowed in the library update screen with no loaded game
or active receiver session. New receiver connections are paused during update
operations. Standalone game apps, CIA launches, and network-loaded executables
without an SD launch path cannot self-install. Existing standalone apps require
re-exporting with a new player. Upstream installers remain separate programs and
can overwrite the fork when explicitly asked to send their executable.

## Loader review and remaining device checks

Luma3DS's `sysmodules/loader/source/hbldr.c`, `hbldrLoadProcess`, opens the 3DSX,
builds a code set in memory, and calls `IFile_Close` before `svcCreateProcess`.
This supports replacing the disk file while the already-loaded process runs.
The updater deliberately asks for a Homebrew Launcher restart; it does not assume
an in-place process reload or attempt a CIA install.

Sources reviewed: https://github.com/LumaTeam/Luma3DS/blob/master/sysmodules/loader/source/hbldr.c
and https://curl.se/libcurl/c/CURLOPT_CAINFO_BLOB.html . The pinned SDK contains
libcurl 8.4.0 with mbedTLS 2.28.8. Source inspection and successful linking do not
replace physical tests of TLS, SD rename/flush behavior and launcher recovery.
DNS resolution is provided by the platform; its cancellation behavior also needs
device verification. Comprehensive hardware testing remains scheduled for v0.3.6.
