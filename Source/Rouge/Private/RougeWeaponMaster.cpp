#include "RougeGameMode.h"

#include "RougeEnemy.h"
#include "RougeFeedback.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FName WM_AK(TEXT("SKILL_06_00"));     // Q：AK 突击步枪（启动技能）
	const FName WM_AA12(TEXT("SKILL_06_01"));   // F：AA12 霰弹枪
	const FName WM_AWP(TEXT("SKILL_06_02"));    // G：AWP 狙击枪
	const FName WM_TWIN(TEXT("WM_TWIN"));
	const FName WM_RAPID(TEXT("WM_RAPID"));
	const FName WM_SPLASH(TEXT("WM_SPLASH"));
	const FName WM_CRIT(TEXT("WM_CRIT"));
	const FName WM_AMMO(TEXT("WM_AMMO"));

	FName GunSkill(int32 Index)
	{
		switch (Index)
		{
		case 0: return WM_AK;
		case 1: return WM_AA12;
		default: return WM_AWP;
		}
	}

	const TCHAR* GunName(int32 Index)
	{
		switch (Index)
		{
		case 0: return TEXT("AK 突击步枪");
		case 1: return TEXT("AA12 霰弹枪");
		default: return TEXT("AWP 狙击枪");
		}
	}

	/** 等级 → 1/2/3 级参数 */
	template <typename T>
	T ByLevel(int32 Level, T Lv1, T Lv2, T Lv3)
	{
		return Level >= 3 ? Lv3 : (Level >= 2 ? Lv2 : Lv1);
	}
}

// ---------------------------------------------------------------------
// 参数读取（全部来自 DT_GreyboxTuning，不硬编码规则数值）
// ---------------------------------------------------------------------

int32 ARougeGameMode::GetWMGunIndex() const
{
	const int32 Index = static_cast<int32>(WMGun) - 1;
	return (Index >= 0 && Index < 3) ? Index : -1;
}

int32 ARougeGameMode::GetWMAmmoCapFor(int32 Index) const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	switch (Index)
	{
	case 0: return Level >= 2 ? T.WMAkAmmoCapLv2 : T.WMAkAmmoCap;
	case 1: return T.WMAa12AmmoCap;
	default: return Level >= 3 ? T.WMAwpAmmoCapLv3 : T.WMAwpAmmoCap;
	}
}

float ARougeGameMode::GetWMFireInterval(int32 Index) const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	float Base = T.WMAkFireInterval;
	switch (Index)
	{
	case 0: Base = Level >= 3 ? T.WMAkFireIntervalLv3 : T.WMAkFireInterval; break;
	case 1: Base = T.WMAa12FireInterval; break;
	default: Base = T.WMAwpFireInterval; break;
	}
	const int32 Rapid = Run.GetSkillLevel(WM_RAPID);
	const float Bonus = Rapid > 0 ? ByLevel(Rapid, T.WMRapidBonusLv1, T.WMRapidBonusLv2, T.WMRapidBonusLv3) : 0.f;
	return FMath::Max(T.WMMinFireInterval, Base / (1.f + FMath::Max(0.f, Bonus)));
}

float ARougeGameMode::GetWMRegenInterval(int32 Index) const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	switch (Index)
	{
	case 0: return T.WMAkRegenInterval;
	case 1: return T.WMAa12RegenInterval;
	default: return Level >= 3 ? T.WMAwpRegenIntervalLv3 : T.WMAwpRegenInterval;
	}
}

float ARougeGameMode::GetWMReloadTimeFor(int32 Index) const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	const float Bonus = Level >= 3 ? T.WMReloadBonusLv3 : (Level >= 2 ? T.WMReloadBonusLv2 : 0.f);
	return FMath::Max(0.05f, T.WMReloadTime / (1.f + FMath::Max(0.f, Bonus)));
}

