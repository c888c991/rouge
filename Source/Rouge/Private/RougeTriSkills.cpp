#include "RougeGameMode.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "RougeEnemy.h"
#include "RougeFeedback.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace
{
	enum { Fire, Ice, Lightning };
	const FName Spells[] = { TEXT("SKILL_01_00"), TEXT("SKILL_01_01"), TEXT("TS_LIGHTNING") };
	const FName Scope(TEXT("TS_SCOPE"));
	const FName Resonance(TEXT("TS_RESONANCE"));
	const FName Caster(TEXT("TS_CASTER"));
	const FName Magazine(TEXT("SKILL_01_02"));

	FVector TargetPoint(const ARougeEnemy* Enemy)
	{
		return Enemy->GetActorLocation() + FVector(0.f, 0.f, 26.f);
	}
}

void ARougeGameMode::PlayTriEffect(int32 Element, const FVector& Start, const FVector& End, float Scale)
{
	const TCHAR* SoundPaths[] =
	{
		TEXT("/Game/Greybox/Audio/S_Tri_FireCast.S_Tri_FireCast"),
		TEXT("/Game/Greybox/Audio/S_Tri_IceCast.S_Tri_IceCast"),
		TEXT("/Game/Greybox/Audio/S_Tri_LightningCast.S_Tri_LightningCast")
	};
	static TWeakObjectPtr<USoundWave> Sounds[3];
	if (!Sounds[Element].IsValid())
		Sounds[Element] = LoadObject<USoundWave>(nullptr, SoundPaths[Element]);
	if (Sounds[Element].IsValid())
		UGameplayStatics::PlaySoundAtLocation(this, Sounds[Element].Get(), End, .9f, FMath::FRandRange(.97f, 1.03f));

	const TCHAR* Paths[] =
	{
		TEXT("/Game/EmberLight/Effects/NS_EmberFireball.NS_EmberFireball"),
		TEXT("/Game/WinterLight/Effects/NS_WinterIceLance.NS_WinterIceLance"),
		TEXT("/Game/StormLight/Effects/NS_StormLightningBolt.NS_StormLightningBolt")
	};
	static TWeakObjectPtr<UNiagaraSystem> Systems[3];
	if (!Systems[Element].IsValid())
		Systems[Element] = LoadObject<UNiagaraSystem>(nullptr, Paths[Element]);
	if (!Systems[Element].IsValid()) return;
	UNiagaraComponent* FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		this, Systems[Element].Get(), End, FRotator::ZeroRotator, FVector::OneVector, true, false);
	if (!FX) return;
	// 明显放大命中特效，并提高发光强度；仍复用原系统，控制额外开销。
	const float Size[] = { 2.0f, 2.3f, 1.8f };
	const float Brightness[] = { 1.8f, 1.55f, 1.65f };
	FX->SetVariableVec3(TEXT("User.Source"), Start - End);
	FX->SetVariableFloat(TEXT("User.Size"), Size[Element] * Scale);
	FX->SetVariableFloat(TEXT("User.Brightness"), Brightness[Element]);
	FX->SetVariableFloat(TEXT("User.CircleOpacity"), 0.f);
	FX->SetVariableFloat(TEXT("User.WindUp"), 0.f);
	if (Element == Lightning)
	{
		FX->SetVariableFloat(TEXT("User.Second"), 0.f);
		FX->SetVariableFloat(TEXT("User.Thickness"), 1.1f);
	}
	FX->Activate(true);
	FTimerHandle StopHandle;
	const TWeakObjectPtr<UNiagaraComponent> WeakFX(FX);
	GetWorldTimerManager().SetTimer(StopHandle, [WeakFX]()
	{
		if (UNiagaraComponent* Live = WeakFX.Get()) Live->DestroyComponent();
	}, Element == Lightning ? .36f : 1.05f, false);
}

void ARougeGameMode::ApplyTriSlow(ARougeEnemy* Enemy, float Fraction, float Duration, uint8 SourceMask)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0) return;
	const float Strength = Enemy->IsBoss() ? Fraction * .5f : Fraction;
	TArray<FTriSlow>& Slows = TriSlows.FindOrAdd(Enemy);
	FTriSlow* Existing = Slows.FindByPredicate([Strength, SourceMask](const FTriSlow& Slow)
	{
		return Slow.SourceMask == SourceMask && FMath::IsNearlyEqual(Slow.Strength, Strength);
	});
	if (Existing) Existing->Time = FMath::Max(Existing->Time, Duration);
	else Slows.Add({Strength, Duration, SourceMask});
	Enemy->GetCharacterMovement()->MaxWalkSpeed = FMath::Min(
		Enemy->GetCharacterMovement()->MaxWalkSpeed, Core.Tuning.EnemyMoveSpeed * (1.f - Strength));
}

