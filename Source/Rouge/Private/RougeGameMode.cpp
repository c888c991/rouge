#include "RougeGameMode.h"

#include "RougeEnemy.h"
#include "NavigationSystem.h"
#include "RougeCombat.h"
#include "RougeFeedback.h"
#include "RougeShapes.h"
#include "RougeUIWidget.h"
#include "GreyboxBlock.h"
#include "GreyboxCharacter.h"

#include "Engine/World.h"
#include "Engine/LevelStreaming.h"
#include "Engine/TextRenderActor.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

ARougeGameMode::ARougeGameMode()
{
	DefaultPawnClass = AGreyboxCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void ARougeGameMode::BeginPlay()
{
	Super::BeginPlay();

	Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid)
	{
		for (const FString& Err : Core.LoadErrors)
		{
			UE_LOG(LogTemp, Error, TEXT("[Rouge] 配置加载失败：%s"), *Err);
		}
	}

	const int32 Seed = static_cast<int32>(FPlatformTime::Cycles64() & 0x7fffffffULL);
	Run.Init(&Core, Seed);
	TArray<FString> ModuleClasses;
	if (GConfig) GConfig->GetArray(TEXT("RougeSkillModules"), TEXT("Classes"), ModuleClasses, GGameIni);
	for (const FString& ClassPath : ModuleClasses)
	{
		UClass* ModuleClass = LoadClass<AActor>(nullptr, *ClassPath);
		if (!ModuleClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[Rouge] 无法加载技能模块 %s"), *ClassPath);
			continue;
		}
		if (AActor* Module = GetWorld()->SpawnActor<AActor>(ModuleClass)) SkillModules.Add(Module);
	}
	Ammo = Core.Tuning.MagazineSize;
	Feedback = GetWorld()->SpawnActor<ARougeFeedback>();
	Feedback->Initialize(Core.Tuning);
	bTowerRun = UGameplayStatics::GetCurrentLevelName(this, true) == TEXT("L_M6_Tower");
	if (bTowerRun)
	{
		ActiveFloor = FindFloorStream(0);
		if (ULevelStreaming* FirstFloor = ActiveFloor.Get())
		{
			FirstFloor->SetShouldBeLoaded(true);
			FirstFloor->SetShouldBeVisible(true);
			if (!FirstFloor->IsLevelVisible()) GetWorld()->FlushLevelStreaming();
			ResolveLevelAnchors(FirstFloor->GetLoadedLevel());
		}
		UpdateLiftDisplay(1, false);
	}
	else ResolveLevelAnchors();
	Run.bRevivesEnabled = HasLift();
	Run.RevivesRemaining = Run.bRevivesEnabled ? FRougeRun::MaxRevives : 0;

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		UIWidget = CreateWidget<URougeUIWidget>(PC, URougeUIWidget::StaticClass());
		if (UIWidget)
		{
			// 允许界面持有输入焦点，否则弹窗时焦点会留在编辑器/视口，鼠标点不到按钮
			UIWidget->SetIsFocusable(true);
			UIWidget->InitForGameMode(this);
			UIWidget->AddToViewport(10);
		}
	}

	Phase = ERougePhase::NotStarted;
	SetOverlay(ERougeOverlay::StarterChooser);

	if (!Core.bValid)
	{
		SetHint(TEXT("配置表加载失败：请查看 Output Log（需要 /Game/Data 下的 8 张表）"), 0.f);
		RefreshUI();
	}
}

void ARougeGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopLiftMotor();
	ClearLiftFaultFx();
	if (LiftRoof.IsValid()) LiftRoof->Destroy();
	if (LiftDisplay.IsValid()) LiftDisplay->Destroy();
	if (UIWidget)
	{
		UIWidget->RemoveFromParent();
		UIWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool ARougeGameMode::FFloorAnchors::IsComplete(bool bRequireShop) const
{
	return Cab.IsValid() && Call.IsValid() && Doors[0].IsValid() && Doors[1].IsValid()
		&& (!bRequireShop || bFoundShop) && bFoundSpawn[0] && bFoundSpawn[1] && bFoundSpawn[2];
}

ARougeGameMode::FFloorAnchors ARougeGameMode::ReadFloorAnchors(ULevel* Scope, FName GroupTag) const
{
	FFloorAnchors Result;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A || (Scope && A->GetLevel() != Scope) || (GroupTag != NAME_None && !A->ActorHasTag(GroupTag))) continue;
		const FName SpawnTags[] = { TEXT("RougeSpawn_A"), TEXT("RougeSpawn_B"), TEXT("RougeSpawn_C") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (A->ActorHasTag(SpawnTags[Index]))
			{
				Result.SpawnPoints[Index] = A->GetActorLocation();
				Result.bFoundSpawn[Index] = true;
			}
		}
		const bool bEscapeGroup = GroupTag == FName(TEXT("RougeEscape"));
		if (A->ActorHasTag(TEXT("RougeLift_Cab")) || (bEscapeGroup && A->ActorHasTag(TEXT("RougeEscape_Cab")))) Result.Cab = Cast<AGreyboxBlock>(A);
		else if (A->ActorHasTag(TEXT("RougeLift_Call")) || (bEscapeGroup && A->ActorHasTag(TEXT("RougeEscape_Call")))) Result.Call = Cast<AGreyboxBlock>(A);
		else if (A->ActorHasTag(TEXT("RougeLift_Left")) || A->ActorHasTag(TEXT("RougeLift_Right"))
			|| (bEscapeGroup && (A->ActorHasTag(TEXT("RougeEscape_Left")) || A->ActorHasTag(TEXT("RougeEscape_Right")))))
		{
			const int32 Door = A->ActorHasTag(TEXT("RougeLift_Left")) || A->ActorHasTag(TEXT("RougeEscape_Left")) ? 0 : 1;
			Result.Doors[Door] = A;
			Result.ClosedDoorCenters[Door] = A->GetActorLocation();
		}
		else if (A->ActorHasTag(TEXT("RougeZone_Shop")))
		{
			if (const AGreyboxBlock* Block = Cast<AGreyboxBlock>(A))
			{
				Result.ShopCenter = FVector2D(Block->GetActorLocation());
				Result.ShopHalf = FVector2D(Block->BlockSize.X * 0.5f, Block->BlockSize.Y * 0.5f);
				Result.bFoundShop = true;
			}
		}
	}
	return Result;
}

void ARougeGameMode::ResolveLevelAnchors(ULevel* Scope)
{
	FloorAnchors = ReadFloorAnchors(Scope);
	UE_LOG(LogTemp, Display, TEXT("[Rouge] 场地锚点：A=(%.0f,%.0f) B=(%.0f,%.0f) C=(%.0f,%.0f) 商店区=%s (%.0f,%.0f)+-(%.0f,%.0f)"),
		FloorAnchors.SpawnPoints[0].X, FloorAnchors.SpawnPoints[0].Y, FloorAnchors.SpawnPoints[1].X, FloorAnchors.SpawnPoints[1].Y,
		FloorAnchors.SpawnPoints[2].X, FloorAnchors.SpawnPoints[2].Y,
		FloorAnchors.bFoundShop ? TEXT("已从关卡读取") : TEXT("使用默认值"),
		FloorAnchors.ShopCenter.X, FloorAnchors.ShopCenter.Y, FloorAnchors.ShopHalf.X, FloorAnchors.ShopHalf.Y);
}

FVector ARougeGameMode::ResolveSpawnLocation(FName SpawnGroup) const
{
	// 刷怪分组名形如 SPG_F01_A / SPG_F02_B / SPG_F05_BOSS：按末尾字母映射到灰盒场地的 A/B/C 三个刷怪口
	// 每层使用各自的 A/B/C 场地锚点；BOSS 暂用 A 口，正式 Boss 区在对应阶段接入。
	const FString Group = SpawnGroup.ToString().ToUpper();
	int32 Index = 0;
	if (Group.EndsWith(TEXT("_B")))
	{
		Index = 1;
	}
	else if (Group.EndsWith(TEXT("_C")))
	{
		Index = 2;
	}
	const float FloorZ = HasLift() ? FloorAnchors.Cab->GetActorLocation().Z + FloorAnchors.Cab->BlockSize.Z * .5f : 0.f;
	return FVector(FloorAnchors.SpawnPoints[Index].X, FloorAnchors.SpawnPoints[Index].Y, FloorZ);
}

bool ARougeGameMode::IsPlayerInShopZone() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return false;
	}
	const FVector Loc = Pawn->GetActorLocation();
	return FMath::Abs(Loc.X - FloorAnchors.ShopCenter.X) <= FloorAnchors.ShopHalf.X
		&& FMath::Abs(Loc.Y - FloorAnchors.ShopCenter.Y) <= FloorAnchors.ShopHalf.Y;
}

// =====================================================================
// 流程：界面状态 / 暂停 / 输入模式
// =====================================================================

void ARougeGameMode::ApplyInputMode()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	APlayerController* PC = W->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	if (Overlay == ERougeOverlay::None)
	{
		PC->SetPause(false);
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
	else
	{
		PC->SetShowMouseCursor(true);
		// 弹窗期间只让界面接收输入，并显式把 Slate 焦点交给占位界面；
		// 否则 PIE 内嵌视口下焦点会留在编辑器控件上，鼠标点击被编辑器吃掉。
		FInputModeUIOnly Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		if (UIWidget)
		{
			Mode.SetWidgetToFocus(UIWidget->TakeWidget());
		}
		PC->SetInputMode(Mode);
		PC->SetPause(true);
	}
}

void ARougeGameMode::SetOverlay(ERougeOverlay NewOverlay)
{
	Overlay = NewOverlay;
	ApplyInputMode();
	RefreshUI();
}

void ARougeGameMode::RefreshUI()
{
	if (UIWidget)
	{
		UIWidget->RefreshUI();
	}
}

void ARougeGameMode::SetHint(const FString& Text, float Duration)
{
	HintMessage = Text;
	HintTimeLeft = Duration > 0.f ? Duration : 0.f;
}

void ARougeGameMode::LogLine(const FString& Text)
{
	UE_LOG(LogTemp, Display, TEXT("[Rouge] %s"), *Text);
}

// =====================================================================
// 主循环（只在未暂停时执行）
// =====================================================================

void ARougeGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Overlay == ERougeOverlay::None)
	{
		SupportSlowTime = FMath::Max(0.f, SupportSlowTime - DeltaSeconds);
		SupportWeakTime = FMath::Max(0.f, SupportWeakTime - DeltaSeconds);
		if (Phase != ERougePhase::Combat) SupportSlowTime = SupportWeakTime = 0.f;
	}
#if WITH_EDITOR
    TickCombatBenchmark(DeltaSeconds);
#endif

	// M3：风险线只在没有弹窗（未暂停）时增长，暂停期间不推进
	if (Overlay == ERougeOverlay::None && Phase != ERougePhase::LiftArrival && Phase != ERougePhase::BossCleared
		&& Phase != ERougePhase::RoofEvacuation && Phase != ERougePhase::Victory && !bDeparting)
	{
		HandleRiskTick(DeltaSeconds);
		if (Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission)
		{
			TickTriSkills(DeltaSeconds);
			TickFoundry(DeltaSeconds);
			TickWind(DeltaSeconds);
			TickThunder(DeltaSeconds);
			TickMachinist(DeltaSeconds);
			TickWeaponMaster(DeltaSeconds);
		}
	}

	if (Phase == ERougePhase::Combat)
	{
		if (WaveEnemiesSpawned < WaveEnemiesToSpawn)
		{
			SpawnTimer -= DeltaSeconds;
			if (SpawnTimer <= 0.f)
			{
				if (SpawnOneEnemy())
				{
					++WaveEnemiesSpawned;
					FailedSpawns = 0;
				}
				else if (++FailedSpawns >= Core.Tuning.SpawnRetryLimit)
				{
					SetHint(TEXT("敌人生成失败，请重新开始并检查刷怪口"), 0.f);
					Phase = ERougePhase::GameOver;
					ClearAllEnemies();
					SetOverlay(ERougeOverlay::Death);
					return;
				}
				SpawnTimer = FMath::Max(0.05f, Core.Tuning.EnemySpawnInterval);
			}
		}
		if (WaveEnemiesSpawned >= WaveEnemiesToSpawn && ActiveEnemies.Num() == 0)
		{
			HandleWaveCleared();
		}
	}
	else if (Phase == ERougePhase::Intermission)
	{
		IntermissionTimer -= DeltaSeconds;
		if (IntermissionTimer <= 0.f)
		{
			StartWave(Run.WaveIndex + 1);
		}
	}

	TickInteraction(DeltaSeconds);

	if (HintTimeLeft > 0.f)
	{
		HintTimeLeft -= DeltaSeconds;
		if (HintTimeLeft <= 0.f)
		{
			HintTimeLeft = 0.f;
			HintMessage.Reset();
		}
	}

	if (UIWidget)
	{
		UIWidget->UpdateHudTexts();
	}
}

// =====================================================================
// 波次与敌人
// =====================================================================

void ARougeGameMode::StartWave(int32 InWaveIndex)
{
	const FWaveRow* WaveRow = Run.FindWaveRow(InWaveIndex);
	if (!WaveRow)
	{
		LogLine(FString::Printf(TEXT("错误：找不到波次配置（%s 第 %d 波）"), *Run.GetFloorId().ToString(), InWaveIndex));
		SetHint(TEXT("波次配置缺失，请检查 DT_Wave"), 0.f);
		RefreshUI();
		return;
	}
	Run.WaveIndex = InWaveIndex;
	ElitePlan = RougeCombat::PlanWave(*WaveRow, Run.Rng);
    PlanEnemyKinds(*WaveRow);
	WaveEnemiesToSpawn = ElitePlan.Num();
	FailedSpawns = 0;
	WaveEnemiesSpawned = 0;
	SpawnTimer = 0.f;
	IntermissionTimer = 0.f;
	Phase = ERougePhase::Combat;
	SetHint(FString::Printf(TEXT("第 %d 波开始！敌人 %d 只（%s）"), InWaveIndex, WaveRow->EnemyCount, *WaveRow->SpawnGroup.ToString()), 3.5f);
	RefreshUI();
}

