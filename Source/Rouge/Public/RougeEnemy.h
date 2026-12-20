#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RougeEnemy.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ARougeGameMode;

/**
 * 占位敌人（M2）：纯色圆柱方块，从刷怪口出现后直线逼近玩家、贴近后按间隔造成接触伤害。
 * 血量/移速/伤害/间隔/距离/体型全部由 ARougeGameMode 从灰盒调参表传入。
 * M2 不做寻路、受击硬直、精英与正式 AI（M4 接入）。
 */
UCLASS()
class ROUGE_API ARougeEnemy : public AActor
{
	GENERATED_BODY()

public:
	ARougeEnemy();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rouge")
	TObjectPtr<UStaticMeshComponent> Mesh;

	void InitEnemy(
		ARougeGameMode* InGameMode,
		int32 InMaxHP,
		float InMoveSpeed,
		int32 InContactDamage,
		float InAttackInterval,
		float InAttackRange,
		float InRadius,
		float InHalfHeight);

	/** 受击；血量归零时通知游戏模式并销毁自身 */
	void ApplyHit(int32 Damage);

	int32 GetHP() const { return HP; }
	int32 GetMaxHP() const { return MaxHP; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	TWeakObjectPtr<ARougeGameMode> GameMode;

	int32 HP = 50;
	int32 MaxHP = 50;
	float MoveSpeed = 220.f;
	int32 ContactDamage = 8;
	float AttackInterval = 1.f;
	float AttackRange = 120.f;
	float AttackCooldown = 0.f;
	float HalfHeight = 90.f;
	bool bDead = false;
};
