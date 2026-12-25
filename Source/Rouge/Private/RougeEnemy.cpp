#include "RougeEnemy.h"
#include "RougeGameMode.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RougeShapes.h"
#include "RougeTurret.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"

ARougeEnemy::ARougeEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;
	auto* Capsule = GetCapsuleComponent();
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionObjectType(ECC_Pawn);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Capsule->SetGenerateOverlapEvents(false);
	Capsule->SetCanEverAffectNavigation(false);
	Capsule->CanCharacterStepUpOn = ECB_No;
	GetCharacterMovement()->bUseRVOAvoidance = true;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
}

void ARougeEnemy::InitEnemy(ARougeGameMode* Mode, bool bElite)
{
	GameMode = Mode;
	bHeavy = bElite;
	const auto& T = Mode->GetCore().Tuning;
	MaxHP = FMath::RoundToInt(T.EnemyMaxHP * (bElite ? T.EliteHealthScale : 1.f));
	HP = MaxHP;
	ContactDamage = FMath::RoundToInt(T.EnemyContactDamage * (bElite ? T.EliteDamageScale : 1.f));
	GetCapsuleComponent()->SetCapsuleSize(T.EnemyCapsuleRadius, T.EnemyCapsuleHalfHeight);
	auto* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = T.EnemyMoveSpeed;
	Movement->AvoidanceConsiderationRadius = T.EnemySpacing * 3;
	Movement->MaxStepHeight = FMath::Max(Movement->MaxStepHeight, T.StairStepRise);
	Movement->UpdateNavAgent(*GetCapsuleComponent());
	LastFeet = GetNavAgentLocation();
	const double Width = T.EnemyCapsuleRadius / 35.0;
	Body->SetRelativeScale3D(FVector(Width, Width, T.EnemyCapsuleHalfHeight / 90.0));
	Armor = bElite ? FLinearColor(1.f, .48f, .02f) : FLinearColor(.85f, .045f, .025f);
	const FLinearColor Dark(.055f, .065f, .09f);
	using RougeShapes::Box;
	Chest = Box(Body, TEXT("Chest"), {0,0,21}, {33, bElite ? 56. : 44., 57}, Armor);
	Box(Body, TEXT("Helmet"), {0,0,69}, {32,32,36}, Dark);
	Box(Body, TEXT("Visor"), {17,0,71}, {4,28,8}, Armor);
	Box(Body, TEXT("Belt"), {0,0,-12}, {30,42,13}, Dark);
	Box(Body, TEXT("LeftLeg"), {4,-12,-54}, {23,17,72}, Dark);
	Box(Body, TEXT("RightLeg"), {-4,12,-54}, {23,17,72}, Dark);
	Box(Body, TEXT("LeftArm"), {6,-30,19}, {19,14,54}, Dark, 18);
	Arm = Box(Body, TEXT("StrikeArm"), {12,30,22}, {60,16,17}, Dark, -55);
	if (bElite)
	{
		Box(Body, TEXT("LeftPlate"), {0,-32,47}, {41,25,24}, Armor);
		Box(Body, TEXT("RightPlate"), {0,32,47}, {41,25,24}, Armor);
		Box(Body, TEXT("Crest"), {0,0,87}, {35,9,12}, Armor);
	}
}

