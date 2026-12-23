#include "RougeFeedback.h"
#include "RougeShapes.h"
#include "RougeTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

void ARougeFeedback::HeatMarker(FVector Point)
{
	Place(Marks, Point, FVector(11.f), FLinearColor(6.f, 1.35f, .08f), .085f);
}

void ARougeFeedback::HeatBurst(FVector Point, float Radius)
{
	Point.Z -= 48.f;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const float Angle = Index * 2.f * PI / 12.f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		Place(Marks, Point + Out * Radius, FVector(13.f, 13.f, 9.f), FLinearColor(7.f, 1.7f, .09f), .22f);
		auto& Chip = Place(Debris, Point + Out * 18.f + FVector(0, 0, 18), FVector(8.f), FLinearColor(6.f, 2.5f, .12f), .28f);
		Chip.Velocity = Out * 310.f + FVector(0, 0, 240.f);
	}
	Sound(TEXT("Wall"), .72f);
}

ARougeFeedback::ARougeFeedback()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

void ARougeFeedback::Initialize(const FGreyboxTuningRow& Settings)
{
	Debris.Limit = FMath::Clamp(Settings.MaxChips, 1, 512);
	Marks.Limit = FMath::Clamp(Settings.MaxMarks, 1, 256);
	Volume = Settings.CombatVolume;
	DebrisLife = Settings.ChipLifetime;
	MarkLife = Settings.MarkLifetime;
	BloodLife = Settings.DeathTime;
	for (const TCHAR* Name : {TEXT("Shot"), TEXT("Reload"), TEXT("Latch"), TEXT("Empty"),
		TEXT("Slash"), TEXT("Impact"), TEXT("Kill"), TEXT("Wall")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Greybox/Audio/S_M45_%s.S_M45_%s"), Name, Name);
		Sounds.Add(FName(Name), LoadObject<USoundWave>(nullptr, *Path));
	}
}

void ARougeFeedback::Sound(FName Name, float Pitch)
{
	if (USoundWave* Clip = Sounds.FindRef(Name))
	{
		UGameplayStatics::PlaySound2D(this, Clip, Volume, Pitch);
	}
}

ARougeFeedback::FPiece& ARougeFeedback::Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life)
{
	if (Pool.Cursor == Pool.Items.Num())
	{
		auto& Slot = Pool.Items.AddDefaulted_GetRef();
		Slot.Mesh = RougeShapes::Box(RootComponent, NAME_None, Point, Size, Color);
	}
	FPiece& Piece = Pool.Items[Pool.Cursor];
	Pool.Cursor = (Pool.Cursor + 1) % Pool.Limit;
	Piece.Mesh->SetWorldLocationAndRotation(Point, FRotator::ZeroRotator);
	Piece.Mesh->SetWorldScale3D(Size / 100.);
	Piece.Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color));
	Piece.Mesh->SetVisibility(true);
	Piece.Life = Life;
	Piece.Velocity = FVector::ZeroVector;
	Piece.bResting = false;
	return Piece;
}

void ARougeFeedback::Eject(const FVector& Eye, const FVector& Aim)
{
	const FRotationMatrix Basis(Aim.Rotation());
	const FVector Right = Basis.GetUnitAxis(EAxis::Y);
	const FVector Up = Basis.GetUnitAxis(EAxis::Z);
	auto& Case = Place(Debris, Eye + Aim * 35 + Right * 15 - Up * 10,
		{3,1.3,1.3}, FLinearColor(1,.52,.06), DebrisLife);
	Case.Velocity = Right * 145 + Up * 120 - Aim * 18;
}

void ARougeFeedback::Wall(const FHitResult& Hit)
{
	Sound(TEXT("Wall"), FMath::FRandRange(.9f,1.1f));
	const FVector N = Hit.ImpactNormal;
	auto& Mark = Place(Marks, Hit.ImpactPoint + N * .2, {.25,6,6}, FLinearColor(.012,.008,.006), MarkLife);
	Mark.Mesh->SetWorldRotation(N.Rotation());
	for (int32 I = 0; I < 6; ++I)
	{
		auto& Chip = Place(Debris, Hit.ImpactPoint + N * 2, FVector(FMath::FRandRange(1.4f,3.8f)),
			I == 0 ? FLinearColor(3,1,.05) : FLinearColor(.24,.21,.18), BloodLife);
		Chip.Velocity = FMath::VRandCone(N, 1.3f) * FMath::FRandRange(100.f,320.f);
	}
}

void ARougeFeedback::Blood(FVector Point, FVector Direction, bool bKilled, bool bElite)
{
	Sound(bKilled ? TEXT("Kill") : TEXT("Impact"), bElite ? .8f : 1.f);
	const int32 Count = bKilled ? (bElite ? 36 : 26) : 9;
	for (int32 I = 0; I < Count; ++I)
	{
		const bool bArmor = bKilled && I % 3 == 0;
		const double Side = bArmor ? FMath::FRandRange(10.f,23.f) : FMath::FRandRange(3.f,8.f);
		const FVector Scatter = FMath::VRand();
		FLinearColor Color = I % 2 ? FLinearColor(1.15f,.005f,.01f) : FLinearColor(.44f,.003f,.008f);
		if (bArmor) Color = bElite ? FLinearColor(1,.44,.02) : FLinearColor(.06,.07,.09);
		auto& Piece = Place(Debris, Point + Scatter * (bKilled ? 30 : 9), FVector(Side),
			Color, bKilled ? DebrisLife : BloodLife);
		Piece.Velocity = Scatter * FMath::FRandRange(110.f,330.f) + Direction * (bKilled ? 125 : 45);
		Piece.Velocity.Z += bKilled ? 205 : 85;
	}
}

void ARougeFeedback::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (FPool* Pool : {&Debris, &Marks})
	{
		for (FPiece& Piece : Pool->Items)
		{
			if (Piece.Life <= 0) continue;
			Piece.Life -= DeltaSeconds;
			if (Piece.Life <= 0)
			{
				Piece.Mesh->SetVisibility(false);
				continue;
			}
			if (Pool == &Marks || Piece.bResting) continue;
			const FVector Start = Piece.Mesh->GetComponentLocation();
			Piece.Velocity.Z += GetWorld()->GetGravityZ() * DeltaSeconds;
			const FVector End = Start + Piece.Velocity * DeltaSeconds;
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				Piece.Mesh->SetWorldLocation(Hit.ImpactPoint + Hit.ImpactNormal * Piece.Mesh->Bounds.BoxExtent.GetMin());
				Piece.Velocity = Piece.Velocity.MirrorByVector(Hit.ImpactNormal) * .36;
				Piece.bResting = Piece.Velocity.SizeSquared() < FMath::Square(75.);
			}
			else
			{
				Piece.Mesh->SetWorldLocation(End);
				Piece.Mesh->AddLocalRotation(FRotator(360,180,470) * DeltaSeconds);
			}
		}
	}
}
