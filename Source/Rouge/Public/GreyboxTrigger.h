#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GreyboxTrigger.generated.h"

class UBoxComponent;

/**
 * 灰盒占位触发区：玩家进入时在屏幕上显示一行提示文字。
 * M1 用于楼梯顶部平台显示「→ 2F（M2 接入）」。
 */
UCLASS()
class ROUGE_API AGreyboxTrigger : public AActor
{
	GENERATED_BODY()

public:
	AGreyboxTrigger();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Greybox")
	TObjectPtr<UBoxComponent> TriggerBox;

	/** 进入触发区时显示的提示文字 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Greybox")
	FString HintText = TEXT("→ 2F（M2 接入）");

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnOverlapBegin(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
