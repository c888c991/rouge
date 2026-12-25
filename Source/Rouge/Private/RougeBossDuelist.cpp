#include "RougeEnemy.h"
#include "RougeGameMode.h"
#include "RougeShapes.h"
#include "RougeTurret.h"
#include "RougeFeedback.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const FLinearColor Colors[] = {
        FLinearColor(.95f,.25f,.03f), FLinearColor(.1f,.5f,1.f),
        FLinearColor(.95f,.1f,.05f), FLinearColor(.1f,1.f,.5f),
        FLinearColor(1.f,.7f,.05f), FLinearColor(.65f,.2f,1.f)
    };
    const float Ranges[6][3] = {
        {750,750,750}, {1200,350,1200}, {750,750,0},
        {600,450,250}, {750,750,0}, {0,0,0}
    };
    const float Cooldowns[6][3] = {
        {7,8,8}, {6,12,25}, {8,8,15}, {6,8,12}, {8,14,6}, {8,10,14}
    };
    bool Visible(UWorld* World, FVector A, FVector B)
    {
        return World && !World->LineTraceTestByObjectType(A,B,FCollisionObjectQueryParams(ECC_WorldStatic));
    }
}

void ARougeEnemy::InitDuelist(ARougeGameMode* Mode, int32 Archetype)
{
    InitEnemy(Mode, false);
    DuelistArchetype = FMath::Clamp(Archetype, 1, 6);
    MaxHP = HP = 110;
    const auto& T = Mode->GetCore().Tuning;
    if (DuelistArchetype == 4)
        MaxHP = HP = FMath::RoundToInt(MaxHP * (1.f + T.WindBodyMaxHpPct1));
    Armor = Colors[DuelistArchetype-1];
    Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
    GetCharacterMovement()->MaxWalkSpeed = T.EnemyMoveSpeed * 1.15f;
    DuelistDecision = 1.f + .2f * DuelistArchetype;
    using namespace RougeShapes;
    const FLinearColor Steel(.55f,.64f,.72f);
    Box(Body, TEXT("DuelistCrest"), {0,0,91}, {26,14,18}, Armor);
    if (DuelistArchetype == 4 || DuelistArchetype == 3)
        Weapon = Box(Body, TEXT("DuelistBlade"), {53,30,22}, {65,9,16}, Steel);
    else if (DuelistArchetype == 1)
        Weapon = Box(Body, TEXT("DuelistFocus"), {36,30,35}, {22,22,50}, Armor);
    else Weapon = Box(Body, TEXT("DuelistWeapon"), {46,30,22}, {48,15,20}, Steel);
    if (DuelistArchetype == 1)
    {
        Box(Body,TEXT("MageStaff"),{38,30,20},{8,8,106},Steel);
        Box(Body,TEXT("MageStaffHead"),{38,30,77},{30,30,34},Armor);
        Box(Body,TEXT("MageShoulder"),{0,-32,48},{35,24,22},Armor);
    }
    if (DuelistArchetype == 2)
    {
        Cylinder(Body,TEXT("ThunderCoil"),{-20,0,35},{30,30,55},Armor);
        Box(Body,TEXT("ThunderAntenna"),{-24,0,82},{7,7,45},Steel);
    }
    if (DuelistArchetype == 3)
    {
        Box(Body,TEXT("FoundryFurnace"),{-24,0,22},{22,45,54},Steel);
        Box(Body,TEXT("FoundryVent"),{-37,0,22},{5,29,30},Armor);
    }
    if (DuelistArchetype == 4)
        Box(Body,TEXT("WindSheath"),{-19,-15,8},{12,14,100},Armor,35);
    if (DuelistArchetype == 5)
    {
        Box(Body,TEXT("MachinistPack"),{-23,0,22},{25,42,56},Steel);
        Cylinder(Body,TEXT("MachinistCore"),{-38,0,22},{23,23,10},Armor,FRotator(90,0,0));
    }
    if (DuelistArchetype == 6)
    {
        Box(Body,TEXT("WeaponMasterPack"),{-22,0,20},{24,43,50},Armor);
        Box(Body,TEXT("WeaponMasterLongBarrel"),{75,30,22},{34,9,9},Steel);
        Box(Body,TEXT("WeaponMasterSight"),{48,30,36},{18,8,10},Armor);
    }
}

void ARougeEnemy::InitHostileTurret(ARougeGameMode* Mode, ARougeEnemy* OwnerEnemy, bool bHeavyTurret)
{
    InitEnemy(Mode, false);
    bHostileTurret = true;
    bHeavyHostileTurret = bHeavyTurret;
    Summoner = OwnerEnemy;
    MaxHP = HP = bHeavyTurret ? 55 : 35;
    Armor = FLinearColor(1,.28f,.025f);
    Body->SetVisibility(false,true);
    GetCharacterMovement()->DisableMovement();
    using namespace RougeShapes;
    auto* Root = GetCapsuleComponent();
    const FLinearColor Metal(.18f,.22f,.28f), Steel(.55f,.64f,.72f);
    Cylinder(Root,TEXT("HostileTurretBase"),{0,0,-76},{85,85,18},Metal);
    Cylinder(Root,TEXT("HostileTurretRing"),{0,0,-61},{65,65,12},Armor);
    Cylinder(Root,TEXT("HostileTurretColumn"),{0,0,-38},{38,38,42},Steel);
    Chest = Box(Root,TEXT("HostileTurretHead"),{0,0,-8},{54,50,38},Armor);
    if (bHeavyTurret)
    {
        Box(Root,TEXT("HostileMortarCradle"),{8,0,10},{40,50,22},Metal,25);
        Cylinder(Root,TEXT("HostileMortarTube"),{22,0,29},{25,25,54},Steel,FRotator(25,0,0));
        Cylinder(Root,TEXT("HostileMortarMuzzle"),{31,0,48},{30,30,9},Armor,FRotator(25,0,0));
    }
    else
    {
        Box(Root,TEXT("HostileSentryBarrel"),{39,0,-8},{58,15,15},Steel);
        Box(Root,TEXT("HostileSentryMuzzle"),{66,0,-8},{12,20,20},Metal);
    }
}

