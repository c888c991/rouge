#include "GreyboxBlock.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** 引擎自带立方体，原始边长 100 cm */
	const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** 灰盒纯色材质（编辑器内生成，带 Color 向量参数） */
	const TCHAR* ColorMaterialPath = TEXT("/Game/Greybox/Materials/M_GreyboxColor.M_GreyboxColor");
}

AGreyboxBlock::AGreyboxBlock()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(CubeMeshPath);
	if (CubeFinder.Succeeded())
	{
		Mesh->SetStaticMesh(CubeFinder.Object);
	}

	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCastShadow(true);
}

void AGreyboxBlock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshBlock();
}

void AGreyboxBlock::BeginPlay()
{
	Super::BeginPlay();
	RefreshBlock();
}

void AGreyboxBlock::RefreshBlock()
{
	if (!Mesh)
	{
		return;
	}

	// Cube 原始边长 100 cm，缩放 = 目标尺寸 / 100
	const FVector SafeSize(
		FMath::Max(BlockSize.X, 1.f),
		FMath::Max(BlockSize.Y, 1.f),
		FMath::Max(BlockSize.Z, 1.f));
	Mesh->SetWorldScale3D(SafeSize / 100.f);

	Mesh->SetCollisionProfileName(bBlockCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	ApplyColor();
}

void AGreyboxBlock::ApplyColor()
{
	if (!Mesh)
	{
		return;
	}

	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, ColorMaterialPath);
	if (!BaseMaterial)
	{
		// 材质资产尚未生成时退回引擎默认材质：颜色不生效，但不影响碰撞与布局
		return;
	}

	if (!DynamicMaterial || DynamicMaterial->Parent != BaseMaterial)
	{
		DynamicMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	}

	if (DynamicMaterial)
	{
		DynamicMaterial->SetVectorParameterValue(TEXT("Color"), BlockColor);
		Mesh->SetMaterial(0, DynamicMaterial);
	}
}
