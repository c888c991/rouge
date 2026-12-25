#include "RougeEnemy.h"
#include "RougeGameMode.h"
#include "RougeShapes.h"
#include "Components/CapsuleComponent.h"

namespace
{
    const FLinearColor AttackRed(2.8f,.13f,.025f);
    const FLinearColor EnergyCyan(.08f,2.2f,3.8f);
    constexpr float PiF = 3.14159265f;
}

void ARougeEnemy::HideBossTelegraph()
{
    for (const auto& Part : BossTelegraphParts) if (Part) Part->SetVisibility(false);
    if (BossWarning) BossWarning->SetVisibility(false);
    for (const auto& Part : BossFanWarnings) if (Part) Part->SetVisibility(false);
}

void ARougeEnemy::UpdateBossTelegraph(float Progress)
{
    if (BossAttack < 0) return;
    if (BossTelegraphParts.Num() == 0)
    {
        for (int32 I=0; I<64; ++I)
        {
            auto* Part = RougeShapes::Box(GetCapsuleComponent(),FName(*FString::Printf(TEXT("BossTelegraph%d"),I)),
                FVector::ZeroVector,FVector(1),AttackRed);
            Part->SetAbsolute(true,true,true);
            Part->SetVisibility(false);
            BossTelegraphParts.Add(Part);
        }
    }
    const int32 ColorType = BossAttack == 3 || BossAttack == 4 ? 1 : 0;
    const bool ChangeColor = BossTelegraphColorType != ColorType;
    BossTelegraphColorType = ColorType;
    if (ChangeColor)
        for (const auto& Part : BossTelegraphParts) if (Part)
            Part->SetVectorParameterValueOnMaterials(TEXT("Color"),FVector(ColorType == 1 ? EnergyCyan : AttackRed));
    const float P = FMath::Clamp(Progress,0.f,1.f);
    const float Z = BossOrigin.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+5.f;
    const FVector Origin(BossOrigin.X,BossOrigin.Y,Z);
    int32 Used = 0;
    auto Line = [&](const FVector& A, const FVector& B, float Width)
    {
        if (!BossTelegraphParts.IsValidIndex(Used)) return;
        auto* Part = BossTelegraphParts[Used++].Get();
        const FVector D = B-A;
        Part->SetWorldLocationAndRotation((A+B)*.5f, D.GetSafeNormal2D().Rotation());
        Part->SetWorldScale3D(FVector(D.Size2D(),Width,2.f)/100.f);
        Part->SetVisibility(true);
    };
    auto Ring = [&](float Radius, int32 Segments, float Width)
    {
        for (int32 I=0; I<Segments; ++I)
        {
            const float A = 2.f*PiF*I/Segments, B = 2.f*PiF*(I+1)/Segments;
            Line(Origin+FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius,
                Origin+FVector(FMath::Cos(B),FMath::Sin(B),0)*Radius,Width);
        }
    };
    auto Arc = [&](float Radius, float HalfAngle, int32 Segments, float Width)
    {
        for (int32 I=0; I<Segments; ++I)
        {
            const float A = -HalfAngle+2.f*HalfAngle*I/Segments;
            const float B = -HalfAngle+2.f*HalfAngle*(I+1)/Segments;
            Line(Origin+BossDirection.RotateAngleAxis(A,FVector::UpVector)*Radius,
                Origin+BossDirection.RotateAngleAxis(B,FVector::UpVector)*Radius,Width);
        }
    };
    if (BossAttack == 0 || BossAttack == 3)
    {
        const float Radius = BossAttack == 0 ? 320.f : 650.f;
        const float Angle = BossAttack == 0 ? 90.f : 49.46f;
        Arc(Radius,Angle,24,8.f);
        Line(Origin,Origin+BossDirection.RotateAngleAxis(-Angle,FVector::UpVector)*Radius,6.f);
        Line(Origin,Origin+BossDirection.RotateAngleAxis(Angle,FVector::UpVector)*Radius,6.f);
        const float SweepAngle = -Angle + 2.f*Angle*P;
        for (int32 I=0; I<16 && P > .01f; ++I)
        {
            const float A = -Angle+2.f*Angle*P*I/16.f;
            const float B = -Angle+2.f*Angle*P*(I+1)/16.f;
            Line(Origin+BossDirection.RotateAngleAxis(A,FVector::UpVector)*Radius*.9f,
                Origin+BossDirection.RotateAngleAxis(B,FVector::UpVector)*Radius*.9f,10.f);
        }
        Line(Origin,Origin+BossDirection.RotateAngleAxis(SweepAngle,FVector::UpVector)*Radius,9.f);
    }
    else if (BossAttack == 1)
    {
        const FVector Side = FVector::CrossProduct(FVector::UpVector,BossDirection);
        Line(Origin+Side*50,Origin+BossDirection*760+Side*50,8);
        Line(Origin-Side*50,Origin+BossDirection*760-Side*50,8);
        for (int32 I=0; I<6; ++I)
        {
            const float Along = FMath::Fmod(I*125.f+P*125.f,730.f)+15.f;
            const FVector Tip = Origin+BossDirection*Along;
            Line(Tip-BossDirection*32+Side*27,Tip,7);
            Line(Tip-BossDirection*32-Side*27,Tip,7);
        }
    }
    else
    {
        const float Radius = BossAttack == 4 ? 160.f : 370.f;
        Ring(Radius,28,8);
        Ring(FMath::Max(12.f,Radius*(1.f-P)),20,7);
    }
    for (int32 I=Used; I<BossTelegraphParts.Num(); ++I) BossTelegraphParts[I]->SetVisibility(false);
}

void ARougeEnemy::UpdateBossHazardVisual()
{
    if (HazardTime <= 0)
    {
        for (const auto& Part : BossHazardParts) if (Part) Part->SetVisibility(false);
        return;
    }
    if (BossHazardParts.Num() == 0)
    {
        for (int32 I=0; I<28; ++I)
        {
            auto* Part = RougeShapes::Box(GetCapsuleComponent(),FName(*FString::Printf(TEXT("BossHazardEdge%d"),I)),
                FVector::ZeroVector,FVector(1),EnergyCyan);
            Part->SetAbsolute(true,true,true);
            BossHazardParts.Add(Part);
        }
    }
    const FVector Center(HazardCenter.X,HazardCenter.Y,GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+6);
    const float Width = 6.f+3.f*FMath::Sin(HazardTime*12.f);
    for (int32 I=0; I<BossHazardParts.Num(); ++I)
    {
        const float Angle = 360.f*(I+.5f)/BossHazardParts.Num();
        const FVector Out = FVector::ForwardVector.RotateAngleAxis(Angle,FVector::UpVector);
        auto* Part = BossHazardParts[I].Get();
        Part->SetWorldLocationAndRotation(Center+Out*160.f,FRotator(0,Angle+90.f,0));
        Part->SetWorldScale3D(FVector(34.f,Width,2.f)/100.f);
        Part->SetVisibility(true);
    }
}


#if WITH_EDITOR
void ARougeEnemy::PreviewBossTelegraphForTest(APawn* Player, int32 Attack)
{
    if (!bBoss || !Player) return;
    TickBoss(0.f,Player);
    BossAttack = FMath::Clamp(Attack,0,4);
    BossOrigin = BossAttack == 4 ? Player->GetActorLocation() : GetActorLocation();
    BossDirection = (Player->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
    UpdateBossTelegraph(.65f);
    SetActorTickEnabled(false);
}
#endif
