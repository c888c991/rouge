#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "RougeTypes.h"

/**
 * 《余烬回路》M3 规则核心（纯 C++，不依赖世界/界面，可脱离界面做自动化测试）。
 *
 * 规则数值来源：
 *  - 8 张正式配置表（DT_Archetype / DT_Skill / DT_GrowthParams / DT_DraftStateWeights /
 *    DT_Floor / DT_Wave / DT_ShopItem / DT_RiskLine）——由 FRougeCore 从编辑器导入的 DataTable 资产读取；
 *  - 表里没有的占位数值（经验曲线、血量、伤害、移速、射速、风险增长、词条概率、商品件数等）——DT_GreyboxTuning（同样由 FRougeCore 读取）。
 * 本文件内不写死任何与表重复的规则数值。
 */

/** 三选一候选类别 */
enum class ERougeDraftCategory : uint8
{
	NewUnlock, // 新技能，1 级进库
	Upgrade,   // 已有技能 +1 级
	Replace,   // 新技能 1 级进库，需先指定丢弃一个已有技能
	GoldFallback
};

/** 技能库中的一条已有技能，每条占一格。 */
struct FRougeOwnedSkill
{
	FName SkillId;
	int32 Level = 1;
	int32 ActiveSlot = INDEX_NONE;
};

/** 三选一候选 */
struct FRougeDraftCandidate
{
	FName SkillId;
	ERougeDraftCategory Category = ERougeDraftCategory::NewUnlock;
	/** 仅 Upgrade 有效：当前等级 */
	int32 FromLevel = 0;
	/** 选中后的等级（Upgrade = FromLevel + 1；新技能/替换 = 1） */
	int32 ToLevel = 1;
};

/** 初始武器的一条占位词条 */
struct FRougeAffix
{
	/** 0 普通 / 1 稀有 / 2 史诗 */
	int32 Rarity = 0;
	/** 该词条提供的伤害加成比例（占位，读调参表） */
	float StatPct = 0.f;
	/** 被锁定的词条不可重塑；重塑一条时另一条自动锁定 */
	bool bLocked = false;
};

/** 当前进行中的三选一 */
struct FRougeDraft
{
	bool bActive = false;
	ESkillLibraryState State = ESkillLibraryState::NotFull;
	int32 FreeSlots = 0;
	TArray<FRougeDraftCandidate> Candidates;
	/** 本次三选一剩余刷新次数（每次升级免费刷新次数 + 刷新券累计） */
	int32 RefreshesLeft = 0;
	/** 本次升级是否到达保底间隔（OpenDraft 时判定；刷新保持，不重置） */
	bool bPityActive = false;
	/** 保底候选是否成功生成（受池/上限/满库规则约束，可能失败） */
	bool bPitySatisfied = false;
	/** 本次候选生成时 2/3 号位主导桶的相对增幅（刷新倾向增幅器，只作用一次） */
	float SlotWeightDominantBonus = 0.f;
};

/** 2/3 号位流派桶权重（归一化后合计为 1；无可用候选的桶为 0） */
struct FRougeSlotWeights
{
	float Dominant = 0.f;
	float Generic = 0.f;
	float Other = 0.f;

	float Sum() const { return Dominant + Generic + Other; }
};

/** 全量只读配置（从 DataTable 资产加载） */
class ROUGE_API FRougeCore
{
public:
	// ---- 8 张正式表 ----
	TMap<FName, FArchetypeRow> Archetypes;
	TArray<FName> ArchetypeOrder; // 按 SortOrder 升序
	TMap<FName, FSkillRow> Skills;
	TArray<FName> SkillOrder; // 按 RowName 字典序（稳定）
	FGrowthParamsRow Growth;
	TArray<FDraftStateWeightRow> DraftStates; // 按 SlotsFreeMin 升序
	TMap<FName, FFloorRow> Floors;
	TArray<FName> FloorOrder; // 按 RowName 升序（F01..F05）
	TMap<FName, FWaveRow> Waves;
	TMap<FName, FShopItemRow> ShopItems;
	TArray<FName> ShopItemOrder; // 按 RowName 字典序（稳定）
	/** M3 起加载：致命风险线表 */
	TMap<FName, FRiskLineRow> RiskLines;
	TArray<FName> RiskLineOrder; // 按 RowName 字典序（稳定）

	// ---- 灰盒占位调参表 ----
	FGreyboxTuningRow Tuning;

	bool bValid = false;
	TArray<FString> LoadErrors;

