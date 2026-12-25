#include "RougeGameMode.h"
#include "RougeEnemy.h"
#include "GreyboxBlock.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

void ARougeGameMode::RougeBench(int32 Archetype, int32 TargetCount, float Seconds, int32 Gun, int32 Budget)
{
#if WITH_EDITOR
    if (bTowerRun || Archetype < 1 || Archetype > 6 || TargetCount < 1 || TargetCount > 4 || BenchRemaining > 0.f)
    {
        LogLine(TEXT("测试请在灰盒测试楼层的新一局运行，流派 1-6，目标 1-4。"));
        return;
    }
    RougeFloor(1);
    if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    Run.Library.Reset();
    const FName Arch(*FString::Printf(TEXT("ARCH_%02d"), Archetype));
    Run.StarterArchetype = Arch;
    int32 Left = Budget > 0 ? Budget : MAX_int32;
    TArray<FName> Granted;
    // 先放启动技能，再放其他主动技能，最后放被动技能。
    for (int32 Pass = 0; Pass < 3; ++Pass)
    {
        TArray<FName> Keys;
        Core.Skills.GetKeys(Keys);
        Keys.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
        for (FName Id : Keys)
        {
            const FSkillRow& Row = Core.Skills[Id];
            if (Row.ArchetypeId != Arch) continue;
            const int32 SkillPass = Row.IsStarter ? 0 : Row.SkillType == ESkillType::Active ? 1 : 2;
            if (SkillPass != Pass || Left <= 0) continue;
            const int32 Level = Budget > 0 ? 1 : Row.MaxLevel;
            RougeAddSkill(Id.ToString(), Level);
            Granted.Add(Id);
            Left -= Level;
        }
    }
    while (Left > 0 && Budget > 0)
    {
        bool bUpgraded = false;
        for (FName Id : Granted)
        {
            const int32 Level = Run.GetSkillLevel(Id);
            if (Level < Core.Skills[Id].MaxLevel && Left > 0)
            {
                RougeAddSkill(Id.ToString(), Level + 1);
                --Left;
                bUpgraded = true;
            }
        }
        if (!bUpgraded) break;
    }
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye, View);
    const FVector Forward = FRotator(0, View.Yaw, 0).Vector();
    const FVector Right = FRotator(0, View.Yaw + 90.f, 0).Vector();
    BenchTargets.Reset();
    for (int32 I = 0; I < TargetCount; ++I)
    {
        const FVector Pos = Pawn->GetActorLocation() + Forward * 170.f + Right * ((I - (TargetCount - 1) * .5f) * 85.f);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ARougeEnemy* Enemy = GetWorld()->SpawnActor<ARougeEnemy>(Pos, FRotator::ZeroRotator, Params);
        if (!Enemy) continue;
        Enemy->InitArchetype(this, ERougeEnemyKind::Melee, 0);
        Enemy->SetTestHealth(1000000);
        Enemy->SetActorTickEnabled(false);
        Enemy->GetCharacterMovement()->DisableMovement();
        ActiveEnemies.Add(Enemy);
        BenchTargets.Add(Enemy);
    }
    if (BenchTargets.Num() != TargetCount) { ClearAllEnemies(); return; }
    BenchOrigin = Pawn->GetActorLocation();
    BenchGun = FMath::Clamp(Gun, 1, 3);
    if (Archetype == 4) RougeWeapon(2);
    if (Archetype == 6) RougeWMGun(BenchGun);
    BenchArchetype = Archetype;
    BenchDuration = FMath::Clamp(Seconds, 5.f, 120.f);
    BenchRemaining = BenchDuration;
    BenchPulse = 0.f;
    LogLine(FString::Printf(TEXT("BENCH START arch=%d targets=%d seconds=%.1f"), Archetype, TargetCount, BenchDuration));
#endif
}

