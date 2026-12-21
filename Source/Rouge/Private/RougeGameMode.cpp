#include "RougeGameMode.h"

#include "RougeEnemy.h"
#include "RougeUIWidget.h"
#include "GreyboxBlock.h"
#include "GreyboxCharacter.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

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

	ResolveLevelAnchors();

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

	if (Phase == ERougePhase::Combat)
	{
		if (WaveEnemiesSpawned < WaveEnemiesToSpawn)
		{
			SpawnTimer -= DeltaSeconds;
			if (SpawnTimer <= 0.f)
			{
				SpawnOneEnemy();
				++WaveEnemiesSpawned;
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
	else if (Phase == ERougePhase::ShopUnlocked)
	{
		const bool bInside = IsPlayerInShopZone();
		if (bInside && bShopEntryArmed)
		{
			OpenShopOverlay();
		}
		else if (!bInside)
		{
			bShopEntryArmed = true;
		}
	}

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
	WaveEnemiesToSpawn = WaveRow->EnemyCount;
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
		bShopEntryArmed = !IsPlayerInShopZone();
		SetHint(FString::Printf(TEXT("第 %d 波清空！+%d 金币 ｜ 商店已解锁 → 前往蓝色商店区（SHOP S）"), Run.WaveIndex, BaseGold), 0.f);
	}
	RefreshUI();
}

void ARougeGameMode::SpawnOneEnemy()
{
	UWorld* W = GetWorld();
	const FWaveRow* WaveRow = Run.GetWaveRow();
	if (!W || !WaveRow)
	{
		return;
	}
	const FVector Base = ResolveSpawnLocation(WaveRow->SpawnGroup);
	const float Scatter = FMath::Max(0.f, Core.Tuning.EnemySpawnScatter);
	const float Angle = Run.Rng.FRandRange(0.f, 2.f * PI);
	const float Radius = Run.Rng.FRandRange(0.f, Scatter);
	const float HalfHeight = FMath::Max(1.f, Core.Tuning.EnemyCapsuleHalfHeight);
	const FVector Loc(Base.X + FMath::Cos(Angle) * Radius, Base.Y + FMath::Sin(Angle) * Radius, HalfHeight);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARougeEnemy* Enemy = W->SpawnActor<ARougeEnemy>(ARougeEnemy::StaticClass(), Loc, FRotator::ZeroRotator, Params);
	if (!Enemy)
	{
		LogLine(TEXT("错误：敌人生成失败"));
		return;
	}
	Enemy->InitEnemy(
		this,
		FMath::RoundToInt(Core.Tuning.EnemyMaxHP),
		Core.Tuning.EnemyMoveSpeed,
		FMath::RoundToInt(Core.Tuning.EnemyContactDamage),
		Core.Tuning.EnemyAttackInterval,
		Core.Tuning.EnemyAttackRange,
		Core.Tuning.EnemyCapsuleRadius,
		Core.Tuning.EnemyCapsuleHalfHeight);
	ActiveEnemies.Add(Enemy);
}

void ARougeGameMode::ClearAllEnemies()
{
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
	ActiveEnemies.Remove(Enemy);
	++KillsThisRun;

	const FWaveRow* WaveRow = Run.GetWaveRow();
	Run.AddXP(FMath::RoundToInt(Core.Tuning.XpPerKill));
	if (WaveRow && Run.Rng.FRand() < WaveRow->GoldDropChance)
	{
		Run.AddGold(FMath::RoundToInt(Core.Tuning.EnemyGoldDropAmount));
	}

	// 升级：立刻暂停并弹三选一（多次升级按队列逐个弹）
	if (Overlay == ERougeOverlay::None && Run.PendingLevelUps > 0
		&& (Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission))
	{
		OpenDraftFromPending();
	}
}

void ARougeGameMode::TryPlayerFire(const FVector& Start, const FVector& Dir)
{
	if (Overlay != ERougeOverlay::None || !Core.bValid || Run.IsPlayerDead())
	{
		return;
	}
	if (Phase == ERougePhase::NotStarted || Phase == ERougePhase::GameOver)
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Now = W->GetTimeSeconds();
	if (Now < NextFireTime)
	{
		return;
	}
	NextFireTime = Now + FMath::Max(0.02f, Core.Tuning.PistolFireInterval);

	const FVector End = Start + Dir.GetSafeNormal() * Core.Tuning.PistolRange;
	FCollisionQueryParams Params(FName(TEXT("RougePistolTrace")), false);
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Params.AddIgnoredActor(PlayerPawn);
	}
	FHitResult Hit;
	if (W->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		if (ARougeEnemy* Enemy = Cast<ARougeEnemy>(Hit.GetActor()))
		{
			Enemy->ApplyHit(Run.GetPistolDamage());
		}
	}
}