float ARougeGameMode::GetWMReloadTime() const
{
	const int32 Index = GetWMGunIndex();
	return Index < 0 ? 0.f : GetWMReloadTimeFor(Index);
}

float ARougeGameMode::GetWMSpread(int32 Index) const
{
	const auto& T = Core.Tuning;
	switch (Index)
	{
	case 0: return T.WMAkSpread;
	case 1: return T.WMAa12Spread;
	default: return T.WMAwpSpread;
	}
}

float ARougeGameMode::GetWMRange(int32 Index) const
{
	const auto& T = Core.Tuning;
	switch (Index)
	{
	case 0: return T.WMAkRange;
	case 1: return T.WMAa12Range;
	default: return T.WMAwpRange;
	}
}

float ARougeGameMode::GetWMDamageRatio(int32 Index) const
{
	const auto& T = Core.Tuning;
	switch (Index)
	{
	case 0: return T.WMAkDamageRatio;
	case 1: return T.WMAa12DamageRatio;
	default: return T.WMAwpDamageRatio;
	}
}

int32 ARougeGameMode::GetWMPellets(int32 Index) const
{
	if (Index != 1) return 1;
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	return ByLevel(Level, T.WMAa12Pellets, T.WMAa12PelletsLv2, T.WMAa12PelletsLv3);
}

bool ARougeGameMode::RollWMCrit(int32 Index) const
{
	const int32 Level = Run.GetSkillLevel(WM_CRIT);
	if (Level <= 0) return false;
	const auto& T = Core.Tuning;
	const float Chance = ByLevel(Level, T.WMCritChanceLv1, T.WMCritChanceLv2, T.WMCritChanceLv3);
	return FMath::FRand() < FMath::Clamp(Chance, 0.f, 1.f);
}

float ARougeGameMode::GetWMSplashRadius() const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(WM_SPLASH);
	return ByLevel(Level, T.WMSplashRadiusLv1, T.WMSplashRadiusLv2, T.WMSplashRadiusLv3);
}

float ARougeGameMode::GetWMSplashRatio() const
{
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(WM_SPLASH);
	return ByLevel(Level, T.WMSplashRatioLv1, T.WMSplashRatioLv2, T.WMSplashRatioLv3);
}

// ---------------------------------------------------------------------
// 查询（HUD / 调试）
// ---------------------------------------------------------------------

int32 ARougeGameMode::GetWMAmmo() const
{
	const int32 Index = GetWMGunIndex();
	return Index < 0 ? -1 : WMAmmo[Index];
}

int32 ARougeGameMode::GetWMReserve() const
{
	const int32 Index = GetWMGunIndex();
	return Index < 0 ? 0 : WMReserve[Index];
}

int32 ARougeGameMode::GetWMAmmoCap() const
{
	const int32 Index = GetWMGunIndex();
	return Index < 0 ? 0 : GetWMAmmoCapFor(Index);
}

float ARougeGameMode::GetWMRegenProgress() const
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0 || WMReserve[Index] >= GetWMAmmoCapFor(Index)) return 0.f;
	const float Interval = GetWMRegenInterval(Index);
	return Interval > 0.f ? FMath::Clamp(WMRegenTimers[Index] / Interval, 0.f, 1.f) : 0.f;
}

FString ARougeGameMode::GetWeaponMasterStatus() const
{
	const int32 Index = GetWMGunIndex();
	const bool bOwnsAny = Run.GetSkillLevel(WM_AK) > 0 || Run.GetSkillLevel(WM_AA12) > 0
		|| Run.GetSkillLevel(WM_AWP) > 0 || Run.GetSkillLevel(WM_TWIN) > 0
		|| Run.GetSkillLevel(WM_RAPID) > 0 || Run.GetSkillLevel(WM_SPLASH) > 0
		|| Run.GetSkillLevel(WM_CRIT) > 0 || Run.GetSkillLevel(WM_AMMO) > 0;
	if (!bOwnsAny) return FString();
	if (Index < 0) return FString(TEXT("武器大师  ｜  1 手枪  按主动技能键切枪"));
	// 主弹夹/备用弹夹合并显示为一个分数：当前主弹夹 / 当前备用弹夹
	return FString::Printf(TEXT("%s  ｜  弹药 %d/%d  ｜  回复 %d%%  ｜  换弹 %.2fs  ｜  1 收枪"),
		GunName(Index), WMAmmo[Index], WMReserve[Index],
		FMath::RoundToInt(GetWMRegenProgress() * 100.f), GetWMReloadTimeFor(Index));
}

