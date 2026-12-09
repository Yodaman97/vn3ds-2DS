# VN3DS-2DS v0.3.4 development report

Local acceptance passed. Final CI and artifact verification remain pending.
The v0.3.3 gate passed before these changes began, with push run 47592268773 and
PR run 47592272789. PR #2 merged as 5a18db7150717e199365bffa92c370eaa0d529e8.

## Rollback implementation

B restores the previous captured interaction, including VM execution position,
call stack, variables and owned strings, dialogue, choices, scene sprites and
camera transforms. Normal progression and alternate choices can resume from the
restored state. Held B waits 450 ms, then repeats at 150 ms intervals. Existing
history controls remain available and abandoned future history entries are pruned.

Snapshots copy resource identifiers and transforms, never textures or decoded
sound. History is capped at 32 states and 256 KiB charged memory, with a 64 KiB
per-state limit. The 256 KiB cap reserves 2 KiB for bookkeeping and stack
scratch, leaving 254 KiB for charged history allocations. Each allocation is charged an additional 32 bytes for allocator
metadata/alignment. Oldest states are released to meet either cap. Restoring
transfers ownership of the saved VM variables and strings without allocating a
second copy. Failed capture clears history and leaves current gameplay intact.

A separate CRC-bound `rollback.policy` file enables supported conversions without
changing game.bin solely for policy metadata. Existing saves still use format 2.
Older conversions remain playable, but rollback is disabled until reconverted:
the old converter discarded restriction calls, so their original intent cannot
be recovered from old bytecode. Re-conversion that changes bytecode still changes
the game CRC, as before; retain old game folders and saves in that case.

## Deliberate compatibility limits

- Compiled Python expressions, scalar variables and VM-backed collections are
  captured as actual VM state. Arbitrary live PocketPy screen objects, closures,
  external side effects and screen-local state are not serialized. Once Python
  screens run, rollback is unavailable for that loaded interpreter.
- `renpy.block_rollback()` creates a barrier. `renpy.fix_rollback()` is treated as
  a conservative barrier rather than allowing a read-only walk through choices.
  Suspension and disabling rollback clear history; suspended ranges cannot be
  crossed. These semantics are narrower than full Ren'Py compatibility.
- Music and active single-channel sounds restore by resource and loop state,
  restarting playback rather than seeking to an exact sample. Queued audio and
  movie state are not claimed as restorable.
- Native minigame entry clears history. Save loading, new games, game unloading
  and title transitions clear stale history. Persistent achievements and external
  effects are not undone.
- Script random generation has explicit VM state so replay after rollback can
  reproduce a random result. Disk saves retain their existing format and do not
  add random or rollback-history data.

## Validation

The whole-engine fixture passes basic/multiple rollback, speaker and scene/sprite
restoration, string/collection variables, nested calls, alternate choices, random
replay, save/load interactions, block/fix/suspend/disabled restrictions, held-button
behavior, exhaustion and bounded history. All six snapshot allocation failure
points preserve live gameplay. Oversized states, queued audio and active Python
screens safely refuse rollback. Missing, mismatched, malformed and disabled
policies continue gameplay without rollback; define and init-Python configuration
are checked. Music resource/loop restoration is checked; exact audio seeking is
not implemented.

The expanded fixture passes ASan/UBSan locally with leak detection disabled due
to the executor's ptrace restriction. CI enables leak detection. The complete
engine/converter regression suite passed. An unchanged stability fixture converts
to byte-identical game.bin compared with v0.3.3, and its existing slot-1 save loads
and continues successfully. Two initial clean 3DS builds match.

The host fixture retains 23 states at 253,736 charged bytes before eviction, below
the 260,096-byte history allocation cap plus 2 KiB bookkeeping reserve. It repeats
100 backward/forward cycles without state drift. These are host measurements,
not device peak memory or frame-time measurements.

Remaining acceptance: route/delivery regressions,
final clean-source reproducibility, GitHub Actions, downloadable checkpoint and
final hashes. Physical hardware testing remains deferred to v0.3.6.
