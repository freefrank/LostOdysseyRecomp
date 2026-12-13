# 场景小地图上的宝物标记

[English](treasure-markers.md)

**F1 → Cheats → Battle/Field → Treasure markers（宝物标记）**会在游戏的 **Navigation**
小地图上标出已加载区域内所有未拾取的宝物。默认关闭；保存为 `settings.ini` 中的
`treasure_markers`。代码：`LostOdysseyRecomp/debug/treasure_markers.cpp`。

| 标记 | 含义 |
| :--- | :--- |
| 橙色菱形 | 物品 |
| 黄色菱形 | 金钱 |
| 紫色圆圈 | Magic-Powered Locator 当前显示的宝物 |
| 三角形（任意颜色） | 比玩家高或低 220 单位以上 |

游戏尚未开放的宝物不显示：被锁定的拾取点（例如任务物品）、尚未出现的宝箱，以及玩家还没有
得到提示的 Locator 宝物。游戏开放后，标记就会出现。

## 实现方式

标记由游戏自己的小地图绘制过程绘制（在 `sub_8230B670` 上挂钩，在玩家图标之前），使用小地图
的世界→面板矩阵（`manager+464`）和原生 Canvas 三角形（`sub_8230A7D0`）。宝物列表在引擎
tick 中每 250 ms 重建一次。

| 类 | 字段 | 偏移 | 用途 |
| :--- | :--- | :--- | :--- |
| `fiItem` | `m_ItemName` | `+0x208` | 金钱（名称以 `宝：お金` 开头） |
| `fiItem` | `m_State` | `+0x258` | 拾取前为 0 |
| `fiItem` | `m_GlobalTBoxID` | `+0x2B8` | 存档 ID；−1 = 不显示 |
| `fgGimmickTouchPoint` | `m_IsLock`（`0x80000000`） | `+0x204` | 锁定的拾取点（16 单位以内的物品） |
| `fgGimmickTreasureBox` | `m_IsLock`（`0x80000000`）、`mp_Item` | `+0x218`、`+0x24C` | 锁定的宝箱及其物品 |
| `Actor` | `bHidden`（`0x40000000`） | `+0x70` | 尚未出现的宝箱 |
| `fgGimmickDowsing` | `mp_Item`、`m_State` | `+0x234`、`+0x238` | Locator 宝物；状态 1–3 = 显示 |

如果物品在存档的已打开宝物数组中对应的位已设置，也视为已打开：`PlayData+0x303F8` 处的
大端 u32 字，字 `id / 32` 的第 `id % 32` 位，`id` = `m_GlobalTBoxID`。

## 验证

Windows，美版/欧版，第 1 张和第 2 张光盘：标记与小地图对齐并随之滚动，包括旋转的地图；
宝物被拿走后标记消失；尚未开放的宝物不显示；得到提示后 Locator 宝物会显示。
`LoDebugMenuInteractionTest`、`LoDebugOverlayTest` 和 `LoSaveAnywhereConfigTest` 通过。
其他平台未测试。
