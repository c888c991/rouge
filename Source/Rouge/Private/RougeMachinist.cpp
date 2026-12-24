#include "RougeGameMode.h"

#include "RougeEnemy.h"
#include "RougeFeedback.h"
#include "RougeTurret.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace
{
	const FName MachStarter(TEXT("SKILL_05_00"));     // 架设炮台（Q）
	const FName MachSupport(TEXT("SKILL_05_01"));     // 火力支援（F）
	const FName MachBeaconKnife(TEXT("SKILL_05_02")); // 信标刀（小刀改造）
	const FName MachTracer(TEXT("MM_TRACER"));        // 曳光弹（手枪改造）
	const FName MachScrap(TEXT("MM_SCRAP"));          // 回收协议
	const FName MachCore(TEXT("MM_CORE"));            // 超频核心（G，主动）
	const FName MachCrit(TEXT("MM_CRIT"));            // 精准射击（炮台伤害暴击）
	const FName MachOverfill(TEXT("MM_OVERFILL"));    // 过量填充（火力支援炮台周期强化炮击）

	FVector BeaconAnchor(const ARougeEnemy* Enemy)
	{
		return Enemy->GetActorLocation() + FVector(0.f, 0.f, Enemy->GetSimpleCollisionHalfHeight() + 26.f);
	}
}

// ---------------------------------------------------------------------
// 遭遇重置
// ---------------------------------------------------------------------

void ARougeGameMode::ResetMachinistEncounter()
{
	for (ARougeTurret* Turret : MachinistTurrets)
	{
		if (IsValid(Turret)) Turret->Destroy();
	}
	for (ARougeTurret* Turret : MachinistSupportTurrets)
	{
		if (IsValid(Turret)) Turret->Destroy();
	}
	MachinistTurrets.Reset();
	MachinistSupportTurrets.Reset();
	MachinistBeacons.Reset();
	for (float& Cooldown : MachinistCooldowns) Cooldown = 0.f;
	MachinistCoreTime = 0.f;
	MachinistOverheatTime = 0.f;
	MachinistTracerTimer = 0.f;
	MachinistBeaconPulse = 0.f;
}

// ---------------------------------------------------------------------
// 信标
// ---------------------------------------------------------------------

bool ARougeGameMode::HasMachinistBeacon(const ARougeEnemy* Enemy) const
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0) return false;
	const FMachinistBeacon* Beacon = MachinistBeacons.Find(TWeakObjectPtr<ARougeEnemy>(const_cast<ARougeEnemy*>(Enemy)));
	return Beacon && Beacon->Time > 0.f;
}

bool ARougeGameMode::IsMachinistBeaconTransferred(const ARougeEnemy* Enemy) const
{
	const FMachinistBeacon* Beacon = Enemy ? MachinistBeacons.Find(TWeakObjectPtr<ARougeEnemy>(const_cast<ARougeEnemy*>(Enemy))) : nullptr;
	return Beacon && Beacon->bTransferred;
}

void ARougeGameMode::MarkMachinistBeacon(ARougeEnemy* Enemy, float Duration, bool bTransferred)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0) return;
	FMachinistBeacon& Beacon = MachinistBeacons.FindOrAdd(Enemy);
	Beacon.Time = FMath::Max(Beacon.Time, Duration);
	Beacon.bTransferred = Beacon.bTransferred || bTransferred;
	if (Feedback) Feedback->BeaconMarker(BeaconAnchor(Enemy));
}

void ARougeGameMode::MachinistTransferBeacon(const FVector& From, float Radius)
{
	ARougeEnemy* Best = nullptr;
	double BestDistSq = FMath::Square(Radius);
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || HasMachinistBeacon(Enemy)) continue;
		const double DistSq = FVector::DistSquared(From, Enemy->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Enemy;
		}
	}
	if (Best) MarkMachinistBeacon(Best, Core.Tuning.MachinistBeaconDuration, true);
}

// ---------------------------------------------------------------------
// 超频核心（G）：超频加成（仅哨戒炮台；火力支援迫击炮不受影响）；精准射击：暴击判定
// ---------------------------------------------------------------------

// 这两个超频加成只用于哨戒炮台；火力支援迫击炮（MachinistFireSupport / 支援 Tick）不读取
float ARougeGameMode::GetMachinistRateBonus() const
{
	if (MachinistCoreTime <= 0.f) return 0.f;
	const int32 Level = Run.GetSkillLevel(MachCore);
	if (Level <= 0) return 0.f;
	const auto& T = Core.Tuning;
	return Level >= 3 ? T.MachinistCoreRateBonusLv3 : (Level >= 2 ? T.MachinistCoreRateBonusLv2 : T.MachinistCoreRateBonusLv1);
}

float ARougeGameMode::GetMachinistDamageBonus() const
{
	if (MachinistCoreTime <= 0.f) return 0.f;
	const int32 Level = Run.GetSkillLevel(MachCore);
	if (Level <= 0) return 0.f;
	const auto& T = Core.Tuning;
	return Level >= 3 ? T.MachinistCoreDamageBonusLv3 : (Level >= 2 ? T.MachinistCoreDamageBonusLv2 : T.MachinistCoreDamageBonusLv1);
}

