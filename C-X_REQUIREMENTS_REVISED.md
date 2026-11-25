# C-X 需求修正与交接文档

> 本文档是 `C-X_CONCEPT.md` 的修正与补充，同时作为交接材料：任何人（或 AI）接手时先读这一份。
>
> - 最后更新：2026-11-24
> - 游戏版本：Mewgenics v1.1.b21239（Steam buildid 25143593）
> - 标记含义：✅ 已实现并验证　🧪 已实现待实战验证　🔧 临时实现　❌ 未做　⏸ 搁置
> - 规则：`README.md` 不准由 LLM 直接修改（仓库规定），有变更请提醒维护者手动更新并指向本文件。

---

## 0. 给接手者的一分钟摘要

> **2026-11-26 03:30 更新**：本文档已有 39 节，早期的 §9~§17 是排查过程（很多结论已被推翻）。
> **要快速了解当前状态，直接看 §35（状态速查）+ §38（回退锚点与 SWF 候选核验）+ §39（03:23 无崩测试通过）**，再看 §7 红线。给人类看的速览版见 `C-X_STATUS.md`。

- **项目**：Mewgenics 的内容 mod，新增家园 boss C-X（Terminatrix）。数据是 GON 文本，另有一个很小的 C++ DLL。
- **当前最要紧的事**：验证"开炮是否**固定落在该轮最后一个回合**"，见 §13（§13.1 是与合作者确认的目标口径，§13.3 列出"回合末行是否被执行"的对立证据，§13.4 是判别表）。
- **已知仍坏**：炸膛（受伤扣层 + 炮损）整条链路缺失——DLL v2 摘钩后炮"永不损坏"，见 §4.6、§13.5。另外 §10 与 §12.2 关于"回合末列表是否执行"的互斥结论仍未裁决，以 §13.3 的实测判别为准。
- **红线**：**一切只留本地——不 commit、不 push、不改远程配置**，维护者手动上传 git；**不动美术源文件/导出件**（`csp/`、`TerminatrixMod/swfs/`、`cat_parts_cx.fla`，由合作者 + Gemini 负责；其它能用代码/数据解决的不受此限）；不要改动游戏安装目录（用户自己复制文件）。详见 §7。

---

## 1. 修订后的需求（权威版）

来源：`C-X_CONCEPT.md`（设计者原稿）+ 维护者转述 + 2026-11-24 的决策（§2）。

### 1.1 回合结构（现有实现设定，设计稿未硬性规定）

| 形态 | 主回合 | 分散奖励回合 | 回合末奖励回合 |
|---|---|---|---|
| Default（非变形） | 1 | 2 | 1 |
| 四个 miniboss 形态 | 1 | 1 | 1 |

蓝量视为无限（`base_mana_regen 999`），先手（`initiative 999`）。

### 1.2 行动优先级

| 优先级 | 行为 | 可用形态 | 实现位置 |
|---|---|---|---|
| 0 | 变身为下一个 miniboss | Default | Default 三个行动列表的第一位 |
| 1 | 等离子炮开火（每大轮最后一个回合） | 全部形态（炮未损坏） | 各形态 `round_end_bonusturn_pattern`，Default 里排在变身之后 |
| 2 | 注射纳米机器 | — | ⏸ 搁置 |
| 3 | 等离子炮蓄力 | 全部形态（炮未损坏且未充能） | 各形态 `pattern`，Default 里排在变身之后 |
| 4 | 小 boss 技能 | 仅对应变形形态 | 各变形形态的行动列表 |
| 5 | 魅惑（近战，1 回合，每大轮一次） | 仅 Default | Default 行动列表 |
| 6 | 喷火器、折叠圆锯 | 仅 Default | Default 行动列表 |
| 保底 | 普攻 | 全部 | 每个列表末尾的 `attack` |

关于“哪些形态能用”的说明：魅惑和喷火器、圆锯只在 Default 形态使用。等离子炮在所有形态都能用，只要炮没炸膛（维护者已确认；概念稿里写的“变形形态可用”不要理解成“仅变形形态”）。

### 1.3 变形链

- 顺序暂为固定：Lucy → Morana → Marshmallow → Alice。设计稿要求随机，⏸ 待做。
- 每次变形获得 25 层 Brace。
- **只有真实扣血/扣盾**才让 Brace -1（治疗不算）。
- Brace 归零 → **立即**变回 Default（没有 Brace）→ 她**下一次行动**时变为下一个 miniboss 并重新获得 25 层 Brace。
- 四个都用过后不再变形，保持 Default、无 Brace。
- 各形态与原版 boss 的对应：Lucy = MageCat，Morana = NecroCat，Marshmallow = MedicCat，Alice = PsychicCat。

### 1.4 等离子炮

- **蓄力**：获得 `TX_PlasmaCharged` 10 层（这 10 层是“挨打计数器”）。未充能且炮未损坏时可用，每大轮一次。**每次蓄力都重新给满 10 层，不跨蓄力累计**（2026-11-25 与合作者确认）。
- **挨打**：持有期间每受到一次真实伤害 -1 层。
- **炸膛**：**同一次蓄力期间**被玩家的攻击打光 10 层 → 触发 `TX_CannonMeltdown`（自伤 10、眩晕、挂 `TX_CannonBroken`）。损坏永久，蓄能与开火从此禁用。层数不跨蓄力继承，所以炸膛要求的是“一轮蓄力内挨满 10 下”，不是整场累计（2026-11-25 与合作者确认）。
- **开火**：**清空全部已有层数**（不是消耗一层）。下次蓄力重新给 10 层，所以开炮本身不会让炮“变脆”。10 层既是弹药也是挨打计数。直线激光，20 点穿甲伤害 + 眩晕，每大轮一次，**固定在该轮最后一个回合**。
  - 2026-11-25 与合作者确认：早先“开火只消耗一层”的说法作废（概念稿“消耗一层等离子炮Buff”应理解为“消耗一层 Buff 状态”，即整个状态）。现行数据“开火移除整个状态”就是正确写法，不需要再改成 `RemoveStatusStacks`。
  - 实现状态：开火清空整状态 = ✅；受伤扣层与炸膛 = ❌ 仍缺（在 DLL 侧，见 §4.6、§13.5）。
- **视觉**：用 Bloat 的激光贴图（`beam_clip fx_bloatlaser` / `beam_cap fx_bloatlasercap`）。只借用贴图，机制是普通直线，不照搬 Bloat 的侧向 AOE。

### 1.5 各形态技能（与原版 boss 一致）

| 形态 | 技能 | 普攻技能 | 原版 AI 结构 |
|---|---|---|---|
| Lucy | 暴风雪（`MCBlizzard`）、MCFlamethrower、MCStorm | BasicMagicShortRanged | 三行 pattern 逐回合轮换（2026-11-24 起），奖励回合不定义列表、回退主 pattern 继续轮换 |
| Morana | NCReanimate、NCGravecrawl | BasicNecroRanged | 主回合只蓄力/普攻，复生和爬尸**只在回合末**（修“复生提前”） |
| Marshmallow | MarshmallowZealot、MarshmallowConvert（近战魅惑 1 回合 + 自身额外回合） | BasicMedicMelee | `do_all`，配虚拟技能 CloseConvert |
| Alice | PsychicChoke_Enemy、PsychicCatBackflip | BasicPsychicPull | 原版两行 `do_all` 交替（2026-11-24 起），奖励回合回退主 pattern |

补充（2026-11-24 实测修正）：单个 `do_priority` 列表里把技能排成 [A B C] 时 AI 永远只选 A（暴风雪专场），**轮换必须拆成多行列表**，引擎按行逐回合推进。奖励回合不定义 `bonusturn_pattern` 时会回退到主 pattern 并**共用同一个轮换进度**，这正是原版 Lucy/Morana/Alice 的行为。

mod 里用“蓄力 / 小 boss 技能 / 普攻”的优先级列表近似原版行为；Marshmallow 保留原版 `do_all`，Lucy/Morana/Alice 按上表结构（2026-11-24 起）。

### 1.4a “AI 跳过蓄力”现象的解释（2026-11-24）

实测中 Lucy“不再蓄力”不是 bug：蓄力带 `AbilityEnabledIfNotHasStatus TX_PlasmaCharged`，只要充能还挂在身上（开炮一直没放出来、没消耗它），蓄力就**正确地**被禁用，AI 顺位去放别的技能。看到“蓄力被跳过”，第一件事是检查“开炮为什么没放出来”，而不是蓄力本身。另外两个已知干扰源会让充能意外消失：DLL 的炸膛钩子（见 §4.6）会在**治疗/零伤害**事件上也扣层，包括蓄力技能自己触发的那一次（所以新充能一出生就是 9 层）；充能被扣到 0 时钩子会立刻触发炸膛，之后蓄力和开火都被 `TX_CannonBroken` 正确禁用。**验证开炮时请开新战斗、不要魅惑/治疗她**，把这两个干扰源隔离掉。

### 1.6 外观

- 变身形态使用对应 boss 的部件，**texture 与 palette 保持 C-X 的样式**（palette 173）。
- texture 部分尚未实现：`CatPartsTransform` 里的 `@名字` 要靠本 mod 的 DLL 解析，而 DLL 目前不认识 `texture` 键（§4.6）。

### 1.7 扒皮

Default 形态下血量跌破 80/60/40/20/10% 时触发 `TX_SkinPeel_Stage1~5`。美术未完成，⏸ 暂未验证。

### 1.8 其它搁置项

注射纳米机器、随机变形、奖励项圈（概念稿末尾）。

---

## 2. 决策记录

| 日期 | 问题 | 决定 | 依据 |
|---|---|---|---|
| 11-24 | Brace 归零后何时变身 | 下一次行动时就变，不额外停留一回合 | 维护者 |
| 11-24 | Default 形态能否用等离子炮 | 能用，只要炮没炸膛 | 维护者 |
| 11-24 | 开炮消耗几层 | **消耗一层**（概念稿原文“消耗一层等离子炮Buff”）。2026-11-24 曾按“获得一层Buff”误记为整个状态，已纠正；数据分期切换（见 §1.4） | 概念稿 |
| 11-25 | 属性数值 | 全部 5（对齐基础职业猫 miniboss）；蓝量维持设计案的无限回复（`base_mana_regen 999`），概念稿未规定蓝上限 | 维护者 |
| 11-25 | 变身形态的眼睛 | 统一用 C-X 的 `@cx_eye`（白毛蓝眼是 C-X 的标志），其余部件仍按 miniboss | 维护者 |
| 11-25 | Lucy 的普攻 | Lucy 不普攻（轮换行与回合末均不设 `attack` 保底）；Morana/Marshmallow/Alice 保留（与各自原版一致） | 维护者 |
| 11-25 | 回合轮次图头像 | 方案 1：维持现状（头像随形态变）。UI 层逆向列为远期备选 | 维护者 |
| 11-25 | 蓝眼眨眼异常 | 待定位：先确认 Default 形态是否也异常、是哪只眼、闭眼帧显示的是什么，再区分美术层（.fla 闭眼帧）与映射层 | 维护者反馈 |
| 11-24 | 激光样式 | 只换贴图为 Bloat 风格，机制保持直线 | 协作者 |
| 11-24 | Marshmallow 技能 | 用现版本的 Zealot + Convert，弃用治疗弹（旧废案） | 维护者 |
| 11-24 | 变形顺序 | 暂按固定顺序 | 维护者 |
| 11-24 | 各形态不攻击 | 每个形态声明对应 boss 的攻击技能并加普攻保底 | 原版 boss 定义 |
| 11-24 | Brace 被治疗打掉 | 改用只在真实伤害时触发的被动 | 维护者反馈 |
| 11-24 | 形态部件 | 按原版 boss 的部件数值修正 | 协作者：部件跟 boss，贴图和调色板跟 C-X |

---

## 3. 实现现状

| 需求 | 文件 / 位置 | 状态 |
|---|---|---|
| 开火可用 | `data/abilities/terminator_abilities.gon.append` → `TX_PlasmaCannon_Fire` | 🧪 |
| 开火贴图 Bloat 风格 | 同上 `graphics` | 🧪 |
| 开火消耗充能 | 同上 `self_damage { effects { RemoveStatus TX_PlasmaCharged } }` | 🧪 |
| Brace 只因真实伤害下降 | `data/characters/terminator.gon.append` 四个变形形态的 `StatusOnTakeHealthOrShieldDamage` | 🧪 |
| 变形链（回 Default → 下一行动变身） | 四个 `TX_ShiftTo*` 技能 + 四个 `TX_FormDone_*` 状态 + Default 行动列表 | 🧪 |
| Default 可用等离子炮 | Default 的 `pattern`（蓄力）和 `round_end_bonusturn_pattern`（开火），都排在变身之后 | 🧪 |
| 各形态普攻保底 | 各形态顶部 `attack X` + 列表末尾 `attack` | 🧪 |
| Marshmallow 现版本技能 | `Form_Marshmallow` 的 `virtual_abilities` / `do_all`；技能表加入两技能 | 🧪 |
| 形态部件与 palette | 四个形态的 `CatPartsTransform` | 🧪 |
| 形态 texture 保持 C-X | 需要 DLL 支持 `texture` 键 | ❌ |
| 挨打计数只算真实伤害 | 逻辑在 DLL 的 `TX_Cannon_OnDamage` 里 | ❌ 见 §4.6 |
| 蓄力后显示 10 层 | 同上（DLL 钩子会把非伤害事件也算进去） | ❌ |
| 随机变形 | — | ⏸ |
| 注射纳米机器 | — | ⏸ |
| 扒皮 | `TX_SkinPeel_Stage1~5` + Default 的 `AbilityHealthThreshold` | ⏸ 美术未完成 |

以上改动都在**本地工作区，未提交**（这是有意的，见 §7）。

---

## 4. 已确认的技术事实

### 4.1 回合类型与 AI 行动列表

每个回合开始时引擎给大脑一个“回合类型”，大脑按它选行动列表：

| 类型 | 含义 | 使用的行动列表 | 大脑对象里的槽位 |
|---|---|---|---|
| 0 | 主回合 | `pattern`（等价于 `mainturn_pattern`） | +0x2d0 |
| 1 | 叠加奖励回合 | `stacked_bonusturn_pattern` | +0x310 |
| 2 | 分散奖励回合 | `bonusturn_pattern` | +0x2f0 |
| 3 | 轮初奖励回合 | `round_start_bonusturn_pattern` | +0x330 |
| 4 | 轮末奖励回合 | `round_end_bonusturn_pattern` | +0x350 |

- 槽位只有在**解析出至少一个条目**时才启用。
- 对应类型的槽位没启用时的回退顺序：类型 1/3/4 → `bonusturn_pattern` → `pattern`；类型 2 → `stacked_bonusturn_pattern` → `pattern`。
- 原版 Morana（NecroCat）就在角色顶层用 `round_end_bonus_turns 1` + `round_end_bonusturn_pattern`，机制是原生的。
- 形态（FormChanger 的 form）里写 `turns {}` 和 `ai {}` 是有效的：形态的大脑走完整解析流程，所有列表一次解析完。
- 同一个行动列表块里写多行是**按回合轮换**，不是保底。保底要写成同一个列表的最后一项（如 `attack`）。

### 4.2 关键地址（v1.1.b21239，均为 RVA）

| 作用 | 地址 |
|---|---|
| 大脑工厂（按名字分派） | 0x3d5880 |
| PatternBrain 构造 | 0x7058a0 |
| 大脑通用解析（之后调虚表槽 28） | 0x134400 |
| PatternBrain 解析各行动列表 | 0x76d990 |
| 单个列表写入槽位（有条目才启用） | 0x76ebb0 |
| 回合开始时按类型选列表 | 0x7707c0 |
| `Brain::BeginTurn(大脑, 类型)`，类型存到大脑 +0x2b8 | 0x137d50 |
| `Character::StartTurn(角色, 类型)`，类型存到角色 +0xdf0 | 0x10a9b0 |
| 回合队列构建（按角色计数排入各类型回合） | 0x8e6400 |
| FormChanger 初始化（读 `initial_form`，缺省取第一个形态） | 0x199010 |
| FormChanger 应用形态（应用 `turns {}`、换大脑） | 0x19a210 |
| `CatPartsTransform` 应用（本 mod 的 DLL 挂钩处） | 0x902a40 |

角色身上的回合计数：+0xcb4 分散、+0xcb0 叠加、+0xcb8 均匀分散、+0xcbc 轮初、+0xcc0 轮末。

### 4.3 状态检查与 CSF

- 引擎判断“角色有没有某状态”的方式是逐个询问角色身上的状态实例“你是不是叫这个名字”（状态虚表槽 2）。
- CSF（CustomStatusFramework）的自定义状态覆盖了这个槽位，所以 `AbilityEnabledIfHasStatus` / `AbilityEnabledIfNotHasStatus` 对 CSF 状态有效。已实证：蓄能后 `TX_PlasmaCannon_Charge` 被正确禁用。按 CSF 的设计，共用同一个 donor 的不同自定义状态也能区分，但“炮损”门槛没有被单独验证过。
- `csf_core.dll` 随本 mod 一起分发，不需要单独安装。CustomStatusFramework 的 GitHub README 是开发者向的，没有安装章节。

### 4.4 GON 写法上的坑（都踩过）

- **直线激光必须有 `max_aoe`**。原版所有覆写 `target` 的激光都是 `target_mode direction` / `aoe_mode line` / `max_aoe N` / `aoe_excludes_self true`。本 mod 原先缺 `max_aoe`，还多了 `min_range`、`max_range`、`restrictions must_have_character`，结果技能对 AI 永远不可施放。（🧪 该结论基于与原版的对比和实战现象，尚待最终验证。）
- **给施法者自己上/移状态**用 `self_damage { effects { ... } }`（原版 209 处）。`ApplyToSource { ... }` 原版零用例，是旧版 mod 自创的写法。
- 限制 AOE 内容用 `aoe_restrictions`（如 `must_have_line_of_sight`）；`restrictions` 约束的是瞄准的格子。
- `particle` 后面必须是 MovieClip 名（如 `FireBlastMedium`）。`FireFull` 是粒子组合包定义兼某个 boss 的形态名，写上去游戏会崩（`Could Not Find MovieClip named: FireFull`）。
- `StatusOnTookDamage` 对治疗也会触发；只想对真实伤害反应要用 `StatusOnTakeHealthOrShieldDamage`。
- `CatPartsTransform` 支持 `palette` 和 `texture` 键。
- 变身技能用的 `UseAbilityWhenOutOfStatus` 应该是在状态被移除时触发，而不是在“没有该状态”期间持续触发（据行为推断：Default 形态没有 Brace 却不会反复触发）。

### 4.4a 开炮放不出来：已排除项与当前假设（2026-11-25，未定案）

**已用实战排除的原因**（每条都对应一场真实测试，别再重复走）：

| 假设 | 结论 | 依据 |
|---|---|---|
| `target` 块写法不对（缺 `max_aoe`、多了 `min_range`/`restrictions`） | ❌ 不是原因 | 改成原版激光同款后仍不放 |
| 启用门槛 / `self_damage` 块挡住了 | ❌ 不是原因 | 去掉门槛、去掉自伤块的探针也不放 |
| `cost` 必须 `cantrip true` | ❌ 不是原因 | 2026-11-25 05:21 那场用的就是 cantrip 版，仍不放。此前文档里“cantrip 定案”的说法作废 |
| 技能解析失败 | ❌ 不是原因 | `debug.log` 加载阶段没有任何 GON ERROR |
| 动画名 `shoot`、决策权重、具名条目本身 | ⏳ 本轮验证 | 见下 |

**可靠的观察**：C-X 的其它技能（变身、蓄力、暴风雪、喷火、风暴、Zealot、Convert、勒喉、后空翻、各形态普攻）都能被 AI 放出来，**唯独 `template laser`（引擎类 `LaserAbility`）的技能一次都没放过**，包括最精简的探针。

**原版的用法规律**：原版所有由 AI 施放的激光（YA_Laser、TKNG_Laser、BloatFrontLaser）**无一例外挂在角色的 `attack` 槽位**上，或者走 `Trapper` 被动 / 武器系统。原版**从不**把激光放进 `spells` 列表当具名条目用。

**本轮同时改动（2026-11-25，Lucy 形态）**：

1. 动画 `shoot` → `castspell`。依据：猫的音效事件表里有 265 个猫动画名，含 `castspell`/`flex`/`digDown`/`floatingmagic`/`equipWeapon`/`weaponshoot`，**没有 `shoot`**；`shoot` 是激光模板的默认动画，使用者都是自带动画的 Boss/武器。（注意：不在音效表里不等于动画一定不存在，这是推断，不是实证。）
2. Lucy 的 `decision_weights` → `always_cast`（原版 Lucy 用的表，含 `flat_cast_bonus 99999`）。`terminator` 权重表没有这一行，原版只把它用在“全放”列表上。
3. Lucy 形态的 `attack` 槽位改为 `TX_PlasmaCannon_Fire`，回合末列表末尾加 `attack` 兜底——照原版“激光走攻击槽”的用法。配 `fallback { do_nothing [] }` 防止它被当成保底普攻在别的回合放。
4. 保留一个对照探针 `TX_FireProbeMin`（具名、无门槛、`castspell`、`max_aoe 4`），用来判断“射线长度”是否有影响。

**下一场按 `debug.log` 里的技能名判读**（Lucy 回合末）：