void ARougeGameMode::HandleWaveCleared()
{
	const FFloorRow* FloorRow = Run.GetFloorRow();
	const int32 BaseGold = FloorRow ? FloorRow->GoldBase : 0;
	Run.AddGold(BaseGold);

	if (FloorRow && Run.WaveIndex < FloorRow->WaveCount)
	{
		Phase = ERougePhase::Intermission;
		IntermissionTimer = FMath::Max(0.1f, Core.Tuning.WaveIntermission);
		SetHint(FString::Printf(TEXT("第 %d 波清空！+%d 金币 ｜ 下一波即将开始"), Run.WaveIndex, BaseGold), IntermissionTimer + 0.5f);
	}
	else
	{
		Phase = FloorRow && FloorRow->IsBossFloor ? ERougePhase::BossCleared : ERougePhase::ShopUnlocked;
		if (Phase == ERougePhase::BossCleared) SetHint(TEXT("Boss 已击败，备用电梯正在启动"), 3.f);
		else SetHint(FString::Printf(TEXT("本层已清空  +%d 金币"), BaseGold), 3.f);
	}
	RefreshUI();
}

int32 ARougeGameMode::GetBossHP() const
{
	for (const auto& Enemy : ActiveEnemies) if (IsValid(Enemy) && Enemy->IsBoss()) return Enemy->GetHP();
	return 0;
}

int32 ARougeGameMode::GetBossMaxHP() const
{
	for (const auto& Enemy : ActiveEnemies) if (IsValid(Enemy) && Enemy->IsBoss()) return Enemy->GetMaxHP();
	return 0;
}

bool ARougeGameMode::SpawnOneEnemy()
{
	const auto* Wave = Run.GetWaveRow();
	if (!Wave || !ElitePlan.IsValidIndex(WaveEnemiesSpawned)) return false;
	const auto& T = Core.Tuning;
	FVector Loc = ResolveSpawnLocation(Wave->SpawnGroup);
	// 胶囊底端留出扫掠余量。贴在地面上生成会阻断水平移动。
	constexpr double FloorClearance = 2.0;
	Loc.Z += T.EnemyCapsuleHalfHeight + FloorClearance;
	// 先检查静态障碍和已有角色，避免刷怪口拥挤时连续生成失败。
	const FVector Center = Loc;
	const auto StaticShape = FCollisionShape::MakeCapsule(T.EnemyCapsuleRadius + 1, T.EnemyCapsuleHalfHeight);
	const auto PawnShape = FCollisionShape::MakeCapsule(T.EnemyCapsuleRadius + 10, T.EnemyCapsuleHalfHeight);
	bool bFound = false;
	const bool bBossFloor = Run.GetFloorRow() && Run.GetFloorRow()->IsBossFloor;
	// 原刷怪口拥挤时，普通波次可以从其他已定义刷怪口生成。
	for (int32 Pass = 0; Pass < (bBossFloor ? 1 : 4) && !bFound; ++Pass)
	{
		FVector Origin = Center;
		if (Pass > 0)
		{
			Origin.X = FloorAnchors.SpawnPoints[Pass - 1].X;
			Origin.Y = FloorAnchors.SpawnPoints[Pass - 1].Y;
			if (FVector::DistSquared2D(Origin, Center) < 1.f) continue;
		}
		for (int32 Attempt = 0; Attempt < 20; ++Attempt)
		{
			const float Angle = Run.Rng.FRandRange(0, 2 * PI);
			const float Radius = Run.Rng.FRandRange(0, T.EnemySpawnScatter * (bBossFloor ? 1.f : 1.f + Attempt / 7));
			const FVector Candidate = Origin + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0);
			if (GetWorld()->OverlapAnyTestByObjectType(Candidate, FQuat::Identity,
				FCollisionObjectQueryParams(ECC_WorldStatic), StaticShape)) continue;
			if (GetWorld()->OverlapAnyTestByObjectType(Candidate, FQuat::Identity,
				FCollisionObjectQueryParams(ECC_Pawn), PawnShape)) continue;
			Loc = Candidate;
			bFound = true;
			break;
		}
	}
	if (!bFound) return false;
	auto* Enemy = GetWorld()->SpawnActor<ARougeEnemy>(ARougeEnemy::StaticClass(), Loc, FRotator::ZeroRotator);
	if (!Enemy) return false;
	const FFloorRow* Floor = Run.GetFloorRow();
	if (Floor && Floor->IsBossFloor) Enemy->InitBoss(this);
	else
    {
        const ERougeEnemyKind Kind = EnemyKindPlan.IsValidIndex(WaveEnemiesSpawned)
            ? EnemyKindPlan[WaveEnemiesSpawned] : ERougeEnemyKind::Melee;
        Enemy->InitArchetype(this, Kind, Run.FloorIndex);
    }
	ActiveEnemies.Add(Enemy);
	return true;
}

FVector ARougeGameMode::ApproachPoint(const ARougeEnemy* Self, const FVector& TargetFeet) const
{
	const FVector Feet = Self->GetNavAgentLocation();
	const auto& T = Core.Tuning;
	const double Radius = T.EnemyAttackRange - T.EnemyCapsuleRadius * .5;
	const FVector Outward = (Feet - TargetFeet).GetSafeNormal2D();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || Outward.IsNearlyZero() || FVector::Dist2D(Feet, TargetFeet) > T.EnemyAttackRange * 3)
	{
		return TargetFeet;
	}

	// 优先占据靠近自己的攻击位置，受阻时向左右寻找空位。
	for (int32 Sector : {0, 1, -1, 2, -2, 3, -3, 4})
	{
		const FVector Candidate = TargetFeet + Outward.RotateAngleAxis(45.f * Sector, FVector::UpVector) * Radius;
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Candidate, Projected, FVector(T.EnemyCapsuleRadius, T.EnemyCapsuleRadius, T.EnemyCapsuleHalfHeight))) continue;
		if (FVector::Dist(Projected.Location, TargetFeet) > T.EnemyAttackRange) continue;
		const FVector Height(0,0,T.EnemyCapsuleHalfHeight);
		if (GetWorld()->LineTraceTestByObjectType(Projected.Location + Height, TargetFeet + Height, FCollisionObjectQueryParams(ECC_WorldStatic))) continue;
		const bool bOccupied = ActiveEnemies.ContainsByPredicate([&](const ARougeEnemy* Other)
		{
			return Other != Self && FVector::Dist(Other->GetNavAgentLocation(), Projected.Location) < T.EnemySpacing;
		});
		if (!bOccupied) return Projected.Location;
	}
	return TargetFeet;
}

void ARougeGameMode::ClearAllEnemies()
{
	ResetFoundryEncounter();
	ResetWindEncounter();
	ResetThunderEncounter();
	ResetMachinistEncounter();
	TArray<TObjectPtr<ARougeEnemy>> Copy = ActiveEnemies;
	ActiveEnemies.Reset();
	for (const TObjectPtr<ARougeEnemy>& Enemy : Copy)
	{
		if (IsValid(Enemy))
		{
			Enemy->Destroy();
		}
	}
}

void ARougeGameMode::NotifyEnemyKilled(ARougeEnemy* Enemy)
{
	if (!ActiveEnemies.Remove(Enemy)) return;
	++KillsThisRun;
	PublishSkillEvent(TEXT("EnemyKilled"), Enemy, 0.f, bApplyingSkillDamage);
	// 弹药回收：本次开火（含贯穿 / 溅射 / 双头弹）最多计 1 次击杀
	WeaponMasterOnKill();

	const FWaveRow* WaveRow = Run.GetWaveRow();
	Run.AddXP(FMath::RoundToInt(Core.Tuning.XpPerKill));
	if (WaveRow)
	{
		Run.AddGold(RougeCombat::RollGold(*WaveRow, Core.Tuning, Run.Rng));
	}

	// 升级保留在队列，玩家按 Tab 后才打开选择。
}

void ARougeGameMode::BeginAction(ECombatAction NewAction, float Seconds)
{
	Action = NewAction;
	Remaining = ActionDuration = Seconds;
}

void ARougeGameMode::UpdateWeapon(float Dt, const FVector& Start, const FVector& Dir,
	EWeaponTarget Select, bool bReload, bool bAttack)
{
	if (Phase == ERougePhase::LiftArrival || bDeparting || Overlay != ERougeOverlay::None || !Core.bValid || Phase == ERougePhase::NotStarted || Phase == ERougePhase::GameOver) return;
	// 惊雷使：雷殛麻痹期间不能移动、开火、放技能
	if (ThunderParalyzeTime > 0.f) return;
	const auto& T = Core.Tuning;
	HitFlash = FMath::Max(0.f, HitFlash - Dt);
	DamageFlash = FMath::Max(0.f, DamageFlash - Dt);
	if (Select != EWeaponTarget::None) PendingWeapon = Select;
	if (Action != ECombatAction::Ready)
	{
		Remaining = FMath::Max(0.f, Remaining - Dt);
		if (Action == ECombatAction::Swap && ActionProgress() >= .5f)
		{
			EquippedWeapon = PendingWeapon;
			if (bWMSwapActive)
			{
				// 武器大师切枪：动画过半时才真正换枪（含切回初始手枪/小刀）
				const bool bToGun = WMPendingGun != EWMGun::None;
				WMGun = WMPendingGun;
				WMPendingGun = EWMGun::None;
				bWMSwapActive = false;
				if (bToGun) EquippedWeapon = EWeaponTarget::Pistol;
			}
		}
		if (Remaining > 0) return;
		if (Action == ECombatAction::Swing)
		{
			BeginAction(ECombatAction::Recover, WindPendingRecovery > 0.f ? WindPendingRecovery : T.KnifeRecovery);
			WindPendingRecovery = 0.f;
			Strike(Start, Dir);
			return;
		}
		if (Action == ECombatAction::Reload)
		{
			if (GetWMGunIndex() >= 0)
			{
				// 武器大师：换弹只把备用弹夹的子弹填入主弹夹，不触发手枪 / 回炉者的换弹钩子
				WeaponMasterFinishReload();
			}
			else
			{
				Ammo = T.MagazineSize;
				Feedback->Sound(TEXT("Latch"));
				PublishSkillEvent(TEXT("ReloadCompleted"), nullptr);
				FoundryOnReload();
				bTriReloadShot = true;
				WindOnReload();
				ThunderOnReload();
			}
		}
		BeginAction(ECombatAction::Ready, 0);
	}
	// 武器大师：持枪时由独立的弹药池 / 射速 / 被动结算接管，初始手枪与小刀逻辑不动
	if (UpdateWeaponMaster(Dt, Start, Dir, Select, bReload, bAttack)) return;
	if (PendingWeapon != EWeaponTarget::None && PendingWeapon != EquippedWeapon)
	{
		BeginAction(ECombatAction::Swap, T.SwapTime);
		return;
	}
	if (!HasKnife() && Ammo < T.MagazineSize && (bReload || (bAttack && Ammo == 0)))
	{
		if (!Ammo) Feedback->Sound(TEXT("Empty"));
		Feedback->Sound(TEXT("Reload"));
		BeginAction(ECombatAction::Reload, T.ReloadTime);
		return;
	}
	if (!bAttack) return;
	if (HasKnife())
	{
		Feedback->Sound(TEXT("Slash"));
		// 踏风步 2 级窗口：下一次小刀挥砍的恢复缩短（在此消耗）
		bWindNextSwingHaste = WindStepWindow > 0.f && WindLevel(FName(TEXT("SKILL_04_01"))) >= 2;
		if (bWindNextSwingHaste)
		{
			WindStepWindow = 0.f;
		}
		WindPendingRecovery = ComputeWindRecovery(T.KnifeRecovery);
		BeginAction(ECombatAction::Swing, T.KnifeWindup * GetWindWindupFactor());
		return;
	}
	--Ammo;
	Feedback->Sound(TEXT("Shot"), FMath::FRandRange(.96f,1.04f));
	Feedback->Eject(Start, Dir);
	BeginAction(ECombatAction::Shot, T.PistolFireInterval);
	Strike(Start, FMath::VRandCone(Dir, FMath::DegreesToRadians(T.PistolSpread)));
}