bool ARougeGameMode::RollMachinistCrit() const
{
	const int32 Level = Run.GetSkillLevel(MachCrit);
	if (Level <= 0) return false;
	const auto& T = Core.Tuning;
	const float Chance = Level >= 3 ? T.MachinistCritChanceLv3 : (Level >= 2 ? T.MachinistCritChanceLv2 : T.MachinistCritChanceLv1);
	return FMath::FRand() < FMath::Clamp(Chance, 0.f, 1.f);
}

// ---------------------------------------------------------------------
// 部署与索敌
// ---------------------------------------------------------------------

ARougeTurret* ARougeGameMode::DeployMachinistTurret(bool bHeavy, const FVector& Start, const FVector& Direction)
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	const auto& T = Core.Tuning;
	FCollisionQueryParams Params;
	if (const APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->GetPawn()) Params.AddIgnoredActor(PC->GetPawn());
	}
	const FCollisionObjectQueryParams StaticOnly(ECC_WorldStatic);
	FHitResult Hit;
	FVector Point = FVector::ZeroVector;
	bool bFound = false;
	if (World->LineTraceSingleByObjectType(Hit, Start, Start + Direction * T.MachinistDeployRange, StaticOnly, Params)
		&& Hit.ImpactNormal.Z > 0.55f)
	{
		Point = Hit.ImpactPoint;
		bFound = true;
	}
	if (!bFound)
	{
		// 准星没有直接落在地面时，取前方地面点兜底
		const FVector Flat = FVector(Direction.X, Direction.Y, 0.f).GetSafeNormal();
		if (!Flat.IsNearlyZero())
		{
			const FVector Probe = Start + Flat * FMath::Min(260.f, T.MachinistDeployRange);
			if (World->LineTraceSingleByObjectType(Hit, Probe, Probe - FVector(0.f, 0.f, 600.f), StaticOnly, Params)
				&& Hit.ImpactNormal.Z > 0.55f)
			{
				Point = Hit.ImpactPoint;
				bFound = true;
			}
		}
	}
	if (!bFound) return nullptr;
	// 落点上方留出炮台空间，避免卡进墙里
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(52.f, 80.f);
	if (World->OverlapAnyTestByObjectType(Point + FVector(0.f, 0.f, 84.f), FQuat::Identity, StaticOnly, Shape)) return nullptr;
	ARougeTurret* Turret = World->SpawnActor<ARougeTurret>(ARougeTurret::StaticClass(), Point, FRotator(0.f, Direction.Rotation().Yaw, 0.f));
	if (Turret)
	{
		Turret->Init(this, bHeavy);
		// 炮台血量 = 普通敌人单次攻击伤害 × 可承受次数（哨戒 10 次、火力支援 15 次）
		const float MaxHits = bHeavy ? T.MachinistSupportMaxHits : T.MachinistTurretMaxHits;
		Turret->SetMaxHealth(FMath::Max(1, FMath::RoundToInt(T.EnemyContactDamage * MaxHits)));
	}
	return Turret;
}

