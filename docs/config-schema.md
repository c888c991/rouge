# 配置表结构与校验规则

所有配置表位于 `Config/Data/`，UTF-8 编码，第一行为表头。表头必须与 `Source/Rouge/Public/RougeTypes.h` 中的结构体字段名**完全一致**（大小写敏感），否则 DataTable 导入会丢列。

枚举在 CSV 中直接写枚举值名，例如 `Active`、`Passive`、`RiskMitigation`。

## 1. DT_Archetype.csv → `FArchetypeRow`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| RowName | FName | 流派 ID，如 `ARCH_01` |
| DisplayName | FText | 显示名（占位） |
| IsGeneric | bool | 通用流派为 true，只做独立统计，不参与六选一与主导权重 |
| SortOrder | int32 | UI 排序 |

规则：非通用流派恰好 6 个。

## 2. DT_Skill.csv → `FSkillRow`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| RowName | FName | 技能 ID |
| DisplayName | FText | 显示名 |
| ArchetypeId | FName | 所属流派，必须存在于流派表 |
| SkillType | ESkillType | `Active` / `Passive` |
| MaxLevel | int32 | 1—4，技能库计数 1级=1 … 4级=4 |
| IsStarter | bool | 是否为该流派默认开局启动技能 |
| InNormalPool | bool | 是否进入普通三选一解锁池 |
| GrantsLethalRisk | bool | 是否开启致命风险线 |
| IsExternalVersion | bool | 外援版（其他流派致命技能的非致命版本） |
| WeaponTarget | EWeaponTarget | `None`/`Pistol`/`Knife`/`Secondary`/`Consumable` |
| Description | FString | 备注 |

规则：

- 每个非通用流派恰好 1 个 `IsStarter`，合计 6 个，即开局六选一的候选数。
- 启动技能必须 `InNormalPool=False`、`GrantsLethalRisk=False`。
- `IsExternalVersion=True` 的技能必须 `GrantsLethalRisk=False`。

## 3. DT_GrowthParams.csv → `FGrowthParamsRow`（单行，RowName=`Default`）

| 字段 | 占位值 | 说明 |
| --- | --- | --- |
| LibraryCapDefault | 8 | 技能库默认上限（占格） |
| ActiveCapDefault | 3 | 主动技能默认上限 |
| LibraryCapHard | 11 | 全局硬上限 |
| ActiveCapHard | 4 | 主动技能全局硬上限 |
| BaseWeightDominant | 0.50 | 2/3 号位基础权重：主导 |
| BaseWeightGeneric | 0.25 | 基础权重：通用 |
| BaseWeightOther | 0.25 | 基础权重：其他流派 |
| DominantWeightCap | 0.70 | 主导流派归一化封顶 |
| PityInterval | 3 | 每 N 次升级保底 1 个主导流派技能 |
| FreeRefreshCount | 1 | 每次升级免费刷新次数 |
| RefreshDominantBonus | 0.15 | 刷新倾向增幅器：下一次刷新主导权重相对增幅 |

规则：三项基础权重合计为 1；封顶 ∈ (0,1] 且不低于基础主导权重；默认上限不得超过硬上限；保底间隔 ≥ 1。

## 4. DT_DraftStateWeights.csv → `FDraftStateWeightRow`

| RowName | SlotsFreeMin | SlotsFreeMax | NewUnlock | Upgrade | Replace | MinUpgradeOptions |
| --- | --- | --- | --- | --- | --- | --- |
| Draft_NotFull | 3 | 99 | 0.65 | 0.35 | 0.00 | 0 |
| Draft_NearFull | 1 | 2 | 0.45 | 0.55 | 0.00 | 0 |
| Draft_Full | 0 | 0 | 0.00 | 0.75 | 0.25 | 1 |

规则：恰好 3 行；每行权重合计为 1；有空格时新解锁权重 > 0；满库态替换权重 > 0 且 `MinUpgradeOptions ≥ 1`；格子区间必须覆盖 0—`LibraryCapHard`。

## 5. DT_Floor.csv → `FFloorRow`

| 字段 | 说明 |
| --- | --- |
| RowName | 楼层 ID：`F01`—`F05` |
| DisplayName | 显示名 |
| WaveCount | 波数；普通层必须 3，Boss 层必须 1 |
| IsBossFloor | 是否 Boss 层 |
| HasShopAfterWaves | 波次结束是否有楼梯间商店 |
| HasPreEvacuationShop | Boss 后是否有撤离前商店 |
| HasEvacuationPoint | 是否有楼顶撤离点 |
| EnemyPoolId / LightingTheme / RiskCurveId / ShopPoolId | 楼层变体引用（后续接入） |
| GoldBase | 本层结算基础金币 |

规则：恰好 5 层；恰好 1 个 Boss 层且必须同时开启撤离前商店与撤离点；每层至少有一种商店入口。

## 6. DT_Wave.csv → `FWaveRow`

