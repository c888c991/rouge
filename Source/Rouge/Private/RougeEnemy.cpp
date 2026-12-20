#include "RougeEnemy.h"

#include "RougeGameMode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** 引擎自带圆柱（半径 50、高 100） */
	const TCHAR* EnemyMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** 灰盒纯色材质（带 Color 向量参数） */
	const TCHAR* ColorMaterialPath = TEXT("/Game/Greybox/Materials/M_GreyboxColor.M_GreyboxColor");

	/** 敌人占位颜色：亮红 */
	const FLinearColor EnemyColor(0.95f, 0.10f, 0.08f, 1.f);
}

ARougeEnemy::ARougeEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(EnemyMeshPath);
	if (CylinderFinder.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderFinder.Object);
	}

	Mesh->SetMobility(EComponentMobility::Movable);

	// 碰撞：只挡 Visibility（供左键射线命中）与 WorldStatic（供自身移动扫掠被墙/掩体挡住）；
	// 忽略 Pawn / WorldDynamic，避免敌人互相卡死或把玩家顶住。
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
}

void ARougeEnemy::InitEnemy(
	ARougeGameMode* InGameMode,
	int32 InMaxHP,
	float InMoveSpeed,
	int32 InContactDamage,
	float InAttackInterval,
	float InAttackRange,
	float InRadius,
	float InHalfHeight)
{
	GameMode = InGameMode;
	HP = FMath::Max(1, InMaxHP);
	MaxHP = HP;
	MoveSpeed = InMoveSpeed;
	ContactDamage = InContactDamage;
	AttackInterval = FMath::Max(0.05f, InAttackInterval);
	AttackRange = InAttackRange;
	HalfHeight = FMath::Max(1.f, InHalfHeight);
	AttackCooldown = 0.f;
	bDead = false;

	// 圆柱原始半径 50、半高 50 → 缩放到目标半径与半高
	const float Radius = FMath::Max(1.f, InRadius);
	if (Mesh)
	{
		Mesh->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, HalfHeight / 50.f));

		UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, ColorMaterialPath);
		if (BaseMaterial)
		{
			if (!DynamicMaterial)
			{
				DynamicMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			}
			if (DynamicMaterial)
			{
				DynamicMaterial->SetVectorParameterValue(TEXT("Color"), EnemyColor);
				Mesh->SetMaterial(0, DynamicMaterial);
			}
		}
	}
}

void ARougeEnemy::ApplyHit(int32 Damage)
{
	if (bDead)
	{
		return;
	}
	HP -= FMath::Max(0, Damage);
	UE_LOG(LogTemp, Verbose, TEXT("敌人 %s 受击 %d，剩余血量 %d/%d"), *GetName(), Damage, HP, MaxHP);
	if (HP <= 0)
	{
		bDead = true;
		if (ARougeGameMode* GM = GameMode.Get())
		{
			GM->NotifyEnemyKilled(this);
		}
		Destroy();
	}
}

void ARougeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDead)
	{
		return;
	}
	ARougeGameMode* GM = GameMode.Get();
	if (!GM)
	{
		return;
	}
	// 弹窗暂停（六选一/三选一/商店/结算）或非战斗阶段：不移动不攻击
	if (GM->GetOverlay() != ERougeOverlay::None || GM->GetPhase() != ERougePhase::Combat)
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}

	const FVector Loc = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const FVector2D Delta(PlayerLoc.X - Loc.X, PlayerLoc.Y - Loc.Y);
	const float Dist = Delta.Size();

	if (AttackCooldown > 0.f)
	{
		AttackCooldown -= DeltaSeconds;
	}

	// 进入攻击距离：停下并按间隔造成接触伤害
	if (Dist <= AttackRange)
	{
		if (AttackCooldown <= 0.f)
		{
			GM->DamagePlayer(ContactDamage);
			AttackCooldown = AttackInterval;
		}
		return;
	}

	if (Dist > KINDA_SMALL_NUMBER)
	{
		const FVector Dir(Delta.X / Dist, Delta.Y / Dist, 0.f);
		const FVector Step = Dir * MoveSpeed * DeltaSeconds;
		// 分轴移动 + 扫掠：被墙/掩体挡住时可沿墙滑动（M2 占位，M4 换正式寻路）
		AddActorWorldOffset(FVector(Step.X, 0.f, 0.f), true);
		AddActorWorldOffset(FVector(0.f, Step.Y, 0.f), true);
		// 保持贴地高度（不做重力，避免被扫掠推离地面）
		FVector NewLoc = GetActorLocation();
		if (!FMath::IsNearlyEqual(NewLoc.Z, HalfHeight, 0.5f))
		{
			NewLoc.Z = HalfHeight;
			SetActorLocation(NewLoc);
		}
	}
}
