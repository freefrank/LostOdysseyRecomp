# Treasure markers on the field minimap

[简体中文](treasure-markers.zh-CN.md)

**F1 → Cheats → Battle/Field → Treasure markers** marks every unopened treasure of
the loaded areas on the game's **Navigation** minimap. Off by default; saved as
`treasure_markers` in `settings.ini`. Code: `LostOdysseyRecomp/debug/treasure_markers.cpp`.

| Marker | Meaning |
| :--- | :--- |
| Orange diamond | Item |
| Yellow diamond | Money |
| Purple circle | Treasure the Magic-Powered Locator currently shows |
| Triangle (any colour) | More than 220 units above or below the player |

Treasures the game doesn't offer yet are not shown: locked pickups (such as
quest items), chests that haven't appeared yet, and Locator treasures whose hint
the player doesn't have. Their markers appear once the game makes them available.

## How it works

The markers are drawn by the game's own minimap pass (hook on `sub_8230B670`,
before the player icon), with the minimap's world→panel matrix (`manager+464`)
and native Canvas triangles (`sub_8230A7D0`). The treasure list is rebuilt
every 250 ms on the engine tick.

| Class | Field | Offset | Use |
| :--- | :--- | :--- | :--- |
| `fiItem` | `m_ItemName` | `+0x208` | money (name starts with `宝：お金`) |
| `fiItem` | `m_State` | `+0x258` | 0 until picked up |
| `fiItem` | `m_GlobalTBoxID` | `+0x2B8` | save ID; −1 = not shown |
| `fgGimmickTouchPoint` | `m_IsLock` (`0x80000000`) | `+0x204` | locked pickup (item within 16 units) |
| `fgGimmickTreasureBox` | `m_IsLock` (`0x80000000`), `mp_Item` | `+0x218`, `+0x24C` | locked chest and its item |
| `Actor` | `bHidden` (`0x40000000`) | `+0x70` | chest not shown yet |
| `fgGimmickDowsing` | `mp_Item`, `m_State` | `+0x234`, `+0x238` | Locator treasure; states 1–3 = shown |

An item also counts as opened when its bit is set in the save's opened-treasure
array: big-endian u32 words at `PlayData+0x303F8`, bit `id % 32` of word
`id / 32`, `id` = `m_GlobalTBoxID`.

## Verification

Windows, USA/Europe edition, disc 1 and disc 2: markers line up and scroll with
the minimap, including rotated maps; they disappear when a treasure is taken;
unavailable treasures stay hidden; Locator treasures appear once their hint is
known. `LoDebugMenuInteractionTest`, `LoDebugOverlayTest` and
`LoSaveAnywhereConfigTest` pass. Other platforms are not tested.