void ARougeEnemy::TickDuelistState(float Dt)
{
    const auto& T = GameMode->GetCore().Tuning;
    auto Decay = [Dt](float& V) { V = FMath::Max(0.f,V-Dt); };
    const bool WasOverclocked = DuelistBuff > 0;
    Decay(DuelistBuff); Decay(DuelistMarkTime); Decay(DuelistGuard);
    Decay(DuelistReloadMark); Decay(DuelistTracer); Decay(DuelistFuse); Decay(DuelistGapTime);
    if (DuelistGapTime <= 0) DuelistGap = 0;
    Decay(DuelistDecision);
    for (float& C : DuelistCooldowns) Decay(C);
    if (DuelistMarkTime <= 0) { DuelistElement = -1; DuelistCharge = 0; }
    if (DuelistArchetype == 5 && WasOverclocked && DuelistBuff <= 0)
        for (auto& Turret : OwnedTurrets)
            if (Turret.IsValid() && !Turret->bHeavyHostileTurret)
                Turret->DuelistDecision = FMath::Max(Turret->DuelistDecision,2.f);
    if (DuelistArchetype == 2 || DuelistArchetype == 3)
    {
        DuelistQuiet += Dt;
        const float Delay = DuelistArchetype == 2 ? T.ThunderOverloadDecayDelay : T.FoundryQuietDelay;
        const float Rate = DuelistArchetype == 2 ? T.ThunderOverloadDecayRate : T.FoundryQuietCoolingRate;
        if (DuelistQuiet > Delay) DuelistHeat = FMath::Max(0.f,DuelistHeat-Rate*Dt);
    }
    if (DuelistArchetype == 4)
    {
        const float Speed = T.EnemyMoveSpeed * 1.15f * (DuelistResource >= T.WindSpiritThreshold ? 1.f+T.WindSpiritHastePct : 1.f);
        GetCharacterMovement()->MaxWalkSpeed = Speed;
    }
    if (DuelistArchetype == 4 && DuelistQuiet > (DuelistResource >= 60 ? 6.f : T.WindDecayDelay))
        DuelistResource = FMath::Max(0.f,DuelistResource-T.WindDecayRate*Dt);
    if (DuelistArchetype == 4) DuelistQuiet += Dt;
    if (DuelistArchetype == 6)
    {
        const int32 Capacity[] = {30,12,5};
        const float Regen[] = {T.WMAkRegenInterval,T.WMAa12RegenInterval,T.WMAwpRegenInterval};
        for (int32 I=0; I<3; ++I)
        {
            DuelistRegen[I] += Dt;
            while (DuelistRegen[I] >= Regen[I] && Regen[I] > 0)
            {
                DuelistRegen[I] -= Regen[I];
                DuelistReserve[I] = FMath::Min(Capacity[I],DuelistReserve[I]+1);
            }
        }
    }
}

float ARougeEnemy::GetDuelistIncomingScale() const
{
    if (DuelistArchetype != 4 || !GameMode.IsValid()) return 1.f;
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    const auto& T = GameMode->GetCore().Tuning;
    if (!Player || FVector::Dist2D(Player->GetActorLocation(),GetActorLocation()) > T.WindGuardRadius) return 1.f;
    return 1.f - FMath::Min(T.WindGuardPerEnemyPct,T.WindGuardCapPct1);
}

void ARougeEnemy::OnDuelistDamaged()
{
    if (!GameMode.IsValid() || DuelistArchetype != 2 || DuelistGuard > 0 || DuelistCharge <= 0) return;
    const auto& T = GameMode->GetCore().Tuning;
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player || FVector::Dist2D(Player->GetActorLocation(),GetActorLocation()) > T.ThunderGuardRadius
        || !Visible(GetWorld(),GetActorLocation(),Player->GetActorLocation())) return;
    DuelistGuard = T.ThunderGuardCooldown1;
    const int32 Charges = DuelistCharge;
    DuelistCharge = 0; DuelistMarkTime = 0;
    DealDuelistDamage(FMath::RoundToInt(T.PistolDamage *
        (T.ThunderGuardPct1 + Charges*T.ThunderDetonatePerStackPct)));
}

bool ARougeEnemy::CanUseDuelistMove(int32 Move, float Dist) const
{
    const int32 Row = DuelistArchetype-1;
    if (Row < 0 || Row >= 6 || Move < 0 || Move >= 3 || DuelistCooldowns[Move] > 0) return false;
    if (Row == 5) return DuelistGun != Move && DuelistAmmo[Move] > 0;
    if (Row == 4)
    {
        if (Move == 2) return DuelistBuff <= 0 && OwnedTurrets.ContainsByPredicate(
            [](const TWeakObjectPtr<ARougeEnemy>& U){ return U.IsValid() && !U->bHeavyHostileTurret; });
        if (OwnedTurrets.ContainsByPredicate([Move](const TWeakObjectPtr<ARougeEnemy>& U){
            return U.IsValid() && U->bHeavyHostileTurret == (Move == 1); })) return false;
        return Dist <= Ranges[Row][Move];
    }
    if (Row == 1 && Move == 2 && DuelistCharge == 0) return false;
    if (Row == 2 && Move == 1 && DuelistMarkTime <= 0) return false;
    if (Row == 2 && Move == 2 && DuelistHeat < 15) return false;
    if (Row == 3 && Move == 2 && DuelistResource <= 0) return false;
    return Dist <= Ranges[Row][Move];
}