void ARougeGameMode::TickTriSkills(float DeltaSeconds)
{
	for (auto It = ActiveCooldowns.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaSeconds;
		if (It.Value() <= 0.f) It.RemoveCurrent();
	}
	TriSpeedTime = FMath::Max(0.f, TriSpeedTime - DeltaSeconds);
	TriMarkerTimer -= DeltaSeconds;
	for (auto It = TriMarks.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		It.Value().Time -= DeltaSeconds;
		if (!Enemy || Enemy->GetHP() <= 0 || It.Value().Time <= 0.f)
		{
			It.RemoveCurrent();
			continue;
		}
		if (Feedback && TriMarkerTimer <= 0.f)
			Feedback->ElementMarker(Enemy->GetActorLocation() + FVector(0, 0, Enemy->GetSimpleCollisionHalfHeight() + 25.f), It.Value().Element);
	}
	if (TriMarkerTimer <= 0.f) TriMarkerTimer = .10f;
	for (auto It = TriSlows.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		if (!Enemy || Enemy->GetHP() <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		float Strength = 0.f;
		for (FTriSlow& Slow : It.Value()) Slow.Time -= DeltaSeconds;
		It.Value().RemoveAll([](const FTriSlow& Slow) { return Slow.Time <= 0.f; });
		for (const FTriSlow& Slow : It.Value()) Strength = FMath::Max(Strength, Slow.Strength);
		Enemy->GetCharacterMovement()->MaxWalkSpeed = Core.Tuning.EnemyMoveSpeed * (1.f - Strength);
		if (It.Value().IsEmpty()) It.RemoveCurrent();
	}
}

void ARougeGameMode::ClearTriEncounter()
{
	for (const auto& Pair : TriSlows)
		if (ARougeEnemy* Enemy = Pair.Key.Get())
			Enemy->GetCharacterMovement()->MaxWalkSpeed = Core.Tuning.EnemyMoveSpeed;
	TriSlows.Reset();
	TriMarks.Reset();
	ActiveCooldowns.Reset();
	TriSpeedTime = 0.f;
	TriMarkerTimer = 0.f;
	bTriReloadShot = false;
}

void ARougeGameMode::ClearRemovedSkill(FName SkillId)
{
	ActiveCooldowns.Remove(SkillId);
	const int32 FoundryIndex = GetFoundrySkillIndex(SkillId);
	if (FoundryIndex != INDEX_NONE)
	{
		FoundryCooldowns[FoundryIndex] = 0.f;
		if (FoundryIndex == 2) FoundryCoolingChargesUsed = 0;
	}
	for (int32 Element = 0; Element < UE_ARRAY_COUNT(Spells); ++Element)
	{
		if (SkillId != Spells[Element]) continue;
		for (auto It = TriMarks.CreateIterator(); It; ++It)
			if (It.Value().Element == Element) It.RemoveCurrent();
		for (auto& Pair : TriSlows)
		{
			Pair.Value.RemoveAll([Element](const FTriSlow& Slow) { return (Slow.SourceMask & (1 << Element)) != 0; });
			if (ARougeEnemy* Enemy = Pair.Key.Get())
			{
				float Strength = 0.f;
				for (const FTriSlow& Slow : Pair.Value) Strength = FMath::Max(Strength, Slow.Strength);
				Enemy->GetCharacterMovement()->MaxWalkSpeed = Core.Tuning.EnemyMoveSpeed * (1.f - Strength);
			}
		}
	}
	if (SkillId == Caster) TriSpeedTime = 0.f;
	if (SkillId == Magazine)
	{
		bTriReloadShot = false;
		for (auto& Pair : TriMarks) Pair.Value.bReloadBonus = false;
	}
}

void ARougeGameMode::ExtendTriMark(ARougeEnemy* Enemy)
{
	const int32 Level = Run.GetSkillLevel(Magazine);
	if (Level <= 0) return;
	if (FTriMark* Mark = TriMarks.Find(Enemy))
	{
		Mark->Time = FMath::Min(Mark->Time + (Level == 1 ? 2.f : 4.f), 11.f + (Run.GetSkillLevel(Scope) > 0 ? 2.f : 0.f) + 4.f);
		Mark->bReloadBonus = Level >= 3;
	}
}

bool ARougeGameMode::UseTriSkill(FName SkillId, const FVector& Start, const FVector& Direction)
{
	int32 Element = INDEX_NONE;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Spells); ++Index)
		if (Spells[Index] == SkillId) Element = Index;
	if (Element == INDEX_NONE) return false;

	const int32 Level = Run.GetSkillLevel(SkillId);
	const int32 ScopeLevel = Run.GetSkillLevel(Scope);
	const int32 CasterLevel = Run.GetSkillLevel(Caster);
	const int32 ResonanceLevel = Run.GetSkillLevel(Resonance);
	const float RadiusMultiplier = ScopeLevel >= 2 ? 1.15f : 1.f;
	const float MarkDuration = ScopeLevel > 0 ? 13.f : 11.f;
	const float CooldownMultiplier = CasterLevel >= 2 ? .85f : CasterLevel == 1 ? .92f : 1.f;
	const float Cooldowns[] = { 7.f, 8.f, 8.f };
	const FVector Muzzle = Start + Direction * 36.f + Direction.Rotation().RotateVector(FVector(0, 20, -27));
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	const FVector RayEnd = Start + Direction * Core.Tuning.PistolRange;
	auto IsAlive = [](ARougeEnemy* Enemy) { return IsValid(Enemy) && Enemy->GetHP() > 0; };
	auto CanReach = [this, &Params](const FVector& Point, ARougeEnemy* Target, ARougeEnemy* Origin)
	{
		FCollisionQueryParams Query(Params);
		if (Origin) Query.AddIgnoredActor(Origin);
		FHitResult Hit;
		return !GetWorld()->LineTraceSingleByChannel(Hit, Point, TargetPoint(Target), ECC_Visibility, Query)
			|| Hit.GetActor() == Target;
	};

	TArray<ARougeEnemy*> Targets;
	FHitResult Hit;
	GetWorld()->LineTraceSingleByChannel(Hit, Start, RayEnd, ECC_Visibility, Params);
	ARougeEnemy* First = Cast<ARougeEnemy>(Hit.GetActor());
	if (!IsAlive(First))
	{
		if (Element == Lightning) return true;
		SetActiveSkillCooldown(SkillId, Cooldowns[Element] * CooldownMultiplier);
		PlayTriEffect(Element, Muzzle, Hit.bBlockingHit ? Hit.ImpactPoint : RayEnd);
		return true;
	}

	SetActiveSkillCooldown(SkillId, Cooldowns[Element] * CooldownMultiplier);
	Targets.Add(First);
	if (Element != Ice) PlayTriEffect(Element, Muzzle, TargetPoint(First));
	if (Element == Fire)
	{
		const float Radius = (Level >= 2 ? 260.f : 200.f) * RadiusMultiplier;
		for (ARougeEnemy* Enemy : ActiveEnemies)
			if (Enemy != First && IsAlive(Enemy) && FVector::DistSquared(TargetPoint(First), TargetPoint(Enemy)) <= FMath::Square(Radius)
				&& CanReach(TargetPoint(First), Enemy, First))
				Targets.Add(Enemy);
	}
	else if (Element == Ice)
	{
		const float Width = 40.f * RadiusMultiplier;
		for (ARougeEnemy* Enemy : ActiveEnemies)
		{
			if (Enemy == First || !IsAlive(Enemy)) continue;
			const FVector Delta = TargetPoint(Enemy) - Start;
			const float Along = FVector::DotProduct(Delta, Direction);
			if (Along <= Hit.Distance || Along > Core.Tuning.PistolRange ||
				(Delta - Along * Direction).SizeSquared() > FMath::Square(Width)) continue;
			Targets.Add(Enemy);
		}
		Targets.Sort([&Start](const ARougeEnemy& A, const ARougeEnemy& B)
		{
			return FVector::DistSquared(Start, TargetPoint(&A)) < FVector::DistSquared(Start, TargetPoint(&B));
		});
		TArray<ARougeEnemy*> Pierced;
		for (ARougeEnemy* Enemy : Targets)
		{
			FHitResult Block;
			if (Enemy != First && GetWorld()->LineTraceSingleByChannel(Block, Start, TargetPoint(Enemy), ECC_Visibility, Params)
				&& Block.GetActor() != Enemy) continue;
			Pierced.Add(Enemy);
			Params.AddIgnoredActor(Enemy);
			if (Pierced.Num() >= (Level >= 2 ? 3 : 2)) break;
		}
		Params = FCollisionQueryParams();
		Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
		Targets = MoveTemp(Pierced);
		if (!Targets.IsEmpty()) PlayTriEffect(Ice, Muzzle, TargetPoint(Targets.Last()));
	}
	else
	{
		const float JumpRadiusSq = FMath::Square(300.f * RadiusMultiplier);
		for (int32 Hop = 0; Hop < (Level >= 2 ? 2 : 1); ++Hop)
		{
			ARougeEnemy* Origin = Targets.Last();
			ARougeEnemy* Best = nullptr;
			float BestDistance = JumpRadiusSq;
			bool bBestMarked = false;
			for (ARougeEnemy* Enemy : ActiveEnemies)
			{
				if (!IsAlive(Enemy) || Targets.Contains(Enemy)) continue;
				const float Distance = FVector::DistSquared(TargetPoint(Origin), TargetPoint(Enemy));
				const FTriMark* Mark = TriMarks.Find(Enemy);
				const bool bMarked = Level >= 3 && Mark && Mark->Element != Lightning;
				if (Distance > JumpRadiusSq || (Best && (bBestMarked > bMarked || (bMarked == bBestMarked && Distance >= BestDistance)))
					|| !CanReach(TargetPoint(Origin), Enemy, Origin)) continue;
				Best = Enemy;
				BestDistance = Distance;
				bBestMarked = bMarked;
			}
			if (!Best) break;
			PlayTriEffect(Lightning, TargetPoint(Origin), TargetPoint(Best));
			Targets.Add(Best);
		}
	}

	TSet<ARougeEnemy*> ElectricVictims;
	TArray<ARougeEnemy*> ElectricOrigins;
	bool bReacted = false;
	for (ARougeEnemy* Enemy : Targets)
	{
		if (!IsAlive(Enemy)) continue;
		const FTriMark Previous = TriMarks.FindRef(Enemy);
		const int32 Old = Previous.Element;
		const bool bReaction = Old != INDEX_NONE && Old != Element;
		const int32 Direct = Element == Fire ? (Enemy != First ? (Level >= 3 ? 20 : Level >= 2 ? 16 : 14) : Level >= 3 ? 50 : Level >= 2 ? 34 : 28)
			: Element == Ice ? (Level >= 3 ? 42 : Level >= 2 ? 28 : 22) : Enemy == First ? (Level >= 3 ? 48 : Level >= 2 ? 32 : 25) : (Level >= 3 ? 25 : Level >= 2 ? 20 : 16);
		const int32 Damage = (Old != INDEX_NONE && ResonanceLevel > 0 ? FMath::RoundToInt(Direct * 1.10f) : Direct)
			+ (Previous.bReloadBonus ? 8 : 0);
		ApplySkillDamage(Enemy, Damage);
		if (Element == Ice) ApplyTriSlow(Enemy, Level >= 3 ? .40f : .25f, 2.f, 1 << Ice);

		if (!bReaction)
		{
			if (IsAlive(Enemy)) TriMarks.Add(Enemy, {Element, FMath::Max(MarkDuration, Previous.Time), false});
			continue;
		}
		TriMarks.Remove(Enemy);
		bReacted = true;
		const int32 Pair = Old + Element;
		if (Pair == Fire + Ice)
			ApplySkillDamage(Enemy, ResonanceLevel >= 2 ? 24 : 20);
		else if (Pair == Fire + Lightning)
			ElectricOrigins.Add(Enemy);
		else
			ApplyTriSlow(Enemy, ResonanceLevel >= 3 ? .65f : .55f, 2.5f, (1 << Ice) | (1 << Lightning));
		if (Feedback) Feedback->ElementMarker(TargetPoint(Enemy) + FVector(0, 0, 40), Element);
	}
	const float ElectricRadius = 200.f * RadiusMultiplier + (ScopeLevel >= 3 ? 50.f : 0.f);
	for (ARougeEnemy* Origin : ElectricOrigins)
	{
		TArray<ARougeEnemy*> Candidates;
		for (ARougeEnemy* Enemy : ActiveEnemies)
			if (Enemy != Origin && IsAlive(Enemy) && !ElectricVictims.Contains(Enemy) &&
				FVector::DistSquared(TargetPoint(Origin), TargetPoint(Enemy)) <= FMath::Square(ElectricRadius) &&
				CanReach(TargetPoint(Origin), Enemy, Origin))
				Candidates.Add(Enemy);
		for (ARougeEnemy* Enemy : Candidates)
		{
			ElectricVictims.Add(Enemy);
			ApplySkillDamage(Enemy, ResonanceLevel >= 2 ? 14 : 12);
		}
	}
	if (bReacted && CasterLevel >= 3) TriSpeedTime = 2.f;
	return true;
}
