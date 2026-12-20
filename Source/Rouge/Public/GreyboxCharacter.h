#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GreyboxCharacter.generated.h"

class UCameraComponent;

/**
 * 灰盒第一人称角色：WASD 移动、鼠标视角、重力与碰撞、跳跃。
 * M1 不含武器与射击。移速 / 跳跃 / 鼠标灵敏度读灰盒调参表。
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
};