// ---------------------------------------------------------------------
// 遭遇重置 / 每帧弹药回复
// ---------------------------------------------------------------------

void ARougeGameMode::ResetWeaponMasterEncounter()
{
	bWMShotInProgress = false;
	bWMRefundUsed = false;
	WMPendingGun = EWMGun::None;
	bWMSwapActive = false;
	WMEmptySoundCooldown = 0.f;
	WMReloadHintCooldown = 0.f;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const int32 Cap = GetWMAmmoCapFor(Index);
		WMAmmo[Index] = Cap;
		WMReserve[Index] = Cap;
		WMRegenTimers[Index] = 0.f;
		bWMAmmoInit[Index] = true;
	}
}

void ARougeGameMode::TickWeaponMaster(float DeltaSeconds)
{
	const auto& T = Core.Tuning;
	WMEmptySoundCooldown = FMath::Max(0.f, WMEmptySoundCooldown - DeltaSeconds);
	WMReloadHintCooldown = FMath::Max(0.f, WMReloadHintCooldown - DeltaSeconds);
	// 弹药回收 Lv2：全部枪械备用弹夹回复速度 +15%
	const int32 AmmoLevel = Run.GetSkillLevel(WM_AMMO);
	const float RegenSpeed = 1.f + FMath::Max(0, AmmoLevel - 1) * T.WMRefundRegenBonusLv2;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const int32 Cap = GetWMAmmoCapFor(Index);
		if (!bWMAmmoInit[Index])
		{
			WMAmmo[Index] = Cap;
			WMReserve[Index] = Cap;
			bWMAmmoInit[Index] = true;
		}
		WMAmmo[Index] = FMath::Min(WMAmmo[Index], Cap);
		WMReserve[Index] = FMath::Min(WMReserve[Index], Cap);
		// 回复只进备用弹夹，不溢入主弹夹
		if (Run.GetSkillLevel(GunSkill(Index)) <= 0 || WMReserve[Index] >= Cap)
		{
			WMRegenTimers[Index] = 0.f;
			continue;
		}
		const float Interval = GetWMRegenInterval(Index);
		if (Interval <= 0.f) continue;
		WMRegenTimers[Index] += DeltaSeconds * RegenSpeed;
		while (WMRegenTimers[Index] >= Interval && WMReserve[Index] < Cap)
		{
			WMRegenTimers[Index] -= Interval;
			++WMReserve[Index];
		}
		if (WMReserve[Index] >= Cap) WMRegenTimers[Index] = 0.f;
	}
}

// ---------------------------------------------------------------------
// 切枪：槽号由已装备的武器技能 ID 映射得到
// ---------------------------------------------------------------------

bool ARougeGameMode::UseWeaponMasterSkill(int32 Slot)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot >= 3) return false;
	if (Run.GetSkillLevel(GunSkill(Slot)) <= 0) return false;
	// 开火 / 切枪 / 换弹动作未结束时吞掉按键：射速锁与切枪成本是全局的，不能靠互切白嫖 DPS
	if (Action != ECombatAction::Ready) return true;
	const EWMGun Target = static_cast<EWMGun>(Slot + 1);
	if (WMGun == Target)
	{
		SetHint(FString::Printf(TEXT("已装备 %s"), GunName(Slot)), .8f);
		return true;
	}
	WMPendingGun = Target;
	bWMSwapActive = true;
	PendingWeapon = EWeaponTarget::Pistol;
	BeginAction(ECombatAction::Swap, Core.Tuning.SwapTime);
	if (Feedback) Feedback->Sound(TEXT("Latch"), 1.05f);
	SetHint(FString::Printf(TEXT("切换到 %s"), GunName(Slot)), 1.f);
	return true;
}

