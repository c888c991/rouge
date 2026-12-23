#include "RougeGameMode.h"
#include "RougeEnemy.h"

void ARougeGameMode::ApplySkillDamage(AActor* Target, int32 Damage)
{
	ARougeEnemy* Enemy = Cast<ARougeEnemy>(Target);
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Damage <= 0 || bApplyingSkillDamage) return;
	TGuardValue<bool> Guard(bApplyingSkillDamage, true);
	Enemy->ApplyHit(Damage, FVector::ZeroVector);
}

void ARougeGameMode::DispatchSkillInput(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot > 3) return;
	const FName Events[] = {TEXT("SkillInput0"), TEXT("SkillInput1"), TEXT("SkillInput2"), TEXT("SkillInput3")};
	PublishSkillEvent(Events[Slot], nullptr, static_cast<float>(Slot));
	if (Slot < 3) UseFoundrySkill(Slot, Start, Direction);
}
