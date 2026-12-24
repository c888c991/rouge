#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GreyboxCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;

/**
 * 灰盒第一人称角色：WASD 移动、鼠标视角、重力与碰撞、跳跃。
 * 1/2 切换枪刀，左键攻击，R 换弹；Tab → 开关技能库列表。
 * 移速 / 跳跃 / 鼠标灵敏度读灰盒调参表。
 */
UCLASS()
class ROUGE_API AGreyboxCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGreyboxCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Greybox")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

protected:
	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyTuning();
	void UpdateMotion(float Dt);
	float MouseSensitivity = 1.f;
	float BobHeight = 0;
	float StrideLength = 1;
	float Stride = 0;
	float WalkBlend = 0;
	float AimSway = 0;
	float LandingDepth = 0;
	float LandingDuration = 0;
	float LandingRemaining = 0;
	float LandingStrength = 0;
	UPROPERTY() TObjectPtr<USceneComponent> Flash;
	void BuildWeapons();
	void PoseWeapons(const class ARougeGameMode& Mode);
	UPROPERTY() TObjectPtr<USceneComponent> Grip;
	UPROPERTY() TObjectPtr<USceneComponent> Pistol;
	UPROPERTY() TObjectPtr<USceneComponent> Knife;
	/** 疾风剑豪（ARCH_04）流派特有武器：太刀静态网格（资产缺失时退回小刀方块） */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Katana;
	/** M5.6 武器大师：三把枪的模型（素材包导入的静态网格，挂在 Grip 下，切枪时切可见性） */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WMAk;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WMAa12;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WMAwp;

	/** Tab 上一次是否按下（边沿触发开关技能库） */
	bool bTabWasDown = false;
};