void ARougeEnemy::TickDuelist(float Dt, APawn* Player)
{
    auto* GM = GameMode.Get();
    if (!GM || !Player) return;
    if (bHostileTurret && (!Summoner.IsValid() || Summoner->GetHP() <= 0))
    {
        GM->DespawnBossUnit(this);
        return;
    }
    if (!DuelistWarning)
    {
        DuelistWarning = RougeShapes::Cylinder(GetCapsuleComponent(),TEXT("DuelistWarning"),{0,0,-85},{100,100,2},FLinearColor(1,.08f,.015f));
        DuelistLineWarning = RougeShapes::Box(GetCapsuleComponent(),TEXT("DuelistLineWarning"),{0,0,-85},{100,30,2},FLinearColor(1,.08f,.015f));
        DuelistWarning->SetAbsolute(true,true,true);
        DuelistLineWarning->SetAbsolute(true,true,true);
        DuelistWarning->SetVisibility(false); DuelistLineWarning->SetVisibility(false);
    }
    TickDuelistState(Dt);
    if (DuelistReload > 0)
    {
        DuelistReload -= Dt;
        if (DuelistReload <= 0 && DuelistGun < 0)
        {
            DuelistPistolAmmo = 12;
            bDuelistReloadBonus = true;
            if (DuelistArchetype == 2)
            {
                DuelistHeat = FMath::Max(0.f,DuelistHeat-GM->GetCore().Tuning.ThunderGroundVent1);
            }
            if (DuelistArchetype == 3)
                DuelistHeat = FMath::Max(0.f,DuelistHeat-GM->GetCore().Tuning.FoundryReloadCooling);
        }
        else if (DuelistReload <= 0 && DuelistGun >= 0)
        {
            const int32 Caps[] = {30,12,5};
            const int32 N = FMath::Min(Caps[DuelistGun]-DuelistAmmo[DuelistGun],DuelistReserve[DuelistGun]);
            DuelistAmmo[DuelistGun] += N; DuelistReserve[DuelistGun] -= N;
            bDuelistReloadBonus = true;
            if (DuelistArchetype == 3) DuelistHeat = FMath::Max(0.f,DuelistHeat-GM->GetCore().Tuning.FoundryReloadCooling);
        }
        return;
    }
    const FVector Here = GetActorLocation(), Target = Player->GetActorLocation();
    const float Dist = FVector::Dist2D(Here,Target);
    const FVector Aim = (Target-Here).GetSafeNormal2D();
    if (!Aim.IsNearlyZero()) SetActorRotation(Aim.Rotation());
    if (Windup > 0)
    {
        Windup -= Dt;
        if (Windup > 0) return;
        DuelistWarning->SetAbsolute(true,true,true);
        DuelistLineWarning->SetAbsolute(true,true,true);
        DuelistWarning->SetVisibility(false); DuelistLineWarning->SetVisibility(false);
        ResolveDuelistMove(Player);
        if (bHostileTurret)
            DuelistDecision = bHeavyHostileTurret ? 2.75f : (Summoner.IsValid() && Summoner->DuelistBuff > 0 ? .12f : .30f);
        else if (DuelistMove >= 0) DuelistDecision = FMath::Max(DuelistDecision,DuelistArchetype == 6 ? .15f : .45f);
        else if (DuelistArchetype == 6 && DuelistGun >= 0)
        {
            const auto& T = GM->GetCore().Tuning;
            const float Intervals[] = {T.WMAkFireInterval,T.WMAa12FireInterval,T.WMAwpFireInterval};
            DuelistDecision = FMath::Max(.02f,Intervals[DuelistGun]/(1.f+T.WMRapidBonusLv1)-.12f);
        }
        else DuelistDecision = .75f;
        return;
    }
    const bool Melee = DuelistArchetype == 3 || DuelistArchetype == 4;
    const float Preferred = Melee ? 190.f : 580.f;
    const bool Sight = Visible(GetWorld(),Here,Target);
    if (!bHostileTurret && (Dist > Preferred+70 || !Sight)) Chase(Player->GetNavAgentLocation(),Dt);
    else if (!bHostileTurret && !Melee && Dist < 330) Chase(Here+(Here-Target).GetSafeNormal2D()*250,Dt,true);
    else if (!bHostileTurret) StopChasing();
    if (DuelistDecision > 0 || !Sight) return;
    if (!bHostileTurret && DuelistPistolAmmo <= 0 && DuelistGun < 0)
    {
        DuelistReload = 1.3f;
        return;
    }
    DuelistMove = -1;
    if (!bHostileTurret)
    {
        // 已装备的枪有弹药时持续射击，弹尽后才考虑切换。
        const bool NeedSwitch = DuelistArchetype != 6 || DuelistGun < 0 || DuelistAmmo[DuelistGun] <= 0;
        for (int32 Offset=0; NeedSwitch && Offset<3; ++Offset)
        {
            const int32 I = (DuelistCursor+Offset)%3;
            if (CanUseDuelistMove(I,Dist))
            {
                DuelistMove = I; DuelistCursor = (I+1)%3;
                DuelistCooldowns[I] = Cooldowns[DuelistArchetype-1][I];
                if (DuelistArchetype == 1) DuelistCooldowns[I] *= .92f;
                break;
            }
        }
        if (DuelistMove < 0 && DuelistArchetype == 6 && DuelistGun >= 0 && DuelistAmmo[DuelistGun] <= 0)
        {
            if (DuelistReserve[DuelistGun] > 0) DuelistReload = 1.3f;
            else DuelistGun = -1;
            return;
        }
        if (DuelistMove < 0 && Dist > (Melee ? 240.f : 750.f)) return;
    }
    else if (Dist > 900) return;
    StopChasing();
    DuelistAim = Target;
    Windup = bHostileTurret ? .25f : (DuelistArchetype == 6 && DuelistMove < 0 ? .12f : .8f);
    const bool SelfArea = (DuelistArchetype == 2 && DuelistMove == 1)
        || (DuelistArchetype == 4 && DuelistMove == 2);
    const bool Line = (DuelistArchetype == 1 && DuelistMove == 1)
        || (DuelistArchetype == 4 && (DuelistMove == 0 || DuelistMove == 1))
        || (!bHostileTurret && DuelistMove < 0 && !Melee);
    const float Floor = Here.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+5;
    if (Line)
    {
        const float Length = DuelistArchetype == 4 ? (DuelistMove == 1 ? 450.f : 600.f) : FMath::Min(Dist,750.f);
        DuelistLineWarning->SetWorldLocationAndRotation(FVector(Here.X,Here.Y,Floor)+Aim*Length*.5f,Aim.Rotation());
        DuelistLineWarning->SetWorldScale3D(FVector(Length,80,2)/100.f);
        DuelistLineWarning->SetVisibility(true);
    }
    else
    {
        const float Radius = SelfArea ? (DuelistArchetype == 2 ? 350.f : 250.f) : (bHeavyHostileTurret ? 170.f : 110.f);
        const FVector Center = SelfArea ? Here : Target;
        DuelistWarning->SetWorldLocation(FVector(Center.X,Center.Y,Floor));
        DuelistWarning->SetWorldScale3D(FVector(Radius*2,Radius*2,2)/100.f);
        DuelistWarning->SetVisibility(true);
    }
}


