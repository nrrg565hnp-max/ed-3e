# ed-3e 开发记录（内部）

这里记录开发过程中的每一次改动、原因和实现细节，供我们自己查阅。
给玩家看的版本说明在 `更新日志.md`，只在大版本做完时才写（没特别说明就先只写这里）。

## v1.0

### 2026-12-07（棍棒核对：补回 Bovine Plate、加回 Lightforge、舍费尔之锤电抗 80 → 75）

- 用户拿来 wiki 的 10 把棍棒对照，并怀疑“闪电抗性多了 5%”——确认属实
- **发现一个更严重的数据错位**：`unique_itemdat.tsv` 的第 9 行本该是 **Bovine Plate**（`UITEM_BOVINE`，牛场
  农夫任务 `towners.cpp:601 SpawnUnique(UITEM_BOVINE, ...)` 要用它），可这一行却是 Lightforge 的数据、
  而且基础物品写着没人使用的 `LGTFORGE`。之前那条“孤儿暗金”就是它，删掉后所有第 9 行之后的暗金**整体前移一位**，
  枚举 `_unique_items` 与表就对不上了（`SpawnUnique(UITEM_BOVINE)` 会生成别的暗金，怪物宝藏掩码也错位）
- **修复**（脚本 `tools/restore_unique_maces.py`）：
  - 第 9 行补回 **Bovine Plate**（base `BOVINE`，数值取自仓库里的地狱火数据副本：
    `SETAC 150 / INDESTRUCTIBLE / LIGHT 5 / ALLRES 30 / MANA_CURSE 50 / SPLLVLADD -2`），枚举对齐恢复
  - **Lightforge 作为真正的钉头锤（Mace）加回**：base `MACE`，wiki 数值 `ATTRIBS 8 / TOHIT 25 / DAMP 150 /
    FIREDAM 10-20 / LIGHT 4 / INDESTRUCTIBLE`；追加在表尾 + `items.h` 末尾加 `UITEM_LIGHTFORGE`，既有索引全部不动
  - **舍费尔之锤**：`LIGHTRES 80` → **75**（wiki 值）
  - 重新生成 `translation_dummy.cpp`（第 9 号名字变回 Bovine Plate，末尾多一条 Lightforge）
- 验证：测试版自检 `PASS every unique has a base item (91 uniques, orphans 0)`、`done, 0 failure(s)`；
  归档里 91 行，第 9 行 Bovine Plate、末行 Lightforge、舍费尔之锤 LIGHTRES 75
- 用户明确**不改**的两处：暗金剑的攻击速度档位（wiki 译法问题）、Griswold's Edge 的类型行（有 bug 风险）

### 2026-12-06 深夜（17 把暗金剑去掉负面效果，地狱火火抗 80 → 75）

- 用户要求：暗金剑的负面效果全删；**地狱火**这把的火抗按 wiki 改成 **75**；其余正面效果一个不动
- 做法：脚本 `tools/strip_negative_unique_swords.py` 重写 `unique_itemdat.tsv` 里 17 把剑的行：
  - 凡 `*_CURSE` 词条全部删除
  - **`SETDUR`（低耐久度）也算负面**，一并删除：黑剃刀（5 → 恢复匕首基础 16）、寒冰削骨刀（15 → 恢复长剑基础 40）
  - 地狱火：`FIRERES 80` → **75**
  - `DUR`（高耐久度）是正面，保留：刽子手的利刃 200%、灰熊 100%
- 删掉的负面清单一览：
  - 格里斯沃尔德之锋 −20 生命；贡纳加尔的匕首 −5 敏捷；防守者 −5% 命中；狮鹫之爪 −2 魔法/−5 敏捷
  - 凸月 −30% 光照；骨锯 −5 魔法/−5 敏捷/−10 法力；影隼 −20% 光照；鹰隼之爪 −33% 伤害
  - 末日使者 −5 全属性/−25 生命/−20% 光照；灰熊 −5 活力；刽子手的利刃 −10 生命/−10% 光照
  - 黑剃刀、寒冰削骨刀的低耐久度
  - 巫师之刺、光之军刀、祖父本来就是纯正面，未改动
- 验证：重新打包后归档里 17 行已确认；测试版自检 `0 failure(s)`
- 备注：wiki 上"快速攻击"与我们数据里的档位差异（Griswold's Edge / Gonnagal's Dirk = 更快，Falcon's Talon = 最快）本轮**未动**，等用户确认

### 2026-12-06 深夜（沃尔符文的“反击目标”其实是击退，改掉）

- **发现**：核对暗金剑（Griswold's Edge / The Grizzly）时确认，wiki 卡片上的“反击目标”就是游戏内那句
  `knocks target back`（我们的提示是“击退目标”），数据里对应 `ItemSpecialEffect::Knockback`。
  之前做符文时把设计表的“反击目标”按字面理解成了“被打中时还击一次”，为此专门加了一个 `Riposte` 机制——**这是错的**
- **改动**（只动这一处，其他符文数值/机制不变）：
  - 沃尔 Vor 的**武器列**：`ItemSpecialEffect::Riposte` → `ItemSpecialEffect::Knockback`（其余部位仍是快速格挡）
  - 用到“反击目标”的两个符文之语跟着改：**断罪**（En+Ar）、**准羽**（En+Kael+Om）→ `Knockback`
  - 删掉不再需要的 `Riposte`：枚举位（`tables/itemdat.h`）、`PlayerRiposte()`（player.cpp/h）、
    `MonsterAttackPlayer()` 里的还击钩子（monster.cpp）、socket 提示里的“strikes back…”一行；
    提示改为基础游戏的 `knocks target back` → 中文“击退目标”（`zh_CN.mo` 里本来就有）
  - 自检第 8 条改为 `Vor on a weapon knocks the target back, not thorns`；第 11 条断罪断言改为 Knockback
  - `更新日志.md` 里断罪 / 准羽 / 沃尔三处描述改成“击退目标”
- **验证**（测试版实跑）：`PASS Vor on a weapon knocks the target back, not thorns`、
  `PASS En+Ar spells 断罪 (word 1, to hit 100, light 2)`、`rune words 18 checked, 0 failed`、`done, 0 failure(s)`

### 2026-12-06 夜间（版本号 1.0test4；一代全部前后缀清单）

- **版本号**：`Source/diablo.cpp` 的 `Ed3eVersion` 从 `1.0test3` 改成 `1.0test4`
- **需求**：用户要一代（不含地狱火）**完整**的前后缀清单，按"好词缀（加属性）/ 差词缀（减属性）"分两档
- **数据来源**：游戏自己的词缀表 `assets/txtdata/items/item_prefixes.tsv`（83 条）与 `item_suffixes.tsv`（95 条），
  也就是运行时加载进 `ItemPrefixes` / `ItemSuffixes` 的那两张表；好坏按表里的 `useful` 列判别
  （`true` 加属性，`false` 减属性/诅咒），与代码里 `SaveItemPower()` 的加减方向一致
- **排除地狱火的依据**：地狱火专属的 power（Doppelganger / Crystalline / Fireball / TripleDemonDamage /
  AllResZero / MultipleArrows / RandomArrowVelocity）在两张表里**一条都没出现**，所以这份就是原版一代的完整集合
- **产出**（新增生成器 `tools/make_affix_list.py`，随时可重新生成）：
  - `docs/词缀表.md`：中文说明文档，分「好词缀 / 差词缀」两大节，各含前缀表、后缀表，列出英文名、中文名、
    效果、数值范围、最低等级、可出类型、阵营
  - `docs/affixes.csv`：同样数据的 CSV，方便脚本处理
- **统计**：好前缀 71、差前缀 12、好后缀 76、差后缀 19
- 中文名取自 `Translations/zh_CN.po`（游戏里实际显示的字样）；个别词条复用了法术/物品的译名
  （Lightning 前缀显示「闪电术」、Gold 前缀显示「金币」），文档如实照抄

### 2026-12-06 晚间（素材换血：宝石 / 符文 / 三个法术图标全部自绘，地狱火图标表不再发布）

- **起因**：用户指出宝石与符文图来自二代、扭曲/闪电墙/火环的图标来自地狱火，`devilutionx.mpq` 不是官方文件、玩家也不会摆地狱火或二代的 MPQ，所以这些素材要自己画，才能放上 GitHub
- **宝石与符文**：`tools/make_gem_sprites.py` 重写为**纯程序绘制**（PIL 多边形 + 调色板映射），不再读 `tools/art_src/*.jpg`（那 37 张二代图已从仓库删除）
  - 宝石：切面石（轮廓/暗面/中间面/亮面/高光五个色阶），五品质直径 13→25 递进；碎裂带锯齿边、裂开带裂纹、无瑕加高光、完美加小星芒；骷髅单独画（颅骨+眼窝+牙齿）
  - 符文：石牌（亮/暗倒角 + 内凹面）+ 刻纹，12 个不同符形（点划线数据表），按四颗一段配色（铜/银/金）
  - `objcurs2-widths.txt` 修成**文本**（引擎 `ReadWidths` 解析数字，之前一度写成二进制）
  - **CEL 帧头长度修了**：帧头必须正好 10 字节（之前多写 2 字节填充，引擎按 10 解析 → 进游戏崩溃）
- **三个法术图标**：新增 `tools/make_spell_icons.py`，生成 `assets/data/ed3e/spellicons.clx`（6 帧：3 个 56×56 + 3 个 28×28）
  - `Source/panels/spell_icons.cpp`：`OwnSpellIconIndex()` 把 `SpellID::Warp/LightningWall/RingOfFire` 映射到自有图集；`DrawLargeSpellIcon`/`DrawSmallSpellIcon` 优先用自己的图
  - 读图顺序改成**先原版**（`ctrlpan\spelicon`，玩家 `DIABDAT` 里 51 帧）再退到 `data\...`；小图标表读不到时用**大图标居中裁 28×28** 兜底
- **归档里彻底去掉暴雪的两张图标表**：`data\spelicon.cel` / `data\spelli2.cel` 的条目内容换成**全透明**占位（56×56×56 帧 / 37×37×52 帧），块数据压缩重排（新增 `tools/mpq_dummy.py`），哈希表原样保留（删条目会打断探测链，之前实测 `data\cube.clx` 立刻找不到）；顺带把上次误拷的 `data\inv` 也换成占位
  - 中间踩了三个坑：① 占位 CEL 的透明行必须用 `256-宽度` 控制字节（写成宽度值会被当不透明 run，读穿崩溃）；② 小图标表的框架宽度是 **37** 不是 28（`LoadCel(..., 37)`）；③ 帧头不能多写填充字节
- **工具链**：新增 `tools/make_archive.py`（按仓库素材重建整包，供将来彻底清理）与 `tools/mpq_dummy.py`；`tools/repack_assets.py` 的校验补上"无压缩块"分支（以前遇到 `(listfile)` 这类块会自己断言失败）
- **验证**：测试版进城镇自检 `0 failure(s)`；日志确认 `large spell icon sheet has 51 frames`（来自玩家 `DIABDAT`）、`own sheet 6 frames`（自绘图集）
- **回退（当天）**：电脑卡顿闪退后用户要求先退回法术图标改动 —— `Source/panels/spell_icons.cpp` 恢复到 `0a7475e`，归档恢复成还带地狱火图标表的那一版再重新打包（只保留新的宝石/符文图集）
- **最终方案（用户拍板）：图标从玩家自己的 `hellfire.mpq` 读，不随包发布**
  - `Source/panels/spell_icons.cpp` 新增 `LoadHellfireIconSheet()`：用 `MpqArchive::Open()` **单独打开** 游戏目录下的 `hellfire.mpq`（搜索顺序 `paths::BasePath()` / `PrefPath()` / `ConfigPath()`），只读 `data\spelicon.cel`（大，宽度 56）与 `data\spelli2.cel`（小，宽度 37），再用引擎现成的 `CelToClx()` 转成运行时格式
  - **不把该归档注册进 `MpqArchives`**，所以地狱火的怪物/物品/职业/法术数据一概不可见，仍然是"不启用资料片"
  - 读不到时（按用户要求改成"提醒后退回主菜单，不允许继续玩"）：`StartGame()` 在 `NetInit()` 之前检查 `Ed3eHellfireIconsAvailable()`，缺文件就弹 `UiErrorOkDialog`（标题「Data File Error」，正文说明把 `hellfire.mpq` 放进游戏目录），并设 `gbRunGameResult = true; ReturnToMainMenu = true;` 后直接 `return true` —— 菜单层收到成功就回到主菜单，游戏不会开始
    - 新增 `Source/ed3e/hf_icons.{hpp,cpp}`：`Ed3eHellfireIconsAvailable()` / `Ed3eLoadHellfireIconSheet()` 负责单独打开 `hellfire.mpq`（`paths::BasePath/PrefPath/ConfigPath`）、只读两张表、用 `CelToClx()` 转换；归档**不注册**进 `MpqArchives`
    - `spell_icons.cpp` 里原来的"游戏内一次性提示"已去掉，兜底读取原版表只作为其它调用方的安全网；两个绘制函数仍保留帧号越界保护
    - 实跑验证：有 `hellfire.mpq` → 日志 `ed-3e: spell icons come from ...`、正常进城镇、自检 `0 failure(s)`；把文件改名后 → 弹「缺少 hellfire.mpq」对话框、**没有** `LoadGame start`、进程停在主菜单、自检不跑（因为游戏没开始）
  - 两个绘制函数加了帧号越界保护（原版表帧数少时不再可能越界崩溃）
  - 删除了上一轮自绘的三个法术图标（`tools/make_spell_icons.py`、`assets/data/ed3e/spellicons.clx`），用户认为风格违和，不再使用
  - 归档里两张暴雪表用 `tools/mpq_dummy.py` 换成全透明占位（56×56×56 帧、37×37×52 帧），`devilutionx.mpq` 里不再有暴雪图片；`data\inv` 的垃圾条目也一并占位
  - 文档：`README.md` 增加 "ed-3e: `hellfire.mpq` is needed for the spell icons"，`更新日志.md` 写清玩家需要放 `hellfire.mpq`
  - 验证：有 `hellfire.mpq` 时日志 `ed-3e: spell icons come from ...\hellfire.mpq` + 自检 `0 failure(s)`；临时改名成 `hellfire.mpq.off` 后日志 `ed-3e: hellfire.mpq not found, the spell icons cannot be read from it`，游戏照常进城镇、自检仍 `0 failure(s)`
- **遗留**：法术书小图标暂时是"大图标居中裁切"，观感偏放大；彻底方案是按大图标生成一套 28×28 小图（下一轮）

v1.0 = v0.3 的全部内容 + 一轮完整审计修复（36 条清单 + 过程中额外发现的 8 条）。
下面 `v0.3 —「新纪元」` 一节保留了 v0.3 期间的全部记录，按日期分块的部分都是 v1.0
收敛阶段做的修复；两者一起构成 v1.0 的内容。玩家向说明见 `更新日志.md` 的 `## v1.0`。

### 2026-12-06 傍晚（版本号 1.0test3；铁匠「合成」窗口的界面）

- **版本号**：`Source/diablo.cpp` 的 `Ed3eVersion` 从 `1.0test2` 改成 `1.0test3`
- **需求**：铁匠菜单里加"合成"，弹出一个 3 列 × 4 行格子的窗口，模仿二代赫拉迪克方块的样子（用户提供截图参考）。这一轮**只做界面**，配方放后面
- **美术**（原来没有现成的方块面板，自己做）：
  - 先摸清了 CLX 的容器与 RLE：文件是 `uint32 帧数 + 帧偏移表 + 帧`，帧头 6 字节（`headerSize/width/height`），像素数据是**自下而上**的 CLX 变体 RLE——`control < 0x80` 是透明 run，`0x80..0xBE` 是同色填充 run（宽度 `0xBF - control`，后面跟 1 个像素值），`>= 0xBF` 是字面 run（宽度 `256 - control`，后面跟那么多个像素）。写在 `tools/clx_tool.py`（decode/encode 两个方向，用来拆开看现有面板、也用来生成新面板）
  - `tools/make_cube_panel.py` 生成 176×246 的面板：黑边 + 石框（亮/暗内倒角）+ 金色内边 + 12 个 40×40 凹格（顶/左高光、底/右阴影）+ 底部按钮槽。颜色直接取自游戏自己的面板（石框 `89,89,89`、亮石 `135,126,84`、金 `152,139,93`、暗 `30,30,30`、最暗 `17,17,17`），所以映射到城镇调色板后和原版 UI 是一个色调
  - 产物 `assets/data/cube.clx`（10028 字节，单帧）+ 3 倍预览 `tools/cube_preview.png`；打包时临时放 `assets/mpqfiles/data/cube.clx` 交给 `repack_assets.py`（**这次踩了个坑**：`Copy-Item x.cel ...\data\inv` 在目标不存在时会把文件复制成名字叫 `inv` 的文件，归档里因此多了一条 `data\inv` 的 17KB 死条目。归档没有 listfile、哈希表又不能删条目（删了会让探测链断掉，实测 `data\cube.clx` 立刻找不到），所以这条死条目暂时留着：没有任何代码引用它，不影响运行；以后正式重建归档时会清掉）
- **代码** `Source/ed3e/cube_ui.{hpp,cpp}`：
  - `IsCubeOpen`、`OpenCubePanel()`（打开时先关掉角色/任务/仓库/商店/佣兵面板，并懒加载 `data\cube.clx`）、`CloseCubePanel()`、`DrawCubePanel()`
  - 位置：`GetCubePanelRect()` 用 `GetMainPanel()` 算——水平居中、竖直居中于主面板上方的视野区，绘制和点击用同一个函数，不会出现"看得到点不着"
  - 按钮文字用游戏自己的文本渲染（`DrawString` + `"Combine"`，中文"合成"），所以跟随语言设置
- **接线**：
  - `stores.cpp`：`StartSmith()` 两种商店界面（`VisualGrid` 与列表）各加一行"合成"（列表模式行号 20、离开顺延到 22；可视模式行号 14、离开 16），`CurrentItemIndex` 同步；`SmithEnter()` 加对应分支 → `ActiveStore = TalkID::None; OpenCubePanel();`
  - `engine/render/scrollrt.cpp`：其它面板画完之后 `if (IsCubeOpen) DrawCubePanel(out);`
  - `diablo.cpp`：左键链里加一支——面板内点击被吞掉（配方还没有），点外面关闭；`PressEscKey()` 里 ESC 关闭；`ClosePanels()` 也关它（开别的面板时不会残留）
  - `Source/CMakeLists.txt`：加 `ed3e/cube_ui.cpp`
- **翻译**：新增 `Combine` → "合成"（`zh_CN.mo` 2448 条）
- **验证**：编译通过；从归档里把 `data\cube.clx` 抽出来用 `tools/clx_tool.py decode` 还原成 PNG，与生成源一致（尺寸 176×246、格子与按钮都在）；客户端能正常启动（进程存活、无启动崩溃日志）。**面板本身的显示还没在游戏里看过**（自动进城镇这一步这几天不稳定，日志一直是空的），下一轮做配方时会一起截图确认
- **第二轮：把交互接上**（用户要求"合成能点击、物品能放进格子"）
  - 格子内容放在 `cube_ui.cpp` 的内部数组 `CubeItems[12]`，**不进存档**。因此关闭窗口时会把格子里的物品自动放回背包（`AutoPlaceItemInInventory`），放不下的留在格子里并**拒绝关闭**、提示"背包放不下格子里的物品"——宁可关不掉也不丢东西
  - 拿取/放置沿用仓库那套 `HoldItem` 机制：空手点格子 → 拿在手上（`NewCursor` + 拾取音效）；手上有东西点格子 → 放进去，格子非空就互换。格子的判定用 `SlotAt()`，几何参数（网格原点 22,26、格子 40、间隔 6）与美术生成器一一对应
  - 物品绘制：`GetInvItemSprite(item._iCurs + CURSOR_FIRSTITEM)` + `DrawItem()`，按 `ClxDraw` 的左下角锚点算到格子正中（28×28 的物品居中在 40×40 的格子里），凹槽点也一起画
  - 悬停提示：`CubePanelHover()` 在 `cursor.cpp` 的 `CheckPanelsAndFlags()` 里挂上，直接复用 `Ed3eItemTooltip()` / `PrintItemDetails()` / `PrintItemDur()`，和仓库/背包的提示一致
  - 按钮：`CubeButtonRect` 命中后调 `TryCraft()`；**目前只有一条临时配方**——三颗同色同阶宝石 → 同色高一阶（`IDI_GEM_CHIPPED_RUBY + index + 5`），成功播放 `SpellRepair` 音效，失败提示"这些物品无法合成"（等用户的配方表来了替换这一条）
  - 翻译新增两条（失败提示、背包放不下），`zh_CN.mo` 2450 条
  - 自检加了一项 `Ed3eCubeSelfCheck()`：12 个格子的中心点必须解析回同一个格子；三颗同色碎裂红宝石必须合成出一颗裂开的红宝石且三格清空；三颗不同色的宝石必须**不**成立。实跑日志 `PASS combine window (slots and the three gem recipe)`，全部 30 项自检 `0 failure(s)`
