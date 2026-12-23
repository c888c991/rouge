#include "RougeGameMode.h"

#include "RougeEnemy.h"
#include "NavigationSystem.h"
#include "RougeCombat.h"
#include "RougeFeedback.h"
#include "RougeUIWidget.h"
#include "GreyboxBlock.h"
#include "GreyboxCharacter.h"

#include "Engine/World.h"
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
	ResolveLevelAnchors();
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
	if (UIWidget)
	{
		UIWidget->RemoveFromParent();
		UIWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ARougeGameMode::ResolveLevelAnchors()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	bool bFoundShop = false;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A)
		{
			continue;
		}
		if (A->ActorHasTag(FName(TEXT("RougeSpawn_A"))))
		{
			SpawnPoints[0] = A->GetActorLocation();
		}
		else if (A->ActorHasTag(FName(TEXT("RougeSpawn_B"))))
		{
			SpawnPoints[1] = A->GetActorLocation();
		}
		else if (A->ActorHasTag(FName(TEXT("RougeSpawn_C"))))
		{
			SpawnPoints[2] = A->GetActorLocation();
		}
		else if (A->ActorHasTag(TEXT("RougeLift_Cab")))
		{
			LiftCab = Cast<AGreyboxBlock>(A);
		}
		else if (A->ActorHasTag(TEXT("RougeLift_Call")))
		{
			LiftCall = Cast<AGreyboxBlock>(A);
		}
		else if (A->ActorHasTag(TEXT("RougeLift_Left")) || A->ActorHasTag(TEXT("RougeLift_Right")))
		{
			const int32 Door = A->ActorHasTag(TEXT("RougeLift_Left")) ? 0 : 1;
			LiftDoors[Door] = A;
			ClosedDoorCenters[Door] = A->GetActorLocation();
		}
		else if (A->ActorHasTag(FName(TEXT("RougeZone_Shop"))))
		{
			if (const AGreyboxBlock* Block = Cast<AGreyboxBlock>(A))
			{
				ShopZoneCenter = FVector2D(Block->GetActorLocation().X, Block->GetActorLocation().Y);
				ShopZoneHalf = FVector2D(Block->BlockSize.X * 0.5f, Block->BlockSize.Y * 0.5f);
				bFoundShop = true;
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Rouge] 场地锚点：A=(%.0f,%.0f) B=(%.0f,%.0f) C=(%.0f,%.0f) 商店区=%s (%.0f,%.0f)+-(%.0f,%.0f)"),
		SpawnPoints[0].X, SpawnPoints[0].Y, SpawnPoints[1].X, SpawnPoints[1].Y, SpawnPoints[2].X, SpawnPoints[2].Y,
		bFoundShop ? TEXT("已从关卡读取") : TEXT("使用默认值"),
		ShopZoneCenter.X, ShopZoneCenter.Y, ShopZoneHalf.X, ShopZoneHalf.Y);
}

FVector ARougeGameMode::ResolveSpawnLocation(FName SpawnGroup) const
{
	// 刷怪分组名形如 SPG_F01_A / SPG_F02_B / SPG_F05_BOSS：按末尾字母映射到灰盒场地的 A/B/C 三个刷怪口
	// （2F—5F 复用同一灰盒场地，SpawnGroup 的楼层前缀不同但刷怪口复用 A/B/C；BOSS 暂用 A 口，M6 接入正式 Boss 区）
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
	return FVector(SpawnPoints[Index].X, SpawnPoints[Index].Y, 0.f);
}

