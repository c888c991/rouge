#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RougeCore.h"
#include "RougeGameMode.generated.h"

class ARougeEnemy;

enum class ECombatAction { Ready, Shot, Reload, Swap, Swing, Recover };
class URougeUIWidget;

/** 一局内的流程阶段（M2 最小闭环） */
UENUM()
enum class ERougePhase : uint8
{
	NotStarted,    // 开局六选一
	Combat,        // 刷怪与战斗
	Intermission,  // 波次间隔
	ShopUnlocked,  // 全部波次清空，等待玩家走进商店区
	GameOver       // 玩家阵亡
};

/** 当前暂停弹窗（与暂停、鼠标/输入模式一一对应） */
UENUM()
enum class ERougeOverlay : uint8
{
	None,
	StarterChooser, // 开局六选一
	Draft,          // 升级三选一
	Shop,           // 层末商店
	AffixReroll,    // M3：武器词条重塑子界面（选一条重塑 / 锁定另一条）
	Death           // 失败结算
};

/**
 * 《余烬回路》M2 灰盒游戏模式：
 *  - 规则状态全部在 FRougeRun（纯 C++），本类只负责世界层流程（刷怪、敌人、暂停、输入模式、界面刷新）与调试指令；
 *  - 界面 URougeUIWidget 只负责展示与把点击转发回本类的 UI_* 方法；
 *  - 所有数值来自 8 张配置表 + DT_GreyboxTuning（经 FRougeCore 读取）。
 */
