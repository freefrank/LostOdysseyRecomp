<div align="center">

<img src="assets/lost-odyssey-recomp.png" alt="Lost Odyssey Recomp 标志" width="112">

# Lost Odyssey Recomp

**《失落的奥德赛》Xbox 360 版的原生移植。**

<a href="https://recomplauncher.com/game/lostodysseyrecomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

[![最新版本](https://img.shields.io/github/v/release/freefrank/LostOdysseyRecomp?label=%E6%9C%80%E6%96%B0%E7%89%88%E6%9C%AC)](https://github.com/freefrank/LostOdysseyRecomp/releases/latest)
[![下载量](https://img.shields.io/github/downloads/freefrank/LostOdysseyRecomp/total?label=%E4%B8%8B%E8%BD%BD%E9%87%8F)](https://github.com/freefrank/LostOdysseyRecomp/releases)
[![Star](https://img.shields.io/github/stars/freefrank/LostOdysseyRecomp?style=flat)](https://github.com/freefrank/LostOdysseyRecomp/stargazers)
[![许可证：GPL-3.0](https://img.shields.io/badge/%E8%AE%B8%E5%8F%AF%E8%AF%81-GPL--3.0-blue)](LICENSE)
[![最近提交](https://img.shields.io/github/last-commit/freefrank/LostOdysseyRecomp?label=%E6%9C%80%E8%BF%91%E6%8F%90%E4%BA%A4)](https://github.com/freefrank/LostOdysseyRecomp/commits/main)
[![未关闭的问题](https://img.shields.io/github/issues/freefrank/LostOdysseyRecomp?label=%E9%97%AE%E9%A2%98)](https://github.com/freefrank/LostOdysseyRecomp/issues)
[![Ko-fi 赞助](https://img.shields.io/badge/Ko--fi-%E8%B5%9E%E5%8A%A9-FF5E5B?logo=kofi&logoColor=white)](https://ko-fi.com/dotslash)
[![Discord](https://img.shields.io/badge/Discord-%E5%8A%A0%E5%85%A5-5865F2?logo=discord&logoColor=white)](https://discord.gg/z2yPct6z2w)

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D6)
![Linux x64](https://img.shields.io/badge/Linux-x64-FCC624?logo=linux&logoColor=black)
![macOS arm64](https://img.shields.io/badge/macOS-arm64-000000?logo=apple&logoColor=white)
![Android arm64](https://img.shields.io/badge/Android-arm64-3DDC84?logo=android&logoColor=white)

![Direct3D 12](https://img.shields.io/badge/Direct3D-12-5E5E5E)
![Vulkan](https://img.shields.io/badge/Vulkan-AC162C?logo=vulkan&logoColor=white)
![Metal](https://img.shields.io/badge/Metal-147EFB)

### [下载](https://github.com/freefrank/LostOdysseyRecomp/releases/latest) · [安装指南](docs/INSTALLING.zh-CN.md) · [English](README.md)

[更新日志](CHANGELOG.md) · [反馈问题](https://github.com/freefrank/LostOdysseyRecomp/issues) · [Discord](https://discord.gg/z2yPct6z2w) · [项目看板](https://github.com/users/freefrank/projects/3) · [从源码构建](docs/BUILDING.md)

</div>

## 目录

- [开始游戏](#开始游戏)
- [功能](#功能)
- [操作按键](#操作按键)
- [调试菜单](#调试菜单)
- [文件与目录](#文件与目录)
- [命令行参数](#命令行参数)
- [反馈问题](#反馈问题)
- [实机画面](#实机画面)
- [开发](#开发)
- [赞助者](#赞助者)
- [致谢与游戏数据](#致谢与游戏数据)

## 开始游戏

从[最新发布页](https://github.com/freefrank/LostOdysseyRecomp/releases/latest)下载对应平台的安装包。

| 平台 | 安装包 | 首次启动 |
| :--- | :--- | :--- |
| Windows x64 | `LostOdysseyRecomp-windows-x64-<版本>.zip` | 把整个 ZIP 解压到可写目录，运行 `LostOdysseyRecomp.exe`。需要支持 AVX 的 CPU。 |
| Linux x64 | `LostOdysseyRecomp-linux-x64-<版本>.AppImage` | 用 `chmod +x` 加上执行权限后运行。 |
| Linux x64，RecompLauncher | `LostOdysseyRecomp-linux-x64-<版本>.tar.gz` | 内含 AppImage 与 Linux 启动器配置；请在启动器中选择此包。 |
| Linux x64 | `LostOdysseyRecomp-linux-x64-<版本>.flatpak` | 先安装 Freedesktop 26.08 运行时，再安装这个 bundle（[安装命令](docs/INSTALLING.zh-CN.md#flatpak)）。 |
| macOS arm64 | `LostOdysseyRecomp-macos-arm64-<版本>.dmg` | 把 `LostOdysseyRecomp.app` 拖到“应用程序”。需要 macOS 15 或更高版本的 Apple Silicon Mac。 |
| Android arm64 | `LostOdysseyRecomp-android-arm64-<版本>.apk` | 安装 APK 后先打开一次。需要支持 Vulkan 的 64 位 Android 8.0 及以上设备。 |

Steam Deck 上，两个 Linux 安装包都可通过 **设置 → 系统 → 添加到 Steam** 把游戏及库封面加入 Steam（[操作步骤](docs/INSTALLING.zh-CN.md#steam-deck)）。库封面从你的游戏文件生成，失败时使用随包的备用美术。

1. **导入游戏数据。** 找不到游戏时会打开导入器。选择已提取的游戏文件夹、`default.xex`、ISO 或 GOD 数据。
2. **准备着色器。** 首次启动时游戏会询问是否下载所选渲染器的预编译着色器；选择跳过则在本机编译一次。
3. **追加其他光盘和 DLC：** 设置中的 **System → Import discs & DLC（系统 → 导入光盘与 DLC）**。四张光盘都导入后，游戏会自动换盘。

启动需要 Disc 1。请使用一套受支持的四盘版本（亚洲多语言版或 USA/Europe 版），不要混装不同版本；[安装指南](docs/INSTALLING.zh-CN.md)介绍如何核对。

支持 [RecompLauncher](https://recomplauncher.com/)：用自己的光盘完成设置，无需编辑文件即可调整画质。参见[详情](docs/RECOMPLAUNCHER.md)。

### macOS

应用未经公证，macOS 会拦截首次启动：先尝试打开一次，再到 **系统设置 → 隐私与安全性** 点击 **仍要打开**。更新时用新版替换应用。[详细步骤](docs/INSTALLING.zh-CN.md#macos)。

### Android

- **游戏数据：** 打开应用会建好 `Android/data/io.github.freefrank.lostodyssey/files/game/`。用 USB 把解出的 `disc1`–`disc4` 复制进去，或者用 **Game folder → Import disc images…** 导入光盘镜像。**CTRL → Game folder** 可以改用其他文件夹或 SD 卡。
- **高通设备：** 首次启动前会打开 **GPU driver** 页面，在那里下载 Turnip 驱动。
- **Mali 设备：** 同样会先打开 **GPU driver** 页面，在那里下载推荐的 PanVK 驱动；需要 Mali-G57、G68、G77、G78 或 Mali-G610 及更新的 GPU。
- **操作：** 连接手柄后触摸按键自动隐藏。**CTRL** 可以调整触摸按键的大小、透明度和布局。开启“隐藏所有触控控件”后，呼出系统栏或使用 Android 返回可显示 CTRL 4 秒。
- **副屏：** 在 AYN Thor 等双屏掌机上，副屏显示队伍、地图雷达、背包和触摸按键。**CTRL → 副屏面板**可开关（[详情](docs/DUAL_SCREEN_COMPANION.md)）。
- **更新：** 新 APK 直接覆盖安装，存档保留。
- **存档：** **CTRL → Saves and logs** 可以把存档导出成 ZIP，也能导入来自电脑、Xenia 或 RGH 存档转换器的 ZIP。其中 **Keep saves in the game folder（将存档保存在游戏文件夹中）** 选项可把存档放到 `<游戏文件夹>/save/`，方便与电脑同步；默认关闭，下次启动应用时生效。
- **日志：** **CTRL → Saves and logs → Export logs** 可以把日志导出成 ZIP，用于反馈问题（[详见](docs/INSTALLING.zh-CN.md#android-logs)）。

[详细步骤](docs/INSTALLING.zh-CN.md#android)。

### Nintendo Switch

Ad0ky 维护一个实验性的 Switch 自制版本，需要运行自定义固件的主机。它不在本项目的发布里，请到 [Ad0ky 的发布页](https://github.com/Ad0ky/LostOdysseyRecomp/releases)下载，安装步骤也在那里。

### HDR

在图像设置中开启 **HDR** 并保存。**HDR 最高亮度**会打开校准页，按 **LB / RB** 在游戏画面和测试图案之间切换。支持 Windows、Linux 和 macOS。

## 功能

| 功能 | 内容 |
| :--- | :--- |
| 导入 | 支持文件夹、XEX、ISO、GOD、DLC 和替换光盘。原始文件保持不变。 |
| 语言 | 菜单提供英语、日语、韩语、繁体中文和简体中文。游戏语言取决于你的版本。 |
| 显示 | 窗口或全屏，可选显示器和 GPU，16:9 和 21:9 分辨率（16:10 等更高的屏幕会被画面铺满），[HDR](#hdr) 和**亮度 / Gamma**。过场动画和暂停画面使用居中的 16:9 区域。 |
| 抗锯齿与超分 | FXAA、SMAA、TAA、DLSS、FSR 3.1、XeSS（Windows Direct3D 12）和 MetalFX（macOS）。 |
| 图像选项 | 阴影分辨率 1×／2×／4×、SSAO／GTAO、各向异性过滤、景深和泛光。 |
| 帧率 | 30／60／90／120 FPS；垂直同步可选关、开或 FreeSync／G-SYNC Compatible VRR。**性能信息**可显示帧率，或显示包含超分、插帧、CPU 和 GPU 负载的信息栏。 |
| 加载速度 | “图形 → 加载速度”：原版保持 Xbox 360 的加载节奏；快速（默认）以更高帧率加载。两种设置下过场效果都保持正常速度。 |
| 插帧 | Windows Direct3D 12 上可用 DLSS、FSR 或 XeSS；Windows Vulkan 上可用 DLSS。显示过场黑边时暂停插帧，回到游戏后恢复。 |
| DLSS 5 神经渲染 | Windows 上开启 DLSS 的 RTX 显卡可用。需要 `nvngx_dlssnr.dll`，游戏不附带该文件：请把自备的副本（测试版本 310.8.0.0）放在 `LostOdysseyRecomp.exe` 旁并重启。 |
| 着色器 | 首次启动下载预编译着色器，或在本机编译一次并缓存。 |
| 声音 | 立体声、5.1 环绕声，或交给 AV 功放还原的矩阵环绕声。过场对白有单独的音量。 |
| 输入 | 手柄、键盘和震动；Android 上有触摸按键。 |
| Mod | 仅 Windows：纹理、模型、菜单和字体替换、过场影片替换、文本翻译和语言包（可补充游戏字体缺少的字母），以及 PlayStation 按键提示，可手动安装或用 Mod Organizer 2 管理（插件在 Windows ZIP 中）。其他平台也可能加载 Mod，但不提供支持。见 [Mod 指南](docs/wiki/Modding.md)。现成的 Mod（例如 4x 高清纹理包）在 [Discord](https://discord.gg/z2yPct6z2w) 的 **#mods** 论坛里分享。 |
| 成就 | 游戏的 36 个 Xbox 360 成就，解锁时显示 Xbox 360 风格的通知并播放提示音。**设置 → 系统 → 成就**列出全部成就和解锁日期，也可以把通知设为开启、静音或关闭。在 `settings.ini` 旁边放一个 `achievement.wav` 可以替换提示音。 |
| Discord 状态 | Windows、Linux 和 macOS：在 Discord 中显示当前地点、光盘和活动。**设置 → 系统 → Discord 状态**默认开启，修改后立即生效。状态未显示时，可在运行日志中查看连接和活动诊断信息。 |
| 调试菜单 | 渲染捕获、随时存档、遇敌开关、传送、快进和修改。见[调试菜单](#调试菜单)。 |

## 操作按键

手柄和键盘可以同时用于玩家 1。如果手柄无法识别，见[输入说明](docs/notes/controller-input.md)。

| 游戏操作 | 键盘 |
| :--- | :--- |
| Start／Back | Enter／Backspace |
| A／B／X／Y | Z／X／A／S |
| 十字键／左摇杆 | 方向键／I、J、K、L |
| 左／右肩键 | Q／W |
| 左／右扳机 | E／R |
| 标题菜单：设置（Y） | S |
| 标题菜单：退出游戏（Back／View） | Backspace |
| 调试菜单 | F1 |

以上是默认按键。**设置 → 游戏 → 按键设置**可以更改键盘按键和手柄按键，也可以设置按键提示和震动强度。

从标题菜单退出游戏前会询问确认，默认选中“否”。

按 **Back** 切换小地图缩放，按住约半秒可隐藏小地图。Ring 操作用手柄**右扳机**或键盘 **R**。

## 调试菜单

按 **F1**，或手柄 **LB+RB**（PlayStation 布局为 **L1+R1**）打开或关闭调试菜单。菜单打开时游戏会暂停。菜单分为 **Overview（概览）**、**Teleport（传送）** 和 **Cheats（修改）** 三页，用键盘或手柄操作。

| 操作 | 键盘 | 手柄 |
| :--- | :--- | :--- |
| 选择项目 | ↑／↓ | 十字键上／下 |
| 修改数值 | ←／→ | 十字键左／右 |
| 确认 | Enter | A |
| 返回或关闭 | Esc | B |
| 上一页／下一页 | Q 或 Tab／E | LB／RB |
| 切换 Cheats 类别 | 选中类别行后按 ←／→ | LT／RT |
| 打开或关闭菜单 | F1 | LB+RB |

### Overview：捕获与游戏操作

**Overview** 显示当前地图，并提供菜单语言、**Capture render state（捕获渲染状态）**、**Save Anywhere（随时存档）**、**Return to title（返回标题，仅限战斗外）**，以及直接赢下当前战斗的操作。

- **Capture render state：** 确认后关闭菜单。归档保存在 `captures/`，内含截图、渲染数据和日志，分享前请检查内容。
- **Save Anywhere** 会开放原作的 **System → Save（系统 → 存档）**。
- **Return to title** 会在确认后返回标题画面，未保存的进度将丢失。从开始切入战斗、胜利及结算画面，直到恢复场景或世界地图控制前均不可用。请先关闭存档/读档画面，并等待保存或读取完成后再使用。

### Teleport：当前地图内移动

**Teleport** 提供位置书签、可编辑的 X／Y／Z 坐标和当前地图的兴趣点。在坐标行按 **Enter** 选择 X、Y 或 Z，再按 **←／→** 调整。确认后关闭菜单即可移动。

页面底部的 **Debug Event Room（调试事件房）** 会带你到游戏自带的事件调试图（z0g_9）。在那里按住 **LB** 再按**上**打开 Scenario Jump。

### Cheats：快进与游戏数据工具

| 类别 | 功能 |
| :--- | :--- |
| **Quick tools** | 快进、**Encounter rate（遇敌率）**、**Battle EXP ×2（战斗经验 ×2）**、菜单动画速度、**Allow memory edits（允许内存修改）**、金币和 HP／MP。 |
| **Characters** | HP／MP、EXP（0–99，不是等级）和技能。 |
| **Inventory** | 把物品和素材设为 1、10、50 或 99，或填满整类。在游戏背包里整理一次即可刷新显示。 |
| **Equipment** | 修改武器、指环和饰品。 |
| **Party** | 修改队伍成员、前后排和场景角色。 |
| **Battle** | **Skip battle animation（跳过战斗动画）**：**关闭**（默认）、**按键跳过**或**总是跳过**。按键跳过：随机战斗一开始就会显示跳过提示，提示显示期间按取消键即可跳过开场。总是跳过：随机战斗自动跳过开场，不显示提示，无需按键。首领战与剧情战斗保留原有开场。 |
| **Developer** | 原版 **EDIT MENU** 入口：开启后关闭 F1，按 **LT+RT**。 |

**Menu animations（菜单动画）**可把营地菜单打开、关闭和子菜单切换动画设为**正常（1×）**、**快速（2×）**或**更快（4×）**。选择会保存，默认正常。游戏运行和音频保持原速。

**快进**倍率为 2×–8×，可按住所选按键（**Hold**）或按一下切换（**Toggle**）。在**辅助 / 修改**→**变速按键**（位于**变速模式**旁）选择 LT（默认）或 LB。选择 LT 时，同时按住 RT 会阻止快进；选择 LB 时，同时按住 RB 会阻止快进。**变速音频**默认**保持音调**，也可选择**随速度升调**。选择会保存。

**遇敌率**可选**正常**、**减半**、**关闭**或**一步一遇敌**。减半会跳过每隔一次的随机遇敌；一步一遇敌仅在有随机遇敌的区域生效。剧情战斗和 Boss 不受影响。一步一遇敌用于临时测试，重启后恢复最后选择的正常／减半／关闭。**战斗经验 ×2** 可单独开启并保存，使战斗获胜所得的经验加倍。

经验按游戏原有的等级差规则计算后再翻倍，保留原有的单场上限。SP 和金币保持原样。

**内存修改**默认关闭。先备份存档，开启 **Allow memory edits**，选择操作并确认 **Yes**，关闭 F1 后生效。

## 文件与目录

Windows ZIP 是**便携式**的，所有文件都留在解压目录里。AppImage、Flatpak 和 macOS 应用把文件放在当前用户的目录：

| 安装包 | 设置 | 存档、缓存和游戏数据 | 日志 |
| :--- | :--- | :--- | :--- |
| Windows ZIP | `LostOdysseyRecomp.exe` 所在目录 | 同左 | 同左 |
| Linux AppImage | `~/.config/lost-odyssey-recomp/` | `~/.local/share/lost-odyssey-recomp/` | `~/.local/state/lost-odyssey-recomp/` |
| Linux Flatpak | `~/.var/app/io.github.freefrank.LostOdysseyRecomp/config/lost-odyssey-recomp/` | `~/.var/app/io.github.freefrank.LostOdysseyRecomp/data/` | `~/.var/app/io.github.freefrank.LostOdysseyRecomp/.local/state/lost-odyssey-recomp/` |
| macOS 应用 | `~/Library/Application Support/LostOdysseyRecomp/` | 同左 | `~/Library/Logs/LostOdysseyRecomp/` |
| Android | 应用内部 | 存档默认在应用内部，可改为 `<游戏文件夹>/save/`；游戏数据在 `Android/data/io.github.freefrank.lostodyssey/files/game/` 或所选文件夹 | `Android/data/io.github.freefrank.lostodyssey/files/logs/` |

| 内容 | 位置 | 说明 |
| :--- | :--- | :--- |
| 存档 | `save/` | 更新时保留。可以[导入](docs/INSTALLING.zh-CN.md#importing-saves) Xenia 和 Xbox 360 存档。 |
| 个人配置 | `profile/` | 更新时保留。 |
| 设置 | `settings.ini` | 删除后恢复默认设置。 |
| 导入的游戏 | `game/`，内含 `disc1/`–`disc4/` 和 `dlc/` | 导入器的默认位置；导入到别处时由 `game-path.txt` 记录。 |
| 着色器缓存 | `cache/shaders/` | 删除后会重新生成。 |
| 下载的着色器 | `shaders/` | |
| 日志 | `logs/runtime-*.log` | 保留最近三次运行。 |
| 渲染捕获 | `captures/` | |
| Mod | `mods/` | |

详见[文件位置](docs/INSTALLING.zh-CN.md#file-locations)。

## 命令行参数

| 参数 | 作用 |
| :--- | :--- |
| `--game <路径>` | 使用指定的游戏文件夹（含 `default.xex` 或 `disc1/`）或 `default.xex` 文件，跳过导入器。 |
| `--install` | 即使已经设置好游戏也打开导入器。 |
| `--add-to-steam` | 把游戏及库封面加入 Steam，然后返回状态码并退出。请先关闭 Steam；移动游戏后需重新添加。 |
| `--setup` | Windows：打开设置页面，然后进入游戏。 |
| `--prepare-shaders-only` | 预先准备全部着色器，然后不启动游戏直接退出。 |

```bash
LostOdysseyRecomp.exe --game "D:\Games\Lost Odyssey"
./LostOdysseyRecomp-linux-x64-<版本>.AppImage --game ~/Games/LostOdyssey
flatpak run io.github.freefrank.LostOdysseyRecomp --game ~/Games/LostOdyssey
```

| 环境变量 | 作用 |
| :--- | :--- |
| `LO_GRAPHICS_API` | Windows 上为 `d3d12` 或 `vulkan`。 |
| `LO_FPS` | 帧率上限；`0` 表示不限制。 |
| `LO_FAST_LOADING=0/1` | 覆盖“加载速度”设置：`0` 使用原版节奏，`1` 使用快速加载。未设置时，由 `settings.ini` 的 `loading_transitions=0/2` 保存原版/快速选择。快速加载时，Android 和检测到电池的设备最多使用所选上限的 4 倍，最高 240 FPS；所选帧率不限制时也使用 240 FPS。 |
| `LO_NO_UPDATE=1` | 跳过更新检查。 |
| `LO_MODS=0` | 关闭 Mod。 |
| `LO_AUDIO_MUTE=1` | 静音。 |
| `LO_CONTROLLER_RUMBLE=0` | 关闭震动。 |
| `LO_OPTISCALER_PATH` | 在 Windows 上加载自备的 `OptiScaler.dll`（[配置方法](docs/notes/vulkan-fg-fsr4-metalfx.md#optional-optiscaler-loading-on-windows)）。 |

## 反馈问题

[提交 issue](https://github.com/freefrank/LostOdysseyRecomp/issues) 时请写明版本、操作系统、图形后端、GPU 和驱动、游戏版本和光盘，以及出现问题的步骤或场景，并附上最新的 `logs/runtime-<timestamp>.log`。**设置 → 系统 → 调试日志**默认开启。如果之前关闭过，请重新开启、保存并重启游戏，再重现一次问题。

画面问题请在问题出现时做一次[渲染捕获](#overview捕获与游戏操作)。不要附上游戏文件、存档或个人数据。

可选的日志收集默认关闭，见[隐私说明](PRIVACY.zh-CN.md)。

## 实机画面

<img src="docs/images/title-screen.png" alt="失落的奥德赛标题画面 — Press START" width="960">

| Ring 战斗 | 城市探索 |
| :---: | :---: |
| ![凯姆攻击时的 Ring 判定界面](docs/images/ring-battle.png) | ![工业城市探索场景](docs/images/city-exploration.png) |

## 开发

见[构建指南](docs/BUILDING.md)、[开发工具](tools/README.md)、[路线图](docs/ROADMAP.zh-CN.md)和[文档索引](docs/README.md)。

## 赞助者

感谢 **CarlosVonSexron**、**Atlas**、**stratosG**、**iambRad**、**Frenzy Fresh**、**José Antonio Martínez Godoy**、**C_BAR**、**Arakon**、**Efren V**、**Torresmo**、**doc_haz**、**Whitesun** 和 **Cristian** 在 [Ko-fi](https://ko-fi.com/dotslash) 上，以及 **Norghat**、**Morgan** 和一位匿名支持者在 [Buy Me a Coffee](https://buymeacoffee.com/dotslash) 上支持本项目。

## 致谢与游戏数据

感谢所有提交过 PR 和补丁的人：[MikeRavenelle](https://github.com/MikeRavenelle)、[dj5927](https://github.com/dj5927)、[Xarishark](https://github.com/Xarishark)、[navjack](https://github.com/navjack)、[frankzzz](https://github.com/frankzzz)、[cngjd](https://github.com/cngjd)、[faisalkindi](https://github.com/faisalkindi) 和 [Ad0ky](https://github.com/Ad0ky)。macOS 版本最初来自 MikeRavenelle 在 Apple Silicon 上的工作；Ad0ky 在 `LostOdysseyNX` 分支上把游戏移植到了 Nintendo Switch。

本项目参考 [UnleashedRecomp](https://github.com/hedge-dev/UnleashedRecomp)、[re:Blue](https://github.com/zolaware/reblue)、[XenonRecomp](https://github.com/hedge-dev/XenonRecomp)、[XenosRecomp](https://github.com/hedge-dev/XenosRecomp)、[plume](https://github.com/renderbag/plume) 和 [Xenia](https://github.com/xenia-project/xenia)。音频采用 [Xenia FFmpeg 分支](https://github.com/xenia-project/FFmpeg)（[许可证](thirdparty/ffmpeg-LICENSE.txt)）。Android 上的 Turnip GPU 驱动来自 [Eden](https://git.eden-emu.dev/eden-emu/eden) 模拟器的驱动列表，通过 [libadrenotools](https://github.com/bylaws/libadrenotools) 加载；Mali 上的 PanVK 驱动来自 [panvk-kbase-android](https://github.com/zenithblue-oss/panvk-kbase-android)。

《失落的奥德赛》及其资产归各自权利人所有，本项目为非官方移植。请从自己拥有的光盘提取数据，不要向仓库提交游戏程序、资源包、纹理、音视频、生成的游戏代码或捕获数据。依赖保留各自许可证。