void ARougeGameMode::DamagePlayer(int32 Amount)
{
	if (Amount <= 0 || Phase == ERougePhase::GameOver)
	{
		return;
	}
	if (Overlay == ERougeOverlay::StarterChooser || Overlay == ERougeOverlay::Death)
	{
		return;
	}
	Run.TakePlayerDamage(Amount);
	if (Run.IsPlayerDead())
	{
		Phase = ERougePhase::GameOver;
		bReplacePickPending = false;
		PendingReplaceSkillId = NAME_None;
		WaveEnemiesToSpawn = 0;
		WaveEnemiesSpawned = 0;
		ClearAllEnemies();
		SetOverlay(ERougeOverlay::Death);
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
		if (Phase == ERougePhase::ShopUnlocked)
		{
			bShopEntryArmed = !IsPlayerInShopZone();
		}
	}
}

// =====================================================================
// 商店
// =====================================================================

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
	Phase = ERougePhase::Combat;
	SetOverlay(ERougeOverlay::None);
	StartWave(1);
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
	if (CandIdx == INDEX_NONE || !Run.ApplyDraftCandidate(CandIdx, Options[Index], &Err))
	{
		SetHint(FString::Printf(TEXT("替换失败：%s"), *Err), 4.f);
		RefreshUI();
		return;
	}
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
	// 玩家此时仍站在商店区内：先走出去再进来，才会触发下一次进店
	bShopEntryArmed = false;
}

void ARougeGameMode::UI_ShopRequestAscend()
{
	if (Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	Run.bAscendConfirmPending = true;
	RefreshUI();
}

void ARougeGameMode::UI_ShopCancelAscend()
{
	if (Overlay != ERougeOverlay::Shop)
	{
		return;
	}
	Run.bAscendConfirmPending = false;
	RefreshUI();
}

void ARougeGameMode::UI_ShopConfirmAscend()
{
	if (Overlay != ERougeOverlay::Shop)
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
		TEXT("RougeAscend              商店里直接确认上楼"),
		TEXT("RougeHurt <伤害>         对玩家造成伤害，例：RougeHurt 100"),
		TEXT("RougeRestart             重新开始本局（重新载入关卡）"),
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
	if (Overlay == ERougeOverlay::StarterChooser || Overlay == ERougeOverlay::Draft || Overlay == ERougeOverlay::Death)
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
			*Core.GetSkillDisplayName(Owned.SkillId), *Owned.SkillId.ToString(), Owned.Level, Owned.Level,
			Run.IsSkillActiveType(Owned.SkillId) ? TEXT("主动") : TEXT("被动")));
	}
	if (Run.Library.Num() == 0)
	{
		LogLine(TEXT("  （空）"));
	}
	LogLine(FString::Printf(TEXT("保底计数：%d/%d ｜ 待处理升级次数：%d ｜ 刷新券累计：%d ｜ 手枪伤害：%d"),
		Run.PityCounter, Core.Growth.PityInterval, Run.PendingLevelUps, Run.PendingBonusRefreshes, Run.GetPistolDamage()));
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