// ---------------------------------------------------------------------
// 开火入口（UpdateWeapon 的枪械分支）
// ---------------------------------------------------------------------

bool ARougeGameMode::UpdateWeaponMaster(float Dt, const FVector& Start, const FVector& Dir,
	EWeaponTarget Select, bool bReload, bool bAttack)
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0 || !Core.bValid) return false;
	const auto& T = Core.Tuning;

	// 1 / 2：收枪回初始手枪 / 小刀（复用 Swap 动画）
	if (Select == EWeaponTarget::Pistol || Select == EWeaponTarget::Knife)
	{
		if (Action == ECombatAction::Ready)
		{
			WMPendingGun = EWMGun::None;
			bWMSwapActive = true;
			PendingWeapon = Select;
			BeginAction(ECombatAction::Swap, T.SwapTime);
			if (Feedback) Feedback->Sound(TEXT("Latch"), .95f);
		}
		return true;
	}
	if (Action != ECombatAction::Ready) return true;
	if (Run.GetSkillLevel(GunSkill(Index)) <= 0) return true;
	const int32 Cap = GetWMAmmoCapFor(Index);
	// R 换弹：主弹夹未满且备用弹夹有弹
	if (bReload)
	{
		if (WMAmmo[Index] >= Cap)
		{
			if (WMReloadHintCooldown <= 0.f)
			{
				SetHint(TEXT("主弹夹已满"), .9f);
				WMReloadHintCooldown = 1.f;
			}
			return true;
		}
		if (WMReserve[Index] <= 0)
		{
			if (WMReloadHintCooldown <= 0.f)
			{
				SetHint(TEXT("备用弹夹已空"), .9f);
				WMReloadHintCooldown = 1.f;
			}
			return true;
		}
		StartWeaponMasterReload(Index);
		return true;
	}
	(void)Dt;
	if (!bAttack) return true;
	if (WMAmmo[Index] <= 0)
	{
		// 空仓：备用有弹则自动换弹，否则空仓音
		if (WMReserve[Index] > 0)
		{
			StartWeaponMasterReload(Index);
			return true;
		}
		if (WMEmptySoundCooldown <= 0.f && Feedback)
		{
			Feedback->Sound(TEXT("Empty"));
			WMEmptySoundCooldown = .35f;
		}
		return true;
	}
	WeaponMasterFire(Start, Dir);
	return true;
}

void ARougeGameMode::StartWeaponMasterReload(int32 Index)
{
	if (Index < 0 || Index >= 3) return;
	if (WMAmmo[Index] >= GetWMAmmoCapFor(Index) || WMReserve[Index] <= 0) return;
	++WMReloadCount;
	BeginAction(ECombatAction::Reload, GetWMReloadTimeFor(Index));
	if (Feedback) Feedback->Sound(TEXT("Reload"));
}

void ARougeGameMode::WeaponMasterFinishReload()
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0) return;
	const int32 Cap = GetWMAmmoCapFor(Index);
	const int32 Need = FMath::Max(0, Cap - WMAmmo[Index]);
	const int32 Take = FMath::Min(Need, FMath::Max(0, WMReserve[Index]));
	WMAmmo[Index] += Take;
	WMReserve[Index] -= Take;
	if (Feedback) Feedback->Sound(TEXT("Latch"));
}