UCLASS()
class ROUGE_API ARougeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARougeGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- 查询（界面 / 调试用） ----
	const FRougeRun& GetRun() const { return Run; }
	const FRougeCore& GetCore() const { return Core; }
	ERougePhase GetPhase() const { return Phase; }
	ERougeOverlay GetOverlay() const { return Overlay; }
	bool IsReplacePickPending() const { return bReplacePickPending; }
	FName GetPendingReplaceSkillId() const { return PendingReplaceSkillId; }
	const FString& GetHintMessage() const { return HintMessage; }
	const FString& GetShopMessage() const { return ShopMessage; }
	const FString& GetAffixMessage() const { return AffixMessage; }
	bool IsRiskFatalDeath() const { return bRiskFatalDeath; }
	bool IsRiskWarningActive() const { return Run.IsRiskWarning(); }
	EWeaponTarget GetPendingAffixWeapon() const { return Run.PendingAffixWeapon; }
	int32 GetWaveEnemiesToSpawn() const { return WaveEnemiesToSpawn; }
	int32 GetWaveEnemiesSpawned() const { return WaveEnemiesSpawned; }
	int32 GetAliveEnemyCount() const { return ActiveEnemies.Num(); }
	float GetIntermissionRemaining() const { return IntermissionTimer; }
	int32 GetKillsThisRun() const { return KillsThisRun; }
	int32 GetCurrentWaveNumber() const { return Run.WaveIndex; }
	int32 GetCurrentWaveCount() const { return Run.GetWaveCount(); }

	// ---- 界面回调（按钮点击转发到这里；所有状态校验都在这里再做一次，防连点重复生效） ----
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_SelectStarter(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftPick(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftPickDiscard(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftCancelReplace();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftRefresh();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftSkip();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopBuy(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopToggleLock(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopLeave();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopRequestAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopConfirmAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopCancelAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollPick(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollToggleLock(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollBack();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_RestartRun();

	// ---- 玩法入口（角色 / 敌人调用） ----
	FVector ApproachPoint(const ARougeEnemy* Self, const FVector& TargetFeet) const;
	UPROPERTY() TObjectPtr<class ARougeFeedback> Feedback;
	void UpdateWeapon(float Dt, const FVector& Start, const FVector& Dir, EWeaponTarget Select, bool bReload, bool bAttack);
	ECombatAction GetAction() const { return Action; }
	bool HasKnife() const { return EquippedWeapon == EWeaponTarget::Knife; }
	float ActionProgress() const { return ActionDuration > 0 ? 1.f - Remaining / ActionDuration : 0.f; }
	int32 GetAmmo() const { return Ammo; }
	bool TookDamage() const { return DamageFlash > 0; }
	bool HitTarget() const { return HitFlash > 0; }
	bool KilledTarget() const { return bKill && HitTarget(); }
	void NotifyEnemyKilled(ARougeEnemy* Enemy);
	void DamagePlayer(int32 Amount);
	void ToggleLibraryPanel();

	// ---- 调试指令（PIE 控制台按 ` 输入，详见 M2.md 调试指令一节） ----
	UFUNCTION(Exec) void RougeHelp();
	UFUNCTION(Exec) void RougeAddGold(int32 Amount);
	UFUNCTION(Exec) void RougeAddXP(int32 Amount);
	UFUNCTION(Exec) void RougeDraft();
	UFUNCTION(Exec) void RougeShop();
	UFUNCTION(Exec) void RougeFloor(int32 FloorNumber);
	UFUNCTION(Exec) void RougeClearWave();
	UFUNCTION(Exec) void RougeLib();
	UFUNCTION(Exec) void RougeSelect(int32 Index);
	UFUNCTION(Exec) void RougeRefresh();
	UFUNCTION(Exec) void RougeBuy(int32 Index);
	UFUNCTION(Exec) void RougeLock(int32 Index);
	UFUNCTION(Exec) void RougeLeaveShop();
	UFUNCTION(Exec) void RougeAscend();
	UFUNCTION(Exec) void RougeHurt(int32 Amount);
	UFUNCTION(Exec) void RougeRestart();
	// ---- M3 新增调试指令 ----
	UFUNCTION(Exec) void RougeRisk();                       // 打印风险线 / 风险值 / 阈值
	UFUNCTION(Exec) void RougeSetRisk(float Value);         // 设置风险值（可触发警告/致命反馈）
	UFUNCTION(Exec) void RougeBoost();                      // 直接给 1 个刷新倾向增幅器
	UFUNCTION(Exec) void RougePity();                       // 把保底计数设为间隔，下次升级必触发保底
	UFUNCTION(Exec) void RougeAffix();                      // 打印初始手枪 / 小刀词条与伤害
	UFUNCTION(Exec) void RougeReroll(int32 Weapon, int32 Slot); // 1=手枪 2=小刀；词条槽从 1 起

private:
	// ---- 流程 ----
	void ResolveLevelAnchors();
	FVector ResolveSpawnLocation(FName SpawnGroup) const;
	bool IsPlayerInShopZone() const;
	void SetOverlay(ERougeOverlay NewOverlay);
	void ApplyInputMode();
	void RefreshUI();
	void SetHint(const FString& Text, float Duration = 0.f);
	void LogLine(const FString& Text);
	void StartWave(int32 InWaveIndex);
	void HandleWaveCleared();
	bool SpawnOneEnemy();
	void ClearAllEnemies();
	void OpenDraftFromPending();
	void OnDraftFinished();
	void OpenShopOverlay();
	void OpenAffixRerollOverlay();
	void HandleRiskTick(float DeltaSeconds);
	void TriggerRiskFatalDeath();
	void ReloadLevel();

	// ---- 数据 ----
	FRougeCore Core;
	FRougeRun Run;

	ERougePhase Phase = ERougePhase::NotStarted;
	ERougeOverlay Overlay = ERougeOverlay::None;

	UPROPERTY() TObjectPtr<URougeUIWidget> UIWidget;
	UPROPERTY() TArray<TObjectPtr<ARougeEnemy>> ActiveEnemies;

	// ---- 波次运行态 ----
	int32 WaveEnemiesToSpawn = 0;
	int32 WaveEnemiesSpawned = 0;
	int32 KillsThisRun = 0;
	float SpawnTimer = 0.f;
	float IntermissionTimer = 0.f;
	int32 FailedSpawns = 0;
	TArray<bool> ElitePlan;
	ECombatAction Action = ECombatAction::Ready;
	EWeaponTarget EquippedWeapon = EWeaponTarget::Pistol;
	EWeaponTarget PendingWeapon = EWeaponTarget::None;
	float ActionDuration = 0;
	float Remaining = 0;
	float DamageFlash = 0;
	float HitFlash = 0;
	bool bKill = false;
	int32 Ammo = 0;
	void BeginAction(ECombatAction NewAction, float Seconds);
	void Strike(const FVector& Start, const FVector& Dir);
	bool bShopEntryArmed = true;

	// ---- 三选一 · 替换选丢弃 ----
	bool bReplacePickPending = false;
	FName PendingReplaceSkillId;

	// ---- 提示文字 ----
	FString HintMessage;
	float HintTimeLeft = 0.f;
	FString ShopMessage;
	FString AffixMessage;
	/** 本次阵亡是否由风险达到致命值触发（用于结算界面区分标题） */
	bool bRiskFatalDeath = false;
	/** 警告反馈只提示一次，避免每帧刷屏 */
	bool bRiskWarningNotified = false;

	// ---- 场地锚点（优先从关卡中带标签的方块读取；读不到用 M1 布局默认值） ----
	FVector SpawnPoints[3] = { FVector(650.f, 380.f, 0.f), FVector(-100.f, -500.f, 0.f), FVector(-450.f, 470.f, 0.f) };
	FVector2D ShopZoneCenter = FVector2D(1050.f, 0.f);
	FVector2D ShopZoneHalf = FVector2D(250.f, 250.f);
};