// Each duelist owns its marks, ammunition, heat and cooldowns. No player skill state is modified.
void ARougeEnemy::DuelistBasicAttack(APawn* Player)
{
    auto* GM = GameMode.Get();
    if (!GM || !Player) return;
    const auto& T = GM->GetCore().Tuning;
    const float Dist = FVector::Dist2D(GetActorLocation(),Player->GetActorLocation());
    if (!Visible(GetWorld(),GetActorLocation(),Player->GetActorLocation())) return;
    const bool Melee = DuelistArchetype == 3 || DuelistArchetype == 4;
    if (Dist > (Melee ? 240.f : 750.f)) return;
    if (!Melee && FVector::Dist2D(Player->GetActorLocation(),DuelistAim) > 110.f) return;
    const bool Knife = (Melee || DuelistArchetype == 5) && Dist <= 220.f
        && (DuelistArchetype == 5 || ++DuelistBasicCount % 3 != 1 || DuelistPistolAmmo <= 0);
    const bool Gun = !Knife && DuelistGun < 0;
#if WITH_EDITOR
    if (bDuelistProbe && !Knife) ++DuelistProbeShots;
#endif
    if (Knife) PlayDuelistSkillFx(0,Player->GetActorLocation());
    else PlayDuelistShotFx(Player->GetActorLocation(),DuelistGun);
    if (Gun && DuelistGun < 0 && DuelistPistolAmmo > 0) { --DuelistPistolAmmo; ++DuelistPistolHits; }
    float Amount = Knife ? T.KnifeDamage : T.PistolDamage;
    if (DuelistArchetype == 1 && Gun) Amount *= 1.f + T.WeaponModPistolDamagePct;
    if (DuelistArchetype == 1 && bDuelistReloadBonus)
    {
        bDuelistReloadBonus = false;
        if (DuelistElement >= 0 && DuelistMarkTime > 0) DuelistMarkTime = 13.f;
    }
    if (DuelistArchetype == 2)
    {
        if (DuelistCharge >= T.ThunderChargeMax) Amount *= 1.f + T.ThunderPistolMarkedBonusPct;
        DuelistCharge = FMath::Min(T.ThunderChargeMax,DuelistCharge + 1 + T.ThunderPistolCharge);
        DuelistMarkTime = T.ThunderChargeDuration;
        bDuelistReloadBonus = false;
    }
    if (DuelistArchetype == 3)
    {
        if (Gun && DuelistPistolHits % 3 == 0) DuelistMarkTime = T.FoundryMarkDuration;
        if (Knife && DuelistMarkTime > 0)
        {
            Amount += T.FoundryBurstDamage * T.FoundryStarterBonus;
            DuelistMarkTime = 0;
        }
    }
    if (DuelistArchetype == 4)
    {
        if (Gun)
        {
            DuelistGap = FMath::Min(T.WindGapMaxStacks,DuelistGap+1);
            DuelistGapTime = T.WindGapDuration;
        }
        if (Knife)
        {
            Amount *= 1.f + T.WindBodyKnifePct1 + FMath::FloorToFloat(DuelistResource/10.f)*T.WindKnifeDamagePer10Pct;
            Amount += DuelistGap*T.WindGapDamagePerStack;
            DuelistResource = FMath::Min(T.WindMax,DuelistResource+T.WindOnKnifeHit+DuelistGap*T.WindGapWindPerStack);
            DuelistGap = 0; DuelistGapTime = 0;
            DuelistQuiet = 0;
        }
        if (Knife && ++DuelistKnifeHits % FMath::Max(1,T.WindComboEvery) == 0)
        {
            Amount *= 1.f + T.WindComboDamagePct;
            DuelistResource = FMath::Min(T.WindMax,DuelistResource+T.WindComboWind);
        }
    }
    if (DuelistArchetype == 5)
    {
        if (Dist <= 220.f) DuelistMarkTime = T.MachinistBeaconDuration;
        else if (DuelistTracer <= 0)
        {
            for (const auto& Turret : OwnedTurrets)
            {
                if (!Turret.IsValid() || Turret->bHeavyHostileTurret
                    || FVector::Dist2D(Turret->GetActorLocation(),Player->GetActorLocation()) > 900.f
                    || !Visible(GetWorld(),Turret->GetActorLocation(),Player->GetActorLocation())) continue;
                float Extra = T.MachinistTurretDamage * T.MachinistTracerDamageRatio;
                if (DuelistBuff > 0) Extra *= 1.f + T.MachinistCoreDamageBonusLv1;
                if (DuelistMarkTime > 0) Extra *= 1.f + T.MachinistBeaconBonus;
                if (FMath::FRand() < T.MachinistCritChanceLv1) Extra *= T.MachinistCritMultiplier;
                DuelistTracer = 3.f;
                DealDuelistDamage(FMath::RoundToInt(Extra));
                break;
            }
        }
    }
    if (DuelistArchetype == 6 && DuelistGun >= 0)
    {
        if (DuelistAmmo[DuelistGun] <= 0) return;
        --DuelistAmmo[DuelistGun];
        const float Ratios[] = {T.WMAkDamageRatio,T.WMAa12DamageRatio*6.f,T.WMAwpDamageRatio};
        Amount *= Ratios[DuelistGun];
        if (FMath::FRand() < T.WMCritChanceLv1) Amount *= T.WMCritMultiplier;
        // 双头弹独立消耗一发，爆炸弹头只影响主目标周围的其他敌对目标。
        if (DuelistAmmo[DuelistGun] > 0 && FMath::FRand() < T.WMTwinChanceLv1)
        {
            --DuelistAmmo[DuelistGun];
            float Extra = T.PistolDamage * Ratios[DuelistGun];
            if (FMath::FRand() < T.WMCritChanceLv1) Extra *= T.WMCritMultiplier;
            DealDuelistDamage(FMath::RoundToInt(Extra));
        }
    }
    DealDuelistDamage(FMath::Max(1,FMath::RoundToInt(Amount)));
    if (DuelistArchetype == 6 && DuelistGun >= 0)
        DealDuelistSplash(Player->GetActorLocation(),T.WMSplashRadiusLv1,FMath::RoundToInt(Amount*T.WMSplashRatioLv1));
}