void ARougeGameMode::Strike(const FVector& Start, const FVector& Dir)
{
	const auto& T = Core.Tuning;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	FHitResult Hit;
	// 疾风剑豪：普通挥砍换成太刀范围攻击（前方扇形内所有未被掩体遮挡的敌人）
	const bool bWindKatana = HasKnife() && HasWindSkill();
	TArray<FHitResult> KnifeHits;
	if (HasKnife())
	{
		if (bWindKatana)
		{
			struct FKatanacand { FHitResult Hit; double Dist; };
			TArray<FKatanacand> Candidates;
			const double Range = T.WindKatanaRange;
			const double MinDot = FMath::Cos(FMath::DegreesToRadians(T.WindKatanaHalfAngle));
			for (ARougeEnemy* Enemy : ActiveEnemies)
			{
				if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
				{
					continue;
				}
				FVector Aim = Enemy->GetActorLocation();
				Aim.Z = FMath::Min(Start.Z, Aim.Z + T.EnemyCapsuleHalfHeight - T.EnemyCapsuleRadius);
				const FVector Delta = Aim - Start;
				const double Dist = Delta.Size();
				if (Dist > Range || Dist <= UE_DOUBLE_SMALL_NUMBER || FVector::DotProduct(Dir, Delta / Dist) < MinDot)
				{
					continue;
				}
				FHitResult Candidate;
				if (GetWorld()->LineTraceSingleByChannel(Candidate, Start, Aim, ECC_Visibility, Params) && Candidate.GetActor() == Enemy)
				{
					FKatanacand Entry;
					Entry.Hit = Candidate;
					Entry.Dist = Dist;
					Candidates.Add(Entry);
				}
			}
			Candidates.Sort([](const FKatanacand& A, const FKatanacand& B) { return A.Dist < B.Dist; });
			for (const FKatanacand& Entry : Candidates)
			{
				KnifeHits.Add(Entry.Hit);
			}
		}
		else
		{
			// 普通小刀：每刀只打中视野内最近且未被掩体遮挡的目标。
			double Best = T.KnifeRange;
			const double MinDot = FMath::Cos(FMath::DegreesToRadians(T.KnifeHalfAngle));
			for (ARougeEnemy* Enemy : ActiveEnemies)
			{
				FVector Aim = Enemy->GetActorLocation();
				Aim.Z = FMath::Min(Start.Z, Aim.Z + T.EnemyCapsuleHalfHeight - T.EnemyCapsuleRadius);
				const FVector Delta = Aim - Start;
				if (Delta.Size() > Best || FVector::DotProduct(Dir, Delta.GetSafeNormal()) < MinDot) continue;
				FHitResult Candidate;
				if (GetWorld()->LineTraceSingleByChannel(Candidate, Start, Aim, ECC_Visibility, Params) && Candidate.GetActor() == Enemy)
				{
					Best = Delta.Size();
					Hit = Candidate;
				}
			}
			if (Cast<ARougeEnemy>(Hit.GetActor()))
			{
				KnifeHits.Add(Hit);
			}
		}
	}
	else
	{
		GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Dir * T.PistolRange, ECC_Visibility, Params);
	}
	if (HasKnife())
	{
		// 一次挥砍内的所有命中目标：断风计数/基础剑意按「每次挥砍至多一次」，伤害逐目标独立结算
		bWindSwingCombo = false;
		WindLastSwingTargets = KnifeHits.Num();
		for (int32 Index = 0; Index < KnifeHits.Num(); ++Index)
		{
			const FHitResult& KnifeHit = KnifeHits[Index];
			ARougeEnemy* Enemy = Cast<ARougeEnemy>(KnifeHit.GetActor());
			if (!IsValid(Enemy))
			{
				continue;
			}
			HitFlash = T.FeedbackTime;
			int32 Damage = GetWindKnifeDamage();
			PublishSkillEvent(TEXT("KnifeHit"), Enemy, Damage);
			const FVector KnifePoint = Enemy->GetActorLocation();
			const bool bTransferBeacon = Run.GetSkillLevel(TEXT("SKILL_05_02")) >= 3 &&
				!IsMachinistBeaconTransferred(Enemy);
			MachinistOnKnifeHit(Enemy);
			if (DetonateHeat(Enemy, true, Damage))
			{
				if (bTransferBeacon && (!IsValid(Enemy) || Enemy->GetHP() <= 0))
					MachinistTransferBeacon(KnifePoint, T.MachinistBeaconTransferRadius);
				continue;
			}
			// M5.5 疾风剑豪：断风连击、风隙引爆、剑意获取
			ApplyWindKnifeOnHit(Enemy, Damage, Dir, Index == 0);
			// 太刀命中列表按距离排序。首个目标全额，其他目标的本次挥砍伤害减半。
			if (bWindKatana && Index > 0)
			{
				Damage = FMath::Max(1, FMath::RoundToInt(Damage * .5f));
			}
			bKill = Enemy->GetHP() <= Enemy->GetDamageForHit(Damage);
			if (bKill)
			{
				WindOnKnifeKill();
			}
			Feedback->Blood(bKill ? Enemy->GetActorLocation() : FVector(KnifeHit.ImpactPoint), Dir, bKill, Enemy->IsElite());
			Enemy->ApplyHit(Damage, Dir);
			if (bKill && bTransferBeacon) MachinistTransferBeacon(KnifePoint, T.MachinistBeaconTransferRadius);
		}
		return;
	}
	const bool bExtendTriMark = bTriReloadShot;
	bTriReloadShot = false;
	const bool bFirstPistolShot = bFoundryFirstShot;
	bFoundryFirstShot = false;
	if (auto* Enemy = Cast<ARougeEnemy>(Hit.GetActor()))
	{
		HitFlash = T.FeedbackTime;
		int32 Damage = Run.GetPistolDamage();
		if (bExtendTriMark) ExtendTriMark(Enemy);
		PublishSkillEvent(TEXT("PistolHit"), Enemy, Damage);
		const int32 PistolLevel = Run.GetSkillLevel(FName(TEXT("RF_PISTOL")));
		WindOnPistolHit(Enemy);
		// 惊雷使：手枪命中叠电荷（蓄雷弹 2 级命中前 3 层增伤、3 级换弹首发叠满）
		ThunderOnPistolHit(Enemy, Damage);
		if (PistolLevel > 0 && Enemy->GetHP() > Enemy->GetDamageForHit(Damage))
		{
			const bool bWeakPoint = Hit.ImpactPoint.Z > Enemy->GetActorLocation().Z + 25.f;
			int32& Streak = HeatTargets.FindOrAdd(Enemy).PistolHits;
			Streak += PistolLevel >= 2 && bWeakPoint ? 2 : 1;
			if (Streak >= 3 || (PistolLevel >= 3 && bFirstPistolShot))
			{
				Streak = 0;
				MarkForHeat(Enemy, Core.Tuning.FoundryMarkDuration);
			}
		}
		bKill = Enemy->GetHP() <= Enemy->GetDamageForHit(Damage);
		const bool bHadThunderCharge = GetThunderCharges(Enemy) > 0;
		const FVector EnemyLoc = Enemy->GetActorLocation();
		Feedback->Blood(bKill ? EnemyLoc : Hit.ImpactPoint, Dir, bKill, Enemy->IsElite());
		Enemy->ApplyHit(Damage, Dir);
		if (bKill)
		{
			// 惊雷使：亲手击杀带电敌人 → 静电引流 / 散雷（只认手枪直击与技能直接击杀）
			ThunderOnDirectKill(EnemyLoc, bHadThunderCharge, 0);
		}
		if (IsValid(Enemy) && Enemy->GetHP() > 0) MachinistOnPistolHit(Enemy);
	}
	else if (Hit.bBlockingHit)
	{
		Feedback->Wall(Hit);
	}
}

void ARougeGameMode::DamagePlayer(int32 Amount)
{
	if (Amount <= 0 || Phase == ERougePhase::GameOver || Phase == ERougePhase::LiftArrival || bDeparting)
	{
		return;
	}
	if (Overlay == ERougeOverlay::StarterChooser || Overlay == ERougeOverlay::Death)
	{
		return;
	}
	// M5.5 踏风步 3 级：冲刺期间不受伤害
	if (bWindDashing && WindLevel(FName(TEXT("SKILL_04_01"))) >= 3)
	{
		return;
	}
	// M5.5 惊雷使：静电回击（受击时反击，自伤不触发）
	ThunderOnPlayerDamaged(Amount);
	// M5.5 回风：按周围敌人数减伤，并触发 3 级反击
	WindOnPlayerDamaged(Amount);
	if (Amount <= 0)
	{
		return;
	}
	DamageFlash = Core.Tuning.FeedbackTime;
	Run.TakePlayerDamage(Amount);
	if (Run.IsPlayerDead())
	{
		HandlePlayerDeath(false);
	}
}

// =====================================================================
// 三选一
// =====================================================================

void ARougeGameMode::OpenDraftFromPending()
{
	if (Overlay != ERougeOverlay::None || (!Run.Draft.bActive && Run.PendingLevelUps <= 0))
	{
		return;
	}
	if (!Run.Draft.bActive && !Run.OpenDraft())
	{
		return;
	}
	bReplacePickPending = false;
	PendingReplaceSkillId = NAME_None;
	SetOverlay(ERougeOverlay::Draft);
}

void ARougeGameMode::OnDraftFinished()
{
	bReplacePickPending = false;
	PendingReplaceSkillId = NAME_None;
	// 连续升级留待玩家下次按 Tab 处理。
	SetOverlay(ERougeOverlay::None);
}

// =====================================================================
// 商店
// =====================================================================

namespace
{
constexpr float LiftMinimumTravel = 2.4f;
constexpr float LiftLoadingTimeout = 20.f;
constexpr float LiftSettleDuration = .35f;

void SetFloorDirectionalPriority(ULevel* Level, int32 Priority)
{
	if (!Level) return;
	for (AActor* Actor : Level->Actors)
	{
		if (!IsValid(Actor)) continue;
		TArray<UDirectionalLightComponent*> Lights;
		Actor->GetComponents<UDirectionalLightComponent>(Lights);
		for (UDirectionalLightComponent* Light : Lights)
			if (IsValid(Light)) Light->SetForwardShadingPriority(Priority);
	}
}
}

ULevelStreaming* ARougeGameMode::FindFloorStream(int32 FloorIndex) const
{
	// Each authored floor is a separately cookable sublevel of L_M6_Tower.
	const TCHAR* MapNames[] = { TEXT("L_M5_Lobby_Art"), TEXT("L_M6_Shopping_2F"), TEXT("L_M6_Dining_3F"), TEXT("L_M6_Control_4F"), TEXT("L_M6_Energy_B1") };
	const TCHAR* RoofName = TEXT("L_M6_Rooftop");
	if (FloorIndex == 5)
	{
		for (ULevelStreaming* Stream : GetWorld()->GetStreamingLevels())
			if (Stream && Stream->GetWorldAssetPackageName().EndsWith(RoofName)) return Stream;
		return nullptr;
	}
	if (FloorIndex < 0 || FloorIndex >= UE_ARRAY_COUNT(MapNames)) return nullptr;
	for (ULevelStreaming* Stream : GetWorld()->GetStreamingLevels())
	{
		if (Stream && Stream->GetWorldAssetPackageName().EndsWith(MapNames[FloorIndex])) return Stream;
	}
	return nullptr;
}