ARougeEnemy* ARougeGameMode::PickMachinistTarget(const FVector& From, float Range) const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	FCollisionQueryParams Params;
	if (const APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->GetPawn()) Params.AddIgnoredActor(PC->GetPawn());
	}
	ARougeEnemy* Best = nullptr;
	bool bBestBeacon = false;
	double BestDistSq = 0.0;
	const double RangeSq = FMath::Square(Range);
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) continue;
		const FVector TargetLoc = Enemy->GetActorLocation();
		const double DistSq = FVector::DistSquared(From, TargetLoc);
		if (DistSq > RangeSq) continue;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, From, TargetLoc, ECC_Visibility, Params) && Hit.GetActor() != Enemy) continue;
		const bool bBeacon = HasMachinistBeacon(Enemy);
		const bool bBetter = !Best || (bBeacon && !bBestBeacon) || (bBeacon == bBestBeacon && DistSq < BestDistSq);
		if (bBetter)
		{
			Best = Enemy;
			bBestBeacon = bBeacon;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------
// 开火与伤害结算（炮台/爆炸伤害可触发精准射击暴击）
// ---------------------------------------------------------------------

void ARougeGameMode::MachinistFireSentry(ARougeTurret* Turret, ARougeEnemy* Target, float DamageScale)
{
	if (!IsValid(Turret) || !IsValid(Target) || Target->GetHP() <= 0) return;
	const auto& T = Core.Tuning;
	float Damage = T.MachinistTurretDamage * (1.f + GetMachinistDamageBonus()) * DamageScale;
	if (HasMachinistBeacon(Target)) Damage *= 1.f + T.MachinistBeaconBonus;
	const bool bCrit = RollMachinistCrit();
	if (bCrit) Damage *= T.MachinistCritMultiplier;
	const int32 FinalDamage = FMath::Max(1, FMath::RoundToInt(Damage));
	if (Feedback)
	{
		const FVector Muzzle = Turret->GetMuzzleLocation();
		Feedback->HeatMarker(Muzzle);
		if (bCrit) Feedback->CritSpark(BeaconAnchor(Target));
		Feedback->Sound(TEXT("Shot"), bCrit ? 1.6f : 1.35f);
	}
	PublishSkillEvent(TEXT("TurretHit"), Target, static_cast<float>(FinalDamage));
	ApplySkillDamage(Target, FinalDamage);
}

void ARougeGameMode::MachinistFireSupport(ARougeTurret* Turret, ARougeEnemy* Target)
{
	if (!IsValid(Turret) || !IsValid(Target) || Target->GetHP() <= 0) return;
	const auto& T = Core.Tuning;
	const int32 SupportLevel = Run.GetSkillLevel(MachSupport);
	const bool bBeacon = HasMachinistBeacon(Target);
	const bool bBonus = SupportLevel >= 3 && bBeacon;

	// 过量填充（MM_OVERFILL）：只作用于火力支援迫击炮，每第 N 次炮击强化范围/伤害/眩晕
	const int32 OverfillLevel = Run.GetSkillLevel(MachOverfill);
	++Turret->VolleyCount;
	bool bOverfill = false;
	float OverfillRadius = 0.f;
	float OverfillDamage = 0.f;
	float OverfillStun = 0.f;
	if (OverfillLevel > 0)
	{
		const int32 Every = FMath::Max(1, OverfillLevel >= 3 ? T.MachinistOverfillShotsLv3
			: (OverfillLevel >= 2 ? T.MachinistOverfillShotsLv2 : T.MachinistOverfillShotsLv1));
		bOverfill = Every > 0 && (Turret->VolleyCount % Every) == 0;
		if (bOverfill)
		{
			OverfillRadius = OverfillLevel >= 3 ? T.MachinistOverfillRadiusBonusLv3
				: (OverfillLevel >= 2 ? T.MachinistOverfillRadiusBonusLv2 : T.MachinistOverfillRadiusBonusLv1);
			OverfillDamage = OverfillLevel >= 3 ? T.MachinistOverfillDamageBonusLv3
				: (OverfillLevel >= 2 ? T.MachinistOverfillDamageBonusLv2 : T.MachinistOverfillDamageBonusLv1);
			OverfillStun = OverfillLevel >= 3 ? T.MachinistOverfillStunLv3
				: (OverfillLevel >= 2 ? T.MachinistOverfillStunLv2 : T.MachinistOverfillStunLv1);
			++Turret->OverfillCount;
		}
	}

	const FVector Center = Target->GetActorLocation();
	float Radius = SupportLevel >= 2 ? T.MachinistSupportRadiusLv2 : T.MachinistSupportRadius;
	if (bBonus) Radius *= 1.f + T.MachinistSupportLv3RadiusBonus;
	if (bOverfill) Radius *= 1.f + OverfillRadius;
	// 超频核心只作用于哨戒炮台：火力支援迫击炮不吃超频伤害加成（也不吃超频射速加成、不进入过热保护）
	float Primary = SupportLevel >= 2 ? T.MachinistSupportDamageLv2 : T.MachinistSupportDamage;
	if (bBeacon) Primary *= 1.f + T.MachinistBeaconBonus;
	if (bBonus) Primary *= T.MachinistSupportLv3Bonus;
	if (bOverfill) Primary *= 1.f + OverfillDamage;
	const int32 PrimaryDamage = FMath::Max(1, FMath::RoundToInt(Primary));
	const int32 SplashDamage = FMath::Max(1, FMath::RoundToInt(Primary * T.MachinistSupportSplashRatio));
	if (Feedback)
	{
		// 开炮：炮口爆闪/烟团/火星；炮弹沿抛物线飞向命中点，落地时播放迫击炮专属命中爆炸（伤害仍在本函数即时结算）
		const FVector Muzzle = Turret->GetMuzzleLocation();
		const FVector Ground = Center - FVector(0.f, 0.f, 40.f);
		const float Power = bOverfill ? 1.12f : .92f;
		const FVector LaunchDir = (Turret->GetAimDirection() + FVector(0.f, 0.f, .55f)).GetSafeNormal();
		Feedback->MortarLaunch(Muzzle, LaunchDir, bOverfill ? 1.f : .9f);
		Feedback->MortarShot(Muzzle, Ground, Radius, Power, bOverfill);
	}

	TArray<ARougeEnemy*> Victims;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && Enemy->GetHP() > 0 && FVector::DistSquared(Enemy->GetActorLocation(), Center) <= FMath::Square(Radius))
		{
			Victims.Add(Enemy);
		}
	}
	for (ARougeEnemy* Enemy : Victims)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) continue;
		const bool bIsPrimary = Enemy == Target;
		const int32 BaseDamage = bIsPrimary ? PrimaryDamage : SplashDamage;
		const bool bCrit = RollMachinistCrit();
		const int32 Damage = bCrit ? FMath::Max(1, FMath::RoundToInt(BaseDamage * T.MachinistCritMultiplier)) : BaseDamage;
		const float StunTime = FMath::Max(bBonus ? T.MachinistSupportLv3Stun : 0.f, OverfillStun);
		if (StunTime > 0.f) Enemy->PauseFromHeat(StunTime);
		PublishSkillEvent(TEXT("TurretHit"), Enemy, static_cast<float>(Damage));
		ApplySkillDamage(Enemy, Damage);
		if (bCrit && IsValid(Enemy) && Feedback) Feedback->CritSpark(BeaconAnchor(Enemy));
		if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) return;
	}
}