void ARougeEnemy::ResolveDuelistMove(APawn* Player)
{
    auto* GM = GameMode.Get();
    if (!GM || !Player) return;
    const auto& T = GM->GetCore().Tuning;
    const FVector Here = GetActorLocation(), Target = Player->GetActorLocation();
    const FVector Delta = Target-Here;
    const float Dist = Delta.Size2D();
    const bool Sight = Visible(GetWorld(),Here,Target);
    if (bHostileTurret)
    {
        if (!Sight || Dist > 900 || FVector::Dist2D(Target,DuelistAim) > (bHeavyHostileTurret ? 170 : 95)) return;
        float Amount = bHeavyHostileTurret ? T.MachinistSupportDamage : T.MachinistTurretDamage;
        if (!bHeavyHostileTurret && Summoner.IsValid() && Summoner->DuelistBuff > 0)
            Amount *= 1.f + T.MachinistCoreDamageBonusLv1;
        if (bHeavyHostileTurret && ++DuelistHits % FMath::Max(1,T.MachinistOverfillShotsLv1) == 0)
            Amount *= 1.f + T.MachinistOverfillDamageBonusLv1;
        if (Summoner.IsValid() && Summoner->DuelistMarkTime > 0) Amount *= 1.f + T.MachinistBeaconBonus;
        if (FMath::FRand() < T.MachinistCritChanceLv1) Amount *= T.MachinistCritMultiplier;
        PlayDuelistShotFx(Target,bHeavyHostileTurret ? 2 : 0);
#if WITH_EDITOR
        if (!bDuelistProbe)
#endif
            if (bHeavyHostileTurret && GM->Feedback) GM->Feedback->MortarImpact(Target,170.f,1.f,false);
        DealDuelistDamage(FMath::RoundToInt(Amount));
        return;
    }
    if (DuelistMove < 0) { DuelistBasicAttack(Player); return; }
    const int32 Move = DuelistMove;
#if WITH_EDITOR
    if (bDuelistProbe) ++DuelistProbeCasts;
#endif
    if (DuelistArchetype == 6)
    {
        DuelistGun = Move;
        if (GM->Feedback) GM->Feedback->Sound(TEXT("Latch"),.9f);
        return;
    }
    if (DuelistArchetype != 5) PlayDuelistSkillFx(Move,DuelistAim);
    if (DuelistArchetype == 5)
    {
        if (Move == 2) { DuelistBuff = T.MachinistCoreDurationLv1; return; }
        if (!Sight || Dist > 750) return;
        OwnedTurrets.RemoveAll([](const TWeakObjectPtr<ARougeEnemy>& U){ return !U.IsValid() || U->GetHP() <= 0; });
        if (auto* Turret = GM->SpawnBossUnit(Here+GetActorForwardVector()*150.f,5,this,Move == 1))
        {
            OwnedTurrets.Add(Turret);
#if WITH_EDITOR
            if (!bDuelistProbe)
#endif
                if (GM->Feedback) GM->Feedback->SummonRift(Turret->GetActorLocation(),FLinearColor(3,1.6f,.12f),true);
        }
        else DuelistCooldowns[Move] = .8f;
        return;
    }
    if (!Sight) return;
    const FVector Aim = (DuelistAim-Here).GetSafeNormal2D();
    const float Dot = FVector::DotProduct(Aim,Delta.GetSafeNormal2D());
    const bool AtPoint = FVector::Dist2D(Target,DuelistAim) <= 110.f;
    const bool OnLine = Dot >= .985f && Dist <= 750.f;
    float Amount = 0;
    if (DuelistArchetype == 1)
    {
        if ((Move == 1 && !OnLine) || (Move != 1 && !AtPoint) || Dist > 750) return;
        const float Direct[] = {28.f,22.f,25.f};
        Amount = Direct[Move];
        if (DuelistMarkTime > 0)
        {
            Amount *= 1.10f; // 元素共鸣
            if (DuelistElement != Move)
            {
                const int32 Pair = DuelistElement+Move;
                if (Pair == 1) Amount += 20; // 火冰融爆
                if (Pair == 3) ApplyDuelistSlow(); // 冰雷减速
                DuelistMarkTime = 0;
            }
            else DuelistMarkTime = 13.f;
        }
        else { DuelistElement = Move; DuelistMarkTime = 13.f; }
        if (Move == 1) ApplyDuelistSlow();
        if (Move == 0) DealDuelistSplash(Target,200.f,14);
    }
    else if (DuelistArchetype == 2)
    {
        if (Move == 1 ? Dist > T.ThunderRingRadius : !AtPoint || Dist > T.ThunderStrikeRange) return;
        if (Move == 2 && DuelistCharge <= 0) return;
        const float Ratios[] = {T.ThunderStrikeDamagePct,T.ThunderRingDamagePct,T.ThunderStormDamagePct};
        Amount = T.PistolDamage * Ratios[Move];
        if (DuelistFuse <= 0)
            DuelistHeat += Move == 0 ? T.ThunderOverloadPerStrike : Move == 1 ? T.ThunderOverloadPerRing : T.ThunderOverloadPerStormBolt;
        if (DuelistCharge > 0)
        {
            Amount += T.PistolDamage * T.ThunderDetonatePerStackPct * DuelistCharge;
            if (DuelistFuse <= 0) DuelistHeat += T.ThunderOverloadPerDetonate;
            DuelistCharge = 0; DuelistMarkTime = 0;
        }
        else { DuelistCharge = 1; DuelistMarkTime = T.ThunderChargeDuration; }
        if (Move == 1) DealDuelistSplash(Here,T.ThunderRingRadius,FMath::RoundToInt(Amount));
        DuelistQuiet = 0;
        Amount *= 1.f + FMath::FloorToFloat(DuelistHeat/20.f)*T.ThunderOverloadBonusPer20Pct1;
        if (DuelistHeat >= 100)
        {
            if (!bDuelistFuseUsed)
            {
                bDuelistFuseUsed = true;
                DuelistHeat = T.ThunderRodDrop1; DuelistFuse = T.ThunderRodPause1;
            }
            else { DuelistHeat = 0; HP = FMath::Max(1,HP-FMath::RoundToInt(T.ThunderFatalSelfDamage)); DuelistDecision = T.ThunderFatalParalyzeTime; }
        }
    }
    else if (DuelistArchetype == 3)
    {
        if (Move == 0) { if (Dist <= 750 && OnLine) { DuelistMarkTime = T.FoundryMarkDuration; } return; }
        if (Move == 2) { DuelistHeat = FMath::Max(0.f,DuelistHeat-T.FoundryManualCooling); return; }
        if (DuelistMarkTime <= 0 || !AtPoint || Dist > 750) return;
        DuelistMarkTime = 0;
        Amount = T.FoundryBurstDamage + (DuelistFuse <= 0 ? T.FoundryFurnaceBonusDamage : 0.f);
        if (DuelistFuse <= 0) DuelistHeat += T.FoundryHeatPerBurst;
        DealDuelistSplash(Target,T.FoundryBurstRadius,FMath::RoundToInt(Amount));
        DuelistQuiet = 0;
        if (DuelistHeat >= 100)
        {
            if (!bDuelistFuseUsed) { bDuelistFuseUsed = true; DuelistHeat = 70; DuelistFuse = T.FoundryFuseSuppression; }
            else { DuelistHeat = 0; HP = FMath::Max(1,HP-20); DuelistFuse = T.FoundryFuseSuppression; }
        }
    }
    else if (DuelistArchetype == 4)
    {
        if (Move == 0)
        {
            if (!OnLine || Dist > T.WindSlashLength) return;
            Amount = T.KnifeDamage*T.WindSlashDamagePct;
            DuelistResource = FMath::Min(T.WindMax,DuelistResource+T.WindSlashWindPerHit);
        }
        else if (Move == 1)
        {
            const FVector Dir = (DuelistAim-Here).GetSafeNormal2D();
            FHitResult Hit;
            AddActorWorldOffset(Dir*FMath::Min(Dist,T.WindStepDistance),true,&Hit);
            if (FVector::Dist2D(GetActorLocation(),Target) > 110) return;
            Amount = T.KnifeDamage*T.WindStepDamagePct;
            DuelistResource = FMath::Min(T.WindMax,DuelistResource+T.WindStepWindPerEnemy);
        }
        else
        {
            if (Dist > T.WindTempestRadius) return;
            Amount = T.KnifeDamage*T.WindTempestDamagePct*(1.f+FMath::FloorToFloat(DuelistResource/10.f)*T.WindTempestBonusPer10Pct);
            DuelistResource = 0;
            DealDuelistSplash(Here,T.WindTempestRadius,FMath::RoundToInt(Amount));
        }
        DuelistQuiet = 0;
    }
    if (Amount > 0) DealDuelistDamage(FMath::RoundToInt(Amount));
}