void ARougeGameMode::UpdateLiftDisplay(int32 FloorNumber, bool bMoving)
{
	if (!bTowerRun || !HasLift()) return;
	if (!LiftDisplay.IsValid())
	{
		FActorSpawnParameters Params;
		Params.OverrideLevel = GetWorld()->PersistentLevel;
		LiftDisplay = GetWorld()->SpawnActor<ATextRenderActor>(ATextRenderActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (!LiftDisplay.IsValid()) return;
		UTextRenderComponent* Text = LiftDisplay->GetTextRender();
		Text->SetWorldSize(14.f);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetTextRenderColor(FColor(96, 255, 184));
		RougeShapes::Box(Text, TEXT("IndicatorBacking"), FVector(-3.f, 0.f, 0.f),
			FVector(4.f, 146.f, 18.f), FLinearColor(.018f, .025f, .03f));
		LiftDisplayLight = NewObject<UPointLightComponent>(LiftDisplay.Get(), TEXT("LiftDisplayGlow"));
		if (LiftDisplayLight.IsValid())
		{
			LiftDisplay->AddInstanceComponent(LiftDisplayLight.Get());
			LiftDisplayLight->SetupAttachment(LiftDisplay->GetRootComponent());
			LiftDisplayLight->SetIntensity(1800.f);
			LiftDisplayLight->SetAttenuationRadius(320.f);
			LiftDisplayLight->SetLightColor(FLinearColor(.34f, .86f, 1.f));
			LiftDisplayLight->SetCastShadows(false);
			LiftDisplayLight->RegisterComponent();
		}
	}
	const FTransform Cab = FloorAnchors.Cab->GetActorTransform();
	// The fixed header above the doors stays in place while the doors slide.
	const FVector Position = Cab.TransformPositionNoScale(FVector(
		FloorAnchors.Cab->BlockSize.X * .5f - 30.f, 0.f, 304.f));
	const FVector RoofPosition = Cab.TransformPositionNoScale(FVector(0.f, 0.f, 330.f));
	if (!LiftRoof.IsValid())
	{
		FActorSpawnParameters Params;
		Params.OverrideLevel = GetWorld()->PersistentLevel;
		LiftRoof = GetWorld()->SpawnActor<AGreyboxBlock>(AGreyboxBlock::StaticClass(), RoofPosition, Cab.Rotator(), Params);
		if (LiftRoof.IsValid())
			{
			LiftRoof->BlockSize = FVector(420.f, 440.f, 20.f);
			LiftRoof->BlockColor = FLinearColor(.055f, .078f, .105f);
			LiftRoof->RefreshBlock();
			}
	}
	else
	{
		LiftRoof->SetActorLocationAndRotation(RoofPosition, Cab.GetRotation());
	}
	if (!LiftDisplay->GetActorLocation().Equals(Position))
		LiftDisplay->SetActorLocationAndRotation(Position, Cab.GetRotation() * FQuat(FVector::UpVector, PI));
	UTextRenderComponent* Text = LiftDisplay->GetTextRender();
	const FString Label = bFaultTravel ? GetFaultDisplayLabel() : bRooftopArrival ? TEXT("ROOF")
		: bEscapeTravel ? TEXT("B1  ↑  ROOF") : bMoving
			? FString::Printf(TEXT("%02dF  ↑  %02dF"), Run.FloorIndex + 1, Run.FloorIndex + 2)
			: FloorNumber == 5 ? TEXT("B1") : FString::Printf(TEXT("%02dF"), FloorNumber);
	Text->SetTextRenderColor(bFaultTravel ? FColor(255, 154, 82) : FColor(210, 255, 238));
	if (Text->Text.ToString() != Label) Text->SetText(FText::FromString(Label));
}

void ARougeGameMode::PlayLiftCue(const TCHAR* Name)
{
	if (!bTowerRun) return;
	const FString Path = FString::Printf(TEXT("/Game/Greybox/Audio/S_M6_Lift_%s.S_M6_Lift_%s"), Name, Name);
	if (USoundWave* Clip = LoadObject<USoundWave>(nullptr, *Path))
	{
		UGameplayStatics::PlaySound2D(this, Clip, 1.f);
	}
}

void ARougeGameMode::StopLiftMotor()
{
	if (LiftMotor.IsValid()) LiftMotor->Stop();
	LiftMotor.Reset();
}

float ARougeGameMode::GetLiftCameraOffset() const
{
	if (bLiftMoving && bFaultTravel)
	{
		const float T = LiftTravelElapsed;
		const float Fall = FMath::Clamp((T - .55f) / .3f, 0.f, 1.f);
		const float Impact = FMath::Clamp(LiftReadyElapsed / .65f, 0.f, 1.f);
		if (LiftReadyElapsed > 0.f)
			return -22.f * FMath::Sin(PI * Impact) + 5.f * FMath::Sin(3.f * PI * Impact) * (1.f - Impact);
		return Fall * (14.f + 2.8f * FMath::Sin(T * 24.f));
	}
	if (bLiftMoving)
	{
		const float Start = FMath::Clamp(LiftTravelElapsed / .65f, 0.f, 1.f);
		const float StartDip = -5.f * FMath::Sin(PI * Start);
		const float Brake = FMath::Clamp(LiftReadyElapsed / .65f, 0.f, 1.f);
		const float BrakeRise = 5.f * FMath::Sin(PI * Brake);
		const float Running = (1.f - Brake) * .65f * FMath::Sin(LiftTravelElapsed * 17.f);
		return StartDip + BrakeRise + Running;
	}
	return LiftSettleRemaining > 0.f ? -2.f * FMath::Sin(PI * LiftSettleRemaining / LiftSettleDuration) : 0.f;
}

void ARougeGameMode::EnterLiftArrival()
{
	bFaultTravel = false;
	Phase = ERougePhase::LiftArrival;
	bDeparting = bOpenLift = bLeavingCab = bLiftMoving = false;
	bRequireReleaseToOpen = true;
	WaveEnemiesSpawned = WaveEnemiesToSpawn = 0;
	const FString ArrivalFloor = bRooftopArrival ? TEXT("ROOF") : Run.FloorIndex == 4 ? TEXT("B1")
		: FString::Printf(TEXT("%02dF"), Run.FloorIndex + 1);
	InteractionPrompt = FString::Printf(TEXT("%s 到站  ｜  [E]  打开电梯门"), *ArrivalFloor);
	HintMessage.Reset();
	HintTimeLeft = 0.f;
	UpdateLiftDisplay(Run.FloorIndex + 1, false);
	RefreshUI();
}

void ARougeGameMode::UpdateLiftDoors(float DeltaSeconds)
{
	const float Previous = DoorProgress;
	DoorProgress = FMath::FInterpConstantTo(Previous, bOpenLift ? 1.f : 0.f, DeltaSeconds, 1.6f);
	if (Previous == DoorProgress) return;
	if ((Previous == 0.f && bOpenLift) || (Previous == 1.f && !bOpenLift)) PlayLiftCue(TEXT("Door"));
	const FVector CabCenter = FloorAnchors.Cab->GetActorLocation();
	const FVector Side = FloorAnchors.Cab->GetActorRightVector();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (AActor* Door = FloorAnchors.Doors[Index].Get())
		{
			const FVector Closed = FloorAnchors.ClosedDoorCenters[Index];
			const double Offset = FVector::DotProduct(Closed - CabCenter, Side);
			Door->SetActorLocation(Closed + Side * Offset * 2.f * DoorProgress);
		}
	}
	UpdateLiftDisplay(Run.FloorIndex + 1, false);
}

void ARougeGameMode::AdvanceFloor()
{
	FString Error;
	if (!Run.AscendFloor(&Error))
	{
		bDeparting = false;
		bOpenLift = true;
		SetHint(Error, 4.f);
		return;
	}
	ResetFoundryEncounter();
	ResetThunderEncounter();
	ResetMachinistEncounter();
	ResetWeaponMasterEncounter();
	SaveFloorCheckpoint();
	EnterLiftArrival();
}

void ARougeGameMode::BeginLiftTravel()
{
	bEscapeTravel = Phase == ERougePhase::BossCleared;
	TargetFloor = FindFloorStream(bEscapeTravel ? 5 : Run.FloorIndex + 1);
	if (!TargetFloor.IsValid())
	{
		AbortLiftTravel(TEXT("目标楼层尚未开放"));
		return;
	}
	bLiftMoving = true;
	LiftTravelElapsed = 0.f;
	LiftReadyElapsed = 0.f;
	bFaultTravel = !bEscapeTravel && Run.FloorIndex == 3;
	bFaultImpactPlayed = false;
	if (bFaultTravel) StartLiftFaultFx();
	// The destination is at an isolated spatial offset, so it can become visible before teleporting.
	TargetFloor->SetShouldBeLoaded(true);
	TargetFloor->SetShouldBeVisible(true);
	UpdateLiftDisplay(bEscapeTravel ? 5 : Run.FloorIndex + 1, true);
	const TCHAR* MotorPath = TEXT("/Game/Greybox/Audio/S_M6_Lift_Run.S_M6_Lift_Run");
	if (USoundWave* Clip = LoadObject<USoundWave>(nullptr, MotorPath))
	{
		LiftMotor = UGameplayStatics::SpawnSound2D(this, Clip, 1.f);
		if (LiftMotor.IsValid()) LiftMotor->SetPitchMultiplier(.75f);
	}
	if (bEscapeTravel) LogLine(TEXT("备用电梯出发：B1 -> 楼顶"));
	else if (bFaultTravel) LogLine(TEXT("电梯故障出发：4F -> B1"));
	else LogLine(FString::Printf(TEXT("电梯出发：%dF -> %dF"), Run.FloorIndex + 1, Run.FloorIndex + 2));
}

void ARougeGameMode::AbortLiftTravel(const FString& Error)
{
	StopLiftMotor();
	ClearLiftFaultFx();
	bFaultTravel = false;
	if (ULevelStreaming* Target = TargetFloor.Get())
	{
		Target->SetShouldBeVisible(false);
		Target->SetShouldBeLoaded(false);
	}
	TargetFloor.Reset();
	bDeparting = bLiftMoving = false;
	bOpenLift = true;
	bEscapeTravel = false;
	UpdateLiftDisplay(Run.FloorIndex + 1, false);
	SetHint(Error, 5.f);
	LogLine(TEXT("电梯转场取消：") + Error);
}

void ARougeGameMode::StartRooftopEvacuation()
{
	Phase = ERougePhase::RoofEvacuation;
	EvacuationElapsed = 0.f;
	InteractionPrompt = TEXT("直升机正在接近停机坪");
	AActor* Landing = nullptr;
	ULevel* RoofLevel = ActiveFloor.IsValid() ? ActiveFloor->GetLoadedLevel() : nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (*It && (*It)->GetLevel() == RoofLevel && (*It)->ActorHasTag(TEXT("RougeHeliLanding")))
		{
			Landing = *It;
			break;
		}
	}
	if (!Landing)
	{
		SetHint(TEXT("直升机已抵达停机坪"), 2.f);
		EvacuationElapsed = 6.5f;
		return;
	}
	// Scale the rescue helicopter to read clearly from the first-person approach.
	// Raise the root with the scaled skids so they still settle above the pad.
	HelicopterLanding = Landing->GetActorLocation() + FVector(0.f, 0.f, 110.f);
	HelicopterStart = HelicopterLanding + FVector(950.f, 850.f, 920.f);
	FActorSpawnParameters Params;
	Params.OverrideLevel = GetWorld()->PersistentLevel;
	AActor* Helicopter = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), HelicopterStart, FRotator(0.f, 215.f, 0.f), Params);
	if (!Helicopter)
	{
		SetHint(TEXT("直升机已抵达停机坪"), 2.f);
		EvacuationElapsed = 6.5f;
		return;
	}
	EvacHelicopter = Helicopter;
	auto* Root = NewObject<USceneComponent>(Helicopter, TEXT("EvacHelicopterRoot"));
	Root->SetMobility(EComponentMobility::Movable);
	Helicopter->SetRootComponent(Root);
	Root->RegisterComponent();
	Root->SetRelativeScale3D(FVector(1.8f));
	auto AddPart = [&](const TCHAR* Name, FVector Offset, FVector Size, FLinearColor Color)
	{
		auto* Part = RougeShapes::Box(Root, FName(Name), Offset, Size, Color);
		Part->SetMobility(EComponentMobility::Movable);
		return Part;
	};
	const FLinearColor Body(.08f,.28f,.30f), Dark(.045f,.075f,.09f), Glass(.035f,.24f,.29f), Mark(.9f,.52f,.08f);
	AddPart(TEXT("Cabin"), FVector(0,0,0), FVector(250,112,68), Body);
	AddPart(TEXT("Cockpit"), FVector(118,0,8), FVector(62,88,52), Glass);
	AddPart(TEXT("TailBoom"), FVector(-202,0,17), FVector(210,26,26), Body);
	AddPart(TEXT("TailFin"), FVector(-295,0,45), FVector(36,34,72), Mark);
	AddPart(TEXT("SkidLeft"), FVector(-5,-76,-54), FVector(255,13,10), Dark);
	AddPart(TEXT("SkidRight"), FVector(-5,76,-54), FVector(255,13,10), Dark);
	AddPart(TEXT("Mast"), FVector(0,0,52), FVector(15,15,42), Dark);
	HelicopterRotors.Add(AddPart(TEXT("MainRotor"), FVector(0,0,76), FVector(420,13,6), Mark));
	HelicopterRotors.Add(AddPart(TEXT("TailRotor"), FVector(-305,25,45), FVector(64,7,7), Mark));
	if (USoundWave* Clip = LoadObject<USoundWave>(nullptr, TEXT("/Game/Greybox/Audio/S_M6_Rooftop_Rotor.S_M6_Rooftop_Rotor")))
		UGameplayStatics::PlaySound2D(this, Clip, .8f);
	SetHint(TEXT("直升机正在降落"), 3.f);
}

void ARougeGameMode::TickRooftopEvacuation(float DeltaSeconds)
{
	if (Phase != ERougePhase::RoofEvacuation) return;
	EvacuationElapsed += DeltaSeconds;
	const float Alpha = FMath::SmoothStep(0.f, 6.5f, EvacuationElapsed);
	if (EvacHelicopter.IsValid())
	{
		EvacHelicopter->SetActorLocation(FMath::Lerp(HelicopterStart, HelicopterLanding, Alpha));
		for (int32 Index=0; Index<HelicopterRotors.Num(); ++Index)
			if (UStaticMeshComponent* Rotor = HelicopterRotors[Index].Get())
				Rotor->SetRelativeRotation(FRotator(0.f, EvacuationElapsed * (Index == 0 ? 960.f : -1100.f), 0.f));
	}
	InteractionPrompt = EvacuationElapsed < 6.5f ? TEXT("直升机正在降落") : TEXT("已到达停机坪");
	if (EvacuationElapsed >= 7.2f)
	{
		Phase = ERougePhase::Victory;
		SetHint(TEXT("成功撤离"), 0.f);
		SetOverlay(ERougeOverlay::Victory);
		LogLine(TEXT("直升机撤离完成：本局胜利"));
	}
}

