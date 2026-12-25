#pragma once

#include "CoreMinimal.h"
#include "RougeTypes.h"
#include "GameFramework/Character.h"
#include "RougeEnemy.generated.h"

class ARougeGameMode;
class ARougeTurret;

UCLASS()
class ROUGE_API ARougeEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	ARougeEnemy();
	virtual void Tick(float DeltaSeconds) override;
	void InitEnemy(ARougeGameMode* Mode, bool bElite);
	void InitBoss(ARougeGameMode* Mode);
    void InitDuelist(ARougeGameMode* Mode, int32 Archetype);
    void InitHostileTurret(ARougeGameMode* Mode, ARougeEnemy* OwnerEnemy, bool bHeavyTurret = false);
    bool IsDuelist() const { return DuelistArchetype > 0; }
    int32 GetDuelistArchetype() const { return DuelistArchetype; }
    FVector GetDuelistLabelAnchor() const;
#if WITH_EDITOR
    int32 GetBossStageForTest() const { return BossStage; }
    bool IsCoreUnlockedForTest() const { return bCoreUnlocked; }
    const TArray<TWeakObjectPtr<ARougeEnemy>>& GetBossMinionsForTest() const { return BossMinions; }
    int32 GetDuelistArchetypeForTest() const { return DuelistArchetype; }
    bool IsHostileTurretForTest() const { return bHostileTurret; }
    void TickBossForTest(APawn* Player, float Dt = .02f) { TickBoss(Dt, Player); }
    void PreviewBossTelegraphForTest(APawn* Player, int32 Attack);
    void TickDuelistForTest(APawn* Player) { TickDuelist(.02f, Player); }
#endif
    void InitArchetype(ARougeGameMode* Mode, ERougeEnemyKind Kind, int32 Floor);
    void Heal(int32 Amount);
#if WITH_EDITOR
    void SetTestHealth(int32 Value) { MaxHP = HP = Value; bTestTarget = true; }
#endif

	bool IsBoss() const { return bBoss; }
    int32 GetBossStage() const { return BossStage; }
    bool IsCoreUnlocked() const { return bCoreUnlocked; }
	void ApplyHit(int32 Damage, FVector Direction, float KnockbackOverride = -1.f);
	void PauseFromHeat(float Seconds) { Stun = FMath::Max(Stun, Seconds); Windup = 0.f; StopChasing(); FocusTarget = nullptr; }
	bool IsElite() const { return bHeavy; }
	int32 GetHP() const { return HP; }
	int32 GetMaxHP() const { return MaxHP; }
	int32 GetDamageForHit(int32 Damage) const;
	/** 当前锁定的追击/攻击目标（玩家或炮台），用于炮台仇恨上限统计 */
	AActor* GetFocusTarget() const { return FocusTarget.Get(); }

private:
#if WITH_EDITOR
    bool bTestTarget = false;