| 日志里出现 | 含义 | 下一步 |
|---|---|---|
| `TX_PlasmaCannon_Fire` | 具名激光能放了（动画或权重是真凶） | 把同样改法推到其它形态 |
| 只有 `TX_FireProbeMin` | 射线长度有限制（10 格放不出，4 格可以） | 调小正式开炮的 `max_aoe` |
| 只有 `attack`（放出来的是开炮） | 具名条目不支持激光，必须走攻击槽 | 全形态改成“攻击槽 + `attack` 关键字”架构 |
| 都没有 | 以上都不是 | 需要给 C-X 补 `class_anis` 或做更深的引擎分析 |

### 4.5 原版参照数据在哪

- 游戏目录下的 `resources.gpak`（约 5GB）里是**明文 GON**，可以直接按字节搜索。原版四个 boss 的敌方定义块名就是 `MageCat` / `NecroCat` / `MedicCat` / `PsychicCat`（带 `ENEMY_LUCY_NAME` 等名字键）。
- 仓库的 `.reference/` 里有少量解包文件，`custom_cats.gon` 含各职业猫的外观部件数值。
- 技能模板（`laser`、`spell` 等）不是明文块，在引擎内置，查不到默认值。
- `MCBlizzard` 就是原版 MC 暴风雪。

### 4.6 DLL 现状（v2，2026-11-25 重编）

`TerminatrixMod/Terminatrix.dll`，源码在 `TerminatrixMod/src/`（`dllmain.cpp`、`mcpf_transform_patch.cpp`），构建脚本是 `CMakeLists.txt`（MSVC 用；实际编译见下方命令行）。v2 只做一件事：

1. **部件名解析**：挂钩引擎的 `CatPartsTransform` 应用函数（RVA 0x902a40，字节签名自检 `48 89 5c 24 08`），把 `@cx_xxx` 部件名通过 MewCatPartFramework 解析成帧号。**v2 新增 `texture` 键支持**（`texture @cx_texture` → MCPF kind "texture"）。
2. **炸膛钩子已整体移除**：v1 挂在 `TX_PlasmaCharged` 槽 67（OnReceivedDamageReport）上的扣层回调会把治疗、法力水蛭、异常状态施加、蓄力自身的报告全都当成挨打扣层（新充能一出生就是 9 层、不治疗也会被啃光并误触炸膛）。v2 删除了该回调及其注册，`custom_statuses.gon` 里对应的 `slot_overrides` 也已清除。**代价：炸膛机制暂时不存在**（炮不会损坏），层数现在只被“开火消耗”减少。
   - 后续（待做）：用 CSF 槽 63（`OnReceivedDamage`，原版 Brace 就是在这里按真实伤害扣层的，文档标注 verified、签名 `void(self, damage_ctx*, char flag)`）重做炸膛判定；需要先逆向 `damage_ctx` 的字段布局（参考原版 Brace 状态的槽 63 实现）。CSF 文档没有该结构体的说明。
3. **`__try/__except` 安全网已移除**：clang 的 windows-gnu 目标不认 `__try`，且按仓库“不做兜底”的规矩直接删了。钩子内部的逐项校验（节点类型、尺寸上限、字符串合法性）都保留，但如果出现越界数据将直接崩溃而不是被吞掉。
4. **静态链接**：v2 不再依赖 `VCRUNTIME140.dll`（v1 有，Win10 无 VC 运行库的机器会静默加载失败）。现在只依赖 KERNEL32 和系统自带的 UCRT。

**编译方法**（llvm-mingw 便携版，装在 `E:\GameProject\tools\llvm-mingw-20261117-ucrt-x86_64\`，不进系统目录）：

```
TC=E:\GameProject\tools\llvm-mingw-20261117-ucrt-x86_64\bin
%TC%\x86_64-w64-mingw32-windres src/version.rc -O coff -o version.res
%TC%\x86_64-w64-mingw32-clang++ -std=c++17 -O2 -shared -static ^
    -I include src/dllmain.cpp src/mcpf_transform_patch.cpp version.res ^
    -luser32 -lkernel32 -o Terminatrix.dll
```

编译后校验：pefile 查 machine=0x8664、导出含 `MewtatorPlugin`、依赖里没有 `VCRUNTIME140.dll`。

游戏崩溃日志在 `%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\`，Mewjector 日志在 `<游戏目录>\mod_logs\`（每次启动覆盖）。

DLL 里的地址绑定的是**游戏版本**而不是机器。DLL 会先校验目标函数开头的字节，版本不符时只是不安装钩子，不会崩。

---

## 5. 测试流程

1. **安装位置**（用户手动复制，接手者不要直接写游戏目录）：
   - 中转副本：`E:\游戏备份\Mewgenics备份\MOD\Mewtator\mods\TerminatrixMod`
   - 实际加载：`C:\Program Files (x86)\Steam\steamapps\common\Mewgenics\Mewtator\mods\TerminatrixMod`
   - 前置 MewCatPartFramework 装在同一个 mods 目录。
2. 用 **Mewtator** 启动游戏（它会自动生成 DLL 清单）。调试台需要启动参数 `-enable_debugconsole true`。
3. 游戏内：Debug 页面 → Combat Debug → 控制台输入 `spawn Terminatrix`。
4. **刚生成后的第一轮第一个回合会被跳过**，从第 2 轮开始观察。不要一次打掉太多 Brace，否则会换形态干扰观察。
5. 日志：
   - Mewtator：`<游戏目录>\Mewtator\logs\mewtator.log`
   - 注入器 Mewjector：`<游戏目录>\mod_logs\chainloader.log`（每次启动覆盖）和 `custombehavior_log.txt`
   - 游戏自己的崩溃日志：`%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\crash_*.txt`（报错信息在最上面几行）
   - 崩溃转储：`<游戏目录>\mod_logs\crashes\`

### 5.5 开炮对照探针（2026-11-25 第三版，测完请拆）

早期的三个探针（Gates / SelfDmg / Min）已证明“门槛、自伤块、target 写法、cantrip 都不是原因”，已全部移除。现在只保留一个：

| 技能 | 用途 | 定义 |
|---|---|---|
| TX_FireProbeMin | 判断“射线长度”是否影响施放 | 具名条目、无门槛、无自伤、cantrip true、castspell 动画、max_aoe 4、细线贴图 |

Lucy 回合末列表：`do_priority [*TX_PlasmaCannon_Fire *TX_FireProbeMin attack]`，且 Lucy 形态的 `attack` 槽位就是 `TX_PlasmaCannon_Fire`。判读方法见 §4.4a 末尾的表。拆探针时删掉：abilities 文件里的 `TX_FireProbeMin` 块、角色 `spells` 列表里的那一行、Lucy 回合末列表里的那一行。

### 5.6 Morana 的亡灵术

- `NCReanimate`：`variant_of Reanimate`，**射程 1~3 格，目标格必须有尸体**（`aoe_restrictions must_have_corpse`）。列表不先走位的话，尸体不在脚边就放不出来。
- `NCGravecrawl`：`variant_of Gravecrawl`，**不需要尸体**。它是钻地传送到 20 格内某处，并在落点留下一具尸体——原版 Morana 靠它造尸体，下一轮再复生。原版给它配了虚拟技能 `NCGravecrawlFAR { ability NCGravecrawl; move_weights stay_far }`。
- 2026-11-25 实测：补上虚拟技能后仍然一次没放。本轮再改两处：Morana 的 `decision_weights` 改为原版的 `default`，回合末列表加 `move_then_` 前缀（先走到射程内再施放）。
- 注意别把**玩家方死灵法师**放的 `Gravecrawl`（无 NC 前缀）误读成 Morana 的。

### 5.7 待确认的设计题：退出形态是否清空充能

概念稿把等离子炮设计为全形态通用的武器（Default 也能用），按此充能跨形态保留是**正确**的。若维护者确认“换形态就清充能”，在四个 `TX_ShiftTo*` 技能的 effects 里各加一行 `RemoveStatus TX_PlasmaCharged` 即可。

### 5.8 2026-11-25 实测结果与遗留

**已确认修好**：DLL v2 摘钩后吸血不再扣充能；`texture @cx_texture` 生效（变身保持白毛）；四段变形链（Lucy → Morana → Marshmallow → Alice → 回 Default）完整走通；Marshmallow / Alice 的技能与各形态普攻正常；Lucy 三行轮换正常；状态提示在中文界面仍是中文（关键词提示优先于 `display`，`display` 只是兜底）。

**Lucy “空过回合”（2026-11-25 定位）**：从 `debug.log` 的逐回合时间线看，大多数空过的回合是麻醉吹箭（`wp_SleepDart`）造成的昏睡，属于正常。但确有一处真 bug：某一行的技能当时放不出来（例如被包围时风暴够不到目标），**轮换索引不会前进**，于是一直卡在同一行直到局面改变。原版 Lucy 用 `fallback_advances_pattern true` 避免这个问题，mod 没抄。本轮已给 Lucy 加上 `fallback_advances_pattern true`、`stun_advances_pattern false` 和 `fallback { do_nothing [] }`。

**变身标记的状态图标（2026-11-25，待验证）**：四个 `TX_FormDone_*` 标记状态各显示一个图标，每变身一次多一个。CSF 没有隐藏图标的字段（文档确认）。原版靠“关键词条目”区分是否显示：内部状态（如 `T2CopyCatInternal`）在 `keyword_tooltips.gon` 里没有条目。本轮把四个标记的 donor 从 `Ammo` 换成 `T2CopyCatInternal`（原版 T2 的纯标记状态，无自带行为），并删掉 `icon` 字段（CSF 文档：不写则继承 donor 的图标）。若图标仍在，退路是把标记挪出状态系统（例如用多个 Default 变体形态记录进度）。

**眨眼时像素偏移**：Default 形态也有。闭眼帧内容正常但位置偏，属于 swf 闭眼帧的美术对齐问题，代码改不了，需要协作者在 .fla 里调。

**回合轮次图头像**：用户希望头像保持 C-X 而不是变形后的样子。引擎**没有**控制该头像的数据键（gpak 里的 portrait 相关字串全是音频/swf 文件名），头像应是按猫的实时外观渲染。维护者决定维持现状（方案 1）。备选：四个形态的 `head` 也改为 `@cx_head`；或 UI 层逆向（重活）。

### 分析工具提示

本机装了 Python 包 `pefile` 和 `capstone`，临时脚本放在 `%TEMP%\mew_*.py`（可能已被清理）。自己重写时注意三个坑：

- MSVC 会把短字符串直接内联成 `movups xmm, [rip+...]`，只扫 `LEA` 的交叉引用会漏掉大量键名。
- 按 modrm 匹配时要掩掉 reg 位（`& 0xC0`）并跳过 SIB，否则只能匹配到 rax 基址。
- 取函数边界用 PE 的 `.pdata` 异常目录，比找 `int3` 填充可靠。

---

## 6. 待办

1. 🧪 实战验证第 3 节所有 🧪 项，尤其是开火。
2. ❌ DLL 整改（§4.6），需要先确定编译方案。维护者机器上目前没有任何 C++ 编译器。
3. ⏸ 随机变形。
4. ⏸ 注射纳米机器。
5. ⏸ 扒皮美术与验证。
6. 提醒维护者更新 `README.md`（“当前问题”一节已过时）。

---

## 7. 环境约束与红线

- **一切改动只留在本地：不要 commit、不要 push、不要改远程配置**（2026-11-25 维护者三令五申）。本地克隆的 `origin` 推送地址已被改成无效值（`no_push_allowed`），远程仓库属于合作者。维护者**手动上传** git，AI 只负责把文件改好、同步到中转副本、并把要给游戏目录的 `cp` 命令交给维护者。肥鱼与狐的改动同样只限本地，任何"顺手提交一下"都算越线。
- **美术源文件/导出件不要动**（2026-11-25 维护者确认）：`csp/`、`TerminatrixMod/swfs/`、`cat_parts_cx.fla` 由合作者（Gemini 辅助）负责，AI 不写。
  **其它改动不受此限**：只要能靠 GON 或 DLL 解决、不必碰 flash 资产，就照常做。`graphics` 块的动画名/粒子/贴图、`CatPartsTransform` 的部件号、`src/mcpf_transform_patch.cpp` 都属于"看情况"——可以改，但它们同时是美术侧的输入，改完要告诉维护者。
  确实需要动 swf/fla/clip 时：写进待办交给维护者，不要自己动。
- **不要改动游戏安装目录**，更新 mod 文件由用户自己复制。
- **仓库规则**（`AGENTS.md`、`.agents/rules/coding.mdc`）：
  - 不写注释，唯一例外是反编译得到的地址可以附一段说明。
  - 一个接口对应一个实现，不做冗余和兜底。
  - `csp/` 是美术源文件，不要动；`.reference/` 放解包的原版文件。
  - 不要在项目目录里创建临时脚本。
  - `README.md` 只能提醒维护者修改。
  - 多讨论架构、灵感和方案的合理性。
- **跨机器**：两台开发/测试机器的系统不同（Windows 11 与 Windows 10）。保持两边游戏版本一致，不要关闭 Steam 自动更新。

### 7.1 备份目录与三段式同步流程（接手 AI 必读）

维护者的工作流是三段式，中间一环由 AI 负责：

| 段 | 目录 | 谁来写 |
|---|---|---|
| 1 仓库（唯一编辑点） | `E:\GameProject\ModCoding\mewgenics-terminatrixMod\TerminatrixMod\` | AI |
| 2 备份/中转（仓库载荷的字节级镜像） | `E:\游戏备份\Mewgenics备份\MOD\Mewtator\mods\TerminatrixMod\` | AI（改完仓库后同步并校验） |
| 3 游戏目录（**AI 禁写**） | `C:\Program Files (x86)\Steam\steamapps\common\Mewgenics\Mewtator\mods\TerminatrixMod\` | 维护者自己复制 |

同步命令（Git Bash；**路径必须用正斜杠**——反斜杠塞进 shell 变量会让 md5sum 静默找不到文件、全量误报 DIFF）：

```bash
cd "E:/GameProject/ModCoding/mewgenics-terminatrixMod/TerminatrixMod"
STG="E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod"
cp -p <改动的文件> "$STG/<对应子路径>/"
find . -type f | while read f; do
  a=$(md5sum "$f" | cut -d' ' -f1); b=$(md5sum "$STG/${f#./}" | cut -d' ' -f1)
  if [ "$a" != "$b" ]; then echo "DIFF: ${f#./}"; fi
