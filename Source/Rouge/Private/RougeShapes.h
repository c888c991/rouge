#pragma once

#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace RougeShapes
{
	inline UStaticMeshComponent* Mesh(USceneComponent* Parent, FName Name, const TCHAR* MeshPath, FVector Offset,
		FRotator Rotation, FVector Size, FLinearColor Color)
	{
		AActor* Owner = Parent->GetOwner();
		auto* Part = NewObject<UStaticMeshComponent>(Owner, Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetRelativeLocationAndRotation(Offset, Rotation);
		Part->SetRelativeScale3D(Size / 100.0);
		auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/Materials/M_GreyboxColor.M_GreyboxColor"));
		if (auto* Material = Part->CreateDynamicMaterialInstance(0, Base))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
		Part->RegisterComponent();
		return Part;
	}

	inline UStaticMeshComponent* Box(USceneComponent* Parent, FName Name, FVector Offset,
		FVector Size, FLinearColor Color, float Pitch = 0.f)
	{
		return Mesh(Parent, Name, TEXT("/Engine/BasicShapes/Cube.Cube"), Offset, FRotator(Pitch, 0, 0), Size, Color);
	}

	inline UStaticMeshComponent* Cylinder(USceneComponent* Parent, FName Name, FVector Offset,
		FVector Size, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator)
	{
		return Mesh(Parent, Name, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Offset, Rotation, Size, Color);
	}

	inline UStaticMeshComponent* Sphere(USceneComponent* Parent, FName Name, FVector Offset,
		FVector Size, FLinearColor Color)
	{
		return Mesh(Parent, Name, TEXT("/Engine/BasicShapes/Sphere.Sphere"), Offset, FRotator::ZeroRotator, Size, Color);
	}
}
