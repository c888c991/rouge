#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RougeFeedback.generated.h"

class USoundWave;
struct FGreyboxTuningRow;

// 仅负责世界中的短时表现。两组循环复用的方块不参与伤害判定。
UCLASS()
class ARougeFeedback : public AActor
{
	GENERATED_BODY()

public:
	ARougeFeedback();
	void Initialize(const FGreyboxTuningRow& Settings);
	void Sound(FName Name, float Pitch = 1.f);
	void Eject(const FVector& Eye, const FVector& Aim);
	void Wall(const FHitResult& Hit);
	void Blood(FVector Point, FVector Direction, bool bKilled, bool bElite);
	void HeatMarker(FVector Point);
	void HeatBurst(FVector Point, float Radius);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece
	{
		UStaticMeshComponent* Mesh = nullptr;
		FVector Velocity = FVector::ZeroVector;
		float Life = 0;
		bool bResting = false;
	};

	struct FPool
	{
		TArray<FPiece> Items;
		int32 Cursor = 0;
		int32 Limit = 0;
	};

	FPool Debris;
	FPool Marks;
	UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Sounds;
	float Volume = 0;
	float DebrisLife = 0;
	float MarkLife = 0;
	float BloodLife = 0;
	FPiece& Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life);
};