void ARougeEnemy::InitArchetype(ARougeGameMode* Mode, ERougeEnemyKind InKind, int32 Floor)
{
    Kind = InKind;
    InitEnemy(Mode, Kind == ERougeEnemyKind::Bulwark);
    const int32 Health[4][4] = {{50,35,80,40},{60,45,100,50},{70,55,120,60},{80,65,140,70}};
    const int32 KindIndex = static_cast<int32>(Kind);
    MaxHP = Health[FMath::Clamp(Floor, 0, 3)][KindIndex];
    HP = MaxHP;
    bHeavy = Kind == ERougeEnemyKind::Bulwark;
    const auto& T = Mode->GetCore().Tuning;
    ContactDamage = FMath::RoundToInt(T.EnemyContactDamage * (bHeavy ? T.EliteDamageScale : 1.f));
    using namespace RougeShapes;
    const FLinearColor Metal(.14f,.17f,.22f);
    const FLinearColor Steel(.58f,.67f,.75f);
    const FLinearColor Wood(.45f,.23f,.07f);
    if (Kind == ERougeEnemyKind::Archer)
    {
        Armor = FLinearColor(.04f,.32f,1.f);
        GetCharacterMovement()->MaxWalkSpeed = T.EnemyMoveSpeed * .85f;
        Box(Body, TEXT("BowGrip"), {42,0,20}, {12,12,66}, Wood);
        Box(Body, TEXT("BowUpper"), {50,0,59}, {12,12,38}, Wood, 28);
        Box(Body, TEXT("BowLower"), {50,0,-19}, {12,12,38}, Wood, -28);
        Weapon = Box(Body, TEXT("BowString"), {39,0,20}, {3,3,76}, Steel);
        Arrow = Box(Body, TEXT("FlyingArrow"), {0,0,0}, {48,4,4}, Steel);
        Arrow->SetVisibility(false);
    }
    else if (Kind == ERougeEnemyKind::Bulwark)
    {
        GetCharacterMovement()->MaxWalkSpeed = T.EnemyMoveSpeed * .65f;
        Box(Body, TEXT("LeftGauntlet"), {5,-30,0}, {26,22,32}, Armor);
        Box(Body, TEXT("RightGauntlet"), {12,30,0}, {26,22,32}, Armor);
        Box(Body, TEXT("LeftGreave"), {7,-12,-53}, {29,22,55}, Armor);
        Box(Body, TEXT("RightGreave"), {-1,12,-53}, {29,22,55}, Armor);
        Box(Body, TEXT("Blade"), {56,30,22}, {60,9,19}, Steel);
        Shield = Box(Body, TEXT("Shield"), {42,-22,20}, {13,56,90}, Metal);
        Box(Body, TEXT("ShieldRim"), {50,-22,20}, {7,46,78}, Armor);
    }
    else if (Kind == ERougeEnemyKind::Support)
    {
        Armor = FLinearColor(.55f,.08f,.95f);
        GetCharacterMovement()->MaxWalkSpeed = T.EnemyMoveSpeed * .9f;
        Box(Body, TEXT("Staff"), {32,30,23}, {9,9,115}, Wood, 15);
        Weapon = Box(Body, TEXT("StaffCrystal"), {46,30,82}, {24,24,30}, Armor);
    }
    else
    {
        Weapon = Box(Body, TEXT("KnifeBlade"), {52,30,22}, {49,8,17}, Steel);
    }
    if (Chest) Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
}

void ARougeEnemy::Heal(int32 Amount)
{
    if (!bBoss && HP > 0 && Amount > 0) HP = FMath::Min(MaxHP, HP + Amount);
}

void ARougeEnemy::InitBoss(ARougeGameMode* Mode)
{
	InitEnemy(Mode, true);
	bBoss = true;
	MaxHP *= 3;
	HP = MaxHP;
	Armor = FLinearColor(.05f, .8f, 1.f);
	Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
	using RougeShapes::Box;
	const FLinearColor Dark(.08f,.12f,.16f);
	Box(Body, TEXT("BossBack"), {-22,0,24}, {18,49,64}, Dark);
	Box(Body, TEXT("BossCore"), {19,0,28}, {8,19,24}, Armor);
	Box(Body, TEXT("BossLeftFin"), {-16,-39,64}, {32,12,38}, Armor);
	Box(Body, TEXT("BossRightFin"), {-16,39,64}, {32,12,38}, Armor);
}

