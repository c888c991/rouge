#include "RougeGameMode.h"
#include "RougeEnemy.h"

namespace
{
	int32 ImportedSkillIndex(FName SkillId, const FName (&Skills)[3])
	{
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Skills); ++Index)
			if (Skills[Index] == SkillId) return Index;
		return INDEX_NONE;
	}

	const FName WindActives[] = {TEXT("SKILL_04_00"), TEXT("SKILL_04_01"), TEXT("WS_TEMPEST")};
	const FName MachinistActives[] = {TEXT("SKILL_05_00"), TEXT("SKILL_05_01"), TEXT("MM_CORE")};
	const FName WeaponMasterActives[] = {TEXT("SKILL_06_00"), TEXT("SKILL_06_01"), TEXT("SKILL_06_02")};
	const FName ThunderActives[] = {TEXT("SKILL_02_00"), TEXT("SKILL_02_01"), TEXT("SKILL_02_02")};
}

void ARougeGameMode::ApplySkillDamage(AActor* Target, int32 Damage)
{
	ARougeEnemy* Enemy = Cast<ARougeEnemy>(Target);
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Damage <= 0 || bApplyingSkillDamage) return;
	TGuardValue<bool> Guard(bApplyingSkillDamage, true);
	Enemy->ApplyHit(Damage, FVector::ZeroVector);
}

void ARougeGameMode::DispatchSkillInput(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || ThunderParalyzeTime > 0.f || Direction.IsNearlyZero()) return;
	const FName SkillId = Run.GetActiveSkillInSlot(Slot);
	if (SkillId.IsNone() || ActiveCooldowns.FindRef(SkillId) > 0.f) return;
	const FVector Aim = Direction.GetSafeNormal();
	const int32 FoundryIndex = GetFoundrySkillIndex(SkillId);
	if (FoundryIndex != INDEX_NONE)
	{
		UseFoundrySkill(FoundryIndex, Start, Aim);
		return;
	}
	if (const int32 Index = ImportedSkillIndex(SkillId, WindActives); Index != INDEX_NONE)
	{
		UseWindSkill(Index, Start, Aim);
		return;
	}
	if (const int32 Index = ImportedSkillIndex(SkillId, ThunderActives); Index != INDEX_NONE)
	{
		UseThunderSkill(Index, Start, Aim);
		return;
	}
	if (const int32 Index = ImportedSkillIndex(SkillId, MachinistActives); Index != INDEX_NONE)
	{
		UseMachinistSkill(Index, Start, Aim);
		return;
	}
	if (const int32 Index = ImportedSkillIndex(SkillId, WeaponMasterActives); Index != INDEX_NONE)
	{
		UseWeaponMasterSkill(Index);
		return;
	}
	if (!UseTriSkill(SkillId, Start, Aim))
		OnActiveSkillCast.Broadcast(SkillId, Run.GetSkillLevel(SkillId), Slot, Start, Aim);
}

void ARougeGameMode::SetActiveSkillCooldown(FName SkillId, float Seconds)
{
	if (Run.GetActiveSlot(SkillId) != INDEX_NONE && FMath::IsFinite(Seconds))
		ActiveCooldowns.Add(SkillId, FMath::Max(0.f, Seconds));
}

FString ARougeGameMode::GetActiveSkillStatus() const
{
	FString Status;
	for (int32 Slot = 0; Slot < FRougeRun::ActiveInputCount; ++Slot)
	{
		if (Slot > 0) Status += TEXT(" ｜ ");
		const FName SkillId = Run.GetActiveSkillInSlot(Slot);
		Status += FRougeRun::GetActiveKeyName(Slot);
		if (SkillId.IsNone())
		{
			Status += TEXT(" 空");
			continue;
		}
		const int32 FoundryIndex = GetFoundrySkillIndex(SkillId);
		float Cooldown = FoundryIndex == INDEX_NONE ? ActiveCooldowns.FindRef(SkillId) : FoundryCooldowns[FoundryIndex];
		if (const int32 Index = ImportedSkillIndex(SkillId, WindActives); Index != INDEX_NONE)
			Cooldown = WindCooldowns[Index];
		if (const int32 Index = ImportedSkillIndex(SkillId, ThunderActives); Index != INDEX_NONE)
			Cooldown = ThunderCooldowns[Index];
		if (const int32 Index = ImportedSkillIndex(SkillId, MachinistActives); Index != INDEX_NONE)
			Cooldown = Index == 2 ? MachinistOverheatTime : MachinistCooldowns[Index];
		Status += FString::Printf(TEXT(" %s Lv%d %s"), *Core.GetSkillDisplayName(SkillId), Run.GetSkillLevel(SkillId),
			Cooldown > 0.f ? *FString::Printf(TEXT("%d秒"), FMath::CeilToInt(Cooldown)) : TEXT("就绪"));
	}
	return Status;
}