void ARougeGameMode::WeaponMasterFire(const FVector& Start, const FVector& Dir)
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0 || !Core.bValid) return;
	const auto& T = Core.Tuning;
	const int32 TwinLevel = Run.GetSkillLevel(WM_TWIN);
	// 双头弹：额外一发（AA12 为一整发霰弹），额外消耗 1 发弹药；只有 1 发时不触发
	const float TwinChance = TwinLevel > 0
		? ByLevel(TwinLevel, T.WMTwinChanceLv1, T.WMTwinChanceLv2, T.WMTwinChanceLv3) : 0.f;
	const bool bTwin = WMAmmo[Index] >= 2 && FMath::FRand() < TwinChance;
	WMAmmo[Index] -= bTwin ? 2 : 1;
	if (bTwin) ++WMTwinCount;
	++WMShotsFired;

	if (Feedback)
	{
		Feedback->Sound(TEXT("Shot"), Index == 2 ? .72f : (Index == 1 ? .86f : 1.08f));
		Feedback->Eject(Start, Dir);
	}
	// 全局射速锁：Action==Shot 跨枪延续，切枪也需等它结束
	BeginAction(ECombatAction::Shot, GetWMFireInterval(Index));

	bWMShotInProgress = true;
	bWMRefundUsed = false;
	const int32 Bullets = bTwin ? 2 : 1;
	for (int32 Bullet = 0; Bullet < Bullets; ++Bullet)
	{
		FVector FirstHit;
		WeaponMasterBullet(Start, Dir, Bullet == 0, FirstHit);
		if (Overlay != ERougeOverlay::None && Overlay != ERougeOverlay::Draft) break;
		if (Phase != ERougePhase::Combat && Phase != ERougePhase::Intermission) break;
	}
	bWMShotInProgress = false;
}

// ---------------------------------------------------------------------
// 单发子弹结算：AK 单弹丸 / AA12 多弹丸 / AWP 贯穿
// ---------------------------------------------------------------------