done
```

无任何 DIFF 输出即同步成功。之后把备份→游戏目录的 `cp` 命令**交给维护者执行**（只生成命令，绝不自己写游戏目录）。

其它接手相关事实：

- 备份目录同时是仓库载荷的镜像安全网：仓库若损坏，`TerminatrixMod/` 内容可从备份目录恢复（仓库根的文档、src 等以 git 与本文件为准）。
- 游戏日志 `%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\debug.log` 含乱码字节，`grep` 必须加 `-a`，否则静默零匹配。
- 搜 `resources.gpak`（约 5GB，位于游戏根目录）时：分块 `bytes.find()` 字节检索（禁全文件正则，曾超时 600s）；脚本放 `C:\Users\23873\AppData\Local\Temp\`、以路径传参、用 `python -I` 运行（仓库规矩：不得在项目目录建临时脚本）。2026-11-25 留下两份现成脚本在该目录：`gpak_search.py`（AI 权重/回合触发词表）、`gpak_search2.py`（回合末机制词表）。
- 接手顺序：先读本文件 §0 摘要 → §7 红线 → 编号最大的日期章节（当前 §12）。完成一轮改动后**追加新章节**，被证伪的旧结论挂"已证伪"标记，勿静默改写或删除。

## 9. 2026-11-25 晚间激光排查补遗（交接给肥鱼）

### 9.1 最新测试结果（2026-11-25 06:20 那场）

游戏目录三份数据文件已确认是最新版（mtime 06:20:19，castspell 动画 / always_cast 权重 / attack 槽 / 探针 / move_then 前缀 / T2CopyCatInternal donor 全部在场）。用户实测结果：

1. 激光：仍未放出（spells 具名条目与形态 attack 槽两条路径都没放）
2. Morana 复生 / 爬尸：仍未放出（该场 Morana 阶段回合太少，样本不足，尚不能定罪）
3. 变身标记图标：用户未观察

### 9.2 回合结构的真相（本场 log 的重大发现）

debug.log 的 BEGIN TURN 统计：全场 36 个回合，C-X 占 16 个，模式是稳定的"4 只玩家猫各动一次，然后 C-X 连续 2 个回合"的循环。即 C-X 每轮只有 2 个回合——既不是 Lucy 形态 turns 块写的主1+分散1+回合末1=3，也不是角色顶层的 4。

两个回合都在推进主 pattern 的单列表轮换（变身、蓄力、喷火、风暴、暴风雪依次下去；fallback_advances_pattern true 已生效，轮换确实在前进）。

修正一个早前的误读：上一场"每轮 3 回合"是错的，两场其实一致，都是每轮 2 回合。

两种候选解释（未裁决）：

- 解释甲：FormChanger 应用形态时，形态 turns 的 dispersed_bonus_turns 1 覆盖了角色字段，配合顶层 first_turn_is_main_turn true，实际产出 = 分散1（被视为主回合）+ 回合末1 = 2 个条目。此解释下回合末时隙存在（每轮第 2 个回合），但它走的列表取决于大脑收到的 kind。
- 解释乙：回合末条目根本没排（round_end_bonus_turns 被形态应用覆盖成 0），两个回合都是分散类型，kind 全为 2，走 bonusturn 回退链到 pattern。

裁决方法：引擎侧读大脑 +0x2b8 的实际回合 kind；或数据侧把顶层与形态 turns 显式对齐后实测每轮回合数。

### 9.3 激光问题：已排除项清单

每项都有原版数据或两场实测支撑：

| 假设 | 排除依据 |
|---|---|
| target 块写法 / max_aoe 缺失 | 已补 max_aoe 10 并对齐原版激光 target 块，无效 |
| cantrip / 费用问题 | 已加 cost { mana 0 cantrip true }，无效 |
| AI 权重表 | Lucy 已换 always_cast（带 flat_cast_bonus 99999 加成），无效 |
| 施放动画 | animation 从 shoot 换成 castspell（猫动画表里有 castspell、无 shoot），无效 |
| 充能门槛 | 无门槛的探针 TX_FireProbeMin 也没放，排除 |
| 挂载路径 | spells 具名条目与形态 attack 槽两条路都没放 |
| SimpleBrain 不懂 LaserAbility | T3RipAndTear 有注释证明 SimpleBrain 需要 ai_ability 替身，但 Bloat 证明 PatternBrain + attack 槽 + LaserAbility 可放 |

注意：我的输出在这一晚多次损坏（重复词、乱码、粘结），上表里出现的乱码字符是残留，语义不受影响，下一任可以直接清理。

### 9.4 关键分界线发现

原版 142 个 cat 风格（movieclip _CAT）角色里，没有任何一个使用 template laser 技能（扫描确认，引用为空）。全原版 10 个激光技能的使用者：Bloat（TheBloat 自带动画的 boss）、YA / TKNG（特殊单位）、wp_*（武器系统）、LaserTest / LaserBombTest（内部测试）、tk_Technology、D6Laser。

结论：C-X 在做原版从未有过的事——让组装猫放激光。Bloat 是唯一参照系，它与 C-X 的实质差异：

- Bloat 的 movieclip 自带 shoot 动画与发射口，C-X 是 _ disability 部件组装
- Bloat 的激光在角色顶层，不涉及 FormChanger
- YA_Laser 与 wp_AlienBlaster 都有 use_projectile_spawn_offset true，BloatFrontLaser 没有（movieclip 自带发射口，不需要）

### 9.5 两条候选修法（未实施）

路线 A（数据侧，一行先行）：给 TX_PlasmaCannon_Fire 的 graphics 块加 use_projectile_spawn_offset true。依据：YA_Laser 与 wp_AlienBlaster（原版唯二带此键的猫侧激光）都有此键；若 LaserAbility 的 AI 可用性判定依赖发射口参数而组装猫没有默认发射口，此键就是缺的那块。加完跑一场即可判定。

路线 B（引擎侧）：反编译 PatternBrain 评估循环里对技能虚表的可用性函数调用链，对比 BloatFrontLaser 与 TX_PlasmaCannon_Fire 在 C-X 身上各返回什么。同时读大脑 +0x2b8 的回合 kind，裁决 9.2 的两种解释。

### 9.6 补充：两条线都要走

即使激光能放，若回合末时隙不存在（解释乙成立），激光依然没有出场舞台。所以激光与回合数问题必须并行解决。

### 9.7 立即行动清单（按优先级）

1. ~~TX_PlasmaCannon_Fire 加 use_projectile_spawn_offset true~~（已作废，见 §10）
2. 角色顶层 turns 与 Lucy 形态 turns 显式对齐，跑一场数每轮回合数
3. 若 1、2 无效：反编译「技能可用性判定」+ 读大脑 +0x2b8 回合 kind
4. Morana 复生 / 爬尸：等一场 Morana 阶段够长的战斗再观察
5. 变身标记图标（T2CopyCatInternal donor）：等用户观察
6. 主回合列表已清空复生 / 爬尸（只留蓄力 + 普攻，复生爬尸只留回合末，与原版 NecroCat 同构）

### 9.8 输出损坏记录（给下一任的提醒）

2026-11-25 晚，本会话期间模型输出多次损坏（重复词、乱码、路径粘结、代码行错位），污染过 TEMP 下多个分析脚本（均已修复或重写后重跑成功）。mod 仓库内文件经逐字节校验未被污染：三份数据文件与外部副本逐字节一致，文档主体完好。

给下一任：模型的命令输出若出现乱码，直接打断重发。校验基准：数据文件 md5 可与 `E:\游戏备份\Mewgenics备份\MOD\Mewtator\mods\TerminatrixMod` 下的外部副本比对；文档 §0–§9 各节标题见目录。

## 10. 2026-11-25 接手排查：开炮问题的根因与修复

### 10.1 结论（一句话）

**`round_end_bonusturn_pattern` 里的技能从来没有被执行过**，而 06:20 那场之前的所有探针都只挂在这条死列表上（或只经由它可达），所以它们全部无效——"激光本质不能由组装猫释放"这个结论不成立，`template laser` 本身没问题。

历史对照（`git log --follow` 逐版本核对）：

| 提交 | 开火写在 | 结果 |
|---|---|---|
| `967b1ca` 及更早 | `pattern` + `bonusturn_pattern` | 会开火（用户记忆里的"n 个版本前"） |
| `26affcf`《削弱了不要复读b》 | 从两条列表里删掉，只留 `round_end_bonusturn_pattern`；同时把 `evenly_dispersed_bonus_turns 2` 改成 `dispersed_bonus_turns 1 + round_end_bonus_turns 1` | 从此一次没开过 |

`wp_AlienBlaster`（猫用武器激光）用的就是与本 mod 完全相同的 `target` 块（`target_mode direction` / `aoe_mode line` / `max_aoe 10` / `aoe_excludes_self true`），所以 §4.4 里"直线激光缺 `max_aoe` 导致不可施放"的判断也是错的：`max_aoe` 只影响射程，`BloatFrontLaser` 干脆不写 `target`。

### 10.2 依据

2026-11-25 06:20 那场 `debug.log` 的逐回合序列（T00–T35）：

- C-X 每轮固定 **3 个回合**（不是 §9.2 写的 2 个）：一轮内是「回合末奖励回合 + 主回合」连在一起，中间再插一个分散奖励回合。
- Lucy 形态下，所有回合的技能严格按主 `pattern` 的三行轮换 A→B→C→A 推进（暴风雪 / 喷火 / 风暴），**没有任何一个回合产生 `round_end_bonusturn_pattern` 里的内容**。
- 转成 Morana 后连续 5 个回合全是 `BasicNecroRanged`（= 主 pattern 的 `attack` 兜底），同样没有出现只存在于回合末列表里的 `TX_PlasmaCannon_Fire` / `NCReanimate` / `NCGravecrawlFAR`。
- 唯一一次空过（T06）是麻醉吹箭造成的昏睡，与列表无关。

### 10.3 本次改动（数据侧，未提交）

| 文件 | 改动 |
|---|---|
| `data/characters/terminator.gon.append` | 每个形态的 `pattern` 里，在 `*TX_PlasmaCannon_Charge` **之前**插入 `*TX_PlasmaCannon_Fire`（Default 1 处、Lucy 三行、Morana、Marshmallow、Alice 两行）；Default 与 Marshmallow 的 `bonusturn_pattern` 同位置补上；Lucy 的 `round_end_bonusturn_pattern` 补技能兜底（原来只有激光，炮坏/未充能时整回合空过） |
| `data/abilities/terminator_abilities.gon.append` | 删除对照探针 `TX_FireProbeMin`，角色 `spells` 列表里那一行同时删除 |

设计含义：开火与蓄力都回到主列表，开火排第一位。`TX_PlasmaCannon_Fire` 带 `AbilityEnabledIfHasStatus TX_PlasmaCharged` + `AbilityEnabledOncePerRound 1`，`TX_PlasmaCannon_Charge` 带 `AbilityEnabledIfNotHasStatus TX_PlasmaCharged` + `AbilityEnabledOncePerRound 1`，于是节奏自动变成**一回合蓄力、下一回合开炮、每大轮各一次**，不需要额外状态机。

### 10.4 下一场的验证点

看 `%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\debug.log`：

| 日志里出现 | 含义 | 下一步 |
|---|---|---|
| `Trigger Ability TX_PlasmaCannon_Fire` | 修好了 | 看节奏是否符合"蓄力→开炮"，符合即收工 |
| 只有 `TX_PlasmaCannon_Charge` 反复出现 | 充了能但开火仍被禁 | 查 `TX_PlasmaCharged` 层数是否被清空、`TX_CannonBroken` 是否被误挂 |
| 两者都没有 | 主 `pattern` 没跑起来 | 回去查 FormChanger 应用形态 / 回合队列 |

### 10.5 仍待处理

- **回合末时隙**：本次是绕开 `round_end_bonusturn_pattern`，没有解决它为什么不被选中。若以后要严格"每轮最后一个回合开火"，需要继续查形态 `ai` 块里该列表的解析（`Brain::BeginTurn` RVA 0x7707c0，kind 4 → 槽位 +0x350；形态的 kind 4 目前回退到了主 pattern）。**→ 已在 §12 解答：列表其实是活的，当时是"整行禁用+回退链"造成的假象，勿再按本条排查。**
- **Morana 的亡灵术同样被这条死列表坑了**：`NCReanimate` / `NCGravecrawlFAR` 只在 Morana 的 `round_end_bonusturn_pattern` 里，按同一结论它们也永远不会被选中（§9.1 的"仍未放出"由此解释）。要不要把它们挪回主 `pattern`、还是等回合末时隙修好，需要维护者定夺，本次未动。
- **炸膛**（§4.6）：DLL v2 已摘钩，炮不会损坏，暂缺。
- §9.5 的路线 A（`use_projectile_spawn_offset true`）已作废，不要再试。

---

## 11. 2026-11-25 上午实战反馈与节奏修复（蓄力后当回合开炮）

> **⚠ 未及实测即被取代**：维护者随后澄清设计目标是"开炮在轮次末尾"（见 §12），§11.3 的 `ApplyStatusesNextTurnBegin` 修复已回退，未经过实战。

### 11.1 用户实测结果（07:38 debug.log）

§10 的修复**大获成功**：蓄力触发、开火触发、光束样式（fx_bloatlaser）全部正常——§10.1 的"死列表"结论被实战证实。**但 §10.3 预言的节奏没有成立**：蓄力当回合就开炮，不是"一回合蓄力、下一回合开炮"。

两个充能回合的日志（同一 BEGIN/END TURN 块内）：

```
T2: TX_PlasmaCannon_Charge → TX_PlasmaCannon_Fire → DefaultMove
T4: MCFlamethrower → TX_PlasmaCannon_Charge → TX_PlasmaCannon_Fire → DefaultMove
```

### 11.2 机制（gpak 实证，2026-11-25 检索）

- `decision_weights always_cast` 是原版真实权重档案（定义块 0xd10c3649，另有 `always_cast_careless` 变体）。原版 MegaCat（Lucy 形态的参考对象，0xd10f45e8）也用它，但其 pattern 是**每行一个技能的 `do_strict` 三行**——所以原版从不连招。
- 肥鱼把 `Fire / Charge / MC*` 三个塞进了**同一行** `do_priority`：`always_cast` 权重下，行内扫描会把**所有可用条目连着放完**（Charge 施放瞬间挂上 `TX_PlasmaCharged`，Fire 的 `AbilityEnabledIfHasStatus` 闸门当场翻开，于是同回合触发）。Default 形态（`terminator` 权重）的 T1 变身后没有连招，佐证这是 always_cast + 多条目行的组合行为，而非 cantrip（Charge 本来就是 `cantrip false`，照样连）。
- 这条事实修正了 §3 第 76 行"轮换必须拆多行"的适用范围：多行拆分解决**轮换**，但**同一行内多条目 + always_cast = 当回合连招**。以后给 Lucy 系形态配行时要二选一：要么单条目行（原版 MegaCat 式），要么接受连招、用状态时序控制节奏。

### 11.3 修复（数据侧，未提交）

| 文件 | 改动 |
|---|---|
| `data/abilities/terminator_abilities.gon.append` | `TX_PlasmaCannon_Charge` 的 effects：`TX_PlasmaCharged 10` → `ApplyStatusesNextTurnBegin { TX_PlasmaCharged 10 }` |

`ApplyStatusesNextTurnBegin` 是**原版原生特效**（原版弓箭手 ArrowSmith 的箭袋 `Quivered` 就是这个模式：本回合装填、下回合开始才挂状态，0xd0fd7eba）。用它之后蓄力回合内 `TX_PlasmaCharged` 不在场，Fire 的 `IfHasStatus` 闸门保持关闭（连招扫到也无事），下一回合开始状态落地、Fire 解锁——**机制无关地**掐断同回合连发，不改权重、不改行结构、不加自定义状态。

后备方案（若原生特效对 CSF 自定义状态不兼容，保留备用）：加 `TX_JustCharged`（donor Ammo、`slot_overrides { OnTurnEnd CSFExt_TickDecrement }`、Charge 附 1 层、Fire 加 `AbilityEnabledIfNotHasStatus TX_JustCharged`），利用 CSF 的 OnTurnEnd 滴答在回合末移除标记。CSF README 确认 `OnTurnEnd`（槽 35，已验证）与 `CSFExt_TickDecrement` 行为存在。

### 11.4 下一场的验证点

看 `debug.log`（注意：该日志含乱码字节，grep 需加 `-a` 强制文本模式）：

| 日志里出现 | 含义 | 下一步 |
|---|---|---|
| Charge 与 Fire 分处**不同** BEGIN/END TURN 块，Fire 块在其后 | 修好了 | 收工，把 §3 的"待验证"项划掉 |
| 仍同回合连发 | `ApplyStatusesNextTurnBegin` 对自定义状态不生效 | 启用后备方案（11.3 末段） |
| 只有 Charge、后续回合没有 Fire | 延迟状态落地失败或被提前清除 | 查 TX_PlasmaCharged 是否在下一回合开始时挂上；必要时回退本次改动 |

---

## 12. 2026-11-25 设计澄清：开炮移到轮次末尾（当前生效方案）

### 12.1 维护者澄清的目标设计

开炮不是"蓄力后的下一个回合"，而是**本轮（第 N 轮）的最后一个回合**——回合末奖励回合作为整轮的收尾大招。

### 12.2 排查结论：回合末列表是活的（修正 §10.1/§10.5 的"死列表"判断）

- **原版证据**：`round_end_bonusturn_pattern` 在原版有 12 处使用者，含 **form 级**（MoonHead 的 Default/HasCat 形态，回合末 CallForHelp/RefreshBrace；月头是发货 Boss）与**死灵猫**（`do_priority [NCReanimate NCGravecrawlFAR]`，与 Morana 借用的技能完全相同）。
- **06:20 假象的成因**：当时 Lucy 主列表里根本没有 Charge → 永远无人充能 → 回合末行 [Fire(禁用) 探针(禁用) attack=Fire(禁用)] 整行不可用 → 引擎沿回退链落回主 pattern（当时无 `fallback` 块）→ 轮换内容出现在回合末回合 → 被误读为"列表死了"。
- **07:38 佐证**：T3/T5 两个空回合 = 回合末列表在跑但 Fire 未充能、MC 缺蓝，命中了肥鱼自己加的 `fallback { do_nothing [] }`；若它回退主 pattern 则应放出 MC（T4 证明当时有蓝）。
- 附带修正：Morana 的亡灵术"仍未放出"大概率同因（回合末行条件不满足 → 回退主 → BasicNecroRanged 兜底），§10.5 第二条的"死列表坑"解释作废。

> **⚠ 2026-11-25 复核（肥鱼，接任主程）：本节对 06:20 的归因已证伪，结论降级为"待实测"。**
> 06:20 那场日志里 T03 有明确的 `Trigger Ability TX_PlasmaCannon_Charge`，此后 Charge 再没出现过、`TX_PlasmaCharged` 也从未被消耗（Fire 一次没放）——这正是 `AbilityEnabledIfNotHasStatus` 生效的证据。也就是说：**当时 C-X 是充好能的状态，主列表里也有 Charge**，与本节"主列表没有 Charge → 永远无人充能"的说法相反。
> 归因既然不成立，"回合末列表是活的"就还没被证明（06:20 回合末行闸门全开却没开炮，仍未解释）。判别方法见 §13.3：Morana 的 `NCReanimate`/`NCGravecrawl` 现在**只**存在于回合末行，它们在日志里出现即可证明该行被执行。


### 12.3 本次改动（数据侧，未提交）

| 文件 | 改动 |
|---|---|
| `data/characters/terminator.gon.append` | Form_Lucy：**删除 `attack TX_PlasmaCannon_Fire`**（回退到 HEAD 状态，该假设路径未证实且会中途泄洪）；主 pattern 三行**移除 `*TX_PlasmaCannon_Fire`**，变为 [Charge, MC]×3；回合末列表保持 [Fire, MCBlizzard, MCFlamethrower, MCStorm] 不变 |
| `data/abilities/terminator_abilities.gon.append` | 回退 §11.3：Charge 的效果恢复为立即 `TX_PlasmaCharged 10` |

效果：Fire 在 Lucy 形态下的**唯一可达路径**是回合末列表。主回合蓄力（每行都有 Charge，游标转到哪行都能蓄）→ 分散回合放 MC → 回合末开炮收尾。`TX_PlasmaCharged`（donor Ammo，不掉层）全程在场，`AbilityEnabledOncePerRound` 保证每轮蓄一次、放一次。若 C-X 中途被打回 Default（Brace 耗尽触发 TX_ShiftToTrueCX），Default 的回合末列表同样含 Fire，收尾不丢。

### 12.4 下一场的验证点

看 `debug.log`（含乱码，grep 加 `-a`），以 Lucy 形态在场时为准：

| 日志里出现 | 含义 | 下一步 |
|---|---|---|
| `TX_PlasmaCannon_Fire` 出现在**该轮最后一个 C-X 回合**，且该回合前有 Charge（本轮或上轮） | 修好了 | 收工；再决定其它形态是否照搬 |
| Fire 出现在非回合末的回合 | 泄洪路径（attack 槽或其他） | 查该回合的行/槽来源 |
| 整场无 Fire | 回合末列表未按预期执行（12.2 的判断错） | 回退本次改动，启用 §11.3 的 ApplyStatusesNextTurnBegin 方案重新验证 |
| 只有 Charge 无 Fire | 状态被提前清除或 Fire 闸门失效 | 查 TX_PlasmaCharged 存续与 OncePerRound 计数 |

### 12.5 待维护者定夺的后续

- Default / Morana / Marshmallow / Alice 四形态的主列表里 Fire 仍在（中途可开炮）。要不要统一改成"仅回合末"节奏，等 Lucy 方案实战通过后再定。
- Lucy 回合末的 MC 兜底与 Fire 同行（always_cast 下开炮后若还有蓝会续放 MC）——符合"收尾"观感与否，实测后定。

---

## 13. 2026-11-25 设计确认：开炮固定收尾 + 层数经济

> 本节对应维护者与合作者 2026-11-25 的确认（狐额度耗尽后由肥鱼接任主程）。§12.5 第一个问题已被回答：**全形态统一改成"仅回合末"**。

### 13.1 确认的三条口径

1. **固定最后放**：炮没坏时，开炮**固定在该轮最后一个回合**（参考 The Man in the Moon 月头的回合末机制）。
2. **掘尸低于炮**：Morana 的复生/爬尸优先级必须排在开炮之后。
3. **层数经济**：开火**清空全部已有层数**；下次蓄力重新给满 10 层；炸膛 = **同一次蓄力期间**挨满 10 下才触发（不跨蓄力继承）。所以"炮太容易被打掉"不成立——除非一轮蓄力内真的挨满 10 下。（已回写进 §1.4）

### 13.2 本次改动（数据侧，未提交）

| 文件 | 改动 |
|---|---|
| `data/characters/terminator.gon.append` | 把 `*TX_PlasmaCannon_Fire` 从**所有非回合末列表**里撤掉：Default 的 `pattern`/`bonusturn_pattern`、Morana 的 `pattern`、Marshmallow 的 `pattern`/`bonusturn_pattern`、Alice 的两行 `pattern` |

改完后全文件只剩 5 处 `*TX_PlasmaCannon_Fire`，全部在五个形态各自的 `round_end_bonusturn_pattern` 内（Lucy 那份是 §12 已改好的）。五个形态的回合末行：

| 形态 | 回合末行（优先级从高到低） |
|---|---|
| Default | 四个变身 → **Fire** → CircularSaw → Flamethrower → attack |
| Lucy | **Fire** → MCBlizzard → MCFlamethrower → MCStorm |
| Morana | **Fire** → NCReanimate → NCGravecrawlFAR → attack |
| Marshmallow | **Fire** → MarshmallowZealot → CloseConvert → attack |
| Alice | **Fire** → attack |

Morana 的复生/爬尸排在 Fire 之后，满足 §13.1 第 2 条。

### 13.3 仍然存在的风险：回合末行到底会不会被执行

目前证据**对立**，必须实测裁决：

- **支持执行**：原版月头（MoonHead，发货 Boss）就是"顶层 `round_end_bonus_turns 1` + 形态内 `round_end_bonusturn_pattern`"，结构与 C-X 完全一致；07:38 那场 R1 的第 3 个 C-X 回合是空的，符合"回合末行在跑，但 Fire 未充能、MC 缺蓝"。
- **反对执行**：06:20 那场 C-X 从 T03 起 `TX_PlasmaCharged` 一直在场，回合末行是 [Fire, FireProbe, attack(=Fire)]，闸门全开却一次没开炮（详见 §12.2 的复核注）。

§12.2 那套"当时没充能"的解释已证伪，真实原因仍未定。**判别信号**：Morana 的 `NCReanimate` / `NCGravecrawl` 现在**只**存在于回合末行——它们在日志里出现，就说明回合末行确实被执行；反过来，整场一次不出现，说明该行没跑。

### 13.4 下一场验证点

| 日志里出现 | 结论 | 下一步 |
|---|---|---|
| `TX_PlasmaCannon_Fire` 落在"本轮最后一个 C-X 回合"（其后紧跟新一轮的第一个玩家动作） | 设计达成 | 收工，把 §3 的 🧪 项划掉 |
| Fire 出现但位置在轮中 | 有非回合末路径（主列表里已无 Fire，需查来源） | 查该回合的行来源与 attack 槽 |
| 无 Fire，但出现 Morana 的 `NCReanimate`/`NCGravecrawl` | 回合末行在跑，Fire 的闸门或可施放性有问题 | 查 `TX_PlasmaCharged` 是否真的挂上（`AbilityEnabledIfHasStatus` 对 CSF 状态的判定）、以及激光当下是否真的能瞄准 |
| 无 Fire，也没有任何"只存在于回合末行"的技能 | 回合末行没被执行 | 启用 13.4 的方案 B |

**方案 B（保底）**：把 Fire 放回主 `pattern`（恢复 §10 的形态），接受"轮中开炮"；同时把 `turns` 改成 `takes_main_turn false` + `round_end_bonus_turns 1`（月头式：一个角色每轮**只有**回合末回合），用"只有一个回合"换"固定最后一回合"。这会大幅改变节奏，只在方案 A 被证伪后才用。

### 13.5 仍未做

- **炸膛（受伤扣层 + 损坏）**：DLL v2 摘掉错误的槽 67 钩子后，炮一直"永不损坏"。按 §13.1 第 3 条，应挂在 CSF 槽 63（`OnReceivedDamage`，只在真实伤害时）扣层、归零时触发 `TX_CannonMeltdown`；需要先逆出 `damage_ctx` 布局，属独立一轮工作（§4.6、§6 待办 2）。**当前数据先保证"开火清空整状态"与"每轮重新给 10 层"**，这两条已正确。
- **always_cast 连招**：Lucy 回合末行有 4 个条目，`always_cast` 权重下可能"开炮 + 连放 MC"（§11.2 已实证同回合连发）。是否符合"收尾大招"的手感，实测后再定；若要收窄，把该行改成单条目即可。

### 13.6 下一场测试怎么打（给维护者）

1. **只拷一个文件**（§7.1 三段式；本轮只有它变了）：
   ```
   cp -p "E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod/data/characters/terminator.gon.append" "C:/Program Files (x86)/Steam/steamapps/common/Mewgenics/Mewtator/mods/TerminatrixMod/data/characters/terminator.gon.append"
   ```
2. **开新战斗**，控制台 `spawn Terminatrix`。**别用睡眠/眩晕手段**（会让她空过回合），别魅惑她，也别速杀——需要她活过 3 轮以上才看得出节奏。第一个回合会被跳过（§5），正常。
3. **期望时间线**（每轮 3 个 C-X 回合：主回合 / 分散奖励 / 回合末）：
   - R1：变 Lucy（主回合）→ 蓄力（分散回合）→ **开炮（回合末）**
   - R2 起：蓄力 → 开炮，每轮一蓄一放
   - Default 形态的回合末会优先变身（变身权重 99999 > 开炮 9500），**看不到开炮是对的**，不要误判。
4. **日志检查**（`%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\debug.log`，grep 必须加 `-a`）：
   - `TX_PlasmaCannon_Charge`：每轮 1 次
   - `TX_PlasmaCannon_Fire`：每轮 1 次，**与 Charge 不在同一个回合**，且落在该轮最后一个 C-X 回合
   - `NCReanimate` / `NCGravecrawl`：只有 Morana 形态、且 Fire 不可用时才该出现——它是"回合末行是否在跑"的探针
   - `TX_CannonBroken`：本版应当完全没有（炸膛未实现，§13.5）
5. 判读对不上就按 §13.4 的表走；把 debug.log 整个发回来即可。

---

## 14. 2026-11-25 14:29 实测与诊断版（回合末列表未执行）

### 14.1 §13 方案的实战结果

- 安装版 md5 与仓库一致（`9FD46011`），确认测的是新版。
- 全程 `TX_PlasmaCannon_Charge` **仅 1 次**（此后 `TX_PlasmaCharged` 一直在场）、`TX_PlasmaCannon_Fire` **0 次**、`NCReanimate`/`NCGravecrawl` **0 次**。
- Lucy 每轮 3 个回合，全部严格按主 `pattern` 三行轮换（喷火→风暴→暴风雪→喷火…）；转 Morana 后 5 个回合全是 `BasicNecroRanged`（主 pattern 兜底）。**回合末行一次没被选中，尽管 Fire 的闸门是开的。**

结论：§13 的"仅回合末"方案在实战里打不出炮。要先查清"回合末回合/回合末列表"这条通路，再谈表达。

### 14.2 诊断版（当前生效，测完请拆）

| 位置 | 改动 | 目的 |
|---|---|---|
| 顶层 `properties` + 全部 5 个形态 `turns` | `dispersed_bonus_turns` → **0**（顶层原 2，形态原 1） | 把每轮压成「主回合 + 回合末」两个，用**回合数**直接判断回合末回合有没有排出来 |
| Lucy `round_end_bonusturn_pattern` | `[Fire, Charge, ProbeRoundEnd, MCBlizzard, MCFlamethrower, MCStorm]` | Charge 让"行跑通但 Fire 被闸住"也能露馅；`TX_ProbeRoundEnd` 是无门槛探针，行一旦被选中必放 |

`TX_ProbeRoundEnd` 定义在 abilities 文件末尾：`self_buff`、cantrip、`ai_base_score 99999`、`ShowText "PROBE_ROUNDEND"`。

### 14.3 判读表（看每轮 C-X 回合数 + 第二个回合放什么）

| 观察 | 结论 | 下一步 |
|---|---|---|
| 每轮 2 回合，第二回合放 `TX_PlasmaCannon_Fire` | 回合末回合存在且行被选中，机制通了 | 把 dispersed 加回 1，确认三回合共存后 Fire 仍在回合末 |
| 每轮 2 回合，第二回合放 `TX_PlasmaCannon_Charge` | 行被选中，但 Fire 的 `IfHasStatus` 闸门没开 | 查 `TX_PlasmaCharged` 的层数与 CSF 状态判定 |
| 每轮 2 回合，第二回合放 `TX_ProbeRoundEnd` | 行被选中，但 Fire/Charge 都不可用 | 同上，先确认充能状态是否真的挂上 |
| 每轮 2 回合，第二回合放 MC / `BasicNecroRanged` | 回合末回合存在，但**那一行没被选中**（回退主 pattern） | 查 form-level `round_end_bonusturn_pattern` 的解析（可能要上 DLL 记 `Brain::BeginTurn` 的 kind） |
| 每轮只有 1 回合 | 回合末回合根本没排出来 | 走 §13.4 方案 B，或逆向队列构建 |

### 14.4 拆探针/回滚时要删的

- abilities 文件末尾的 `TX_ProbeRoundEnd` 块
- 角色 `spells` 里的 `TX_ProbeRoundEnd` 一行
- Lucy 回合末行里的 `*TX_ProbeRoundEnd`；诊断期加的 `*TX_PlasmaCannon_Charge` 也一并回滚（正式设计里蓄力在主 pattern）
- 回合数：诊断后按结论恢复 `dispersed_bonus_turns`

### 14.5 诊断结果与"回退落点"改法（当前生效）

诊断版实测（md5 `52217D32` / `6EF4F8EA`）的结果：

- 每轮 **2 个 C-X 回合**，都排在玩家行动**之后** → 分散 0 之后剩两个回合，说明「主回合 + 回合末回合」确实被排出来了（`round_end_bonus_turns` 生效）。
- 但第二个回合放的仍是主 pattern 的内容（`MCFlamethrower → MCStorm → MCBlizzard` 完美轮换），`TX_ProbeRoundEnd` **一次没出**。

**裁决：kind-4 回合存在，但 `round_end_bonusturn_pattern` 槽位没有被启用，引擎沿回退链落回主 pattern。**

改法：引擎的回退链是「回合末槽 → `bonusturn_pattern` → 主 `pattern`」。既然回合末槽不启用，就把开炮行同时放进 `bonusturn_pattern`（5 个形态都放，内容与各自回合末行一致）。因为 `dispersed_bonus_turns` 已经是 0，不存在"轮中奖励回合把炮放掉"的副作用。

预期时间线（每轮 2 回合）：主回合蓄力（Lucy 主 pattern = `[Charge, MC…]`）→ 回合末回合开炮。

若这条也不再响，说明第二个回合连 kind-4 都不是（回退链没走到 `bonusturn`），下一步就上 DLL 记 `Brain::BeginTurn` 的 kind 与槽位字节。

### 14.6 第二场实测（bonusturn 落点）：炮通了，技能乱了

实测（md5 `3CD5EE8B`）结果：**`TX_PlasmaCannon_Fire` 每轮稳定出现，落点正确**（每轮她的两个回合都在玩家行动之后，第一回合开炮）。`bonusturn_pattern` 作为落点的判断成立。

但暴露出三个新问题：

1. **探针每轮白吃一个动作**：日志里 `Fire → TX_ProbeRoundEnd` 连着放。
2. **主 pattern 轮换卡死**：T11/T17/T23/T28/T33/T41 全是 `MCBlizzard`，Flamethrower/Storm 一次没出现。
3. **每轮只有 2 个回合**：一次开炮 + 一次蓄力，没有位置放小 boss 技能。

原因：`decision_weights always_cast` 会把同一行里的条目**连发**（日志里 `MCBlizzard + TX_PlasmaCannon_Charge` 同回合），连发导致轮换索引推不动。§11.2 记录过这个机制，但当时用的是单条目行掩盖了它；现在行里有两项就露出来了。

### 14.7 本轮改动（当前生效）

| 文件 | 改动 | 目的 |
|---|---|---|
| abilities | 删除 `TX_ProbeRoundEnd` | 拆除诊断探针，不再白吃动作 |
| abilities | `TX_PlasmaCannon_Charge` 的 `ai_base_score` 7000 → **12000** | 让"该蓄力时蓄力"压过小 boss 技能，保证开炮循环不断 |
| characters | Lucy `decision_weights always_cast` → **terminator** | 停掉连发，一行只取一个动作，轮换索引才推得动 |
| characters | `round_end_bonus_turns` 1 → **2**（顶层 + 5 个形态） | 每轮 3 个回合，给出「开炮 / 蓄力 / 技能」的预算 |

预期节奏（每轮 3 回合，按日志观察到的执行顺序：回合末回合在前、主回合在后）：

| 回合 | 用哪条列表 | 行为 |
|---|---|---|
| 回合末 1 | `bonusturn_pattern`（回退落点） | 已充能 → **开炮**；未充能 → 蓄力 |
| 回合末 2 | 同上 | 开炮已用过 → **蓄力** |
| 主回合 | `pattern` 三行轮换 | 已充能 → 暴风雪/喷火/风暴**轮换**；未充能 → 蓄力 |

### 14.8 下一场验证点

| 日志 | 结论 |
|---|---|
| 每轮 3 个 C-X 回合；`Fire` 在其中一个、`MCBlizzard/MCFlamethrower/MCStorm` 三者轮换出现 | 达标，收工 |
| 仍然只有 `MCBlizzard` | `always_cast` 不是唯一原因，查轮换索引（可能要上 DLL 读 PatternBrain 的游标） |
| `Fire` 出现但 `Charge` 频繁缺位（炮打不出来） | `terminator` 权重压不住 MC 技能，改回给 Charge 更高分或改用单条目行 |
| 每轮又变回 2 回合 | `round_end_bonus_turns 2` 没被接受，回退 1 |

---

## 15. 2026-11-25 15:00 蓝量与轮换：对照原版 Lucy 修正

### 15.1 上一场实测（§14.7 那版，md5 `9588EB45` / `3FDEB47D`）

- 3 回合/轮已生效，`Fire` 稳定出现，轮换也不再永远停在暴风雪（出现了 Flamethrower）。
- 但仍有**空回合**（T05、T11 什么都没放），节奏是「开炮 → 空/技能 → 蓄力」，不是设计的「开炮 → 蓄力 → 技能」。

### 15.2 对照原版 Lucy（MageCat，gpak 实证）

```
properties {
    initiative -999
    evenly_dispersed_bonus_turns 1
    /*mana_regen -2   //the mage collar gives 2 mana regen this offsets it
      mana 100
      initial_mana 100
      mana_matters true*/
    health 75
}
equipment { neck MageCollar }
pattern {
    do_strict [MCBlizzard]
    do_strict [MCFlamethrower]
    do_strict [MCStorm]
}
decision_weights always_cast
fallback_advances_pattern true
stun_advances_pattern false
```

两条此前没吃到的信息：

1. **原版 Lucy 的蓝来自 `MageCollar` 项链**（注释写明"mage collar 给 2 点回蓝来抵消 -2 的 regen"）。C-X 没有装备，所以 MC 技能经常没蓝可放 → 空回合、「只移动」。mod 之前用的 `base_mana_regen` 不是管蓝池的那个键。
2. **轮换要用 `do_strict [单技能]` 单条目行**，不是把「蓄力 + 技能」塞进一行。原版正是这么写的，所以它从不连发、轮换稳定。

### 15.3 本轮改动（当前生效）

| 文件 | 改动 |
|---|---|
| characters `properties` | 补 `mana 100` + `mana_regen 999`（原版 boss 的标准写法，见其它 boss：`mana_regen 999 / mana 100`），保留原有的 `base_mana_regen 999` |
| Lucy `pattern` | 三行改成原版同款 `do_strict [MCBlizzard]` / `do_strict [MCFlamethrower]` / `do_strict [MCStorm]`，蓄力交给回合末行（`[Fire, Charge, MC…]`） |

### 15.4 预期节奏（每轮 3 回合）

| 回合 | 来源 | 行为 |
|---|---|---|
| 回合末① | `bonusturn_pattern`（回退落点） | 已充能 → **开炮**；未充能 → 蓄力 |
| 回合末② | 同上 | 开炮用过 → **蓄力**（蓝不够/被闸住时兜底放 MC） |
| 主回合 | `pattern` 三行 `do_strict` | 暴风雪 / 喷火 / 风暴**逐轮轮换** |

### 15.5 下一场验证点

| 日志 | 结论 |
|---|---|
| 每轮 `Fire` 一次 + 三系 MC 轮换出现 + 没有空回合 | 达标 |
| 仍有空回合 | 蓝还是不够（继续加 `mana` / 换 `mana_regen` 写法），或回合末行的兜底被 `once_per_round` 卡住 |
| 三系不轮换 | `do_strict` 没被识别，回退 `do_priority` 单条目行 |

---

## 16. 2026-11-25 15:05 蓄力后当回合连发：用延迟上状态堵死

### 16.1 上一场实测（§15.3 那版，md5 `F8FF6C88` / `3FDEB47D`）

- 轮换部分好转（出现了 `MCFlamethrower`），但 `MCStorm` 仍然 0 次，且有 6 个空回合。
- **最严重的问题：蓄力和开炮在同一回合连发**——T04/T11/T18/T24/T29 全是 `TX_PlasmaCannon_Charge → TX_PlasmaCannon_Fire` 紧接着出现。

### 16.2 为什么必须堵死

蓄力给的 10 层是"挨打计数器"（§1.4）：玩家要在**蓄力之后、开炮之前**打满 10 下才会炸膛。当回合就开炮 = 这段窗口宽度为零，炸膛机制等于永远不触发，设计上的玩家应对手段直接消失。

成因：回合末行 `[Fire, Charge, MC…]` 在 `do_priority` 下**施放后会重新评估**——Charge 一放，`TX_PlasmaCharged` 立刻挂上，Fire 的 `IfHasStatus` 闸门当场打开，于是同一回合继续开炮。

### 16.3 本轮改动（当前生效）

| 文件 | 改动 |
|---|---|
| abilities `TX_PlasmaCannon_Charge` | `effects { TX_PlasmaCharged 10 }` → `effects { ApplyStatusesNextTurnBegin { TX_PlasmaCharged 10 } }` |

`ApplyStatusesNextTurnBegin` 是**原版原生特效**（弓箭手 `ArrowSmith` 的箭袋就是这样：本回合装填、下回合开始才挂 `Quivered`，见 abilities 里的 `ArrowSmith` 块）。用它之后：

- 蓄力当回合 `TX_PlasmaCharged` **不在场** → Fire 闸门关着 → 连发被机制层面掐断，不依赖权重或列表写法。
- 下个回合开始状态落地 → 可以开炮。
- 蓄力窗口从"下回合开始"一直持续到开炮，玩家有完整一轮去打那 10 层。

### 16.4 稳态预期

| 回合 | 行为 |
|---|---|
| 回合末① | 已充能 → **开炮**，随后链式补一发蓄力（延迟到下一回合生效） |
| 回合末② | 开炮本回合已用 → 放 MC（把回合填满，不再空过） |
| 主回合 | `do_strict` 三行轮换 |
| （下一轮）回合末① | 上一轮延迟的充能已落地 → **再开炮** |

即"每轮固定开炮一次 + 蓄力窗口覆盖大半个轮次"。

### 16.5 失败模式

`ApplyStatusesNextTurnBegin` 是否认识 **CSF 自定义状态**（`TX_PlasmaCharged` 不是原版状态）尚未验证：

- 若日志里 `TX_PlasmaCannon_Fire` **完全消失**、只有 Charge 反复出现 → 该特效不认 CSF 状态，立刻回退本次改动，改用狐在 §11.3 留的 CSF 标记方案（`TX_JustCharged` + `OnTurnEnd` 滴答），那需要 DLL 侧注册 behavior。

> **⚠ 2026-11-25 15:25 作废**：§16.3 的 `ApplyStatusesNextTurnBegin` 改动已回退。维护者提示"要考虑原本的写法"后，在 gpak 里找到了原版 **Wizard** boss 的正确做法（见 §17），延迟上状态属于硬拗时序，不再采用。

---

## 17. 2026-11-25 15:25 回归"原本的写法"：奖励回合本身就是轮换（原版 Wizard）

### 17.1 需求复核（合作者口径，§13.1）

1. 开火 = **已有层数全掉**
2. 下次蓄力**重新给 10 层**
3. 炸膛 = **单次蓄力期间**挨满 10 下，不跨蓄力累计

推论：**蓄力的 10 层必须在玩家能打到她的时段里持续存在**。所以"蓄力当回合就开炮"（§16.1）不只是观感问题，它把炸膛的触发窗口压成零，等于废掉整个机制。哪怕炸膛本身还没做，数据层也必须保住这个窗口。

### 17.2 原版 Wizard：这才是"原本的写法"

```
properties {
    initiative 999
    dispersed_bonus_turns 3
    mana_regen 999
    mana 100
}

