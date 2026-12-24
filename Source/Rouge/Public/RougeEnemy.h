#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RougeEnemy.generated.h"

class ARougeGameMode;

UCLASS()
class ROUGE_API ARougeEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	ARougeEnemy();
	virtual void Tick(float DeltaSeconds) override;
	void InitEnemy(ARougeGameMode* Mode, bool bElite);
	void InitBoss(ARougeGameMode* Mode);
	bool IsBoss() const { return bBoss; }
	void ApplyHit(int32 Damage, FVector Direction, float KnockbackOverride = -1.f);
	void PauseFromHeat(float Seconds) { Stun = FMath::Max(Stun, Seconds); Windup = 0.f; StopChasing(); FocusTarget = nullptr; }
	bool IsElite() const { return bHeavy; }
	int32 GetHP() const { return HP; }
	int32 GetMaxHP() const { return MaxHP; }
	/** 当前锁定的追击/攻击目标（玩家或炮台），用于炮台仇恨上限统计 */
	AActor* GetFocusTarget() const { return FocusTarget.Get(); }

private:
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Chest;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Arm;
	TWeakObjectPtr<ARougeGameMode> GameMode;
	FLinearColor Armor;
	int32 HP = 0;
	int32 MaxHP = 0;
	int32 ContactDamage = 0;
	float Windup = 0;
	float Cooldown = 0;
	float Stun = 0;
	bool bHeavy = false;
	bool bBoss = false;
	float RepathRemaining = 0;
	FVector LastGoal = FVector::ZeroVector;
	FVector LastFeet = FVector::ZeroVector;
	/** 当前追击/攻击目标（玩家或炮台）；前摇期间锁定不切换 */
	TWeakObjectPtr<AActor> FocusTarget;
	void StopChasing();
	bool Chase(const FVector& TargetFeet, float DeltaSeconds);
};
