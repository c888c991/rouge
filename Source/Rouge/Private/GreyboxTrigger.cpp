#include "GreyboxTrigger.h"

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "RougeTuningLibrary.h"

namespace
{
	/** 当前屏幕上的占位提示（Slate 控件，支持中文显示） */
	TSharedPtr<SWidget> GActiveHintWidget;

	void ClearGreyboxHint()
	{
		if (GActiveHintWidget.IsValid())
		{
			if (GEngine && GEngine->GameViewport)
			{
				GEngine->GameViewport->RemoveViewportWidgetContent(GActiveHintWidget.ToSharedRef());
			}
			GActiveHintWidget.Reset();
		}
	}
}

AGreyboxTrigger::AGreyboxTrigger()
{
	PrimaryActorTick.bCanEverTick = false;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	SetRootComponent(TriggerBox);
	TriggerBox->InitBoxExtent(FVector(100.f, 100.f, 100.f));
	TriggerBox->SetCollisionProfileName(TEXT("Trigger"));
	TriggerBox->SetGenerateOverlapEvents(true);
}

void AGreyboxTrigger::BeginPlay()
{
	Super::BeginPlay();
	TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AGreyboxTrigger::OnOverlapBegin);
}

void AGreyboxTrigger::OnOverlapBegin(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!OtherActor || !OtherActor->IsA<ACharacter>())
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("灰盒触发区 %s：%s"), *GetName(), *HintText);

	// M2：上楼已改为层末商店界面内「确认上楼」，楼梯顶触发区不再弹占位提示（HintText 留空即只记日志）
	if (HintText.IsEmpty())
	{
		return;
	}

	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}

	ClearGreyboxHint();

	// 顶部居中的占位文字条（Slate 文本块，自带中文字体回退）
	TSharedRef<SWidget> HintWidget = SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 140.f, 0.f, 0.f))
		[
			SNew(SBorder)
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
			.Padding(FMargin(32.f, 14.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(HintText))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 44))
				.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.95f, 0.35f, 1.f)))
				.ShadowOffset(FVector2D(2.f, 2.f))
			]
		];

	GActiveHintWidget = HintWidget;
	GEngine->GameViewport->AddViewportWidgetContent(HintWidget, 100);
	UE_LOG(LogTemp, Display, TEXT("灰盒提示已加入视口：%s"), *HintText);

	if (UWorld* World = GetWorld())
	{
		const float Duration = FMath::Max(URougeTuningLibrary::GetGreyboxTuning(this).HintDuration, 0.1f);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(
			Handle,
			FTimerDelegate::CreateLambda([]() { ClearGreyboxHint(); }),
			Duration,
			false);
	}
}
