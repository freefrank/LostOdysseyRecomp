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

On the world map, the sea-floor treasures are marked with orange diamonds on the
Navigation panel and on the full-screen map (Select), while sailing the diving ship
or the White Boa. On the first ship, which can't dive, they are not shown.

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

## World map

The world map has no item actors. Its treasure spots come from the map's point
table: `*0x832C34F0` → `+0x1C` → u32 count, then 0x70-byte records from `+0x10`
(`+0x10` x, `+0x14` y, `+0x4C` ID, `+0x50` effect name). Treasures are the records
with effect `xw_ptc_treasure_bubble_n01`; a taken one sets opened bit `ID + 13200`.
They are listed only while the controller's `ViewTarget` (`+0x334`) is a
`wmShip` whose `m_ID` (`+0x2B4`) is not 0: 1 is the diving ship, 2 the White Boa,
0 the first ship, which can't dive. The markers are drawn after the
Navigation widget (hook on `sub_82373CF8`) over its most visible map image item
(panel rect `+0x44`, texture window `+0x54`; texture coordinates
u = 1.5 + y / 210000, v = 1.5 − x / 210000).

## Verification

Windows, USA/Europe edition, discs 1 to 4: markers line up and scroll with
the minimap, including rotated maps; they disappear when a treasure is taken;
unavailable treasures stay hidden; Locator treasures appear once their hint is
known. `LoDebugMenuInteractionTest`, `LoDebugOverlayTest` and
`LoSaveAnywhereConfigTest` pass. World map: tested on the diving ship,
on the Navigation panel and the full-screen map, including taken treasures and
reloading a save. The White Boa and hiding them on the first ship are not tested. Other
platforms are not tested.