void ARougeGameMode::MachinistExplode(const FVector& Location)
{
	const int32 Level = Run.GetSkillLevel(MachScrap);
	if (Level <= 0) return;
	const auto& T = Core.Tuning;
	const float Radius = Level >= 2 ? T.MachinistScrapRadiusLv2 : T.MachinistScrapRadius;
	const int32 BaseDamage = FMath::Max(1, FMath::RoundToInt(Level >= 2 ? T.MachinistScrapDamageLv2 : T.MachinistScrapDamage));
	if (Feedback) Feedback->Explosion(Location, Radius, 1.f);

	TArray<ARougeEnemy*> Victims;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && Enemy->GetHP() > 0 && FVector::DistSquared(Enemy->GetActorLocation(), Location) <= FMath::Square(Radius))
		{
			Victims.Add(Enemy);
		}
	}
	for (ARougeEnemy* Enemy : Victims)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) continue;
		const bool bApplyBeacon = Level >= 3 && !HasMachinistBeacon(Enemy);
		const bool bCrit = RollMachinistCrit();
		const int32 Damage = bCrit ? FMath::Max(1, FMath::RoundToInt(BaseDamage * T.MachinistCritMultiplier)) : BaseDamage;
		PublishSkillEvent(TEXT("TurretHit"), Enemy, static_cast<float>(Damage));
		ApplySkillDamage(Enemy, Damage);
		if (bCrit && IsValid(Enemy) && Enemy->GetHP() > 0 && Feedback) Feedback->CritSpark(BeaconAnchor(Enemy));
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) continue;
		if (bApplyBeacon) MarkMachinistBeacon(Enemy, T.MachinistScrapBeaconDuration, false);
		if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) return;
	}
}

void ARougeGameMode::RemoveMachinistTurret(ARougeTurret* Turret, bool bExplode)
{
	if (!Turret) return;
	const FVector Location = IsValid(Turret) ? Turret->GetActorLocation() + FVector(0.f, 0.f, 46.f) : FVector::ZeroVector;
	bool bRemoved = MachinistTurrets.Remove(Turret) > 0;
	bRemoved |= MachinistSupportTurrets.Remove(Turret) > 0;
	if (IsValid(Turret)) Turret->Destroy();
	if (bRemoved && bExplode) MachinistExplode(Location);
}

// ---------------------------------------------------------------------
// 炮台耐久：敌人选择目标 / 炮台被打掉（可触发回收协议爆炸）
// ---------------------------------------------------------------------

int32 ARougeGameMode::CountTurretAttackers(const AActor* Except) const
{
	int32 Count = 0;
	for (const ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy == Except || Enemy->GetHP() <= 0) continue;
		const ARougeTurret* Turret = Cast<ARougeTurret>(Enemy->GetFocusTarget());
		if (IsValid(Turret) && !Turret->IsDestroyed()) ++Count;
	}
	return Count;
}

AActor* ARougeGameMode::PickEnemyAttackTarget(APawn* Player, const FVector& From, AActor* CurrentTarget, const AActor* Requester) const
{
	if (!IsValid(Player)) return nullptr;
	// 已锁定存活炮台的敌人保持原目标，不因仇恨上限或距离变化而反复改换
	if (ARougeTurret* Current = Cast<ARougeTurret>(CurrentTarget))
	{
		if (IsValid(Current) && !Current->IsDestroyed()) return Current;
	}
	// 仇恨上限：同时最多 MachinistTurretMaxAttackers 个敌人攻击炮台，其余一律追击玩家
	const int32 MaxAttackers = FMath::Max(1, Core.Tuning.MachinistTurretMaxAttackers);
	if (CountTurretAttackers(Requester) >= MaxAttackers) return Player;
	// 默认追击玩家；若某座存活炮台的水平距离比玩家更近，则改为攻击炮台
	AActor* Best = Player;
	double BestDistSq = FVector::DistSquared2D(From, Player->GetActorLocation());
	const auto Consider = [&](ARougeTurret* Turret)
	{
		if (!IsValid(Turret) || Turret->IsDestroyed()) return;
		const double DistSq = FVector::DistSquared2D(From, Turret->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Turret;
		}
	};
	for (ARougeTurret* Turret : MachinistTurrets) Consider(Turret);
	for (ARougeTurret* Turret : MachinistSupportTurrets) Consider(Turret);
	return Best;
}

void ARougeGameMode::DamageMachinistTurret(ARougeTurret* Turret, int32 Amount)
{
	if (!IsValid(Turret) || Amount <= 0 || Turret->IsDestroyed()) return;
	if (Phase == ERougePhase::GameOver || Phase == ERougePhase::LiftArrival || bDeparting) return;
	const int32 BeforeHP = Turret->HP;
	Turret->ApplyDamage(Amount);
	if (!Turret->IsDestroyed()) return;
	const bool bHeavy = Turret->IsHeavy();
	// 被打掉：移除并销毁炮台；拥有「回收协议」时由 MachinistExplode 正常触发爆炸（未拥有直接返回）
	const int32 ScrapLevel = Run.GetSkillLevel(MachScrap);
	RemoveMachinistTurret(Turret, true);
	const FString ScrapNote = ScrapLevel > 0 ? FString::Printf(TEXT("，回收协议 Lv%d 触发爆炸"), ScrapLevel) : FString(TEXT("（未拥有回收协议）"));
	LogLine(FString::Printf(TEXT("机械大师：%s炮台被击毁（HP %d→0，本次伤害 %d）%s"), bHeavy ? TEXT("火力支援") : TEXT("哨戒"), BeforeHP, Amount, *ScrapNote));
	SetHint(bHeavy ? TEXT("火力支援炮台被击毁") : TEXT("哨戒炮台被击毁"), 1.2f);
}

