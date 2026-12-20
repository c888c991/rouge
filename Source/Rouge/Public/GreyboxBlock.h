#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GreyboxBlock.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * 灰盒方块：引擎自带立方体 + 纯色。
 * 尺寸用 Scale 表示（Cube 原始边长 100 cm），颜色由 BlockColor 决定。
 * M1—M4 的地面、墙、掩体、刷怪口色块全部用它。
 */
UCLASS()
class ROUGE_API AGreyboxBlock : public AActor
{
	GENERATED_BODY()

public:
	AGreyboxBlock();

	/** 方块三向尺寸，单位厘米 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Greybox")
	FVector BlockSize = FVector(100.f, 100.f, 100.f);

	/** 方块颜色（线性） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Greybox")
	FLinearColor BlockColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);

	/** 是否参与碰撞与阻挡（地面/墙/掩体为 true，纯色标记块为 false） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Greybox")
	bool bBlockCollision = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Greybox")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 按当前属性刷新网格缩放与颜色；构造与属性改动时自动调用 */
	UFUNCTION(BlueprintCallable, Category = "Greybox")
	void RefreshBlock();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	void ApplyColor();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