bool ARougeGameMode::WeaponMasterBullet(const FVector& Start, const FVector& Dir,
	bool bPrimaryBullet, FVector& OutFirstHit)
{
	const int32 Index = GetWMGunIndex();
	UWorld* World = GetWorld();
	if (Index < 0 || !World) return false;
	const auto& T = Core.Tuning;
	const int32 Level = Run.GetSkillLevel(GunSkill(Index));
	const float Spread = FMath::DegreesToRadians(GetWMSpread(Index));
	const float Range = GetWMRange(Index);
	const float Ratio = GetWMDamageRatio(Index);
	const int32 Pellets = GetWMPellets(Index);
	const bool bAWP = Index == 2;
	// AWP 整发一次暴击判定，贯穿的所有目标共用结果
	const bool bAwpCrit = bAWP && RollWMCrit(Index);
	const int32 SplashLevel = Run.GetSkillLevel(WM_SPLASH);

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));

	bool bAnyHit = false;
	bool bSplashUsed = false;

	auto ApplyGunHit = [&](ARougeEnemy* Enemy, const FVector& ImpactPoint, const FVector& ShotDir,
		float Falloff, bool bCrit)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) return;
		// 伤害 = round(当前手枪最终伤害 × 枪械倍率 × 贯穿衰减 × 暴击倍率)
		float Damage = static_cast<float>(Run.GetPistolDamage()) * Ratio * FMath::Max(0.f, Falloff);
		if (bCrit) Damage *= T.WMCritMultiplier;
		const int32 FinalDamage = FMath::Max(1, FMath::RoundToInt(Damage));
		const bool bFirst = !bAnyHit;
		if (bFirst)
		{
			bAnyHit = true;
			OutFirstHit = ImpactPoint;
		}
		if (Feedback)
		{
			Feedback->Blood(ImpactPoint, ShotDir, Enemy->GetHP() <= Enemy->GetDamageForHit(FinalDamage), Enemy->IsElite());
			if (bCrit) Feedback->CritSpark(Enemy->GetActorLocation() + FVector(0.f, 0.f, 70.f));
		}
		// 独立 GunHit 事件：不触发 PistolHit 旧被动（曳光弹 / 点火弹等）
		PublishSkillEvent(TEXT("GunHit"), Enemy, static_cast<float>(FinalDamage), bApplyingSkillDamage);
		// 爆炸弹头：每发子弹最多一次，在首个命中点结算；主目标不吃自己的溅射
		if (bFirst && SplashLevel > 0 && !bSplashUsed)
		{
			bSplashUsed = true;
			WeaponMasterSplash(ImpactPoint, Enemy, FinalDamage);
		}
		ApplySkillDamage(Enemy, FinalDamage);
	};

	if (bAWP)
	{
		const FVector ShotDir = FMath::VRandCone(Dir, Spread);
		const FVector End = Start + ShotDir * Range;
		TArray<FHitResult> Hits;
		World->LineTraceMultiByChannel(Hits, Start, End, ECC_Visibility, Params);
		Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
		const float FalloffStep = Level >= 2 ? T.WMAwpPierceFalloffLv2 : T.WMAwpPierceFalloff;
		TSet<ARougeEnemy*> Seen;
		int32 Count = 0;
		for (const FHitResult& Hit : Hits)
		{
			if (Count >= T.WMAwpMaxTargets) break;
			ARougeEnemy* Enemy = Cast<ARougeEnemy>(Hit.GetActor());
			if (!Enemy)
			{
				// 墙/掩体阻挡即停止贯穿
				if (Hit.bBlockingHit) break;
				continue;
			}
			if (Seen.Contains(Enemy)) continue;
			Seen.Add(Enemy);
			const float Falloff = 1.f - Count * FalloffStep;
			if (Falloff <= 0.f) break;
			ApplyGunHit(Enemy, Hit.ImpactPoint, ShotDir, Falloff, bAwpCrit);
			++Count;
			if (Overlay != ERougeOverlay::None && Overlay != ERougeOverlay::Draft) break;
		}
	}
	else
	{
		const int32 Count = FMath::Max(1, Pellets);
		for (int32 Pellet = 0; Pellet < Count; ++Pellet)
		{
			const FVector ShotDir = FMath::VRandCone(Dir, Spread);
			FHitResult Hit;
			World->LineTraceSingleByChannel(Hit, Start, Start + ShotDir * Range, ECC_Visibility, Params);
			ARougeEnemy* Enemy = Cast<ARougeEnemy>(Hit.GetActor());
			if (Enemy)
			{
				// AK 逐发、AA12 逐弹丸独立暴击判定
				ApplyGunHit(Enemy, Hit.ImpactPoint, ShotDir, 1.f, RollWMCrit(Index));
			}
			else if (Pellet == 0 && Hit.bBlockingHit && Feedback && bPrimaryBullet)
			{
				Feedback->Wall(Hit);
			}
			if (Overlay != ERougeOverlay::None && Overlay != ERougeOverlay::Draft) break;
		}
	}
	return bAnyHit;
}

// ---------------------------------------------------------------------
// 爆炸弹头：不暴击、不连锁、不伤玩家
// ---------------------------------------------------------------------

void ARougeGameMode::WeaponMasterSplash(const FVector& Point, ARougeEnemy* MainTarget, float FinalDamage)
{
	const int32 Level = Run.GetSkillLevel(WM_SPLASH);
	if (Level <= 0) return;
	const float Radius = GetWMSplashRadius();
	const int32 Damage = FMath::Max(1, FMath::RoundToInt(FinalDamage * GetWMSplashRatio()));
	++WMSplashCount;
	// 轻量暖色气浪（复用热量爆发环），避免高射速下拖垮特效池
	if (Feedback) Feedback->HeatBurst(Point, Radius);
	TArray<ARougeEnemy*> Victims;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && Enemy != MainTarget && Enemy->GetHP() > 0
			&& FVector::DistSquared(Enemy->GetActorLocation(), Point) <= FMath::Square(Radius))
		{
			Victims.Add(Enemy);
		}
	}
	for (ARougeEnemy* Enemy : Victims)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0) continue;
		PublishSkillEvent(TEXT("GunSplash"), Enemy, static_cast<float>(Damage), true);
		ApplySkillDamage(Enemy, Damage);
		if (Overlay != ERougeOverlay::None && Overlay != ERougeOverlay::Draft) break;
	}
}