void ARougeGameMode::TickLiftTravel(float DeltaSeconds, APlayerController* PC)
{
	LiftTravelElapsed += DeltaSeconds;
	const float MinimumTravel = (bFaultTravel || bEscapeTravel) ? 4.f : LiftMinimumTravel;
	const bool bMinimumElapsed = LiftTravelElapsed >= MinimumTravel;
	if (bFaultTravel) TickLiftFaultFx();
	UpdateLiftDisplay(bEscapeTravel ? 5 : Run.FloorIndex + (LiftTravelElapsed >= LiftMinimumTravel * .55f ? 2 : 1), true);
	if (bFaultTravel)
		InteractionPrompt = bMinimumElapsed ? TEXT("04F  ↓  B1    地下站准备中") : TEXT("04F  ↓  B1    电梯失控下坠");
	else if (bEscapeTravel)
		InteractionPrompt = bMinimumElapsed ? TEXT("B1  ↑  ROOF    楼顶准备中") : TEXT("B1  ↑  ROOF    备用电梯上升中");
	else InteractionPrompt = FString::Printf(TEXT("%02dF  ↑  %02dF    %s"), Run.FloorIndex + 1, Run.FloorIndex + 2,
		bMinimumElapsed ? TEXT("目的楼层准备中") : TEXT("电梯运行中"));
	ULevelStreaming* Target = TargetFloor.Get();
	if (!Target || Target->GetLevelStreamingState() == ELevelStreamingState::FailedToLoad || LiftTravelElapsed >= LiftLoadingTimeout)
	{
		AbortLiftTravel(TEXT("目的楼层加载失败，请重新尝试"));
		return;
	}
	if (ULevelStreaming* Source = ActiveFloor.Get())
		SetFloorDirectionalPriority(Source->GetLoadedLevel(), Run.FloorIndex + 1);
	if (ULevel* DestinationLevel = Target->GetLoadedLevel())
		SetFloorDirectionalPriority(DestinationLevel, bEscapeTravel ? 6 : Run.FloorIndex + 2);
	if (LiftMotor.IsValid() && LiftReadyElapsed == 0.f)
	{
		const float Ramp = FMath::Clamp(LiftTravelElapsed / .65f, 0.f, 1.f);
		LiftMotor->SetPitchMultiplier(FMath::Lerp(.75f, 1.12f, Ramp));
	}
	if (!bMinimumElapsed || !Target->IsLevelVisible() || !Target->GetLoadedLevel()) return;
	const FFloorAnchors Destination = ReadFloorAnchors(Target->GetLoadedLevel(), bEscapeTravel ? FName(TEXT("RougeRooftop")) : NAME_None);
	const FFloorRow* DestinationRow = bEscapeTravel ? nullptr : Core.FindFloor(Core.GetFloorIdByIndex(Run.FloorIndex + 1));
	const bool bDestinationReady = bEscapeTravel
		? Destination.Cab.IsValid() && Destination.Call.IsValid() && Destination.Doors[0].IsValid() && Destination.Doors[1].IsValid()
			&& Destination.bFoundSpawn[0] && Destination.bFoundSpawn[1] && Destination.bFoundSpawn[2]
		: DestinationRow && Destination.IsComplete(DestinationRow->HasShopAfterWaves || DestinationRow->HasPreEvacuationShop);
	if (!bDestinationReady)
	{
		AbortLiftTravel(TEXT("目的楼层缺少必要的电梯或战斗锚点"));
		return;
	}
	// Wait for target-floor navigable terrain before letting players begin combat.
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || Nav->IsNavigationBeingBuiltOrLocked(GetWorld())) return;
	for (const FVector& Spawn : Destination.SpawnPoints)
	{
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Spawn, Projected, FVector(120.f, 120.f, 150.f))) return;
	}

	// Once the destination is ready, finish the audible braking phase before arrival.
	LiftReadyElapsed += DeltaSeconds;
	if (bFaultTravel) TickLiftFaultFx();
	const float Brake = FMath::Clamp(LiftReadyElapsed / .65f, 0.f, 1.f);
	if (LiftMotor.IsValid())
	{
		LiftMotor->SetPitchMultiplier(FMath::Lerp(1.12f, .72f, Brake));
		LiftMotor->SetVolumeMultiplier(1.f - .65f * Brake);
	}
	if (bFaultTravel) InteractionPrompt = TEXT("04F  ↓  B1    电梯撞击缓冲装置");
	else if (bEscapeTravel) InteractionPrompt = TEXT("B1  ↑  ROOF    电梯减速中");
	else InteractionPrompt = FString::Printf(TEXT("%02dF  ↑  %02dF    电梯减速中"), Run.FloorIndex + 1, Run.FloorIndex + 2);
	if (Brake < 1.f) return;

	// Prepare next-floor rules without mutating the current run until the pawn has reached the new cab.
	FRougeRun NextRun = Run;
	FString Error;
	if (!bEscapeTravel && !NextRun.AscendFloor(&Error))
	{
		AbortLiftTravel(Error);
		return;
	}
	APawn* Player = PC->GetPawn();
	const FTransform OldCab = FloorAnchors.Cab->GetActorTransform();
	const FTransform NewCab = Destination.Cab->GetActorTransform();
	FVector RelativePosition = OldCab.InverseTransformPositionNoScale(Player->GetActorLocation());
	// Keep the pawn away from the closed door and side walls during the one-frame floor transfer.
	// This prevents the first-person camera/capsule from arriving inside a wall when the player
	// started the ride close to a door edge.
	const FVector DestinationCabSize = Destination.Cab->BlockSize;
	RelativePosition.X = FMath::Clamp(RelativePosition.X, -50.f, 50.f);
	RelativePosition.Y = FMath::Clamp(RelativePosition.Y, -DestinationCabSize.Y * .5 + 68.f, DestinationCabSize.Y * .5 - 68.f);
	const FVector Position = NewCab.TransformPositionNoScale(RelativePosition);
	const FQuat RotationDelta = NewCab.GetRotation() * OldCab.GetRotation().Inverse();
	const FRotator Facing = (RotationDelta * PC->GetControlRotation().Quaternion()).Rotator();
	AGreyboxCharacter* Character = Cast<AGreyboxCharacter>(Player);
	if (!Character || !Character->TeleportTo(Position, (RotationDelta * Player->GetActorQuat()).Rotator()))
	{
		AbortLiftTravel(TEXT("目标轿厢无法安全抵达"));
		return;
	}
	Character->GetCharacterMovement()->StopMovementImmediately();
	PC->SetControlRotation(Facing);
	if (!bEscapeTravel) Run = MoveTemp(NextRun);
	FloorAnchors = Destination;
	bRooftopArrival = bEscapeTravel;
	bEscapeLiftActive = false;
	bEscapeTravel = false;
	DoorProgress = 0.f;
	if (ULevelStreaming* OldFloor = ActiveFloor.Get())
	{
		OldFloor->SetShouldBeVisible(false);
		OldFloor->SetShouldBeLoaded(false);
	}
	ActiveFloor = Target;
	TargetFloor.Reset();
	StopLiftMotor();
	ClearLiftFaultFx();
	LiftSettleRemaining = LiftSettleDuration;
	PlayLiftCue(TEXT("Arrival"));
	ResetFoundryEncounter();
	ResetMachinistEncounter();
	if (!bRooftopArrival) SaveFloorCheckpoint();
	EnterLiftArrival();
	SetHint(TEXT("已到站"), 3.f);
	LogLine(FString::Printf(TEXT("电梯到站：%s，轿厢位置 %s"), bRooftopArrival ? TEXT("楼顶") : Run.FloorIndex == 4 ? TEXT("B1") : *FString::Printf(TEXT("%dF"), Run.FloorIndex + 1), *Position.ToCompactString()));
}

void ARougeGameMode::TickInteraction(float DeltaSeconds)
{
	LiftSettleRemaining = FMath::Max(0.f, LiftSettleRemaining - DeltaSeconds);
	InteractionPrompt.Reset();
	if (Phase == ERougePhase::RoofEvacuation)
	{
		TickRooftopEvacuation(DeltaSeconds);
		return;
	}
	if (Phase == ERougePhase::BossCleared && !bEscapeLiftActive)
	{
		ULevel* B1 = ActiveFloor.IsValid() ? ActiveFloor->GetLoadedLevel() : nullptr;
		FFloorAnchors Escape = ReadFloorAnchors(B1, FName(TEXT("RougeEscape")));
		if (Escape.Cab.IsValid() && Escape.Call.IsValid() && Escape.Doors[0].IsValid() && Escape.Doors[1].IsValid())
		{
			FloorAnchors = Escape;
			bEscapeLiftActive = true;
			DoorProgress = 0.f;
			bOpenLift = false;
			SetHint(TEXT("B1 备用电梯已开放，前往电梯呼叫撤离"), 6.f);
			RefreshUI();
			LogLine(TEXT("B1 备用电梯已解锁"));
		}
	}
	if (Overlay != ERougeOverlay::None ||
		(Phase != ERougePhase::ShopUnlocked && Phase != ERougePhase::LiftArrival && Phase != ERougePhase::BossCleared)) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) return;
	const bool bPressed = PC->WasInputKeyJustPressed(EKeys::E);
	if (Phase == ERougePhase::ShopUnlocked && !bDeparting && IsPlayerInShopZone())
	{
		InteractionPrompt = TEXT("[E]  打开商店");
		if (bPressed) OpenShopOverlay();
		return;
	}
	if (!HasLift()) return;
	const FVector P = PC->GetPawn()->GetActorLocation();
	const FVector Local = FloorAnchors.Cab->GetActorTransform().InverseTransformPositionNoScale(P);
	const double HalfLength = FloorAnchors.Cab->BlockSize.X * .5;
	const double Margin = PC->GetPawn()->GetSimpleCollisionRadius() + 12.;
	const bool bInside = Local.X > -HalfLength && Local.X < HalfLength - Margin
		&& FMath::Abs(Local.Y) < FloorAnchors.Cab->BlockSize.Y * .5;
	const bool bOutside = Local.X > HalfLength + Margin;
	if (Phase == ERougePhase::LiftArrival)
	{
		if (bRequireReleaseToOpen && !PC->IsInputKeyDown(EKeys::E)) bRequireReleaseToOpen = false;
		if (bLeavingCab && !bOutside) { bLeavingCab = false; bOpenLift = true; }
		if (bOpenLift && bOutside) { bLeavingCab = true; bOpenLift = false; }
		if (!bOpenLift && !bLeavingCab && bPressed && !bRequireReleaseToOpen) bOpenLift = true;
		UpdateLiftDoors(DeltaSeconds);
		if (bLeavingCab && DoorProgress == 0.f)
		{
			bLeavingCab = false;
			if (bRooftopArrival)
			{
				bRooftopArrival = false;
				StartRooftopEvacuation();
			}
			else StartWave(1);
			return;
		}
		InteractionPrompt = bLeavingCab ? TEXT("电梯门关闭中") :
			bOpenLift ? bRooftopArrival ? TEXT("走向停机坪，直升机正在接近") : TEXT("走出电梯，开始战斗") :
			bRequireReleaseToOpen ? TEXT("请松开 E 后重新按 E 开门") : TEXT("[E]  打开电梯门");
		if (!bOpenLift && !bLeavingCab && HintTimeLeft > 0.f && !HintMessage.IsEmpty())
		{
			InteractionPrompt = HintMessage + TEXT("  ｜  ") + InteractionPrompt;
		}
		return;
	}
	if (bDeparting)
	{
		if (bLiftMoving) { TickLiftTravel(DeltaSeconds, PC); return; }
		if (!bInside) { bDeparting = false; bOpenLift = true; }
		UpdateLiftDoors(DeltaSeconds);
		if (bDeparting && DoorProgress == 0.f)
		{
			if (bTowerRun) BeginLiftTravel();
			else AdvanceFloor();
		}
		else if (bDeparting) InteractionPrompt = TEXT("电梯门关闭中");
		return;
	}
	UpdateLiftDoors(DeltaSeconds);
	if (bInside && bOpenLift && DoorProgress == 1.f)
	{
		if (Phase != ERougePhase::BossCleared && (!Core.FloorOrder.IsValidIndex(Run.FloorIndex + 1) || (bTowerRun && !FindFloorStream(Run.FloorIndex + 1))))
		{
			InteractionPrompt = TEXT("已到达当前试玩终点");
			return;
		}
		InteractionPrompt = Phase == ERougePhase::BossCleared ? TEXT("[E]  乘备用电梯撤离") : TEXT("[E]  前往下一关");
		if (HintTimeLeft > 0.f && !HintMessage.IsEmpty())
			InteractionPrompt = HintMessage + TEXT("  ｜  ") + InteractionPrompt;
		if (bPressed)
		{
			if (AGreyboxCharacter* Character = Cast<AGreyboxCharacter>(PC->GetPawn()))
			{
				if (!Character->GetCharacterMovement()->IsMovingOnGround()) return;
				Character->GetCharacterMovement()->StopMovementImmediately();
				Character->ConsumeMovementInputVector();
			}
			bDeparting = true;
			bOpenLift = false;
		}
	}
	else if (FloorAnchors.Call.IsValid())
	{
		const FVector D = FloorAnchors.Call->GetActorTransform().InverseTransformPositionNoScale(P).GetAbs();
		if (D.X <= FloorAnchors.Call->BlockSize.X * .5 && D.Y <= FloorAnchors.Call->BlockSize.Y * .5)
		{
			InteractionPrompt = bOpenLift
				? Phase == ERougePhase::BossCleared ? TEXT("进入备用电梯，按 E 前往楼顶") : TEXT("进入电梯后按 E 出发")
				: Phase == ERougePhase::BossCleared ? TEXT("[E]  呼叫备用电梯") : TEXT("[E]  呼叫电梯");
			if (bPressed) bOpenLift = true;
		}
	}
}

void ARougeGameMode::OpenShopOverlay()
{
	if (Overlay != ERougeOverlay::None)
	{
		return;
	}
	Run.OpenShop();
	ShopMessage.Reset();
	HintMessage.Reset();
	HintTimeLeft = 0.f;
	SetOverlay(ERougeOverlay::Shop);
}

