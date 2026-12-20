#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GreyboxCharacter.generated.h"

class UCameraComponent;

/**
 * 灰盒第一人称角色：WASD 移动、鼠标视角、重力与碰撞、跳跃。
 * M2 起：左键 → 通知 ARougeGameMode 进行占位手枪射线射击；Tab → 开关技能库列表。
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
	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyTuning();

	/** Tab 上一次是否按下（边沿触发开关技能库） */
	bool bTabWasDown = false;
};