- **第三轮：格子按暗黑一的真实占位**（用户指出"武器纵 3 格、衣服横 2 纵 3，不是啥都是 1 格"）
  - 面板美术重画：格子改成 **28×28、间距 1px（pitch 29）**，和背包/仓库一个规格；面板从 176×246 缩到 **126×172**（`tools/make_cube_panel.py` 里 `CELL=28 / PITCH=29`，按钮挪到 `{20,139,86,22}`）
  - 数据结构从"12 个固定槽"改成 `std::vector<Item>`：每件物品用 `item.position` 记**左上角格子坐标**，占位来自 `GetInventorySize(item)`（短剑 1×3、锁甲 2×3、宝石 1×1……）
  - 放置规则：`FitsAt(item, at)` 检查目标矩形是否越界/重叠；点的那格放不下就 `FindFreeSpace()` 找第一个空位；都没有则提示"格子里没有空位了"（翻译新增）。拾取会整块清掉（向量里删掉这一件）
  - 绘制：按占位逐格画 `InvDrawSlotBack()`（和仓库一样，能看出物品占了哪几格），物品图按 `28×占位` 居中贴到占位底边
  - 自检扩成：格子几何往返；**1×3 的短剑**放在 (0,0) 后必须挡住它那一列、(1,0) 仍空；**2×3 的锁甲**在剑左边时 (0,0) 放不下、(1,0) 放得下；三颗同色宝石合成；三颗不同色不合成。实跑 `PASS combine window (cells, a 1x3 sword, a 2x3 armour, the three gem recipe)`
- **第四轮：放物品按"点哪放哪"**（用户反馈"放这里理应可以放，自动放到左上角去了"）
  - 原因：原来的 `FindFreeSpace()` 在点中的位置放不下时，直接扫全表返回**第一个空位**，也就是左上角
  - 改成 `PlacementFor(item, clicked)`：**以点中的格子为锚点**，先按占位把锚点夹回网格内（1×3 的点最后一行 → 上移一格；2×3 的点最右列 → 左移一格，被点的格子一定落在物品底下），锚点能放就放；被占了才以锚点为中心**一圈圈向外找最近的空位**，找不到才提示没空位。绝不跳到远处角落
  - 自检加了三条断言：2×3 装备点 (2,3) 必须落在 (1,1)、点 (2,0) 必须落在 (1,0)、点 (0,0) 才落在 (0,0)；短剑占住第 0 列后再点 (0,0) 放装备，必须落在 (1,0)（紧挨着），而不是角落。实跑全部 PASS，`0 failure(s)`
  - 另：把归档里的 `data\cube.clx` 抽出来解码核对过，右框是完整的（126×172，四周都有金边），面板本体的宽度/位置代码也一致；用户第一张图里格子偏大、右边被切，是**上一版（40px 格子、176 宽）**的画面
- **第五轮：正式的合成公式**（用户给的规则）
  - 判定改成"**三件完全相同的物品**"（`IDidx` 全等、恰好 3 件）再按种类分派：
    - **宝石**：同色同品质 3 颗 → `IDI_GEM_CHIPPED_RUBY + index + 5`（同色高一品质）；`tier index/5 >= 4`（完美）拒绝
    - **符文**：同级 3 颗 → `Ed3eRuneItemTableIndex(runeIndex + 1)`（`Ed3eRuneIndex(item)` 取 0..11，`RuneCount - 1` = 米伦/12 级拒绝）
    - 其余（混色宝石、混级符文、宝石+符文、数量不对）一律失败
  - 符文表在 `itemdat.tsv` 里的顺序核过是 阿尔/恩/伊斯/奥姆/沃尔/伦/凯尔/祖尔/萨恩/维尔姆/佐拉克/米伦（193..204），和用户表一致；`Ed3eRuneItemTableIndex(i) = IDI_RUNE_AR + i` 所以"下一级"就是 `+1`
  - 自检扩到 6 组断言：3 碎裂红宝石 → 裂开红宝石；3 完美红宝石 → 拒绝；3 阿尔 → 恩；3 米伦 → 拒绝；阿尔+阿尔+恩 → 拒绝；阿尔+宝石+宝石 → 拒绝
  - 实跑日志（测试版进城镇自动跑）：`PASS combine window (cells, a 1x3 sword, a 2x3 armour, three gems, three runes)`、`done, 0 failure(s)`
- **第六轮：两个交互 bug**（用户反馈）
  - **格子里的物品不显示提示**：原因是 `CheckCursMove()` 的顺序——合成窗口的位置横跨右半屏，`CheckPanelsAndFlags()` 里 `invflag && GetRightPanel().contains()` 会先命中（背包已开），直接 `return true` 走掉；而且我的悬停分支放在链尾又不返回值，`CheckCursorActions()` 随后会把 `InfoString` 用光标下的地面物品/怪物覆盖掉
    - 修法：把合成窗口的悬停判定提到 `CheckPanelsAndFlags()` **最前面**（紧跟 `DoomFlag`），命中就 `CubePanelHover()` 并 `return true`，世界层不再抢信息框
  - **左键同款问题**：`diablo.cpp` 的左键链里 `invflag && GetRightPanel()` 也在合成窗口之前，点窗口右半边会走成"背包点击"（这也是之前"点右边结果不对"的根源之一）
    - 修法：合成窗口的分支提到链首（任务日志/文字框之后、角色面板之前），窗口内点击整块归合成窗口，点外面关闭
  - **打开合成没开背包**：`OpenCubePanel()` 现在跟酒馆女老板开仓库那样同时 `invflag = true`（手柄模式还会 `FocusOnInventory()`）；关闭时若背包放不下物品而拒绝关窗，也会强制把背包打开，保证能手动取东西
  - 自动化验证：测试版进城镇自检仍 `0 failure(s)`（含合成公式 6 组断言）；提示框与"背包同时打开"属于鼠标交互，自检覆盖不到，由用户实机确认
- **第七轮：合成窗口和背包的点击归属**（用户反馈"点背包把背包关了"）
  - 原因：上一轮把合成窗口的分支提到左键链最前面并写成"点击窗口外就关窗"，于是**点背包任何地方都会被窗口吃掉一次**（先关窗口、背包没收到点击）；同时 `invflag` 有 3 个关法（`I` 键、底部背包按钮、`CloseInventory()`），其中只有 `CloseInventory()` 走统一路径，另两个直接改 `invflag`，导致窗口和背包会出现"只剩一个"的状态
  - 修法：
    - 左键链里合成窗口改成**只认领自己那块矩形**：`IsCubeOpen && CubePanelHandleClick(MousePosition)`，命中才处理（按钮/格子），没命中就继续往下走，背包照常收到点击；合成窗口**不再因为点了背包而关闭**，只有点到世界（`LeftMouseCmd` 那一支）才关
    - 三处关背包全部同步关窗口：`CloseInventory()`（含按 ESC/开别的面板的路径）、底部背包按钮 `PanelButtonInventory`、`I` 键 `InventoryKeyPressed`
    - 关窗口时若格子里的东西放不回背包，仍会强制 `invflag = true` 把背包打开，保证能手动取
  - 自检 `0 failure(s)` 不变；点击归属属交互层，由用户实机确认

### 2026-12-06 下午（版本号 1.0test2；符文之语 18 种）

- **版本号**：`Source/diablo.cpp` 的 `Ed3eVersion` 从 `1.0test1` 改成 `1.0test2`
- **符文之语**：新表 `符文之语.xlsx`（18 条）。规则按用户要求实现：孔数必须**刚好相等**（3 孔装备做不出 2 孔词条）、符文**顺序**必须一致、装备类型必须匹配、**孔里不能有宝石**；成型后**装备名直接改成符文之语的名字**
  - 数据表在 `ed3e/runes.cpp` 的 `RuneWords[]`（`static_assert` 钉住表长 = `RuneWordCount` = 18）：`{名字, 孔数, 顺序[3], 装备类型掩码, RuneBonus}`
  - 装备类型掩码：斧/剑/棍棒 = Sword|Axe|Mace，弓 = Bow，法杖 = Staff，盔甲 = Light/Medium/HeavyArmor，头盔 = Helm，盾牌 = Shield
  - **棍棒（Mace）之前根本不能镶**：`IsWeaponType()` 里只有 Sword/Axe/Staff/Bow，漏了 Mace，而词条表里三条是"斧头/剑/棍棒"。现在补上 `ItemType::Mace`，棍棒既是可镶武器，也走武器列；`更新日志.md` 的装备列表同步成"剑 / 斧 / 棍棒 / 法杖 / 弓 / 盾 / 铠甲 / 头盔"
  - **词条效果取代基础符文，不是相加**（用户明确：表里已经把基础符文算进去了）：判定成型时先 `Ed3eRevertRuneBonuses()` 把这几颗符文已经烧进物品字段的加值减回去（数值字段逐个减、`_iMaxDur/_iDurability` 减回、`_iSplLvlAdd` 减回、充能减回，符文设置过的标志位清掉——白装没有前缀/后缀，所以这些位只可能来自符文），再 `Ed3eApplyRuneWordBonus()` 上词条值。玩家级汇总（吸血/吸魔/对亡灵/对恶魔）在有词条时**直接返回词条值**，不再加符文
  - **判定时机**：`Ed3eTryInsertSocketContent()` 塞进符文并结算完这颗符文之后调 `TryFormRuneWord()` → `Ed3eFindRuneWord()` 逐条比对（孔数 → 类型 → 每颗符文的下标；宝石槽的 `Ed3eSocketRune()` 返回 -1，天然不匹配）。`Ed3eSetSocketRune()`（测试/手工用）也走同一条路
  - **存储**：词条编号 1..18 放在 `dwBuff` 的 **bits 25..29**（5 位，原本空着；`Ed3eSaveSockets()` 的掩码只动 5..24，所以词条位不会被清）。老存档这几位是 0，不受影响
  - **读档自愈**：`Ed3eLoadSockets()` 末尾按孔里的内容重新求一次词条编号（`Ed3eStoreRuneWordIndex(item, Ed3eFindRuneWord(item))`），所以即使词条位丢了也能恢复名字与效果
  - **只结算一次**：读档重建时 `Ed3eApplySocketBonuses()` 若发现词条，就**只**上词条（不再逐颗上符文），仍由 `ItemSpecialEffect::SocketBonusApplied` 守着
  - **名字**：`Ed3eUpdateSocketName()` 先看词条编号，有词条就直接把 `_iIName` 写成词条名（中文名直接存在表里，Windows 构建开着 `/utf-8`）
  - **提示**：成型后 `Ed3eSocketBonusLines()` 只列词条自己的效果（不再逐颗列符文）
- **`RuneBonus` 新增的字段**（符文之语需要，单颗符文没用到）：`damagePercent`（`_iPLDam`，引擎里是百分比）、`demonDamagePercent`、`lightningMin/Max`（`_iLMinDam/_iLMaxDam` + `LightningDamage` 标志）、`indestructible`（`_iMaxDur = DUR_INDESTRUCTIBLE`）
- **对恶魔伤害**：没有加新的 `Player` 字段（避免结构体布局变动），改成按需扫描：`Ed3eSocketDemonDamagePercent(item)` 从物品的 word 位取词条值，`Ed3ePlayerDemonDamagePercent(player)` 扫双手武器，近战在 `PlrHitMonst()` 的 `MonsterClass::Demon` 分支、箭在 `MonsterMHit()` 的弓箭物理分支里加百分比
- **提示文字**：新增 3 条翻译（`{:+d} To Hit`、`{:+d} Magic`、`+{:d}% Damage vs demons`），并让光照半径走原有的正负两种写法（庇护的 -40%），攻击速度/打击恢复四档都补上了提示分支（之前只写了 Fastest，萨恩改成 Faster 后会漏显示）
- **自检**：新增三项——En+Ar 在 2 孔剑上必须成型为 1 号词条（且命中是词条的 100、光照是词条的 2，证明符文值被替换掉）；反序 / 3 孔 / 两符文+一颗宝石三种情况都**不得**成型；棍棒必须能镶且走武器列
- **18 条词条全量验证**（测试版进城镇自动跑，日志逐条记录）：`RunSelfCheck()` 现在遍历 `Ed3eRuneWordCount()`，对每条词条
  - 在它允许的**每一种**装备类型上（斧/剑/棍棒三条各跑 3 种，其余各 1 种）按顺序插满符文，校验：词条编号等于预期、`_iIName` 等于词条名、**物品的每个加成字段都等于"基础物品 + 只加词条值"**（`SameSocketBonusFields()`，这直接证明基础符文被替换掉而不是叠加）、玩家级汇总（吸血/吸魔/对亡灵/对恶魔）等于词条值
  - 再校验三种反例都**不**成型：换了不属于词条的装备类型、前两颗符文对调（疾风是 En+En，跳过）、孔数多一孔
  - 实跑结果：`rune words 18 checked, 0 failed`，18 条全部 PASS（断罪/荣锋/蚀骨/疾风/准羽/猎影/雷纹/梦呓/回响/铁壁/磐石/雄心/晨曦/洞悉/守望/誓约/壁垒/庇护），另外前面 11 项既有自检也全 PASS
  - 为这轮验证新增的只读接口：`Ed3eRuneWordCount()`、`Ed3eRuneWordSocketCount()`、`Ed3eRuneWordRuneAt()`、`Ed3eRuneWordTypeMask()`
  - 顺带修掉一个只有这种"完整重算"才会暴露的 bug：词条成型时要撤回符文加值，但**充能**原先只在 `sign > 0` 分支里加、撤回时没减，回响（+5 充能）会多出 5 点。现在撤回分支也按同样的条件减回去

### 2026-12-06 下午（版本号 1.0test1；白色法杖的来源查清）

- **版本号**：`Source/diablo.cpp` 的 `Ed3eVersion` 从 `0.3` 改成 `1.0test1`（主菜单与窗口标题显示 `ed-3e v1.0test1`）。两个日志一并去掉"测试版"字样，`更新日志.md` 统一成 `## v1.0`
- **白色法杖**：会出，但都不是白板。法杖的生成全在 `GetStaffSpell()`（基座代码，和上游一致，我们没改过）：
  - **75% 走"给法术"**：随机一个法术 + 充能 + 魔法需求，然后 `GetStaffPower()` → `GetStaffPrefix()` 加前缀。`GetStaffPrefix` 在 `onlygood == false`（普通怪掉落、宝箱里的非"好东西"）时**九成直接返回"没有前缀"**，`_iMagical` 就停在 `ITEM_QUALITY_NORMAL` —— 名字是"短杖 of 火焰弹"、**白色字**、有充能、能放法术
  - **25% 走"给前缀/后缀"**：`GetItemPower()` 正常都能选到（`item_prefixes.tsv` 里 `Spider's`、`magic`、`readiness` 等 minLvl 就在 1），所以是蓝的。只有**物品等级 0**（`SetupBaseItem` / `CreateMagicItem` 的 `SetupAllItems(..., lvl = 0, ...)` → `GetItemBonus(item, 0, 0, ...)`，也就是城镇里生成）才会一个都选不到，那时才是真正的白板法杖
  - 所以：地牢里掉落的白名法杖 = **有法术、没前缀**；纯白板法杖要物品等级 0 才出，正常流程（怪物掉落按怪物等级、箱子/桶/武器架/尸体按地牢等级）碰不到，不需要改代码
  - 和凹槽系统的交集：`Ed3eRollSockets()` 只认 `ITEM_QUALITY_NORMAL`，所以这些白名法杖有 1/3 概率带凹槽、可以镶宝石。`Ed3eIsSocketable()` → `IsWeaponType()` 现在含 `Sword / Axe / Staff / Bow`（弓是下面那次补进去的）

### 2026-12-06 下午（弓也算可镶嵌武器）

- `ed3e/sockets.cpp` 的 `IsWeaponType()` 加上 `ItemType::Bow`：白色（普通）的弓从此和剑 / 斧 / 法杖一样，有 1/3 概率带 1~3 孔，商店里的白弓同样会带。`更新日志.md` 的类型列表同步成"剑 / 斧 / 法杖 / 弓 / 盾 / 铠甲 / 头盔"
  - 盾牌 / 铠甲 / 头盔的判断没动。`IsWeaponType()` 同时决定"哪些装备能带孔"和"宝石按武器列生效"，所以弓加进去后整条武器列都生效：
    - 红宝石 / 黄宝石的元素伤害：`ProcessArrow()` 里本来就有"普通箭命中后按武器元素伤害再炸一下"的逻辑（早先给镶嵌系统加的），弓带孔后自然生效
    - 钻石的对亡灵伤害：`MonsterMHit()` 对箭已经算 `player._pIDamVsUndead`，镶钻石有效
    - 紫水晶的命中：走 `GetRangedPiercingToHit()` → `_pIEnAc`，远程命中吃得到
    - 骷髅的偷取：`_pILifeSteal / _pIManaSteal` 原来只在近战结算（`PlayerDamageMonster()`），弓是远程吃不到；后来单独抽成 `ApplyWeaponSteal()` 并接到箭上（见下一条）
  - 老存档里已有的弓不会追溯长孔：孔数在物品生成时按种子掷出，读档只恢复已经存下来的孔数

### 2026-12-06 下午（偷取吃到箭上，三处结算合并成一份）

- 骷髅宝石的偷取原来只在近战结算里（`PlrHitMonst()` 中的 `_pILifeSteal / _pIManaSteal`），弓是远程，镶骷髅等于白镶。整段抽成 `ApplyWeaponSteal(Player &player, int dam)`：声明在 `player.h`，定义在 `player.cpp` 的匿名命名空间**之外**（`missiles.cpp` 也要调；一开始放进匿名命名空间，链接和重载都炸了）
  - `MonsterMHit()`（箭命中）：只在 `missileData.isArrow() && damageType == DamageType::Physical` 时调用。火 / 雷箭命中后爆的那一下是第二次命中、伤害类型是火 / 雷，所以不会重复偷
  - `PlrHitMonst()`（近战）：原来的七十行换成一次调用，逻辑一字未改
  - `MercenaryAttack()`（佣兵近战）：原来自己写了一份简化版（只有 3% / 5% / 随机，没有宝石的精确比例、也没有吸魔），一并改成调用 `ApplyWeaponSteal()`。佣兵镶骷髅现在同样吃得到精确比例和吸魔，佣兵射箭也吃得到
  - `MissileDamageSource()` 的返回类型从 `const Player &` 改成 `Player &`，`MonsterMHit()` 的第一个参数同步改成 `Player &`：偷取要改血量，必须能写
  - 联机：偷取和伤害走同一个守卫（`&player == MyPlayer || !IsPlayerInSlotList(player)`），只在拥有者的客户端应用，远端玩家不会被本地重复回血
  - 伤害单位：`dam` 在调用点是 26.6 定点（`dam <<= 6` 之后、抗性削减之后），和近战那边完全一致，所以百分比计算不用改
- `更新日志.md` 的骷髅那条补一句"近战、弓、佣兵手上的武器都一样生效"

### 2026-12-06 下午（符文：12 颗，和宝石同一套凹槽）

**数据与美术**
- `itemdat.tsv` 追加 12 行（索引 193..204，`IDI_RUNE_AR`..`IDI_RUNE_MYRREN`），`Misc` / `Unequippable` / `dropRate 0`，价值按阶位 1000 / 3000 / 9000。索引必须和 `_item_indexes` 对齐：宝石是 168..192，符文接在后面
- `itemdat.h`：`ICURS_RUNE_AR = 227`..`ICURS_RUNE_MYRREN = 238`。这 12 个值原本是 `ICURS_EXTRA_1..12`（预留槽），现在改名占用，剩下的 `ICURS_EXTRA_13..28`（239..254）还是空的；新增 `RuneCursorGraphics[]`（做法和 `GemCursorGraphics[]` 一样）
- `itemdat.cpp` 的 `ParseItemCursorGraphic` 增加 `RUNE_AR`..`RUNE_MYRREN`；`EXTRA_1..12` 的映射删掉
- 美术：`tools/make_gem_sprites.py` 扩成"宝石 + 符文"一起出图。用户的 12 张图是 28×28，GIF 带透明底（第 1 张是 JPG 白底），先用 `tools/art_src` 下的脚本压平成白底 JPG（`rune_ar.jpg` 等 12 个），再走原来的洪水填白 + 调色板映射，写进同一个 `objcurs2.cel`（帧号 = ICURS − 168，符文落在 59..70 帧）。现在这张表 37 张图，文件 17437 字节
- `assets/data/inv/objcurs2.cel` + `objcurs2-widths.txt` 重新生成后，临时放进 `assets/mpqfiles/data/inv/` 交给 `tools/repack_assets.py`（它只替换归档里已存在的同名文件），打包完把临时副本删掉，仓库里仍然只有 `assets/data/inv/` 那一份
- `items.cpp` 的 `GemItemAnimInitializer` 也遍历 `RuneCursorGraphics`：地上的符文用戒指的翻滚动画和拾取音效，和宝石一致