	static const TCHAR* ArchetypeTablePath;
	static const TCHAR* SkillTablePath;
	static const TCHAR* GrowthTablePath;
	static const TCHAR* DraftStateTablePath;
	static const TCHAR* FloorTablePath;
	static const TCHAR* WaveTablePath;
	static const TCHAR* ShopItemTablePath;
	static const TCHAR* RiskLineTablePath;
	static const TCHAR* TuningTablePath;

	/** 从 /Game/Data/DT_*.DT_* 资产加载全部正式表 + 灰盒调参表 */
	static FRougeCore LoadFromProjectTables();

	bool IsGenericArchetype(FName ArchetypeId) const;
	const FArchetypeRow* FindArchetype(FName ArchetypeId) const;
	const FSkillRow* FindSkill(FName SkillId) const;
	const FFloorRow* FindFloor(FName FloorId) const;
	const FWaveRow* FindWave(FName FloorId, int32 WaveIndex) const;
	FName GetFloorIdByIndex(int32 Index) const;
	/** 风险线：按流派匹配；无匹配时返回表中第一行（占位兜底，见 M3 报告待确认） */
	const FRiskLineRow* FindRiskLineForArchetype(FName ArchetypeId) const;
	const FRiskLineRow* FindRiskLine(FName RiskLineId) const;

	FString GetSkillDisplayName(FName SkillId) const;
	FString GetArchetypeDisplayName(FName ArchetypeId) const;
	FString GetShopItemDisplayName(FName ItemId) const;
	FString GetFloorDisplayName(FName FloorId) const;
	/** 词条稀有度显示名（占位，不含规则数值） */
	static FString GetAffixRarityName(int32 Rarity);
};

/**
 * 一局（本局内持久）的规则状态。
 * 负责：六选一、技能库占格/上限、主导流派、三选一候选生成与结算、保底、刷新与增幅器、
 * 通用独立计数、外援版与风险线、经验升级队列、金币、楼层推进、商店全品类与词条重塑。
 */
class ROUGE_API FRougeRun
{
public:
	const FRougeCore* Core = nullptr;
	FRandomStream Rng;

	// ---- 本局持久状态 ----
	FName StarterSkill;
	FName StarterArchetype;
	TArray<FRougeOwnedSkill> Library;
	int32 LibraryCap = 8;
	int32 ActiveCap = 3;
	/** 被动技能容量（个数上限）；被动槽扩展商品只加这个值，不绕过满库替换 */
	int32 PassiveCap = 5;
	int32 FloorIndex = 0;
	int32 WaveIndex = 1;
	int32 Level = 1;
	int32 XP = 0;
	int32 Gold = 0;
	/** 待处理（排队）的升级三选一次数：多次升级逐个弹 */
	int32 PendingLevelUps = 0;
	/** 保底计数：每次升级 +1，刷新不重置；达到 PityInterval 触发保底候选后清零 */
	int32 PityCounter = 0;
	/** 已购买的「基础数值提升」次数（所有对敌伤害 +StatBoostPistolDamagePct/次） */
	int32 StatBoostCount = 0;
	/** 已购买、待下一次升级三选一附加的额外刷新次数（技能刷新券，可累加） */
	int32 PendingBonusRefreshes = 0;
	/** 已购买、待下一次刷新消耗的倾向增幅器次数（每个只作用一次刷新） */
	int32 PendingRefreshBoosts = 0;
	int32 PlayerHP = 100;
	static constexpr int32 MaxRevives = 1;
	// Only elevator maps enable revives. The balance is retained across checkpoint restores.
	bool bRevivesEnabled = false;
	int32 RevivesRemaining = 0;

	// ---- M3：唯一致命风险线 ----
	FName ActiveRiskLineId;
	float RiskValue = 0.f;

	// ---- M3：初始武器占位词条 ----
	TArray<FRougeAffix> PistolAffixes;
	TArray<FRougeAffix> KnifeAffixes;
	/** 商店购买了「武器词条重塑」后待选择的武器（NAME_None / Pistol / Knife） */
	EWeaponTarget PendingAffixWeapon = EWeaponTarget::None;

	FRougeDraft Draft;

	// ---- 商店 ----
	TArray<FName> ShopStock;
	/** 当前锁定的商品（同时仅 1 件；下次进店保留） */
	FName LockedShopItem;
	/** 本局各商品已购买次数（价格与限购跨进店累计） */
	TMap<FName, int32> ShopPurchases;
	/** 「确认上楼」二次确认状态 */
	bool bAscendConfirmPending = false;

	void Init(const FRougeCore* InCore, int32 Seed);

	// ---- 开局六选一 ----
	/** 6 个启动技能（非通用流派各恰好 1 个），按流派 SortOrder 排序 */
	TArray<FName> GetStarterCandidates() const;
	bool SelectStarter(FName SkillId, FString* OutError = nullptr);