void ARougeEnemy::DealDuelistDamage(int32 Amount)
{
    if (Amount <= 0 || !GameMode.IsValid()) return;
#if WITH_EDITOR
    if (bDuelistProbe) { DuelistProbeDamage += Amount; return; }
#endif
    GameMode->DamagePlayer(Amount);
}

void ARougeEnemy::ApplyDuelistSlow()
{
#if WITH_EDITOR
    if (bDuelistProbe) { ++DuelistProbeSlows; return; }
#endif
    if (GameMode.IsValid()) GameMode->ApplySupportDebuff(this,1);
}

#if WITH_EDITOR
int32 ARougeEnemy::RunDuelistSkillProbe(APawn* Player)
{
    if (!Player || !GameMode.IsValid() || !IsDuelist()) return 0;
    bDuelistProbe = true;
    DuelistAim = Player->GetActorLocation();
    SetActorRotation((DuelistAim-GetActorLocation()).GetSafeNormal2D().Rotation());
    int32 Passed = 0;
    auto CastMove = [&](int32 Move)
    {
        DuelistMove = Move;
        DuelistProbeDamage = 0;
        ResolveDuelistMove(Player);
    };
    if (DuelistArchetype == 1)
    {
        CastMove(0); if (DuelistProbeDamage > 0 && DuelistMarkTime > 0) ++Passed;
        CastMove(1); if (DuelistProbeDamage > 22 && DuelistProbeSlows > 0) ++Passed;
        CastMove(2); if (DuelistProbeDamage > 0) ++Passed;
    }
    if (DuelistArchetype == 2)
    {
        CastMove(0); if (DuelistProbeDamage > 0 && DuelistCharge > 0) ++Passed;
        CastMove(1); if (DuelistProbeDamage > 23 && DuelistCharge == 0) ++Passed;
        DuelistCharge = 1; DuelistMarkTime = 6;
        CastMove(2); if (DuelistProbeDamage > 22 && DuelistHeat > 0) ++Passed;
    }
    if (DuelistArchetype == 3)
    {
        CastMove(0); if (DuelistMarkTime > 0) ++Passed;
        CastMove(1); if (DuelistProbeDamage > 26 && DuelistHeat > 0) ++Passed;
        CastMove(2); if (DuelistHeat == 0) ++Passed;
    }
    if (DuelistArchetype == 4)
    {
        CastMove(0); if (DuelistProbeDamage > 0 && DuelistResource > 0) ++Passed;
        CastMove(1); if (DuelistResource >= 8) ++Passed;
        CastMove(2); if (DuelistProbeDamage > 0 && DuelistResource == 0) ++Passed;
    }
    if (DuelistArchetype == 5)
    {
        CastMove(0); if (OwnedTurrets.Num() >= 1) ++Passed;
        CastMove(1); if (OwnedTurrets.Num() >= 2) ++Passed;
        CastMove(2); if (DuelistBuff > 0) ++Passed;
        for (const auto& U : OwnedTurrets) if (U.IsValid()) GameMode->DespawnBossUnit(U.Get());
        OwnedTurrets.Reset();
    }
    if (DuelistArchetype == 6)
    {
        for (int32 I=0; I<3; ++I)
        {
            CastMove(I);
            DuelistMove = -1;
            DuelistProbeDamage = 0;
            const int32 Before = DuelistAmmo[I];
            DuelistBasicAttack(Player);
            if (DuelistGun == I && DuelistAmmo[I] < Before && DuelistProbeDamage > 0) ++Passed;
        }
    }
    bDuelistProbe = false;
    return Passed;
}
#endif