**凹槽：一个槽要么宝石，要么符文**
- 内存里 `Item::_iSockGems[i]` 的最高位（0x80）表示"这个槽是符文"，低 5 位是索引 + 1（宝石 1..25，符文 1..12）。这样不用给 `Item` 加新字段（改结构体要全量重编，风险大）
- dwBuff 里：低 5 位照旧存索引，**bits 22..24** 每个槽一位符文标志。老存档这三位是 0，读出来就是宝石，**v0.3 / 1.0test1 的旧档完全兼容**
- `Ed3eSocketGem()` 遇到符文槽返回 -1，`Ed3eSocketRune()` 反之；`Ed3eSocketHoldsRune()` / `Ed3eHasFilledSockets()` 配套。`items.cpp` 的 `Item::getName()` 原来用 `Ed3eHasGems`，改成 `Ed3eHasFilledSockets`
- `Ed3eTryInsertGem()` 改名 `Ed3eTryInsertSocketContent()`：手里的东西是宝石或符文都进同一个槽；`inv.cpp` 的"拖到装备上镶嵌"判断同步
- `Ed3eUpdateSocketName()`：有符文叫"镶上符文的{:s}"（`Runed {:s}`），只有宝石还是"镶上宝石的{:s}"；两者都进 `_iIName`
- `Ed3eLoadSockets()` 按符文标志校验范围（符文 1..12 / 宝石 1..25），越界清零
- 测试用 `Ed3eSetSocketRune()`（公开）：把符文塞进指定空槽并结算，自检和以后的手工测试都用它

**效果映射**（`ed3e/runes.cpp`，`RuneBonus` 结构 + 两张表，武器列 / 其他列）
| 符文 | 武器 | 引擎落点 | 其他 | 引擎落点 |
|---|---|---|---|---|
| 阿尔 | +20% 光照 | `_iPLLight += 2`（引擎按 ×10 显示成 +20%） | 同左 | 同左 |
| 恩 | +20 命中 | `_iPLToHit += 20` | +10 护甲 | `_iAC += 10`（平值，不是 `_iPLAC` 的百分比） |
| 伊斯 | +50% 对亡灵 | `Ed3eSocketUndeadDamagePercent()` 汇总 | -2 受伤 | `_iPLGetHit -= 2` |
| 奥姆 | +50 耐久上限 | `_iMaxDur/_iDurability += 50`（不可破坏的不吃） | 同左 | 同左 |
| 沃尔 | 反击 | `ItemSpecialEffect::Riposte`（新位，见下） | 快速格挡 | `FastBlock` |
| 伦 | +3 充能 | `_iMaxCharges/_iCharges += 3`，只对**本来就有法术**的装备生效 | 陷阱减半 | `HalfTrapDamage` |
| 凯尔 | +7 力量 | `_iPLStr` | +7 敏捷 | `_iPLDex` |
| 祖尔 | +2 法术等级 | `_iSplLvlAdd` | 攻击者 1-3 | `Thorns` |
| 萨恩 | 极速攻击 | `FasterAttack` | 极速打击回复 | `FasterHitRecovery` |
| 维尔姆 | 5% 吸魔 | `Ed3eSocketManaStealPercent()` 汇总 | +50 法力 | `_iPLMana` |
| 佐拉克 | 5% 吸血 | `Ed3eSocketLifeStealPercent()` 汇总 | +50 生命 | `_iPLHP` |
| 米伦 | +10 全属性 | `_iPLStr/Dex/Mag/Vit` | +10 全抗 | `_iPLFR/LR/MR` |
- 这些 flag 引擎里本来就有（`ItemSpecialEffect` 的 Thorns / FastBlock / HalfTrapDamage / Fastest* 都在 `monster.cpp`、`player.cpp`、`missiles.cpp` 里有实现），所以没用新机制
- 三个"玩家级"数值（对亡灵伤害、吸血、吸魔）和宝石一样走 `CalcPlrItemVals()` 的汇总，不写进物品字段；其余全部烧进物品字段，靠 `SocketBonusApplied` 位保证只结算一次
- 恩的 +50% 按用户决定取 **+20 命中点**（引擎里命中本来就是百分比点数，+50 会直接顶到 95% 上限）
- 伦的充能对没有法术的武器无效，`Ed3eSocketBonusLines()` 里也把这条提示过滤掉了，免得显示一个不存在的效果

**沃尔的武器列：从 Thorns 改成真正的"反击"**（用户发现武器上印出"攻击者受到 1-3 点伤害"，核查后改掉）
- 先核查了 `Thorns` 到底是什么：`ItemSpecialEffect::Thorns` 在 `MonsterAttackPlayer()`（`monster.cpp`）里，玩家被怪物**近战打中并掉血之后**给怪物 `GenerateRnd(3)+1` 点伤害并触发受击/死亡。也就是说它是"挨打时反伤"的被动，跟"你打别人"无关
- 用它的是三件暗金：`The Protector`（短棍，THORNS 1-3）、`Fool's Crest`（头盔）、`Ring of Engagement`（戒指），数据在 `unique_itemdat.tsv`。原版确实把它放在一把法杖上，但那是**暗金专属**，而且本质仍是"被击中时触发"
- 我们的设计表里沃尔武器列写的是"反击目标"，和祖尔其余部位列的"攻击者受到 1-3 伤害"是两条不同的词条；第一版为了省事把两列都接到了 `Thorns` 上，于是武器上也印出了那句话 —— 这是错的
- 现在：`ItemSpecialEffect::Riposte = 1 << 12`（第 12 位原本空着；7/8/10 位也还空着），`Ed3eRuneWeaponBonus(4)` 用它代替 `Thorns`
- 行为：`MonsterAttackPlayer()` 里，玩家挨完这一下之后，如果身上带 `Riposte`（武器上的沃尔）、玩家没死、怪还活着，就调 `PlayerRiposte()` → `PlrHitMonst()` —— 就是"点一下怪物"跑的同一个函数，所以命中骰、伤害、宝石偷取、受击动画、经验归属全都是正常那一套；`PlrHitMonst()` 不会反过来打玩家，所以没有递归
  - `player.h` 加了一个 `struct Monster;` 前向声明和 `PlayerRiposte()` 的声明（纯声明，不改任何结构体布局）
  - 多颗沃尔不叠加：它是标志位，一次挨打只还击一次
- 提示：`strikes back at a monster that hits the player` → 中文"反击目标（被打中时还击一次）"；`ed3e-zh_CN-extra.po` +1 条，`zh_CN.mo` 2444 条
- 自检加一项：沃尔在武器上必须带 `Riposte` 且**不带** `Thorns`
- 另外顺手确认了另一件事：**祖尔在武器上显示的是"+2 法术等级"**（`_iSplLvlAdd`），不会显示那句话；武器上出现"攻击者受到 1-3 点伤害"只可能来自第一版的沃尔，改完就不会再出现

**第二遍逐格核对（用户要求"不要偷懒"）：又抓到两处**
- 用户提醒后把 `符文.xlsx` 重新整本 dump 了一遍（值 / 公式 / 批注 / 隐藏表 / 合并单元格，12 行 × 5 列，没有批注也没有别的数据），然后**每一格对着引擎的实际字段含义**重查，发现两处把"字面像"的东西接错了：
  1. **恩的其余部位"+10 护甲"接错了字段**：第一版写的是 `_iPLAC`，而 `_iPLAC` 在引擎里是**百分比**（`GetBonusAC()` = `_iAC * _iPLAC / 100`，前缀 `IPL_ACP` 用的就是它）。结果"+10 护甲"实际变成"这件装备自身护甲的 +10%"——头盔 15 护甲只加 1 点，短盾 3 护甲只加 1 点。表里写的是"+10护甲"（没有 %，和"+50耐久度"一样是平值），所以改成直接加在物品自身护甲 `Item::_iAC` 上，现在打开物品是"护甲: 13"这种 +10，玩家 AC 也 +10。存档里 `_iAC` 是逐字段存的（`loadsave.cpp` 的 `LoadItemData`），不会因为读档丢
  2. **萨恩的"极速"接错了档位**：引擎的攻击速度/打击恢复各四档，游戏自带中文是 **快速 = Quick / 更快 = Fast / 极速 = Faster / 最快 = Fastest**（`zh_CN.po` 里 `quick attack` / `fast attack` / `faster attack` / `fastest attack` 的现成译文）。表里写"极速攻击速度""极速打击恢复"，对应的是 **`FasterAttack` / `FasterHitRecovery`**，第一版直接给了最高的 `Fastest*`。现在改成 Faster 档，提示文字也正好是游戏里的"极速攻击 / 极速打击回复"
- 其余 22 格重新对过，确认无误：光照半径（`_iPLLight` 2 = 游戏显示 +20%，因为引擎按 ×10 显示百分比）、命中（`_iPLToHit` 是百分点）、对亡灵伤害（玩家级百分比汇总）、耐久（`_iMaxDur/_iDurability` 平值）、反击（新 `Riposte`）、充能（`_iMaxCharges/_iCharges`）、力量/敏捷/生命/法力/全属性/全抗（`_iPLStr/_iPLDex/_iPLHP/_iPLMana/_iPLFR-LR-MR`）、-2 受伤（`_iPLGetHit` 平值）、快速格挡（`FastBlock`）、陷阱减半（`HalfTrapDamage`）、攻击者 1-3（`Thorns`）、偷取 5%（`_pI*Steal` 精确百分比）、技能等级（`_iSplLvlAdd`）
- 自检因此再加两项：恩在盾上必须是 `_iAC` +10 且 `_iPLAC` 保持 0；萨恩在武器/盾上必须是 `Faster*` 且**不带** `Fastest*`。这样下次再有人把这两类字段接错，进城镇就会在日志里报 FAIL

**掉落**（`Ed3eTryDropRune()`，接在 `SpawnLoot()` 里宝石之后，独立掷一次）
- 第一层（basis points，100 = 1%）：普通 小怪 10..20 / 暗金 100..200；噩梦 20..50 / 200..400；地狱 50..100 / 400..600。区间内按"怪在本难度里的深度"线性插值，和宝石掉落同一套 `ProgressInDifficulty()`
- 第二层阶位权重（‰）：普通 900/100/0，噩梦 650/320/30，地狱 380/480/140；同阶四颗平分
- 玩家随从、`T_NODROP` 的怪不掷；联机用主机难度（和宝石一致）

**其它**
- 翻译：`ed3e-zh_CN-extra.po` 增加 17 条（12 个符文名字 + `+{:d} Durability`、`+{:d} Spell Charges`、`+{:d} Spell Levels`、`+{:d}% To all Resistances`、`Runed {:s}`）。能在原版目录里复用的就直接复用原 msgid（`attacker takes 1-3 damage`、`fast block`、`absorbs half of trap damage`、`+{:d}% light radius`、`{:+d} to all attributes`、`{:+d} damage from enemies`），免得同一句话两种译法。`zh_CN.mo` 2443 条
- 测试版：F7 现在除了"带孔白剑 + 一颗宝石"也会给一颗随机符文；`RunSelfCheck()` 增加两项（符文进槽 / 读档往返 / 吸血汇总；符文加成只结算一次）
- `Source/CMakeLists.txt` 增加 `ed3e/runes.cpp`

### 2026-12-06 夜间（合成窗口：药剂配方）

- 用户给出两条二代方块药剂配方，加到 `TryCraft()`：
  - **1 小红（`IDI_HEAL`）+ 1 小蓝（`IDI_MANA`）+ 任意一颗宝石（任意颜色/品质）= 1 小黄（`ItemMiscIdIdx(IMISC_REJUV)`）**：这条是**混合**配方，先于"三件相同"的判定；宝石用 `IsEd3eGemItem()` 判定（25 种全收）
  - **3 小黄 = 1 大黄（`ItemMiscIdIdx(IMISC_FULLREJUV)`）**
  - 药剂用的是 `IMISC_REJUV` / `IMISC_FULLREJUV` 的 `ItemMiscIdIdx()`，因为 `itemdat` 里这两种药水没有独立的 `IDI_` 枚举名
  - 其余判定（三颗同色同品质宝石、三颗同级符文、完美/米伦拒绝）不变；两个红药 + 宝石这种凑数组合仍然不成立
- 自检加了三组断言：红+蓝+宝石 → 必须出小黄；3 小黄 → 必须出大黄；红+红+宝石 → 必须不成立。实跑 `PASS combine window (...)`, `0 failure(s)`

### 2026-12-06 夜间（删除全部差词缀 / 诅咒）

- **需求**：用户要求"删除所有差词缀（减属性/诅咒）"
- **判定规则**：按 `power` 判断而不是表里的 `useful` 列 —— 凡是 `*_CURSE`（TOHIT_CURSE / DAMP_CURSE /
  TOHIT_DAMP_CURSE / ACP_CURSE / MANA_CURSE / GETHIT_CURSE / STR_CURSE / DEX_CURSE / MAG_CURSE /
  VIT_CURSE / ATTRIBS_CURSE / LIFE_CURSE / DUR_CURSE / LIGHT_CURSE / AC_CURSE）以及 `NOMANA`（corruption）都删
  - 原版数据把 **`Sharp`（TOHIT_DAMP：加伤害 + 少量命中）的 `useful` 标成了 false**，但它其实是加属性的，
    所以**保留**；如果按 `useful` 删会误删它
- **做法**：`tools/remove_curse_affixes.py` 直接从 `assets/txtdata/items/item_prefixes.tsv` / `item_suffixes.tsv`
  里删掉 30 行（12 → 剩 72 条前缀表行、19 → 剩 76 条后缀表行，含表头）
  - 这两张表在运行时是 `ItemPrefixes` / `ItemSuffixes`，`SelectAffix()` 线性遍历，**没有按位置索引**
  - 物品存的是词缀的 power（`_iPrePower` / `_iSufPower`）和算好的数值，名字在建物品时就写进了 `_iIName`，
    所以老存档里的诅咒装备不受影响
  - 顺带的好处：`SelectAffix()` 里的 `onlygood` 分支已经形同虚设（表里全是好词缀），但参数保留不动，避免扩散改动
- **自检**：新增一项 `no cursed affixes`，遍历 `ItemPrefixes` / `ItemSuffixes`，用 `magic_enum::enum_name` 检查
  power 名是否以 `_CURSE` 结尾或等于 `NOMANA`，期望 0 条。实跑：
  `PASS no cursed affixes (72 prefixes, 76 suffixes, cursed 0)`、`done, 0 failure(s)`
  - 注意：第一次跑时忘了重新打包，游戏读的是归档里的旧表（83/95、29 条诅咒）→ 自检 FAIL，正好证明这条断言有效；
    重新 `repack_assets.py` 后 PASS
- **文档**：`docs/词缀表.md` 重新生成 —— 第一节是现役的 72 + 76 条全部加属性词缀，第二节列出**被删除的 30 条**及各自原效果；
  被删行另存 `docs/removed_curse_affixes.tsv`

### 2026-12-06 夜间（删除幽灵暗金 Lightforge）

- **问题**：`unique_itemdat.tsv` 里有一条 `Lightforge`，基础物品标记是 `LGTFORGE`，但 `itemdat.tsv` 里**没有任何物品**的
  `uniqueBaseItem` 是 `LGTFORGE`（`IDI_LGTFORGE` 那行其实是 Bovine Plate，基础是 `BOVINE`），`UITYPE_LGTFORGE` 也只在
  解析表时被提到一次。所以它永远无法被选中掉落；万一有代码调 `SpawnUnique(UITEM_LIGHTFORGE)`，`SpawnUnique()` 里
  "找基础物品"的 `while (AllItemsList[idx].iItemId != ...) idx++` 还会跑出数组
- **处理**（用户确认 wiki 无记载，删除）：从 `unique_itemdat.tsv` 删掉该行（90 → 89 条暗金），并用
  `tools/extract_translation_data.py` 重新生成了 `Source/translation_dummy.cpp`（顺带把宝石/符文的名字补进了翻译提取列表，
  `UNIQUE_ITEM_9_NAME` 现在是 `The Rift Bow`）
- **新增自检** `every unique has a base item`：遍历 `UniqueItems`，用 `AllItemsList` 检查每条的 `UIItemId` 都有对应基础物品，
  期望 0 个孤儿。实跑 `PASS every unique has a base item (89 uniques, orphans 0)`、`done, 0 failure(s)`
- **遗留观察**：`Aguinara's Hatchet` 的魔法抗性我们表里是 80，Wiki 写 75，等用户定夺是否改成 75

### 2026-12-06 夜间（10 把暗金斧去掉负面效果，按 Wiki 数值）

- 用户提供的是“已清掉负面”的 Wiki 数值，要求按 Wiki 改写，译名沿用游戏内
- 改动文件：`assets/txtdata/items/unique_itemdat.tsv`（脚本 `tools/strip_negative_unique_axes.py` 重写这 10 行）
  - 屠夫的剁肉刀：保留 `STR 10`、`SETDAM 4-24`，**去掉 `SETDUR 10`**（低耐久那条负面）
  - 磨肉机：只剩 `DAMP 200%`（去掉 DEX/MAG/MANA 三条诅咒）
  - 锐喙：只剩 `LIFE 20`（去掉 MAG/MANA 诅咒）
  - Bloodslayer：`DAMP 100%` + `3XDAMVDEM`（+200% 对恶魔），去掉 ATTRIBS_CURSE、SPLLVLADD -1
  - 天堂战斧：`NOMINSTR` + `TOHIT 15` + `LIFE 15`，去掉 STR_CURSE 15
  - 邪恶战斧：`TOHIT 30` + `DEX 10` + `GETHIT 1-6` + `INDESTRUCTIBLE`，去掉 VIT_CURSE 10
  - 削石者：原本就没有负面，保持 `LIFE 30` / `TOHIT 20` / `DAMP 50%` / `LIGHTRES 40`
  - 阿吉纳拉斧头：`SPLLVLADD +1` + `MAG 10` + **`MAGICRES 75`**（按 Wiki 从 80 改成 75）
  - 地狱屠戮者：`STR 8` + `VIT 8` + `LIFE 25` + `DAMP 100%`，去掉 MANA_CURSE 25
  - 梅塞施密特的劫掠者：`DAMP 200%` + `DAMMOD 15` + `ATTRIBS 5` + `FIREDAM 2-12`，去掉 LIFE_CURSE 50
- 验证：重新打包后测试版进城镇自检 `PASS no cursed affixes` / `PASS every unique has a base item` / `done, 0 failure(s)`
- 注意：`Bloodslayer` 在中文翻译里没有对应条目，游戏内会显示英文名；其余 9 把都有中文名

### 2026-12-06 夜间（屠夫的剁肉刀：耐久 20，但不显示耐久提示）

- 用户要求：耐久加成**保留**（这不是“高耐久度”，只是普通平衡），但**不要显示**「高耐久度」这行字
- 做法：改**基础物品** `itemdat.tsv` 的 `IDI_CLEAVER`，耐久 10 → **20**
  - 暗金只带 `STR 10 10`，不带任何耐久相关 power，所以提示框里不会有耐久字样
  - 之前试过的 `DUR 100`（会显示“高耐久度”）与 `SETDUR 20`（会显示“改变耐久度”）都不用了
  - `IDI_CLEAVER` 的 `dropRate = 0`，只有屠夫刀这一件物品用它，所以不会影响其他装备
  - `SETDAM 4-24` 保持已删；伤害仍是基础物品的 4-24，提示框只剩 `+10 力量`
- 另：之前报告“法术增加/增加伤害两条缺中文”是错的——它们在 po 里是复数形式，
  中文在 `msgstr_plural[0]`（`法术增加{:d}级`、`增加{:d}点伤害`），游戏内显示正常
- 验证：归档里 `IDI_CLEAVER` 耐久 = 20，`The Butcher's Cleaver` powers = `STR 10 10`；测试版自检 `0 failure(s)`

## v0.3 —「新纪元」

- 取消各职业的硬属性上限：力量 / 魔法 / 敏捷 / 活力四项的存档字段从 8 位改成 **16 位**（`PlayerPack` / `PlayerNetPack`），六职业数据表 `attributes.tsv` 的 `maxStr/maxMag/maxDex/maxVit` 全部设为 **65535**。所以现在没有"250"这种数字上限，真正的约束是"每级 5 点"的点数供给；战士也能把魔法练到 100 以上、法师也能把力量练上去
  - 改的是数据表 `assets/txtdata/classes/*/attributes.tsv`（六个职业全改），`Player::GetMaximumAttributeValue()` 仍然从数据读取，所以角色面板的加点按钮、可分配点数（`CalcStatDiff`）、属性压缩（`ClampPlayerStatValues`）以及多人存档校验都自动跟着变
  - 原来每职业的非本行上限很低（战士魔法 50、法师力量 45、罗格力量 55 …），这些差异没有了