bool ARougeGameMode::IsPlayerInShopZone() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return false;
	}
	const FVector Loc = Pawn->GetActorLocation();
	return FMath::Abs(Loc.X - ShopZoneCenter.X) <= ShopZoneHalf.X
		&& FMath::Abs(Loc.Y - ShopZoneCenter.Y) <= ShopZoneHalf.Y;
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

	// M3：风险线只在没有弹窗（未暂停）时增长，暂停期间不推进
	if (Overlay == ERougeOverlay::None && Phase != ERougePhase::LiftArrival && !bDeparting)
	{
		HandleRiskTick(DeltaSeconds);
		if (Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission)
		{
			TickFoundry(DeltaSeconds);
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
		Phase = ERougePhase::ShopUnlocked;
		SetHint(FString::Printf(TEXT("本层已清空  +%d 金币"), BaseGold), 3.f);
	}
	RefreshUI();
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
	const float Angle = Run.Rng.FRandRange(0, 2 * PI);
	const float Scatter = Run.Rng.FRandRange(0, T.EnemySpawnScatter);
	const FVector Offset(FMath::Cos(Angle) * Scatter, FMath::Sin(Angle) * Scatter, 0);
	const auto Shape = FCollisionShape::MakeCapsule(T.EnemyCapsuleRadius + 1, T.EnemyCapsuleHalfHeight);
	auto Blocked = [&](const FVector& Point)
	{
		return GetWorld()->OverlapAnyTestByObjectType(Point, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_WorldStatic), Shape);
	};
	if (!Blocked(Loc + Offset)) Loc += Offset;
	else if (Blocked(Loc)) return false;

	auto* Enemy = GetWorld()->SpawnActor<ARougeEnemy>(ARougeEnemy::StaticClass(), Loc, FRotator::ZeroRotator);
	if (!Enemy) return false;
	Enemy->InitEnemy(this, ElitePlan[WaveEnemiesSpawned]);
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

	const FWaveRow* WaveRow = Run.GetWaveRow();
	Run.AddXP(FMath::RoundToInt(Core.Tuning.XpPerKill));
	if (WaveRow)
	{
		Run.AddGold(RougeCombat::RollGold(*WaveRow, Core.Tuning, Run.Rng));
	}

	// 升级：立刻暂停并弹三选一（多次升级按队列逐个弹）
	if (Overlay == ERougeOverlay::None && Run.PendingLevelUps > 0
		&& (Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission))
	{
		OpenDraftFromPending();
	}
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
		}
		if (Remaining > 0) return;
		if (Action == ECombatAction::Swing)
		{
			BeginAction(ECombatAction::Recover, T.KnifeRecovery);
			Strike(Start, Dir);
			return;
		}
		if (Action == ECombatAction::Reload)
		{
			Ammo = T.MagazineSize;
			Feedback->Sound(TEXT("Latch"));
			PublishSkillEvent(TEXT("ReloadCompleted"), nullptr);
			FoundryOnReload();
		}
		BeginAction(ECombatAction::Ready, 0);
	}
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
		BeginAction(ECombatAction::Swing, T.KnifeWindup);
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
	if (HasKnife())
	{
		// 每刀只打中视野内最近且未被掩体遮挡的目标。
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
	}
	else
	{
		GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Dir * T.PistolRange, ECC_Visibility, Params);
	}
	const bool bFirstPistolShot = !HasKnife() && bFoundryFirstShot;
	if (!HasKnife()) bFoundryFirstShot = false;
	if (auto* Enemy = Cast<ARougeEnemy>(Hit.GetActor()))
	{
		HitFlash = T.FeedbackTime;
		const int32 Damage = HasKnife() ? Run.GetKnifeDamage() : Run.GetPistolDamage();
	PublishSkillEvent(HasKnife() ? TEXT("KnifeHit") : TEXT("PistolHit"), Enemy, Damage);
		if (HasKnife() && DetonateHeat(Enemy, true, Damage)) return;
		const int32 PistolLevel = Run.GetSkillLevel(FName(TEXT("RF_PISTOL")));
		if (!HasKnife() && PistolLevel > 0 && Enemy->GetHP() > Damage)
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
		bKill = Enemy->GetHP() <= Damage;
		Feedback->Blood(bKill ? Enemy->GetActorLocation() : Hit.ImpactPoint, Dir, bKill, Enemy->IsElite());
		Enemy->ApplyHit(Damage, Dir);
	}
	else if (!HasKnife() && Hit.bBlockingHit)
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
	if (Overlay != ERougeOverlay::None || Run.PendingLevelUps <= 0)
	{
		return;
	}
	if (!Run.OpenDraft())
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
	if (Run.PendingLevelUps > 0 && Run.OpenDraft())
	{
		// 升级队列还有：继续弹下一个三选一（保持暂停）
		SetOverlay(ERougeOverlay::Draft);
	}
	else
	{
		SetOverlay(ERougeOverlay::None);
	}
}

// =====================================================================
// 商店
// =====================================================================

void ARougeGameMode::EnterLiftArrival()
{
	Phase = ERougePhase::LiftArrival;
	bDeparting = bOpenLift = bLeavingCab = false;
	WaveEnemiesSpawned = WaveEnemiesToSpawn = 0;
	InteractionPrompt = TEXT("[E]  打开电梯门");
	HintMessage.Reset();
	HintTimeLeft = 0.f;
	RefreshUI();
}

void ARougeGameMode::UpdateLiftDoors(float DeltaSeconds)
{
	const float Previous = DoorProgress;
	DoorProgress = FMath::FInterpConstantTo(Previous, bOpenLift ? 1.f : 0.f, DeltaSeconds, 1.6f);
	if (Previous == DoorProgress) return;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (AActor* Door = LiftDoors[Index].Get())
		{
			const double Offset = ClosedDoorCenters[Index].Y - LiftCab->GetActorLocation().Y;
			Door->SetActorLocation(ClosedDoorCenters[Index] + FVector(0, Offset * 2 * DoorProgress, 0));
		}
	}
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
	// The snapshot belongs to the destination floor and includes the previous shop purchases.
	ResetFoundryEncounter();
	SaveFloorCheckpoint();
	EnterLiftArrival();
}