#endif
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Chest;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Arm;
	TWeakObjectPtr<ARougeGameMode> GameMode;
	FLinearColor Armor;
	UPROPERTY(VisibleInstanceOnly) int32 HP = 0;
	float DamageRemainder = 0.f;
	int32 MaxHP = 0;
	int32 ContactDamage = 0;
	float Windup = 0;
	float Cooldown = 0;
	float Stun = 0;
	float HitFlashRemaining = 0;
	ERougeEnemyKind Kind = ERougeEnemyKind::Melee;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Weapon;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shield;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Arrow;
    FVector ArrowPosition = FVector::ZeroVector;
    FVector ArrowDirection = FVector::ZeroVector;
    bool bArrowFlying = false;
    TWeakObjectPtr<ARougeTurret> ArrowTurretTarget;
    float ArrowLife = 0.f;
    float HealCooldown = 0.f;
    float HealCast = 0.f;
    int32 SupportSpell = 0;
    float AttackPose = 0.f;
    bool bHeavy = false;
	bool bBoss = false;
    int32 BossStage = 1;
    int32 BossAttack = -1;
    int32 BossNextAttack = 0;
    float BossTimer = 0.f;
    float BossRecovery = 1.5f;
    bool bBossImpact = false;
    bool bCoreUnlocked = false;
    FVector BossOrigin = FVector::ZeroVector;
    FVector BossDirection = FVector::ForwardVector;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BossWarning;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BossFanWarnings;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BossTelegraphParts;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BossHazardParts;
    int32 BossTelegraphColorType = -1;
    void UpdateBossTelegraph(float Progress);
    void HideBossTelegraph();
    void UpdateBossHazardVisual();
    bool bChargeHit = false;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BossHazard;
    FVector HazardCenter = FVector::ZeroVector;
    float HazardTime = 0.f;
    float HazardPulse = 0.f;
    bool bStageTwoSummons = false;
    float ChargeElapsed = 0.f;
    UPROPERTY() TObjectPtr<USceneComponent> BossLeftArm;
    UPROPERTY() TObjectPtr<USceneComponent> BossRightArm;
    TArray<TWeakObjectPtr<ARougeEnemy>> BossMinions;
    TArray<int32> BossMinionTypes;
    bool BossMinionSpawned[3] = {false, false, false};
    float BossSummonElapsed = 0.f;
    float BossSummonPulse = 0.f;
    float BossChargeFxPulse = 0.f;
    void PlayDuelistSkillFx(int32 Move, const FVector& Target);
    void PlayDuelistShotFx(const FVector& Target, int32 Gun);
    int32 DuelistArchetype = 0;
    bool bHostileTurret = false;
    TWeakObjectPtr<ARougeEnemy> Summoner;
    float DuelistDecision = 1.f;
    float DuelistBuff = 0.f;
    float DuelistResource = 0.f;
    float DuelistMarkTime = 0.f;
    float DuelistHeat = 0.f;
    float DuelistQuiet = 0.f;
    float DuelistGuard = 0.f;
    float DuelistReload = 0.f;
    float DuelistReloadMark = 0.f;
    float DuelistTracer = 0.f;
    float DuelistFuse = 0.f;
    int32 DuelistElement = -1;
    int32 DuelistCharge = 0;
    int32 DuelistGun = -1;
    int32 DuelistAmmo[3] = {30,12,5};
    int32 DuelistReserve[3] = {30,12,5};
    float DuelistRegen[3] = {0.f,0.f,0.f};
    int32 DuelistHits = 0;
    int32 DuelistBasicCount = 0;
    int32 DuelistKnifeHits = 0;
    int32 DuelistPistolHits = 0;
    int32 DuelistCursor = 0;
    bool bDuelistReloadBonus = false;
    bool bDuelistFuseUsed = false;
    int32 DuelistPistolAmmo = 12;
    int32 DuelistGap = 0;
    float DuelistGapTime = 0.f;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> DuelistLineWarning;
    void TickDuelistState(float DeltaSeconds);
    void OnDuelistDamaged();
    float GetDuelistIncomingScale() const;
    bool CanUseDuelistMove(int32 Move, float Distance) const;
    void DuelistBasicAttack(APawn* Player);
    void DealDuelistDamage(int32 Amount);
    void DealDuelistSplash(const FVector& Center, float Radius, int32 Amount);
    void ApplyDuelistSlow();
#if WITH_EDITOR
    bool bDuelistProbe = false;
    int32 DuelistProbeDamage = 0;
    int32 DuelistProbeSlows = 0;
    int32 DuelistProbeCasts = 0;
    int32 DuelistProbeShots = 0;
public:
    int32 RunDuelistSkillProbe(APawn* Player);
    FString RunDuelistDecisionProbe(APawn* Player);
    int32 RunDuelistPassiveProbe(APawn* Player);
private:
#endif
    int32 DuelistMove = -1;
    float DuelistCooldowns[3] = {0.f, 0.f, 0.f};
    bool bHeavyHostileTurret = false;
    TArray<TWeakObjectPtr<ARougeEnemy>> OwnedTurrets;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> DuelistWarning;
    int32 DuelistStacks = 0;
    FVector DuelistAim = FVector::ForwardVector;
    void TickBoss(float DeltaSeconds, APawn* Player);
    void TickDuelist(float DeltaSeconds, APawn* Player);
    void SetBossStage(int32 Stage);
    void ResolveBossImpact(APawn* Player);
    void ResolveDuelistMove(APawn* Player);
	float RepathRemaining = 0;
	FVector LastGoal = FVector::ZeroVector;
	FVector LastFeet = FVector::ZeroVector;
	/** 当前追击/攻击目标（玩家或炮台）；前摇期间锁定不切换 */
	TWeakObjectPtr<AActor> FocusTarget;
	void StopChasing();
	bool Chase(const FVector& TargetFeet, float DeltaSeconds, bool bDirect = false);
};