// ---------------------------------------------------------------------
// 弹药回收：一次开火最多计 1 次击杀（AWP 一穿多杀按 1 个算）
// 只回当前枪主弹夹；主弹夹已满则浪费（不溢入备用弹夹）
// ---------------------------------------------------------------------

void ARougeGameMode::WeaponMasterOnKill()
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0 || !bWMShotInProgress || bWMRefundUsed) return;
	const int32 Level = Run.GetSkillLevel(WM_AMMO);
	if (Level <= 0) return;
	const auto& T = Core.Tuning;
	bWMRefundUsed = true;
	const int32 Amount = ByLevel(Level, T.WMRefundAmountLv1, T.WMRefundAmountLv2, T.WMRefundAmountLv3);
	WMAmmo[Index] = FMath::Min(GetWMAmmoCapFor(Index), WMAmmo[Index] + Amount);
	++WMRefundCount;
	if (Feedback) Feedback->Sound(TEXT("Latch"), 1.3f);
}

// ---------------------------------------------------------------------
// 调试指令
// ---------------------------------------------------------------------

void ARougeGameMode::RougeWM()
{
	const auto& T = Core.Tuning;
	LogLine(FString::Printf(TEXT("武器大师：当前 %s ｜ 开火 %d 次 ｜ 双头弹 %d 次 ｜ 溅射 %d 次 ｜ 返弹 %d 次 ｜ 换弹 %d 次"),
		GetWMGunIndex() >= 0 ? GunName(GetWMGunIndex()) : TEXT("初始手枪/小刀"),
		WMShotsFired, WMTwinCount, WMSplashCount, WMRefundCount, WMReloadCount));
	for (int32 Index = 0; Index < 3; ++Index)
	{
		LogLine(FString::Printf(TEXT("武器大师：%s Lv%d ｜ 主弹夹 %d/%d ｜ 备用 %d/%d ｜ 回复间隔 %.2fs ｜ 换弹 %.2fs ｜ 开火间隔 %.3fs ｜ 弹丸 %d ｜ 倍率 %.2f ｜ 散布 %.1f° ｜ 射程 %.0f"),
			GunName(Index), Run.GetSkillLevel(GunSkill(Index)), WMAmmo[Index], GetWMAmmoCapFor(Index),
			WMReserve[Index], GetWMAmmoCapFor(Index),
			GetWMRegenInterval(Index), GetWMReloadTimeFor(Index), GetWMFireInterval(Index), GetWMPellets(Index),
			GetWMDamageRatio(Index), GetWMSpread(Index), GetWMRange(Index)));
	}
	LogLine(FString::Printf(TEXT("武器大师被动：双头弹 Lv%d ｜ 快速射击 Lv%d ｜ 爆炸弹头 Lv%d（半径 %.0f/比例 %.0f%%） ｜ 心流 Lv%d ｜ 弹药回收 Lv%d ｜ 最小开火间隔 %.2fs"),
		Run.GetSkillLevel(WM_TWIN), Run.GetSkillLevel(WM_RAPID), Run.GetSkillLevel(WM_SPLASH),
		GetWMSplashRadius(), GetWMSplashRatio() * 100.f, Run.GetSkillLevel(WM_CRIT),
		Run.GetSkillLevel(WM_AMMO), T.WMMinFireInterval));
	SetHint(GetWeaponMasterStatus(), 4.f);
	RefreshUI();
}

