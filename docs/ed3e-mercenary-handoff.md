# 雇佣兵系统：会话交接摘要（ed-3e v0.2 第二部分）

> 用途：新会话直接用这份摘要接续，不需要重述历史。

## 仓库与构建

- 仓库：`D:\dx-mod`（git，最新提交见 `git log`）
- 构建：`configure.bat` + `build.bat`（CMake + Ninja + MSVC，静态 CRT）
- 安装：`build\ed-3e.exe` → `D:\桌面\工作区\devilutionx\ed-3e.exe`（游戏目录 `D:\桌面\工作区\devilutionx`）
- 存档目录：`%APPDATA%\devxmods\ed3e\`（`single_0.e3s`，`ed3e` 存档条目版本 2）
- 翻译：`Translations/ed3e-zh_CN-extra.po` + `Translations/build_zh.py` → `zh_CN.mo`，用 `游戏目录/tools/patch_assets.py` 打进 `devilutionx.mpq` 的 `zh_CN.gmo`

## 雇佣兵已完成（代码位置）

| 功能 | 文件 |
|---|---|
| 数据/存档/经验/装备规则/伤害 | `Source/ed3e/mercenary.{hpp,cpp}` |
| 世界实体（跟随/让路/战斗 AI） | `Source/ed3e/mercenary_entity.{hpp,cpp}` |
| 面板（O 属性 / U 背包） | `Source/ed3e/mercenary_panel.{hpp,cpp}` |
| 招募界面（奥格登） | `Source/stores.cpp`（TalkID::Mercenary*） |
| 经验分配接入 | `Source/player.cpp`（`AddPlrMonstExper`） |
| 面板/按键接入 | `Source/diablo.cpp`（Keymapper、InventoryKeyPressed 等）、`Source/engine/render/scrollrt.cpp`（绘制） |
| 存档字段 | `Source/loadsave.cpp`（`SaveEd3eProgress`/`LoadEd3eProgress`） |

## 未完成（按优先级）

1. **怪物攻击雇佣兵**：怪物索敌只认玩家；需让怪物把雇佣兵当作目标并调用 `MercenaryTakeDamage(int)`；死亡表现、死亡消息。
2. **背包拖放穿戴 / 药水拖到头像**：目前面板只读；需要物品拖放与 `MercenaryCanEquip` 校验。
3. **联机同步**：房主雇佣兵数据（职业/等级/装备/位置）同步给房客。

## 关键接口

```cpp
// mercenary.hpp
MercenaryState MercenaryStateData;
MercenaryProfile &ActiveMercenaryProfile();
int HireMercenary(MercenaryClass cls);          // 0 成功 / 1 已有 / 2 金币不足
int MercenaryHirePrice();
MercenaryStats ComputeMercenaryStats();
bool MercenaryCanEquip(MercenaryClass, const Item &, int slot);
void MercenaryGainExperience(int monsterLevel, uint32_t exp);
void MercenaryTakeDamage(int damage);

// mercenary_entity.hpp
bool IsMercenarySpawned();
Player &GetMercenaryPlayer();
void UpdateMercenaryEntity();                    // 每帧调用
void RemoveMercenaryEntity();

// mercenary_panel.hpp
void ToggleMercenaryStatsPanel();                // O
void ToggleMercenaryInventoryPanel();            // U
void DrawMercenaryStatsPanel(const Surface &);
void DrawMercenaryInventoryPanel(const Surface &);
```

## 测试方法（本会话用过的）

- 临时测试钩子：在 `DiabloMain` 里用环境变量直接 `StartGame(false,true)` 自动读档；在 `RunGameLoop` 里用环境变量做动作（招募/伤害/升级）并 `LogError`；在 `mainmenu_select_hero_dialog` 里跳过选人弹窗。
- 跑法：`ed-3e-test.exe --log-to-file <log> -n`，读日志里的 `ED3E:` 行；截图用 PowerShell 抓屏。
- **每次测试后务必删掉临时钩子**再提交（历史上遗忘过）。

## 注意事项

- 不要把模拟点击的自动化测试打到用户正在玩的窗口上（曾造成"角色自己往死路走"的误会）。
- 存档里的金币测试时被设成 10000，用户原值未知。
- 用户要求：版本号保持 v0.2；难度/任务/奔跑等已完成功能已记录在 `CHANGELOG.md`。
