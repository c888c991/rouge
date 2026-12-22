#pragma once

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace RougeShapes
{
	inline UStaticMeshComponent* Box(USceneComponent* Parent, FName Name, FVector Offset,
		FVector Size, FLinearColor Color, float Pitch = 0.f)
	{
		AActor* Owner = Parent->GetOwner();
		auto* Part = NewObject<UStaticMeshComponent>(Owner, Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetRelativeLocationAndRotation(Offset, FRotator(Pitch, 0, 0));
		Part->SetRelativeScale3D(Size / 100.0);
		auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/Materials/M_GreyboxColor.M_GreyboxColor"));
		if (auto* Material = Part->CreateDynamicMaterialInstance(0, Base))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
		Part->RegisterComponent();
		return Part;
	}
}