void ARougeGameMode::OpenAffixRerollOverlay()
{
	if (Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	AffixMessage.Reset();
	SetOverlay(ERougeOverlay::AffixReroll);
}

void ARougeGameMode::HandleRiskTick(float DeltaSeconds)
{
	if (!Core.bValid || !Run.IsRiskLineActive()
		|| Phase == ERougePhase::GameOver || Phase == ERougePhase::NotStarted)
	{
		return;
	}
	// 惊雷使（RISK_02 雷殛）：过载只由技能增长/衰减（见 RougeThunder.cpp），不吃通用每秒涨值；
	// 致命不走通用死亡/回档，而是自身受罚（麻痹 + 自伤 + 过载清零 + 余悸，不回档）。
	if (Run.ActiveRiskLineId == FName(TEXT("RISK_02")))
	{
		if (Run.IsRiskFatal())
		{
			TriggerThunderFatal();
			return;
		}
		if (Run.IsRiskWarning())
		{
			if (!bRiskWarningNotified)
			{
				bRiskWarningNotified = true;
				SetHint(FString::Printf(TEXT("⚠ 过载逼近致命：%.0f / 致命 %.0f——接地线、静电引流或商店铜接地线可泄放"),
					Run.RiskValue, Run.GetActiveRiskLine() ? Run.GetActiveRiskLine()->FatalThreshold : 100.f),
					Core.Tuning.HintDuration);
			}
		}
		else
		{
			bRiskWarningNotified = false;
		}
		return;
	}
	if (Run.ActiveRiskLineId != FName(TEXT("RISK_03"))) Run.AddRisk(Core.Tuning.RiskGainPerSecond * DeltaSeconds);
	if (Run.IsRiskFatal())
	{
		HandlePlayerDeath(true);
		return;
	}
	if (Run.IsRiskWarning())
	{
		if (!bRiskWarningNotified)
		{
			bRiskWarningNotified = true;
			const FRiskLineRow* Line = Run.GetActiveRiskLine();
			SetHint(FString::Printf(TEXT("⚠ 风险接近致命值：%.0f / 致命 %.0f（警告线 %.0f）——去商店买缓解品"),
				Run.RiskValue, Line ? Line->FatalThreshold : 0.f, Line ? Line->WarningThreshold : 0.f),
				Core.Tuning.HintDuration);
		}
	}
	else
	{
		bRiskWarningNotified = false;
	}
}

void ARougeGameMode::SaveFloorCheckpoint()
{
	FFloorCheckpoint& Checkpoint = FloorCheckpoint.Emplace();
	Checkpoint.RunState = Run;
	// The live balance is the only authority for purchases and consumption.
	Checkpoint.RunState.RevivesRemaining = 0;
	Checkpoint.Kills = KillsThisRun;
	Checkpoint.Ammo = Ammo;
	Checkpoint.EquippedWeapon = EquippedWeapon;
	Checkpoint.PendingWeapon = PendingWeapon;
	Checkpoint.Action = Action;
	Checkpoint.ActionDuration = ActionDuration;
	Checkpoint.ActionRemaining = Remaining;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Checkpoint.WMAmmo[Index] = WMAmmo[Index];
		Checkpoint.WMReserve[Index] = WMReserve[Index];
	}
	Checkpoint.WMGun = WMGun;
}

void ARougeGameMode::HandlePlayerDeath(bool bFromRisk)
{
	if (Phase == ERougePhase::GameOver) return;
	Phase = ERougePhase::GameOver;
	bReplacePickPending = false;
	PendingReplaceSkillId = NAME_None;
	WaveEnemiesToSpawn = WaveEnemiesSpawned = FailedSpawns = 0;
	SpawnTimer = IntermissionTimer = 0.f;
	ElitePlan.Reset();
	InteractionPrompt.Reset();
	ClearAllEnemies();

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AGreyboxCharacter* Player = PC ? Cast<AGreyboxCharacter>(PC->GetPawn()) : nullptr;
	if (Run.RevivesRemaining > 0 && FloorCheckpoint.IsSet() && HasLift() && Player
		&& FloorCheckpoint->RunState.FloorIndex == Run.FloorIndex)
	{
		const FVector Spawn = FloorAnchors.Cab->GetActorLocation() + FVector(0, 0,
			FloorAnchors.Cab->BlockSize.Z * .5 + Player->GetSimpleCollisionHalfHeight() + 2.);
		const FRotator Facing = FloorAnchors.Cab->GetActorRotation();
		if (Player->TeleportTo(Spawn, Facing))
		{
			Player->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(Facing);
			const int32 RevivesAfterDeath = Run.RevivesRemaining - 1;
			const FFloorCheckpoint& Checkpoint = FloorCheckpoint.GetValue();
			Run = Checkpoint.RunState;
			ResetWindEncounter();
			ResetThunderEncounter();
			Run.PlayerHP = FMath::Min(Run.PlayerHP, Run.GetPlayerMaxHP());
			PublishSkillEvent(TEXT("RunRestored"), nullptr);
			for (const FRougeOwnedSkill& Owned : Run.Library) OnSkillChanged.Broadcast(Owned.SkillId, Owned.Level);
			Run.RevivesRemaining = RevivesAfterDeath;
			KillsThisRun = Checkpoint.Kills;
			Ammo = Checkpoint.Ammo;
			EquippedWeapon = Checkpoint.EquippedWeapon;
			PendingWeapon = Checkpoint.PendingWeapon;
			Action = Checkpoint.Action;
			ActionDuration = Checkpoint.ActionDuration;
			Remaining = Checkpoint.ActionRemaining;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				WMAmmo[Index] = Checkpoint.WMAmmo[Index];
				WMReserve[Index] = Checkpoint.WMReserve[Index];
				WMRegenTimers[Index] = 0.f;
				bWMAmmoInit[Index] = true;
			}
			WMGun = Checkpoint.WMGun;
			WMPendingGun = EWMGun::None;
			bWMSwapActive = false;
			bWMShotInProgress = false;
			bWMRefundUsed = false;
			WMEmptySoundCooldown = 0.f;
			WMReloadHintCooldown = 0.f;
			DamageFlash = HitFlash = 0.f;
			bKill = bRiskFatalDeath = bRiskWarningNotified = false;
			ShopMessage.Reset();
			AffixMessage.Reset();
			EnterLiftArrival();
			UpdateLiftDoors(1.f);
			SetOverlay(ERougeOverlay::None);
			SetHint(TEXT("已回档至本层起点"), 3.f);
			return;
		}
	}

	bRiskFatalDeath = bFromRisk;
	if (bFromRisk) SetHint(TEXT("风险值达到致命阈值，本局失败"), 0.f);
	SetOverlay(ERougeOverlay::Death);
}

void ARougeGameMode::ReloadLevel()
{
	if (UWorld* W = GetWorld())
	{
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			PC->SetPause(false);
		}
	}
	if (UIWidget)
	{
		UIWidget->RemoveFromParent();
		UIWidget = nullptr;
	}
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

// =====================================================================
// 界面回调
// =====================================================================