- 版本号显示为 `ed-3e v0.3`
- 女巫（艾德莉亚）新增"重置属性点"：把力量 / 魔法 / 敏捷 / 活力洗回职业初始值，并把花掉的属性点全部退回可分配点数，每次 10000 金币
  - 流程：女巫菜单（"给魔杖重新充能"下面）→ 确认屏（显示价格和当前金币，是 / 否）→ 结果屏（属性点已重置 / 你还没有分配过属性点 / 金币不足）
  - 联机也能用：属性变更是用引擎自己的 `ModifyPlrStr/Mag/Dex/Vit` 做的，它们会顺带用 `CMD_SETSTR/SETMAG/SETDEX/SETVIT` 把新数值广播给其他玩家（这几条命令本来就是"把属性设成某个值"，接收端只更新别人的副本），所以不会出现主机和客户端数值不一致
  - 实现 `ed3e/respec.{hpp,cpp}`：用 `ModifyPlrStr/Mag/Dex/Vit` 传**负数**把四项退回去（就是角色面板加点的逆操作，物品需求、武器外观、生命/法力池都跟着走），再把差额加回 `_pStatPts`（上限 255，50 级最多 245 点不会溢出）
  - 生命 / 法力基础值不能只靠"减回去"：第一版是直接改 `_pBase*`，结果每洗一次再把点加回去，`_pMaxHPBase/_pHPBase` 就越叠越高（生命 250 → 400 那种无限叠加）。现在洗完会用 `Player::calculateBaseLife()` / `calculateBaseMana()` 把 `_pMaxHPBase/_pMaxManaBase` 按职业公式（`adjLife + lvlLife × 等级 + chrLife × 活力`）**重算**一遍再 `CalcPlrInv(player, true)`，不但不会再叠加，之前已经叠出来的角色也会被拉回职业曲线
  - 扣钱用存档自带的 `TakePlrsMoney()`（背包 + 腰带 + 仓库，和商店一致），确认前用 `PlayerCanAfford()` 判断
  - 测试版加了 F4：城镇里直接打开女巫商店，测界面不用真跑到小屋
  - 实测：等级 16、魔法基础 85 的角色洗点后基础回到 10、+75 点退回（可分配 78）、金币按价格扣除
- 新增 **25 颗宝石**（占位符，暂时没有任何效果，后面做宝石系统用）：碎裂的 / 裂开的 / 普通 / 无瑕疵的 / 完美的 × 红宝石 / 黄宝石 / 紫宝石 / 钻石 / 骷髅
  - 图片：`tools/make_gem_sprites.py` 把 `tools/art_src/gem_*.jpg`（用户提供的 25 张 28×28 图）处理成游戏用的图：白底从边缘做洪水填充抠掉（保留宝石内部高光）、按游戏调色板转成 8 位索引、编码成 CEL 帧
  - 图放哪：原版 `objcurs.cel` 在 `DIABDAT.MPQ` 里（不能动），所以用引擎预留的**第二张物品图形表** `data/inv/objcurs2.cel` + `objcurs2-widths.txt`（帧 0 对应 `ICURS 168`），只占用原版没使用的 25 个 ICURS 槽位（169/171/172/174/175/178/182/185/201/202/207/208/211…224）
  - 数据：`itemdat.tsv` 追加 25 行（Misc / 不可装备 / 无 miscId / 不可使用 / 掉落率 0 / 只能卖钱），中文名走 `ed3e-zh_CN-extra.po`
  - 每颗宝石**单独占 1 格、不叠加**（暗黑一本来没有叠加机制）
  - 测试版进游戏时会在背包里发一颗每种宝石，方便看图标；正式版暂时没有获得途径（等宝石系统）
    - 这个"进游戏就发"的测试钩子后来被去掉了：每开一局就多 25 颗，看起来像"宝石能复制"。现在改成测试版按 **F6** 主动重置（清掉背包 + 腰带里所有宝石，再发一颗每种，不会叠加）
  - 新增 `tools/mpqadd.py`：给 mpq **追加新文件**（不重建归档；哈希表不扩容，线性探测插入新条目，其它块和条目原样保留）
  - 修复"宝石图标全反了"：暗黑一 CEL 帧的**行序是自下而上**（文件里第一行画的是最下面一排），按自上而下编码就会上下颠倒。生成器改成按行倒序输出，重打 `objcurs2.cel` 即可（只换资源，不用重编 exe）
  - 修复"宝石掉在地上的形象/音效不对"：宝石占的 `ICURS` 槽位在原版物品动画表里没有对应条目，会随机取到别的物品（之前看着像小药瓶）。现在启动时把这些槽位统一映射到**戒指**的条目 —— 掉落形象、掉落音效、背包里拿起/放下的音效全部和戒指一致
  - 修复"背包满时宝石塞进腰带第一格":腰带只放"可用物品"（药水/卷轴），给 `ChangeBeltItem` 补了 `CanBePlacedOnBelt` 校验，不可用的物品不会再占腰带格
- 修复**幽灵物品 / 复制 BUG**（不是宝石专属，是通用 BUG）：`Player` 里 `InvList[40]`（背包列表）后面紧挨着的就是 `SpdList[8]`（腰带）。金币堆复用原版金币物品，占了 `InvList` 的一个条目，所以背包只剩一格又被填满时 `_pNumInv` 已经到 40，再放东西就写到 `InvList[40]` —— **正好是腰带第一格**。于是腰带"复制"出刚放进背包的东西，背包那格又指向腰带：把腰带里的丢掉后，背包格要再点一下才会消失
  - `Player::InvList` 扩到 41 格，第 41 格专门放金币堆且**不计入 `_pNumInv`** → 40 个背包格恢复全部可用
  - `AutoPlaceItemInInventory()` / 拖拽落位 `ChangeInvItem()` / 存钱 `CreateGoldItemInInventorySlot()` 都加了「列表已满就不再写」的硬校验
  - 存档打包时跳过金币堆、重映射格子引用，并清掉指向不存在条目的幽灵格
  - 读档时修复旧存档：条目数超过格子数就裁掉，格子引用越界就清空
  - 金币总额计算把第 41 格算进去；旧存档（金币堆在列表里）与新存档（金币在 `pGold` 里）取两者较大值，既不丢钱也不会翻倍
- 物品图形表扩容：objcurs2 从「ICURS 168–224」扩到「ICURS 168–254」，新增 **28 个预留图标槽**（ICURS_EXTRA_1..28，物品表里可以直接写 EXTRA_1 之类），ItemCAnimTbl 补齐到 256 项；objcurs2.cel 现在 87 帧（25 张宝石 + 62 个空帧），文件才 10 KB 出头。再往上就是 _iCurs 的 8 位上限（255 是保留值），要加就得动引擎和存档格式
- **神殿大改**：原版 34 种神殿**全部删除**（不是隐藏），换成下面 14 种；地图生成、山羊祭坛、大锅这三处随机抽神殿时都只从这 14 种里抽，不会再出现原版神殿
  - 魔力神殿：对自己施放法力护盾
  - 岩石神殿：所有法杖充能回满
  - 教法神殿：全部物品耐久回满
  - 强化神殿：随机一个等级>1 的已学法术 -1 级，其余已学法术 +1 级
  - 奇幻神殿：本层已打开的宝箱重新封上，可再开一次（掉落重新随机）
  - 奥秘神殿：施放新星，法力回满
  - 奇异神殿：背包+腰带里的治疗/法力药水→恢复药水，完全生命/完全法力药水→完全恢复药水
  - 神灵神殿：生命+法力回满，并在神殿位置生成药水
  - 圣佑神殿：施放相位术，随机传送
  - 精魂神殿：金币 +200
  - 隔世神殿：当前层完整地图全部揭示
  - 经验神殿：获得 1000×层数 的经验
  - 城镇神殿：在身边生成一个回城传送门
  - 宝石神殿：背包里没有宝石时随机给一颗**碎裂**宝石/骷髅；有宝石时随机把其中一颗提升一档（碎裂→裂开→普通→无瑕→完美，品质顺序与物品表一致，每档在物品表里相隔 5 行）
  - 山羊祭坛、大锅、血泉、净化之泉这四种"长得像祭坛"的物件**保持不变**（前两个仍然是随机祭坛，只是抽出来的效果是上面 14 种之一）
  - 删掉设置里的「禁用坑爹神殿」：`Object::IsDisabled()` 恒为 false，选项也从设置列表里移除（ini 键保留，不影响旧配置）
  - 神殿名称提示改为直接显示中文名（如「魔力神殿」），不再拼 "{名称} Shrine"
- 修复"金币堆又出来了"：金币在引擎里是**物品**，`AddGoldToInventory()`（捡钱、卖东西、从藏宝箱取钱都会走）会往背包格子里造一个可见金币堆。现在玩家的所有金币入账都直接进隐藏金币堆，不再生成格子里的金币物品；读档时也会把旧存档里露在外面的金币堆一并收回隐藏堆
- 修复"金币取不出来 / 背包金币变 0"：藏宝箱取钱原来走引擎的 `AddGoldToInventory()`（按"往背包格子放金币物品"办事），现在直接进隐藏金币堆；金币堆的保证逻辑也改成取「存档值 / 列表里的金币 / 堆里的金币」三者**最大**，脏的 `_pGold` 不会再把钱清零
- 修复"金币取不出来"的**真正原因**：`ValidatePlayer()` **每帧**把 `_pGold` 重算成"背包列表里金币物品之和"。金币堆早就挪到列表之外的第 41 格，所以它每帧都算成 0 → 取出来的钱其实一直进了堆里，只是显示的金币总数被每帧清零。现在这里直接用 `CalculateGold()`（包含第 41 格），取钱/捡钱/卖东西的数字会即时更新
- **技能改版·第一批**
  - **地狱火（Inferno）改为指哪打哪**：火柱不再从玩家面前喷出，而是直接在鼠标点击的格子生成，并沿「玩家→点击点」的方向继续延伸 3 格（和火墙一样的选择方式）
  - **治疗他人（Heal Other）**
    - 单人模式可以正常获得：法术书、法杖、卷轴不再被替换成血星，佩平也会卖它的卷轴
    - 可以治疗佣兵：把治疗他人的光标对准佣兵点击即可（佣兵不占玩家槽，所以单独判定）
    - 佣兵补上了点选框（自身格 + 右侧/下侧/右下各一格，和玩家一致），否则鼠标永远指不到它
    - 另外**把治疗光标对准佣兵头像点击**也能治疗（格子判定不可靠时的保底方式）
  - **关闭友伤**：玩家施放的任何法术/弹道不再对**玩家**（含多人模式的其他玩家）和**佣兵**造成伤害；怪物的弹道照旧能伤害玩家和佣兵
- **头衔系统**：杀死迪亚波罗后获得头衔，显示在**人物名称前面**（专家/死亡标记仍在名称后面）
  | 难度 | 非专家 | 专家 |
  |---|---|---|
  | 普通 | 先生 / 女士 | 伯爵 / 女伯爵 |
  | 噩梦 | 贵族 / 女贵族 | 公爵 / 女公爵 |
  | 地狱 | 男爵 / 女男爵 | 国王 / 女王 |
  - 性别：战士/法师用男性称号，罗格（以及地狱火吟游诗人）用女性称号
  - **只升不降**：等级取 pDiabloKillLevel（引擎本身用 max 记录最高已通关难度）加上固定的专家标记，所以重开低难度不会掉回低称号
  - 出现位置：角色面板（C）名字、选人界面列表名字、鼠标悬停其他玩家时的提示
  - 击杀迪亚波罗时屏幕中央提示「你获得了头衔：X」
- **杀怪最低经验改为 1**：等级差把经验系数压到 0 时不再给 0 点，任何一只怪至少给 1 点经验（多人分摊时也不会因为除法取整变成 0；本身设定为 0 经验的怪仍然不给）
- **宝石掉落**：杀怪会掉宝石（一次独立的额外判定，不影响怪物原本掉落）
  - 第一层·总掉落概率（随难度、随怪物在该难度里的深度从低到高）
    | 场景 | 普通小怪 | 普通暗金怪 | 噩梦小怪 | 噩梦暗金怪 | 地狱小怪 | 地狱暗金怪 |
    |---|---|---|---|---|---|---|
    | 概率 | 0.25%–0.5% | 2.5%–5% | 0.5%–1% | 5%–7.5% | 1%–1.5% | 7.5%–10% |
  - 第二层·品质权重（按难度切换，与 `宝石掉落.xlsx` 完全一致）
    | 品质 | 普通 | 噩梦 | 地狱 |
    |---|---|---|---|
    | 碎裂 | 80% | 30% | 5% |
    | 裂开 | 18% | 45% | 20% |
    | 普通 | 2% | 20% | 40% |
    | 无瑕 | — | 5% | 30% |
    | 完美 | — | — | 5% |
  - 第三层·颜色：红/黄/紫/钻/骷髅各 20%
  - 暗金怪 = `Monster::isUnique()`（含 13 个剧情 BOSS 和所有随机独特怪），另外把迪亚波罗也算作暗金怪
  - 不掉落的怪（`T_NODROP`）、召唤物（`isPlayerMinion`）、HorkSpawn 不参与判定
  - 测试版 F5：按当前难度用真实掉落表滚 3 颗宝石掉在脚下
- **凹槽（镶嵌）系统**：只有**白色（普通）**的剑/斧/杖/盾/铠甲/头盔会随机带凹槽，蓝色与暗金不带
  - 判定一：1/3 概率一件白装带凹槽
  - 判定二（非头盔）：1 孔 3/6、2 孔 2/6、3 孔 1/6；头盔：1 孔 2/3、2 孔 1/3（头盔最多 2 孔）
  - 凹槽由物品种子决定（存档读档后完全一致），插进去的宝石存在 dwBuff 的空闲位里（不改存档结构）
  - 显示：物品栏图标下方画小孔（空孔深色、已镶嵌浅色），鼠标悬停名字后面加「（有凹槽）」；镶了宝石后名字变成「镶上宝石的X」
  - 镶嵌：把宝石拿在手上，点带孔的白装（背包里或装备栏里都行）即可镶入，宝石消耗掉；不能取出
  - 宝石效果（按 用户提供的文件\宝石.xlsx，同类叠加）：
    - 武器：红/黄宝石加火焰/闪电伤害（映射为等量物理附加伤害）、紫宝石加命中、钻石加伤害%、骷髅加吸血/吸魔
    - 头盔/铠甲：红加生命、黄加法力、紫加力量、钻石加敏捷、骷髅加体力
    - 盾牌：红/黄/钻石加火/电/魔抗、紫加护甲、骷髅加魔法
  - **商店（铁匠/女巫）卖的白装也会带凹槽**：商店物品重新生成时单独补了同样的判定
  - 测试版 F7：直接给一件带孔白剑 + 一颗宝石，方便测试
  - 悬停提示改成和词条一样逐行显示：名字后加「（有凹槽）」，下面逐行列出已镶宝石的属性（+60% 伤害、+5 生命……），并且镶了宝石后名字显示为「镶上宝石的X」
  - 凹槽小孔改到图标底部居中、按图标实际尺寸定位（之前按格子算，多格装备会偏）

- 佣兵现在能喝**完全生命恢复药水**（`IMISC_FULLHEAL`）和**完全恢复药水**（"大黄药"，`IMISC_FULLREJUV`）：两种都把生命直接回满，和玩家喝效果一致
  - 能喂的药水改为：治疗药水（红）/ 恢复药水（黄）/ 完全生命恢复药水 / 完全恢复药水
  - 法力药水（含完全法力恢复药水）依旧不给佣兵喝——佣兵没有法力，喂了纯浪费。之前是**静默无反应**（看起来像"没做"），现在会提示「你的佣兵没有法力，用不上法力药水。」
- 佣兵也吃属性成长了（之前它的属性永远是职业初始值，等于被"硬上限"锁在 1 级）：每升一级**自动加点** —— 力量 +2，主属性 +3
  - 战士：+2 力量 / +3 体力
  - 罗格：+2 力量 / +3 敏捷
  - 法师：+2 力量 / +3 魔法
  - 佣兵等级永远等于玩家等级，所以属性按 `基础 + 每级增量 × (等级-1)` 直接算出来（不另存字段，不用改存档）
  - 实测：等级 16 的战士佣兵现在显示 力量 60 / 活力 70、生命 190（之前是 30 / 25 / 100）
- 修复"佣兵属性不够也能穿高级装备"
  - 根因有两处：`Player::CanUseItem()` 对不在 `Players[]` 里的雇佣兵直接 `return true`，而 `MarkMercenaryItemsUsable()` 又在每次刷新时把雇佣兵全身装备强行标成"可用"，连带让这些装备的加成全部生效
  - 现在雇佣兵用自己的属性（含上面的升级成长）走和玩家完全一样的需求检查：放不进去的装备会被拒绝，装上也用不了的会被 `CalcSelfItems()` 标红；`ComputeMercenaryStats()` / `GetActiveMercenaryAttributesWithGear()` 也都会跳过 `_iStatFlag == false` 的装备，不再给加成
  - 佣兵升级时（属性变了）会重新拉取装备并重算，之前穿不上的装备升几级后可能就能穿了
- 去掉属性 / 生命 / 法力上剩下的两道原版硬上限（都是 `CalcPlrItemVals` 里的，跟 16 位改动配套）：
  - `_pStrength/_pMagic/_pDexterity/_pVitality`（面板"当前"那列）原来夹在 `0..750` —— 这就是"基础 1271 但当前只显示 750"的原因；现在夹到 `0..65535`
  - `_pMaxHP` / `_pMaxMana` 原来夹在 `0..2000` —— 这就是"活力 1271 但生命只有 2000"的原因；同样抬到 `65535`（`Fixed26_6` 有 6 位小数，65535 的原始值约 4.2M，离溢出还很远）
  - 之前 750 / 2000 只在极端值下才会碰到，正常玩法（50 级满打满算生命也就 600 上下）不受影响
- 修复"几百点一键梭哈到一个属性,属性点全没了":角色面板的"一次加满"是靠 `CMD_ADDSTR/ADDMAG/ADDDEX/ADDVIT` 命令完成的,而引擎的四个处理函数有个原版上限 `if (message.wParam1 <= 256)` —— 一次要加超过 256 点时命令被直接丢弃,但客户端那边 `_pStatPts -= n` 已经扣掉了,于是点数凭空消失
  - 去掉这四处上限(`msg.cpp`),属性加多少由 `ModifyPlrStr` 自己按数据表上限 clamp;发送端 `CapStatPointsToAdd()` 本来就保证不超过 `上限 - 基础值`,16 位字段装得下
  - 顺带把 `CMD_SETSTR/SETMAG/SETDEX/SETVIT` 的 `value <= 750` 上限也去掉,这样联机时属性超过 750 也能同步给其他玩家
  - 已被吞掉的点数是当场扣掉的,找不回来(建议用 CE 重新给点数)
- 属性上限彻底取消：四项基础属性和可分配点数池从 8 位改成 **16 位**（`PlayerPack` / `PlayerNetPack`），能存到 65535；数据表 `attributes.tsv` 的 `max*` 六职业全部改成 65535，等于没有设计上限（真正的约束是"每级 5 点"的点数供给）
  - 存档兼容：`ReadHero()` 现在认三种尺寸（新版 + 两代 8 位旧版），旧记录按"属性 / 点数各占 1 字节，其后整体后移 5 字节"的规则原地迁移（结构体是 `pack(1)`，所以是纯位移 + 零扩展）；实测用等级 16 的老存档读出来经验 / 金币 / 物品 / 属性全部正确
  - 为什么是 16 位而不是 32 位：合法玩法下单项理论上限 = 初始值 + 245 点 ≈ 275，16 位有 200 多倍余量；32 位只会让存档和网络包更大、并且要把紧凑结构体的对齐重新处理一遍（现在靠 `pack(1)` + `static_assert` 保证布局）
  - 联机：`PlayerNetPack` 的同步字段也是 16 位，但引擎原有的 `CMD_SETSTR` 等命令在线路上只接受 ≤750，所以联机时属性超过 750 不会同步给别人（单人 / 测试不受影响）
  - `_pStatPts` 在内存里是 `int`、存档里是 16 位，洗点返还也不再压 255；内存里可以改到很大，但存档时超过 65535 会被截断
- 修复存钱对话框变英文：`How many gold pieces do you want to deposit?` 这条文案一直没进 `ed3e-zh_CN-extra.po`（取钱那条是上游 `zh_CN.po` 自带的，所以只有存钱是英文），补上译文"你​想要​存入​多少​金币？"
- 修复"从仓库取金币,超过 5000 的部分被吞掉":`ValidatePlayer()`(每帧都跑) 会把每个金币堆的 `_ivalue` 按原版的 `GOLD_MAX_LIMIT`(5000)截断,再用堆里的总额覆盖 `_pGold`。ed-3e 的单个金币堆本来能装到 10 亿,于是刚从仓库取出来的钱一帧之内就被砍到 5000,多出来的直接消失
  - 把它改成按 `MaxGold`(= `Ed3eGoldPileLimit`)截断,并且用 `int64_t` 累加后再落回 `int`,避免多个大堆时溢出
  - 另外 `WithdrawGold()` 现在只从仓库扣"真正进了背包"的数量(`AddGoldToInventory()` 的返回值),这样即便有边界情况也不会两边都不见了
  - 已经吞掉的钱找不回来(数值当时就被覆盖了),这一步只保证以后不再发生
