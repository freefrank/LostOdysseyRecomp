# Built-in cheats and LT speed control

> **Topic reference.** The implementation and measurements below retain their stated version and scope. Recheck current delivery and acceptance in [STATUS](../STATUS.md) and [ROADMAP](../ROADMAP.md).

This note began with the source implementation for issue #25 on 2026-09-24 and
now covers the later Hold/Toggle speed mode. It does not claim whole-game
acceptance. Enter **F1 / LB+RB → Cheats**; LB/RB switches the three main tabs.
On the Cheats page, select the first row and use Left/Right to change category.
A/Enter opens paged selectors; Left/Right skips six entries. B/Esc backs out of
a selector or confirmation before closing F1.

## Controls and supported actions

- Quick tools: independent fast-forward switch, Hold/Toggle speed mode, 2/3/4/6/8×
  rate, memory-edit permission, +100,000 gold, set gold to 9,999,999, heal the
  current party. Speed mode defaults to Hold each process. Select **Speed mode**
  and press Left/Right or A/Enter to change it. Hold accelerates while LT is held;
  Toggle switches acceleration with each new LT press.
- Characters: choose one of nine characters, restore out-of-battle HP/MP,
  set EXP progress to 0–99, learn one catalogued skill or the reviewed subset.
  EXP here is the CT's progress field, not a level or total-XP setter.
- Inventory: individual or batch quantities 1/10/50/99 for 41 listed item and
  119 listed material fields. Reserved gaps are untouched. Sort the in-game
  inventory once to refresh, as directed by the CT.
- Equipment: named selectors for 63 weapon, 236 ring and 107 accessory IDs;
  only existing accessory slots can be changed. Experimental: compatibility
  between an equipment ID and a particular character is not inferred from the
  CT. This edits equipped fields, not ownership/unlock inventory tables.
- Party: assign/swap an existing initialized character, front/back row, and
  an experimental field-character byte. The latter is not an immediate pawn
  replacement; the CT says to keep its override enabled before loading a save.
  This implementation only writes the current data value once and does not
  promise the CT's continuous pre-load override behavior.
- Battle: **Skip battle animation**, Off (default), Press to skip or Always,
  saved at once as `battle_intro_skip` in `settings.ini`. Press to skip shows a
  prompt at the start of a random walking battle; the game's cancel button skips
  the intro. Always skips it with no prompt. Boss, story and scripted battles
  keep their intro. Details: [Battle intro skip](battle-intro-skip.md).
- Battle: **Perfect Ring** saves `perfect_ring` in `settings.ini`: Off (0, default),
  Assisted (1, press RT to start) or Automatic (2, no press needed). Both assistance
  modes use the active ring's score table to time the release. Like other gameplay
  assists, this does not require **Allow memory edits**: it only adjusts the current
  attack's trigger and, if a frame skips the window, its transient ring progress.
  It never edits the score table or saved character data. Regenerate the PPC
  sources after updating to include the new `PerfectRingInput` hook.
- Developer: experimental retail EDIT MENU flag, accessed by LT+RT after
  closing F1. Exit the retail editor before switching the option off. This is
  not the prototype debug menu and does not implement the CT's five native
  instruction patches. Actual editor reachability still needs game validation.