	// ---- 技能库查询 ----
	int32 GetSlotsUsed() const;
	int32 GetActiveCount() const;
	int32 GetPassiveCount() const;
	/** 通用流派技能占格数之和（独立计数，不影响主导流派、不读写风险刻度） */
	int32 GetGenericCount() const;
	/** 剩余空格 = max(0, LibraryCap - 已用占格) */
	int32 GetFreeSlots() const;
	static constexpr int32 ActiveInputCount = 3;
	FName GetActiveSkillInSlot(int32 Slot) const;
	int32 GetActiveSlot(FName SkillId) const;
	int32 GetFirstFreeActiveSlot() const;
	static const TCHAR* GetActiveKeyName(int32 Slot);
	const FRougeOwnedSkill* FindOwned(FName SkillId) const;
	int32 GetSkillLevel(FName SkillId) const;
	bool IsSkillOwned(FName SkillId) const;
	bool IsSkillActiveType(FName SkillId) const;
	/** 主导流派 = 非通用流派占格数最多者；并列取初始六选一流派，再并列取 SortOrder 更小者 */
	FName GetDominantArchetype() const;
	/** 保底流派：主导流派；主导为通用/空时取初始六选一流派 */
	FName GetPityArchetype() const;
	ESkillLibraryState GetLibraryState(int32* OutFreeSlots = nullptr) const;
	const FDraftStateWeightRow* FindStateRow(int32 FreeSlots) const;

	// ---- 2/3 号位流派桶权重 ----
	/**
	 * 归一化：主导基础权重 × (1+DominantRelativeBonus) → 与通用/其他归一化到合计 1
	 * → 主导权重超过 DominantWeightCap 时封顶，其余桶按原比例分摊剩余权重（封顶仅在存在其他可用桶时生效）。
	 * 即：相对增幅在归一化之前施加，70% 封顶在归一化之后施加（按策划案字面）。
	 */
	FRougeSlotWeights ComputeSlotWeights(bool bHasDominant, bool bHasGeneric, bool bHasOther, float DominantRelativeBonus = 0.f) const;

	// ---- 三选一 ----
	/** 打开一次升级三选一：消耗 1 个 PendingLevelUps，保底计数 +1，刷新次数 = FreeRefreshCount + 刷新券累计 */
	bool OpenDraft();
	/** 刷新候选：重新抽 3 个；保底计数不变；消耗 1 个增幅器（若有） */
	bool RefreshDraft();
	/** 若候选为「替换」：可丢弃的已有技能列表（丢弃后不破占格/主动/硬上限） */
	TArray<FName> GetValidDiscardOptions(FName NewSkillId) const;
	/**
	 * 选中候选并结算。替换类候选必须传 DiscardSkillId（旧技能完全移除、不返还等级/占格；
	 * 新技能 1 级进库）。成功后 Draft.bActive = false。
	 */
	bool ApplyDraftCandidate(int32 CandidateIndex, FName DiscardSkillId = NAME_None, FString* OutError = nullptr);
	/** 候选为空时跳过本次升级（兜底） */
	bool SkipEmptyDraft();
	/** 重新生成候选（供 OpenDraft / RefreshDraft 调用） */
	void GenerateDraftCandidates();
	bool IsPityDue() const;

	// ---- M3：风险线 ----
	bool IsRiskLineActive() const;
	const FRiskLineRow* GetActiveRiskLine() const;
	/** 获得技能时调用：首个 GrantsLethalRisk 技能激活唯一一条风险线（幂等） */
	void NotifySkillAcquired(FName SkillId);
	/** 风险值增长（占位速率由 GameMode 按调参表传入） */
	void AddRisk(float Delta);
	/** 缓解品效果：降低风险值 */
	void MitigateRisk();
	bool IsRiskWarning() const;
	bool IsRiskFatal() const;

	// ---- M3：初始武器与词条 ----
	/** 库中 WeaponTarget 指向该武器的技能等级之和 */
	int32 GetWeaponModLevel(EWeaponTarget Weapon) const;
	const TArray<FRougeAffix>& GetAffixes(EWeaponTarget Weapon) const;
	FString GetAffixSummary(EWeaponTarget Weapon) const;
	/** 商品 RequiresWeaponEquipped 判定：初始手枪与小刀在规则层均视为已装备（M4 补挥砍动作） */
	bool IsWeaponEquipped(EWeaponTarget Weapon) const;
	/** 商品行名映射到武器（表里没有「需求哪把武器」列，按行名关键字判断，见 M3 报告待确认） */
	EWeaponTarget GetWeaponForShopItem(FName ItemId) const;
	/** 重塑一条词条；另一条自动锁定；被锁定的词条不可重塑 */
	bool RerollAffix(EWeaponTarget Weapon, int32 Slot, FString* OutError = nullptr);
	bool ToggleAffixLock(EWeaponTarget Weapon, int32 Slot, FString* OutError = nullptr);
	/** 手枪实际伤害：基础 ×(1 + 武器改造 + 词条加成)，商店增益在最终伤害计算 */
	int32 GetPistolDamage() const;
	/** 商店全伤害增益，统一在敌人扣血前结算一次。 */
	float GetDamageMultiplier() const;
	int32 GetFinalDamage(int32 Damage) const;
	/** 小刀占位伤害（M4 挥砍接入后使用） */
	int32 GetKnifeDamage() const;