void ARougeGameMode::RougeTurretHurt(int32 Amount)
{
	if (Amount <= 0)
	{
		LogLine(TEXT("用法：RougeTurretHurt <伤害>"));
		return;
	}
	TArray<ARougeTurret*> Targets;
	for (ARougeTurret* Turret : MachinistTurrets) if (IsValid(Turret)) Targets.Add(Turret);
	for (ARougeTurret* Turret : MachinistSupportTurrets) if (IsValid(Turret)) Targets.Add(Turret);
	if (Targets.Num() == 0)
	{
		LogLine(TEXT("机械大师：场上没有炮台"));
		SetHint(TEXT("场上没有炮台"), 1.2f);
		return;
	}
	for (ARougeTurret* Turret : Targets)
	{
		if (!IsValid(Turret)) continue;
		const bool bHeavy = Turret->IsHeavy();
		const int32 Before = Turret->HP;
		DamageMachinistTurret(Turret, Amount);
		if (IsValid(Turret)) LogLine(FString::Printf(TEXT("调试：%s炮台受到 %d 伤害（HP %d/%d）"), bHeavy ? TEXT("火力支援") : TEXT("哨戒"), Amount, Turret->HP, Turret->MaxHP));
		else LogLine(FString::Printf(TEXT("调试：%s炮台被击毁（HP %d→0）"), bHeavy ? TEXT("火力支援") : TEXT("哨戒"), Before));
		if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) break;
	}
	RefreshUI();
}

void ARougeGameMode::RougeMortarShot(float X, float Y, float Z, bool bOverfill)
{
	if (!Feedback) return;
	// 预览入口：有火力支援炮台则从炮口发射，否则从玩家身前发出；只播特效不结算伤害
	FVector Muzzle(-1000.f, 0.f, 180.f);
	FVector Aim(1.f, 0.f, 0.f);
	if (MachinistSupportTurrets.Num() > 0 && IsValid(MachinistSupportTurrets.Last()))
	{
		const ARougeTurret* Support = MachinistSupportTurrets.Last();
		Muzzle = Support->GetMuzzleLocation();
		Aim = Support->GetAimDirection();
	}
	else if (UWorld* World = GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				Muzzle = Pawn->GetActorLocation() + FVector(0.f, 0.f, 90.f);
				Aim = Pawn->GetActorForwardVector();
			}
		}
	}
	const FVector Target(X, Y, Z);
	const FVector LaunchDir = (Aim + FVector(0.f, 0.f, .55f)).GetSafeNormal();
	Feedback->MortarLaunch(Muzzle, LaunchDir, bOverfill ? 1.f : .9f);
	Feedback->MortarShot(Muzzle, Target, 220.f, bOverfill ? 1.12f : .92f, bOverfill);
	LogLine(FString::Printf(TEXT("调试：迫击炮特效预览 → (%.0f, %.0f, %.0f)%s"), X, Y, Z, bOverfill ? TEXT("（过量填充）") : TEXT("")));
}

// ---------------------------------------------------------------------
// 玩家输入与武器联动
// ---------------------------------------------------------------------

void ARougeGameMode::UseMachinistSkill(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot >= 3) return;
	const auto& T = Core.Tuning;
	if (Slot == 0)
	{
		const int32 Level = Run.GetSkillLevel(MachStarter);
		if (Level <= 0 || MachinistCooldowns[0] > 0.f) return;
		const int32 Cap = Level >= 3 ? 2 : 1;
		for (int32 Guard = 0; Guard < 4 && MachinistTurrets.Num() >= Cap; ++Guard)
		{
			RemoveMachinistTurret(MachinistTurrets[0], true);
			if (Phase != ERougePhase::Combat) return;
			if (Overlay != ERougeOverlay::None) return;
		}
		ARougeTurret* Turret = DeployMachinistTurret(false, Start, Direction);
		if (!Turret)
		{
			SetHint(TEXT("此处无法部署哨戒炮台"), 1.2f);
			return;
		}
		Turret->FireTimer = .3f;
		MachinistTurrets.Add(Turret);
		MachinistCooldowns[0] = T.MachinistTurretCooldown;
		if (Feedback) Feedback->Sound(TEXT("Latch"), 1.15f);
		SetHint(TEXT("哨戒炮台已部署"), 1.f);
	}
	else if (Slot == 1)
	{
		const int32 Level = Run.GetSkillLevel(MachSupport);
		if (Level <= 0 || MachinistCooldowns[1] > 0.f) return;
		for (int32 Guard = 0; Guard < 4 && MachinistSupportTurrets.Num() > 0; ++Guard)
		{
			RemoveMachinistTurret(MachinistSupportTurrets[0], true);
			if (Phase != ERougePhase::Combat) return;
			if (Overlay != ERougeOverlay::None) return;
		}
		ARougeTurret* Turret = DeployMachinistTurret(true, Start, Direction);
		if (!Turret)
		{
			SetHint(TEXT("此处无法部署火力支援炮台"), 1.2f);
			return;
		}
		Turret->FireTimer = .8f;
		MachinistSupportTurrets.Add(Turret);
		MachinistCooldowns[1] = T.MachinistSupportCooldown;
		if (Feedback) Feedback->Sound(TEXT("Latch"), .85f);
		SetHint(TEXT("火力支援炮台已部署"), 1.f);
	}
	else
	{
		// 超频核心（G）：允许空放（没有炮台也消耗一次超频）；超频中或过热保护中不能再按
		const int32 Level = Run.GetSkillLevel(MachCore);
		if (Level <= 0 || MachinistCoreTime > 0.f || MachinistOverheatTime > 0.f) return;
		const float Duration = Level >= 3 ? T.MachinistCoreDurationLv3 : (Level >= 2 ? T.MachinistCoreDurationLv2 : T.MachinistCoreDurationLv1);
		MachinistCoreTime = Duration;
		if (Feedback) Feedback->Sound(TEXT("Latch"), .7f);
		SetHint(FString::Printf(TEXT("超频核心：哨戒炮台超频 %.0f 秒"), Duration), 1.2f);
	}
}

