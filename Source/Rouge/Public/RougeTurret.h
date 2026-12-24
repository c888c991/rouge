#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RougeTurret.generated.h"

class ARougeEnemy;
class ARougeGameMode;
class UStaticMeshComponent;

/**
 * 机械大师的炮台实体：只负责外观、朝向与发射节奏的视觉表现。
 * 索敌、开火、伤害与计时都由 ARougeGameMode 的 TickMachinist 驱动，
 * 这样弹窗暂停与整层回档的口径与其它技能一致。
 */
UCLASS()
class ROUGE_API ARougeTurret : public AActor
{
	GENERATED_BODY()

public:
	ARougeTurret();
	virtual void Tick(float DeltaSeconds) override;

	void Init(ARougeGameMode* InMode, bool bInHeavy);
	void AimAt(const FVector& TargetLocation, float DeltaSeconds);
	void PulseFire();
	void SetSilenced(bool bSilenced);
	bool IsHeavy() const { return bHeavy; }
	/** 枪口世界坐标，用于命中反馈 */
	FVector GetMuzzleLocation() const;
	/** 炮口朝向（世界空间），用于迫击炮开炮特效；无 Head 时退回炮台朝向 */
	FVector GetAimDirection() const;

	/** 炮台血量：部署时由 GameMode 按调参写入（哨戒约承受 10 次普通敌人攻击，火力支援约 15 次） */
	int32 HP = 0;
	int32 MaxHP = 0;
	/** 血量归零：由 GameMode 在敌人攻击结算后移除并触发回收协议 */
	void SetMaxHealth(int32 InMaxHP);
	void ApplyDamage(int32 Amount);
	bool IsDestroyed() const { return HP <= 0; }
	float GetHealthRatio() const { return MaxHP > 0 ? FMath::Clamp(static_cast<float>(HP) / static_cast<float>(MaxHP), 0.f, 1.f) : 0.f; }
	/** 血条在炮台头顶的世界坐标锚点 */
	FVector GetHealthBarAnchor() const;

	/** 距离下一次开火的秒数，由 GameMode 扣减 */
	float FireTimer = 0.f;
	/** 该炮台自身的过热保护剩余秒数（>0 表示停火冷却中）；新部署的炮台为 0，不受其它炮台影响 */
	float OverheatTime = 0.f;
	/** 火力支援炮台累计开火次数，用于「过量填充」每第 N 次炮击判定 */
	int32 VolleyCount = 0;
	/** 该炮台触发过量填充的次数（调试/展示用） */
	int32 OverfillCount = 0;
	bool IsOverheated() const { return OverheatTime > 0.f; }
	/** 当前锁定的敌人，供曳光弹判定「炮台正在锁定的目标」 */
	TWeakObjectPtr<ARougeEnemy> CurrentTarget;

private:
	UPROPERTY() TObjectPtr<USceneComponent> TurretRoot;
	UPROPERTY() TObjectPtr<USceneComponent> Head;
	UPROPERTY() TObjectPtr<USceneComponent> MuzzleAnchor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lamp;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flash;
	/** 受击闪光用的主体部件（哨戒机身 / 迫击炮炮座） */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyCore;

	TWeakObjectPtr<ARougeGameMode> Mode;
	bool bHeavy = false;
	bool bSilencedVisual = false;
	float Glow = 0.f;
	float DesiredYaw = 0.f;
	float DesiredPitch = 0.f;
	float CurrentYaw = 0.f;
	float HitFlash = 0.f;

	void RefreshLamp();
};