	// ---- 经验与等级 ----
	int32 GetXPToNextLevel() const;
	/** 加经验；溢出保留并可能连升多级（每次升级记入 PendingLevelUps 排队） */
	void AddXP(int32 Amount);

	// ---- 金币与战斗 ----
	void AddGold(int32 Amount);
	bool SpendGold(int32 Amount);
	int32 GetPlayerMaxHP() const;
	void TakePlayerDamage(int32 Amount);
	bool IsPlayerDead() const;

	// ---- 楼层与波次 ----
	FName GetFloorId() const;
	const FFloorRow* GetFloorRow() const;
	int32 GetWaveCount() const;
	const FWaveRow* GetWaveRow() const;
	const FWaveRow* FindWaveRow(int32 InWaveIndex) const;
	/** 确认上楼：切到下一层（复用灰盒场地），波次重置为 1，清空商店货架与锁定 */
	bool AscendFloor(FString* OutError = nullptr);
	/** 调试用：直接跳到指定楼层（0 起） */
	bool JumpToFloorIndex(int32 InFloorIndex, FString* OutError = nullptr);

	// ---- 商店 ----
	/** M2 阶段性口径（保留供回归测试用） */
	static bool IsCategoryEnabledInM2(EShopCategory Category);
	/** M3 起全品类生效 */
	static bool IsCategoryEnabled(EShopCategory Category);
	/** RequiresWeaponEquipped 判定 */
	bool HasWeaponForShopItem(FName ItemId) const;
	/** 是否可作为货架候选：存在、满足武器要求、未达限购、类别前置条件 */
	bool CanItemAppearInStock(FName ItemId) const;
	int32 GetItemPrice(FName ItemId) const;
	int32 GetItemPurchaseCount(FName ItemId) const;
	int32 GetItemPurchaseLimit(FName ItemId) const;
	bool IsItemSoldOut(FName ItemId) const;
	/** 是否可购买；不可买时 OutReason 给出原因 */
	bool CanBuyItem(FName ItemId, FString* OutReason = nullptr) const;
	/** 进店：保留锁定商品 + 稳定上架缓解品 + 按 StockWeight 加权不放回抽满 ShopStockCount 件 */
	void OpenShop();
	bool BuyItem(FName ItemId, FString* OutReason = nullptr);
	/** 锁定/解锁/转移锁定（同时只锁 1 件） */
	bool ToggleShopLock(FName ItemId, FString* OutReason = nullptr);
	/** 离店：未锁定商品作废（清空货架），锁定商品保留到下次进店 */
	void CloseShop();
	bool IsItemLocked(FName ItemId) const;
	/** 被动容量硬上限（受调参表与技能库硬上限共同约束） */
	int32 GetPassiveCapHard() const;

private:
	bool CanAddNewSkillNow(const FSkillRow& Skill) const;
	bool CanUpgradeNow() const;
	bool CanReplaceWith(FName NewSkillId, FName DiscardSkillId) const;
	bool HasValidDiscardOption(FName NewSkillId) const;
	/** ForceArchetype 非空时只收集该流派（保底专用），否则按 Bucket 0/1/2 分桶 */
	TArray<FName> CollectPool(ERougeDraftCategory Category, int32 Bucket, const TArray<FName>& Exclude, FName DominantArchetype, int32 FreeSlots, FName ForceArchetype = NAME_None) const;
	/** 非主导流派的致命技能不得入池（只允许外援版），避免产生第二致命线 */
	bool IsSkillAllowedInPool(const FSkillRow& Row, FName DominantArchetype) const;
	int32 PickIndexWeighted(const TArray<float>& Weights);
	void AddOwnedSkill(FName SkillId, int32 PreferredSlot = INDEX_NONE);
	FRougeOwnedSkill* FindOwnedMutable(FName SkillId);
	void InitAffixes();
	float GetAffixStatPct(int32 Rarity) const;
};