void ARougeGameMode::MachinistOnKnifeHit(ARougeEnemy* Enemy)
{
	const int32 Level = Run.GetSkillLevel(MachBeaconKnife);
	if (Level <= 0 || !IsValid(Enemy) || Enemy->GetHP() <= 0) return;
	const float Duration = Level >= 2 ? Core.Tuning.MachinistBeaconDurationLv2 : Core.Tuning.MachinistBeaconDuration;
	MarkMachinistBeacon(Enemy, Duration, false);
}

void ARougeGameMode::MachinistOnPistolHit(ARougeEnemy* Enemy)
{
	const int32 Level = Run.GetSkillLevel(MachTracer);
	// 只有处于自身过热保护中的炮台停火；新部署或已恢复的炮台仍响应曳光弹
	if (Level <= 0 || MachinistTracerTimer > 0.f || !IsValid(Enemy) || Enemy->GetHP() <= 0) return;

	TArray<ARougeTurret*> Shooters;
	const bool bAllTurrets = Level >= 3 && HasMachinistBeacon(Enemy);
	if (bAllTurrets)
	{
		for (ARougeTurret* Turret : MachinistTurrets) if (IsValid(Turret) && !Turret->IsOverheated()) Shooters.Add(Turret);
		for (ARougeTurret* Turret : MachinistSupportTurrets) if (IsValid(Turret) && !Turret->IsOverheated()) Shooters.Add(Turret);
	}
	else
	{
		for (ARougeTurret* Turret : MachinistTurrets) if (IsValid(Turret) && !Turret->IsOverheated() && Turret->CurrentTarget.Get() == Enemy) Shooters.Add(Turret);
		for (ARougeTurret* Turret : MachinistSupportTurrets) if (IsValid(Turret) && !Turret->IsOverheated() && Turret->CurrentTarget.Get() == Enemy) Shooters.Add(Turret);
	}
	if (Shooters.Num() == 0) return;

	MachinistTracerTimer = Core.Tuning.MachinistTracerCooldown;
	const float Scale = Level >= 2 ? Core.Tuning.MachinistTracerDamageRatioLv2 : Core.Tuning.MachinistTracerDamageRatio;
	for (ARougeTurret* Turret : Shooters)
	{
		if (!IsValid(Turret) || !IsValid(Enemy) || Enemy->GetHP() <= 0) break;
		Turret->PulseFire();
		if (Turret->IsHeavy()) MachinistFireSupport(Turret, Enemy);
		else MachinistFireSentry(Turret, Enemy, Scale);
		if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) return;
	}
	SetHint(TEXT("曳光弹：炮台追加射击"), .8f);
}

// ---------------------------------------------------------------------
// 运行态 Tick
// ---------------------------------------------------------------------