int32 ARougeEnemy::GetDamageForHit(int32 Damage) const
{
	if (bBoss && BossStage == 3 && !bCoreUnlocked) return 0;
    const float Multiplier = GameMode.IsValid() ? GameMode->GetOutgoingDamageMultiplier() : 1.f;
	if (Kind == ERougeEnemyKind::Bulwark && !bBoss)
    {
        if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
        {
            const FVector Incoming = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
            if (FVector::DotProduct(GetActorForwardVector(), Incoming) > .5f)
                Damage = FMath::Max(1, FMath::RoundToInt(Damage * .35f));
        }
    }
    return FMath::FloorToInt(Damage * GetDuelistIncomingScale() * Multiplier + DamageRemainder + KINDA_SMALL_NUMBER);
}

void ARougeEnemy::ApplyHit(int32 Damage, FVector Direction, float KnockbackOverride)
{
	if (HP <= 0 || !GameMode.IsValid()) return;
    if (bBoss && BossStage == 3 && !bCoreUnlocked) return;
	const int32 FinalDamage = GetDamageForHit(Damage);
	float EffectiveDamage = Damage;
    if (Kind == ERougeEnemyKind::Bulwark && !bBoss)
    {
        if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
        {
            const FVector Incoming = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
            if (FVector::DotProduct(GetActorForwardVector(), Incoming) > .5f)
                EffectiveDamage = FMath::Max(1, FMath::RoundToInt(Damage * .35f));
        }
    }
    EffectiveDamage *= GetDuelistIncomingScale();
    DamageRemainder = FMath::Max(0.f, EffectiveDamage * GameMode->GetOutgoingDamageMultiplier() + DamageRemainder - FinalDamage);
	HP -= FinalDamage;
    if (HP > 0 && FinalDamage > 0 && IsDuelist()) OnDuelistDamaged();
    if (bBoss)
    {
        if (BossStage == 1 && HP <= FMath::CeilToInt(MaxHP * .65f))
        {
            HP = FMath::CeilToInt(MaxHP * .65f);
            SetBossStage(2);
        }
        else if (BossStage == 2 && HP <= FMath::CeilToInt(MaxHP * .30f))
        {
            HP = FMath::CeilToInt(MaxHP * .30f);
            SetBossStage(3);
        }
    }
	// 普通受击只显示短暂闪光，保留追击和正在进行的攻击。
	HitFlashRemaining = .08f;
	Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(4,3,2));

	const float Push = KnockbackOverride >= 0.f ? KnockbackOverride
		: bBoss ? GameMode->GetCore().Tuning.ImpactPush * .1f : 0.f;
	#if WITH_EDITOR
	if (!bTestTarget)
	#endif
	{
		if (Push > 0.f) AddActorWorldOffset(Direction.GetSafeNormal2D() * Push, true);
	}
	if (HP <= 0)
    {
        if (bHostileTurret && Summoner.IsValid() && Summoner->GetHP() > 0)
        {
            if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
            {
                const auto& T = GameMode->GetCore().Tuning;
                if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) <= T.MachinistScrapRadius
                    && !GetWorld()->LineTraceTestByObjectType(GetActorLocation(),Player->GetActorLocation(),FCollisionObjectQueryParams(ECC_WorldStatic)))
                {
                    float Amount = T.MachinistScrapDamage;
                    if (FMath::FRand() < T.MachinistCritChanceLv1) Amount *= T.MachinistCritMultiplier;
                    GameMode->DamagePlayer(FMath::RoundToInt(Amount));
                }
            }
        }
		SetActorEnableCollision(false);
		Body->SetVisibility(false, true);
		GameMode->NotifyEnemyKilled(this);
		Destroy();
	}
}

void ARougeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* GM = GameMode.Get();
	if (!GM || GM->GetOverlay() != ERougeOverlay::None) return;
	const auto& T = GM->GetCore().Tuning;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || GM->GetPhase() != ERougePhase::Combat) return;
    if (bBoss) { TickBoss(DeltaSeconds, Player); return; }
    if (IsDuelist() || bHostileTurret) { TickDuelist(DeltaSeconds, Player); return; }
	Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	if (HitFlashRemaining > 0.f)
	{
		HitFlashRemaining -= DeltaSeconds;
		if (HitFlashRemaining <= 0.f)
		{
			const FVector Color = Windup > 0.f ? FVector(1,.9,.08)
				: HealCast > 0.f ? (SupportSpell == 0 ? FVector(.8,.3,2) : SupportSpell == 1 ? FVector(.15,1.5,2) : FVector(2,.15,1)) : FVector(Armor);
			Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), Color);
		}
	}
	if (Stun > 0)
	{
		Stun -= DeltaSeconds;
		if (Stun > 0) return;
		Body->SetRelativeRotation(FRotator::ZeroRotator);
		Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
	}
    // 飞箭使用世界坐标，发射后保留固定方向，玩家可以横向躲避。
    if (bArrowFlying && Arrow)
    {
        const FVector Next = ArrowPosition + ArrowDirection * 850.f * FMath::Min(DeltaSeconds, ArrowLife);
        FCollisionQueryParams Query;
        Query.AddIgnoredActor(this);
        // Pawn 默认忽略 Visibility，使用对象类型查询检测玩家胶囊。
        float HitTime = 2.f;
        int32 HitKind = 0;
        FHitResult Wall;
        const FCollisionShape Shape = FCollisionShape::MakeSphere(5.f);
        if (GetWorld()->SweepSingleByObjectType(Wall, ArrowPosition, Next, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic), Shape, Query))
        {
            HitTime = Wall.Time;
            HitKind = 1;
        }
        for (ARougeEnemy* Ally : GM->GetActiveEnemies()) Query.AddIgnoredActor(Ally);
        TArray<FHitResult> Pawns;
        GetWorld()->SweepMultiByObjectType(Pawns, ArrowPosition, Next, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_Pawn), Shape, Query);
        for (const FHitResult& Hit : Pawns)
        {
            if (Hit.GetActor() == Player && Hit.Time < HitTime)
            {
                HitTime = Hit.Time;
                HitKind = 2;
            }
        }
        // 炮台的外观组件无碰撞，按其位置检查飞箭经过的线段。
        if (ARougeTurret* Turret = ArrowTurretTarget.Get())
        {
            const FVector Center = Turret->GetActorLocation() + FVector(0,0,40);
            const FVector Segment = Next - ArrowPosition;
            const float SegmentTime = FMath::Clamp(FVector::DotProduct(Center - ArrowPosition, Segment)
                / FMath::Max(Segment.SizeSquared(), UE_DOUBLE_SMALL_NUMBER), 0.0, 1.0);
            if (SegmentTime < HitTime && FVector::DistSquared(Center, ArrowPosition + Segment * SegmentTime) <= FMath::Square(55.f))
            {
                HitTime = SegmentTime;
                HitKind = 3;
            }
        }
        if (HitKind != 0)
        {
            if (HitKind == 2) GM->DamagePlayer(ContactDamage);
            else if (HitKind == 3) GM->DamageMachinistTurret(ArrowTurretTarget.Get(), ContactDamage);
            bArrowFlying = false;
        }
        ArrowPosition = Next;
        ArrowLife -= DeltaSeconds;
        if (ArrowLife <= 0.f) bArrowFlying = false;
        Arrow->SetVisibility(bArrowFlying);
        if (bArrowFlying)
        {
            Arrow->SetWorldLocationAndRotation(ArrowPosition, ArrowDirection.Rotation());
        }
    }
    // 使用组件的局部坐标表现拉弓、挥刀和施法。
    if (!bBoss && Weapon)
    {
        if (Kind == ERougeEnemyKind::Archer)
        {
            const float Draw = Windup > 0.f ? FMath::Clamp(1.f - Windup / .45f, 0.f, 1.f) : 0.f;
            Weapon->SetRelativeLocation({39.f - 25.f * Draw, 0.f, 20.f});
            Arm->SetRelativeLocationAndRotation({12.f - 22.f * Draw,30.f,22.f}, FRotator(35.f * Draw,0,0));
        }
        else if (Kind == ERougeEnemyKind::Support)
        {
            const float Cast = HealCast > 0.f ? FMath::Sin(FMath::Clamp(1.f - HealCast / .6f, 0.f, 1.f) * PI) : 0.f;
            Weapon->SetRelativeLocation({46.f,30.f,82.f + 18.f * Cast});
            Weapon->SetRelativeRotation(FRotator(0.f, 0.f, 35.f * Cast));
        }
        else if (Kind == ERougeEnemyKind::Melee)
        {
            const float Lift = Windup > 0.f ? FMath::Clamp(Windup / FMath::Max(T.AttackWindup, .01f), 0.f, 1.f) : 0.f;
            Weapon->SetRelativeLocation({52.f - 32.f * Lift,30.f,22.f + 45.f * Lift});
            Weapon->SetRelativeRotation(FRotator(70.f * Lift,0,0));
        }
    }
    if (!bBoss && Shield)
    {
        const float Guard = Windup > 0.f ? 1.f : 0.f;
        Shield->SetRelativeLocation({42.f + 5.f * Guard,-22.f,20.f + 12.f * Guard});
    }
    const FVector Here = GetActorLocation();
	// 目标选择：默认玩家；炮台更近且未达仇恨上限（MachinistTurretMaxAttackers）时才改打炮台；前摇期间锁定原目标
	AActor* Target = GM->PickEnemyAttackTarget(Player, Here, FocusTarget.Get(), this);
	if (Windup > 0 && IsValid(FocusTarget.Get())) Target = FocusTarget.Get();
	FocusTarget = Target;
	if (!Target) return;
	ARougeTurret* TargetTurret = Cast<ARougeTurret>(Target);
	const FVector TargetLoc = TargetTurret ? TargetTurret->GetActorLocation() + FVector(0, 0, 40) : Target->GetActorLocation();
	const FVector Delta = TargetLoc - Here;
	SetActorRotation(FRotator(0, Delta.Rotation().Yaw, 0));
	FCollisionQueryParams ReachParams;
	ReachParams.AddIgnoredActor(this);
	ReachParams.AddIgnoredActor(Target);
    if (!bBoss && (Kind == ERougeEnemyKind::Archer || Kind == ERougeEnemyKind::Support))
    {
        HealCooldown = FMath::Max(0.f, HealCooldown - DeltaSeconds);
        const float Distance = FVector::Dist2D(Here, TargetLoc);
        const bool bVisible = !GetWorld()->LineTraceTestByObjectType(Here, TargetLoc,
            FCollisionObjectQueryParams(ECC_WorldStatic), ReachParams);
        if (Kind == ERougeEnemyKind::Support)
        {
            if (HealCast > 0.f)
            {
                HealCast -= DeltaSeconds;
                if (HealCast <= 0.f)
                {
                    if (SupportSpell == 0) GM->HealNearbyEnemies(this);
                    else GM->ApplySupportDebuff(this, SupportSpell);
                    SupportSpell = (SupportSpell + 1) % 3;
                    HealCooldown = 2.5f;
                    Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
                }
                return;
            }
            if (HealCooldown <= 0.f)
            {
                HealCast = .6f;
                StopChasing();
                const FVector SpellColor = SupportSpell == 0 ? FVector(.8,.3,2)
                    : SupportSpell == 1 ? FVector(.15,1.5,2) : FVector(2,.15,1);
                Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), SpellColor);
                return;
            }
        }
        else if (Windup > 0.f)
        {
            Windup -= DeltaSeconds;
            if (Windup <= 0.f)
            {
                Cooldown = 1.2f;
                if (bVisible && !bArrowFlying)
                {
                    ArrowPosition = Here + GetActorForwardVector() * 55.f + FVector(0,0,25);
                    ArrowDirection = (TargetLoc - ArrowPosition).GetSafeNormal();
                    ArrowTurretTarget = TargetTurret;
                    ArrowLife = 2.f;
                    bArrowFlying = true;
                    Arrow->SetVisibility(true);
                }
                Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
            }
            return;
        }
        else if (Distance < 900.f && bVisible && Cooldown <= 0.f && !bArrowFlying)
        {
            StopChasing();
            Windup = .45f;
            Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1,.9,.1));
            return;
        }
        const float Preferred = Kind == ERougeEnemyKind::Archer ? 650.f : 550.f;
        if (Distance < Preferred * .7f)
            Chase(Here + (Here - TargetLoc).GetSafeNormal2D() * 350.f, DeltaSeconds, true);
        else if (Distance > Preferred || !bVisible)
            Chase(TargetLoc, DeltaSeconds);
        else StopChasing();
        return;
    }
	const bool bInReach = (TargetTurret ? FVector::Dist2D(Here, TargetTurret->GetActorLocation()) : Delta.Size()) <= T.EnemyAttackRange
		&& !GetWorld()->LineTraceTestByObjectType(Here, TargetLoc, FCollisionObjectQueryParams(ECC_WorldStatic), ReachParams);
	if (Windup > 0)
	{
		Windup -= DeltaSeconds;
		if (Windup <= 0)
		{
			Cooldown = T.EnemyAttackInterval;
			Arm->SetRelativeLocationAndRotation({42,30,30}, FRotator::ZeroRotator);
			Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
			if (bInReach)
			{
				if (TargetTurret) GM->DamageMachinistTurret(TargetTurret, ContactDamage);
				else GM->DamagePlayer(ContactDamage);
			}
		}
		return;
	}
	if (Cooldown < T.EnemyAttackInterval - T.HitStun)
	{
		Arm->SetRelativeLocationAndRotation({12,30,22}, FRotator(-55,0,0));
	}
	if (bInReach)
	{
		StopChasing();
		if (Cooldown <= 0)
		{
			Windup = T.AttackWindup;
			Arm->SetRelativeLocationAndRotation({5,30,60}, FRotator(75,0,0));
			Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1,.9,.08));
		}
		return;
	}
	const FVector TargetFeet = TargetTurret ? TargetTurret->GetActorLocation() : Player->GetNavAgentLocation();
	if (!Chase(TargetFeet, DeltaSeconds) && TargetTurret)
	{
		// 炮台落点不可达（寻路失败）时回退继续追击玩家
		FocusTarget = Player;
		Chase(Player->GetNavAgentLocation(), DeltaSeconds);
	}
}

void ARougeEnemy::StopChasing()
{
	if (auto* AI = Cast<AAIController>(GetController()))
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	RepathRemaining = 0;
}

bool ARougeEnemy::Chase(const FVector& TargetFeet, float DeltaSeconds, bool bDirect)
{
	auto* AI = Cast<AAIController>(GetController());
	if (!AI) return true;
	RepathRemaining -= DeltaSeconds;
	if (RepathRemaining > 0) return true;
	const auto& T = GameMode->GetCore().Tuning;
	RepathRemaining = T.EnemyRepathTime;
	const FVector Feet = GetNavAgentLocation();
	const FVector Goal = bDirect ? TargetFeet : GameMode->ApproachPoint(this, TargetFeet);
	const bool bStalled = FVector::Dist2D(Feet, LastFeet) < T.EnemyCapsuleRadius * .25f;
	LastFeet = Feet;
	if (!bStalled && AI->GetMoveStatus() == EPathFollowingStatus::Moving &&
		FVector::Dist(LastGoal, Goal) < T.EnemyCapsuleRadius * .5f) return true;
	LastGoal = Goal;
	return AI->MoveToLocation(Goal, 5.f, false, true, true, true) != EPathFollowingRequestResult::Failed;
}