void ARougeEnemy::DealDuelistSplash(const FVector& Center, float Radius, int32 Amount)
{
    auto* GM = GameMode.Get();
    if (!GM || Amount <= 0) return;
#if WITH_EDITOR
    if (bDuelistProbe) return;
#endif
    TArray<TWeakObjectPtr<ARougeTurret>> Targets;
    for (const auto& T : GM->GetMachinistTurrets()) if (IsValid(T.Get())) Targets.Add(T.Get());
    for (const auto& T : GM->GetMachinistSupportTurrets()) if (IsValid(T.Get())) Targets.Add(T.Get());
    for (const auto& T : Targets)
    {
        if (!T.IsValid() || FVector::Dist2D(T->GetActorLocation(),Center) > Radius
            || !Visible(GetWorld(),Center,T->GetActorLocation())) continue;
        GM->DamageMachinistTurret(T.Get(),Amount);
    }
}

#if WITH_EDITOR
int32 ARougeEnemy::RunDuelistPassiveProbe(APawn* Player)
{
    if (!Player || !GameMode.IsValid() || !IsDuelist()) return 0;
    bDuelistProbe = true;
    DuelistAim = Player->GetActorLocation();
    DuelistMove = -1;
    DuelistProbeDamage = 0;
    int32 Passed = 0;
    if (DuelistArchetype == 1)
    {
        DuelistElement = 0; DuelistMarkTime = 3; bDuelistReloadBonus = true;
        DuelistBasicAttack(Player);
        if (DuelistMarkTime >= 13 && !bDuelistReloadBonus && DuelistProbeDamage >= 27) ++Passed;
    }
    if (DuelistArchetype == 2)
    {
        DuelistBasicAttack(Player);
        if (DuelistCharge >= 2) ++Passed;
        DuelistProbeDamage = 0;
        OnDuelistDamaged();
        if (DuelistCharge == 0 && DuelistGuard > 0 && DuelistProbeDamage > 0) ++Passed;
    }
    if (DuelistArchetype == 3)
    {
        DuelistBasicCount = 0; DuelistPistolHits = 2; DuelistPistolAmmo = 12;
        DuelistBasicAttack(Player);
        if (DuelistMarkTime > 0) ++Passed;
        DuelistBasicAttack(Player);
        if (DuelistMarkTime == 0) ++Passed;
    }
    if (DuelistArchetype == 4)
    {
        if (GetDuelistIncomingScale() < 1.f) ++Passed;
        DuelistBasicCount = 0; DuelistKnifeHits = 2; DuelistResource = 0;
        DuelistBasicAttack(Player);
        const bool Gap = DuelistGap > 0;
        DuelistBasicAttack(Player);
        if (Gap && DuelistGap == 0 && DuelistResource > 0) ++Passed;
    }
    if (DuelistArchetype == 5)
    {
        DuelistBasicAttack(Player);
        if (DuelistMarkTime > 0) ++Passed;
        DuelistMove = 2; ResolveDuelistMove(Player);
        if (DuelistBuff > 0) ++Passed;
    }
    if (DuelistArchetype == 6)
    {
        DuelistGun = 0; DuelistAmmo[0] = 1; DuelistReserve[0] = 2;
        DuelistBasicAttack(Player);
        if (DuelistAmmo[0] == 0) ++Passed;
        DuelistReload = .01f;
        TickDuelist(.02f,Player);
        if (DuelistAmmo[0] > 0 && bDuelistReloadBonus) ++Passed;
    }
    bDuelistProbe = false;
    return Passed;
}
#endif

