# Butch Jobs 更新适配 TODO

> 基准版本：`Mewgenics.exe v1.1.21239`
> 目标版本：`v1.2 (Butch Jobs)` 正式版合入后

### 1. 清理 `mcpf_transform_patch`

- [ ] 确认 `MewCatPartFramework` 已更新并内置 `CatPartsTransform` 的 `@part` 解析补丁。
- [ ] 从 `TerminatrixMod/CMakeLists.txt`、`src/dllmain.cpp` 中移除 `mcpf_transform_patch.cpp` / `mcpf_transform_patch.h` 及 `InitMCPFTransformPatch` 调用。
- [ ] 提高 `TerminatrixMod/description.json` 中 `requirements` 的 `MewCatPartFramework` 最低版本号至包含该补丁的版本。

### 2. 重抓 `src/dllmain.cpp` 中的 RVA 与特征

以下特征均从 `Mewgenics.exe v1.1.21239` 实测提取（`??` 为重定位/相对偏移通配）：

| 符号 / 用途                                                                     | v1.1 RVA                           | 字节特征 (AOB) / 定位特征                                                                                                                                                                                                                       |
| ------------------------------------------------------------------------------- | ---------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Equipment::IsQuestItem`                                                        | `0x2DDFE0`                         | `40 53 48 83 EC 40 48 8B D1 48 8B 0D ?? ?? ?? ?? 48 81 C1 B8 05 00 00 48 83 C2 08 E8`<br>逻辑特征：取全局表 `+0x5B8`，将 `item + 0x08`（物品 ID `std::string`）传入查询函数。                                                                   |
| `IsQuestItem` 出征前检查调用点<br>（`Hook_Equipment_IsQuestItem` 返回地址校验） | 调用 `0x34DD36`<br>返回 `0x34DD3B` | `48 8B 3B 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 0A 8B 47 50 C1 E8 0C A8 01 74 2D 48 83 C3 08 48 3B DE`<br>返回地址为匹配起始 `+0x0B`（紧跟 `call` 指令后的 `test al, al`）；后接 `mov eax, [rdi+0x50]; shr eax, 0x0C; test al, 1` 检查未装备标志位。 |
| `std::string::ctor(const char*)`                                                | `0x52AF0`                          | `40 53 48 83 EC 20 33 C0 0F 57 C0 0F 11 01 48 89 41 10 48 8B D9 48 89 41 18 49 C7 C0 FF FF FF FF 49 FF C0 42 38 04 02 75 F7 E8`                                                                                                                 |

- [ ] 核对 `TX_Cannon_OnDamage` 中的结构体偏移：`DamageReport + 0x14`（hpDmg）、`+ 0x18`（shieldDmg）、`self + CSF_INSTANCE_COUNTER (0x5c)`。

### 3. 重抓 `src/steven_tenth_slot.cpp` 中的 RVA 与结构体偏移

- [ ] 使用文件中已有的 `SIG_*` 字节特征重新定位全部 15 个函数 RVA（`SIG_QUEUE`、`SIG_PROMPT`、`SIG_ALLOC`、`SIG_THUNK`、`SIG_CONTAINS`、`SIG_ASSIGN`、`SIG_STRCOPY`、`SIG_VECEMPLACE`、`SIG_GETBUTTON`、`SIG_HIDEBUTTON`、`SIG_BUILDER`、`SIG_FACTORY`、`SIG_GRID`、`SIG_BEATBOSS`）以及 `fnStrCtor`。
- [ ] **重点核对结构体偏移**（Butch Jobs 新增了模式进度数据，极可能改变布局）：
  - 全局管理器指针（原 `0x13DAC30`）及 `+0x5A8` -> `GlobalProgressionData`。
  - `GlobalProgressionData` 内部偏移：原 `+0x440`（Act 3 难度）、`+0x44C`（T3 最高通关难度）、`+0x458`（incoming boss id）、`+0x480`（当前战斗难度）、`+0x4A0`（已击败 boss 列表 `std::vector<std::string>`）。
  - `glaiel::Button` 内部偏移：原 `+0xF0`（点击闭包）、`+0x2F0`（按钮状态）、`+0x300 / +0x320 / +0x340 / +0x380`（状态帧标签）。
  - `page + 0x18 -> +0x40`（`panel` 指针）及 `std::_Func_impl_no_alloc` 大小（`0x40`）与虚表布局。

---

## 三、CustomStatusFramework (`csf_core.dll`) 应对与 Plan B

C-X 目前依赖 `custom_statuses.gon` 中的 7 个自定义状态：

- **6 个纯标记状态**（无自定义 C++ 行为，仅作 `AbilityEnabledIfHasStatus` / `NotHasStatus` / `UseAbilityWhenOutOfStatus` 闸门）：`TX_CannonBroken`、`TX_CannonArmed`、`TX_FormDone_Lucy`、`TX_FormDone_Morana`、`TX_FormDone_Marshmallow`、`TX_FormDone_Alice`。
- **1 个带自定义回调的状态**：`TX_PlasmaCharged`（通过 `slot 67` `OnReceivedDamageReport` 绑定 `TX_Cannon_OnDamage` 实现受击掉层与归零移除）。

应对顺序：

- [ ] **首选（上游更新）**：检查 `CustomStatusFramework` 仓库是否已发布 1.2 兼容版 `csf_core.dll`，若已发布则直接替换，并核对 `include/csf_core_api.h` 是否有 API/偏移变更。
- [ ] **Plan B1（自行修补 `csf_core.dll`，改动最小）**：若原作者未及时更新，从 GitHub 拉取 `CustomStatusFramework` 源码，基于 `v1.1` ↔ `v1.2` BinDiff 更新其内部 RVA / 虚表槽位，自行编译 1.2 版 `csf_core.dll` 随 Mod 打包。优点是 C-X 的 `.gon` 和 `dllmain.cpp` 状态逻辑完全不用改。
- [ ] **Plan B2（彻底脱离 CSF，由 `Terminatrix.dll` 自接管）**：若 `csf_core` 改动过大短期修不动，则剥离 `csf_core.dll`，在 `Terminatrix.dll` 中自行实现两件事：
  1. 克隆注册这 7 个 `StatusDef`（6 个基于 `Ammo` / `T2CopyCatInternal` 的纯标记状态 + `TX_PlasmaCharged`）；
  2. 直接 Hook `TX_PlasmaCharged` 对应类虚表的 `slot 67`（`StatusOnTakeHealthOrShieldDamage`）及移除逻辑，替代 `TX_Cannon_OnDamage`。

---

## 四、数据、配置与新模式兼容性验证

- [ ] **更新版本声明**：更新 `TerminatrixMod/modinfo.gon` 中的 `requires_version`（并确认 `Mewjector` / `Mewtator` 已适配 1.2）。
- [ ] **数据冲突排查**：
  - 核对 `data/house_boss_info.gon.append`（`act 3 / index 4`）是否与 1.2 新增 Boss 冲突。
  - 核对 `data/events/quest_events.gon.merge`（`Quest_Volcano`、`Quest_Orb`）和 `audio/combat_sfx.gon.merge` 与原版新版文件的合并结果。
- [ ] **Butch Jobs 模式边界测试**：
  - 确认完成/失败一局 Butch Job 时，`data/adventure_progression_unlocks.gon.append` 中的 `complete_adventure anywhere` / `fail_adventure anywhere` 不会误触发主线 C-X 解锁。
  - 确认 `C800Collar` / `CXCollar` 在 Butch Jobs 随机池中的行为及 `Hook_Equipment_IsQuestItem` 逻辑是否正常。