void ARougeGameMode::TickInteraction(float DeltaSeconds)
{
	InteractionPrompt.Reset();
	if (Overlay != ERougeOverlay::None ||
		(Phase != ERougePhase::ShopUnlocked && Phase != ERougePhase::LiftArrival)) return;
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
	const FVector Cab = LiftCab->GetActorLocation();
	const double Threshold = Cab.X + LiftCab->BlockSize.X * .5;
	const double Margin = PC->GetPawn()->GetSimpleCollisionRadius() + 12.;
	const bool bInside = P.X > Cab.X - LiftCab->BlockSize.X * .5 && P.X < Threshold - Margin
		&& FMath::Abs(P.Y - Cab.Y) < LiftCab->BlockSize.Y * .5;
	const bool bOutside = P.X > Threshold + Margin;
	if (Phase == ERougePhase::LiftArrival)
	{
		if (bLeavingCab && !bOutside) { bLeavingCab = false; bOpenLift = true; }
		if (bOpenLift && bOutside) { bLeavingCab = true; bOpenLift = false; }
		if (!bOpenLift && !bLeavingCab && bPressed) bOpenLift = true;
		UpdateLiftDoors(DeltaSeconds);
		if (bLeavingCab && DoorProgress == 0.f)
		{
			bLeavingCab = false;
			StartWave(1);
			return;
		}
		InteractionPrompt = bLeavingCab ? TEXT("电梯门关闭中") :
			bOpenLift ? TEXT("走出电梯，开始战斗") : TEXT("[E]  打开电梯门");
		if (!bOpenLift && !bLeavingCab && HintTimeLeft > 0.f && !HintMessage.IsEmpty())
		{
			InteractionPrompt = HintMessage + TEXT("  ｜  ") + InteractionPrompt;
		}
		return;
	}
	if (bDeparting)
	{
		if (!bInside) { bDeparting = false; bOpenLift = true; }
		UpdateLiftDoors(DeltaSeconds);
		if (bDeparting && DoorProgress == 0.f) AdvanceFloor();
		else if (bDeparting) InteractionPrompt = TEXT("电梯门关闭中");
		return;
	}
	UpdateLiftDoors(DeltaSeconds);
	if (bInside && bOpenLift && DoorProgress == 1.f)
	{
		if (!Core.FloorOrder.IsValidIndex(Run.FloorIndex + 1))
		{
			InteractionPrompt = TEXT("已到达当前试玩终点");
			return;
		}
		InteractionPrompt = TEXT("[E]  前往下一关");
		if (bPressed) { bDeparting = true; bOpenLift = false; }
	}
	else if (LiftCall.IsValid())
	{
		const FVector D = (P - LiftCall->GetActorLocation()).GetAbs();
		if (D.X <= LiftCall->BlockSize.X * .5 && D.Y <= LiftCall->BlockSize.Y * .5)
		{
			InteractionPrompt = bOpenLift ? TEXT("进入电梯后按 E 出发") : TEXT("[E]  呼叫电梯");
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
		const FVector Spawn = LiftCab->GetActorLocation() + FVector(0, 0,
			LiftCab->BlockSize.Z * .5 + Player->GetSimpleCollisionHalfHeight() + 2.);
		const FRotator Facing = LiftCab->GetActorRotation();
		if (Player->TeleportTo(Spawn, Facing))
		{
			Player->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(Facing);
			const int32 RevivesAfterDeath = Run.RevivesRemaining - 1;
			const FFloorCheckpoint& Checkpoint = FloorCheckpoint.GetValue();
			Run = Checkpoint.RunState;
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
	FString Err;
	if (!Run.ApplyDraftCandidate(Index, NAME_None, &Err))
	{
		SetHint(FString::Printf(TEXT("选择失败：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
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
	if (CandIdx == INDEX_NONE || !Run.ApplyDraftCandidate(CandIdx, Options[Index], &Err))
	{
		SetHint(FString::Printf(TEXT("替换失败：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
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
		TEXT("RougeRestart             重新开始本局（重新载入关卡）"),
		TEXT("---- M3 新增 ----"),
		TEXT("RougeRisk                打印风险线 ID / 风险值 / 警告线 / 致命线 / 缓解品"),
		TEXT("RougeSetRisk <值>        设置风险值（可触发警告/致命反馈），例：RougeSetRisk 75"),
		TEXT("RougeBoost               直接给 1 个刷新倾向增幅器（下次刷新生效）"),
		TEXT("RougePity                把保底计数设为间隔，下次升级必触发保底"),
		TEXT("RougeAffix               打印初始手枪/小刀词条、武器改造等级与伤害"),
		TEXT("RougeReroll <武器> <槽>  1=手枪 2=小刀，槽从 1 起；例：RougeReroll 1 1"),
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
	OpenDraftFromPending();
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