void ARougeGameMode::RougeWMGun(int32 Gun)
{
	if (Gun < 0 || Gun > 3)
	{
		LogLine(TEXT("用法：RougeWMGun 1(AK) / 2(AA12) / 3(AWP) / 0(手枪)"));
		return;
	}
	WMGun = Gun == 0 ? EWMGun::None : static_cast<EWMGun>(Gun);
	WMPendingGun = EWMGun::None;
	bWMSwapActive = false;
	BeginAction(ECombatAction::Ready, 0.f);
	WMReloadHintCooldown = 0.f;
	if (WMGun != EWMGun::None)
	{
		const int32 Index = GetWMGunIndex();
		if (!bWMAmmoInit[Index])
		{
			const int32 Cap = GetWMAmmoCapFor(Index);
			WMAmmo[Index] = Cap;
			WMReserve[Index] = Cap;
			bWMAmmoInit[Index] = true;
		}
		PendingWeapon = EWeaponTarget::Pistol;
		EquippedWeapon = EWeaponTarget::Pistol;
	}
	SetHint(FString::Printf(TEXT("调试：%s"), GetWMGunIndex() >= 0 ? GunName(GetWMGunIndex()) : TEXT("收枪回初始手枪")), 2.f);
	RefreshUI();
}

void ARougeGameMode::RougeWMFire(int32 Shots)
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0)
	{
		SetHint(TEXT("先用 RougeWMGun 1/2/3 装备一把枪"), 3.f);
		return;
	}
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	APlayerCameraManager* Cam = PC ? PC->PlayerCameraManager : nullptr;
	if (!Cam)
	{
		SetHint(TEXT("找不到玩家相机"), 3.f);
		return;
	}
	const FVector Start = Cam->GetCameraLocation();
	const FVector Dir = Cam->GetCameraRotation().Vector();
	const int32 Count = FMath::Clamp(Shots, 1, 20);
	int32 Fired = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		if (WMAmmo[Index] <= 0) break;
		WeaponMasterFire(Start, Dir);
		++Fired;
	}
	SetHint(FString::Printf(TEXT("调试：%s 连续开火 %d 次（剩余 %d 发）"), GunName(Index), Fired, WMAmmo[Index]), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeWMReload()
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0)
	{
		SetHint(TEXT("先用 RougeWMGun 1/2/3 装备一把枪"), 3.f);
		return;
	}
	if (Action != ECombatAction::Ready)
	{
		SetHint(TEXT("当前动作未结束，稍后再试"), 2.f);
		return;
	}
	const int32 Cap = GetWMAmmoCapFor(Index);
	if (WMAmmo[Index] >= Cap)
	{
		SetHint(TEXT("主弹夹已满"), 2.f);
		RefreshUI();
		return;
	}
	if (WMReserve[Index] <= 0)
	{
		SetHint(TEXT("备用弹夹已空"), 2.f);
		RefreshUI();
		return;
	}
	StartWeaponMasterReload(Index);
	SetHint(FString::Printf(TEXT("%s 换弹中（%.2fs）"), GunName(Index), GetWMReloadTimeFor(Index)), 2.f);
	RefreshUI();
}

void ARougeGameMode::RougeWMAmmo(int32 Main, int32 Reserve)
{
	const int32 Index = GetWMGunIndex();
	if (Index < 0)
	{
		SetHint(TEXT("先用 RougeWMGun 1/2/3 装备一把枪"), 3.f);
		return;
	}
	const int32 Cap = GetWMAmmoCapFor(Index);
	if (Main >= 0) WMAmmo[Index] = FMath::Clamp(Main, 0, Cap);
	if (Reserve >= 0) WMReserve[Index] = FMath::Clamp(Reserve, 0, Cap);
	WMRegenTimers[Index] = 0.f;
	bWMAmmoInit[Index] = true;
	SetHint(FString::Printf(TEXT("调试：%s 主弹夹 %d/%d 备用 %d/%d"), GunName(Index), WMAmmo[Index], Cap, WMReserve[Index], Cap), 2.5f);
	RefreshUI();
}