- 修复"金币堆又出现在背包格子"：洗点 / 存钱把金币花光时，`TakeGold()` 会把只剩 0 金币的金币堆**从背包列表里删掉**，之后捡金币时 `AddGoldToInventory()` 找不到可合并的堆，就按原版逻辑在背包格子里新建一个可见的金币堆。现在：
  - `TakeGold()` 对玩家自己的金币堆只清零、不删条目（`stores.cpp`）
  - `DropGold()` 丢光金币后补建一个空的隐藏金币堆（`player.cpp`）
  - `AddGoldToInventory()` 加钱前先 `Ed3eEnsureGoldPile()` 保证隐藏堆存在，原版"在格子里新建金币堆"的分支再也走不到（`inv.cpp`）
  - 已经被塞进格子的旧存档不用管：读档时 `Ed3eEnsureGoldPile()` 会清掉格子里的引用，进游戏就看不到那个金币堆了
- `devilutionx.mpq` 的数据更新改成"原地替换"：`tools/repack_assets.py` 现在只把 `assets/txtdata` 下（归档里存在的）文件和 `zh_CN.gmo` 的内容换掉，其它所有块、哈希表、`(listfile)`/`(attributes)` 元数据都逐字节保留。以前是"按 CMake/Assets.cmake 清单重建归档"，而清单里没有 `ui_art/cursor.pcx`（来自 DIABDAT）和打包内置的 lua mod 之类文件，重建会把它们丢掉
- 修复"已有角色闪退"（选择已有角色/读档时崩溃，`0xC0000005`）：根因就是上面那条——归档里缺了 `data/inv/objcurs-widths.txt`，而 `InitCursor()` → `ReadWidths()` 没有判空，直接对无效的资产句柄调 `SDL_RWsize` 崩溃（崩在 `SDL_RWsize_REAL` 里，栈上能看到 `ReadWidths` 和 `data\inv\objcurs-widths.txt` 字符串）。重新按"原地替换"打包后该文件（716 字节）回来了，用真实存档验证过：角色列表、进入游戏都正常
  - 排查方法记一下：`ed3e-crash.txt` 里的 `offset` 是相对模块基址的 RVA，配 link 时加的 `/MAP`（`-DCMAKE_EXE_LINKER_FLAGS=/MAP`）生成 `build/ed-3e.map` 就能把 RVA 和栈帧都还原成函数名

### 2026-12-05 下午至晚间（法术重做、同伴系统、任务入口）

- **复活术改为"复活尸体当同伴"**（`ed3e/revive.{hpp,cpp}`）：对地上的怪物尸体施放，拉起来当同伴，跟随玩家、主动攻击、跨层跟随；与佣兵、岩浆魔**共用一个同伴槽**；城镇里不能施放；尸体搜索范围放宽
  - 同伴带 `MFLAG_GOLEM`，和佣兵、岩浆魔一样被认作玩家随从（`Monster::isPlayerMinion()`）
  - 玩家离层时同伴按**真实死亡**退场（`StartMonsterDeath`），不再用 `isInvalid` 硬抹 —— 硬抹会留下占位的怪物，表现为"空气里的火球"
  - 每帧回收孤立同伴，修掉"换层后仍在原层对空气施法"
- **元素（召唤岩浆魔）**（`ed3e/elemental.{hpp,cpp}`）：用真实怪物类型 `MT_INCIN` 承载，借用岩浆魔的精灵与 `magma\magma` 音效，运行时补 `InitMonsterGFX`
  - 血量按难度 140 / 280 / 420；火焰免疫；攻击动画速度减半（`rate = 2,1,2,1,1,1`）
  - 火球伤害在召唤瞬间按法术等级锁定（`ScaleSpellPower((2*level)+22, spellLevel) * 64`）
  - 召唤位置改为**瞄准的格子**（原来无视准心）；跟随逻辑重写后补回左上角头像
- **玩家法术不再伤到自己的召唤物**（`CheckMissileCol`）：玩家施放的弹道（`TARGET_MONSTERS`）跳过 `isPlayerMinion()` 的目标。范围法术（闪电新星、火焰波、新星…）以前会把自己的岩浆魔 / 复活怪 / 佣兵一起打
- **怪物精灵渲染加固**：`MonsterHasDrawableFrame()` 守门（`DrawMonsterHelper` / `DrawMonster`），修掉 `AnimationInfo::currentSprite` 越界崩溃（运行时新加的怪物类型精灵集不全导致）
- **法术规则**（`spells.cpp`）：书本等级失效点数、城镇内施法免费、取消法术等级上限、复活术更便宜；卷轴 / 书 / 法杖的魔法需求按公式连续缩放（最后一级 255）
- **闪电术（Flash）**：三次扫射，每次一颗火球级伤害；每轮清 `lastCollisionTargetHash`，避免同一目标只吃一次
- **火焰波（Flame Wave）**：两排、每排半伤害（`ScaleSpellEffect((2*level)+22, spllvl)/2`）；碰到墙体立即截断；最小三格宽（`segmentsToAdd = max(1, spellLevel/3)`）
- **地狱火（Inferno）**：`_midist` 归零、五段、原始 `(8i+16)*1.5` 公式、`isDamageShifted = false`
- **神圣弹（Holy Bolt）**：改走火球伤害曲线；不再对迪亚波罗生效（去掉豁免）
- **闪电术 / 连锁闪电**（`ProcessLightningControl`）：原来只有 `2 + rnd(2) + rnd(等级)`，而且**完全不随法术等级成长**，比火焰弹、电荷弹还低。改为 `rnd(4) + rnd(等级*2) + 8` 并叠加 `ScaleSpellEffect`。怪物与陷阱闪电走各自分支，不受影响
- **血星（Blood Star）**：取消每发 5 点生命的代价（原来低血量能把自己打死），代价并入蓝量；最终 `manaCost = 80`、`manaMultiplier = 1`，10 级约 71 蓝
- **骨灵（Bone Spirit）**：
  - 取消 6 点生命代价（`manaCost 24 -> 48`）
  - 伤害改为**命中瞬间**按被命中怪物的当前生命一半计算（`hitPoints.raw() >> 7`），所以半路挡道的怪不再"吞掉一个零伤害弹道"，而是直接吃满这一下
  - 追击目标用 `var6` 记住；目标死亡后每 8 帧重新搜索 19 格内最近的怪（有目标时不做重复搜索，避免每帧跑螺旋搜索）
- **闪电新星（Nova）**：法术书重新开放（`bookLevel -1 -> 9`，9 层起出现、书价 210 金、需求 87 魔法）；`loadsave.cpp` 与 `pack.cpp` 里"暗黑一不可学习，读档清零"的硬编码只保留天启，新星等级现在能正常保存
- **相位术改为扭曲（Warp）**：
  - `spelldat.tsv` 的 Phasing 行改名 Warp、去 AllowedInTown、`staffLevel = -1`
  - `AddPhasing()` 直接改写成传送逻辑（复用 `AddWarp`）：本版 `misdat.tsv` **没有 Warp 弹道行**，按行序对应枚举的弹道表只到暗黑一法术，直接用 `MissileID::Warp` 会越界读到垃圾函数指针（表现为施法后野指针崩溃、崩溃偏移是 ASCII 字符串地址）
  - 城镇与"没有楼梯的层类型"静默消弹，不再 `app_fatal`
  - 卷轴、法杖充能都不能用（`CheckSpell` 拦截），并从卷轴掉落表移除
- **地狱火图标表进入 `devilutionx.mpq`**：用户用 Ladik's MPQ Editor 导出 `data\spelli2.cel`（52 帧）与 `data\spelicon.cel`（60 帧），打进档案；`SpellITbl` 指回 `SpellIcon::Warp`（第 43 帧）
  - `tools/repack_assets.py` 因此支持**新增**条目：从 `assets/mpqfiles/`（树结构对应档案内路径）读文件、哈希表线性探测找空槽、追加数据块、增长块表，重建后重新打开档案逐块校验
  - `tools/extract_asset.py`：加密 MPQ 提取器（扇区表用 `hash-1`、扇区用 `hash+index` 解密），支持 zlib / bzip2；PKWARE implode 不支持
- **任务入口修复**（`loadsave.cpp`）：**每次读档重建任务表**。以前只有"这个难度还没有进度"时才调用 `InitQuests()`，正常读档时 `_qidx` / `_qslvl` / `_qlevel` 全是 0
  - 后果一：任务日志所有条目都渲染 0 号任务（"魔石"）—— `EncounteredQuests[]` 填的是 `_qidx`
  - 后果二：所有任务入口失效（`CheckQuests` 要求 `_qslvl != 0`）：污染水源、骷髅王陵墓、白骨密室、不洁圣坛、第 16 层
  - 难度快照里 `level == 0` 的条目整条忽略（那是在任务表建立前抓的无效数据）
  - 诊断：`Ed3eLogQuestState()` 在"应用进度"和"关卡加载完成"两处打印整张任务表；`PlaceCathedralStairs` 打印水源入口是否可用、是否放置成功
- **作弊键从正式版编译排除**：`build_flags.hpp` 新增宏 `ED3E_TEST_BUILD`（`Ed3eTestBuild` 常量跟随它），`ed3e/test_build.cpp` 整文件包进 `#if`，正式版只留空壳；用二进制字符串自检确认正式版里没有测试代码
  - 本工程头文件依赖追踪失效：翻这个宏后必须 touch `test_build.cpp`，否则 `.obj` 不重编
- **测试版 F12**：给一柄天启法杖（0 力量 / 魔法 / 敏捷需求、255 充能、自动装备并设为待施法）。`_iMiscId` 必须是 `IMISC_STAFF`，否则不算法术法杖（不显示充能、装备也不提供法术）

### 2026-12-05 夜间（魔像改血骑士、灵化术改火环、天启退场、闪电墙）

- **骨灵**（收尾两个问题）
  - 伤害按 `MonsterMHit` 里的 `(monster.hitPoints / 3).whole()` 结算 —— 这一条**本来就在引擎里**，1/3 当前生命。之前 `ProcessBoneSpirit` 锁敌时写的 `_midam = hitPoints.raw() >> 7`（看着像 1/2）只是给 min/max 赋值，`MonsterMHit` 对 BoneSpirit **直接忽略**这两个参数，所以那个 1/2 从来没生效过；`CheckMissileCol` 里为它加的覆写也是多余的，已删除
  - **打不出伤害的真因**：1/3 当前生命是整数除法，会收敛到 0。日志里抓到 `hit roll 18 vs 95 hp 2 damage 0` —— 怪剩 2 点血之后每发都是 0，永远打不死。加了伤害下限 `std::max(1, ...)`
  - 测试版加了诊断日志（`Ed3eTestBuild` 里）：命中骰、命中率、目标当前血量、结算伤害
- **魔像（Golem）改为召唤血骑士**（`ed3e/elemental.cpp`）：
  - `AddGolem()` 不再生成傀儡，改调同伴模块的 `Ed3eSummonBloodKnight()`
  - 同伴模块从"只有岩浆魔"改成**种类感知**（`SummonKind::{Elemental, BloodKnight}`）：岩浆魔才做火焰染色与火球伤害，血骑士不做
  - 血骑士用 `MT_RBLACK`（图像、动画、音效、抗性全部是它自己的：魔法免疫 / 火抗 / 闪电免疫），**攻击力固定 1 点**（`minDamage = maxDamage = 64`，纯坦克）
  - **血量按难度**：`InitMonster()` 会给单人游戏里生成的怪物**血量减半**，而且引擎本身**没有难度缩放**（暗黑一靠不同怪种），所以血量在召唤后直接赋值：普通 200 / 噩梦 350 / 地狱 500
  - 召唤物规则全部继承：单同伴位（与复活、岩浆魔互斥）、跨层硬清除 + 孤儿回收、死亡不留尸体、玩家法术不伤自己人、左上角头像
  - 法术名译文改为「召唤血骑士」（`pgettext("spell", "Golem")`）
- **灵化术（Etherealize）改为火环（Ring of Fire）**：
  - 灵化术原本是个空壳：弹道行 `addFn`/`processFn` 都是空的，`SpellFlag::Etherealize` 在代码里有判定（箭矢无效、怪物不攻击、玩家互打无效）但**没有任何地方去设置它**，所以花 100 蓝只听到一声响
  - 引擎里其实一直有地狱火的火环实现（`AddRingOfFire` / `ProcessRingOfFire`，以施法点为中心半径 3 格铺 `FireWall`），只是没有数据行调用它。弹道行保留 `Etherealize` 这个名字（**弹道表按行序对应枚举，改名会整体错位**），只把 `addFn`/`processFn` 换成火环
  - `ProcessRingOfFire` 原来用 `TARGET_BOTH`（怪物法术，敌我通吃），玩家施放时改成 `TARGET_MONSTERS`，不会烧到自己
  - 法术数据：60 蓝 / 每级 -2 / 下限 40、书 12 层起、法杖 10 级、需求 85 智力
- **天启（Apocalypse）打入冷宫**：
  - 数据保留（迪亚波罗的 `DiabloApocalypse` 还要用它），但**书 -1、法杖等级 15 → -1**，卷轴本来就没有 → 正常游戏再也拿不到
- **闪电墙（Lightning Wall）顶上天启的法术书格位**：
  - 法术表是按行序对应 `SpellID` 的，所以补了枚举缺的三行占位（`Mana`、`Magi`、`Jester`，全部 `bookLevel -1`、无法术、放不出来），第 40 行才是真正的 `LightningWall`
  - 弹道表能复用的只有闲置行：`ChainBall`（原本 addFn/processFn 全空，没有任何法术引用）改成单格墙段，`DoomSerpents`（同样闲置）改成"墙的建造者" `AddLightningWallRow`
  - 引擎的 `AddLightningWall` **不打伤害**（`_midam` 一直是 0），补上 `(2 × 等级 + 8) × 1.125^法术等级`，注意 `ProcessLightningWall` 用 `isDamageShifted = true` 调用，所以传的是定点值（`×64`）
  - 原实现只是"一个会飞的弹道"落地留一格；现在 `AddLightningWallRow` 以瞄准点为中心、**沿与施法方向垂直的方向**铺一排静止墙段（1 级 3 格，最高 9 格，每侧 `min(4, 1 + 等级/3)`）
  - `ProcessLightningWall` 加了 20 帧命中冷却（`var4`），否则怪站在墙里会**每帧挨一下**（一秒 20 次）
  - 寿命从地狱火的 `255 × (等级+1)`（10 级 2 分 20 秒）改成**与火墙一致**的 `160 × (等级+1)`（10 级 88 秒）
  - 法术数据：50 蓝 / 每级 -2 / 下限 30、书 11 层起、法杖 9 级、需求 80 智力；法术书第 4 页第 4 格由天启换成闪电墙
- **翻译合并脚本的上下文 bug**（`Translations/build_zh.py`）：原来用 `base.find(entry.msgid)` 匹配，而 **polib 的 `find()` 忽略 msgctxt**。`Golem` 在字典里存在两条（物品/怪物名一条，`msgctxt "spell"` 一条），于是"召唤血骑士"被写进了物品名，法术名永远是旧的 —— 这也解释了为什么 `Warp`/`火环`/`闪电墙` 能生效而 `Golem` 不行。现在按 `(msgctxt, msgid)` 双键匹配，新增条目也带 context

### 2026-12-06 上午（宝石第一步：钻石改成对亡灵加伤）

- 设计文档（`用户提供的文件/宝石.xlsx`）里钻石的武器列是 **+20% / +40% / +60% / +80% / +100% 对亡灵伤害**，代码里却写成了 `_iPLDamMod += 20 * TierScale[tier]` —— 那是无差别的"伤害百分比"，对任何怪都生效
- 引擎里其实已经有两套"按怪种修正伤害"的机制：
  - **近战**（`player.cpp` `CalcPlrDamage` 附近）：`switch (monster.data().monsterClass)` 里，剑打亡灵 **−50%**、钉头锤（`ItemType::Mace`）打亡灵 **+50%**，反过来对动物则剑 +50% / 锤 −50%（**斧头不参与**，`ItemType::Axe` 不在这段里）
  - **物理弹道**（`missiles.cpp` 的 arrow/physical 分支）：`ItemSpecialEffect::TripleDemonDamage` 对恶魔 **×3**
- 做法（方案 A）：不新建系统，照 `TripleDemonDamage` 的模式加"对亡灵百分比"：
  - `Player` 新增 `int _pIDamVsUndead = 0`（**派生值**，不写存档：读档后 `CalcPlrItemVals` 会重算，所以存档格式不用动）
  - `ed3e/sockets.cpp` 新增 `Ed3eSocketUndeadDamagePercent(item)`：遍历孔里的宝石，钻石（Family 3）按品级返回 20/40/60/80/100
  - `CalcPlrItemVals` 遍历已装备物品累加进 `_pIDamVsUndead`；`GemFamily` 加了 `weaponUndeadPercent`，钻石不再写 `weaponDamagePercent`
  - **近战结算**：改成按百分比相加 —— `percent = _pIDamVsUndead，剑 −50，锤 +50`，再 `dam += dam * percent / 100`（与钝器加成**相加**，不是相乘）
  - **物理弹道结算**：`monsterClass == Undead && _pIDamVsUndead > 0` → `dam += dam * _pIDamVsUndead / 100`
  - 只影响**物理**（近战、弓箭、投掷）；法术走 `MissileDamageSource`/`ScaleSpellEffect`，不看 `_pIFlags`，所以法术不吃钻石加成
  - 斧头**不加**成（保持与引擎原有的"只有 Mace/Sword 参与怪种修正"一致）
  - 提示文字：`+{:d}% Damage vs undead` → 「+{:d}% 对亡灵伤害」（`Translations/ed3e-zh_CN-extra.po`）
- **踩到的坑**：`GemFamilies` 是按位置初始化的聚合表。加 `weaponUndeadPercent` 时我把它插在 `weaponDamagePercent` 之后，但给每行补的 `0` 补在了**行尾**，于是整行数值右移一位 —— 骷髅的 `stealLife=2` 落到 `weaponUndeadPercent`（显示"对亡灵伤害"）、钻石的 `weaponDamagePercent=20` 落到 `stealMana`（显示"法力偷取"）。表已按新的成员顺序重写，并在表头写明成员顺序
- 因为改了 `Player` 结构，做了一次 **`--clean-first` 全量重编**（本工程头文件依赖追踪不可靠，混合编译会读到错误的字段偏移）

### 2026-12-06 上午（宝石收尾：红/黄改元素伤害、凹槽守卫）

- **红宝石 / 黄宝石改成真正的元素伤害**：之前把它们写进了 `item._iPLDam`（物理附加伤害，**单值**），所以设计表的 `1-2 … 5-6` 被压成了 `+2 … +6`，而且伤害类型是物理的 ✗
  - 引擎其实一直有元素伤害系统（暗金装备用的就是它）：`Item::_iFMinDam/_iFMaxDam`（火焰）、`_iLMinDam/_iLMaxDam`（闪电），`CalcPlrItemVals` 累加进 `Player::_pIFMinDam..`，**存档本来就有这些字段**
  - 近战结算：命中后按 `_pIFlags` 的 `FireDamage`/`LightningDamage` 各生成一次 `MissileID::WeaponExplosion`，伤害取 `RandomIntBetween(_pIFMinDam,_pIFMaxDam)`，**各自走对应抗性**（`AddWeaponExplosion` 用 `dst.x == 1/2` 区分火/电）
  - 现在宝石族带 `weaponElement`（0 无 / 1 火 / 2 电）+ `weaponMin/weaponMax`，写入上面那四个字段并 `|=` 对应的效果位；**两个位可以同时存在**（红+黄混插时两条都结算，各吃各的抗性），而引擎的词缀 `IPL_FIREDAM/IPL_LIGHTDAM` 是互斥的，所以没有复用它的写法
  - 区间恢复为 `tier+1 .. tier+2` = 1-2 / 2-3 / 3-4 / 4-5 / 5-6 ✓
  - **普通弓也吃元素伤害**（暗黑二的做法）：`ProcessArrow` 命中后按同样方式生成火/电两次 `WeaponExplosion`，用 `var3` 标记只触发一次；原有的"火焰箭/闪电箭"逻辑不变
  - 提示文字复用现成的键：`Fire hit damage: {:d}-{:d}` / `Lightning hit damage: {:d}-{:d}`
- **`GemFamilies` 改用指定初始化（designated initializers）**：之前是按位置初始化，加成员时把每行的 `0` 补错位置，导致骷髅显示"对亡灵伤害"、钻石显示"法力偷取"。现在写成 `{ .weaponElement = 1, .life = 5, ... }`，成员顺序再也无法错位
- **宝石不能再带凹槽**：
  - `Ed3eLoadSockets` 从 `dwBuff` 解码前后都先清零，并且只在 `Ed3eIsSocketable()` 成立时接受槽数（`dwBuff` 里混着别的状态位，某些读档路径还会在物品类型确定前调用）
  - 镶嵌入口额外要求目标是装备
  - 新增唯一判定入口 `Ed3eSocketCount(item)`：非装备一律返回 0；模块里所有读取（绘制、提示、加成行、空槽、镶嵌）都走它
  - 修掉"宝石图标上还画着凹槽黑点"：`DrawItem` 对所有物品都会调 `Ed3eDrawSockets`，而它直接读了字段