void ARougeGameMode::UI_SelectStarter(int32 Index)
{
	if (Overlay != ERougeOverlay::StarterChooser || Phase != ERougePhase::NotStarted)
	{
		return;
	}
	const TArray<FName> Cands = Run.GetStarterCandidates();
	if (!Cands.IsValidIndex(Index))
	{
		return;
	}
	FString Err;
	if (!Run.SelectStarter(Cands[Index], &Err))
	{
		SetHint(FString::Printf(TEXT("无法选择：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
	OnSkillChanged.Broadcast(Cands[Index], 1);
	SetOverlay(ERougeOverlay::None);
	if (HasLift())
	{
		SaveFloorCheckpoint();
		EnterLiftArrival();
	}
	else StartWave(1);
}

void ARougeGameMode::UI_DraftPick(int32 Index)
{
	if (Overlay != ERougeOverlay::Draft || bReplacePickPending)
	{
		return;
	}
	if (!Run.Draft.Candidates.IsValidIndex(Index))
	{
		return;
	}
	const FRougeDraftCandidate& Cand = Run.Draft.Candidates[Index];
	const FName PickedSkill = Cand.SkillId;
	if (Cand.Category == ERougeDraftCategory::Replace)
	{
		// 替换：先进入「选择要丢弃的技能」子界面
		bReplacePickPending = true;
		PendingReplaceSkillId = Cand.SkillId;
		RefreshUI();
		return;
	}
	const int32 OldMaxHP = Run.GetPlayerMaxHP();
	FString Err;
	if (!Run.ApplyDraftCandidate(Index, NAME_None, &Err))
	{
		SetHint(FString::Printf(TEXT("选择失败：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
	// 剑豪体魄：上限提高时把新增的生命一并补上
	const int32 NewMaxHP = Run.GetPlayerMaxHP();
	if (NewMaxHP > OldMaxHP)
	{
		Run.PlayerHP += NewMaxHP - OldMaxHP;
	}
	Run.PlayerHP = FMath::Min(Run.PlayerHP, NewMaxHP);
	if (!PickedSkill.IsNone()) OnSkillChanged.Broadcast(PickedSkill, Run.GetSkillLevel(PickedSkill));
	OnDraftFinished();
}

void ARougeGameMode::UI_DraftPickDiscard(int32 Index)
{
	if (Overlay != ERougeOverlay::Draft || !bReplacePickPending)
	{
		return;
	}
	const TArray<FName> Options = Run.GetValidDiscardOptions(PendingReplaceSkillId);
	if (!Options.IsValidIndex(Index))
	{
		return;
	}
	int32 CandIdx = INDEX_NONE;
	for (int32 i = 0; i < Run.Draft.Candidates.Num(); ++i)
	{
		if (Run.Draft.Candidates[i].SkillId == PendingReplaceSkillId)
		{
			CandIdx = i;
			break;
		}
	}
	FString Err;
	const FName NewSkill = PendingReplaceSkillId;
	const FName DiscardedSkill = Options[Index];
	const int32 OldMaxHP = Run.GetPlayerMaxHP();
	if (CandIdx == INDEX_NONE || !Run.ApplyDraftCandidate(CandIdx, Options[Index], &Err))
	{
		SetHint(FString::Printf(TEXT("替换失败：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
	ClearRemovedSkill(DiscardedSkill);
	if (DiscardedSkill == FName(TEXT("SKILL_05_00")) || DiscardedSkill == FName(TEXT("SKILL_05_01")) ||
		DiscardedSkill == FName(TEXT("MM_CORE")))
	{
		ResetMachinistEncounter();
	}
	const FName GunSkills[] = {TEXT("SKILL_06_00"), TEXT("SKILL_06_01"), TEXT("SKILL_06_02")};
	for (int32 GunIndex = 0; GunIndex < 3; ++GunIndex)
	{
		if (DiscardedSkill != GunSkills[GunIndex]) continue;
		bWMAmmoInit[GunIndex] = false;
		WMRegenTimers[GunIndex] = 0.f;
		const EWMGun Gun = static_cast<EWMGun>(GunIndex + 1);
		if (WMGun == Gun) WMGun = EWMGun::None;
		if (WMPendingGun == Gun)
		{
			WMPendingGun = EWMGun::None;
			bWMSwapActive = false;
		}
		break;
	}
	// 丢弃的是剑豪技能：清理其持续状态；生命上限变化按新旧上限差额调整
	if (IsWindSkillId(DiscardedSkill))
	{
		ResetWindEncounter();
	}
	if (IsThunderSkillId(DiscardedSkill))
	{
		ResetThunderEncounter();
	}
	const int32 NewMaxHP = Run.GetPlayerMaxHP();
	if (NewMaxHP > OldMaxHP)
	{
		Run.PlayerHP += NewMaxHP - OldMaxHP;
	}
	Run.PlayerHP = FMath::Min(Run.PlayerHP, NewMaxHP);
	OnSkillChanged.Broadcast(DiscardedSkill, 0);
	OnSkillChanged.Broadcast(NewSkill, Run.GetSkillLevel(NewSkill));
	OnDraftFinished();
}

void ARougeGameMode::UI_DraftCancelReplace()
{
	if (Overlay != ERougeOverlay::Draft || !bReplacePickPending)
	{
		return;
	}
	bReplacePickPending = false;
	PendingReplaceSkillId = NAME_None;
	RefreshUI();
}

void ARougeGameMode::UI_DraftRefresh()
{
	if (Overlay != ERougeOverlay::Draft || bReplacePickPending)
	{
		return;
	}
	if (Run.RefreshDraft())
	{
		RefreshUI();
	}
}

void ARougeGameMode::UI_DraftSkip()
{
	if (Overlay != ERougeOverlay::Draft)
	{
		return;
	}
	if (Run.SkipEmptyDraft())
	{
		OnDraftFinished();
	}
}

void ARougeGameMode::UI_ShopBuy(int32 Index)
{
	if (Overlay != ERougeOverlay::Shop || !Run.ShopStock.IsValidIndex(Index))
	{
		return;
	}
	const FName ItemId = Run.ShopStock[Index];
	const FString Name = Core.GetShopItemDisplayName(ItemId);
	const int32 Price = Run.GetItemPrice(ItemId);
	FString Reason;
	if (Run.BuyItem(ItemId, &Reason))
	{
		ShopMessage = FString::Printf(TEXT("已购买「%s」，花费 %d 金币"), *Name, Price);
		// 词条重塑：扣款涨价后进入「选一条重塑」子界面
		if (Run.PendingAffixWeapon != EWeaponTarget::None)
		{
			OpenAffixRerollOverlay();
			return;
		}
	}
	else
	{
		ShopMessage = FString::Printf(TEXT("无法购买「%s」：%s"), *Name, *Reason);
	}
	RefreshUI();
}

void ARougeGameMode::UI_ShopToggleLock(int32 Index)
{
	if (Overlay != ERougeOverlay::Shop || !Run.ShopStock.IsValidIndex(Index))
	{
		return;
	}
	const FName ItemId = Run.ShopStock[Index];
	const FString Name = Core.GetShopItemDisplayName(ItemId);
	FString Reason;
	if (Run.ToggleShopLock(ItemId, &Reason))
	{
		if (Run.IsItemLocked(ItemId))
		{
			ShopMessage = FString::Printf(TEXT("已锁定「%s」：下次进店保留（同时只能锁 1 件）"), *Name);
		}
		else
		{
			ShopMessage = FString::Printf(TEXT("已解除锁定「%s」"), *Name);
		}
	}
	else
	{
		ShopMessage = FString::Printf(TEXT("无法锁定「%s」：%s"), *Name, *Reason);
	}
	RefreshUI();
}

void ARougeGameMode::UI_ShopLeave()
{
	if (Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	Run.CloseShop();
	ShopMessage.Reset();
	SetOverlay(ERougeOverlay::None);
}

void ARougeGameMode::UI_ShopRequestAscend()
{
	if (HasLift() || Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	Run.bAscendConfirmPending = true;
	RefreshUI();
}

void ARougeGameMode::UI_ShopCancelAscend()
{
	if (HasLift() || Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	Run.bAscendConfirmPending = false;
	RefreshUI();
}

void ARougeGameMode::UI_ShopConfirmAscend()
{
	if (HasLift() || Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	// 二次确认：未点过「确认上楼」时先进入确认状态
	if (!Run.bAscendConfirmPending)
	{
		Run.bAscendConfirmPending = true;
		RefreshUI();
		return;
	}
	FString Err;
	if (!Run.AscendFloor(&Err))
	{
		ShopMessage = Err;
		Run.bAscendConfirmPending = false;
		RefreshUI();
		return;
	}
	ShopMessage.Reset();
	HintMessage.Reset();
	HintTimeLeft = 0.f;
	ClearAllEnemies();
	SetOverlay(ERougeOverlay::None);
	StartWave(1);
}

void ARougeGameMode::UI_AffixRerollPick(int32 Index)
{
	if (Overlay != ERougeOverlay::AffixReroll)
	{
		return;
	}
	FString Err;
	if (!Run.RerollAffix(Run.PendingAffixWeapon, Index, &Err))
	{
		AffixMessage = FString::Printf(TEXT("重塑失败：%s"), *Err);
	}
	else
	{
		AffixMessage = FString::Printf(TEXT("第 %d 条词条已重塑；另一条已自动锁定。"), Index + 1);
	}
	RefreshUI();
}

void ARougeGameMode::UI_AffixRerollToggleLock(int32 Index)
{
	if (Overlay != ERougeOverlay::AffixReroll)
	{
		return;
	}
	const EWeaponTarget W = Run.PendingAffixWeapon;
	FString Err;
	if (!Run.ToggleAffixLock(W, Index, &Err))
	{
		AffixMessage = FString::Printf(TEXT("锁定失败：%s"), *Err);
	}
	else
	{
		AffixMessage = FString::Printf(TEXT("第 %d 条词条锁定状态已切换。"), Index + 1);
	}
	RefreshUI();
}

void ARougeGameMode::UI_AffixRerollBack()
{
	if (Overlay != ERougeOverlay::AffixReroll)
	{
		return;
	}
	Run.PendingAffixWeapon = EWeaponTarget::None;
	AffixMessage.Reset();
	SetOverlay(ERougeOverlay::Shop);
}

void ARougeGameMode::UI_RestartRun()
{
	ReloadLevel();
}

void ARougeGameMode::ToggleLibraryPanel()
{
    if (Overlay != ERougeOverlay::None) return;
    if ((Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission
        || Phase == ERougePhase::ShopUnlocked || Phase == ERougePhase::BossCleared)
        && (Run.PendingLevelUps > 0 || Run.Draft.bActive))
    {
        OpenDraftFromPending();
        return;
    }
	if (UIWidget)
	{
		UIWidget->ToggleLibraryPanel();
	}
}

// =====================================================================
// 调试指令（控制台：PIE 中按 ` 打开，输入后回车）
// =====================================================================

void ARougeGameMode::RougeHelp()
{
	const TCHAR* Lines[] = {
		TEXT("RougeAddGold <数量>      加金币，例：RougeAddGold 100"),
		TEXT("RougeAddXP <数量>        加经验（可能触发升级三选一），例：RougeAddXP 200"),
		TEXT("RougeDraft               直接弹一次升级三选一（计入保底计数）"),
		TEXT("RougeShop                跳到商店并打开商店界面（清掉当前敌人）"),
		TEXT("RougeFloor <层号1-5>     跳到指定层并从第 1 波开始，例：RougeFloor 2"),
		TEXT("RougeClearWave           清掉当前波剩余敌人（含未刷出的）"),
		TEXT("RougeLib                 打印技能库、占格/上限、主导流派、保底计数"),
		TEXT("RougeSelect <序号1起>    弹窗时选第 N 项（六选一 / 三选一 / 丢弃目标）"),
		TEXT("RougeRefresh             三选一界面刷新一次"),
		TEXT("RougeBuy <序号1起>       商店里买第 N 件商品"),
		TEXT("RougeLock <序号1起>      商店里锁定/解锁第 N 件商品"),
		TEXT("RougeLeaveShop           离开商店"),
		TEXT("RougeAscend              旧关卡商店上楼（新大厅请乘电梯）"),
		TEXT("RougeHurt <伤害>         对玩家造成伤害，例：RougeHurt 100"),
		TEXT("RougeTurretHurt <伤害>   对场上全部炮台造成伤害（验证击毁/回收协议），例：RougeTurretHurt 8"),
		TEXT("RougeMortarShot <X> <Y> <Z> [过量填充]  预览迫击炮开炮/炮弹/命中特效（只在世界坐标落点播特效，不结算伤害）"),
		TEXT("RougeRestart             重新开始本局（重新载入关卡）"),
		TEXT("---- M3 新增 ----"),
		TEXT("RougeRisk                打印风险线 ID / 风险值 / 警告线 / 致命线 / 缓解品"),
		TEXT("RougeSetRisk <值>        设置风险值（可触发警告/致命反馈），例：RougeSetRisk 75"),
		TEXT("RougeBoost               直接给 1 个刷新倾向增幅器（下次刷新生效）"),
		TEXT("RougePity                把保底计数设为间隔，下次升级必触发保底"),
		TEXT("RougeAffix               打印初始手枪/小刀词条、武器改造等级与伤害"),
		TEXT("RougeReroll <武器> <槽>  1=手枪 2=小刀，槽从 1 起；例：RougeReroll 1 1"),
		TEXT("---- M5.5 新增 ----"),
		TEXT("RougeAddSkill <技能ID> [等级]  直接获得/设置技能等级，例：RougeAddSkill WS_BODY 3"),
		TEXT("RougeWind                打印剑意 / 风起 / 冷却 / 断风连击 / 风隙"),
		TEXT("RougeSetWind <值>        设置剑意（0—100），例：RougeSetWind 80"),
		TEXT("RougeCast <0|1|2>        按当前视角施放剑豪技能：0=Q 起风斩 1=F 踏风步 2=G 旋风斩"),
		TEXT("RougeWeapon <1|2>       切换武器：1=手枪 2=小刀（持有疾风剑豪技能时为太刀）"),
		TEXT("RougeAttack              按当前视角攻击一次（近战挥砍/手枪射击），例：RougeAttack"),
		TEXT("---- M5.5 惊雷使（ARCH_02）----"),
		TEXT("RougeThunder             打印电荷 / 过载 / 冷却 / 雷殛与避雷针状态"),
		TEXT("RougeSetThunder <值>     设置过载（0—100）并判定避雷针/雷殛，例：RougeSetThunder 96"),
		TEXT("RougeCast <0|1|2>        持有惊雷使时：0=Q 引雷 1=F 雷环 2=G 万雷（与剑豪共用指令，按持有者路由）"),
		TEXT("---- M5.6 武器大师 ----"),
		TEXT("RougeWM                 打印三枪等级/弹药/射速/回复、被动等级与开火统计"),
		TEXT("RougeWMGun <枪号>       直接切枪 1=AK 2=AA12 3=AWP 0=收枪回手枪"),
		TEXT("RougeWMFire <次数>      连续开火 N 次（验证弹药/射速/双头弹/溅射/返弹）"),
		TEXT("RougeWMReload            当前枪立即开始换弹（主弹夹由备用弹夹补满，耗时随枪械等级缩短）"),
		TEXT("RougeWMAmmo <主> <备用>  直接设置当前枪主弹夹/备用弹夹数量（调试，例：RougeWMAmmo 5 3）"),
		TEXT("RougeGrantSkill <ID> <等级>  直接授予技能，例：RougeGrantSkill SKILL_06_02 3"),
	};
	for (const TCHAR* L : Lines)
	{
		LogLine(L);
	}
	SetHint(TEXT("调试指令列表已输出到 Output Log"), 4.f);
}

void ARougeGameMode::RougeAddGold(int32 Amount)
{
	if (Amount <= 0)
	{
		LogLine(TEXT("用法：RougeAddGold <数量>"));
		return;
	}
	Run.AddGold(Amount);
	SetHint(FString::Printf(TEXT("调试：金币 +%d（现有 %d）"), Amount, Run.Gold), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeAddXP(int32 Amount)
{
	if (Amount <= 0)
	{
		LogLine(TEXT("用法：RougeAddXP <数量>"));
		return;
	}
	Run.AddXP(Amount);
	SetHint(FString::Printf(TEXT("调试：经验 +%d（当前 Lv%d，经验 %d/%d）"), Amount, Run.Level, Run.XP, Run.GetXPToNextLevel()), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeDraft()
{
	if (Overlay != ERougeOverlay::None)
	{
		LogLine(TEXT("当前有弹窗打开，请先处理完当前弹窗"));
		return;
	}
	if (Phase == ERougePhase::NotStarted || Phase == ERougePhase::GameOver)
	{
		LogLine(TEXT("尚未开始战斗或已阵亡，不能弹三选一"));
		return;
	}
	Run.PendingLevelUps += 1;
	OpenDraftFromPending();
}

void ARougeGameMode::RougeShop()
{
	if (bDeparting) return;
	if (Overlay == ERougeOverlay::StarterChooser || Overlay == ERougeOverlay::Draft
		|| Overlay == ERougeOverlay::Death || Overlay == ERougeOverlay::AffixReroll)
	{
		LogLine(TEXT("请先处理当前弹窗，再使用 RougeShop"));
		return;
	}
	if (Overlay == ERougeOverlay::Shop)
	{
		LogLine(TEXT("商店已经打开了"));
		return;
	}
	ClearAllEnemies();
	WaveEnemiesToSpawn = 0;
	WaveEnemiesSpawned = 0;
	IntermissionTimer = 0.f;
	Phase = ERougePhase::ShopUnlocked;
	OpenShopOverlay();
}

void ARougeGameMode::RougeFloor(int32 FloorNumber)
{
	if (bDeparting || (bTowerRun && FloorNumber != Run.FloorIndex + 1))
	{
		LogLine(TEXT("请通过电梯切换楼层"));
		return;
	}
	if (Overlay != ERougeOverlay::None && Overlay != ERougeOverlay::Shop)
	{
		LogLine(TEXT("请先处理当前弹窗，再用 RougeFloor"));
		return;
	}
	if (Overlay == ERougeOverlay::Shop)
	{
		Run.CloseShop();
		ShopMessage.Reset();
		SetOverlay(ERougeOverlay::None);
	}
	if (FloorNumber < 1 || FloorNumber > Core.FloorOrder.Num())
	{
		LogLine(FString::Printf(TEXT("用法：RougeFloor <层号 1-%d>"), Core.FloorOrder.Num()));
		return;
	}
	FString Err;
	if (!Run.JumpToFloorIndex(FloorNumber - 1, &Err))
	{
		LogLine(Err);
		return;
	}
	ClearAllEnemies();
	WaveEnemiesToSpawn = 0;
	WaveEnemiesSpawned = 0;
	IntermissionTimer = 0.f;
	HintMessage.Reset();
	HintTimeLeft = 0.f;
	if (HasLift()) SaveFloorCheckpoint();
	StartWave(1);
	LogLine(FString::Printf(TEXT("已跳到 %s（%s）第 1 波"), *Run.GetFloorId().ToString(), *Core.GetFloorDisplayName(Run.GetFloorId())));
}

void ARougeGameMode::RougeClearWave()
{
	if (Phase != ERougePhase::Combat)
	{
		LogLine(TEXT("当前不在战斗阶段，无法清波"));
		return;
	}
	ClearAllEnemies();
	WaveEnemiesToSpawn = FMath::Max(WaveEnemiesToSpawn, WaveEnemiesSpawned);
	WaveEnemiesSpawned = WaveEnemiesToSpawn;
	LogLine(FString::Printf(TEXT("已清空当前波（第 %d 波）剩余敌人"), Run.WaveIndex));
	RefreshUI();
}

void ARougeGameMode::RougeLib()
{
	const FString Dominant = Run.GetDominantArchetype().ToString();
	LogLine(FString::Printf(TEXT("=== 技能库（%d/%d 格，硬上限 %d；主动 %d/%d，硬上限 %d）==="),
		Run.GetSlotsUsed(), Run.LibraryCap, Core.Growth.LibraryCapHard,
		Run.GetActiveCount(), Run.ActiveCap, Core.Growth.ActiveCapHard));
	LogLine(FString::Printf(TEXT("初始流派：%s ｜ 主导流派：%s ｜ 等级 Lv%d ｜ 经验 %d/%d ｜ 金币 %d ｜ 生命 %d/%d"),
		*Core.GetArchetypeDisplayName(Run.StarterArchetype), *Core.GetArchetypeDisplayName(Run.GetDominantArchetype()),
		Run.Level, Run.XP, Run.GetXPToNextLevel(), Run.Gold, Run.PlayerHP, Run.GetPlayerMaxHP()));
	for (const FRougeOwnedSkill& Owned : Run.Library)
	{
		LogLine(FString::Printf(TEXT("  · %s（%s）Lv%d 占 %d 格 [%s]"),
			*Core.GetSkillDisplayName(Owned.SkillId), *Owned.SkillId.ToString(), Owned.Level, 1,
			Run.IsSkillActiveType(Owned.SkillId) ? TEXT("主动") : TEXT("被动")));
	}
	if (Run.Library.Num() == 0)
	{
		LogLine(TEXT("  （空）"));
	}
	LogLine(FString::Printf(TEXT("保底计数：%d/%d ｜ 待处理升级次数：%d ｜ 刷新券累计：%d ｜ 增幅器：%d ｜ 手枪伤害：%d ｜ 小刀伤害：%d"),
		Run.PityCounter, Core.Growth.PityInterval, Run.PendingLevelUps, Run.PendingBonusRefreshes,
		Run.PendingRefreshBoosts, Run.GetPistolDamage(), Run.GetKnifeDamage()));
	LogLine(FString::Printf(TEXT("通用独立计数：%d ｜ 被动 %d/%d（硬上限 %d） ｜ 保底流派：%s"),
		Run.GetGenericCount(), Run.GetPassiveCount(), Run.PassiveCap, Run.GetPassiveCapHard(),
		*Core.GetArchetypeDisplayName(Run.GetPityArchetype())));
	const FRiskLineRow* Risk = Run.GetActiveRiskLine();
	LogLine(Risk
		? FString::Printf(TEXT("风险线：%s ｜ 风险值 %.1f / 上限 %.0f（警告 %.0f，致命 %.0f） ｜ 缓解品 %s"),
			*Run.ActiveRiskLineId.ToString(), Run.RiskValue, Risk->MaxValue,
			Risk->WarningThreshold, Risk->FatalThreshold, *Risk->MitigationShopItemId.ToString())
		: FString(TEXT("风险线：未激活")));
	LogLine(FString::Printf(TEXT("手枪词条：%s ｜ 小刀词条：%s"),
		*Run.GetAffixSummary(EWeaponTarget::Pistol), *Run.GetAffixSummary(EWeaponTarget::Knife)));
	LogLine(FString::Printf(TEXT("手枪改造等级：%d ｜ 小刀改造等级：%d"),
		Run.GetWeaponModLevel(EWeaponTarget::Pistol), Run.GetWeaponModLevel(EWeaponTarget::Knife)));
	SetHint(FString::Printf(TEXT("技能库 %d/%d 格 · 主动 %d/%d · 保底计数 %d/%d（详情见 Output Log）"),
		Run.GetSlotsUsed(), Run.LibraryCap, Run.GetActiveCount(), Run.ActiveCap, Run.PityCounter, Core.Growth.PityInterval), 5.f);
	RefreshUI();
}

void ARougeGameMode::RougeSelect(int32 Index)
{
	if (Index <= 0)
	{
		LogLine(TEXT("用法：RougeSelect <序号，从 1 起>"));
		return;
	}
	if (Overlay == ERougeOverlay::StarterChooser)
	{
		UI_SelectStarter(Index - 1);
	}
	else if (Overlay == ERougeOverlay::Draft)
	{
		if (bReplacePickPending)
		{
			UI_DraftPickDiscard(Index - 1);
		}
		else
		{
			UI_DraftPick(Index - 1);
		}
	}
	else if (Overlay == ERougeOverlay::Shop)
	{
		LogLine(TEXT("商店界面请用 RougeBuy / RougeLock / RougeLeaveShop / RougeAscend"));
	}
	else
	{
		LogLine(TEXT("当前没有可选择的弹窗"));
	}
}

void ARougeGameMode::RougeRefresh()
{
	if (Overlay != ERougeOverlay::Draft)
	{
		LogLine(TEXT("当前不在三选一界面"));
		return;
	}
	UI_DraftRefresh();
}

void ARougeGameMode::RougeBuy(int32 Index)
{
	if (Overlay != ERougeOverlay::Shop)
	{
		LogLine(TEXT("当前不在商店界面"));
		return;
	}
	if (Index <= 0)
	{
		LogLine(TEXT("用法：RougeBuy <货架序号，从 1 起>"));
		return;
	}
	UI_ShopBuy(Index - 1);
}

void ARougeGameMode::RougeLock(int32 Index)
{
	if (Overlay != ERougeOverlay::Shop)
	{
		LogLine(TEXT("当前不在商店界面"));
		return;
	}
	if (Index <= 0)
	{
		LogLine(TEXT("用法：RougeLock <货架序号，从 1 起>"));
		return;
	}
	UI_ShopToggleLock(Index - 1);
}

void ARougeGameMode::RougeLeaveShop()
{
	if (Overlay != ERougeOverlay::Shop)
	{
		LogLine(TEXT("当前不在商店界面"));
		return;
	}
	UI_ShopLeave();
}

void ARougeGameMode::RougeAscend()
{
	if (HasLift()) { LogLine(TEXT("请在电梯内按 E 出发")); return; }
	if (Overlay != ERougeOverlay::Shop)
	{
		LogLine(TEXT("当前不在商店界面"));
		return;
	}
	// 调试指令直接视为已二次确认
	Run.bAscendConfirmPending = true;
	UI_ShopConfirmAscend();
}

void ARougeGameMode::RougeHurt(int32 Amount)
{
	if (Amount <= 0)
	{
		LogLine(TEXT("用法：RougeHurt <伤害>"));
		return;
	}
	DamagePlayer(Amount);
	RefreshUI();
}

void ARougeGameMode::RougeRestart()
{
	ReloadLevel();
}

// =====================================================================
// M3 新增调试指令
// =====================================================================

void ARougeGameMode::RougeRisk()
{
	const FRiskLineRow* Risk = Run.GetActiveRiskLine();
	if (!Risk)
	{
		LogLine(TEXT("风险线未激活（获得首个 GrantsLethalRisk=True 技能后激活）"));
		SetHint(TEXT("风险线未激活"), 3.f);
		return;
	}
	LogLine(FString::Printf(TEXT("风险线 %s（%s）｜ 风险值 %.1f / 上限 %.0f ｜ 警告 %.0f ｜ 致命 %.0f ｜ 缓解品 %s"),
		*Run.ActiveRiskLineId.ToString(), *Risk->DisplayName.ToString(), Run.RiskValue, Risk->MaxValue,
		Risk->WarningThreshold, Risk->FatalThreshold, *Risk->MitigationShopItemId.ToString()));
	SetHint(FString::Printf(TEXT("风险值 %.0f / 致命 %.0f（%s）"), Run.RiskValue, Risk->FatalThreshold,
		Run.IsRiskFatal() ? TEXT("已致命") : (Run.IsRiskWarning() ? TEXT("警告中") : TEXT("安全"))), 4.f);
	RefreshUI();
}

void ARougeGameMode::RougeSetRisk(float Value)
{
	if (!Run.IsRiskLineActive())
	{
		LogLine(TEXT("风险线未激活，请先获得致命技能或用 RougeDraft 选到致命技能"));
		return;
	}
	Run.RiskValue = 0.f;
	Run.AddRisk(FMath::Max(0.f, Value));
	LogLine(FString::Printf(TEXT("调试：风险值设为 %.1f"), Run.RiskValue));
	SetHint(FString::Printf(TEXT("调试：风险值 %.0f"), Run.RiskValue), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeBoost()
{
	Run.PendingRefreshBoosts += 1;
	LogLine(FString::Printf(TEXT("调试：增幅器 +1（现有 %d，主导权重相对 +%.2f，只作用下一次刷新）"),
		Run.PendingRefreshBoosts, Core.Growth.RefreshDominantBonus));
	SetHint(TEXT("调试：已获得 1 个刷新倾向增幅器"), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougePity()
{
	Run.PityCounter = Core.Growth.PityInterval;
	LogLine(FString::Printf(TEXT("调试：保底计数设为 %d（下次升级必触发保底候选）"), Run.PityCounter));
	SetHint(FString::Printf(TEXT("调试：保底计数 %d/%d"), Run.PityCounter, Core.Growth.PityInterval), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeAffix()
{
	LogLine(FString::Printf(TEXT("手枪：伤害 %d ｜ 改造等级 %d ｜ 词条 %s"),
		Run.GetPistolDamage(), Run.GetWeaponModLevel(EWeaponTarget::Pistol), *Run.GetAffixSummary(EWeaponTarget::Pistol)));
	LogLine(FString::Printf(TEXT("小刀：伤害 %d ｜ 改造等级 %d ｜ 词条 %s"),
		Run.GetKnifeDamage(), Run.GetWeaponModLevel(EWeaponTarget::Knife), *Run.GetAffixSummary(EWeaponTarget::Knife)));
	LogLine(FString::Printf(TEXT("词条概率（占位）：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%%"),
		Core.Tuning.AffixCommonChance * 100.f, Core.Tuning.AffixRareChance * 100.f, Core.Tuning.AffixEpicChance * 100.f));
	SetHint(TEXT("词条与武器改造信息已输出到 Output Log"), 3.f);
}

void ARougeGameMode::RougeReroll(int32 Weapon, int32 Slot)
{
	const EWeaponTarget W = Weapon == 2 ? EWeaponTarget::Knife : (Weapon == 1 ? EWeaponTarget::Pistol : EWeaponTarget::None);
	if (W == EWeaponTarget::None || Slot < 1)
	{
		LogLine(TEXT("用法：RougeReroll <1=手枪|2=小刀> <词条槽从1起>"));
		return;
	}
	FString Err;
	if (!Run.RerollAffix(W, Slot - 1, &Err))
	{
		LogLine(FString::Printf(TEXT("重塑失败：%s"), *Err));
		return;
	}
	LogLine(FString::Printf(TEXT("已重塑 %s 第 %d 条词条：%s"),
		W == EWeaponTarget::Pistol ? TEXT("初始手枪") : TEXT("小刀"), Slot, *Run.GetAffixSummary(W)));
	SetHint(TEXT("调试：词条已重塑"), 3.f);
	RefreshUI();
}

void ARougeGameMode::PlanEnemyKinds(const FWaveRow& Wave)
{
    EnemyKindPlan.Reset();
    for (int32 Index = 0; Index < Wave.ArcherCount; ++Index) EnemyKindPlan.Add(ERougeEnemyKind::Archer);
    for (int32 Index = 0; Index < Wave.BulwarkCount; ++Index) EnemyKindPlan.Add(ERougeEnemyKind::Bulwark);
    for (int32 Index = 0; Index < Wave.SupportCount; ++Index) EnemyKindPlan.Add(ERougeEnemyKind::Support);
    while (EnemyKindPlan.Num() < Wave.EnemyCount) EnemyKindPlan.Add(ERougeEnemyKind::Melee);
    for (int32 Index = EnemyKindPlan.Num() - 1; Index > 0; --Index)
        EnemyKindPlan.Swap(Index, Run.Rng.RandRange(0, Index));
}

void ARougeGameMode::HealNearbyEnemies(ARougeEnemy* Caster)
{
    if (!IsValid(Caster)) return;
    for (ARougeEnemy* Enemy : ActiveEnemies)
    {
        if (IsValid(Enemy) && Enemy != Caster && !Enemy->IsBoss()
            && FVector::DistSquared(Enemy->GetActorLocation(), Caster->GetActorLocation()) <= FMath::Square(450.f))
            Enemy->Heal(12 + Run.FloorIndex * 2);
    }
}

void ARougeGameMode::ApplySupportDebuff(ARougeEnemy* Caster, int32 Spell)
{
	if (!IsValid(Caster) || Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None) return;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || FVector::DistSquared(Player->GetActorLocation(), Caster->GetActorLocation()) > FMath::Square(750.f)) return;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Caster);
	if (GetWorld()->LineTraceTestByObjectType(Caster->GetActorLocation(), Player->GetActorLocation(),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params)) return;
	if (Spell == 1)
	{
		SupportSlowTime = FMath::Max(SupportSlowTime, 2.f);
		UpdatePlayerMaxWalkSpeed();
	}
	else if (Spell == 2)
	{
		SupportWeakTime = FMath::Max(SupportWeakTime, 2.f);
	}
}

// Boss 召唤物也加入现有敌人列表，供玩家技能和炮台正确索敌。
ARougeEnemy* ARougeGameMode::SpawnBossUnit(const FVector& Location, int32 Archetype, ARougeEnemy* TurretOwner, bool bHeavyTurret)
{
    if (!GetWorld()) return nullptr;
    const auto& T = Core.Tuning;
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(T.EnemyCapsuleRadius + 3, T.EnemyCapsuleHalfHeight);
    for (int32 I = 0; I < 9; ++I)
    {
        const FVector Candidate = Location + FVector::ForwardVector.RotateAngleAxis(45.f*I, FVector::UpVector) * (I == 0 ? 0.f : 110.f);
        if (GetWorld()->OverlapAnyTestByObjectType(Candidate, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), Shape)
            || GetWorld()->OverlapAnyTestByObjectType(Candidate, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), Shape)) continue;
        auto* Unit = GetWorld()->SpawnActor<ARougeEnemy>(ARougeEnemy::StaticClass(), Candidate, FRotator::ZeroRotator);
        if (!Unit) return nullptr;
        if (TurretOwner) Unit->InitHostileTurret(this, TurretOwner, bHeavyTurret);
        else if (Archetype == 0) Unit->InitArchetype(this, ERougeEnemyKind::Melee, 3);
        else Unit->InitDuelist(this, Archetype);
        ActiveEnemies.Add(Unit);
        return Unit;
    }
    return nullptr;
}

void ARougeGameMode::DespawnBossUnit(ARougeEnemy* Unit)
{
    if (!Unit) return;
    ActiveEnemies.Remove(Unit);
    Unit->Destroy();
}

int32 ARougeGameMode::GetBossStage() const
{
    for (const auto& Enemy : ActiveEnemies) if (IsValid(Enemy) && Enemy->IsBoss()) return Enemy->GetBossStage();
    return 0;
}
bool ARougeGameMode::IsBossCoreUnlocked() const
{
    for (const auto& Enemy : ActiveEnemies) if (IsValid(Enemy) && Enemy->IsBoss()) return Enemy->IsCoreUnlocked();
    return false;
}