void ARougeGameMode::TickMachinist(float DeltaSeconds)
{
	const auto& T = Core.Tuning;
	for (float& Cooldown : MachinistCooldowns) Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	MachinistTracerTimer = FMath::Max(0.f, MachinistTracerTimer - DeltaSeconds);

	// 超频核心：超频计时；超频结束时在场的哨戒炮台各自进入过热保护（火力支援迫击炮不受超频影响）；G 自身冷却结束恢复就绪
	if (MachinistCoreTime > 0.f)
	{
		MachinistCoreTime -= DeltaSeconds;
		if (MachinistCoreTime <= 0.f)
		{
			MachinistCoreTime = 0.f;
			const int32 Level = Run.GetSkillLevel(MachCore);
			const float ProtectTime = Level >= 3 ? T.MachinistCoreCooldownLv3 : (Level >= 2 ? T.MachinistCoreCooldownLv2 : T.MachinistCoreCooldownLv1);
			MachinistOverheatTime = ProtectTime;
			// 只给超频结束时在场的哨戒炮台挂各自的过热计时（火力支援迫击炮不参与超频，也不进入过热）；
			// 此后新部署的炮台 OverheatTime 为 0，不受旧炮台过热影响
			for (ARougeTurret* Turret : MachinistTurrets) if (IsValid(Turret)) Turret->OverheatTime = FMath::Max(Turret->OverheatTime, ProtectTime);
			SetHint(FString::Printf(TEXT("超频结束：在场哨戒炮台各自过热保护 %.0f 秒"), ProtectTime), 1.5f);
		}
	}
	else if (MachinistOverheatTime > 0.f)
	{
		MachinistOverheatTime -= DeltaSeconds;
		if (MachinistOverheatTime <= 0.f)
		{
			MachinistOverheatTime = 0.f;
			SetHint(TEXT("过热保护结束：超频核心恢复就绪"), 1.f);
		}
	}

	// 信标计时与标记重绘
	MachinistBeaconPulse -= DeltaSeconds;
	for (auto It = MachinistBeacons.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().Time -= DeltaSeconds;
		if (It.Value().Time <= 0.f)
		{
			It.RemoveCurrent();
			continue;
		}
		if (MachinistBeaconPulse <= 0.f && Feedback) Feedback->BeaconMarker(BeaconAnchor(Enemy));
	}
	if (MachinistBeaconPulse <= 0.f) MachinistBeaconPulse = .09f;

	const float RateBonus = GetMachinistRateBonus();
	const int32 StarterLevel = Run.GetSkillLevel(MachStarter);
	const float SentryRange = StarterLevel >= 2 ? T.MachinistTurretRangeLv2 : T.MachinistTurretRange;

	// 哨戒炮台（倒序遍历，移除时不扰乱索引）
	for (int32 Index = MachinistTurrets.Num() - 1; Index >= 0; --Index)
	{
		if (!MachinistTurrets.IsValidIndex(Index)) continue;
		ARougeTurret* Turret = MachinistTurrets[Index];
		if (!IsValid(Turret))
		{
			MachinistTurrets.RemoveAt(Index);
			continue;
		}
		Turret->OverheatTime = FMath::Max(0.f, Turret->OverheatTime - DeltaSeconds);
		const bool bOverheated = Turret->IsOverheated();
		Turret->SetSilenced(bOverheated);
		ARougeEnemy* Target = Turret->CurrentTarget.Get();
		if (!IsValid(Target) || Target->GetHP() <= 0
			|| FVector::DistSquared(Turret->GetActorLocation(), Target->GetActorLocation()) > FMath::Square(SentryRange))
		{
			Target = PickMachinistTarget(Turret->GetActorLocation() + FVector(0.f, 0.f, 82.f), SentryRange);
			Turret->CurrentTarget = Target;
		}
		if (bOverheated || !IsValid(Target))
		{
			Turret->FireTimer = FMath::Max(Turret->FireTimer, .05f);
			continue;
		}
		Turret->AimAt(Target->GetActorLocation(), DeltaSeconds);
		Turret->FireTimer -= DeltaSeconds;
		if (Turret->FireTimer <= 0.f)
		{
			Turret->FireTimer = FMath::Max(.08f, T.MachinistTurretInterval / (1.f + RateBonus));
			Turret->PulseFire();
			MachinistFireSentry(Turret, Target, 1.f);
			if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) return;
		}
	}

	// 火力支援炮台
	for (int32 Index = MachinistSupportTurrets.Num() - 1; Index >= 0; --Index)
	{
		if (!MachinistSupportTurrets.IsValidIndex(Index)) continue;
		ARougeTurret* Turret = MachinistSupportTurrets[Index];
		if (!IsValid(Turret))
		{
			MachinistSupportTurrets.RemoveAt(Index);
			continue;
		}
		Turret->OverheatTime = FMath::Max(0.f, Turret->OverheatTime - DeltaSeconds);
		const bool bOverheated = Turret->IsOverheated();
		Turret->SetSilenced(bOverheated);
		ARougeEnemy* Target = Turret->CurrentTarget.Get();
		if (!IsValid(Target) || Target->GetHP() <= 0
			|| FVector::DistSquared(Turret->GetActorLocation(), Target->GetActorLocation()) > FMath::Square(T.MachinistSupportRange))
		{
			Target = PickMachinistTarget(Turret->GetActorLocation() + FVector(0.f, 0.f, 96.f), T.MachinistSupportRange);
			Turret->CurrentTarget = Target;
		}
		if (bOverheated || !IsValid(Target))
		{
			Turret->FireTimer = FMath::Max(Turret->FireTimer, .05f);
			continue;
		}
		Turret->AimAt(Target->GetActorLocation(), DeltaSeconds);
		Turret->FireTimer -= DeltaSeconds;
		if (Turret->FireTimer <= 0.f)
		{
			// 火力支援迫击炮不享受超频核心的射速加成，始终按基础间隔炮击
			Turret->FireTimer = FMath::Max(.1f, T.MachinistSupportInterval);
			Turret->PulseFire();
			MachinistFireSupport(Turret, Target);
			if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) return;
		}
	}
}

