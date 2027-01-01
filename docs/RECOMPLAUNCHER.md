# RecompLauncher integration

Portable Windows ZIPs built from this source include [`recomplauncher.json`](../recomplauncher.json) beside
`LostOdysseyRecomp.exe`. Linux launcher `.tar.gz` bundles contain the AppImage and a generated Linux
profile beside it. RecompLauncher reads these profiles in preference to its catalog or boot profile.
It provides a setup step for your discs and DLC, graphics settings, and buttons for saves, mods
and logs.

## Set up and play

1. Install the Windows ZIP or Linux launcher `.tar.gz` through RecompLauncher. For Linux package
   selection and local-build testing, see [Linux](#linux).
2. The setup screen asks for each disc on its own: Disc 1 to Disc 4. Each one is one file: a disc
   image (`.iso`) or a Games on Demand header file, with its `.data` folder beside it. Use one
   edition for all four. Up to three DLC packages are optional, one Marketplace package file each.
   Extracted folders still import through the in-game importer.
3. The launcher checks that each pick is Lost Odyssey (title ID `4D5307FA`), then runs our
   importer without opening another window. The importer tells the discs apart, checks the
   edition, then imports to `game/disc1` through `game/disc4` and `game/dlc`. `game-path.txt`
   remembers that installation.
4. Change graphics options on the game's page and press Play. The game still prepares shaders
   during its normal startup. The in-game importer remains available for additional content.
   The game does not update itself when RecompLauncher runs it; the launcher brings new releases.

Do not pick files inside the destination `game/` folder. The importer must be able to read the
picked files for the duration of setup. RecompLauncher runs setup again after each new release.
A game that is already built returns at once, and one that needs building again rebuilds from
the `game/` folder the last setup kept (the profile's `keeps_copy`), so the discs can be moved or
deleted once the game is set up. Picking other discs imports them again. On Windows it may need
substantial extra free space while replacing existing content; old selected slots remain until
publication and game-path persistence succeed. Saves and graphics preferences remain in place.

The profile uses input options first shipped with RecompLauncher's named inputs
([elripalda/RecompLauncher#429](https://github.com/elripalda/RecompLauncher/pull/429)). Older
launchers can't read it: use a launcher release with that change.

## Graphics settings

The profile exposes the game's persisted graphics controls: backend, window mode, common output
sizes, aspect ratio, internal resolution, shadows, anti-aliasing/upscaling, provider quality,
DLSS model and optional neural-rendering tuning, FSR sharpness, frame generation, ambient
occlusion, anisotropic filtering, frame rate, loading transitions, display synchronization,
performance overlay, spatial scaling, depth of field, bloom, motion blur, scene fades, culling,
RGB range, black level, gamma and HDR preferences.

- Anti-aliasing and upscaling share a row, like the in-game menu. Selecting ordinary AA also
  disables upscaling; temporal providers retain the ordinary AA fallback.
- Off and On clear `variable_refresh_rate` as well as setting `vsync`. Adaptive synchronization
  enables `variable_refresh_rate` and retains the ordinary V-Sync preference, like the game.
- FSR and XeSS frame generation are fixed at 2×. DLSS offers requested multipliers 2×–6×,
  subject to hardware and driver support. Choosing an enabled provider selects fixed mode;
  the game normalizes FSR/XeSS to 2× while retaining the requested DLSS multiplier.
- XeSS requires DirectX 12. Select that backend first. DLSS needs compatible NVIDIA hardware;
  neural rendering additionally needs the player's `nvngx_dlssnr.dll`, which is not bundled.
  The profile cannot query hardware capabilities, so a visible choice does not promise support.
- DLSS, FSR and XeSS have separate quality rows, enabled only for the selected provider.
  FSR and XeSS share the persisted `fsr_quality` value. Tuning rows also use `when` conditions;
  the game remains responsible for capability checks, fallback and value normalization.
- GPU/display enumeration, display-specific modes, graphics presets and interactive calibration
  stay in the game. Numeric launcher choices cover common values; use the game for finer tuning.
  Values outside those choices cannot be represented exactly by the launcher's dropdowns.

The launcher edits `settings.ini` before starting the game. The game's settings readers accept
both `key=value` and `key = value`, including CRLF files. Numeric values are persisted IDs from
[`settings/config.h`](../LostOdysseyRecomp/settings/config.h), not translated labels. Keep the
profile synchronized with [`settings/config.cpp`](../LostOdysseyRecomp/settings/config.cpp).

## Achievements

The launcher starts the game with `RL_SESSION`, the name of a local pipe (Windows) or socket
(Linux). [`achievements/launcher_client.cpp`](../LostOdysseyRecomp/achievements/launcher_client.cpp)
connects to it and speaks the [Recomp Achievements channel](https://github.com/elripalda/RecompAchievements/blob/main/docs/SPEC.md):

- `hello`, then `native_list` with the 36 achievements in English from the player's own copy, since the
  launcher cannot read the encrypted XEX.
- The ones already in `profile/achievements.ini`, marked `earlier`. The launcher keeps those as Casual.
- `native` for each achievement the game awards, also one earned in an earlier session.
- `save_loaded` when a save is loaded (not when the slots are listed or written), and `casual` once a
  debug-menu cheat takes effect: inventory and character edits, EXP ×2, encounter changes, saving
  anywhere, forced victory, teleport and map jump. Fast-forward does not count as one.

While the launcher shows the unlocks itself (`quiet`), the game's own notification stays hidden.
Without `RL_SESSION` none of this runs. The project's C library is not linked: it needs the rcheevos
sources for memory rules, which this game has no use for. `LoLauncherClientTest` checks the lines sent.

## Headless setup command

```text
LostOdysseyRecomp.exe --prepare-content "--disc1=D:\Discs\Disc 1.iso" "--disc2=D:\Discs\Disc 2.iso" "--dlc1=D:\DLC\package" "--destination=D:\Lost Odyssey\game"
```

`--disc1` to `--disc4` and `--dlc1` to `--dlc3` each take one file, once. The profile passes
each flag and its path as one argument, so the launcher leaves out the whole argument for a
disc or DLC the player didn't pick. The importer still tells the discs apart itself, so a disc
in another disc's slot imports to the right place. `--source <path>` (repeatable, any file or
folder) still works, and every flag can be written as `--flag <path>` or `--flag=<path>`.
Paths are decoded as UTF-8 after the Windows command line is read
as Unicode. The command runs before logs, updates, mods, windows or renderer initialization.
It uses the same scanner and transactional importer as the game, and commits `game-path.txt`
only after content publication. A failure to persist that path rolls the selected content back.
It does not download or compile shaders, change graphics preferences, or start the game.

The command holds the destination's `.import.lock` from start to finish. Once a setup has
finished, it writes `.lo-build-version` in the destination: the build version (a constant in
[`prepare_content.cpp`](../LostOdysseyRecomp/install/prepare_content.cpp), bumped when what setup
makes changes) and the size, time and path of each picked file. It removes that file before
writing anything, and any other import into the folder removes it too. When it matches this
build and the same files, the command keeps `game-path.txt`, prints `progress 1 Already built`
and exits with 0. Without any disc or DLC (`--prepare-content --destination=<game-folder>`, as
the launcher runs it when the player no longer has the discs), it builds again from the
destination's own `disc1`, or fails with exit code 1 and a last line asking for the discs.

Progress is written and flushed to stdout as `progress 0.4 Importing Disc 2`.
Failures go to stderr. Exit codes are 0 for success, 1 for an import failure, 2 for malformed
arguments and 3 for cooperative cancellation (SIGINT/SIGTERM). The launcher sets no time limit,
but stops a setup that prints nothing for an hour. The command is available on desktop builds; profiles are packaged for Windows and Linux.

A launcher that forcibly terminates the process cannot run its rollback handlers. Keep the
source files and any `.import-staging-*` folders after an interrupted publication; do not delete
staging folders blindly because they may contain old slots. The existing importer lock prevents
simultaneous import operations.

## Verification and save backups

The launcher developer checker calls this level 3 because it has a real `prepare` step.
**That does not mean the discs get a verified-dump badge.** The profile lists no `dumps`, so the
launcher only checks each pick's title ID (`4D5307FA`) and never reads a whole disc; it can't
tell Disc 2 from Disc 3, or one edition from the other. The importer checks supported XEX identities and edition
compatibility and the content needed to import the game. This validation is sufficient for the
supported setup flow. The clean-dump badge is optional and belongs to the launcher; this
integration adds no whole-disc integrity certification to the game.

Older launcher builds filtered out `.bin` files, including `save/userNN/save.bin`, even from an
explicit save folder. Backups could contain only thumbnails and still show "Same as This PC".
Upstream [12d9a30](https://github.com/elripalda/RecompLauncher/commit/12d9a30fb25e52fda62c7d4f24102f09e0694eb3)
removed that exclusion. Use a launcher build containing the fix, make a fresh backup, and check
that it contains the actual `save.bin` files. Old thumbnail-only backups cannot recover progress.
Keep a manual copy of the full save folder until backup and restoration have been tested.

Windows and Linux profiles use different save-root templates. The current launcher restores to
the templates recorded in the backup, rather than remapping them to the destination profile.
Do not assume a Windows cloud backup automatically lands in Linux's XDG save folder, or vice
versa. Cross-platform transfers may need a manual copy of the slot folders to the target save
directory; keep the originals until the game loads them successfully.

## Platforms and packaging

`tools/package_release.py` copies the Windows profile beside
the executable and includes its checksum in `manifest.json`. It does not ship `settings.ini`.
Existing settings are preserved when a release is installed over the game's folder.

### Linux

`tools/package_appimage.py` produces the usual standalone AppImage and a
`LostOdysseyRecomp-linux-x64-<version>.tar.gz` bundle containing the same image, renamed to the
stable `LostOdysseyRecomp.AppImage`, plus `recomplauncher.json`. The profile is generated from the
shared Windows settings by `tools/recomplauncher_linux.py`; no second list of graphics values is
maintained. Vulkan DLSS and FSR upscaling remain available. DirectX, XeSS, neural-rendering and
frame-generation controls are omitted because the Linux release does not build those paths.

The same profile is also at the root of the AppImage, as `/recomplauncher.json`. RecompLauncher
reads it from the image, unpacks the AppImage into the game's folder and starts its `AppRun`, so
the standalone AppImage and the `.tar.gz` bundle both carry the Linux profile. For local testing,
extract the AppImage (`--appimage-extract`) and use Developer tools → Add a build on that folder.

RecompLauncher runs the unpacked AppImage from the game's folder and passes `RECOMPLAUNCHER_DATA`
(`{data}`). Given it, the game keeps everything it writes there, portable: `{data}/settings.ini`,
`{data}/save`, `{data}/mods`, `{data}/profile`, shaders, caches and `game-path.txt`. The profile
names those paths (Linux mod loading remains experimental), and launcher sessions set `LO_LOG_DIR` to `{data}/logs` so the Logs action and
crash-log collection have the same location. Earlier builds wrote these files beside the program,
in `{install}/usr/bin`. On start, the game copies `save`, `profile` and `settings.ini` from there
when the data folder has none of its own, and leaves the originals in place. Mods are not copied:
move them from `{install}/usr/bin/mods` to `{data}/mods`. Without `RECOMPLAUNCHER_DATA` (the AppImage started
directly, the Flatpak, the XDG layout) nothing changes. User-provided `LO_SAVE_DIR` or `LO_LOG_FILE`
overrides require corresponding launcher path adjustments.

Setup imports to `{install}/game`, the profile's `folders.game`, and writes `game-path.txt` to `{data}`.
Neither imported content nor user settings are shipped in the bundle. Flatpak, macOS and Android
packages do not ship a launcher profile. Flatpak integration requires separate sandbox/path work.

## Validation

- Run `tools/tests/package_release_test.py` to check ZIP placement and the manifest checksum.
- Run `tools/tests/package_appimage_test.py` to check the Linux bundle's image bytes, executable
  permissions, loose profile and XDG paths. These are synthetic packaging checks.
- On Linux, run `tools/tests/recomplauncher_config_test.py --out out/launcher-config` to compile
  production settings bodies and round-trip every Windows and Linux choice, including spaced INI lines.
- Build `LoImportGameTest` and run `--prepare-content-test` for synthetic headless-import tests,
  or `--prepare-build-version-test` for the build version and rebuilds without the discs alone.
- In RecompLauncher, enable **Settings → Developers → Developer tools**, add the extracted build,
  and use **Check again** on its Developer tab. Each input checks the title ID only; our
  preparation command tells the discs apart and performs the authoritative scan.
- Test a fresh installation and a previously configured game through the launcher on each platform,
  including save backup/restore. Fixture results do not establish an end-to-end Linux game session.

Upstream contract: [developer guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)
and [schema](https://recomplauncher.com/schema/recomplauncher.json).
