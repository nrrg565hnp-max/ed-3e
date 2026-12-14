# ed-3e

ed-3e 是基于 [DevilutionX](https://github.com/diasurgical/DevilutionX) 的《暗黑破坏神》独立改版，当前版本 **v1.0.1**。

> 本项目不包含任何《暗黑破坏神》官方游戏数据。请使用你自己合法拥有的正版文件。

## 修改声明

ed-3e 是 DevilutionX 的修改版。原项目、许可证和修改日期见 [NOTICE.md](NOTICE.md)。

## 主要特色

- **雇佣兵**：在奥格登处雇佣战士 / 罗格 / 法师，每个职业有独立装备栏和 40 格背包，可查看属性、喂药、跟随战斗。
- **第二套武器栏**：按 W 切换，装备、伤害、命中、护甲、抗性和角色外观立即按当前那套重新计算。
- **专家模式**：角色死亡后无法复活，存档标记为阵亡保留在角色列表里。
- **金币与仓库**：金币不占背包格，有独立金币栏；金币上限取消；仓库可存取金币。
- **宝石与符文**：25 颗宝石、12 颗符文、18 种符文之语；白色装备可带 1–3 个凹槽，宝石和符文都能镶嵌。
- **铁匠合成**：格里斯瓦尔德处新增 3×4 合成窗口，支持符文三合一、宝石三合一和药剂合成。
- **十四种神殿、头衔系统、属性重置**：原版神殿全部替换；击败迪亚波罗获得头衔；艾德莉亚处可花金币重置属性点。
- **法术与召唤重做**：血骑士、骨灵、火环、闪电墙、扭曲、新星等法术和召唤物都有调整。
- **奶牛关**：击杀当前难度的迪亚波罗后，找凯恩打开红门；需要正版暗黑二数据才会开放。

完整改动见 [更新日志](更新日志.md) 或 [英文版](Changelog_EN.md)。

## 运行前准备

本发布包不包含任何官方游戏数据。请把你自己的正版文件放到 `ed-3e.exe` 所在的同一个文件夹：

| 文件 | 是否必需 | 用途 |
|---|---|---|
| `DIABDAT.MPQ` | **必需** | 暗黑破坏神原版数据 |
| `hellfire.mpq` | **必需** | 只读取两张法术图标表；没有它游戏无法开始 |
| `d2data.mpq` + `d2exp.mpq` | 可选 | 本改版的资料片内容（暗黑二图标、奶牛关等）；两个都要有 |

### 不需要的文件

以下文件 **不需要**，ed-3e 不启用地狱火资料片，也不会读取它们：

- `hfmonk.mpq`
- `hfmusic.mpq`
- `hfvoice.mpq`

> 注意：`hellfire.mpq` 虽然不会启用地狱火内容，但法术图标只从它读取，**没有它无法开始游戏**。缺少时选完角色会弹出提示并退回主菜单。

## 安装

1. 从 [Releases](https://github.com/nrrg565hnp-max/ed-3e/releases) 下载最新发布包并解压。
2. 把你自己的 `DIABDAT.MPQ`、`hellfire.mpq` 放进解压目录；要使用本改版的资料片内容（暗黑二图标、奶牛关等）再放 `d2data.mpq` 和 `d2exp.mpq`。
3. 双击 **`ed-3e.exe`** 运行。
   - 不要找 `devilutionx.exe`：本改版使用的是 `ed-3e.exe`。
4. 存档、设置和截图在：
   `%APPDATA%\devxmods\ed3e`

## 从源码构建

构建说明见 [docs/building.md](docs/building.md)。

Windows 下也可以使用仓库里的 `tools/build_ed3e.ps1`，它会依次构建测试版和正式版，并把结果复制到游戏目录。

## 目录结构

- `Source/`：C++ 源码
- `assets/`：改版资源
- `Translations/`：翻译
- `docs/`：文档
- `tools/`：构建和素材处理脚本

## 许可证与声明

本项目基于 [DevilutionX](https://github.com/diasurgical/DevilutionX)，源码使用 **Sustainable Use License 1.0**，详见 [LICENSE.md](LICENSE.md)。

- 源码仅供非商业使用；不得就源码或其衍生作品向他人收费。
- 本项目不附带任何暴雪美术、音乐、语音或官方游戏数据。
- 游玩需要你自己合法拥有《暗黑破坏神》；本改版的资料片内容（暗黑二图标、奶牛关等）还需要你自己合法拥有《暗黑破坏神 II》（不要重制版）。
- Diablo® 及相关商标归 Blizzard Entertainment, Inc. 所有；本项目与暴雪无关联，也未获得其认可。

## 致谢

- [Devilution](https://github.com/diasurgical/devilution) 与 [DevilutionX](https://github.com/diasurgical/devilutionX) 的所有贡献者
- 原版《暗黑破坏神》由 Blizzard Entertainment 开发
- 字体等自由资源及其许可证随发布包提供（发布包中的 `LICENSE/` 目录）

---

# ed-3e (English)

ed-3e is a standalone Diablo mod based on [DevilutionX](https://github.com/diasurgical/DevilutionX), current version **v1.0.1**.

> This project does not include any official Diablo game data. Use only the legitimate files you own.

## Modification notice

ed-3e is a modified version of DevilutionX. See [NOTICE.md](NOTICE.md) for the original project, license, and modification date.

## Features

- **Mercenaries**: hire a Warrior / Rogue / Sorcerer at Ogden. Each class has its own equipment slots and a 40-slot inventory; you can inspect their stats, feed them potions, and they follow you into combat.
- **Second weapon set**: press W to switch. Equipment, damage, To Hit, armor, resistances, and the character's appearance are recalculated immediately for the active set.
- **Expert mode**: the character cannot be revived after death; the save is marked dead and kept in the character list.
- **Gold and stash**: gold does not take an inventory cell and has its own dedicated area; the gold cap is removed; the stash can store and withdraw gold.
- **Gems and runes**: 25 gems, 12 runes, and 18 rune words. White items can have 1–3 sockets; both gems and runes can be socketed.
- **Smith combine**: Griswold has a new 3×4 combine window supporting three-runes-to-one, three-gems-to-one, and potion recipes.
- **Fourteen shrines, titles, and stat reset**: all original shrines are replaced; defeating Diablo grants a title; Adria can reset spent stat points for gold.
- **Reworked spells and summons**: Blood Knight, Bone Spirit, Fire Ring, Lightning Wall, Warp, Nova, and other spells and summons have been adjusted.
- **Cow level**: after defeating Diablo on the current difficulty, ask Cain to open the red portal. This requires legitimate Diablo II data.

For the full change list, see the [changelog](更新日志.md) or the [English version](Changelog_EN.md).

## Before you play

This release does not include any official game data. Put your own legitimate files in the same folder as `ed-3e.exe`:

| File | Required? | Purpose |
|---|---|---|
| `DIABDAT.MPQ` | **Required** | Original Diablo data |
| `hellfire.mpq` | **Required** | Only two spell icon sheets are read; without it the game cannot start |
| `d2data.mpq` + `d2exp.mpq` | Optional | ed-3e expansion content (Diablo II icons, cow level, etc.); both files are needed |

### Files you do not need

The following files are **not needed**. ed-3e does not enable the Hellfire expansion and does not read them:

- `hfmonk.mpq`
- `hfmusic.mpq`
- `hfvoice.mpq`

> Note: `hellfire.mpq` does not enable Hellfire content, but the spell icons are read only from it, and **the game cannot start without it**. When it is missing, a prompt appears after character selection and returns you to the main menu.

## Installation

1. Download the latest release from [Releases](https://github.com/nrrg565hnp-max/ed-3e/releases) and extract it.
2. Put your own `DIABDAT.MPQ` and `hellfire.mpq` into the extracted folder; to use ed-3e expansion content (Diablo II icons, cow level, etc.), also add `d2data.mpq` and `d2exp.mpq`.
3. Double-click **`ed-3e.exe`** to run the game.
   - Do not look for `devilutionx.exe`: this mod uses `ed-3e.exe`.
4. Saves, settings, and screenshots are stored in:
   `%APPDATA%\devxmods\ed3e`

## Building from source

See [docs/building.md](docs/building.md) for the build instructions.

On Windows you can also use `tools/build_ed3e.ps1` from the repository; it builds the test build and the release build in sequence and copies the results to the game folder.

## Directory layout

- `Source/`: C++ source code
- `assets/`: mod assets
- `Translations/`: translations
- `docs/`: documentation
- `tools/`: build and asset-processing scripts

## License and legal notices

This project is based on [DevilutionX](https://github.com/diasurgical/DevilutionX). Its source code uses the **Sustainable Use License 1.0**; see [LICENSE.md](LICENSE.md).

- The source code is for non-commercial use only; you may not charge others for the source code or any derivative work.
- This project does not include any Blizzard artwork, music, voice files, or official game data.
- Playing requires a legitimate copy of Diablo; ed-3e expansion content (Diablo II icons, cow level, etc.) also requires a legitimate copy of Diablo II (**not the remaster**).
- Diablo® and related trademarks belong to Blizzard Entertainment, Inc. This project is not associated with or endorsed by Blizzard Entertainment.

## Credits

- All contributors to [Devilution](https://github.com/diasurgical/devilution) and [DevilutionX](https://github.com/diasurgical/devilutionX)
- The original Diablo was developed by Blizzard Entertainment
- Free resources such as fonts and their licenses are included with the release (the `LICENSE/` folder in the release package)