FString ARougeGameMode::GetMachinistStatus() const
{
	const int32 StarterLevel = Run.GetSkillLevel(MachStarter);
	const int32 SupportLevel = Run.GetSkillLevel(MachSupport);
	const int32 CoreLevel = Run.GetSkillLevel(MachCore);
	const int32 CritLevel = Run.GetSkillLevel(MachCrit);
	const int32 KnifeLevel = Run.GetSkillLevel(MachBeaconKnife);
	const int32 TracerLevel = Run.GetSkillLevel(MachTracer);
	const int32 ScrapLevel = Run.GetSkillLevel(MachScrap);
	if (StarterLevel <= 0 && SupportLevel <= 0 && CoreLevel <= 0 && CritLevel <= 0
		&& KnifeLevel <= 0 && TracerLevel <= 0 && ScrapLevel <= 0)
	{
		return FString();
	}
	FString Status;
	const auto Add = [&Status](const FString& Part)
	{
		if (!Status.IsEmpty()) Status += TEXT("  ｜  ");
		Status += Part;
	};
	if (StarterLevel > 0)
	{
		const int32 Cap = StarterLevel >= 3 ? 2 : 1;
		int32 Overheated = 0;
		for (const TObjectPtr<ARougeTurret>& TurretPtr : MachinistTurrets)
		{
			if (IsValid(TurretPtr.Get()) && TurretPtr->IsOverheated()) ++Overheated;
		}
		FString Deploy = MachinistCooldowns[0] > 0.f ? FString::Printf(TEXT("%.0f秒"), FMath::CeilToFloat(MachinistCooldowns[0])) : FString(TEXT("就绪"));
		if (Overheated > 0) Deploy += FString::Printf(TEXT("·过热%d"), Overheated);
		Add(FString::Printf(TEXT("炮台 %d/%d %s"), MachinistTurrets.Num(), Cap, *Deploy));
	}
	if (SupportLevel > 0)
	{
		int32 Overheated = 0;
		for (const TObjectPtr<ARougeTurret>& TurretPtr : MachinistSupportTurrets)
		{
			if (IsValid(TurretPtr.Get()) && TurretPtr->IsOverheated()) ++Overheated;
		}
		FString Ready = MachinistCooldowns[1] > 0.f ? FString::Printf(TEXT("%.0f秒"), FMath::CeilToFloat(MachinistCooldowns[1])) : FString(TEXT("就绪"));
		if (Overheated > 0) Ready += FString::Printf(TEXT("·过热%d"), Overheated);
		Add(FString::Printf(TEXT("火力支援 %s"), *Ready));
	}
	if (CoreLevel > 0)
	{
		if (MachinistCoreTime > 0.f)
		{
			Add(FString::Printf(TEXT("超频中 %.0f秒"), FMath::CeilToFloat(MachinistCoreTime)));
		}
		else if (MachinistOverheatTime > 0.f)
		{
			Add(FString::Printf(TEXT("过热保护 %.0f秒"), FMath::CeilToFloat(MachinistOverheatTime)));
		}
		else
		{
			Add(TEXT("超频 就绪"));
		}
	}
	if (CritLevel > 0)
	{
		const auto& T = Core.Tuning;
		const float Chance = CritLevel >= 3 ? T.MachinistCritChanceLv3 : (CritLevel >= 2 ? T.MachinistCritChanceLv2 : T.MachinistCritChanceLv1);
		Add(FString::Printf(TEXT("暴击 %d%%"), FMath::RoundToInt(Chance * 100.f)));
	}
	return Status;
}

// ---------------------------------------------------------------------
// 调试指令
// ---------------------------------------------------------------------

void ARougeGameMode::RougeGrantSkill(const FString& SkillId, int32 Level)
{
	RougeAddSkill(SkillId, Level);
}

void ARougeGameMode::RougeMM()
{
	int32 BeaconCount = 0;
	for (const auto& Pair : MachinistBeacons) if (Pair.Value.Time > 0.f) ++BeaconCount;
	const FString CoreState = MachinistCoreTime > 0.f
		? FString::Printf(TEXT("超频中 %.1fs"), MachinistCoreTime)
		: (MachinistOverheatTime > 0.f ? FString::Printf(TEXT("过热保护 %.1fs"), MachinistOverheatTime) : FString(TEXT("就绪")));
	int32 OverheatedCount = 0;
	for (ARougeTurret* Turret : MachinistTurrets) if (IsValid(Turret) && Turret->IsOverheated()) ++OverheatedCount;
	for (ARougeTurret* Turret : MachinistSupportTurrets) if (IsValid(Turret) && Turret->IsOverheated()) ++OverheatedCount;
	LogLine(FString::Printf(TEXT("机械大师：哨戒 %d 座 ｜ 支援 %d 座 ｜ 过热 %d 座 ｜ 信标 %d ｜ 超频核心 %s"),
		MachinistTurrets.Num(), MachinistSupportTurrets.Num(), OverheatedCount, BeaconCount, *CoreState));
	if (MachinistSupportTurrets.Num() > 0 && IsValid(MachinistSupportTurrets[0]))
	{
		const ARougeTurret* ST = MachinistSupportTurrets[0];
		LogLine(FString::Printf(TEXT("机械大师：支援炮台已开火 %d 次 ｜ 过量填充触发 %d 次（过量填充 %d 级）"),
			ST->VolleyCount, ST->OverfillCount, Run.GetSkillLevel(MachOverfill)));
	}
	for (ARougeTurret* Turret : MachinistTurrets)
	{
		if (IsValid(Turret)) LogLine(FString::Printf(TEXT("机械大师：哨戒炮台 HP %d/%d"), Turret->HP, Turret->MaxHP));
	}
	for (ARougeTurret* Turret : MachinistSupportTurrets)
	{
		if (IsValid(Turret)) LogLine(FString::Printf(TEXT("机械大师：火力支援炮台 HP %d/%d"), Turret->HP, Turret->MaxHP));
	}
	LogLine(FString::Printf(TEXT("机械大师：攻击炮台的敌人 %d/%d"), CountTurretAttackers(), FMath::Max(1, Core.Tuning.MachinistTurretMaxAttackers)));
	SetHint(GetMachinistStatus().IsEmpty() ? TEXT("尚未拥有机械大师技能") : GetMachinistStatus(), 4.f);
	RefreshUI();
}