| 字段 | 说明 |
| --- | --- |
| RowName | 建议 `F01_W1` 形式 |
| FloorId | 必须存在于楼层表 |
| WaveIndex | 从 1 开始连续 |
| EnemyCount | 必须 > 0 |
| EliteCount / EliteChance | 精英最低数量与逐只出现概率，抽取后随机补足下限，包含在总数中（M4 暂定） |
| SpawnGroup | 刷怪点分组 |
| GoldDropChance | 击杀掉金币概率 |

规则：每层波次条数 = `WaveCount`，`WaveIndex` 必须为 1—N 连续且不重复。

## 7. DT_ShopItem.csv → `FShopItemRow`

| 字段 | 说明 |
| --- | --- |
| RowName | 商品 ID |
| Category | `RiskMitigation` / `RefreshTicket` / `PassiveSlot` / `AffixReroll` / `StatBoost` / `RefreshBoost` / `Revive` / `Heal` |
| Price / PriceGrowthPerPurchase | 价格与每次购买后的加价 |
| MaxPurchasesPerRun | 每局限购，0 表示不限；被动槽扩展固定为 1 |
| StockWeight | 商品池抽取权重，必须 > 0 |
| RequiresWeaponEquipped | 为 true 时副武器/道具栏为空则不得作为完全无效选项出现 |

## 8. DT_RiskLine.csv → `FRiskLineRow`

| 字段 | 说明 |
| --- | --- |
| RowName | 风险线 ID |
| ArchetypeId | 归属流派，必须存在 |
| MaxValue / WarningThreshold / FatalThreshold | 上限 / 警告 / 致命，需满足 0 < 警告 < 致命 ≤ 上限 |
| MitigationShopItemId | 稳定出售的缓解品，必须存在于商店表且类别为 `RiskMitigation` |

## 9. DT_GreyboxTuning.csv → `FGreyboxTuningRow`（单行，RowName=`Default`）

灰盒阶段的**占位调参表**：只放正式 8 张表里没有的数值。长度单位一律**厘米**。
全部为「占位待策划确认」，后续阶段会继续扩充字段。