#if WITH_EDITOR
void ARougeGameMode::TickCombatBenchmark(float DeltaSeconds)
{
    if (BenchRemaining <= 0.f) return;
    if (Overlay != ERougeOverlay::None || Phase != ERougePhase::Combat) return;
    BenchRemaining -= DeltaSeconds;
    if (BenchRemaining <= 0.f)
    {
        int32 Damage = 0;
        for (auto Target : BenchTargets) if (Target.IsValid()) Damage += 1000000 - Target->GetHP();
        LogLine(FString::Printf(TEXT("BENCH RESULT arch=%d targets=%d seconds=%.1f damage=%d dps=%.2f gun=%d"),
            BenchArchetype, BenchTargets.Num(), BenchDuration, Damage, Damage / BenchDuration, BenchGun));
        BenchTargets.Reset();
        return;
    }
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !BenchTargets.Num() || !BenchTargets[0].IsValid()) return;
    if (BenchArchetype == 4 && !bWindDashing && PC->GetPawn()
        && FVector::Dist2D(PC->GetPawn()->GetActorLocation(), BenchOrigin) > 35.f)
        PC->GetPawn()->SetActorLocation(BenchOrigin, false, nullptr, ETeleportType::TeleportPhysics);
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye, View);
    const FVector Aim = (BenchTargets[0]->GetActorLocation() - Eye).GetSafeNormal();
    PC->SetControlRotation(Aim.Rotation());
    // 每帧保持开火输入，由正式武器动作计时控制射速。
    UpdateWeapon(0.f, Eye, Aim, EWeaponTarget::None, false, true);
    BenchPulse -= DeltaSeconds;
    if (BenchPulse > 0.f) return;
    BenchPulse = .15f;
    // 武器大师保持选定枪械，避免自动测试不停切枪。
    if (BenchArchetype != 6)
        for (int32 Slot = 0; Slot < 3; ++Slot) DispatchSkillInput(Slot, Eye, Aim);
}
#endif


void ARougeGameMode::RougeSupportProbe()
{
#if WITH_EDITOR
    if (bTowerRun) return;
    RougeFloor(3);
    if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Pawn) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    const FVector Origin = Pawn->GetActorLocation();
    FVector Position = Origin + FVector(300,0,0);
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(Pawn);
    for (int32 I = 0; I < 8; ++I)
    {
        const float Angle = I * PI / 4.f;
        const FVector Candidate = Origin + FVector(FMath::Cos(Angle),FMath::Sin(Angle),0) * 400.f;
        if (!GetWorld()->LineTraceTestByObjectType(Origin, Candidate, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
        {
            Position = Candidate;
            break;
        }
    }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ARougeEnemy* Support = GetWorld()->SpawnActor<ARougeEnemy>(Position, FRotator::ZeroRotator, Params);
    ARougeEnemy* Ally = GetWorld()->SpawnActor<ARougeEnemy>(Position + FVector(0,100,0), FRotator::ZeroRotator, Params);
    if (Support)
    {
        Support->InitArchetype(this, ERougeEnemyKind::Support, 2);
        Support->GetCharacterMovement()->DisableMovement();
        ActiveEnemies.Add(Support);
    }
    if (Ally)
    {
        Ally->InitArchetype(this, ERougeEnemyKind::Melee, 2);
        Ally->SetTestHealth(100);
        Ally->ApplyHit(30, FVector::ZeroVector);
        Ally->SetActorTickEnabled(false);
        Ally->GetCharacterMovement()->DisableMovement();
        ActiveEnemies.Add(Ally);
    }
    LogLine(TEXT("支援技能测试已启动"));
#endif
}

void ARougeGameMode::RougeArcherProbe()
{
#if WITH_EDITOR
    if (bTowerRun) return;
    RougeFloor(1);
    if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Pawn) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    const FVector Origin = Pawn->GetActorLocation();
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(Pawn);
    for (int32 I = 0; I < 8; ++I)
    {
        const float Angle = I * PI / 4.f;
        const FVector Position = Origin + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * 400.f;
        if (GetWorld()->OverlapAnyTestByObjectType(Position, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(40,90))) continue;
        if (GetWorld()->LineTraceTestByObjectType(Origin, Position, FCollisionObjectQueryParams(ECC_WorldStatic), Query)) continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (ARougeEnemy* Archer = GetWorld()->SpawnActor<ARougeEnemy>(Position, FRotator::ZeroRotator, Params))
        {
            Archer->InitArchetype(this, ERougeEnemyKind::Archer, 0);
            Archer->GetCharacterMovement()->DisableMovement();
            ActiveEnemies.Add(Archer);
            LogLine(TEXT("弓手命中测试已启动"));
        }
        return;
    }
    LogLine(TEXT("弓手命中测试未找到无遮挡位置"));
#endif
}