ai {
    brain PatternBrain

    mainturn_pattern {
        do_strict [*WizSpellShield, WizBlizzard]
    }

    bonusturn_pattern {
        do_strict [WizFlamethrower]
        do_strict [WizStorm]
        do_strict []                      ← 空槽：这一回合直接跳过
    }

    decision_weights always_cast
    fallback_advances_pattern true
    stun_advances_pattern true
}
```

关键点：**奖励回合列表自己就是一条逐回合推进的轮换**（多行 `do_strict`，可含空槽），不是"一回合把整行放完"。原版 Lucy 的 `mainturn_pattern` 三行 `do_strict` 也是同一套语法。

用这套语法，`Fire` 和 `Charge` 各占一格 → **天然分在不同回合**，不需要任何上状态时序的 hack，连发问题从结构上消失。

### 17.3 本轮改动（当前生效）

| 文件 | 改动 |
|---|---|
| abilities | **回退** §16.3：蓄力恢复为立即 `TX_PlasmaCharged 10` |
| characters（Lucy） | `pattern` → 三行 `do_strict [MCBlizzard]` / `[MCFlamethrower]` / `[MCStorm]`；`bonusturn_pattern` 与 `round_end_bonusturn_pattern` → 两行 `do_strict [Fire]` / `do_strict [Charge]`；`decision_weights` → `always_cast`（对齐原版）；删掉多余的 `fallback { do_nothing [] }` 块（原版只有在 `fallback_advances_pattern true`） |

### 17.4 预期节奏（每轮 3 回合）

| 回合 | 列表 | 行为 |
|---|---|---|
| 回合末① | `bonusturn_pattern` 轮换第 1 格 | **开炮**（上一轮蓄的能）；未充能则该回合空过（只会发生在开局第一轮） |
| 回合末② | 轮换第 2 格 | **蓄力** |
| 主回合 | `pattern` 三轮换 | 暴风雪 / 喷火 / 风暴 |

于是蓄力窗口 = 从本轮的"蓄力回合"到下一轮的"开炮回合"，几乎覆盖一整轮，玩家有充足时间打满 10 层 —— 满足 §17.1 的第 3 条前提。

### 17.5 下一场验证点

| 日志 | 结论 |
|---|---|
| `Fire` 与 `Charge` 分处**不同** BEGIN/END TURN；每轮各一次；三系 MC 轮换 | 达标 |
| `Fire` 后面紧跟 `Charge`（同回合） | `do_strict` 多行没被当成轮换，回退 §16 的延迟方案 |
| 整场无 `Fire` | 轮换第一格永远没轮到 / 状态没上，需查奖励回合的轮换是否推进 |
| 仍有空回合 | 该回合的轮换格是 `Fire` 而她没充能（开局）或蓝不够 |

---

## 18. 2026-11-25 21:00 回合顺序对不上：上 DLL 记 turn kind

### 18.1 实测（§17.3 那版，md5 `57639A5A` / `3FDEB47D`）

轮换确实生效了（`Fire` 8 次、`Charge` 8 次、三系 MC 与 Marshmallow/Alice/Morana 的技能都出现），但**顺序和 §17.4 的预期不符**。以 Lucy 形态的稳态为例（T14 起）：

```
BEGIN TURN: C-X
  Trigger Ability MCFlamethrower      ← 主 pattern 的技能
  Trigger Ability TX_PlasmaCannon_Fire ← 奖励回合的格 1
END TURN
BEGIN TURN: C-X
  Trigger Ability TX_PlasmaCannon_Charge ← 奖励回合的格 2
END TURN
BEGIN TURN: C-X
  （空）
