#include "RougeEnemy.h"
#include "RougeGameMode.h"
#include "RougeShapes.h"
#include "RougeFeedback.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr float SweepRange = 320.f;
    constexpr float ChargeRange = 760.f;
    constexpr float SlamRange = 370.f;
    constexpr float PulseRange = 650.f;
    bool ClearSight(UWorld* World, const FVector& A, const FVector& B)
    {
        return World && !World->LineTraceTestByObjectType(A, B, FCollisionObjectQueryParams(ECC_WorldStatic));
    }
}

void ARougeEnemy::SetBossStage(int32 Stage)
{
    BossStage = Stage;
    BossAttack = -1;
    BossTimer = 0.f;
    BossRecovery = 2.f;
    bBossImpact = false;
    bChargeHit = false;
    ChargeElapsed = 0.f;
    StopChasing();
    HideBossTelegraph();
    if (Stage == 3)
    {
        HazardTime = 0.f;
        if (BossHazard) BossHazard->SetVisibility(false);
        UpdateBossHazardVisual();
    }
    for (const auto& Part : BossFanWarnings) if (Part) Part->SetVisibility(false);
    if (BossLeftArm) BossLeftArm->SetRelativeRotation(FRotator::ZeroRotator);
    if (BossRightArm) BossRightArm->SetRelativeRotation(FRotator::ZeroRotator);
    if (Stage == 3)
    {
        bCoreUnlocked = false;
        BossSummonElapsed = 0.f;
        BossSummonPulse = 0.f;
        if (GameMode.IsValid() && GameMode->Feedback)
            GameMode->Feedback->ThunderRing(GetActorLocation()-FVector(0,0,75),210.f);
        if (BossLeftArm) BossLeftArm->SetRelativeRotation(FRotator(-65,0,0));
        if (BossRightArm) BossRightArm->SetRelativeRotation(FRotator(-65,0,0));
        if (Chest) Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(2, .35f, .04f));
    }
}

void ARougeEnemy::ResolveBossImpact(APawn* Player)
{
    if (!Player || !GameMode.IsValid()) return;
    const FVector Delta = Player->GetActorLocation() - BossOrigin;
    const float Distance = Delta.Size2D();
    bool bHit = false;
    if (BossAttack == 0)
        bHit = Distance <= SweepRange && FVector::DotProduct(Delta.GetSafeNormal2D(), BossDirection) >= .0f;
    else if (BossAttack == 2) bHit = Distance <= SlamRange;
    else if (BossAttack == 3)
        bHit = Distance <= PulseRange && FVector::DotProduct(Delta.GetSafeNormal2D(), BossDirection) >= .65f;
    if (bHit && ClearSight(GetWorld(), BossOrigin, Player->GetActorLocation()))
        GameMode->DamagePlayer(BossAttack == 2 ? 24 : BossAttack == 3 ? 18 : 17);
}