FVector ARougeEnemy::GetDuelistLabelAnchor() const
{
    return GetActorLocation() + FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+30.f);
}

void ARougeEnemy::PlayDuelistShotFx(const FVector& Target, int32 Gun)
{
#if WITH_EDITOR
    if (bDuelistProbe) return;
#endif
    auto* GM = GameMode.Get();
    if (!GM || !GM->Feedback) return;
    const FVector Start = GetActorLocation() + GetActorForwardVector()*58.f
        + GetActorRightVector()*26.f + FVector(0,0,24);
    const FVector End = Target + FVector(0,0,20);
    const FLinearColor Color = Gun == 2 ? FLinearColor(3,1,4) : Gun == 1 ? FLinearColor(4,1.8f,.3f) : FLinearColor(4,2.6f,.6f);
    GM->Feedback->CombatTrace(Start,End,Color,Gun == 2 ? 9.f : 5.f);
    GM->Feedback->Sound(TEXT("Shot"),Gun == 2 ? .72f : 1.f);
}

void ARougeEnemy::PlayDuelistSkillFx(int32 Move, const FVector& Target)
{
#if WITH_EDITOR
    if (bDuelistProbe) return;
#endif
    auto* GM = GameMode.Get();
    if (!GM || !GM->Feedback) return;
    const FVector Here = GetActorLocation();
    const FVector Start = Here + GetActorForwardVector()*42.f + FVector(0,0,32);
    const FVector End = Target + FVector(0,0,20);
    auto* Fx = GM->Feedback.Get();
    if (DuelistArchetype == 1)
    {
        GM->PlayTriEffect(FMath::Clamp(Move,0,2),Start,End,1.15f);
        Fx->ElementMarker(End+FVector(0,0,40),Move);
    }
    else if (DuelistArchetype == 2)
    {
        if (Move == 1) Fx->ThunderRing(Here-FVector(0,0,70),350.f);
        else if (Move == 2) Fx->ThunderArc(Start,End,false);
        else Fx->ThunderBolt(End);
    }
    else if (DuelistArchetype == 3)
    {
        if (Move == 1) Fx->HeatBurst(Target,150.f);
        else if (Move == 2) Fx->HeatMarker(Start);
        else Fx->BeaconMarker(End+FVector(0,0,35));
    }
    else if (DuelistArchetype == 4)
    {
        if (Move == 2) Fx->WindTempest(Here,250.f,false);
        else Fx->WindSlash(Here,GetActorForwardVector(),Move == 1 ? 450.f : 600.f,95.f);
    }
}

#if WITH_EDITOR
// 固定玩家位置，逐帧运行实际决策和前摇。伤害记录到测试计数器。
FString ARougeEnemy::RunDuelistDecisionProbe(APawn* Player)
{
    if (!Player || !GameMode.IsValid()) return TEXT("测试对象无效");
    bDuelistProbe = true;
    DuelistProbeDamage = DuelistProbeCasts = DuelistProbeShots = 0;
    for (int32 I=0; I<1500; ++I) TickDuelist(.02f,Player);
    int32 Turrets = 0, TurretDamage = 0;
    for (const auto& U : OwnedTurrets)
        if (U.IsValid())
        {
            ++Turrets;
            U->bDuelistProbe = true;
            U->DuelistProbeDamage = 0;
            for (int32 I=0; I<300; ++I) U->TickDuelist(.02f,Player);
            TurretDamage += U->DuelistProbeDamage;
            GameMode->DespawnBossUnit(U.Get());
        }
    OwnedTurrets.Reset();
    const FString Result = FString::Printf(TEXT("流派=%d 决策施放=%d 射击=%d 伤害=%d 炮台=%d 炮台伤害=%d"),
        DuelistArchetype,DuelistProbeCasts,DuelistProbeShots,DuelistProbeDamage,Turrets,TurretDamage);
    bDuelistProbe = false;
    return Result;
}
#endif