Update, 2026-10-07 (merged to `main`, not yet in a release; latest release
v0.8.44): the fast-forward switch, Speed mode and rate are no longer reset every
process. PR [#269](https://github.com/freefrank/LostOdysseyRecomp/pull/269)
(merged 2026-10-07T03:01:14Z as `35e22a28`; Issue #104 closed) saves them to
`settings.ini` as `fast_forward`, `fast_forward_mode` and `fast_forward_rate` when
they are changed and restores them before the first trigger poll. The defaults
stay off, Hold and 2×, invalid values fall back to them, and the in-memory
turn-off at shutdown is not written. Memory edits and the other cheats are not
saved and still start OFF every process. Checked with `LoSaveAnywhereConfigTest`,
`LoDebugMenuInteractionTest` and `LoDebugOverlayTest`, and on psvita (Proton
D3D12): set on, Toggle, 4× through F1, restart, and the log shows
`debug menu: fast-forward on (toggle, 4x)`; the in-game quit path was not run.
The "defaults to Hold each process" sentence above and the speed part of the next
paragraph describe the earlier behavior.

Both speed and memory edits start OFF every process. Speed does not require
memory-edit permission. Enabling edits and destructive/batch actions require a
confirmation with **Cancel selected by default**. Turning edits off cancels a
pending request and the editor override; it does not undo values already
written or remove them from saved games. Back up saves before using these tools.

A memory action queues at most one request. Close F1 to let the guest game
thread execute it. The status distinguishes Pending, Applied, Invalid and
Cancelled. It never reports a queued write as an executed one.

## CT provenance and schema

Catalog facts come from the supplied `LostOdysseyRecomp_v1.4.CT` by issue author
**dokkoriax**, SHA-256
`f2ec19455cf5f313374874ea1b0611a8fd3ca1b44ae1129375d9c336d7dc2c6e`.
Only names, IDs, types and relative offsets are extracted. No CE Lua or native
AOB patch code runs or ships, and no game images or generated PPC are included.

`tools/cheats/import_ct_catalog.py` verifies that exact input and cross-checks
all nine character layouts. The character stride is `0x37E4`. HP/MP, their
maxima, EXP progress, and item/material quantities are **big-endian float32**;
gold and party IDs are big-endian u32; equipped IDs are big-endian u16;
learned flags are bytes. Learned writes OR `0x80`, retaining other bits.

The converted CT has eleven Mack skill rows at wrong offsets (#755). The importer
corrects exactly those rows from WAZAAAAA's original Xenia table (eeb96f9,
2024-07-15, SHA-256
`50c3f4dbbb5005760a40f2354dcf202d7bfcdaac13ec27c50ca1e4d10e9f7572`) and rejects
any other input; `--reference-table` rechecks every row against that file. All
**172 offsets** then agree across the nine characters. Unknown `N/A`/`?` rows and
other disagreements stay excluded. The table has two entries named Ultimate Hit
(IDs `0x1C` and `0xD4`); both are kept and labelled by ID.
Generate an exclusion/correction report and verify the catalog:

```sh
python tools/cheats/import_ct_catalog.py /path/to/LostOdysseyRecomp_v1.4.CT \
  --output LostOdysseyRecomp/debug/cheat_data.h --check \
  --report out/cheats/excluded-skills.json
```

## Runtime binding and write boundary

UI and window threads publish requests and read by-value snapshots. The existing
`sub_82290B60` engine hook calls `cheats::Tick` on the guest thread. Writes are
planned in full and bounds-checked before any byte is changed. Root/world/level
or availability changes invalidate the pending request. The only accepted field
HUD states are the existing teleport implementation's observed 0 and 10, not a
claim that all game modes have been enumerated. Battle HP is not touched.

The adapter calls the same guest getter as the CT's Gold reader:
`GEngine = BE32(0x83315FB4)` → `BE32(GEngine)` vtable → function at `+0x160`
→ returned PlayData. Gold is `PlayData+0x4C`, so CT `LO_BASE = PlayData+8`.
The caller's complete PPC register context is saved/restored around the guest
call. Vtable bytes must lie in the loaded XEX image; the function address must
lie in the generated guest-code range. The complete returned data span must
belong to a live allocation. Unique valid party IDs, initialized party members,
and coherent typed HP/MP/EXP/inventory fields are checked before enabling edits.
A failed check disables editing; no heap/AOB scan or unchecked fallback is used.

### Static binding evidence

The published v0.6.15 Windows CI artifact `10828374206` from release run
`36044604844`, source `6eef30d257f2e14ce30a546217574a0dc74fad69`, was downloaded
and inspected without execution. Its `LostOdysseyRecomp.exe` is 97,367,552 bytes,
SHA-256 `cc092b18ef6361e49f1bf20d4ea9f4208ee21ab91e25522f1b15e99f0537213b`.
The CT's complete Gold AOB has exactly one match at file offset `0x65D930`
(native VA `0x14065E530`). The preceding instructions at `0x14065E464` load
GEngine through guest `0x83315FB4`, obtain its virtual function at `+0x160`,
call through the guest function table, and preserve the returned pointer for
the Gold load at `+0x4C`. This replaces the earlier **unverified** idea of
reading PlayData through BattleCore+0x20. The implementation does not scan or
patch the executable at runtime. Static call-path verification is not a live
save/load or whole-game acceptance test.

The experimental editor uses guest byte `0x831EAD88`. It remembers/restores the
old byte only while the current byte still equals its override; it does not
clobber a newer game-authored value when switched off. Context changes discard
the request. Per-tick flag writes are not asserted equivalent to patching every
native reader; keep this feature experimental pending actual EDIT MENU tests.

## Speed implementation and limits

One continuous, piecewise-scaled clock feeds the existing shared path used by
`mftb` and `KeTimeStampBundle`. Changing rates never multiplies the accumulated
epoch or jumps backwards. Render pacing, host UI deadlines and I/O waits keep
unscaled time; `GetActiveGameTimeMs` remains the pause-aware host helper.

The existing SDL window thread samples already-open controllers. LT has
press/release hysteresis. In Hold mode, releasing LT returns to 1×. In Toggle
mode, each new LT press switches acceleration on or off; releasing LT alone does
not stop it. LT+RT does not boost or switch the toggle; RT temporarily suppresses
an active boost. Enabling speed, changing mode, unplugging, losing focus,
minimizing, opening F1/settings, pausing or shutdown stops acceleration. After
these stops, LT must be released before another press can boost. Requesting the
retail editor suspends speed. A 250 ms input lease also returns the clock to 1×
if event pumping stalls. No additional thread is created and no guest
trigger/button state is consumed or modified.

The multiplier controls **guest time**, not guaranteed measured gameplay speed
in every subsystem. Existing engine clamps, performance and media can limit it.
Audio is **not time-stretched**. High multipliers, voice/FMVs, event timing,
combat and save/reload behavior require real-game checks. Do not describe this
as a verified pitch-preserving or whole-game synchronized fast-forward system.

## Verification

The standalone cheat fixtures (`tools/tests/cheats`: core, UI and runtime adapter) were removed from the tree in the 2026-10 test pruning; recover them from git history if needed. They did not require copyrighted inputs or GPU SDKs. Recorded results:

Locally executed in Linux with Clang ASan/UBSan and GCC: 3,982 core/clock checks,
5,435 UI checks including 5,000 navigation steps, and 61 checks compiling the
actual runtime adapter against synthetic SDL/allocator services. The UI fixture
produces 14 category/picker/confirmation images. Local visual checks used the
unchanged production rasterizer with a **temporary local glyph fixture**, not
the production Unifont payload; no font replacement is committed. The existing
overlay-controller extraction fixture also passed after adding the new header
dependency. This is not a full runtime build, physical controller test, real
Windows/Linux gameplay test or real save/load acceptance of the PlayData binding.

For the Hold/Toggle change, the Windows MSVC standalone `cheats_core` and
`cheats_ui` fixtures passed. Their synthetic English and Chinese UI images were
visually checked. This does not establish in-game controller behavior or
cross-platform acceptance.

For the initial Cheats tab, GitHub Actions
[run `36064213269`](https://github.com/freefrank/LostOdysseyRecomp/actions/runs/36064213269)
passed Windows and Linux offline fixture jobs on 2026-09-24, using the
repository's headers and font data. That run predates the Hold/Toggle change
and does not validate it.

For in-game acceptance, verify root binding on an isolated save, an individual
item and character edit, a batch operation, scene/load cancellation, LT
Hold/Toggle at 2×/higher rates, stop/re-arm on menu/focus/hotplug, and
voice/cutscene behavior. Verify the experimental retail editor and equipment
separately. [Issue #25](https://github.com/freefrank/LostOdysseyRecomp/issues/25)
was closed on 2026-09-24 after the initial implementation; that closure does
not establish in-game acceptance of this later speed-mode change.