| 字段 | 占位值 | 说明 |
| --- | --- | --- |
| MainAreaSizeX / MainAreaSizeY | 1600 / 1200 | 主战区 X 向长度 / Y 向宽度 |
| WallHeight / WallThickness | 400 / 20 | 墙高（层高）/ 墙厚 |
| PrepZoneSize | 400 | 准备区边长（正方形） |
| ShopZoneSize | 500 | 商店区边长（正方形） |
| ShopDoorWidth | 150 | 商店区入口净宽 |
| EntryDoorWidth | 200 | 准备区通往主战区的入口净宽 |
| CoverLowHeight / CoverHighHeight | 110 / 280 | 半身矮掩体 / 全高掩体高度 |
| MinMainAisleWidth | 200 | 主通道最小净宽 |
| StairStepCount / StairStepRise / StairStepRun | 16 / 20 / 25 | 楼梯台阶数 / 单级高 / 单级进深 |
| StairWidth | 200 | 楼梯宽度 |
| PlayerWalkSpeed / PlayerJumpZVelocity / MouseSensitivity | 600 / 364 / 1.0 | 玩家移速 / 跳跃初速 / 鼠标灵敏度倍率 |
| HintDuration | 8.0 | 屏幕占位提示文字停留秒数（上楼触发区提示等） |
| PlayerMaxHP | 100 | 玩家生命上限（M2 占位） |
| PistolDamage / PistolFireInterval / PistolRange | 25 / 0.25 / 3000 | 占位手枪单发伤害 / 射击间隔（秒）/ 射程（厘米）（M2） |
| StatBoostPistolDamagePct | 0.05 | 商店「全伤害强化」每次购买：全部对敌伤害 +5%（最终扣血时与通用伤害提升加算一次） |
| XpPerKill | 20 | 击杀 1 只敌人获得的经验（M2 占位） |
| XpLevelBase / XpLevelGrowth | 60 / 20 | 1→2 级所需经验 / 每升 1 级所需经验增量（M2 占位经验曲线） |
| EnemyMaxHP / EnemyMoveSpeed | 50 / 220 | 占位敌人生命 / 移速（厘米/秒）（M2） |
| EnemyContactDamage / EnemyAttackInterval / EnemyAttackRange | 8 / 1.0 / 120 | 接触伤害 / 攻击间隔（秒）/ 攻击距离（厘米，中心水平距离）（M2） |
| EnemySpawnInterval | 0.4 | 同一波相邻两只敌人的出生间隔（秒）（M2） |
| EnemyCapsuleRadius / EnemyCapsuleHalfHeight | 35 / 90 | 占位敌人胶囊半径 / 半高（厘米）（M2） |
| EnemySpawnScatter | 70 | 敌人在刷怪点周围的随机散布半径（厘米）（M2） |
| EnemyGoldDropAmount | 5 | `GoldDropChance` 判定成功时掉落金币数（M2） |
| WaveIntermission | 2.0 | 波次间隔（清空一波到下一波开始，秒）（M2） |
| ShopStockCount / ShopLockCount | 5 / 1 | 每次进店展示商品件数 / 同时可锁定件数（M2） |
| PassiveCapDefault / PassiveCapHard | 5 / 8 | 被动技能默认容量 / 容量硬上限（个数，M3） |
| PassiveSlotIncrement | 1 | 每买一次「被动技能槽扩展」增加的容量（M3） |
| RiskGainPerSecond | 1.5 | 风险线激活后每秒风险值增长（M3） |
| RiskGainOnAcquire | 5 | 获得首个致命技能时附加的初始风险值（M3） |
| RiskMitigationAmount | 25 | 每次购买风险缓解品降低的风险值（M3） |
| AffixSlotsPerWeapon | 2 | 初始手枪 / 小刀各有的词条槽数（M3，≥ 2 才能「锁定另一条」） |
| AffixCommonChance / AffixRareChance / AffixEpicChance | 0.70 / 0.25 / 0.05 | 词条重塑占位概率表（合计 1，M3） |
| AffixCommonStatPct / AffixRareStatPct / AffixEpicStatPct | 0.05 / 0.10 / 0.20 | 各稀有度词条效果强度（按武器伤害加算比例，M3） |
| WeaponModPistolDamagePct / WeaponModKnifeDamagePct | 0.10 / 0.10 | 每个 `WeaponTarget` 技能等级提供的初始武器伤害加成（M3；小刀在 M4 挥砍接入后生效） |
| KnifeDamage | 20 | 占位小刀基础伤害（M4 挥砍） |
| MagazineSize | 12 | 弹匣容量，发（M4 占位） |
| ReloadTime | 1.3 | 换弹秒数，备用弹不限（M4 占位） |
| PistolSpread | 0.65 | 散布半角，度（M4 占位） |
| PistolKick | 9 | 枪口回弹角度（M4 占位） |
| SwapTime | 0.32 | 切换秒数（M4 占位） |
| KnifeRange | 185 | 刀的触及距离，厘米（M4 占位） |
| KnifeHalfAngle | 48 | 挥砍半角，度（M4 占位） |
| KnifeWindup | 0.16 | 挥刀至命中秒数（M4 占位） |
| KnifeRecovery | 0.32 | 挥刀后恢复秒数（M4 占位） |
| AttackWindup | 0.65 | 敌人出手预警秒数（M4 占位） |
| HitStun | 0.14 | 受击硬直秒数（M4 占位） |
| DeathTime | 0.35 | 血花和墙屑消失秒数（M4 占位） |
| EliteHealthScale | 2.5 | 精英生命倍率（M4 占位） |
| EliteDamageScale | 1.75 | 精英伤害倍率（M4 占位） |
| FeedbackTime | 0.32 | 命中与受伤提示秒数（M4 占位） |
| SpawnRetryLimit | 5 | 连续生成失败上限（M4 占位） |
| MoveAcceleration | 3800 | 起步加速度 cm/s²（M4.5） |
| MoveBrake | 2900 | 地面刹车 cm/s²（M4.5） |
| WalkBob | 0.65 | 镜头起伏 cm，0 关闭（M4.5） |
| StrideLength | 310 | 左右脚一周期距离 cm（M4.5） |
| CameraKick | 0.85 | 开火镜头上扬度数，0 关闭（M4.5） |
| FlashSeconds | 0.065 | 枪口闪光秒数（M4.5） |
| ImpactPush | 16 | 受击位移 cm（M4.5） |
| EnemySpacing | 76 | 敌人中心间距 cm（M4.5） |
| ChipLifetime | 1.1 | 碎块寿命秒数（M4.5） |
| MarkLifetime | 24 | 弹孔寿命秒数（M4.5） |
| MaxChips | 96 | 同屏碎块上限（M4.5） |
| MaxMarks | 40 | 弹孔上限（M4.5） |
| CombatVolume | 0.65 | 战斗音量，0 静音（M4.5） |
| JumpGravityScale | 1.35 | 角色重力倍率（M4.5 复测） |
| JumpAirControl | 0.32 | 空中转向系数，0 到 1（M4.5 复测） |
| LandingDip | 2.4 | 落地镜头下沉上限 cm（M4.5 复测） |
| LandingDuration | 0.18 | 落地缓冲秒数（M4.5 复测） |
| GroundGrip | 5 | 地面转向摩擦（M4.5 复测） |
| EnemyRepathTime | 0.45 | 追击路线复查间隔秒数（M4.5 复测） |

规则：恰好 1 行且 RowName 为 `Default`；所有长度与速度字段 > 0；`EnemySpawnScatter ≥ 0`；台阶数 ≥ 1；矮掩体高度 < 全高掩体高度；`ShopStockCount` / `ShopLockCount` ≥ 1；M3 新增的整数容量/词条槽字段 ≥ 1；`PassiveCapDefault ≤ PassiveCapHard`；`AffixSlotsPerWeapon ≥ 2`；三种词条概率非负且合计为 1。

## 校验入口

- 编辑器：蓝图调用 `URougeConfigValidator::ValidateAll`，`OutErrors` 输出全部错误。
- 离线：`python3 Tools/validate_config.py`，提交前跑一次（规则与 C++ 版一致）。
- 表头不一致会在离线校验第一步直接报错，用于防止结构体与 CSV 漂移。