### 2026-12-06 上午（属性药水下架）

- **力量 / 魔法 / 敏捷 / 活力四种属性药水（Elixir）不再可获得**：
  - `itemdat.tsv`：四行的 `dropRate` 由 `1` 改为 `0`（这四行在表里 `id` 列是空的，靠 `miscId` = `ELIXSTR/ELIXMAG/ELIXDEX/ELIXVIT` 定位），所以怪物掉落、箱子与任务奖励里都不会再出现
  - `items.cpp` 的 `HealerItemOk`：删掉四条"治疗师出售属性药水"的分支（原来单人模式下培平会一直卖）
  - `items.cpp` 的 `WitchItemOk`：补充排除四种 `IMISC_ELIX*` —— 艾德莉亚的 Misc 池原本没有排除它们，会跟着一起卖
  - 已存在存档里的属性药水仍可正常使用，只是不再产生新的

### 2026-12-06 上午（拉扎鲁斯之杖只能拿一次）

- **修掉刷杖**：`objects.cpp` 的 `OperateLazStand()` 原来无条件 `SpawnQuestItem(IDI_LAZSTAFF, ...)`，只把"这个架子已用过"标记在本层实例上。而本改版**读档会重新生成地牢**（存档只存角色与任务进度），所以退出重进后密室与武器架恢复，可以反复拿到多把拉扎鲁斯之杖
  - 任务状态里也没有"已拿到杖"的记录 —— `Q_BETRAYER` 只在把杖交给凯恩时才推进，所以单靠任务状态卡不住
  - 现在生成前先判断：`Quests[Q_BETRAYER]._qactive != QUEST_DONE && !HasInventoryItemWithId(*MyPlayer, IDI_LAZSTAFF)`
  - 结果：首次操作给一把；退出重进再操作**不再给**；把唯一那把丢在地上弄丢后，回来还能再拿一把（不会卡关）
- 顺带确认过其余任务道具的生成都由任务状态卡着（铁砧、鲜血石、黑蘑菇、大脑、酒店招牌、独特怪掉落），没有同类问题

### 2026-12-06 上午（任务道具重复获取修复）

本改版**读档会重建地牢**，而引擎里许多任务奖励的"只给一次"标记存在**关卡实例**上（物体状态、物体计数器）或压根没有标记，于是退出重进就能重复领取。逐个修正：

- **酒店招牌**：
  - `OperateInnSignChest`：箱子照常打开，但**背包里已有招牌时什么也不掉**（原来是只要任务状态 `_qvar1 == 2` 就发）
  - `PlaceQuestMonsters`：`Q_LTBANNER._qactive != QUEST_DONE` 才生成斯诺特斯皮尔的房间与怪物 —— 任务交给奥格登后（`_qvar1 = 3`）房间不再重建、斯诺特斯皮尔不再刷新
- **愤怒铁砧**（`items.cpp`）：`SpawnQuestItem(IDI_ANVIL, ...)` 原来只看 `IsAvailable()`，而 `IsAvailable()` **不排除 `QUEST_DONE`**；现在加上"任务未完成 && 背包里没有铁砧"
- **鲜血石**（`objects.cpp` `OperatePedestal`）：祭坛的 `_oVar6` 计数存在物体上，重生成关卡会归零，导致石柱链每次重来都能再产一块石头（最终还能多拿一件阿凯尼的荣耀）。现在只有 `Q_BLOOD._qactive != QUEST_DONE` 且背包里没有鲜血石时才继续产出
- **金色药剂**：单人路径本来就靠 `Q_VEIL._qvar1 == 0` 一次性发放（设完即变 1），**没有漏洞**；顺手给多人路径也加了"背包里已有就不再给"
- **有毒的水源**（`drlg_l1.cpp`）：净化完成后（`QUEST_DONE`）不再重建二层那个入口结构，`IsAvailable()` 仍会通过、原来每次读档都会重画
- **不修改**：屠夫的切肉者与骷髅王的不死王冠 —— `PlaceQuestMonsters` / 陵墓入口用 `IsAvailable()`，完成之后屠夫与骷髅王**仍会重新出现**，这两样本来就允许重复获取

### 2026-12-06 上午（黑蘑菇任务链修复）

黑蘑菇是流程最长的一条链（书 → 蘑菇 → 大脑 → 药剂），状态位多、物品多，逐个检查后修了三处：

