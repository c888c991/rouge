#include "RougeGameMode.h"
#include "RougeShapes.h"
#include "GreyboxBlock.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

FString ARougeGameMode::GetFaultDisplayLabel() const
{
	const float T = LiftTravelElapsed;
	if (T < .55f) return TEXT("04F  ^");
	if (T < 1.f) return TEXT("ERR");
	const int32 Step = FMath::Clamp(FMath::FloorToInt((T - 1.f) / .65f), 0, 4);
	const TCHAR* Labels[] = { TEXT("04F  v"), TEXT("03F  v"), TEXT("02F  v"), TEXT("01F  v"), TEXT("B1  v") };
	return Labels[Step];
}

void ARougeGameMode::StartLiftFaultFx()
{
	ClearLiftFaultFx();
	bFaultCuePlayed = bFaultImpactPlayed = false;
	if (!FloorAnchors.Cab.IsValid()) return;
	FActorSpawnParameters Params;
	Params.OverrideLevel = GetWorld()->PersistentLevel;
	AActor* Actor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Actor) return;
	LiftFaultActor = Actor;
	auto* Root = NewObject<USceneComponent>(Actor, TEXT("LiftFaultRoot"));
	Actor->SetRootComponent(Root);
	Root->RegisterComponent();
	Actor->SetActorLocationAndRotation(FloorAnchors.Cab->GetActorLocation(), FloorAnchors.Cab->GetActorRotation());
	const FLinearColor Steel(.16f,.21f,.25f), Dark(.035f,.045f,.055f), Hot(1.f,.32f,.045f);
	LiftFaultPanel = RougeShapes::Box(Root, TEXT("LooseCeiling"), FVector(-35,-105,303), FVector(135,105,8), Steel);
	RougeShapes::Box(Root, TEXT("WallDentA"), FVector(-130,-196,176), FVector(96,7,118), Dark);
	RougeShapes::Box(Root, TEXT("WallDentB"), FVector(82,196,211), FVector(105,7,88), Dark);
	// Thin, angled marks on the inside of the door.
	for (int32 I=0; I<6; ++I)
	{
		const FString Name = FString::Printf(TEXT("DoorScar%d"), I);
		auto* Mark = RougeShapes::Box(Root, FName(*Name),
			FVector(181.f, -105.f + I*7.f, 205.f - I*12.f), FVector(2.f, 2.5f, 17.f), Dark);
		Mark->SetRelativeRotation(FRotator(0.f, 0.f, 28.f + (I%2)*16.f));
		LiftFaultScars.Add(Mark);
	}
	auto* Branch = RougeShapes::Box(Root, TEXT("DoorScarBranch"), FVector(181,-74,151), FVector(2,2,24), Dark);
	Branch->SetRelativeRotation(FRotator(0,0,-47));
	LiftFaultScars.Add(Branch);
	auto* BentTrim = RougeShapes::Box(Root, TEXT("BentDoorTrim"), FVector(176,-132,246), FVector(7,72,9), Steel);
	BentTrim->SetRelativeRotation(FRotator(0,0,-9));
	LiftFaultScars.Add(BentTrim);
	for (int32 I=0; I<12; ++I)
	{
		const FString Name = FString::Printf(TEXT("FaultChip%d"), I);
		LiftFaultFragments.Add(RougeShapes::Box(Root, FName(*Name), FVector::ZeroVector,
			FVector(5 + I%3*3, 5 + I%2*4, 4 + I%4*2), I%3 ? Steel : Hot));
	}
	auto* Light = NewObject<UPointLightComponent>(Actor, TEXT("FaultEmergencyLight"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0,0,250));
	Light->SetCastShadows(false);
	Light->SetLightColor(FLinearColor(1.f,.12f,.025f));
	Light->SetAttenuationRadius(450.f);
	Light->SetIntensity(1800.f);
	Light->RegisterComponent();
	Light->SetVisibility(false);
	LiftFaultLight = Light;
	for (auto& Piece : LiftFaultFragments) if (Piece.IsValid()) Piece->SetVisibility(false);
	if (LiftFaultPanel.IsValid()) LiftFaultPanel->SetVisibility(false);
}

void ARougeGameMode::TickLiftFaultFx()
{
	const float T = LiftTravelElapsed;
	if (T >= .55f && !bFaultCuePlayed)
	{
		bFaultCuePlayed = true;
		PlayLiftCue(TEXT("Fault"));
	}
	const bool bBroken = T >= .55f;
	const float Age = FMath::Max(0.f, T - .55f);
	if (LiftFaultPanel.IsValid())
	{
		LiftFaultPanel->SetVisibility(bBroken);
		LiftFaultPanel->SetRelativeRotation(FRotator(-22.f * FMath::Clamp(Age * 5.f, 0.f, 1.f), 0, 7.f * FMath::Clamp(Age * 5.f, 0.f, 1.f)));
	}
	if (LiftFaultLight.IsValid())
	{
		LiftFaultLight->SetVisibility(bBroken);
		// A steady emergency lamp after the initial fault, with a restrained pulse.
		LiftFaultLight->SetIntensity(1500.f + 250.f * FMath::Exp(-Age * 3.f));
	}
	for (int32 I=0; I<LiftFaultFragments.Num(); ++I)
	{
		auto* Piece = LiftFaultFragments[I].Get();
		if (!Piece) continue;
		Piece->SetVisibility(bBroken && LiftReadyElapsed <= 0.f);
		const float P = FMath::Fmod(Age * (1.6f + .08f * I) + .137f * I, 1.f);
		Piece->SetRelativeLocation(FVector(-155.f + (I * 47)%300, -170.f + (I * 71)%330, 24.f + P * 275.f));
		Piece->SetRelativeRotation(FRotator(P * 160.f, I * 31.f, P * 90.f));
	}
	if (LiftReadyElapsed > 0.f && !bFaultImpactPlayed)
	{
		bFaultImpactPlayed = true;
		StopLiftMotor();
		PlayLiftCue(TEXT("Crash"));
	}
}

void ARougeGameMode::ClearLiftFaultFx()
{
	if (LiftFaultActor.IsValid()) LiftFaultActor->Destroy();
	LiftFaultActor.Reset();
	LiftFaultPanel.Reset();
	LiftFaultLight.Reset();
	LiftFaultFragments.Reset();
	LiftFaultScars.Reset();
}