void ARougeGameMode::RougeBossProbe()
{
#if WITH_EDITOR
    if (bTowerRun) return;
    RougeFloor(5);
    if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Boss = GetWorld()->SpawnActor<ARougeEnemy>(Player->GetActorLocation()+FVector(450,0,0), FRotator::ZeroRotator, Params);
    if (!Boss) { LogLine(TEXT("Boss 测试生成失败")); return; }
    Boss->InitBoss(this);
    ActiveEnemies.Add(Boss);
    const int32 Max = Boss->GetMaxHP();
    Boss->ApplyHit(Max*3,FVector::ForwardVector);
    const bool Stage2 = Boss->GetBossStage() == 2;
    Boss->ApplyHit(Max*3,FVector::ForwardVector);
    const bool Stage3 = Boss->GetBossStage() == 3 && !Boss->IsCoreUnlocked();
    Boss->TickBossForTest(Player, 2.5f);
    TSet<int32> Types;
    TArray<TWeakObjectPtr<ARougeEnemy>> Units;
    for (const auto& UnitPtr : ActiveEnemies)
    {
        ARougeEnemy* Unit = UnitPtr.Get();
        if (IsValid(Unit) && Unit->IsDuelist())
        {
            Types.Add(Unit->GetDuelistArchetypeForTest());
            Units.Add(Unit);
        }
    }
    const int32 Before = Boss->GetHP();
    Boss->ApplyHit(Max*3,FVector::ForwardVector);
    const bool Protected = Before == Boss->GetHP();
    bool TurretHostile = false;
    for (auto& Unit : Units)
    {
        if (!Unit.IsValid()) continue;
        if (Unit->GetDuelistArchetypeForTest() == 5)
        {
            if (auto* Turret = SpawnBossUnit(Unit->GetActorLocation()+FVector(150,0,0),5,Unit.Get()))
            {
                TurretHostile = Turret->IsHostileTurretForTest();
                Unit->ApplyHit(Max*3,FVector::ForwardVector);
                Turret->Tick(.02f);
            }
        }
        if (Unit.IsValid()) Unit->ApplyHit(Max*3,FVector::ForwardVector);
    }
    if (!TurretHostile)
    {
        if (auto* Mechanic = SpawnBossUnit(Player->GetActorLocation()+FVector(-350,0,0),5))
        {
            if (auto* Turret = SpawnBossUnit(Mechanic->GetActorLocation()+FVector(150,0,0),5,Mechanic))
            {
                TurretHostile = Turret->IsHostileTurretForTest();
                TWeakObjectPtr<ARougeEnemy> WeakTurret = Turret;
                Mechanic->ApplyHit(100000,FVector::ForwardVector);
                Turret->TickDuelistForTest(Player);
                TurretHostile = TurretHostile && !WeakTurret.IsValid();
            }
            else DespawnBossUnit(Mechanic);
        }
    }
    Boss->TickBossForTest(Player);
    const bool Unlocked = Boss->IsCoreUnlocked();
    LogLine(FString::Printf(TEXT("Boss测试 阶段2=%d 阶段3=%d 不同流派=%d 核心保护=%d 解锁=%d 敌方炮台=%d"),
        Stage2, Stage3, Types.Num(), Protected, Unlocked, TurretHostile));
    ClearAllEnemies();
#endif
}

void ARougeGameMode::RougeBossSkillsProbe()
{
#if WITH_EDITOR
    if (bTowerRun) return;
    RougeFloor(5);
    if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    int32 Total = 0;
    for (int32 Type=1; Type<=6; ++Type)
    {
        auto* Unit = SpawnBossUnit(Player->GetActorLocation()+FVector(170,0,0),Type);
        if (!Unit) { LogLine(FString::Printf(TEXT("流派测试生成失败 %d"),Type)); continue; }
        const int32 Passed = Unit->RunDuelistSkillProbe(Player);
        const int32 Passives = Unit->RunDuelistPassiveProbe(Player);
        Total += Passed;
        LogLine(FString::Printf(TEXT("流派技能测试 %d 主动 %d/3 被动 %d"),Type,Passed,Passives));
        DespawnBossUnit(Unit);
    }
    LogLine(FString::Printf(TEXT("Boss流派技能测试合计 %d/18"),Total));
    ClearAllEnemies();
#endif
}

void ARougeGameMode::RougeBossTowerReview()
{
#if WITH_EDITOR
    if (!bTowerRun || bDeparting || Overlay != ERougeOverlay::None || !FloorAnchors.Cab.IsValid()) return;
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) return;
    FString Error;
    if (!Run.JumpToFloorIndex(3,&Error)) return;
    ClearAllEnemies();
    const FVector Cab = FloorAnchors.Cab->GetActorLocation();
    Player->TeleportTo(Cab + FVector(0,0,Player->GetSimpleCollisionHalfHeight()+4),Player->GetActorRotation(),false,true);
    Phase = ERougePhase::ShopUnlocked;
    bDeparting = true;
    BeginLiftTravel();