END TURN
```

即：**主 pattern 的技能和第一个奖励回合的 `Fire` 出现在同一个 BEGIN/END 块里**，蓄力单独一个块，第三个块空过。这跟"主回合 / 回合末① / 回合末② 三个独立回合"的假设不一致。

### 18.2 为什么不再靠数据猜

数据层能调的都调过了（槽位落点、`do_strict` 轮换、回合数、蓝量、延迟上状态）。现在缺的是**引擎事实**：每个回合的 kind 到底是什么、`round_end` 槽位到底有没有启用、同角色连续回合会不会被合并成一次激活。这些只能从运行时读。

### 18.3 临时诊断 DLL（当前生效）

新增 `src/turnkind_probe.cpp` + `include/turnkind_probe.h`，在 `Mewjector` 里挂 `Brain::BeginTurn`：

| 项 | 值 |
|---|---|
| 目标 | RVA **0x137D50**（`Brain::BeginTurn`），校验 prologue `4C 8B DC 49 89 5B 08` |
| 窃取字节 | 16（`mov r11,rsp` / `mov [r11+8],rbx` / `push rdi` / `sub rsp,0xb0`） |
| 记录内容 | 序号、**kind**（0 主回合 / 1 叠加 / 2 分散 / 3 轮初 / 4 轮末）、brain 指针、character 指针 |
| 落盘 | DLL 同目录 `turnkind.log`（即 `<游戏目录>\Mewtator\mods\TerminatrixMod\turnkind.log`） |
| 行为影响 | 无（只读参数 + 转发 trampoline） |

日志会记录**所有角色**的回合 kind，按顺序与 `debug.log` 的 `BEGIN TURN` 一一对应，据此可还原 C-X 每个回合的真实 kind。

### 18.4 验证流程

1. 把 `TerminatrixMod/Terminatrix.dll`（`3DC47230`）复制进游戏 mods 目录（数据文件与上一场相同，不用动）。
2. 打一场（尽量让 C-X 走完 Lucy → Morana → Marshmallow，覆盖多种形态）。
3. 回传两个文件：
   - `<游戏目录>\Mewtator\mods\TerminatrixMod\turnkind.log`
   - `%APPDATA%\Glaiel Games\Mewgenics\<SteamID>\logs\debug.log`

### 18.5 判读与后续

- `turnkind.log` 里 C-X 的三个 kind 若是 `{4,4,0}` 或 `{0,4,4}` 等，即可确定"主回合在奖励回合之前还是之后"，以及 §17.4 的顺序假设错在哪。
- 若 C-X 只出现 `{0,2,2}` 之类的组合，说明 `round_end` 回合根本没排给 C-X，`bonusturn` 只是被 kind 2 借用。
- 拿到 kind 后再决定：把 `Fire` 放到真正对应"该轮最后一回合"的列表里，或者改用 `BonusTurnPattern` 被动切回合配置（原版 ThrobbingKing 用过）。
- 诊断完成后**拆除探针**：删 `src/turnkind_probe.cpp`、`include/turnkind_probe.h`、`dllmain.cpp` 里的调用与 include、`CMakeLists.txt` 里的源文件项，然后重编译。

---

## 19. 2026-11-25 21:10 全形态开炮 + 变身清状态（参考 C-1000）

### 19.1 维护者新增的两条要求

1. **所有形态都能开炮**（Default 暂时也按"能开"处理）。
2. **变身时清除身上的累积状态**：测试中发现 Jester 的强化类技能会给己方猫挂淬毒类 buff，C-X 被打上后会被累积的层数打死。维护者要求"切换形态（获得 25 Brace 的那一刻）时立即清除身上的所有 buff"。

### 19.2 变身清状态：Cleanse + PurgeAll + 补回变身标记

维护者补充确认：淬毒是挂在**玩家猫**身上的 buff，作用是给 C-X 上 **中毒**（debuff）；但**玩家误给她的 buff 也要清**——否则难度会失控。

原版能清状态的两个特效：

- `Cleanse 0`：`Antidote`（解药）同款，清负面状态（中毒这类）。
- `PurgeAll 1`：`Reset` 技能同款，清全部状态。

`PurgeAll` 会顺手清掉模组自己的状态，所以四个 `TX_ShiftTo*` 的 `effects` 按顺序做三件事：

1. `Cleanse 0` + `PurgeAll 1` —— 清中毒，以及玩家给的一切 buff；
2. **补回已获得的 `TX_FormDone_*`** —— `PurgeAll` 会把变身进度一起清掉，不补回来变身链就断了（她会反复变回 Lucy）。因为变形是固定顺序链，每个变身补回"此前所有"即可（Alice 那条要补三个）；
3. 再 `FormChange` / `Brace 25` / 记录本次形态。

**已知代价**：`PurgeAll` 也会清掉 `TX_PlasmaCharged`（充能），所以**变身会重置炮的充能**。这与 §5.7"充能跨形态保留"的旧结论相反，属本次维护者要求带来的新行为。
**未来注意**：炸膛实装后，`TX_CannonBroken` 同样会被 `PurgeAll` 清掉（炮白修好）。届时要么把"损坏"移出状态系统，要么在变身时按需补回。

### 19.3 全形态统一开炮

五个形态一律改成 §17 的 Wizard 结构：

| 形态 | 主 `pattern` | 奖励回合（`bonusturn_pattern` / `round_end_bonusturn_pattern`） |
|---|---|---|
| Default | `move_then_do_priority`：四变身 → 魅惑 → 圆锯 → 喷火 → attack | `do_strict [Fire]` / `do_strict [Charge]` |
| Lucy | `do_strict` ×3：暴风雪 / 喷火 / 风暴 | 同上 |
| Morana | `move_then_do_priority`：复生 → 爬尸 → attack | 同上 |
| Marshmallow | `do_all`：Zealot / Convert / attack | 同上 |
| Alice | `do_all` ×2：攻击 + 勒喉（+ 后空翻） | 同上 |

`TX_PlasmaCannon_Charge` 从所有主列表里移除——蓄力只由奖励回合的轮换格负责，这样**充能与开火永远分处不同回合**。

### 19.4 顺带修正回合顺序：`last_turn_is_main_turn`

参考原版 **C-1000（`Terminator2`）**：它和 C-X 一样是"形态切换 + 多回合 + 顶层 `brain NoBrain`"的 boss，但用的是

```
evenly_dispersed_bonus_turns 3
last_turn_is_main_turn true
```

而 C-X 之前用的是 C-800 的 `first_turn_is_main_turn true`。这正是 §18.1 里"主 pattern 的技能和第一个奖励回合挤在同一块"的原因——主回合被排在了最前面。改为 `last_turn_is_main_turn true` 后，预期顺序变成 `[奖励①, 奖励②, 主回合]`，与 §17.4 的文档一致。

（C-1000 还有一条值得记的：形态 `ai` 里的 `end_turn_on_formswitch true`，变身即结束该回合。C-X 暂未采用，先观察。）

### 19.5 下一场验证点

同一场测试可以同时验证三件事（探针 DLL 仍在，`turnkind.log` 会给出真实 kind）：

| 日志 | 结论 |
|---|---|
| `turnkind.log` 里 C-X 的 kind 顺序变成 `{4,4,0}` | `last_turn_is_main_turn` 生效，主回合排到最后 |
| `Fire` 与 `Charge` 分处不同回合、每轮各一次；五种形态都能看到 `Fire` | 全形态开炮达成 |
| 变身时毒层消失、玩家给的 buff 也消失 | `Cleanse` + `PurgeAll` 生效 |
| 变身链照常（Lucy→Morana→Marshmallow→Alice，不回头） | 补回 `TX_FormDone_*` 的写法正确 |
| 变身链断了（反复变回 Lucy） | 补标记的顺序或 `PurgeAll` 时序有问题，需实测微调 |
| 炮的充能被变身清掉 | 这是本次要求的预期行为（见 §19.2 已知代价） |

---

## 20. 2026-11-25 21:17 崩溃事故：探针钩子窃取字节数错位（已修）

### 20.1 现象

维护者报告无法进入战斗，`logs\crash_2026-11-25-21-17-{18,39}.txt`：

```
0xC000001D  STATUS_ILLEGAL_INSTRUCTION
addr=00007FF7B7E80016
```

`mod_logs\chainloader.log` 末尾同一时刻也是这条 VEH 记录；而 `Mewtator\mods\TerminatrixMod\turnkind.log` 里只有一行 `0001 kind=0 ...`。

即：**钩子装上了、第一回合记录成功，随后执行到坏指令崩溃**。

### 20.2 根因

我这个探针在 `InstallHook` 里传了 **16** 字节，但 `Brain::BeginTurn` 的 prologue 实际是 **15** 字节：

```
4C 8B DC               mov r11, rsp        3
49 89 5B 08            mov [r11+8], rbx    4   ← 手工数成了 5
57                     push rdi            1
48 81 EC B0 00 00 00   sub rsp, 0xb0       7
                                            = 15