- **蘑菇丛可无限采** ✗ → 加了守卫：`OperateMushroomPatch` 只在**背包里没有黑蘑菇**且**地上没有**时才产出（蘑菇丛随关卡重建，原来只检查 `_qactive == QUEST_ACTIVE`，完全不看 `_qvar1`）
- **丢书 → 任务永久卡死** → `quests.cpp` 的书生成条件从 `_qvar1 == QS_INIT` 放宽为 `_qvar1 <= QS_TOMESPAWNED` 且"背包里没有 && 地上没有"；丢了就能重新拿到
- **丢大脑 → 永久卡死** → `SpawnItem` 的 `dropBrain` 条件追加：状态为 `QS_BRAINSPAWNED` 但背包与地面都没有大脑时，后续击杀仍会掉落
- **丢幽灵药剂 → 永久卡死** → 培平新增补发分支：任务 ACTIVE 且 `_qvar1 == QS_BRAINGIVEN`、背包/腰带/地面/**仓库**都没有幽灵药剂时，再给一份（仍用 `TEXT_MUSH4` 的台词）
- 新增工具函数 `IsItemOnLevel(_item_indexes)`（`items.hpp/cpp`），扫描 `ActiveItems` 判断某任务道具是否已经躺在本层地上 —— 上面几个"补发"判断都靠它避免刷屏
- 检查结论里**没有改**的部分：书/大脑/药剂原本的"只给一次"逻辑都正确；喝药剂必须先给艾德莉亚看过（`Item::isUsable()` 要求 `QUEST_DONE`），无法跳步；药剂喝掉后无法重复获得

### 2026-12-06 上午（拉齐达南不再复活）

- **拉齐达南（Lachdanan，荣耀任务）**：他是这条链里唯一的"NPC 型"任务怪（说着话、交出金色药剂后掉出钢铁面纱，台词放完就按剧本死亡、任务置 `QUEST_DONE`）
  - 问题：`PlaceQuestMonsters` 只用 `Quests[Q_VEIL].IsAvailable()` 决定是否把他加进本层怪物类型，而 `IsAvailable()` **不排除 `QUEST_DONE`**；本改版读档会重建地牢，于是任务做完之后每次去第 14 层他都会重新出现
  - 现在两处生成（单人 `PLACE_SCATTER` 与多人 `PLACE_UNIQUE`）都加上 `_qactive != QUEST_DONE`，任务完成后不再生成
  - 金色药剂本身早已限制为一次（`_qactive == QUEST_ACTIVE && _qvar1 == 0`），所以他也不会变成"可重复领奖"的来源；修完之后第 14 层与他相关的 NPC 与物品同时消失，逻辑一致
- **不修改**：扎尔（Zhar the Mad）与鲜血战神（Warlord of Blood）—— 这两个是玩家要打的目标，完成后照常刷新没有问题；斯诺特斯皮尔已在上一轮修过

### 2026-12-06 上午（任务道具不能存仓库）

- **十件任务道具禁止放入仓库**：魔石、酒店招牌、金色药剂、愤怒铁砧、黑蘑菇、大脑、长满真菌的书、幽灵药剂、鲜血石、拉扎鲁斯之杖
  - 规则放在 `qol/stash.cpp` 的 `IsItemAllowedInStash()`（原来只拦竞技场药水），它是**所有入库路径的唯一闸门**：往仓库格拖放（`CheckStashPaste`）与 Ctrl 点击快速转移（`AutoPlaceItemInStash`）都走它
  - 这个函数原本在 `stash.cpp` 的匿名命名空间里，为了让 `inv.cpp` 也能用，移到了 `namespace devilution` 作用域并在 `qol/stash.h` 声明
  - Ctrl 点击被拒绝时给提示「任务道具不能放入仓库」；拖放被拒绝时静默（与竞技场药水一致）
  - 顺带修掉一个潜在崩溃：关闭仓库时若手持物品放不进背包/腰带/仓库会 `app_fatal("No room for item")`；任务道具现在被仓库拒绝，因此改成**留在光标上**而不是结束游戏
  - 理由：仓库是**共享**的、且任务进度属于角色，把任务道具存进仓库会让任务链断掉（例如把金色药剂存进去后忘记，或换角色取出）

### 2026-12-06 中午（魔石等三件任务奖励重复获取）

上一轮修任务道具时**漏了魔石**（`InitItems` 里的 `SpawnRock()` 仍然只判断 `IsAvailable()`），同时复查又发现两处同类问题：

- **魔石**（`items.cpp`）：`SpawnRock()` 现在要求 `Q_ROCK._qactive != QUEST_DONE` 且**背包里没有魔石**——武器架随关卡重建，原本每次读档都能再拿一块
- **明眼护符**（`objects.cpp` 目盲之书）：护符的生成原来只受"书本物体帧"控制（物体状态，重建关卡即重置），现在要求 `Q_BLIND._qactive != QUEST_DONE` 且背包里没有明眼护符
- **阿凯尼的荣耀**（`objects.cpp` 鲜血祭坛）：同样只受祭坛计数器控制，现在要求 `Q_BLOOD._qactive != QUEST_DONE` 且背包里没有该甲

至此任务专属奖励的"只发一次"全部落在**任务状态 + 背包持有**两个条件上，关卡重建不再产生重复物品。

### 2026-12-06 中午（任务场景在任务完成后不再生成）

按设计把"任务结构体"本身也从关卡里去掉，而不只是停发物品：

- **魔石台子**（`objects.cpp` `InitObjects`）：`OBJ_STAND` 只在 `Q_ROCK` 未完成时放置——原来台子随每层重建，站上去就有一块魔石
- **黑蘑菇丛**（同文件）：`AddMushPatch()` 同样加上 `Q_MUSHROOM != QUEST_DONE`，任务完成后第 9 层不再长出蘑菇丛
- **目盲之厅**（`levels/drlg_quests.cpp` `DRLG_CheckQuests` + `monster.cpp` `PlaceQuestMonsters`）：`DrawBlind` 的地形与 `blind2.dun` 的怪物/书本都跳过；原来 `IsAvailable()` 不排除 `QUEST_DONE`，房间与书每次重建
- **鲜血祭坛**（同上两处）：`DrawBlood` 与 `blood2.dun` 一并跳过，血书、祭坛、塞满的孔洞都不再重建
- **愤怒铁砧**（`monster.cpp`）：`anvil.dun` 密室不再生成
- **奥格登招牌**（补完）：之前只拦了"怪物不生成"（`PlaceQuestMonsters`），地形与箱子仍在生成。现在 `DRLG_CheckQuests` 跳过 `DrawLTBanner`，`OBJ_SIGNCHEST` 也不再放置，整个营地随任务完成一起消失
- 其它任务场景（屠夫、骷髅王、白骨密室、鲜血战神、拉扎鲁斯密室）**未改动**

### 2026-12-06 下午（1.0 前置：修复六个严重问题）

审计出 36 条问题，先修最严重的六条：

- **买东西不花钱、仓库金币被扣成负数**（v0.3 金币改造的回归）：`TakeGold()` 原来的循环上界是 `player._pNumInv`，而金币堆放在 `InvList[40]` 且**不计入** `_pNumInv`，于是永远扫不到它 → 返回未付的余额 → `TakePlrsMoney` 整笔从 `Stash.gold` 扣（可为负），`ValidatePlayer` 下一帧又把 `_pGold` 从没动过的堆里重算回来。现在循环覆盖整个 `InvList`（跳过空条目），金币堆重新参与支付
- **凹槽宝石加成重复叠加**：加成直接写进物品自身的 `_iFMinDam/_iLMinDam/_iPLToHit/_iPLDamMod/_iFlags`，而这些字段**随物品存盘**，`Ed3eLoadSockets()` 每次读档又调用一次 `Ed3eApplySocketBonuses()`，于是每读一次档就再加一遍；插第 2、3 颗宝石时前面的也会重复应用
  - 新增效果位 `ItemSpecialEffect::SocketBonusApplied`（`1U << 29`，原本空闲）作为"已结算"标记
  - `Ed3eApplySocketBonuses()` 只在标记未置位时结算并置位；把单颗宝石的结算拆成 `ApplyOneGemBonus()`，插入宝石时**只结算新插入的那颗**
  - 读档路径不再重复结算（记录里已经带了加成）；只有"按种子重新生成物品"的路径（`UnPackItem`、多人 CF 不匹配重建）才补一次结算，因为那些路径的数值字段被重建过
- **仓库里的带孔装备读档丢槽、丢宝石**：`LoadStash()` 只调 `LoadAndValidateItemData()`，漏了 `Ed3eLoadSockets()`（其它路径都有），取出来没孔，下次 `SaveStash` 把 `dwBuff` 写成 0 永久丢失。已补
- **属性 ≥256 读档被截成 8 位**：`UnPackPlayer()` 里遗留 `std::min<uint8_t>(packed.pBaseStr, …)`，16 位属性改造后仍把两端截成 8 位（256→0、275→19）。四处改为 `std::min<int>`
- **`SaveHeroItems` 容量按 40 格算却写 41 格**：`itemCount` 用的是 `InventoryGridCells`（40），而循环是 `for (const Item &item : player.InvList)`（41 条，含隐藏金币堆）→ 超出容量的最后一条被 `SaveHelper` 静默丢弃，读取端按 40+8 解析后整体错位。改为只写前 40 格
- **宝石掉在已有物品的格子上会吞掉那件物品**：`SpawnQuestItem()` 直接写 `dItem[x][y]`，`randarea == 0`（宝石掉落正是这种）时不做空位检查 → 原物品既画不出也捡不起来。现在若目标格被占用，就在 8 格半径内找最近的空位

### 2026-12-06 下午（六条严重修复的复核）

六条修完后逐条复核代码，并给测试版加了一个**自检键 F12**（`ed3e/test_build.cpp`，仅测试版编译，正式版里没有这些字符串）：

| 自检项 | 检查内容 |
|---|---|
| gem bonuses are applied once | 一把 2 孔白剑（碎裂红宝石 + 裂开红宝石），连调两次 `Ed3eApplySocketBonuses()`，火焰伤害必须是 3-5 且第二次调用不再增加 |
| spawn keeps the item already on the tile | 同一格先放药水再放魔石，`dItem` 必须仍指向药水 |
| 16 bit attributes survive the hero record | 用 `pBaseStr 300 / pBaseMag 275 / pBaseDex 256 / pBaseVit 400` 走一遍 `UnPackPlayer()`，四个值必须原样保留 |

复核中发现并修正了自己第一版的两处问题：

- **`SpawnQuestItem` 的空位搜索范围过大**：第一版用 `ItemSpaceOk()` 搜索半径 8，而 `ItemSpaceOk` 还会检查怪物/玩家格 —— 在**关卡生成期间**调用（铁砧、鲜血石都是 `randarea == 0`）时那两个格子还停留在上一层，可能把任务道具挤到奇怪的位置。改成只在**目标格已被物品占用**时搜索，并且只看 `dItem`（物品本来就可以和怪物同格）
- **`TakeGold` 的扩展范围**：确认它只有 `TakePlrsMoney()` 一个调用者（没有别的玩家下金币的路径），扩展后 `RemoveInvItem` 分支不可达但无害；`Ed3eSaveSockets` 的 `dwBuff` 位（5-6 槽数、7-21 宝石）与引擎位（bit0 `CF_HELLFIRE`、bit1-4 `CF_UIDOFFSET`）不冲突，新加的 `SocketBonusApplied = 1U << 29` 也和所有既有效果位不重叠，且代码里没有用 `_iFlags ==` 做全等比较的地方

### 2026-12-06 下午（药水捡不起来）

- 现象：地面上的**药水**（红/蓝/黄都算）点上去没反应，必须走开一会儿再回来捡；装备类完全正常
- 根因：`Item::_iRequest` 这个"已经有人请求拾取"的标记只有 `RespawnItem()` 会清 ✗
  - 药水专属的 **自动拾取**（`qol/autopickup.cpp`，按设置里的"自动捡红/蓝/黄药"数量）每帧对相邻药水调用 `NetSendCmdGItem(...)` 并置 `_iRequest = true`
  - 手动点击相邻物品走的是 `player.cpp` 的 `ACTION_PICKUPITEM`，那里有 `!item->_iRequest` 的守卫 ✗ → 只要标记没被清掉，**点击就被永久拦下**（装备不走自动拾取，所以没有这个标记，也就正常）
  - 请求一旦被丢弃（例如 `gbBufferMsgs == 1` 期间 `OnRequestGetItem` 直接 return，不入缓冲），标记就再也不清 → 该物品整局都点不动
- 修法：
  - `ACTION_PICKUPITEM` 去掉 `!item->_iRequest` 守卫：重复拾取的真正保护是 `GetItemRecord()`（6 秒去重），这个标记只是冗余的优化
  - 自动拾取在**放弃**某个物品时（数量已够 / 背包腰带都满）把自己设的标记清掉，不再留坑
- 附带：测试版启动进入城镇时**自动**跑一次不碰世界的自检（宝石加成幂等、16 位属性），日志里必有结果，不用再按 F12；F12 仍然保留，额外再跑"同格物品接管""格子上已有物品不被覆盖"两项（这两项会在角色旁边生成几件测试物品）

### 2026-12-06 下午（药水捡不起来·第二次修复，找到真因）

上一轮改的 `_iRequest` 守卫不是主因（改完仍有问题）。重新按"**只有药水坏、装备正常**"这一条排线后找到真正的机关：

- **`itemrecord` 六秒去重被错误地当成"已拾取"**：`OnRequestAutoGetItem()` 里
  ```cpp
  AutoGetItem(*MyPlayer, &Items[message.bCursitem], message.bCursitem);
  SetItemRecord(dwSeed, wCI, wIndx);      // ← 无论有没有真的捡起来都记录
  ```
  `AutoGetItem` 在**背包/腰带/佣兵都放不下**时只是提示 `ICantCarryAnymore` 并 `RespawnItem`，物品还留在地上，但记录已经写了 → 接下来 **6 秒内**任何拾取请求都会被 `GetItemRecord()` 静默拒绝
- **自动拾取每帧重试**：`qol/autopickup.cpp` 每个游戏帧都对相邻药水发一次请求并把去重记录重新"续期" → 那 6 秒窗口永远滚动 → **点击也没反应**，必须等一批被捡走、窗口空出来才能再捡
- 为什么只有药水：装备不走自动拾取，而且点击装备走 `InvGetItem`（直接进手上，永不失败）；药水走 `AutoGetItem`（先进腰带/背包，放不下就失败）

修法：

- `AutoGetItem()` 改为返回 `bool`（是否真的拿走），`OnRequestAutoGetItem()` **只在真的拿走时**写 `SetItemRecord`
- 自动拾取遇到"请求已在进行中"的物品（`_iRequest`）就跳过，不再每帧重发，记录不会被无限续期
- 保留上一轮的改动：点击相邻物品不再被 `_iRequest` 拦下

另外按反馈删掉了测试版的 **F12** 自检键（它会往地上生成测试物品，容易误解）。自检改为**进入城镇时自动跑一次**，只做不碰世界的两项（宝石加成幂等、16 位属性），结果直接写日志。

### 2026-12-06 下午（药水"冷却"定位并修复）

日志（测试版新增的 `ed3e-pick` 追踪）把整条链路打出来了：

```
ed3e-pick: auto seed=542988476 ci=16 idx=24 a=1 b=0 c=0
ed3e-pick: auto seed=542988476 ci=16 idx=24 a=0 b=0 c=1     ← a=0 表示被拾取记录拒绝
...（同样的行重复 16 次，每次都是一次点击）
ed3e-pick: auto seed=542988476 ci=16 idx=24 a=1 b=0 c=1     ← 六秒后记录过期
```

结论：被拒绝的原因是 **`GetItemRecord()` 的六秒去重**，而且地上那几瓶药水的 **`_iSeed` 完全相同**（`542988476`）、`_iCreateInfo` 相同（`ci=16` = `CF_PREGEN`）、`IDidx` 相同（`idx=24`）——去重键 `(seed, ci, idx)` 就是这三样，所以**第二瓶药水被当成"第一瓶的重复请求"挡掉了**，一直挡到六秒窗口过期为止。这就是玩家感觉到的"连续捡两瓶就出现冷却"。

- 为什么只有药水：药水是最常**成堆掉落/丢弃**的同类物品，同种子同 ci 的概率最高；装备几乎不会出现完全相同的三元组
- 修法：这个六秒去重是**联机**用来吞掉重复拾取请求的（防止同一件物品被两个客户端各捡一次），**单人模式并不需要**
  - `OnRequestGetItem()` / `OnRequestAutoGetItem()` 读取记录时改为 `!gbIsMultiplayer || GetItemRecord(...)`
  - 两个写记录的地方同样只在联机时写
  - 单人下的防重复仍由原有的两道保护承担：`dItem` 必须仍指向该格（`InvGetItem` / `AutoGetItem` 开头检查），以及 `FindGetItem(seed, ci, idx)` 必须还能找到该物品
- 同时保留上一轮的改动：`AutoGetItem()` 返回是否真的拿走（失败不写记录）、自动拾取不重复请求在途物品、点击不被 `_iRequest` 拦下

### 2026-12-06 下午（修七个"可无限获取"漏洞）

- **幽灵药剂（培平补发）**：补发条件原来查背包 / 腰带 / 地面 / 仓库，**不查佣兵背包** —— 把药剂塞进佣兵背包再找培平就能再要一瓶（=+3 全属性），每个会话都能刷。新增 `inv.h/cpp` 的 `PlayerOwnsItem()`（**身上装备 + 背包 + 腰带**一起查），并把佣兵背包纳入判断
- **蘑菇丛回退任务状态**：`OperateMushroomPatch()` 原来把 `_qvar1 = QS_MUSHSPAWNED` 写在守卫外面 —— 只要任务仍 ACTIVE、手里没有蘑菇，就能把已经走到"蘑菇已交/大脑已交"的阶段**打回去**，于是又能把黑蘑菇交给艾德莉亚、再拿大脑、再换一瓶幽灵药剂。现在只在 `QS_TOMEGIVEN`（或 `QS_MUSHSPAWNED` 且蘑菇丢失）时产出，**绝不回退状态**
- **明眼护符 / 阿凯尼的荣耀**："已拥有"判断只查背包，**穿着不算** ✗ 于是换难度后穿着装备再刷一次。改用 `PlayerOwnsItem()`（含装备栏）；并且"已经拥有但任务尚未完成"时直接把任务置为完成，避免出现"因为身上有护符反而拿不到、任务永远卡住"
- **拉扎鲁斯之杖**：交给凯恩后任务只是 `QUEST_ACTIVE`（`_qvar1 = 2`），原守卫只拦 `QUEST_DONE` ✗ 所以还能再拿一把。现在要求 `_qvar1 < 2`（尚未交给凯恩）且身上没有杖
- **拉齐达南**：守卫加在 `PlaceQuestMonsters` / `GetLevelMTypes`，但 `PlaceUniqueMonsters` 只过滤 `QUEST_NOTAVAIL` ✗ —— 第 14 层随机抽到 `MT_RBLACK`（血骑士）作为基础怪时，他会作为独特怪被重新放置。现在 `PlaceUniqueMonsters` 也跳过 `QUEST_DONE` 的拉齐达南
- **迪亚波罗宝石掉落滚两次**：`MonsterDeath()` 已经先调 `SpawnLoot()`（其中含宝石判定），`DiabloDeath()` 里又调了一次 —— 删掉后者（原注释"迪亚波罗不走 SpawnLoot"是错的）
- **多人宝石掉落用错难度**：`Ed3eTryDropGem()` 用本机的 `Ed3eActiveDifficulty` 掷骰，主客难度不同就会生成不同宝石（甚至一方有、一方没有）。联机时改用 `sgGameInitInfo.nDifficulty`（由主机同步），单人仍用本机难度

### 2026-12-06 下午（任务卡死 + 召唤物四连修）

**任务卡死（丢道具后永久卡关）**

- **金色药剂**（`quests.cpp` ResyncQuests）：原来"状态推进"与"发物品"是同一步 —— `_qvar1` 一旦变成 1 就再也不发，药剂丢了荣耀任务就永远做不完。现在拆开：状态照旧只推进一次，发物品改成"当前不存在就补发"（`PlayerOwnsItemEverywhere` + `IsItemOnLevel` 保证不重复、幂等——`ResyncQuests` 在一次进层的存储层恢复路径上会跑两遍）。另加 `_qvar2 != QS_VEIL_ITEM_SPAWNED`（药剂已经交给拉齐达南之后不再补发，避免刷第二件钢铁面纱）
- **鲜血石**（`quests.cpp` ResyncQuests 新增一段）：血书只在 `_qvar1 == 0` 时发一块石头，丢了就再也拿不到 → 阿凯尼的荣耀永久拿不到。现在在 `Q_BLOOD` 的层上、任务进行中且"石头不在身上也不在地上"时补发一块

**召唤物（四个确认缺陷）**

- **召唤物命中率恒为 0**：`Monster::toHit()` 对所有玩家随从返回 `golemToHit`，而只有原版傀儡的 `InitGolem()` 会写它；本改版的三种召唤物走 `AddMonster/InitMonster` → 恒为 0 → `MonsterAttackMonster()` 的 `if (hit >= hper)` 每次都直接返回，**血骑士与复活怪永远打不中**。现在召唤时按各自的法术等级写入：岩浆魔用 `Elemental` 等级、血骑士用 `Golem` 等级（召唤它就是魔像法术）、复活怪用 `Resurrect` 等级，公式与原版傀儡一致 `5 × (等级 + 8) + 2 × 角色等级`
- **击杀归属**：`MonsterAttackMonster()` 用 `Players[attacker.goalVar3]` 记录随从的击杀，`InitMonster` 把它留成 0（单人恰好是 0 号玩家）。召唤时写入召唤者 id；同时给那处索引加了 `playerId < Players.size()` 守卫 —— `MegaAi`/`ScavengerAi` 会把这个字段当他用（4 / 10），而单人下 `Players` 只有一个元素，命中问题修好后这条路径就真的会被走到了
- **血骑士伤害写成 64**：`minDamage/maxDamage` 是**整点数**（`RandomIntBetween(mind, maxd) << 6` 才是定点展开），所以 64 = 每下 64 点。改回设计的一击 **1 点**（纯坦克）
- **岩浆魔火球伤害被截断**：同样两个 `uint8_t` 字段里写 `fireballDamage * 64`，按 256 取模 —— `42 × 64 = 2688 → 128`（虚高）、`52 × 64 = 3328 → 0`（完全无伤）。改为直接写伤害值（上限 255），并把那段"怪物伤害是定点"的错误注释改正
- **孤儿回收器误杀天然血骑士**：回收逻辑原来按**怪物类型**判断"是不是我们召唤的"，而 `MT_RBLACK` 本身就是 13/14/16 层的普通怪 → 进这些层第一帧全灭、还照常给经验与掉落（白拿）。新增怪物标志位 `MFLAG_ED3E_SUMMON`（bit 14，`Monster::flags` 是 `uint32_t` 且随存档保存，不冲突），只有带这个标记的实例才会被回收；同时把"被追踪的复活怪"也加入豁免（原来只豁免岩浆魔）

### 2026-12-06 下午（任务奖励守卫统一 + Gharbad / 拉扎鲁斯收尾）

审计扫尾（子智能体全量复核了所有任务奖励生成点）后的统一与补漏：

- **"是否已拥有某任务道具"统一到一个函数**：`PlayerOwnsItemEverywhere()`（装备栏 + 背包 + 腰带 + **手上** + 仓库 + 佣兵档案的装备与背包），并把仍在用"只查背包"的 `HasInventoryItemWithId` 的几处全部换掉 —— 魔石、愤怒铁砧、大脑、长满真菌的书、酒店招牌箱、鲜血石（祭坛链）、多人金色药剂。这些物品本身不能卖也不能叠加，之前只会在佣兵背包里出现"第二份"，现在一并堵上
- **`PlayerOwnsItem()` 补上 `HoldItem`**：背包满时拾取会先进手上，原来"正在手上"不算拥有
- **Gharbad（虚弱）**：他的礼物是**对话奖励**、不是战斗的一部分（与屠夫/骷髅王/扎尔/鲜血战神不同），但放置时只过滤 `QUEST_NOTAVAIL` ✗ → 任务完成后每次读档他都会带着礼物回来。现在放置、死亡掉落、对话送礼三处都加上 `QUEST_DONE` 判定
- **Snotspill（鼻屎）**：放置同样只过滤 `NOTAVAIL` ✗ → 任务完成后仍可能作为独特怪出现并能刷独特掉落。现在也跳过 `QUEST_DONE`
- **拉扎鲁斯**：他重新出现时会把 `Q_BETRAYER._qvar1` 从 7/8 **回退**到 5/6 ✗ → 会让凯恩的收尾对话失效。两处脚本写入改为"只在更小时推进"，不再回退

### 2026-12-06 下午（荣耀任务最后一个残留窗口）

- 上一批的补发解决的是"**药剂丢在地上**"这一类。审计又指出还有一个窗口：**把药剂交给拉齐达南之后、他说完台词之前退出游戏**（他的死亡与 `QUEST_DONE` 只在台词播完时发生，`monster.cpp` LachdananAi），存档里会留下"任务 ACTIVE、药剂已消耗"的状态 —— 重进后重新生成的拉齐达南要一份**游戏里已经不存在**的药剂，而我上加的守卫会拒绝再发一瓶（那会是重复奖励）→ 任务仍然卡死
- 修法：把原本只在**联机**里做的状态恢复搬到单人（`quests.cpp` ResyncQuests）：`_qvar2 == QS_VEIL_ITEM_SPAWNED` 时，重新生成的拉齐达南直接带着 `TEXT_VEIL11` + `MFLAG_QUEST_COMPLETE` 出现，于是他一开口就走完收尾、按剧本死亡、任务置 DONE
- 代价说明：这种情况下**钢铁面纱不会再掉**（它掉在上一局的地图上）。**宁可少一件装备，也不要任务永久卡死** —— 如果你希望改成"掉落一件钢铁面纱给玩家"，我可以把面纱也接进同样的补发逻辑

### 2026-12-06 下午（阿凯尼的荣耀 / 钢铁面纱：捡起才算完成，丢了不再补）

按"**捡起来才算完成任务，之后丢了是玩家的事**"的口径收尾：

- **更正一条我上一条说错的**：阿凯尼的荣耀其实**不是**"生成即完成"——完成判定一直在 `CheckQuestItem()` 里，也就是**捡起来时**才置 DONE。真正的问题是**祭坛计数器 `_oVar6` 只活在关卡实例上**：荣耀生成后没捡就退出，重进后计数器归零 → 可以重新走一遍三块石头的流程再拿一件 ✗（等于无限刷）
- 修法：
  - `OperatePedestal()`：**插石头就累加 `Q_BLOOD._qvar2`**（原来只在联机累加），这个计数随难度快照保存 ✓
  - `AddPedestalOfBlood()`：重建关卡时用 `_qvar2`（上限 3）**恢复祭坛计数器** → 已经插满三块就保持插满、`OperatePedestal()` 直接返回 → **荣耀只可能生成一次** ✓ 丢了就是丢了 ✓
  - `ResyncQuests()` 里的鲜血石补发加 `_qvar2 < 3` 条件：链走完后不再发石头，避免"补石头 → 再走一遍"的循环 ✓
  - 顺带也就修掉了审计指出的那处"关卡重建导致祭坛链归零"的卡死风险：中途退出后计数器还在，石头没了也会补 ✓
- **钢铁面纱**：新增 `CheckQuestItem()` 分支 —— 捡起 `IDI_STEELVEIL` 时把 `Q_VEIL` 置 DONE（幂等）。原本任务是靠拉齐达南台词结束时完成的，现在"拿到奖励"也算完成；**丢失后不再补发** ✓

### 2026-12-06 下午（存档健壮性：四条坏档路径）

- **仓库读档先循环后校验**（`LoadStash`）：`pages` 直接从文件读出来就拿来当循环上界，而校验在**读完页数据之后**才做 —— 一个被改坏或写坏的存档里 `pages = 0xFFFFFFFF` 会导致约 42 亿次循环、每次写 100 个格子，等于卡死 + 内存爆掉。现在先把 `pages` 和每个 `page` 都夹在 `CountStashPages`（100）之内再走，越界直接按"仓库数据无效"处理（`CountStashPages`/`LastStashPage` 从 `stash.cpp` 挪到 `stash.h` 供读档代码共用）
- **`UnPackPlayer` 信任文件里的 `_pNumInv`**：它被用作遍历 `PlayerPack::InvList`（只有 40 格）的上界，坏档里大于 40 就会越界读；现在 `std::clamp(…, 0, InventoryGridCells)`
- **快速读档（F3）把槽位状态搬到新物品上**：`LoadItemData()` 逐字段解码到**已存在**的 `Item` 上，而凹槽数/宝石不在记录里（编码在 `dwBuff`）→ 读档后旧物品的槽位与宝石残留到新物品上。现在解码结束时用记录里的 `dwBuff` 重建槽位状态（`Ed3eLoadSockets`），与佣兵/仓库/网络路径一致
- **仓库格子索引不校验**：`RemoveStashItem()` 用存档里的格子值直接索引 `stashList` 做尾部交换，引用不存在时会越界写；`UseStashItem()` 同样直接取 `&stashList[c]`。两处都加了 `size()` 校验（损坏引用按"没有这件物品"处理，不崩溃）

### 2026-12-06 下午（召唤物/战斗数值收尾：20-22）

- **同伴死亡不清除追踪索引**：死亡处理里用 `Ed3eGetElemental() == &monster` 判断，而这两个 getter 在"已无血"时返回 `nullptr` —— 而怪物死亡一开始就把 `hitPoints` 清零 ✗ 于是 `Ed3eOnElementalDied()` / `Ed3eOnReviveDied()` **从来没被调用过**，索引一直指向已释放的槽位；槽位被别的怪复用时，那个怪会被当成同伴去**跟随、瞬移、甚至被"退役"杀死** ✓
  - 新增 `Ed3eIsTrackedElemental()` / `Ed3eIsTrackedRevived()`：**按 monster id 比较**，不看血量 ✓ 死亡处理改用它
- **钻石放在头盔/甲/盾上也加"对亡灵伤害"**：`Ed3eSocketUndeadDamagePercent()` 只按宝石种类判断，不看槽位 ✗ 三件装备各塞一颗完美钻石 = **+300% 对亡灵伤害**，而提示里只写敏捷/魔法抗性 ✗
  - 现在只对**武器**生效（`IsWeaponType(item._itype)`），与宝石表的"武器列"一致
- **骨灵会锁定自己的召唤物**：`lockOnNearest` 用 `FindClosest(from, 19)`，而它不排除玩家随从 ✗ 于是骨灵追着岩浆魔/血骑士/复活怪飞过去 —— 玩家弹道不伤随从 → **穿过去、白费一发**
  - 新增 `FindClosestEnemyForSpirit()`：同样的搜索但跳过 `isPlayerMinion()`，骨灵只用它

### 2026-12-06 下午（显示与文案七条）

- **地狱火伤害显示低了约 8 倍**：`GetDamageAmt(SpellID::Inferno)` 还是原版占位 `{3, level+4 + 一半}`，而真实伤害是每段 `(8i + 16) × 1.5`（`i ∈ [0, 等级]`，一段一次命中、`isDamageShifted = false` 所以就是整点伤害）。改成 `{24, 12 × 等级 + 24}`，与代码一致
- **骷髅宝石提示与实现不符**：提示原来直接印宝石表的 2%/3%/4%，而引擎只有"随机吸血（0 ~ 伤害的 1/8）"和固定 3%/5% 几种旗标。现在提示改为描述真实效果（复用原版文案 `hit steals 3% life` / `hit steals 5% mana`，新增 `random life steal`）
- **两处仍直读 `_iSockets`**：地面物品的信息行（`items.cpp` `GetItemStr`）与商店描述（`stores.cpp` `PrintStoreItem`）改用唯一判定入口 `Ed3eSocketCount()`
- **佣兵两条文案没进翻译**：
  - 雇佣行代码是 `"{} (level {:d}) - {:d} gold"`，而译文目录里是 `"{} (level {}) - {} gold"`（格式符被改过）→ 查不到，显示英文。补了正确条目：`{}（等级 {:d}）- {:d} 金币`
  - `"Your mercenary has fallen."` 目录里根本没有 → 补 `你的佣兵已经阵亡。`
- **净化后的城镇喷泉读档又变脏水**：`LoadGame` 里是 `InitQuests()` → `LoadGameLevel()` → `Ed3eApplyProgress()`，而城镇是在第二步生成的，当时任务表还是全新的 → 喷泉按"未净化"画，单人下也没有任何代码会修回来。改成**先应用进度再生成关卡**
- **`CloseStash` 提前 return 导致仓库标志没清**：上一轮为"任务道具被仓库拒收"加的 `return` 让 `IsStashOpen` 留在 true（面板关不掉、Ctrl 点击还在往仓库搬）。重构为"腰带 → 背包 → 仓库（若允许）"依次尝试，都放不下就把物品留在光标上，**仓库照常关闭**
- **`build_zh.py` 静默丢掉 29 条翻译**：polib 的 obsolete 标记是**属性** `entry.obsolete`，不是 `flags` 里的字符串 —— 而合并脚本用 `'obsolete' not in candidate.flags` 判断 ✗ → 仍然匹配到已废弃条目 → 因为 msgstr 相同所以不更新 → 而 `save_as_mofile()` 跳过废弃条目 → 这些翻译从编译目录里消失。改用 `not candidate.obsolete` 后：合并条数 231 → **260**（补回那 29 条），目录总数 2394 → **2423**，`Restart In Town`、`To hit`、`Heart`、`FPS Limiter` 等确认已进入 `zh_CN.mo`

### 2026-12-06 下午（骷髅宝石：说清"3% 是伤害的 3%"）

- 澄清语义：引擎里 `skdam = 3 * dam / 100` —— 3% 指的是**这次命中造成的伤害的 3%** 转成生命/法力，不是触发概率。原版文案 `hit steals 3% life` 容易被读成概率，中文尤其
- 因此提示文字改成明确的说法（新增三条翻译）：
  - `steals {:d}% of the damage as life` → 「偷取 {:d}% 伤害的生命」
  - `steals {:d}% of the damage as mana` → 「偷取 {:d}% 伤害的法力」
  - `steals a random share of the damage as life (up to 1/8)` → 「随机偷取生命（最多为伤害的 1/8）」（对应引擎的 `RandomStealLife`：`GenerateRnd(dam / 8)`）
- 已知偏差（数据表 vs 引擎）：设计表要求吸血 2%/3%/4%、吸魔 1%/3%/3%，而引擎只提供 3%、5% 与"随机 0 ~ 1/8"三种旗标，所以界面上会显示实际生效的那一档（3% 或随机）。**若要完全按表实现 2%/4%**，需要给 `Player` 加两个派生百分比字段（照 `_pIDamVsUndead` 的做法）并在近战/物理弹道里按百分比结算——这一步尚未做，等确认

### 2026-12-06 下午（骷髅宝石完全按表：2/3/4% 吸血、1/2/3% 吸魔）

引擎自带的吸血/吸魔旗标只有 3%、5% 与"随机 0 ~ 1/8"，无法表达设计表的 2%/4% —— 上一轮只是把提示改成实际生效的那一档（妥协）。这一轮改为**完全按表生效**：

- `Player` 新增两个派生字段（照 `_pIDamVsUndead` 的先例，**不写存档**，读档后由 `CalcPlrItemVals` 重算）：
  - `int _pILifeSteal = 0;`
  - `int _pIManaSteal = 0;`
- `ed3e/sockets.{hpp,cpp}` 新增 `Ed3eSocketLifeStealPercent()` / `Ed3eSocketManaStealPercent()`：只认**武器**上的骷髅（`GemKind == 4`），按品级累加宝石表的数值
- `CalcPlrItemVals()` 把它们累加进上面两个字段；宝石**不再**设置引擎的 `StealLife3/5`、`RandomStealLife`、`StealMana3/5` 旗标（否则会叠加两次）
- `player.cpp` 近战结算里按 `percent * dam / 100` 精确回血/回蓝（与引擎自己的 `skdam = 3 * dam / 100` 同尺度、同上限裁剪）
- 提示文字现在写**真实数值**：「偷取 2% 伤害的生命」「偷取 1% 伤害的法力」
- **旧存档兼容**：以前用旗标表达宝石吸血的带孔白装，读档时会清掉这些旗标（普通品质的带孔装备只可能从宝石得到它们），避免"旗标 3% + 新百分比"双算
- 因为改了 `Player` 结构，做了一次 `--clean-first` 全量重编

**结果**：碎裂/裂开 2%、普通/无暇 3%、完美 4% 吸血；碎裂 1%、裂开/普通 2%、无暇/完美 3% 吸魔 —— 与设计表逐档一致

### 2026-12-06 下午（潜在风险三条，审计结案）

- **`monstdat` 删行导致 `.DUN` 里的怪指向空数据**：本改版删掉了"黑死病"那一行，而 `monstdat` 是按 id 键控的 —— id 4 仍然映射到 `MT_YZOMBIE`，但它的数据是默认构造的（`availability Never`、`ai = MonsterAIID::Invalid`）。随机生成器会过滤 `Never` ✓，可 `.DUN` 预制件是**按 id 点名**的 ✓ → 该格会放出一只 AI 无效的怪 → 第一次 tick 就 `AiProc[-1]`。现在 `SetMapMonsters` 遇到"类型无数据（`ai == Invalid`）"直接跳过该格并写日志，不会再生成这种怪物
- **`spelldat.tsv` 比枚举短 11 行**：表里 40 行（覆盖 `SpellID 0..40`），枚举到 51（`Immolation`、`Warp`、`Reflect`、`Berserk`、`RingOfFire`、`Search`、`RuneOf*` 全是地狱火法术）。表补齐到 52 条（新增 11 行占位：无法术书、无法杖、无消耗，与已有的 `Mana/Magi/Jester` 占位行同构），并给解析器加了 `assert(SpellsData.size() == SpellID::LAST + 1)`（`misdat` 一直有类似断言，`spelldat` 之前没有）
- **多人 `dwBuff` 被按 16 位交换**：凹槽数与宝石编码在 `dwBuff` 的 bit 5..21 上，而 `IsPItemValid`（`msg.cpp`）与 `UnPackNetItem`（`pack.cpp`）用 `Swap16LE` 处理这个 **32 位**字段 → 槽位数据被截断。两处改为 `Swap32LE`；另外网络重建物品的接收端（`RecreateItem(const Player&, const TItem&, Item&)`）之前缺 `Ed3eLoadSockets` + `Ed3eApplySocketBonuses`，收到带宝石的物品会变成空槽 → 已补，与单人各路径一致

## v0.2 —「存档更新」

- 单人模式与多人模式共用同一个存档（`single_#.e3s`），同一个角色可以在两边继续玩
- 改为暗黑二式进度：存档只保存角色与任务进度；同一局内换层会保留该层状态，退出游戏重进才重新生成地图并从城镇开始
- 三种难度：普通 / 噩梦 / 地狱。击杀当前难度的迪亚波罗解锁下一个难度，选完角色后选择难度
- 迪亚波罗死亡后先播放死亡动画，然后有 60 秒可自由操作的红色倒计时，结束后强制进入结局动画
- 修复 60 秒倒计时期间无法操作、镜头还锁在迪亚波罗身上：迪亚波罗死亡时引擎会冻结玩家的处理（`gbProcessPlayers = false`）并把镜头一格一格推向迪亚波罗，而原版是“等动画播完直接进结局”，所以冻结一直没人解除；现在倒计时一开始就交还操作权并把镜头拉回主角，60 秒内可以正常走动、开面板、攻击，倒计时仍在屏幕上方照常走
- 修复“进入已通关的难度后卡死”（播放迪亚波罗死亡音效后动不了）：引擎在开始一局时会检查迪亚波罗任务是否已完成，完成就播死亡音效并冻结玩家处理（原版的意思是“这局已经通关了”，因为原版打完就结束）；这个改版通关后要接着玩下一个难度，所以现在不再冻结，读已通关的存档照常可玩
- 修复“打死迪亚波罗后所有任务都没了”（换到新难度后任务变成 0 个、NPC 也不给任务）：任务进度是按难度分开存的，刚解锁的新难度那一栏还是空的；读档时把这份空进度套回任务表，等于把所有任务标成“不可接”。现在发现该难度没有任何进度时，就按新游戏那样初始化任务表并存成该难度的进度（同时多人房主那条读档路径也一起处理了）
- 难度选择界面排版：三个难度（正常/噩梦/地狱）原来堆在标题下面偏上，现在像选人界面的职业列表一样在标题和按钮之间居中
- 修复“没通关前一个难度也能选下一个难度”（换个角色就解锁了）：难度解锁状态是每个角色各自存档里的，但难度界面读的是上一局留在内存里的进度，所以前一个角色通关过、新角色也能直接选噩梦；现在选完角色先读**这个角色自己的存档**，新角色/没通关的角色只有普通可选
- 60 秒倒计时改为“游戏时间”：打开菜单/窗口失焦等暂停状态下倒计时会停住，不再一边暂停一边倒数
- 任务进度按难度独立保存：每个难度的任务只能完成一次，NPC 奖励只给第一次
- 拉撒路任务完成后：该难度下 15 层的大主教法杖不再生成，不洁圣坛与第 16 层永久开启
- 单人模式下城镇的传送点（第 5/9/13 层）也开启，和多人一样有等级要求
- 多人游戏的任务进度以房主为准
- 移除多人"创建游戏"里的难度与速度选择
- 单人模式不再有手动存档：ESC 菜单里的“保存游戏 / 读取游戏”已移除，进度在换层和退出时自动保存，另有定期自动保存
- 单人模式死亡后按 ESC 直接回到城镇复活（与多人模式一致），不再读取旧存档
- 任务全部开启：单人模式和多人模式都能进行全部任务
- 选人后直接继续存档，不再弹出“加载游戏 / 新游戏”询问（旧的“新游戏”路径会误入多人界面并崩溃，已移除）
- 难度选择界面改用与选人界面相同的边框样式，完整汉化，难度名与说明文字居中
- 选人界面的属性栏（等级/力量/魔法/敏捷/活力）文字居中
- 奔跑改为默认开启：左 Alt 在奔跑与走路之间切换，城镇和地下城都可奔跑；设置里的“城镇中奔跑”已移除
- 键位映射新增“切换奔跑”（键盘默认左 Alt，手柄可自行绑定）；原先占用左 Alt 的“物品高亮”改到右 Alt
- 离开游戏（退出或回主菜单）时立即保存角色与任务进度，单人也生效，避免回档
- 版本号显示为 `ed-3e v0.2`
- 修复雇佣兵移动：改为与玩家相同的动画驱动行走，不再滑动或瞬移；跟随时会绕路，被堵住或拉得太远时会回到玩家身边
- 修复带雇佣兵进游戏时偶发闪退：引擎的站立函数会按玩家槽位写视野表，雇佣兵不在玩家槽位里会越界写内存
- 雇佣兵只打主角看得见的目标：按主角的光照（视野）范围挑敌人，并且要求目标所在格子真的被主角视野照亮，不再隔着墙或拐角去打、也不再追着光照外的怪乱跑
- 修复被雇佣兵打死的怪变成“幽灵”：血量清空却没有走死亡流程，玩家点不上也打不死，它却继续追着你打；现在佣兵打死怪会正常倒地、掉经验与掉落物，没打死也会正常挨打后仰
- 雇佣兵等级始终等于主角等级：主角升级后佣兵立刻跟着升级，生命上限、命中、伤害随之提高，升级时回满血；不再单独计算经验，击杀经验也不再与佣兵平分
- 雇佣兵基础属性就是该职业的初始属性（力量/魔法/敏捷/活力，例如战士 30/10/20/25），不穿装备、不加点时的生命按同职业同等级玩家计算（1 级战士 70 点生命，与主角一致）
- 雇佣兵属性面板（O 键）改用与角色属性界面同一套面板、同一套排版：左上人名固定显示“佣兵”，右上显示该佣兵的职业名（战士/流亡者/巫师），下面是等级、基础/当前四维、生命、护甲等级、命中率、伤害、魔法/火焰/闪电抗性；雇佣兵没有经验、下一级、金币、可分配点数与法力，这些栏位不再显示（面板上留下的是原来的底纹）
- 修复雇佣兵面板（U 背包 / O 属性）与玩家背包互相顶掉：佣兵面板在左边、玩家背包在右边，本来就不重叠，现在可以同时打开——打开佣兵面板不会再关掉玩家背包，开着玩家背包时按 U/O 也不会被吞掉（玩家角色、任务日志、箱子这些同样在左边的面板仍会和佣兵面板互相切换）
- 怪物现在会攻击雇佣兵：近距离的怪物会把它当目标（远了还是追主角），按同职业同等级的护甲与命中判定，打中会掉血、会中断动作并播放受击动画，血量归零则倒下、需要重新雇佣
- 雇佣兵的攻击改为和玩家一样由挥击动画驱动：动作帧才出伤害，动画结束才收招，攻速就是这段动画的时长，不再有一秒一次的无动作“瞬发”伤害
- 法师雇佣兵不再是“远程近战”（站在远处用近战挥击动画隔空造成伤害）：改为法术攻击，每次出手**随机二选一**——50% 火焰弹、50% 电荷弹（一次三发扇形散射），用玩家的施法动作、在动作帧放出真正的飞行弹体，伤害按火焰/闪电抗性结算；施法不消耗法力（佣兵本身没有法力），击杀经验与掉落仍算在主角头上
- 法师雇佣兵攻速减半：施法动画 12 帧结束后再等 12 帧才出手（两次施法间隔约 1.15 秒，之前约 0.6 秒），不再一人压过其他职业
- 雇佣兵装备/背包界面（U 键）改成和角色背包完全一样：左边是暗黑经典的纸娃娃（头盔、胸甲、项链、两枚戒指、左右手）加 10×4 的格子背包，可以直接把东西拖进去、拖回玩家背包、穿上或脱下；装备规则按职业锁手——战士只能用单手近战武器 + 盾，或双手近战武器（杖除外），罗格只能用弓，法师只能用杖，头盔/胸甲/项链/戒指通用；雇佣兵不看属性需求（它的属性就是职业初始值）
- 每个雇佣兵（职业）的装备和背包各自独立、并且跟着存档走：同职业的佣兵死了再招回来，装备和背包原样保留（当作同一个人去养伤了），换一个职业看到的是那个职业自己的东西；旧存档会自动把原来的 40 件物品排进新的格子背包
- 雇佣兵装备界面补上拾取/穿戴音效（之前只有玩家背包有声音）
- 鼠标指向雇佣兵身上的装备或背包物品时，会显示和玩家背包一样的物品浮窗（名称、词缀、属性）
- 雇佣兵属性面板的“当前”一列改为含装备加成（力量/魔法/敏捷/活力），比职业基础值高时像玩家面板一样显示蓝色
- 雇佣兵初始不再自带装备（同暗黑三）：招出来是空手，要自己给它穿；各职业原有装备照旧保留
- 修复重复获取装备：以前每次重新雇佣（以及把装备全脱下来后再雇佣）都会按职业初始装备重新生成一套，等于白送物品；现在雇佣不会产生任何物品
- 修复“脱下雇佣兵装备后属性还在涨、存档里还多出一件”的幽灵装备：引擎清空物品只重置类型、不重置物品编号，脱下来的槽位被当成“还装着”写进存档，读档时又照原样重建成真物品 → 既让属性虚高，也让装备凭空多一件。现在判定一律用“物品是否为空”，脱下的槽位不会再计入属性、也不会写进存档（已经存在的老存档里那些多出来的物品无法区分，需要手动丢掉）
- 罗格（弓箭手）改成真正的远程射箭：装备弓时会在动作帧放出一支真实的箭矢（有飞行、有碰撞、会打墙、有射箭音效，伤害与命中用罗格自己的弓和敏捷计算），不再站在远处“挥拳瞬间命中”
- 罗格没有武器时改为近战（和战士一样）：走到近身再挥击，不再隔着七格凭空造成伤害
- 修复雇佣兵看不见武器：玩家对象没有血量时引擎会当成“死亡”，加载死亡动作时把武器外形一并去掉，所以佣兵一直显示空手（拿弓也只是空手挥击）。现在佣兵的生命值与存档同步，拿什么就显示什么（弓、剑、杖都能正确出现在手上），攻击动画/动作帧也跟着武器走
- 修复雇佣兵换装备时引擎越界写内存：引擎计算装备光照时按“玩家套位编号”写视野表，而佣兵不在玩家套位里、算出来的编号是野值（会写到视野表之外）。现在拿不到套位的玩家对象一律按主角套位处理，并且跳过它的光照/视野更新（佣兵本来就没有自己的光源）
- 商店的“全部修理”现在连雇佣兵穿着的装备和背包里的装备一起修（费用一起算）
- 雇佣兵头像：屏幕左上角显示当前佣兵的职业头像（用暗黑一的战士/罗格/法师头像，套上游戏自带的头像边框，颜色映射到当前关卡的调色板），头像正上方是随生命实时变化的血条；不显示名字
- 给雇佣兵喂药：把红药（生命恢复药水）或黄药（活力恢复药水）拖到佣兵头像上，或者按 Shift + 1~8（腰带热键）就能喂给佣兵；回血量与玩家自己喝药完全一致（按职业的药水系数计算），佣兵满血时会提示“佣兵的生命值已满。”并且不消耗药水
- 修复“对着雇佣兵喂药没反应”：以前只有拖放/快捷键的判断，满血时既不回血也不花药水，看起来就像功能没做；现在满血会弹提示，受伤时正常回血（已用半血佣兵实测：24/49 喝红药到 40，再喝黄药到 49）
- 给雇佣兵喂药现在有声音了（用玩家自己喝药时的同一个药水音效）
- 修复“打开佣兵背包后按 O 打不开佣兵属性”：两个面板的开关没互斥，属性面板其实开了，但绘制时背包面板优先，所以看不到；现在“后开的覆盖先开的”（U 和 O 互相顶掉，和角色/任务面板也一样）
- 修复在佣兵背包/属性界面按 ESC 不关面板、反而弹出游戏菜单：ESC 的“关闭左侧面板”判断里没有算上佣兵面板；现在佣兵面板算左侧面板，ESC 先关它，同理打开角色面板、任务日志、仓库时也会先关掉佣兵面板
- 修复空格子也能喂药：引擎清空物品只重置类型、不重置药水编号，腰带空格会带着上一瓶药的编号被当成“可以喂的药”，佣兵受伤时会白回血；现在空位先判空再判断药水
- 帮助界面（F1）补充佣兵界面按键（U 装备 / O 属性）和喂药操作说明
- 女巫充能法杖、凯恩鉴定物品的选择列表里也会列出雇佣兵身上的装备和背包物品；另外拿着充能/鉴定/修理光标直接点佣兵面板里的物品也能生效
- 主角背包满时，只要佣兵还活着并且背包有空位，捡起的东西会放进佣兵背包；两边都满才真的捡不起来
- 可以更换不同职业的雇佣兵：酒馆里选另一个职业会直接换人（各职业的装备和背包分别保留），选同一个职业才会提示“佣兵相同，无法更换”
- 修复雇佣兵物品只存了“编号+种子”：修理/充能/鉴定后的耐久度、充能数没进存档，读档后又按种子重建成原样（钱白花、还以为是幽灵物品）——存档格式升到第 6 版，佣兵装备和背包物品改为整条物品记录存入
- 修复“全部修理”按钮的悬停提示（显示“没有可修理的物品”）：提示里的费用只统计了玩家自己的物品，没算佣兵的装备，所以佣兵身上有坏装备时按钮仍说没东西可修；现在提示和实际修理共用同一份费用计算，并且按佣兵面板上显示的那份数据（而不是只在改动后才写回的存档副本）来判断，面板上看到 15/30 就一定会算进修理费
- 修复修好/充能/鉴定的列表：以前只要玩家自己没有可修的物品就直接显示“没有可修理的物品/没有可充能/可鉴定的物品”，佣兵的物品根本没进列表；现在先收集佣兵的物品再判断
- 雇佣兵现在会真正扣钱：按全部金币（背包、腰带、仓库）计算并扣除，价格不够时不会先把现有佣兵解雇
- 修复雇佣兵“走一步停一下”（像网络卡顿的真正原因）：它原来把“玩家脚下那一格”当目标，每走一步刚好停在玩家旁边，下一步又要踩进玩家格子里（不允许），于是每一步之间都会站住；现在改成跟着玩家**走过的轨迹**走（跟玩家刚离开的那一格），玩家一直走它就一直在走，玩家停下它也停在旁边。顺便修掉了“贴着玩家干站 3 秒后被判定卡住、直接瞬移到玩家身边”
- 修复雇佣兵走路“一卡一卡”：它的走路动画没用引擎的动画分配（`ProcessAnimationPending`），动作只按 20 帧/秒的判定帧刷新，而渲染是 60 帧/秒，看起来就像掉帧；现在和玩家一样平滑插值
- 修复雇佣兵走路被墙角挡住/闪烁：朝南、朝东走时改为在“走进的那一格”绘制并反向偏移回原格，和玩家完全一致（原来画在离开的格子上，进入下一格时会被墙和物件盖住再突然冒出来）
- 雇佣兵移动速度与玩家一致：走路/跑步沿用玩家的动画跳帧（左 Alt 切换的那套），并且进城/进地牢换层时会重算一次走路帧数（城镇和地牢的帧数不同）
- 修复多人模式创建房间（开房）必闪退：删掉“难度/速度选择”后，开房使用的房间参数里游戏速度一直是未初始化的 0，引擎按 `1000 / 0` 算每帧间隔，直接整数除零崩溃（`0xC0000094`）。现在开房速度固定为标准值，引擎侧也加了保护：速度异常时退回 20
- 游戏速度统一固定为标准的 20 帧/秒（走路速度）：不再读取设置里残留的速度项，旧设定里的 `Speed=31` 会在进游戏时自动改回 20；跑步仍是走路动画加速那一套（约 30），两者互不影响，固定速度不会影响奔跑
- 联机模式不提供雇佣兵（同暗黑三）：不出现、也无法招募，酒馆里连“雇佣兵”这一项都不再显示；单人存档里的佣兵不会被联机自动解雇，回单人模式后照旧
- 雇佣兵招募列表显示的是实际入伍等级（等于主角等级），不会再出现 0 级；雇佣价格最低按 1 级计算，不会出现 0 金币
- 存档不再越存越大：每次保存都重写成紧凑存档，地牢数据不再写入档（读档后仍从城镇开始）
- 修复每次重进游戏地牢布局都相同：读档时除了重掷地牢种子，还要丢掉上一局保存的“关卡种子”，否则地图生成器会按旧种子把同一张地图原样重建出来
- 内置诊断日志：日志写到存档目录的 `ed3e-log.txt`，崩溃地址写到 `ed3e-crash.txt`
- 金币不再占用背包格子：金币放进背包界面左下角专用的“金币栏”（看不见的格子），只有金币能放进去、金币也只能放在那里；普通物品放不进去，金币也没有丢弃/拖拽路径
- 金币上限改为无上限（单个金币堆最多 10 亿），不再出现 5000 上限导致的分堆与“吃钱”
- 金币转移：在仓库界面点背包的金币栏就能把金币存进仓库（弹出数量输入框），点仓库面板上的金币按钮把金币取回背包；没开仓库时点金币栏不会弹框
- 新增专家模式：建角色时“确定 / 取消”下面可以勾选“专家模式 (死亡后无法复活)”，单人和联机创建角色时都能勾选
- 专家模式角色死亡后无法复活；存档不会删除，而是标记为阵亡并继续显示在选角色列表里（名字后面标上 `[专家]` / `[已阵亡]`），选中已阵亡的角色会提示无法继续游戏，想清掉可以用删除
- 专家模式的死亡画面用暗黑二的三行字：“你挂了 / 按 ESC 继续 / 你的英勇事迹将被铭记”，按 ESC 直接回到选角色界面，不再回城复活；联机时同样生效（阵亡后退出这一局，不会在城镇复活）
- 新增第二套武器栏（像暗黑二那样）：左右手各多一个备用装备栏，按 W 在两套之间切换；切换后修饰属性（伤害、命中、护甲、抗性、技能加成）和角色外观都立即按新的一套重算，单人和联机都有效
- 背包界面的两只手槽上方各多出一个小格，显示当前没装备的那一套武器（武器图标等比例缩小显示）；佣兵没有第二套武器栏
- 设置 → 键盘映射里新增“切换武器栏”（默认 W），可以自定义按键
- 第二套武器栏随角色一起存档（老存档读出来就是第二套为空）
- 修复两套武器栏里的双手武器：待命那一套的双手武器现在也同时显示在两个待命格子里（和装备中的手槽一样占两只手），不再只在左边那个格子里出现
- 修复进入地下城（教堂 / 地下墓窟 / 洞穴 / 地狱）后佣兵头像画质变差：头像原来是按城镇调色板映射一次就缓存了，进地下城后调色板换了、头像没重映射，颜色就花了；现在每次调色板变化都会重新映射到当前关卡的调色板，并且不再把像素映射到 0 号色（透明色，会在头像上留下一个个小洞）

## v0.1 —「ed3e」

- 建立 ed-3e 改版：独立名称与版本号、独立数据目录（`%APPDATA%\devxmods\ed3e`）、独立联机 ID（ED3E）、独立存档加密
- 关闭地狱火扩展：资源文件可以留在游戏目录，但游戏内无法启用
- 战士“修理”、法师“充能”不再扣减装备/法杖的上限
- 黑死病（Black Death）从怪物表移除，不再出现
- 隐藏吟游诗人与野蛮人职业（选人界面与设置项都不可用）
- 内置时钟、阿德里亚回蓝、浮动伤害/经验数字（不再作为可开关的 mod）
- 补全中文翻译
- 修正主菜单版本显示