#endif
}

void ARougeGameMode::RougeBossEnterArena()
{
#if WITH_EDITOR
    if (!bTowerRun || Run.FloorIndex != 4 || Phase != ERougePhase::LiftArrival || !FloorAnchors.Cab.IsValid()) return;
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) return;
    const auto* Cab = FloorAnchors.Cab.Get();
    const FVector Position = Cab->GetActorLocation() + Cab->GetActorForwardVector()*(Cab->BlockSize.X*.5f+180.f)
        + FVector(0,0,Player->GetSimpleCollisionHalfHeight()+4);
    Player->TeleportTo(Position,Cab->GetActorRotation(),false,true);
    bLeavingCab = bOpenLift = false;
    StartWave(1);
#endif
}

void ARougeGameMode::RougeBossVisualPreview(int32 Attack, int32 FirstType)
{
#if WITH_EDITOR
    if (Overlay != ERougeOverlay::None) return;
    if (bTowerRun && Run.FloorIndex != 4) return;
    if (!bTowerRun && Run.FloorIndex != 4) { RougeFloor(5); }
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    APawn* Player = PC ? PC->GetPawn() : nullptr;
    if (!Player || Phase != ERougePhase::Combat) return;
    ClearAllEnemies();
    WaveEnemiesSpawned = WaveEnemiesToSpawn = 0;
    FVector Eye; FRotator Rot; PC->GetPlayerViewPoint(Eye,Rot);
    const FVector Forward = Rot.Vector().GetSafeNormal2D(), Right = FVector::CrossProduct(FVector::UpVector,Forward);
    const FVector Base = Player->GetActorLocation();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Boss = GetWorld()->SpawnActor<ARougeEnemy>(Base+Forward*650,(-Forward).Rotation(),Params);
    if (Boss)
    {
        Boss->InitBoss(this); ActiveEnemies.Add(Boss);
        Boss->PreviewBossTelegraphForTest(Player,Attack);
    }
    const float Sides[] = {-230.f,230.f,0.f};
    for (int32 I=0; I<3; ++I)
    {
        const FVector Pos = Base+Forward*(I == 2 ? 420.f : 390.f)+Right*Sides[I];
        auto* Unit = GetWorld()->SpawnActor<ARougeEnemy>(Pos,(-Forward).Rotation(),Params);
        if (!Unit) continue;
        Unit->InitDuelist(this, ((FMath::Clamp(FirstType,1,6)-1+I)%6)+1);
        Unit->GetCharacterMovement()->DisableMovement();
        Unit->SetActorTickEnabled(false);
        ActiveEnemies.Add(Unit);
    }
    LogLine(TEXT("Boss 视觉预览已生成，测试对象已暂停动作"));
#endif
}

void ARougeGameMode::RougeBossDecisionProbe()
{
#if WITH_EDITOR
    if (bTowerRun) return;
    RougeFloor(5);
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player || Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
    ClearAllEnemies();
    WaveEnemiesToSpawn = WaveEnemiesSpawned = 0;
    for (int32 Type=1; Type<=6; ++Type)
    {
        auto* Unit = SpawnBossUnit(Player->GetActorLocation()+FVector(190,0,0),Type);
        if (!Unit) { LogLine(FString::Printf(TEXT("决策测试生成失败 %d"),Type)); continue; }
        LogLine(Unit->RunDuelistDecisionProbe(Player));
        DespawnBossUnit(Unit);
    }
    ClearAllEnemies();
#endif
}

void ARougeGameMode::RougeBossSummonPreview()
{
#if WITH_EDITOR
    if (Overlay != ERougeOverlay::None || Phase != ERougePhase::Combat) return;
    APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) return;
    ARougeEnemy* Boss = nullptr;
    for (const auto& U : ActiveEnemies) if (IsValid(U.Get()) && U->IsBoss()) { Boss = U.Get(); break; }
    if (!Boss) return;
    if (Boss->GetBossStage() == 1) Boss->ApplyHit(Boss->GetMaxHP()*3,FVector::ForwardVector);
    if (Boss->GetBossStage() == 2) Boss->ApplyHit(Boss->GetMaxHP()*3,FVector::ForwardVector);
#endif
}