void ARougeEnemy::TickBoss(float Dt, APawn* Player)
{
    if (!BossWarning)
    {
        using namespace RougeShapes;
        const FLinearColor Warning(1.f, .045f, .01f);
        BossWarning = Cylinder(Body, TEXT("BossAreaWarning"), {0,0,-85}, {100,100,2}, Warning);
        BossWarning->SetVisibility(false);
        BossHazard = Cylinder(Body, TEXT("BossHazard"), {0,0,-85}, {300,300,2}, Warning);
        BossHazard->SetVisibility(false);
        BossLeftArm = NewObject<USceneComponent>(this, TEXT("BossLeftJoint"));
        BossLeftArm->SetupAttachment(Body);
        BossLeftArm->SetRelativeLocation({12,-48,38});
        BossLeftArm->RegisterComponent();
        BossRightArm = NewObject<USceneComponent>(this, TEXT("BossRightJoint"));
        BossRightArm->SetupAttachment(Body);
        BossRightArm->SetRelativeLocation({12,48,38});
        BossRightArm->RegisterComponent();
        const FLinearColor Steel(.24f,.32f,.4f);
        Box(BossLeftArm, TEXT("BossLeftArm"), {38,0,-12}, {76,25,30}, Steel);
        Box(BossLeftArm, TEXT("BossLeftFist"), {76,0,-25}, {36,38,38}, Armor);
        Box(BossRightArm, TEXT("BossRightArm"), {38,0,-12}, {76,25,30}, Steel);
        Box(BossRightArm, TEXT("BossRightFist"), {76,0,-25}, {36,38,38}, Armor);
        for (int32 I = 0; I < 9; ++I)
        {
            auto* Part = Box(Body, FName(*FString::Printf(TEXT("BossFanWarning%d"), I)), {0,0,-85}, {1,1,2}, Warning);
            Part->SetVisibility(false);
            BossFanWarnings.Add(Part);
        }
    }
    if (BossStage == 3)
    {
        // 保持瘫痪，直到三名不同流派的敌人全部被击败。
        if (BossMinions.Num() == 0)
        {
            TArray<int32> Pool = {1,2,3,4,5,6};
            for (int32 I = 0; I < 3; ++I)
            {
                const int32 Pick = FMath::RandRange(0, Pool.Num()-1);
                const int32 Type = Pool[Pick];
                Pool.RemoveAt(Pick);
                // 记录类型，生成失败时稍后重试。
                BossMinions.Add(nullptr);
                BossMinionTypes.Add(Type);
            }
        }
        BossSummonElapsed += Dt;
        BossSummonPulse -= Dt;
        const bool Pulse = BossSummonPulse <= 0.f;
        if (Pulse) BossSummonPulse = .18f;
        if (Pulse && GameMode->Feedback)
            GameMode->Feedback->CoreOrbit(GetActorLocation()+FVector(0,0,24),BossSummonElapsed,bCoreUnlocked);
        const FLinearColor SummonColors[] = {
            FLinearColor(3,.7f,.12f), FLinearColor(.2f,1.5f,3), FLinearColor(3,.3f,.1f),
            FLinearColor(.2f,2,1), FLinearColor(3,2,.2f), FLinearColor(1.8f,.5f,3)
        };
        bool bPending = false;
        for (int32 I = 0; I < BossMinions.Num(); ++I)
        {
            if (BossMinionSpawned[I]) continue;
            bPending = true;
            const float Announce = I*.35f;
            if (BossSummonElapsed < Announce) continue;
            const FVector Offset = FVector::ForwardVector.RotateAngleAxis(120.f*I + 30.f, FVector::UpVector) * 330.f;
            const FVector Portal = GetActorLocation() + Offset;
            const FLinearColor Color = SummonColors[BossMinionTypes[I]-1];
            if (BossSummonElapsed < Announce+1.1f)
            {
                if (Pulse && GameMode->Feedback) GameMode->Feedback->SummonRift(Portal,Color,false);
                continue;
            }
            if (auto* Unit = GameMode->SpawnBossUnit(Portal, BossMinionTypes[I]))
            {
                BossMinions[I] = Unit;
                BossMinionSpawned[I] = true;
                if (GameMode->Feedback) GameMode->Feedback->SummonRift(Unit->GetActorLocation(),Color,true);
            }
        }
        bPending = false;
        for (int32 I=0; I<BossMinions.Num(); ++I) if (!BossMinionSpawned[I]) bPending = true;
        bool bAlive = bPending;
        for (const auto& Unit : BossMinions) if (Unit.IsValid() && Unit->GetHP() > 0) bAlive = true;
        if (!bAlive && !bCoreUnlocked)
        {
            bCoreUnlocked = true;
            Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(.05f, 2.f, 2.f));
            if (GameMode->Feedback) GameMode->Feedback->ThunderRing(GetActorLocation()-FVector(0,0,75),180.f);
        }
        return;
    }
    if (BossStage == 2 && !bStageTwoSummons)
    {
        bStageTwoSummons = true;
        for (int32 I = 0; I < 2; ++I)
            GameMode->SpawnBossUnit(GetActorLocation() + FVector::ForwardVector.RotateAngleAxis(180.f*I+90.f,FVector::UpVector)*300.f, 0);
    }
    if (HazardTime > 0.f)
    {
        HazardTime -= Dt;
        HazardPulse -= Dt;
        if (HazardPulse <= 0.f)
        {
            HazardPulse = .75f;
            if (FVector::Dist2D(Player->GetActorLocation(), HazardCenter) <= 160.f
                && FMath::Abs(Player->GetActorLocation().Z-HazardCenter.Z) < 180.f)
                GameMode->DamagePlayer(8);
        }
        UpdateBossHazardVisual();
    }
    const FVector Here = GetActorLocation();
    const FVector Direction = (Player->GetActorLocation() - Here).GetSafeNormal2D();
    if (BossAttack < 0)
    {
        BossRecovery -= Dt;
        if (!Direction.IsNearlyZero()) SetActorRotation(Direction.Rotation());
        if (BossRecovery > 0) return;
        const float Distance = FVector::Dist2D(Here, Player->GetActorLocation());
        const int32 Cycle = BossNextAttack++ % (BossStage == 1 ? 3 : 5);
        BossAttack = Cycle;
        if (Distance > ChargeRange && BossAttack < 3) BossAttack = 1;
        BossOrigin = Here;
        BossDirection = Direction.IsNearlyZero() ? GetActorForwardVector() : Direction;
        BossTimer = BossAttack == 2 ? 1.25f : 1.f;
        bBossImpact = false;
        bChargeHit = false;
        ChargeElapsed = 0;
        if (BossAttack == 4) BossOrigin = Player->GetActorLocation();
        UpdateBossTelegraph(0.f);
        return;
    }
    if (!bBossImpact)
    {
        BossTimer -= Dt;
        UpdateBossTelegraph(1.f-BossTimer/(BossAttack == 2 ? 1.25f : 1.f));
        const float Lift = BossAttack == 2 ? 70.f : 45.f;
        if (BossLeftArm) BossLeftArm->SetRelativeRotation(FRotator(Lift,0,0));
        if (BossRightArm) BossRightArm->SetRelativeRotation(FRotator(Lift,0,0));
        if (BossTimer > 0) return;
        bBossImpact = true;
        HideBossTelegraph();
        if (GameMode->Feedback)
        {
            const FVector Impact = BossOrigin - FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-8);
            if (BossAttack == 0) GameMode->Feedback->WindSlash(Impact,BossDirection,SweepRange,160.f);
            if (BossAttack == 2) GameMode->Feedback->Explosion(Impact,SlamRange,1.5f);
            if (BossAttack == 3) GameMode->Feedback->ThunderRing(Impact,PulseRange*.5f);
        }
        if (BossAttack == 4)
        {
            HazardCenter = BossOrigin;
            HazardTime = 3.f;
            HazardPulse = .75f;
            UpdateBossHazardVisual();
        }
        else if (BossAttack != 1) ResolveBossImpact(Player);
    }
    if (BossAttack == 1 && ChargeElapsed < .55f)
    {
        const float Step = FMath::Min(Dt, .55f-ChargeElapsed);
        const FVector Start = GetActorLocation();
        FHitResult Hit;
        AddActorWorldOffset(BossDirection * (ChargeRange/.55f) * Step, true, &Hit);
        const FVector End = GetActorLocation();
        BossChargeFxPulse -= Dt;
        if (BossChargeFxPulse <= 0 && GameMode->Feedback)
        {
            BossChargeFxPulse = .12f;
            GameMode->Feedback->CombatTrace(Start,End,FLinearColor(.3f,2.4f,4),12.f);
        }
        const FVector Segment = End - Start;
        const float T = Segment.SizeSquared2D() > 1 ? FMath::Clamp(FVector::DotProduct(Player->GetActorLocation()-Start, Segment)/Segment.SizeSquared(),0.f,1.f) : 0.f;
        if (!bChargeHit && FVector::Dist2D(Player->GetActorLocation(), Start+Segment*T) < 90.f)
        {
            GameMode->DamagePlayer(22);
            bChargeHit = true;
        }
        ChargeElapsed += Step;
        if (!Hit.bBlockingHit && ChargeElapsed < .55f) return;
    }
    BossAttack = -1;
    BossRecovery = BossStage == 1 ? 1.6f : .95f;
    if (BossLeftArm) BossLeftArm->SetRelativeRotation(FRotator::ZeroRotator);
    if (BossRightArm) BossRightArm->SetRelativeRotation(FRotator::ZeroRotator);
}