```

多偷 1 字节 → trampoline 返回 `0x137D5F` 的下一条指令边界被错算成 `0x137D60`，从 `xor eax,eax`（`33 C0`）的第二个字节开始执行 → 非法指令。

### 20.3 修复

- `InstallHook` 改为 **0xF（15）**；
- 增加前置校验 `prologue[15] == 0x33`（确认第 15 字节确实是下一条指令 `xor eax, eax` 的起始），不匹配就不装钩子；
- 用 capstone 复核：`+0`(3) `+3`(4) `+7`(1) `+8`(7) 正好 15 字节落在边界，`+15` 是 `xor eax, eax` ✓；
- 重编译，DLL md5 `A7213324`。

### 20.4 教训（给下一任）

反编译地址写 hook 时，**窃取字节数必须用反汇编器逐条累加**，不能手数十六进制；并且要在安装前校验"第 N 字节正好是下一条指令的起始字节"，否则就是这种 `0xC000001D`。

---

## 21. 2026-11-25 21:30 turnkind.log 实证：C-X 的回合类型是 kind 1 + kind 0

### 21.1 实测数据（85 条 `Brain::BeginTurn`，与 debug.log 的 BEGIN TURN 逐条对齐）

| 结论 | 证据 |
|---|---|
| C-X 每轮拿 **2 个 kind=1（叠加奖励回合）+ 1 个 kind=0（主回合）** | 整场稳定复现 |
| **主回合排在最后** | 每轮顺序是 奖励① → 玩家 → 奖励② → 主回合；`last_turn_is_main_turn true` 生效 |
| **C-X 拿不到 kind=4（轮末）** | 全场 0 次；唯一一次 kind=4 出现在玩家 Tinkerer 身上（第 52 条），说明引擎支持 kind 4，但不会派给 C-X |
| 奖励回合会**同时评估主 pattern** | 日志里出现 `MCBlizzard + Fire` 同一 BEGIN/END 块 |

**这推翻了此前关于"轮末槽位"的全部推测**：`round_end_bonusturn_pattern` 对 C-X 是死代码，不是内容或写法问题，而是**她永远收不到 kind=4 回合**。§10.1 / §12.2 / §17.2 中相关判断作废，以本节为准。

同时这也解释了 §18.1"主 pattern 技能和 Fire 挤在同一块"：奖励回合本来就会把主 pattern 一起评估。

### 21.2 据此确定的结构（当前生效）

| 项 | 做法 |
|---|---|
| 奖励回合列表 | 改用 **`stacked_bonusturn_pattern`**（kind-1 的首选槽位），不再依赖 `bonusturn` 回退 |
| 轮换内容 | 两格 `do_strict [Charge]` → `do_strict [Fire]`：先蓄力，隔几个玩家回合再开炮，落点更靠近"该轮最后一回合" |
| `round_end_bonusturn_pattern` | 五个形态**全部删除**（死代码，删掉免得误导下一任） |
| `last_turn_is_main_turn` | 保留 |

### 21.3 取舍说明：为什么炮不是严格"最后一回合"

纯数据层**没有**可靠表达方式：

- 主 pattern 会在奖励回合被一起评估 → 放在主 pattern 里的开火无法限定在最后一个回合；
- 奖励回合列表（`stacked_bonusturn_pattern`）只在奖励回合用，但奖励回合不是最后一个回合。

当前实现是**每轮固定一蓄一放，开火落在主回合前的那一个奖励回合**（即收尾前），蓄力与开炮之间隔着若干玩家回合，给炸膛留出打击窗口。若以后必须严格"最后一回合"，只有两条路：引擎侧 hook（读 kind 后强制/屏蔽），或把回合结构改成"只有主回合"（`round_end_bonus_turns 0`，代价是每轮只动一次）。

### 21.4 下一场验证点

| 日志 | 结论 |
|---|---|
| `stacked_bonusturn_pattern` 生效：`kind=1` 回合按 `Charge → Fire` 两格轮换 | 结构正确 |
| 每轮 `Charge` 与 `Fire` 各一次、分处不同回合，且 `Fire` 靠近主回合 | 节奏达成 |
| `turnkind.log` 里 C-X 仍是 `{1,1,0}` | 回合结构未被改动 |
| 仍然出现 kind=4 | 与本节结论冲突，需重新核对 |

---

## 22. 2026-11-25 22:00 实测复盘：奖励轮换会卡死（`do_strict` 不前进）

### 22.1 维护者实测反馈（本轮）

通过项：开炮位置=主回合前的奖励回合 ✓；蓄力/开炮分处不同回合 ✓；每轮各一次不多不少 ✓；变身清中毒 ✓；Brace 25 ✓；变身链正常 ✓；无崩溃 ✓。

问题项：

1. **Alice 形态开不了炮**，而且空过严重；
2. Morana 阶段看不到复生（怀疑尸体太远）；
3. Default 阶段因喷火器/链锯"没做"而空过；
4. 她的**第一回合不会立刻变身**；
5. 魅惑可能出现"空舔"（目标为空）；
6. 设计本意是**随机变身顺序**，当前固定顺序只是临时方案，要求预先适配；
7. 喷火器应当**炸膛之后才可用，用来替代等离子炮**。

### 22.2 根因：`do_strict` 格子不可用时不前进

对照 `turnkind.log`：**只有 Lucy 的奖励回合在 Charge/Fire 之间正常轮换**，其余形态一旦进入 `Charge` 格、而她当时已经充能（Charge 不可用），轮换就**永远停在那一格**，于是整场空过、`Fire` 再也不出现。

Lucy 是唯一带 `fallback_advances_pattern true` 的形态——这个被动就是"该格失败时也推进轮换"。其余四个形态都没写，直接导致卡死。

**修复**：五个形态的 `ai` 全部补上 `fallback_advances_pattern true`（Lucy 原有，Morana/Marshmallow 因中间夹着 `virtual_abilities` 需单独补）。

### 22.3 其余调整

| 问题 | 处理 |
|---|---|
| 第一回合不变身 | Default 的 `stacked_bonusturn_pattern` 改成**变身优先**：四行 `do_strict [Shift...]` 排在 Charge/Fire 之前，第一回合就会变身 |
| 喷火器时机 | `TX_Flamethrower` 加 `bonus_passives { AbilityEnabledIfHasStatus TX_CannonBroken }`：炸膛前不可用，炸膛后替代等离子炮（与 `Charge`/`Fire` 的 `IfNotHasStatus TX_CannonBroken` 正好互补） |
| 随机变身顺序 | 机制已确认可行：把 Default 的变身列表换成 `do_random [*TX_ShapeshiftToLucy *TX_ShiftToMorana *TX_ShiftToMarshmallow *TX_ShiftToAlice]`，每条自身仍由 `AbilityEnabledIfNotHasStatus TX_FormDone_*` 门控，引擎会在"未变过的形态"里随机挑一个。**待维护者确认后再启用** |
| Morana 不复生 | `NCReanimate` 是 `Reanimate 100%` + `max_range 3`，必须有**尸体**才可用；`NCGravecrawl` 同样依赖尸体。玩家猫没死或尸体被消耗时，她只能落到 `attack`——这是预期回退，不是 bug。若要强制她先制造尸体，需要另配技能 |
| 魅惑空舔 | 未定位。`TX_PheromoneCharm` 已有 `restrictions must_have_character`，怀疑是目标在结算前死亡/移动，或目标不是玩家猫导致 `Conditional_LivingPlayerCat` 不成立。**待观察**，必要时加 `character_filter` 限定玩家猫 |

### 22.4 下一场验证点

| 现象 | 结论 |
|---|---|
| 五种形态的奖励回合都能按 Charge→Fire 轮换、**不再整场空过** | `fallback_advances_pattern` 生效 |
| 战斗第一回合她就变身（由 Default 的奖励回合触发） | 变身优先的排序正确 |
| 炸膛未实装的情况下，`TX_Flamethrower` 不再出现 | 门禁生效（属于预期） |
| 仍在某个形态卡住不动 | `do_strict` 的失败推进另有条件，需换 `do_priority` 或改用空槽 `do_strict []` 补位 |

---

## 23. 2026-11-25 22:35 全形态开炮达成；Default 空过与魅惑失效修复

### 23.1 本轮实测

- ✅ 五个形态都能开炮；Sequence 变为 `Lucy → Morana → Marshmallow → Alice → Default(TrueCX)`，每段都能 Charge→Fire 轮换。
- ❗ Default（全部形态变完后的收尾形态）几乎空过：主回合每轮只放一次 `TX_PheromoneCharm` 就结束。
- ❗ 魅惑无效。
- ❗ **变身时充能没有掉**。
- ❗ 部分形态她站着不动。

### 23.2 魅惑失效的根因

原版 `Pheromones`（Hunter）的写法是**无条件挂 `Charmed 1`**，再对敌方追加一次额外行动：

```
effects {
    Charmed 1
    Conditional_Enemy {
        TakeExtraTurn 1
    }
}
```

我们套的那层 `Conditional_LivingPlayerCat` 在这种语境下条件不成立（该条件在原版里用在"抓取并把施法者变成猫"的能力上，判定的是另一侧），所以 `Charmed` 从来没挂上。

**已改为原版写法**：`Charmed 1` + `Conditional_Enemy { TakeExtraTurn 1 }`。

### 23.3 Default 空过

Default 现在的定位是"四个阶段都变完之后的收尾形态"，但它的主 `pattern` 是一条优先级链：魅惑（`once_per_round`，分数最高）永远第一，放完这一回合就结束了。

**已改成三轮换**，且全部带移动，解决"够不到目标就站着不动"：

```
pattern {
    move_then_do_priority [ *TX_PheromoneCharm ]
    move_then_do_priority [ *TX_CircularSaw ]
    move_then_do_priority [ attack ]
}
```

变身仍然优先——由 Default 的 `stacked_bonusturn_pattern` 前四格负责（第一回合就变身）。

### 23.4 变身清充能：`PurgeAll` 不清 CSF 自定义状态

实测"变身时充能不掉"是一条重要结论：**`PurgeAll 1` 对 CSF 自定义状态无效**（`TX_PlasmaCharged` 原样保留），它只清原版状态。

推论：
- 之前担心的"`PurgeAll` 会清掉 `TX_FormDone_*` 导致变身链断"**不会发生**（所以那些补标记的写法其实是冗余的，本轮先保留作保险，确认稳定后可删）；
- 真正被清掉的是中毒（靠 `Cleanse 0`）和玩家给的原版 buff（靠 `PurgeAll 1`）——符合维护者要求；
- 要让充能真的掉，必须显式写 `RemoveStatus TX_PlasmaCharged`。**已加进四个 `TX_ShiftTo*`**。

### 23.5 待观察

- "部分形态站着不动"：Lucy/Alice 是远程施法者（`stay_close` 会保持距离），可能只是观感；若要她主动逼近，需要给对应形态换 `move_weights` 或在列表里加 `move_then`。请维护者指出**具体是哪个形态、什么场面**，再定点处理。

---

## 24. 2026-11-25 22:45 魅惑削弱、喷火器照抄炙烤、移动逻辑对齐原版 miniboss

### 24.1 魅惑：去掉立即追加的额外回合

维护者判断"立刻追加 `TakeExtraTurn` 太强"，希望参考牧师被动"不可违命"那种**回合结束后才生效**的节奏，但**不要**照抄那个被动的作用逻辑。

改法：`effects` 只保留 `Charmed 1`，删掉 `Conditional_Enemy { TakeExtraTurn 1 }`。被魅惑的单位不再当回合立刻多动一次，而是等它自己的回合——强度自然降下来。

### 24.2 喷火器：改为照抄原版屠夫的 `Roast`（炙烤）

```
Roast {
    template spell
    graphics { animation blowFire; particle FireBlastSmall; delay 10 }
    cost { infcantrip true; mana 6 }
    target { target_mode direction; aoe_mode cone; min_aoe 1; max_aoe 2 }
    damage_instance { damage 3; effects { Burn 1 }; elements [Fire Wind] }
}
```

`TX_Flamethrower` 由 `variant_of MCFlamethrower` 改为 **`variant_of Roast`**，按 boss 强度上调（`max_aoe 3`、`damage 5`、`Burn 2`），保留 `AbilityEnabledIfHasStatus TX_CannonBroken` 门禁。所以它现在是"炸膛后替代等离子炮的扇形喷火"，和原版炙烤同源。

### 24.3 充能跨形态保留（合作者确认）

合作者确认**应保留充能**（多留窗口让玩家揍她）。已回退上一轮加的 `RemoveStatus TX_PlasmaCharged`（四个变身技能里的那四行删除），只留 `TX_PlasmaCannon_Fire` 自己消耗层数的那一处。

### 24.4 移动逻辑：对齐原版四个 miniboss

原版对应 boss 的 `move_weights` 分别是：

| 形态 | 原版参照 | 原版 `move_weights` | 本模组改为 |
|---|---|---|---|
| Lucy | `MageCat`（`ENEMY_LUCY_NAME`） | `keep_distance_always_move` | 同左 |
| Morana | `NecroCat`（`ENEMY_MORANA_NAME`） | `keep_distance` | 同左 |
| Alice | `PsychicCat`（`ENEMY_ALICE_NAME`） | `keep_distance` | 同左 |
| Default | （无对应，近战用锯） | — | `stay_close_always_move` |
| Marshmallow | 未找到同名 boss | — | `stay_close_always_move` |

原版三个 miniboss 全都**不是** `stay_close`，而是 `keep_distance`（保持射程距离但会挪位），Lucy 更是 `always_move`——这就是"部分形态站着不动"的直接原因。

顺带核对：Morana 的 `decision_weights default` 与原版 `NecroCat` 一致。

### 24.5 下一场验证点

| 现象 | 结论 |
|---|---|
| Lucy/Alice 会走位（不再钉在原地） | `move_weights` 生效 |
| Default 会主动贴上目标 | `stay_close_always_move` 生效 |
| 魅惑生效但**不会当回合多动一次** | 削弱到位 |
| 炸膛（尚未实装）前看不到喷火 | 门禁仍有效 |
| 变身不再掉充能 | 回退正确 |

---

## 25. 2026-11-25 22:55 移动逻辑补全 + 近战锯照抄 Dack / SecurityBot

### 25.1 四个 miniboss 的完整对照（本轮补全）

| 形态 | 原版块名 | 显示名 | 原版 `move_weights` | 原版 `decision_weights` |
|---|---|---|---|---|
| Lucy | `MageCat` | ENEMY_LUCY | `keep_distance_always_move` | `always_cast` |
| Morana | `NecroCat` | ENEMY_MORANA | `keep_distance` | `default` |
| Marshmallow | `MedicCat` | ENEMY_MARSHMALLOW | **`keep_close_distance_always_move`** | `default` |
| Alice | `PsychicCat` | ENEMY_ALICE | `keep_distance` | `default` |
| Default | —（C-X 独有） | — | `stay_close_always_move` | `terminator` |

之前 Marshmallow 用的是猜测值 `stay_close_always_move`，现已按原版 `MedicCat` 改为 **`keep_close_distance_always_move`**。Morana 的 `keep_distance` 与原版一致（其虚拟技能 `NCGravecrawlFAR` 的 `stay_far` 也与原版相同）。

### 25.2 Dack（ThiefCat boss）与 SecurityBot：两个近战参照

| 参照 | 定义 | 特点 |
|---|---|---|
| `Dack` = `ThiefCat`（`ENEMY_DACK_NAME`） | `THC_PoisonSwat`：`template melee_attack`，动画 `doubleswat`，`max_aoe 1+bonus_melee_range`，`multihit 2`，`damage 1`，`Poison 1` | **两段**、附带中毒、`move_weights keep_distance` |
| `SecurityBot`（Bunker 版） | `SBotAttack`：`template melee_attack`，`multihit 2`，`damage 3+bonus_melee_damage`，`Bleed 1` | **两段**、附带流血 |

两者共同点：**都是 `multihit 2` 的 `melee_attack`**，一个上毒一个上流血。

### 25.3 `TX_CircularSaw` 改造：以 Chainsaw 装备为准

维护者指出"两段写法可能和合作者最终动画对不上"，给了更直接的参照——己方猫可装备的 **`wp_Chainsaw`**：

```
wp_Chainsaw {
    template melee_attack
    cost { mana 0; cantrip true; once_per_fight true }
    graphics { animation weaponpoke }
    target { multihit_min 5; multihit_max 8 }
    damage_instance {
        damage 1
        incidentally_collects_pickups false
        effects { Cleave { chance .25 } }
    }
}
```

关键差别：**段数是随机的 `multihit_min 5` / `multihit_max 8`**，不是固定 2 段。据此改写：

```
TX_CircularSaw {
    template melee_attack
    graphics { animation sliceOpen }
    target { min_range 1; max_range 1; multihit_min 5; multihit_max 8 }
    damage_instance {
        damage 2
        incidentally_collects_pickups false
        effects { Cleave { chance .25 } }
    }
}
```

- **不附加任何状态**（维护者要求，暂时不带 Bleed/Poison）；
- 保留 Chainsaw 的 `Cleave { chance .25 }`（那不是状态，是命中效果）；
- 段数 5~8、单段伤害 2（原版装备是单段 1，这里按 boss 上调一档），合计 10~16；
- 动画暂用 `sliceOpen`，**最终动画由合作者定**，改 `animation` 一行即可。

### 25.5 近战锯的两个候选写法（待动画定夺，2026-11-25 23:00）

维护者要求把两种写法都留在文档里，最终看合作者的动画决定；切换时整段替换 `TX_CircularSaw` 即可，两者都**不带附加状态**。

**候选 A（当前生效，Chainsaw 式随机段数）**——适合"连续快速挥砍"的动画：

```
TX_CircularSaw {
    template melee_attack

    meta {
        name "EABILITY_TX_SAW_NAME"
        desc "EABILITY_TX_SAW_DESC"
    }

    graphics {
        animation sliceOpen
    }

    target {
        min_range 1
        max_range 1
        multihit_min 5
        multihit_max 8
    }

    damage_instance {
        damage 2
        incidentally_collects_pickups false

        effects {
            Cleave {
                chance .25
            }
        }
        ai_base_score 8500
    }
}
```

**候选 B（固定两段，Dack / SecurityBot 式）**——适合"两下重击"的动画：

```
TX_CircularSaw {
    template melee_attack

    meta {
        name "EABILITY_TX_SAW_NAME"
        desc "EABILITY_TX_SAW_DESC"
    }

    graphics {
        animation sliceOpen
    }

    target {
        min_range 1
        max_range 1
        multihit 2
    }

    damage_instance {
        damage 6
        piercing true
        incidentally_collects_pickups false
        ai_base_score 8500
    }
}
```

对照表：

| | 候选 A（Chainsaw） | 候选 B（两段重击） |
|---|---|---|
| 段数 | 随机 5~8 | 固定 2 |
| 单段伤害 | 2 | 6 |
| 合计 | 10~16 | 12 |
| 附加效果 | `Cleave 25%`（非状态） | 无 |
| 适用动画 | 连续快速挥砍 | 两下重击 |

决定后只需替换这一段；`animation` 也由合作者的最终动画决定（当前占位 `sliceOpen`，原版 Chainsaw 用的是 `weaponpoke`）。

---

### 25.4 充能保留：难度旋钮

合作者口径：**保留充能目前只是难度考虑，不是硬性设计**，随时可以改回"变身清充能"。当前保持保留（四个变身技能里没有 `RemoveStatus TX_PlasmaCharged`）。要改回来只需在四个 `TX_ShiftTo*` 的 `PurgeAll 1` 之后加一行 `RemoveStatus TX_PlasmaCharged`。

---

## 26. 2026-11-25 23:20 拉到合作者新美术：七个外皮阶段、动画现状

### 26.1 下载了什么

只执行了 `git fetch origin`（**没有 commit / push / 改远程**），远端 `7e729de..0b378b9` 新增：

| 文件 | 说明 |
|---|---|
| `TerminatrixMod/cat_parts.txt` | 新增五阶段部件与 `cx_cannon_stage.1/.2`、`cx_leg_stage.1/.2`、`cx_head_stage.1~5` 等 |
| `TerminatrixMod/swfs/cat_parts_cx.swf` | 1238368 → **1485227** 字节（新部件都在新 SWF 里） |
| `skin_stages_reference/cx_stage_1~5.catstruct`、`cx_fully_peeled_test.catstruct`、`cx_test.catstruct` | Catstructor 导出的权威阶段映射 |
| `skin_stages_reference/preview.png` | 七个外皮状态的对照图，已确认：**完好 + 5 个中间态 + 完全骨架 = 7** |
| `csp/c-x_cannon.clip` | 炮管的 **CSP 美术源文件**（不是游戏内动画） |
| `catanis_cx.fla` | **空占位**（只有一个空 Scene，无任何帧/标签） |

**结论：开炮/喷火的游戏内动画目前还没进仓库**——仓库里只有炮管美术源（clip）、空的动画 FLA，以及扒皮部件。所以"喷火和开炮用同一个动画"这一步只能先做成"两处填同一个名字"的占位。

### 26.2 本轮实现：补上第 7 个外皮阶段

- 新增 `TX_SkinPeel_Stage6`：完全扒皮，使用**当前部件表里已存在的** `@cx_*_peeled` 全套（`@cx_cannon_peeled` 作炮管），并切 `texture @cx_texture`；
- 在 `spells` 注册，并在 Default 形态加 `AbilityHealthThreshold { threshold "X*.05" }` 触发；
- Stage1~5 **保持原样**（仍是 C-800 的数值部件 1057~1062），不动。

阈值链现在是：80% → 60% → 40% → 20% → 10% → 5%（六个转变、七个状态）。

### 26.3 为什么没有直接接新部件

新 `cat_parts.txt` **删掉了 `cx_cannon`**（`leg terminatrix.parts 2` 变成了 `cx_leg_peeled`），而当前 Default 形态写的是 `arm1 @cx_cannon`。如果现在就把阶段改成 `@cx_head_stage.N` 那套，而 SWF/部件表还没同步，炮管会解析不到。

另外，合作者的 `cx_stage_1/2.catstruct` 里 `arm1` 写的是 `@cx_leg`（不是炮管），`cx_stage_3~5` 才用 `cx_cannon_stage.1/.2/peeled`。这与"完好态 arm1 是炮管"不一致，**需要向合作者确认是否有意为之**（很可能是 Catstructor 里没给参考猫挂炮管）。

### 26.4 切到新美术时的待办（给下一任/维护者）

1. 同步 `TerminatrixMod/swfs/cat_parts_cx.swf`（新部件在里面）与 `cat_parts.txt`；
2. 把 Stage1~5 换成 `@cx_*_stage.N`（映射见 `skin_stages_reference/*.catstruct`）；
3. Default 形态的 `arm1 @cx_cannon` 需改成新写法（新表里没有 `cx_cannon` 了）；
4. 向合作者确认 `arm1` 在阶段 1~2 到底该是炮管还是腿；
5. 拿到开炮动画名后，同时写进 `TX_PlasmaCannon_Fire` 与 `TX_Flamethrower` 的 `graphics.animation`。

### 26.5 动画占位

| 能力 | 当前 `animation` |
|---|---|
| `TX_PlasmaCannon_Fire` | `castspell` |
| `TX_Flamethrower` | `castspell`（本轮从 `blowFire` 改成与开炮一致） |

两处已经指向同一个名字，等合作者给出正式动画名，**同时替换这一行**即可。

---

## 27. 2026-11-25 23:30 合作者口径更正：七阶段确认 + 不动 miniboss pattern

### 27.1 七阶段：确认无误

合作者确认"算上完全没扒皮和完全扒皮一共七个阶段"，与 §26.2 的实现一致：

```
完好 → Stage1 → Stage2 → Stage3 → Stage4 → Stage5 → Stage6(完全扒皮) = 7
阈值   80%      60%      40%      20%      10%      5%
```

### 27.2 老版 Catstructor 的导出不再作为依据

合作者提示**老版本的 Catstructor 可能不适用**，所以 `skin_stages_reference/*.catstruct` 里的部件映射（尤其是 §26.3 里 `arm1` 写成 `@cx_leg` 的问题）**不能直接照搬**。

处理：Stage1~5 继续用原来的 C-800 数值部件；Stage6 只用双方部件表都有的 `@cx_*_peeled`。等拿到新版 Catstructor 导出（或合作者确认映射）再统一切换。

### 27.3 miniboss 形态的 pattern：已原样还原

维护者指出四个 miniboss 形态的 `pattern` 是狐已经调好的部分，不应轻易改动。经核对，我此前确实动了它们，现已**逐字还原**为狐留下的版本：

| 形态 | 当前 `pattern`（还原后） |
|---|---|
| Default | `move_then_do_priority [4 个变身, *TX_PlasmaCannon_Charge, *PheromoneCharm, *CircularSaw, *Flamethrower, attack]` |
| Lucy | `do_strict [*MCBlizzard]` / `[*MCFlamethrower]` / `[*MCStorm]`（三行轮换，未变） |
| Morana | `do_priority [*TX_PlasmaCannon_Charge, attack]` |
| Marshmallow | `do_all [*TX_PlasmaCannon_Charge, MarshmallowZealot, CloseConvert, attack]` |
| Alice | 两行 `do_all [*TX_PlasmaCannon_Charge, attack, PsychicChoke_Enemy(+PsychicCatBackflip)]` |

**为什么把 Charge 放回 pattern 是安全的**：`TX_PlasmaCannon_Charge` 自带 `AbilityEnabledOncePerRound 1` 与 `AbilityEnabledIfNotHasStatus TX_PlasmaCharged`——一轮只能蓄一次、且已充能时直接禁用。所以它同时出现在 pattern 和奖励回合轮换里**不会重复蓄力**；之前把它从 pattern 移出去属于多余改动。

### 27.4 本轮之后保留的结构性改动（仅此三项）

1. `bonusturn_pattern` + `round_end_bonusturn_pattern` → **`stacked_bonusturn_pattern`**（kind-1 的首选槽位，`Charge → Fire` 两格轮换）；
2. 五个形态的 `fallback_advances_pattern true`（修复轮换卡死）；
3. 五个形态的 `move_weights` 按原版四个 miniboss + Chainsaw 参照调整。

`pattern` 内容除 Stage6 注册与阈值外，不再改动。

---

## 28. 2026-11-25 23:40 开炮动画到位（`terminatrixCannonShoot`）

### 28.1 下载

再次 `git fetch origin`（**只下载**，无 commit/push），新增提交 `5f53470 chore(asset): 已炼制开炮动画`：

| 文件 | 变化 |
|---|---|
| `TerminatrixMod/swfs/catanis_cx.swf` | **新增 20834 字节**（动画 SWF） |
| `catanis_cx.fla` | 4376 → 190750 字节（真动画源） |
| `TerminatrixMod/presets/C_X_Norm.catstruct`、`C_X_Peeled.catstruct` | 删除 |

### 28.2 动画名

解压 SWF 后解析 tag 流（CWS → zlib → 跳过 RECT + 帧率/帧数字段），在 `_Append_CatTest`（296 帧）里拿到两个帧标签：

```
terminatrixCannonShootF
terminatrixCannonShootB
```

对应的 SymbolClass 是 `catanis_cx_fla.CannonShootF_1` / `CannonShootB_11`。

按原版猫动画惯例，GON 的 `graphics.animation` 写**基础名**，引擎按朝向补 `F`/`B`：

```
TX_PlasmaCannon_Fire  → animation terminatrixCannonShoot
TX_Flamethrower       → animation terminatrixCannonShoot   ← 与开炮同一个动画
```

### 28.3 swflist 需要登记新 SWF

`TerminatrixMod/swfs/swflist.gon.append` 原来只登记了 `cat_parts_cx.swf`，新动画 SWF 不会被加载。已补上：

```
game [
    cat_parts_cx.swf
    catanis_cx.swf
]
```

> 说明：这个文件位于 `swfs/` 目录下，但它是**纯 GON 文本列表**、不是 flash 资产；若维护者认为也算越界，回退只需删掉 `catanis_cx.swf` 这一行。

### 28.4 注意：新 SWF 还不在工作区

美术文件按红线**一个字节都没写**。`catanis_cx.swf` / `catanis_cx.fla` 目前只在 `origin/main` 里，需要维护者自己取下来（下载，不是修改）：

```
git checkout origin/main -- TerminatrixMod/swfs/catanis_cx.swf catanis_cx.fla cat_parts_cx.fla
```

（`cat_parts_cx.fla` 可选，只影响后续美术编辑）

**在 SWF 到位之前**，`terminatrixCannonShoot` 解析不到，开炮会退回默认动画——不会崩溃，但看不到新动画。

### 28.5 若动画仍不播

1. 检查 `<游戏目录>\Mewtator\mods\TerminatrixMod\swfs\catanis_cx.swf` 是否存在、大小 20834；
2. 若存在但不播，把 `animation` 改成精确标签 `terminatrixCannonShootF` 试一次（说明引擎不自动补朝向）；
3. 仍不播则看 `mod_logs\chainloader.log` 有没有 swf 加载失败记录。

---

## 29. 2026-11-25 23:50 同步新部件 SWF + 五阶段接线

维护者授权：**从仓库下载是允许的**（禁止的是修改与上传）。已把新美术下载进工作区并接好五阶段。

### 29.1 下载内容

| 文件 | 大小 | md5 |
|---|---|---|
| `TerminatrixMod/swfs/cat_parts_cx.swf` | 1485227 | `A320B4B2` |
| `TerminatrixMod/swfs/catanis_cx.swf` | 20834 | `5C299520` |
| `TerminatrixMod/cat_parts.txt` | 1350 | `8D68452D` |

### 29.2 `cx_cannon` 消失的连带修改

新部件表把 `cx_cannon`（完好炮管）删了，`leg` 槽变成：

```
cx_leg            = leg 1
cx_leg_peeled     = leg 2
cx_cannon_peeled  = leg 3
cx_leg_stage.1    = leg 4
cx_cannon_stage.1 = leg 5
cx_leg_stage.2    = leg 6
cx_cannon_stage.2 = leg 7
```

所以 Default 形态的 `arm1 @cx_cannon` → **`@cx_cannon_peeled`**（表里唯一可用的"完好炮管"部件；金属炮管本来就是无皮状态）。

### 29.3 五阶段接线（Stage1~5 改用 `@cx_*_stage.N`）

| 阶段 | head | body | tail | 耳朵 | 炮管 arm1 |
|---|---|---|---|---|---|
| 1 | `stage.1` | `cx_body` | `cx_tail` | ear1 `stage.1` | **不设置**（保持当前炮管） |
| 2 | `stage.2` | `stage.1` | `stage.1` | ear1 `stage.2` | **不设置** |
| 3 | `stage.3` | `stage.1` | `stage.1` | ear1 `peeled` / ear2 `stage.1` | `cannon_stage.1` |
| 4 | `stage.4` | `stage.2` | `stage.2` | ear1 `peeled` / ear2 `stage.2` | `cannon_stage.2` |
| 5 | `stage.5` | `stage.2` | `stage.2` | 双 `peeled` | `cannon_peeled` |
| 6（完全扒皮） | `peeled` | `peeled` | `peeled` | 双 `peeled` | `cannon_peeled` |

**有两处刻意不照抄 catstructor 导出**（维护者提醒老版 Catstructor 可能不适用）：

1. **阶段 1、2 不写 `arm1`**：参考文件里写的是 `@cx_leg`，但预览图里从完好处到完全扒皮，左臂一直是炮管形状；写 `@cx_leg` 会让炮管变成腿。保持不设置 = 沿用当前 `cx_cannon_peeled`。
2. **阶段 4 的 `leg1` 用 `@cx_leg_stage.2`**：参考文件写的是 `@cx_leg_peeled`，但那会让一条腿在第 4 阶段就跳到"完全扒皮"，第 5 阶段又和 `leg2 = stage.2` 不平衡。改成渐进更稳。

### 29.4 校验

写了个小检查：把两个数据文件里所有 `@cx_*` 引用（33 个）与 `cat_parts.txt` 的定义（33 条）比对——**全部能解析，无缺失、无冗余**；两个文件花括号 66/66、114/114 平衡。

### 29.5 需要同步进游戏目录的文件

| 文件 | md5 |
|---|---|
| `swfs/cat_parts_cx.swf` | `A320B4B2` |
| `swfs/catanis_cx.swf` | `5C299520` |
| `cat_parts.txt` | `8D68452D` |
| `data/characters/terminator.gon.append` | `EC90EE4E` |
| `data/abilities/terminator_abilities.gon.append` | `32BC8E95` |

### 29.6 下一场验证点

| 现象 | 结论 |
|---|---|
| 血量 80/60/40/20/10/5% 依次出现**六次外观变化**，最终是骨架 | 五阶段 + 第七阶段接线成功 |
| 完好态左臂**仍是炮管**（不是腿） | arm1 处理正确 |
| 炮管随阶段从 `cannon_stage.1` → `.2` → `peeled` 变化 | 炮管分级正确 |
| 某阶段外观错位/闪成别的部件 | 部件名对错了，按 §29.3 的表逐个核对 |

---

## 30. 2026-11-26 00:05 启动崩溃：新美术 SWF 无法加载（已回退）

### 30.1 现象

游戏启动即崩，两次（`crash_2026-11-26-00-05-{07,20}.txt`）。`debug.log` 显示崩在加载阶段：

```
Loading...
Adding new Mondo buffer
WARNING: EXTRA LARGE VERTEX BUFFER swfs/effects.swf ...
WARNING: EXTRA LARGE VERTEX BUFFER swfs/house_interstitials.swf ...
wrote crash log ...
```

**没有任何 GON 解析错误**。`chainloader.log` 里 DLL 加载、钩子安装、完整性检查全部正常。

### 30.2 崩溃点

```
RVA 0xA5448E   movzx ecx, word ptr [rax + r8]
               前置：mov r8,[rdi+0x10]（缓冲指针）
                     movsxd rax, edx（索引，来自 [rdi+8]）
               目标地址 0x00000245D9E92B9D，RAX=0xFFFFFFFF8D9E64FD
```

是一个**流读取器越界**：索引被 `movsxd` 符号扩展成负数，读到了垃圾地址。典型于"用错误的下标去查表"。

### 30.3 判断

- 两个新 SWF 的容器结构都是合法的：新 `cat_parts_cx.swf`（1485227）解析出 1443 个 tag、正常 End tag；`catanis_cx.swf`（20834）解析出 39 个 tag、正常 End tag。所以**不是文件损坏**。
- 更像是"部件索引/帧号超出了新 SWF 里 movieclip 的实际帧数"（`cat_parts.txt` 把 `head` 写到 `terminatrix.parts 7` 等），加载期构建部件表时越界。
- 由于无法在本机验证，先整体回退到能跑的版本。

### 30.4 回退内容

| 项 | 回退到 |
|---|---|
| `swfs/cat_parts_cx.swf` | HEAD 版（1238368，md5 `56641693`） |
| `cat_parts.txt` | HEAD 版（833 字节，含 `cx_cannon`，md5 `101BD520`） |
| `swfs/swflist.gon.append` | HEAD 版（只登记 `cat_parts_cx.swf`，md5 `9FCE2AC8`） |
| `swfs/catanis_cx.swf` | **从仓库与中转副本删除**（可从 origin/main 随时重新下载） |
| `TX_SkinPeel_Stage1~5` | 还原为 C-800 数值部件（1057~1062 / 1038 / 1037 / 1071 / 1072） |
| Default `arm1` | 还原 `@cx_cannon` |
| 开炮 / 喷火 `animation` | 还原 `castspell` / `blowFire` |

`TX_SkinPeel_Stage6`（完全扒皮）保留——它只用 `@cx_*_peeled`，旧部件表里也有，校验通过（19 个 `@cx_*` 引用全部可解析）。

### 30.5 下一步（下次接手）

要定位到底是哪个 SWF 或哪个部件越界，建议**一次只加一个**：

1. 先把 HEAD 版跑起来（本回退），确认能进游戏；
2. 只加入 `catanis_cx.swf` + swflist 登记，开炮动画改 `terminatrixCannonShoot` → 能进就说明动画 SWF 没问题；
3. 再单独换 `cat_parts_cx.swf` + `cat_parts.txt`（其余不动）→ 崩就说明问题在部件表/新部件 SWF，而不是动画；
4. 若部件 SWF 有问题，需要向合作者确认每个 `terminatrix.parts` movieclip 的实际帧数是否与 `cat_parts.txt` 里写的编号一致。

---

## 31. 2026-11-26 00:50 行为修正轮（Lucy 移动 / Morana 门禁 / 近战 / 魅惑）

### 31.1 实测（回退后这一版）

| 形态 | 表现 |
|---|---|
| Lucy | `Charge` → `MC 法术 + Fire` 轮换正常，但**一次 `DefaultMove` 都没有**（不走动） |
| Morana | `Charge` → `Fire`；主回合 `DefaultMove + BasicNecroRanged`；`RaiseTheDead` 满场 |
| Marshmallow | `MarshmallowZealot + Convert` ✓ |
| Alice | `BasicPsychicPull + PsychicChoke_Enemy(±Backflip)` ✓ |
| Default | 只有 `DefaultMove` / `PheromoneCharm` / `Charge` / `Fire`，**`TX_CircularSaw` 与 `BasicMelee` 都没出现** |

> `RaiseTheDead` 经维护者确认是**玩家死灵猫自己的被动**，与魅惑无关。

### 31.2 本轮改动

| 问题 | 处理 |
|---|---|
| Lucy 不走动 | `move_weights keep_distance_always_move` → **`keep_close_distance_always_move`**（原值在远处就认为"距离合适"，站着不动） |
| 近战完全不放 | `TX_CircularSaw` 补 **`is_basic_attack true`**（照 Dack 的 `THC_PoisonSwat`）；此前连 `BasicMelee` 都不触发 |
| Morana 复生/爬尸时机 | 维护者更正：**必须炸膛后才允许**。新增 `TX_Reanimate` / `TX_Gravecrawl`（`variant_of NCReanimate/NCGravecrawl` + `AbilityEnabledIfHasStatus TX_CannonBroken`），Morana 的 `pattern` 与虚拟技能改用它们 |
| 魅惑反伤到自己 | 魅惑原本是 `template melee_attack`（一次真实攻击动作），0 伤害的攻击仍会触发"被攻击反伤"类护甲。改为 **`template spell` + `type status_spell` + `cant_miss true`**，只施加状态、不走攻击判定 |

**Morana 的连带影响**：炸膛机制尚未实装 → `TX_CannonBroken` 永不出现 → 复生/爬尸在本版**一次都不会触发**，她只会用炮和普攻。这与维护者口径一致，等炸膛实装后自动解锁。

### 31.3 无法从日志证实的项

`debug.log` **只记录技能触发、回合、死亡**，没有伤害数值。所以"魅惑反伤"只能从数据路径推断（唯一可能：0 伤害的 `melee_attack` 仍算攻击）。若改完后她仍莫名掉血，需要额外信息（例如掉血时的时间戳与场上动作）。

### 31.4 下一场验证点

| 现象 | 结论 |
|---|---|
| Lucy 出现 `DefaultMove` | 移动权重生效 |
| Default 出现 `TX_CircularSaw` | `is_basic_attack` 是缺失项 |
| Default 仍只有 `DefaultMove` | 近战分支另有阻塞，需把圆锯提到 Charge/魅惑之前做可用性验证 |
| 魅惑后她不再掉血 | 模板改造有效 |
| Morana 只有炮 + 普攻 | 门禁正确（炸膛未实装） |

---

## 32. 2026-11-26 01:10 魅惑单体化 / Lucy 移动动词 / 近战取证

### 32.1 魅惑给自己上状态（已修）

`TX_PheromoneCharm` 上一版改成 `template spell` 时**漏了 `max_aoe 0`**，法术变成 AoE 且包含自己 → 给自己上魅惑 + 出现异常尖刺特效。

按原版 `MarshmallowConvert` 补齐（注意：这份才是正式版，旧 `MedicCat` 是废案，原版代码里直接注释着 `Bad miniboss. this needs to be redesigned.`）：

```
target { min_range 1; max_range 1; max_aoe 0 }
graphics { animation lickAttack; particle none }
damage_instance { damage 0; type spell; effects { Charmed 1 } }
```

`TakeExtraTurn 1` 与 `GenericDebuff 999` 按维护者"不要立即额外行动"的要求**没有采用**。

### 32.2 Lucy 不走动：动词问题，不是权重问题

实测日志里 Lucy 的回合**完全没有任何 `DefaultMove`**。原因：她的 `pattern` 用的是 `do_strict [...]`，这个动词**只施法、不移动**，所以无论 `move_weights` 怎么设都不会走。

已改为 `move_then_do_priority [*MCBlizzard]` / `[*MCFlamethrower]` / `[*MCStorm]`（保留三行轮换顺序）。

### 32.3 Default 近战仍不出现：本轮做可用性取证

日志里 Default 每回合都有 `DefaultMove`（她在移动），但 `TX_CircularSaw`、`BasicMelee` 一次都没出现。因为 `is_basic_attack` 补了也没用，所以**不是定义问题，而是"当下不可用"**（够不到目标时该技能被禁用）。

本轮把 `*TX_CircularSaw` 提到 `*TX_PlasmaCannon_Charge` 之前，目的有二：

1. 若它开始出现 → 之前只是优先级/评分问题，已解决；
2. 若仍不出现 → 说明她**从未进入近战距离**，下一步查目标选择（`AggroTargetIsCurrentTurn 1` 会让她追"当前行动者"，目标不停切换可能是来回跑的原因），或把圆锯改成 2 格短程验证。

**炮不受影响**：Default 的炮由 `stacked_bonusturn_pattern` 的 Charge/Fire 两格负责，主 pattern 只影响主回合。

---

## 33. 2026-11-26 01:30 近战生效 / 空放取证 / 额外回合 kind=2 / 动画隔离测试

### 33.1 近战终于出现

日志（01:29）里 turn 70/76/82/87/91/95 都出现了 `TX_CircularSaw`——把圆锯提到 Charge 之前就生效了，**此前是优先级/评分问题，不是技能定义问题**。Lucy 也开始有 `DefaultMove`（动词换成 `move_then_do_priority` 后）。

### 33.2 "空放"取证：`Target == Source` 不是打自己

曾怀疑她打自己脚下的格子，但统计整场日志的 `Target == Source` 条目：

```
181 次 NailFlurry2        ← 玩家 Thief 的正常攻击也是 self-tile
 13 次 MindCrack_EldritchVisage
  9 次 TX_PlasmaCannon_Charge / 9 次 Fire
  6 次 TX_CircularSaw
```

说明**这是日志的打印方式**，不代表命中自己。

"贴脸不放 / 空放"更可能是：

1. **伤害被精英合金甲吸收**——`damage 5 × multihit 2` 打上去没有可见数字，看着像空放；
2. **`max_aoe 1+bonus_melee_range`** 允许超出贴身的范围攻击。若 `bonus_melee_range` 偏大，她会在"够得着"但 AoE 覆盖不到的位置出手 → 真·空放。

**本轮已加 `min_range 1`**，强制必须存在相邻目标才允许出手。

### 33.3 额外回合：Tinkerer 通电后给她的是 kind=2

日志里出现 `kind=2`（分散奖励回合）的回合：18、33、41、49、56。因为她没有定义 `bonusturn_pattern`，kind=2 会回退到 `stacked_bonusturn_pattern`，于是额外回合里执行 Charge/Fire；在 Default 形态下甚至会执行 `TX_ShiftToMarshmallow` / `TX_ShiftToAlice`（**在额外回合里变身**），这大概是"感觉非常奇怪"的来源。

待维护者描述具体怪异点后再决定：是否给 kind=2 单独配一个 `bonusturn_pattern`（例如只允许 Cannon 的 Charge/Fire，不排变身）。

### 33.4 动画 SWF 隔离测试（远程排查第 2 步）

合作者修复了动画 FLA/SWF，本轮把 `catanis_cx.swf`（20834）重新接回：

- `swflist.gon.append` 加回 `catanis_cx.swf`；
- `TX_PlasmaCannon_Fire` 与 `TX_Flamethrower` 的 `animation` 都改为 `terminatrixCannonShoot`；
- **部件 SWF 不动**（仍是 HEAD 的 1238368），以便隔离：能进游戏 = 上次崩溃是部件 SWF 的问题。

**若启动再次崩溃**，说明是动画 SWF 导致的，回退只需：

```
rm <游戏目录>/Mewtator/mods/TerminatrixMod/swfs/catanis_cx.swf
```

并把 `swflist.gon.append` 恢复成只登记 `cat_parts_cx.swf`。

---

## 34. 2026-11-26 01:52 隔离测试结果：崩的是动画 SWF（`catanis_cx.swf`）

### 34.1 两次崩溃是同一个（确定性）

| | 00:05 那次 | 01:52 这次 |
|---|---|---|
| RVA | `0xA5448E` | `0xA5448E` |
| RAX / RDX | `0xFFFFFFFF8D9E64FD` / `0x8D9E64FD` | **完全相同** |
| 访问类型 | READ | READ |
| 阶段 | `Loading...` 之后 | 同左 |

寄存器一模一样 → **不是随机崩溃，是确定性的加载失败**。

### 34.2 隔离结论：动画 SWF 是元凶

01:52 这次测试**只加了动画 SWF**（部件 SWF 仍是 HEAD 的 1238368，`cat_parts.txt` 也没换），崩溃照旧。所以：

- ❌ `catanis_cx.swf`（20834）→ **加载即崩**
- ❓ 新部件 SWF（1077920/1485227）→ 目前**没有被单独验证过**，暂无证据说是它

（此前 00:05 那次两个都装了，所以当时无法区分；现在隔离出来了。）

### 34.3 最可能的原因：符号重复注册

解析 `catanis_cx.swf` 的 `SymbolClass` 标签：

```
catanis_cx_fla.CannonShootF_1     ← 新加的（开炮）
catanis_cx_fla.CannonShootB_11    ← 新加的
catanis_fla.AniBody_7             ← 基础 catanis.fla 的副本！
catanis_fla.AniLeg_6              ←
catanis_fla.AniTail_5             ←
catanis_fla.AniFace1_8            ←
catanis_fla.weapon_43             ←
catanis2_fla.AniLeg_3 / AniBody_4 / AniFace1_5   ← catanis2.fla 的副本
_Append_CatTest                   ← 测试用符号
```

它在 FLA 层面是 **`catanis.fla` 的分叉版**。当作独立 SWF 加进 `game [...]`，就会和已经加载的原版 `catanis.swf` **重复注册同名类** → 加载器在构建符号表时越界崩溃。

对照：`cat_parts_cx.swf` 能正常加载，因为它的符号是 MCPF 专用的 `_Append_CatXXX__MCPF__terminatrix.parts`，**不和原版冲突**。

### 34.4 需要向合作者确认

1. 这个动画 SWF 是打算**替换**原版 `catanis.swf`，还是**追加**到它上面？
2. 如果是追加：导出时应该**只保留新增符号**（`CannonShootF/B`），不要把 `catanis_fla.*` / `catanis2_fla.*` 一起拷进去；
3. 如果是替换：需要在 Mewtator 里用替换机制而非 `swflist` 新增；
4. `_Append_CatTest` 这个符号看起来是测试残留，正式版应去掉。

### 34.5 本轮回退

| 项 | 状态 |
|---|---|
| `swfs/catanis_cx.swf` | 从仓库与中转副本删除（可从 origin/main 重新下载） |
| `swfs/swflist.gon.append` | 只登记 `cat_parts_cx.swf`（md5 `9FCE2AC8`） |
| 开炮 / 喷火 `animation` | 回退 `castspell` / `blowFire` |
| `TX_CircularSaw` | **保留 `min_range 1`**（必须存在相邻目标才出手） |

---

## 35. 2026-11-26 02:20 当前状态速查（交接给狐）

> **本节是"现在到底是什么状态"的唯一入口。** 早期章节 §9~§17 是排查过程，结论多已作废，以本节为准。

### 35.1 当前生效的文件版本

| 文件 | md5 | 说明 |
|---|---|---|
| `data/characters/terminator.gon.append` | `56868534` | 五形态 AI、扒皮阈值 |
| `data/abilities/terminator_abilities.gon.append` | `DA4E55B3` | 炮、魅惑、圆锯、喷火、变身、扒皮 |
| `Terminatrix.dll` | `A7213324` | **含 turnkind 诊断探针**（见 §35.5） |
| `swfs/cat_parts_cx.swf` | `56641693` | 仍是 HEAD 的旧部件（五阶段未接） |
| `cat_parts.txt` | `101BD520` | 旧部件表（含 `cx_cannon`） |
| `swfs/swflist.gon.append` | `9FCE2AC8` | 只登记 `cat_parts_cx.swf` |

### 35.2 已验证通过（2026-11-26 02:12 那场日志）

- 五种形态都能开炮（`Charge → Fire` 两格轮换，分处不同回合，每轮各一次）
- 主回合排在奖励回合**之后**（`last_turn_is_main_turn true`）
- 近战 `TX_CircularSaw` 能放（turn 54/59/65/70/75）
- Lucy 会移动（主回合出现 `DefaultMove`）
- Morana 只有炮 + `BasicNecroRanged`
- 变身清中毒、变身链不回头
- 无崩溃（旧美术 + 未启用动画 SWF 时）

### 35.3 当前设计决定（均已确认）

1. **回合结构**：`round_end_bonus_turns 2` + `dispersed_bonus_turns 0` + `last_turn_is_main_turn true` → 每轮 2 个 `kind=1` + 1 个 `kind=0`（主回合最后）
2. **C-X 永远拿不到 `kind=4`**，`round_end_bonusturn_pattern` 是死代码，已全部删除；奖励回合统一用 `stacked_bonusturn_pattern`
3. **Charge 只出现在奖励回合轮换里**，主 `pattern` 不再有 Charge（否则主回合蓄能后，下一轮奖励回合的 Charge 被禁用 → 整轮空过）
4. **开炮层数**：开火清空全部层数，下次蓄力重新给 10 层
5. **变身清状态**：`PurgeAll` **不清 CSF 自定义状态**，所以充能跨形态保留（合作者要的，属难度旋钮）；中毒靠 `Cleanse 0`，玩家给的原版 buff 靠 `PurgeAll 1`
6. **魅惑**：`template spell` + `max_aoe 0`（单体）+ `cant_miss true`，只挂 `Charmed 1`，**不带** `TakeExtraTurn`（太强）
7. **复生 / 爬尸**：`TX_Reanimate` / `TX_Gravecrawl`（`variant_of` 原版），门禁 `TX_CannonBroken` → **炸膛后才可用**
8. **喷火器**：`variant_of Roast`（屠夫炙烤），同样门禁 `TX_CannonBroken`
9. **圆锯**：`template melee_attack`，`max_aoe 1+bonus_melee_range` + `min_range 1` + `multihit 2` + `damage 5`，动画 `doubleswat`
10. **移动权重**（对齐原版 miniboss）：Lucy `keep_close_distance_always_move`、Morana `keep_distance`、Marshmallow `keep_close_distance_always_move`、Alice `keep_distance`、Default `stay_close_always_move`
11. **五个形态都有 `fallback_advances_pattern true`**（不加会卡死在不可用的格子上）

### 35.4 未完成

| 事项 | 状态 |
|---|---|
| **炸膛** | **完全没实现**。`TX_CannonBroken` 永不出现 → 喷火 / 复生 / 爬尸全是死代码。需要 DLL：蓄力期每次受击 `TX_PlasmaCharged` −1，归零挂 `TX_CannonBroken`。**待维护者确认**：炮是永久损坏还是可修复？炸膛是否带爆炸伤害？ |
| 额外回合 `kind=2` | Tinkerer 通电后会给她 `kind=2` 回合，会回退到 `stacked_bonusturn_pattern`；Default 形态下会在额外回合里变身（观感怪）。待定是否单独配 `bonusturn_pattern` |
| 五阶段扒皮 | 部件已备好（`@cx_*_stage.N`），但新部件 SWF 未验证可加载，Stage1~5 仍是 C-800 数值部件 |
| 随机变身顺序 | 机制可行：`do_random [四个变身]` + 各自 `FormDone` 门控；当前是固定顺序 |
| 开炮 / 喷火动画 | 见 §35.6 |

### 35.5 上传前必做：拆探针

`src/turnkind_probe.cpp` + `include/turnkind_probe.h` + `dllmain.cpp` / `CMakeLists.txt` 的调用仍在，效果是每次 `Brain::BeginTurn` 往 `<mod>/turnkind.log` 写一行。它是排查回合 kind 用的，**正式版必须拆掉重编译**。

### 35.6 SWF 问题（已交给狐）

崩溃证据（确定性，两次寄存器完全一致）：

```
Faulting RIP: RVA 0xA5448E   （流读取：movzx ecx, word ptr [rax+r8]）
RAX = 0xFFFFFFFF8D9E64FD   RDX = 0x8D9E64FD   Access: READ
```

- **旧版 `catanis_cx.swf`（20834）**：`SymbolClass` 里带着 `catanis_fla.*` / `catanis2_fla.*` 的**副本**（它是 `catanis.fla` 的分叉），当独立 SWF 追加加载时与原版 `catanis.swf` 重复注册同名类 → 加载器崩。
- **新版 `catanis_cx.swf`（13799，commit `cca3d3b`）**：符号副本已清干净（只剩 `catanis_cx_fla.*`）✅，但**把 `_Append_*` 追加符号和帧标签 `terminatrixCannonShootF/B` 一起删了** → 不崩，但动画无法被引用。
- 需要的是：**新版的干净符号 + 旧版的 `_Append_*` sprite 与帧标签**，并且 `CannonShootB`（背面）要保留。
- 对照：`cat_parts_cx.swf` 能正常加载，因为符号全是 MCPF 专用前缀 `_Append_CatXXX__MCPF__terminatrix.parts`，不与原版撞名。

### 35.7 上传 / 同步 / 红线

- 上传流程见仓库根目录 **`GIT_UPLOAD_GUIDE.md`**（本地 `main` 落后远端，必须从 `origin/main` 开分支；`origin` 的 pushurl 是 `no_push_allowed`，要用显式 URL）
- 三段式同步：仓库 → 中转副本 `E:\游戏备份\Mewgenics备份\MOD\Mewtator\mods\TerminatrixMod`（AI 负责并校验 `diffs=0`）→ 游戏目录（维护者自己 `cp`）
- **红线不变**：不 commit / 不 push / 不改 remote；不改 `csp/`、`TerminatrixMod/swfs/`、`*.fla` 的内容（只允许**下载**）







---

## 36. 2026-11-26 SWF 问题收尾：证据链、手术方案与测试包（狐）

### 36.1 证据链（均经二进制取证）

- 美术报告：Gemini 3.8f 试图**手写 SWF** 结果写炸。仓库里提交的 `catanis_cx.fla`（190540B）**本身被截断 54 字节**（中央目录声明 0x2e86c，实际文件止于 0x2e84c），unzip 可补偿读取——应该就是手写事故现场。**内容尚全**：`TerminatrixAnim @Kernschmelze/CannonShootF.xml`（419KB）+ `CannonShootB.xml`（438KB）+ 载体时间轴 `_Append_CatTest.xml`（20 帧块、双标签 terminatrixCannonShootF/B）全在。**美术需重新补提交完整 FLA。**
- 旧版 `catanis_cx.swf`（20834B，5f53470）：结构完整，sprite29(296f) 带双标签；SymbolClass 12 条 = 3 条关键（`_Append_CatTest`(29) / `catanis_cx_fla.CannonShootB_11`(28) / `catanis_cx_fla.CannonShootF_1`(25)）+ **9 条撞名副本**（`catanis_fla.*`×5、`catanis2_fla.*`×3、weapon）→ 与原版 2d_catanis 重复注册 → 加载即崩（§34 的确定性崩溃）。
- 新版（13799B，cca3d3b "删了导出字段"）：**整个 296f 双标签时间轴被删**（只剩 93f 的 CannonShootF 单精灵），CannonShootB 没了，零帧标签 → 不崩但动画引用不到。
- `_Append_CatTest` **不是测试残留**：MCPF 文档明确 `_Append_<目标>` 前缀 = 把该精灵的帧追加进原版目标时间轴；引擎 Mewgenics.exe 内存在 "CatTest" 字符串（数据键区，与 PlayVoice/alt_animations 相邻）。它是把开炮动画接进原版猫主时间轴的绑定。
- 官方示例 game_intro.swf 用 `game_intro_fla.*` 类名自由加载 → 只要**类名不撞名**，追加 swf 就是安全的。
- swflist 机制（MCPF 文档）：`game [ 文件.swf ]` = 追加注册，非替换。

### 36.2 手术方案（已执行，产物未进仓库）

按维护者指示"动 SWF 前必须本地备份"：原件只读（git 对象 + 临时目录 pristine 副本），产物另存。

`catanis_cx_patched.swf`（21075B，md5 `82A8977402C42779E3F8D6BC2290219E`）= 旧版 + SymbolClass 手术（删 9 条撞名绑定，保留 3 条关键绑定），其余字节不动。已验证：12 精灵、296f 双标签时间轴、zlib/头部完整。位置：临时目录 `C:\Users\23873\AppData\Local\Temp\swfix\`（含 old/new/pristine 与全部脚本）+ **中转副本 swfs/catanis_cx.swf**。仓库 swfs/ 未动（美术领地红线）。

`swflist.gon.append` 仅在中转副本改为登记 `cat_parts_cx.swf` + `catanis_cx.swf`（仓库未动）。

`data/abilities/terminator_abilities.gon.append`：`TX_PlasmaCannon_Fire` 动画指回 `terminatrixCannonShoot`（喷火器保持 blowFire，隔离变量）。

### 36.3 测试协议（维护者执行）

```bash
cp "E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod/swfs/catanis_cx.swf" "C:/Program Files (x86)/Steam/steamapps/common/Mewgenics/Mewtator/mods/TerminatrixMod/swfs/"
cp "E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod/swfs/swflist.gon.append" "C:/Program Files (x86)/Steam/steamapps/common/Mewgenics/Mewtator/mods/TerminatrixMod/swfs/"
cp "E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod/data/abilities/terminator_abilities.gon.append" "C:/Program Files (x86)/Steam/steamapps/common/Mewgenics/Mewtator/mods/TerminatrixMod/data/abilities/"
```

| 观察 | 含义 | 动作 |
|---|---|---|
| 加载不崩 + 开炮播放新动画 | 全链路通 | 收工；把 patched swf 交美术采纳或按 36.4 重导出 |
| 加载不崩 + 开炮无动画/旧动画 | `_Append_CatTest` 追加或标签解析未生效 | GON 动画名试 `terminatrixCannonShootF`（后缀规则待实证）；再不行查加载器追加逻辑 |
| 加载仍崩（同 RVA 0xA5448E） | 撞名不止 SymbolClass（DoABC 类存根） | 产物 v2：连同 DoABC 标签一起剥掉（脚本在同目录，改一行） |
| 任何异常 | — | 回退：`rm <游戏目录>/.../swfs/catanis_cx.swf` + 恢复 swflist（仅 cat_parts）+ abilities 动画回 `castspell` |

### 36.4 给美术的正式修法（两条路，任选）

1. **采纳手术版**：直接把 `catanis_cx_patched.swf` 当正式文件（内容与旧版一致，仅去掉撞名绑定）。
2. **从 FLA 正确重导出**：源完整（含 F/B 与标签）。导出要求——保留 `_Append_CatTest` 与两个 CannonShoot 的类绑定（命名空间用 `catanis_cx_fla.*`）；**绝不导出任何 `catanis_fla.*` / `catanis2_fla.*` 名字**；CannonShootB 必须在场；帧标签 terminatrixCannonShootF/B 必须在时间轴上。另外**重新补提交完整 FLA**（现仓库副本截断 54 字节）。

---

## 37. 2026-11-26 上游 20a700e 评估与追加机制定论（狐，交接给肥鱼）

### 37.1 新提交 20a700e "_Append_Terminatrix" 的解剖

美术改用**正规 Flash 导出**（20180B，md5 `748B0F4B`），质量大幅好转：

- sprite27(296f) 带双标签 `terminatrixCannonShootF/B` ✓
- `CannonShootB_11` 在场 ✓
- 全部类名在 `catanis_cx_fla.*` 命名空间，与原版 `catanis_fla.*`/`catanis2_fla.*` **零撞名** ✓

唯一问题：296f 时间轴的绑定名从 `_Append_CatTest` 改成了 **`_Append_Terminatrix`**——见 37.2，这个名字是无效的。

### 37.2 追加机制定论（gpak 实证，勿再猜）

- **原版 `2d_catanis.swf` 自身的符号名表里就有 `_Append_CatTest`**（gpak 明文区 0xe25771d9 / 0xe258400d，与 LiquidMetalSpearF/B、c_uziShootF/B、VictoryF/B 等原版动画符号并列）；bosses3.fla 系另有 `_Append_FetusNoJar`，同一惯例。即：**`_Append_<原版时间轴绑定名>` = 把帧追加进该时间轴**，猫主时间轴的绑定名是 **CatTest**（引擎 exe 的 catquotes/PlayCatTalkAnimation 字符串区亦有其名）。`_Append_Terminatrix` 的目标时间轴不存在 → 追加落空、动画永远挂不上。
- `alt_animations`（56 处）= **情景标签重映射**（`[[idle dopeyIdle]] [walk zombieWalk]`），把 idle/walk/dying 等情景指到时间轴上的另一个标签；与 swf 加载无关，不是本问题的机制。
- F/B 后缀：原版动画符号与标签成对出现 F/B（正面/背面），GON 里用**不带后缀的基础名**（引擎按朝向解析后缀）——`animation terminatrixCannonShoot` 写法正确，若实测不解析再试显式 `terminatrixCannonShootF`。

### 37.3 测试包已更新（中转副本 swfs/）

| 文件 | md5 | 角色 |
|---|---|---|
| `catanis_cx.swf` | `57C82CBE` | **首选**：美术 20a700e Flash 导出 + 绑定名改回 `_Append_CatTest`（20552B，仅动 SymbolClass 一个名字，其余字节原样） |
| `catanis_cx_fallback_oldfork.swf` | `82A89774` | 后备：旧 fork（5f53470）手术版（删 9 条撞名绑定），美术更早的美术版本 |
| `swflist.gon.append` | — | 只登记 `cat_parts_cx.swf` + `catanis_cx.swf`，不变 |

`TX_PlasmaCannon_Fire` 动画已指 `terminatrixCannonShoot`（md5 `8E11009D`）。测试协议与回退见 §36.3（cp 命令相同；若首选不行，`cp catanis_cx_fallback_oldfork.swf catanis_cx.swf` 换候选再测）。本地原件与全部手术脚本在 `C:\Users\23873\AppData\Local\Temp\swfix\`（维护者指示：动 SWF 前必备份，原件只读、产物另存——已遵守）。

### 37.4 给美术的反馈（需转达）

1. Flash 导出路线是对的，但绑定名必须是 **`_Append_CatTest`**（原版猫主时间轴的真名），不是 `_Append_Terminatrix`——可直接采纳补丁版 `57C82CBE`，或在 FLA 里把该 MovieClip 的链接名改回后重导出。
2. **FLA 仍然被截断**：仓库里 `catanis_cx.fla` 现在 190558B，中央目录声明止于 0x2e87e，实际文件止于 0x2e85e，**短 32 字节**（上次短 54）——本机文件或上传管线有问题，需重新补提交完整文件。
3. 测试通过后的正式化：中转副本里的 `57C82CBE` 可直接当正式文件，无需美术再导出。

### 37.5 上游同步提醒

本地 `main` 现落后 `origin/main` **11 个提交**（HEAD 7e729de → 远端 20a700e）。上传按 `GIT_UPLOAD_GUIDE.md` 流程：从 `origin/main` 开分支，勿直接在本地 main 上叠提交。

---

## 38. 2026-11-26 02:45 回退锚点定位与 SWF 候选核验（肥鱼）

> 维护者要求："定位上一个不会导致游戏崩溃的版本，有需要就回退"。**结论：现在不需要回退。** 游戏目录仍停在 02:12 那场实测无崩的状态；狐 02:33~02:37 的测试包只在中转副本，从未进过游戏目录。本节把"锚点"和候选核验结果固化，下一任不必重做。

### 38.1 崩溃时间线（crash_*.txt + 日志实证）

| 时间 | 现场 | 结果 |
|---|---|---|
| 00:05:07 / 00:05:20 | 新部件 SWF + 旧 fork 动画 SWF 同时在场 | 启动崩，RVA `0xA5448E` |
| 01:52:00 | **只**加动画 SWF（旧 fork 20834B），部件 SWF 仍是 HEAD | 启动崩，同 RVA、同寄存器 |
| 02:12（最后一场） | 动画 SWF 已删 | **无崩溃** |

- `crash_*.txt` 最新一份是 01:52:00，之后没有新的；`debug.log` / `chainloader.log` / `turnkind.log` 全部停在 02:12 → 02:12 之后游戏没再启动过，"现在游戏里是什么"只看游戏目录即可，不用猜。
- 也就是说：这一轮 SWF 改动**还没有被实战检验**，不是"又崩了所以回退"。

### 38.2 回退锚点 A（最后一个不崩的版本）

| 文件 | md5 | 说明 |
|---|---|---|
| `swfs/swflist.gon.append` | `9FCE2AC8` | 只登记 `cat_parts_cx.swf`（= git HEAD 版） |
| `swfs/cat_parts_cx.swf` | `56641693` | 1238368B，= HEAD blob `8055ea85` |
| `cat_parts.txt` | `101BD520` | 旧部件表（含 `cx_cannon`） |
| `data/abilities/terminator_abilities.gon.append` | `DA4E55B3` | `TX_PlasmaCannon_Fire` 的 `animation castspell` |
| `data/characters/terminator.gon.append` | `E45D8E81` | 01:12 版 |
| `swfs/catanis_cx.swf` | — | **不存在** |

注意：

1. 这套状态**只存在于游戏目录**（02:12 那场跑的就是它）。`git HEAD` 的数据文件比它旧得多（HEAD 的 abilities 8815B、characters 14814B），**别用 `git checkout` 回退数据文件**，那会把 11 个提交之后的工作全部丢掉；数据侧要回到锚点 A 只需改下面第 3 点那 7 行。
2. 仓库当前相对锚点 A 只多一处**未实测**改动：`data/characters/…` 6 行，主 `pattern` 里删掉 `*TX_PlasmaCannon_Charge`（= §35.3.3"Charge 只留在奖励轮换"），不在加载路径、与崩溃无关。**（2026-11-26 03:23 已实测通过，见 §39.1）**
   - 开炮 `animation` 的接线（`castspell` → `terminatrixCannonShoot`）已于 03:00 **按维护者要求回退**，仓库 abilities 现与锚点 A 的 `DA4E55B3` 字节一致；接线版单独存在测试包备份里（`terminator_abilities.gon.append.testpack`，`8E11009D`），做 SWF 动画测试时再换。
3. 更正 §35.1 一处：那张表把 characters 记成 `56868534`，但该文件 02:13 才写入，**02:12 实测用的是 `E45D8E81`**。

### 38.3 仓库 / 中转 / 游戏目录对照（逐文件 md5 实测）

| 位置 | 内容 |
|---|---|
| 仓库 `TerminatrixMod/` | 锚点 A 的 swf 层 + 上面第 2 点两处新数据（效果：不崩，但开炮动画名引用不到） |
| 中转副本 | **= 仓库 + 恰好 3 个差异**：`swfs/catanis_cx.swf`（`57C82CBE`）、`swfs/catanis_cx_fallback_oldfork.swf`（`82A89774`）、`swfs/swflist.gon.append`（`CBCA86C4`，多一行 `catanis_cx.swf`）。其余文件逐字节相同 |
| 游戏目录 | **= 锚点 A**，没有 `catanis_cx.swf` |

一句话：**整目录从"中转"同步 = 上测试包；从"仓库"同步 = 上锚点 A。两个源别搞混。**

> **2026-11-26 02:55 状态变更（维护者决定"先测无崩版、测完提交 git 再测 SWF"）**：中转副本已同步成 = 工作区（26 个文件逐字节一致，`diffs=0`），也就是**中转现在放的是无崩版**；狐的测试包整体挪到 `E:\游戏备份\Mewgenics备份\MOD\_swf_testpack_2026-11-26\`（不在 `mods/` 下、不参与加载），内含两个候选 SWF、测试用 `swflist.gon.append.testpack` 和一份 `README.txt`（恢复命令写在里面）。§38.5 已按新位置更新。
> **03:00 追加**：开炮 `animation` 按维护者要求回退成 `castspell` 后，中转仍与仓库 `diffs=0`；测试包目录新增接线版 `terminator_abilities.gon.append.testpack`（`8E11009D`），README 同步更新。

### 38.4 狐的两个候选：独立反编译核验（只读、字节级）

| 候选 | 核验结果 |
|---|---|
| 上游 20a700e `748B0F4B`（20180B） | 37 个顶层 tag；SymbolClass 11 条全在 `catanis_cx_fla.*`，零撞名；sprite27 = 296 帧、双标签 `terminatrixCannonShootF/B`；`CannonShootB_11` 在场。唯一毛病：绑定名 `_Append_Terminatrix`（原版没有这个时间轴）→ 追加落空 |
| **中转首选 `57C82CBE`**（20552B） | 与上游**反编译体只差 1 个 tag**：SymbolClass 314→310B，`_Append_Terminatrix` → `_Append_CatTest`；其余 36 个顶层 tag 逐字节相同。体积 20180→20552 只是 zlib 重压缩；头部声明 54434 = 8 + 解压体 54426，**补丁是正确重建的**。狐"只改一个名字"属实 |
| 中转备用 `82A89774`（21075B） | 旧 fork `5f53470` 只把 SymbolClass 从 12 条裁到 3 条（312→85B），296 帧双标签与 `CannonShootB_11` 都保留，9 条 `catanis_fla.*` / `catanis2_fla.*` 撞名绑定已去掉。属实 |
| cca3d3b `9923E7D8`（13799B） | 符号干净、零撞名，但只有 93 帧单精灵、**无帧标签、无 CannonShootB** → 引用不到（与 §36.1 一致） |

**仍未证实**：这两个候选**都没有被游戏真正加载过**——唯一加载过的动画 SWF 就是崩掉的 20834。"删撞名就不崩"是从崩溃现场推出来的，不是实测。下一场仍按"崩了就回退"打，别把这条当结论。

### 38.5 下一场测试协议（比 §36.3 多一步隔离）

维护者执行。先只验"加载"，再验"动画"，出问题能直接定位是哪一层：

```bash
GAME="C:/Program Files (x86)/Steam/steamapps/common/Mewgenics/Mewtator/mods/TerminatrixMod"
STG="E:/游戏备份/Mewgenics备份/MOD/Mewtator/mods/TerminatrixMod"
BK="E:/游戏备份/Mewgenics备份/MOD/_swf_testpack_2026-11-26"

# 第 1 步（只验加载）：swf + swflist（从备份目录取，mods 里放的是无崩版）
cp -p "$BK/catanis_cx.swf"                  "$GAME/swfs/catanis_cx.swf"
cp -p "$BK/swflist.gon.append.testpack"     "$GAME/swfs/swflist.gon.append"
```

| 观察 | 动作 |
|---|---|
| 能进游戏 | 撞名理论成立，走第 2 步 |
| 仍崩（同 RVA `0xA5448E`） | 回退（见下）后 `cp -p "$BK/catanis_cx_fallback_oldfork.swf" "$GAME/swfs/catanis_cx.swf"` 再测 |
| 换备用还崩 | 撞名不止 SymbolClass（DoABC 类存根），按 §36.3 最后一行做 v2 |

```bash
# 第 2 步（只验动画）：换成接线版 abilities（仓库/中转里是回退后的 castspell 安全版）
cp -p "$BK/terminator_abilities.gon.append.testpack" "$GAME/data/abilities/terminator_abilities.gon.append"
```

- 开炮播新动画 → 全链路通，`57C82CBE` 可直接当正式文件（§36.4 第 1 条）。
- 不播也不崩 → 先试显式 `terminatrixCannonShootF`，再查追加机制（§36.3 判读表）。

别只复制 `swflist.gon.append` 而不复制 swf：登记了不存在的文件，加载期可能直接报错。

**回退到锚点 A（两条命令）**：

```bash
rm "$GAME/swfs/catanis_cx.swf"
cp -p "E:/GameProject/ModCoding/mewgenics-terminatrixMod/TerminatrixMod/swfs/swflist.gon.append" "$GAME/swfs/"
```

崩只发生在加载期，删掉 swf + 恢复 swflist 就够了；如果第 2 步已经换成接线版 abilities，再把仓库版覆盖回去（仓库版现在就是 `castspell`，等于 02:12 的字节）：`cp -p "$STG/data/abilities/terminator_abilities.gon.append" "$GAME/data/abilities/"`。

### 38.6 上游提醒（补 §37.5）

`origin/main`（20a700e）的 `swfs/cat_parts_cx.swf` 是 **1077920B 的新部件 SWF**，配套的是新 `cat_parts.txt`；这一对**从未单独验证过**（00:05 那次崩溃它也在场）。它的 swflist 只登记 `cat_parts_cx.swf`，所以从上游开分支不会立刻触发 01:52 那种崩，但**上游 ≠ 安全版本**；上传时 swf 层保持 HEAD（锚点 A）更稳。

---

## 39. 2026-11-26 03:23 无崩测试通过：本轮观察与决定（ADK 实测，肥鱼整理）

### 39.1 测试版本与结果

| 项 | 值 |
|---|---|
| swf 层 | 锚点 A：`swflist` 仅 `cat_parts_cx.swf`，无 `catanis_cx.swf` |
| `data/characters/…` | `56868534`（6 行删 Charge 的新版） |
| `data/abilities/…` | `DA4E55B3`（`animation castspell`，与锚点 A 字节一致） |
| `Terminatrix.dll` | `A7213324`（含 turnkind 探针） |

- **无崩溃**：`crash_*.txt` 最新仍是 01:52；本场 47 个 `BEGIN TURN`，日志止于 C-X 回合的 `END TURN`。
- §38.2 记的"characters 6 行未实测"**已验**：本场跑的就是它，进游戏、开炮（旧动画）、形态切换都正常。
- 本场 C-X 把玩家 4 只猫全部打死（`character died` ×4，全部 `killed by C-X`），可作难度样本。

### 39.2 行为观察（逐回合）

- 每轮 C-X 3 个回合，顺序稳定：`Charge` → 走位/形态技 → `Fire`；`Fire` 固定在该轮最后一手。
- `TX_PlasmaCannon_Fire` 是 `cantrip true`（不占回合），所以 Lucy 形态会出现"形态技 + 开炮"同一回合（#7 `MCBlizzard`、#14 `MCFlamethrower`）；Marshmallow 形态则是单独一回合 `Fire`（#42/#45），因为那一手没有别的可用动作。
- 额外回合（`kind=2`，Tinkerer 通电）里开了一炮（#39），之后轮换从 `Charge` 重启 → §33.3 的已知问题在本场复现一次。
- 形态循环与寿命：`#5 ShiftToLucy` → `#15 TX_ShiftToTrueCX`（在**别人**的回合里触发）→ `#19 ShiftToMorana` → `#35 TX_ShiftToTrueCX` → `#36 ShiftToMarshmallow`。机制对上：变身给 `Brace 25`，每次受击 `RemoveStatusStacks Brace 1`，护盾归零触发 `UseAbilityWhenOutOfStatus { status Brace → TX_ShiftToTrueCX }`。Alice 本场没轮到。
- Morana 形态只有 `BasicNecroRanged` + 炮：`TX_Reanimate` / `TX_Gravecrawl` 都带 `AbilityEnabledIfHasStatus TX_CannonBroken`，炸膛未实现 → 永远不可用。**不是优先级问题**（修正 ADK 原来的猜测）。

### 39.3 ADK 本轮确认的设计口径（人话版见 `C-X_STATUS.md`）

1. **变身清状态**：`Cleanse 0` + `PurgeAll 1` + `Brace 25`。理由是实测里 Jester 类强化会让猫带毒，C-X 变猫后吃毒，四个形态没走完就被毒死；副作用是玩家减益也被清，属难度旋钮，待合作者反馈。
2. **数值**：七围全 5、`health 500`，对齐基础 miniboss（原来数值太高打不过）。
3. **Morana 两技能**：等炸膛，或去门禁，二选一，待定。
4. **蓄力/开炮节奏**：维持现方案（蓄力与开炮分处两回合、主回合收尾）；剩余怪点 = 额外回合多打一炮。
5. **待与合作者定**：炮的预警/规律/眩晕三选一；纳米机械参考牧师被动，优先级低。

### 39.4 文档与称呼

- `C-X_STATUS.md` 已按 ADK 要求改成给 Kernschmelze 看的"人话版"：删掉本机路径、日志路径等敏感信息，只留崩溃点、已知问题、未实现项与本轮设计说明；称呼统一为 **ADK** / **Kernschmelze**。
- 技术细节仍以本文件为准（§35 状态、§38 回退锚点、本节测试结论）。

### 39.5 补充：近战锯两方案与喷火器口径（ADK 03:35 追认）

- **近战锯 `TX_CircularSaw`**：两套方案都留着（§25.5），**当前生效的是"两段重击"版**——`multihit 2`、`damage 5`、`max_aoe 1+bonus_melee_range`、`is_basic_attack true`，占位动画 `doubleswat`（与 Dack `THC_PoisonSwat` 同款）。备选是"链锯连续挥砍"版（`wp_Chainsaw` 式 `multihit 5~8` + `Cleave 25%`，动画参考 `weaponpoke`）。切换只改这一段数据；两套都不挂 Bleed/Poison。**ADK 的动画建议：参考 Dack 的近战（两下重击节奏）**——现在的占位动画已经是 `doubleswat`，方向一致。
- **喷火器 `TX_Flamethrower`**：`variant_of Roast`（原版屠夫"炙烤"），`max_aoe 3` / `damage 5` / `Burn 2`，动画 `blowFire` + `FireBlastMedium`，门禁 `TX_CannonBroken`（§24.2）。
- 两条都已写进 `C-X_STATUS.md` §3.5 / §3.6，供 Kernschmelze 定动画方向。
