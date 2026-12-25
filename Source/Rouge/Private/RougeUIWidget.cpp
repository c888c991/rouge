#include "RougeUIWidget.h"

#include "RougeGameMode.h"
#include "RougeCore.h"
#include "RougeTurret.h"
#include "RougeEnemy.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Kismet/GameplayStatics.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/ProgressBar.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/ScaleBox.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

namespace
{
	// ---- 占位界面的配色与字号（全部只影响观感，不含任何规则数值） ----
	const FLinearColor ColTitle(1.f, 0.93f, 0.55f, 1.f);
	const FLinearColor ColText(0.96f, 0.96f, 0.96f, 1.f);
	const FLinearColor ColDim(0.72f, 0.77f, 0.84f, 1.f);
	const FLinearColor ColOk(0.50f, 0.95f, 0.55f, 1.f);
	const FLinearColor ColWarn(1.f, 0.80f, 0.35f, 1.f);
	const FLinearColor ColBad(1.f, 0.48f, 0.42f, 1.f);

	const FLinearColor BtnBlue(0.14f, 0.34f, 0.66f, 1.f);
	const FLinearColor BtnGreen(0.12f, 0.46f, 0.22f, 1.f);
	const FLinearColor BtnGold(0.55f, 0.40f, 0.08f, 1.f);
	const FLinearColor BtnRed(0.58f, 0.16f, 0.14f, 1.f);
	const FLinearColor BtnGray(0.24f, 0.26f, 0.30f, 1.f);
}

// =====================================================================
// 初始化与静态界面骨架
// =====================================================================

void URougeUIWidget::InitForGameMode(ARougeGameMode* InGameMode)
{
	GameMode = InGameMode;
	bLibraryVisible = false;
	CachedHint.Reset();
	BuildStaticUI();
}

UTextBlock* URougeUIWidget::MakeText(const FString& Str, int32 FontSize, const FLinearColor& Color, bool bBold, bool bCenter)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(Str));
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (bCenter)
	{
		Text->SetJustification(ETextJustify::Center);
	}
	return Text;
}

UButton* URougeUIWidget::MakeButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(BgColor);

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);
	Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UTextBlock* Text = MakeText(Label, FontSize, bEnabled ? FLinearColor::White : FLinearColor(0.72f, 0.72f, 0.72f, 1.f), true, true);
    Text->SetWrapTextAt(FMath::Max(40.f,Width-24.f));
	if (USizeBoxSlot* BoxSlot = Cast<USizeBoxSlot>(Box->SetContent(Text)))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
		BoxSlot->SetPadding(FMargin(8.f, 2.f));
	}
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Button->SetContent(Box)))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		ButtonSlot->SetPadding(FMargin(4.f, 3.f));
	}
	Button->SetIsEnabled(bEnabled);
	return Button;
}

UBorder* URougeUIWidget::MakeTextPanel(const FString& InitialText, int32 FontSize, const FLinearColor& Color, bool bBold, const FLinearColor& BgColor)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Border->SetBrushColor(BgColor);
	Border->SetPadding(FMargin(24.f, 10.f));
	Border->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Border->SetContent(MakeText(InitialText, FontSize, Color, bBold, true));
	return Border;
}

template <typename TWidget>
TWidget* URougeUIWidget::AddModalWidget(TWidget* Widget, float PaddingTop)
{
	if (UVerticalBoxSlot* PanelSlot = ModalContent->AddChildToVerticalBox(Widget))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
		PanelSlot->SetPadding(FMargin(0.f, PaddingTop, 0.f, 0.f));
	}
	return Widget;
}

UTextBlock* URougeUIWidget::AddModalText(const FString& Str, int32 FontSize, const FLinearColor& Color, float PaddingTop, bool bBold, bool bCenter)
{
    UTextBlock* Text = MakeText(Str, FontSize, Color, bBold, bCenter);
    float ViewWidth = UWidgetLayoutLibrary::GetViewportSize(this).X / FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this));
    if (ViewWidth < 400.f) ViewWidth = 1600.f;
    Text->SetWrapTextAt(FMath::Clamp(ViewWidth-100.f,200.f,900.f));
    return AddModalWidget(Text, PaddingTop);
}

UButton* URougeUIWidget::AddModalButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor, float PaddingTop)
{
	return AddModalWidget(MakeButton(Label, FontSize, Width, Height, bEnabled, BgColor), PaddingTop);
}

void URougeUIWidget::BuildStaticUI()
{
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// ---- 左上角常显 HUD ----
	HudBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HudBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.52f));
	HudBorder->SetPadding(FMargin(18.f, 12.f));
	HudBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UVerticalBox* HudBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	HudBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	HudLine1 = MakeText(TEXT(""), 26, ColText, true);
	HudLine2 = MakeText(TEXT(""), 24, ColTitle, true);
	HudLine3 = MakeText(TEXT(""), 22, ColDim, true);
	HudLine4 = MakeText(TEXT(""), 20, ColDim, true);
	HudStatus = MakeText(TEXT(""), 24, ColOk, true);
    for (UTextBlock* Line : {HudLine1.Get(),HudLine2.Get(),HudLine3.Get(),HudLine4.Get(),HudStatus.Get()})
        Line->SetWrapTextAt(480.f);
	auto AddHudLine = [HudBox](UTextBlock* Line, float TopPad)
	{
		if (UVerticalBoxSlot* S = HudBox->AddChildToVerticalBox(Line))
		{
			S->SetHorizontalAlignment(HAlign_Left);
			S->SetPadding(FMargin(0.f, TopPad, 0.f, 0.f));
		}
	};
	AddHudLine(HudLine1, 0.f);
	AddHudLine(HudLine2, 6.f);
    ExperienceBar = WidgetTree->ConstructWidget<UProgressBar>();
    ExperienceBar->SetFillColorAndOpacity(ColTitle);
    auto* XpSize = WidgetTree->ConstructWidget<USizeBox>();
    XpSize->SetWidthOverride(260.f);
    XpSize->SetHeightOverride(7.f);
    XpSize->SetContent(ExperienceBar);
    if (auto* S = HudBox->AddChildToVerticalBox(XpSize)) S->SetPadding(FMargin(0,5,0,0));
	AddHudLine(HudLine3, 6.f);
	AddHudLine(HudLine4, 6.f);
	AddHudLine(HudStatus, 6.f);
	HudBorder->SetContent(HudBox);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HudBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.f, 0.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
		PanelSlot->SetPosition(FVector2D(20.f, 16.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(0);
	}

	// ---- M3：风险警告时的屏幕边缘色块（四条窄带，占位反馈，不做正式特效） ----
	auto AddRiskEdge = [this](const FAnchors& Anchors, const FMargin& Offsets) -> UBorder*
	{
		UBorder* Edge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Edge->SetBrushColor(FLinearColor(0.85f, 0.08f, 0.06f, 0.55f));
		Edge->SetVisibility(ESlateVisibility::Collapsed);
		Edge->SetPadding(FMargin(0.f));
		if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Edge))
		{
			S->SetAnchors(Anchors);
			S->SetOffsets(Offsets);
			S->SetZOrder(8);
		}
		return Edge;
	};
	RiskEdgeTop = AddRiskEdge(FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 0.f, 0.f, 16.f));
	RiskEdgeBottom = AddRiskEdge(FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0.f, -16.f, 0.f, 16.f));
	RiskEdgeLeft = AddRiskEdge(FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(0.f, 0.f, 16.f, 0.f));
	RiskEdgeRight = AddRiskEdge(FAnchors(1.f, 0.f, 1.f, 1.f), FMargin(-16.f, 0.f, 16.f, 0.f));

	// ---- 顶部提示条（波次开始 / 商店解锁 / 调试反馈） ----
	HintBorder = MakeTextPanel(TEXT(""), 34, ColTitle, true, FLinearColor(0.f, 0.f, 0.f, 0.68f));
	HintBorder->SetPadding(FMargin(30.f, 10.f));
	HintText = Cast<UTextBlock>(HintBorder->GetContent());
    if (HintText) HintText->SetWrapTextAt(600.f);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HintBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.f));
		PanelSlot->SetPosition(FVector2D(0.f, 196.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(6);
	}
	HintBorder->SetVisibility(ESlateVisibility::Collapsed);

	Reticle = MakeText(TEXT("+"), 30, ColText, true);
	WeaponText = MakeText(TEXT(""), 24, ColText, true);
	for (UTextBlock* Label : {Reticle.Get(), WeaponText.Get()})
	{
		Label->SetShadowOffset(FVector2D(1,1));
		Label->SetShadowColorAndOpacity(FLinearColor::Black);
		auto* PanelSlot = RootCanvas->AddChildToCanvas(Label);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetAnchors(FAnchors(.5f, Label == Reticle ? .5f : 1.f));
		PanelSlot->SetAlignment(FVector2D(.5,.5));
		PanelSlot->SetPosition(FVector2D(0, Label == Reticle ? 0 : -88));
	}
	// ---- 底部操作说明 ----
	UBorder* HelpBorder = MakeTextPanel(
		TEXT("WASD 移动 ｜ 鼠标转向 ｜ 空格跳跃 ｜ 1 手枪  2 小刀 ｜ 左键攻击 ｜ R 换弹 ｜ Tab 技能 / 升级"),
		20, ColDim, false, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	HelpBorder->SetPadding(FMargin(20.f, 7.f));
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HelpBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(0.f, -14.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(2);
	}

	// ---- 右上角技能库列表（Tab 开关） ----
	LibraryBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	LibraryBorder->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.90f));
	LibraryBorder->SetPadding(FMargin(18.f, 14.f));
	LibraryBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UVerticalBox* LibBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* S = LibBox->AddChildToVerticalBox(MakeText(TEXT("技能库（按 Tab 关闭）"), 28, ColTitle, true)))
	{
		S->SetHorizontalAlignment(HAlign_Left);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	USizeBox* ScrollSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ScrollSize->SetWidthOverride(520.f);
	ScrollSize->SetHeightOverride(500.f);
	LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ScrollSize->SetContent(LibraryScroll);
	if (UVerticalBoxSlot* S = LibBox->AddChildToVerticalBox(ScrollSize))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}
	LibraryBorder->SetContent(LibBox);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(LibraryBorder))
	{
		PanelSlot->SetAnchors(FAnchors(1.f, 0.f));
		PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
		PanelSlot->SetPosition(FVector2D(-20.f, 16.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(4);
	}
	LibraryBorder->SetVisibility(ESlateVisibility::Collapsed);

	// ---- 全屏弹窗层（遮罩 + 居中内容） ----
	ModalRoot = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.74f));
	if (UOverlaySlot* S = ModalRoot->AddChildToOverlay(Dim))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
    // 弹窗内容可滚动，长说明和小窗口仍可访问底部按钮。
    UScrollBox* ModalScroll = WidgetTree->ConstructWidget<UScrollBox>();
    if (auto* S = ModalRoot->AddChildToOverlay(ModalScroll))
    {
        S->SetHorizontalAlignment(HAlign_Fill);
        S->SetVerticalAlignment(VAlign_Fill);
        S->SetPadding(FMargin(24.f));
    }
    ModalContent = WidgetTree->ConstructWidget<UVerticalBox>();
    if (auto* S = Cast<UScrollBoxSlot>(ModalScroll->AddChild(ModalContent)))
    {
        S->SetHorizontalAlignment(HAlign_Center);
        S->SetPadding(FMargin(12.f,24.f));
    }

	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(ModalRoot))
	{
		PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
		PanelSlot->SetOffsets(FMargin(0.f));
		PanelSlot->SetZOrder(20);
	}
	ModalRoot->SetVisibility(ESlateVisibility::Collapsed);

	// ---- 炮台头顶血条池（世界空间投影；哨戒 2 座 + 火力支援 1 座 + 1 余量）----
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Back->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Back->SetPadding(FMargin(2.f));
		Back->SetVisibility(ESlateVisibility::Collapsed);

		UOverlay* BarOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		BarOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		USizeBox* FillSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		FillSize->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillSize->SetHeightOverride(8.f);
		FillSize->SetWidthOverride(80.f);
		UBorder* Fill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Fill->SetBrushColor(FLinearColor(.12f, .85f, 1.f, 1.f));
		Fill->SetPadding(FMargin(0.f));
		Fill->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillSize->SetContent(Fill);
		if (UOverlaySlot* S = BarOverlay->AddChildToOverlay(FillSize))
		{
			S->SetHorizontalAlignment(HAlign_Left);
			S->SetVerticalAlignment(VAlign_Fill);
		}
		Back->SetContent(BarOverlay);
		if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Back))
		{
			PanelSlot->SetAnchors(FAnchors(0.f, 0.f));
			PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PanelSlot->SetSize(FVector2D(84.f, 12.f));
			PanelSlot->SetAutoSize(false);
			PanelSlot->SetZOrder(5);
		}
		TurretBarBacks.Add(Back);
		TurretBarFillSizes.Add(FillSize);
		TurretBarFills.Add(Fill);
	}
    // 召唤者名称、流派徽记和血条复用三个控件。
    static const ANSICHAR* IconRows[6][8] = {
        {"...#....","...##...","..###...","..####..",".#####..",".##.##..",".#####..","..###..."},
        {"....##..","...##...","..###...","..#####.","....##..","...##...","..##....",".##....."},
        {"..####..",".######.",".##..##.",".######.",".##..##.",".######.","..####..","..#..#.."},
        {"......#.","..#####.","..#.....",".######.",".......#","..#####.","......#.","..###..."},
        {"..#..#..",".######.","###..###",".##..##.",".##..##.","###..###",".######.","..#..#.."},
        {"...##...","..####..",".##..##.","##.##.##","##.##.##",".##..##.","..####..","...##..."}
    };
    for (int32 Type=0; Type<6; ++Type)
    {
        UTexture2D* Texture = UTexture2D::CreateTransient(8,8,PF_B8G8R8A8);
        if (!Texture) { DuelistIconTextures.Add(nullptr); continue; }
        Texture->NeverStream = true;
        Texture->Filter = TF_Nearest;
        auto& Bulk = Texture->GetPlatformData()->Mips[0].BulkData;
        FColor* Pixels = static_cast<FColor*>(Bulk.Lock(LOCK_READ_WRITE));
        for (int32 Y=0; Y<8; ++Y)
            for (int32 X=0; X<8; ++X)
                Pixels[Y*8+X] = IconRows[Type][Y][X] == '#' ? FColor::White : FColor(0,0,0,0);
        Bulk.Unlock();
        Texture->UpdateResource();
        DuelistIconTextures.Add(Texture);
    }
    for (int32 I=0; I<3; ++I)
    {
        auto* Back = WidgetTree->ConstructWidget<UBorder>();
        Back->SetBrushColor(FLinearColor(.015f,.025f,.04f,.9f));
        Back->SetPadding(FMargin(5,3));
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        auto* Icon = WidgetTree->ConstructWidget<UBorder>();
        Icon->SetPadding(FMargin(3,0));
        auto* IconSize = WidgetTree->ConstructWidget<USizeBox>();
        IconSize->SetWidthOverride(20);
        IconSize->SetHeightOverride(20);
        auto* Image = WidgetTree->ConstructWidget<UImage>();
        IconSize->SetContent(Image);
        Icon->SetContent(IconSize);
        Row->AddChildToHorizontalBox(Icon);
        auto* Name = MakeText(TEXT(""),16,FLinearColor::White,true);
        if (auto* S = Row->AddChildToHorizontalBox(Name)) S->SetPadding(FMargin(6,0,0,0));
        Column->AddChildToVerticalBox(Row);
        auto* Bar = WidgetTree->ConstructWidget<UOverlay>();
        auto* BarBack = WidgetTree->ConstructWidget<UBorder>();
        BarBack->SetBrushColor(FLinearColor(.09f,.11f,.15f,1));
        BarBack->SetPadding(FMargin(0));
        auto* BarSize = WidgetTree->ConstructWidget<USizeBox>();
        BarSize->SetHeightOverride(7);
        BarSize->SetWidthOverride(132);
        BarSize->SetContent(BarBack);
        Bar->AddChildToOverlay(BarSize);
        auto* FillSize = WidgetTree->ConstructWidget<USizeBox>();
        FillSize->SetHeightOverride(7);
        FillSize->SetWidthOverride(132);
        auto* Fill = WidgetTree->ConstructWidget<UBorder>();
        Fill->SetPadding(FMargin(0));
        FillSize->SetContent(Fill);
        if (auto* S = Bar->AddChildToOverlay(FillSize)) S->SetHorizontalAlignment(HAlign_Left);
        if (auto* S = Column->AddChildToVerticalBox(Bar)) S->SetPadding(FMargin(0,4,0,0));
        Back->SetContent(Column);
        Back->SetVisibility(ESlateVisibility::Collapsed);
        if (auto* S = RootCanvas->AddChildToCanvas(Back))
        {
            S->SetAnchors(FAnchors(0,0));
            S->SetAlignment(FVector2D(.5f,1.f));
            S->SetSize(FVector2D(148,38));
            S->SetZOrder(6);
        }
        DuelistLabelBacks.Add(Back); DuelistLabelNames.Add(Name);
        DuelistLabelIcons.Add(Icon); DuelistLabelImages.Add(Image);
        DuelistLabelFillSizes.Add(FillSize); DuelistLabelFills.Add(Fill);
    }

}

// =====================================================================
// 刷新入口
// =====================================================================

void URougeUIWidget::RefreshUI()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM || !RootCanvas || !ModalRoot || !ModalContent)
	{
		return;
	}

	const ERougeOverlay Ov = GM->GetOverlay();
    if (Ov != ERougeOverlay::Draft)
        for (int32 I=0; I<3; ++I) { bDraftDetails[I] = false; DraftDetailIds[I] = NAME_None; }
	ModalContent->ClearChildren();
	if (Ov == ERougeOverlay::None)
	{
		ModalRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		ModalRoot->SetVisibility(ESlateVisibility::Visible);
		switch (Ov)
		{
		case ERougeOverlay::StarterChooser: BuildStarterModal(); break;
		case ERougeOverlay::Draft: BuildDraftModal(); break;
		case ERougeOverlay::Shop: BuildShopModal(); break;
		case ERougeOverlay::AffixReroll: BuildAffixRerollModal(); break;
		case ERougeOverlay::Victory: BuildVictoryModal(); break;
		case ERougeOverlay::Death: BuildDeathModal(); break;
		default: break;
		}
	}

	RefreshLibraryPanel();
	UpdateHudTexts();
}

void URougeUIWidget::ToggleLibraryPanel()
{
	bLibraryVisible = !bLibraryVisible;
	RefreshLibraryPanel();
	UpdateHudTexts();
}

FString URougeUIWidget::GetCategoryName(EShopCategory Category)
{
	switch (Category)
	{
	case EShopCategory::RiskMitigation: return TEXT("风险缓解品");
	case EShopCategory::RefreshTicket: return TEXT("技能刷新券");
	case EShopCategory::PassiveSlot: return TEXT("被动技能槽扩展");
	case EShopCategory::AffixReroll: return TEXT("武器词条重塑");
	case EShopCategory::StatBoost: return TEXT("通用强化");
	case EShopCategory::RefreshBoost: return TEXT("刷新倾向增幅器");
	case EShopCategory::Revive: return TEXT("重生补给");
	case EShopCategory::Heal: return TEXT("医疗补给");
	default: return TEXT("未知类别");
	}
}

// =====================================================================
// HUD 与技能库列表
// =====================================================================

void URougeUIWidget::UpdateHudTexts()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM || !HudLine1)
	{
		return;
	}
	const FRougeRun& Run = GM->GetRun();
	const FRougeCore& Core = GM->GetCore();
	const ERougePhase Phase = GM->GetPhase();
	const ERougeOverlay Ov = GM->GetOverlay();
	const auto AimVisibility = Ov == ERougeOverlay::None ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	Reticle->SetVisibility(AimVisibility);
	WeaponText->SetVisibility(AimVisibility);
	Reticle->SetText(FText::FromString(GM->HitTarget() ? TEXT("×") : TEXT("+")));
	const float Bloom = GM->GetAction() == ECombatAction::Shot ? 1.f - GM->ActionProgress() : 0.f;
	Reticle->SetRenderScale(FVector2D(1.f + .42f * Bloom + (GM->KilledTarget() ? .55f : 0.f)));
	Reticle->SetColorAndOpacity(FSlateColor(GM->KilledTarget() ? FLinearColor(1,.17,.03) : GM->HitTarget() ? ColOk : ColText));
	// M5.6 武器大师：持枪时显示当前枪械、独立弹药池与下一发回复进度；初始手枪/小刀沿用原显示
	const int32 WMAmmo = GM->GetWMAmmo();
	FString WeaponLabel;
	if (WMAmmo >= 0)
	{
		const TCHAR* Name = TEXT("AK 突击步枪");
		switch (GM->GetWMGun())
		{
		case EWMGun::AA12: Name = TEXT("AA12 霰弹枪"); break;
		case EWMGun::AWP: Name = TEXT("AWP 狙击枪"); break;
		default: break;
		}
		const int32 Steps = FMath::RoundToInt(GM->GetWMRegenProgress() * 10.f);
		FString Bar;
		for (int32 I = 0; I < 10; ++I) Bar += I < Steps ? TEXT("|") : TEXT(".");
		// 主弹夹/备用弹夹合并显示为一个分数：当前主弹夹 / 当前备用弹夹
		WeaponLabel = FString::Printf(TEXT("%s  %d/%d  回复[%s]"),
			Name, WMAmmo, GM->GetWMReserve(), *Bar);
	}
	else
	{
		WeaponLabel = GM->HasKnife() ? FString(GM->HasWindSkill() ? TEXT("太刀") : TEXT("小刀")) :
			FString::Printf(TEXT("手枪  %d / %d"), GM->GetAmmo(), Core.Tuning.MagazineSize);
	}
	switch (GM->GetAction())
	{
	case ECombatAction::Swap: WeaponLabel += TEXT("   切换中"); break;
	case ECombatAction::Reload: WeaponLabel += TEXT("   换弹中"); break;
	case ECombatAction::Swing: WeaponLabel += TEXT("   挥砍"); break;
	case ECombatAction::Recover:
	case ECombatAction::Shot: WeaponLabel += TEXT("   恢复中"); break;
	default:
		if (WMAmmo >= 0)
		{
			const int32 WMReserve = GM->GetWMReserve();
			if (WMAmmo == 0) WeaponLabel += WMReserve > 0 ? TEXT("   开火自动换弹 / R") : TEXT("   弹药回复中");
			else if (WMAmmo < GM->GetWMAmmoCap() && WMReserve > 0) WeaponLabel += TEXT("   R 换弹");
			else WeaponLabel += TEXT("   就绪");
		}
		else WeaponLabel += !GM->HasKnife() && !GM->GetAmmo() ? TEXT("   R 换弹") : TEXT("   就绪");
		break;
	}
	if (GM->KilledTarget()) WeaponLabel += TEXT("   击杀");
	if (GM->TookDamage()) WeaponLabel += TEXT("   受伤");
	WeaponText->SetColorAndOpacity(FSlateColor(GM->TookDamage() ? FLinearColor(1,.12,.08) : ColText));
	WeaponText->SetText(FText::FromString(WeaponLabel));

	if (!Core.bValid)
	{
		HudLine1->SetText(FText::FromString(TEXT("配置表加载失败：请查看 Output Log")));
		HudLine2->SetText(FText::FromString(TEXT("需要 /Game/Data 下的 8 张正式表与 DT_GreyboxTuning")));
		HudLine3->SetText(FText::FromString(TEXT("")));
		if (HudLine4) { HudLine4->SetText(FText::FromString(TEXT(""))); }
		HudStatus->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		const FName FloorId = Run.GetFloorId();
		FString WaveInfo;
		switch (Phase)
		{
		case ERougePhase::NotStarted:
			WaveInfo = TEXT("等待开局六选一");
			break;
		case ERougePhase::Combat:
			WaveInfo = FString::Printf(TEXT("剩余敌人 %d（已刷出 %d/%d）"),
				GM->GetAliveEnemyCount(), GM->GetWaveEnemiesSpawned(), GM->GetWaveEnemiesToSpawn());
			break;
		case ERougePhase::LiftArrival:
			WaveInfo = TEXT("已到站");
			break;
		case ERougePhase::Intermission:
			WaveInfo = TEXT("整备中");
			break;
		case ERougePhase::ShopUnlocked:
			WaveInfo = GM->IsLiftDeparting() ? TEXT("电梯转场") : TEXT("波次全部清空");
			break;
		case ERougePhase::BossCleared:
			WaveInfo = TEXT("地下设施已清空");
			break;
		case ERougePhase::RoofEvacuation:
			WaveInfo = TEXT("直升机正在接近");
			break;
		case ERougePhase::Victory:
			WaveInfo = TEXT("已撤离");
			break;
		case ERougePhase::GameOver:
			WaveInfo = TEXT("已阵亡");
			break;
		}
		if (GM->GetBossMaxHP() > 0)
        {
            WaveInfo = FString::Printf(TEXT("Boss %d/%d ｜ 阶段 %d/3"), GM->GetBossHP(), GM->GetBossMaxHP(), GM->GetBossStage());
            if (GM->GetBossStage() == 3) WaveInfo += GM->IsBossCoreUnlocked() ? TEXT(" ｜ 核心可攻击") : TEXT(" ｜ 击败召唤者以解除保护");
        }
        HudLine1->SetText(FText::FromString(FString::Printf(TEXT("%s ｜ %d/%d 波 ｜ %s"),
            *Core.GetFloorDisplayName(FloorId),Run.WaveIndex,Run.GetWaveCount(),*WaveInfo)));
        HudLine2->SetText(FText::FromString(FString::Printf(TEXT("生命 %d/%d ｜ 金币 %d ｜ Lv%d"),
            Run.PlayerHP,Run.GetPlayerMaxHP(),Run.Gold,Run.Level)));
        if (ExperienceBar) ExperienceBar->SetPercent(FMath::Clamp(float(Run.XP)/FMath::Max(1,Run.GetXPToNextLevel()),0.f,1.f));
        HudLine3->SetText(FText::FromString(GM->GetActiveSkillStatus()));
        HudLine3->SetVisibility(GM->GetActiveSkillStatus().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
        FString SkillStatus = GM->GetWindStatus();
        if (SkillStatus.IsEmpty()) SkillStatus = GM->GetThunderStatus();
        if (SkillStatus.IsEmpty()) SkillStatus = GM->GetMachinistStatus();
        if (const FRiskLineRow* Risk = Run.GetActiveRiskLine())
        {
            if (Run.IsRiskWarning())
                SkillStatus = FString::Printf(TEXT("风险 %.0f/%.0f"),Run.RiskValue,Risk->MaxValue);
        }
        HudLine4->SetText(FText::FromString(SkillStatus));
        HudLine4->SetVisibility(SkillStatus.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

		FString Status;
		FLinearColor StatusColor = ColOk;
		if (Phase == ERougePhase::BossCleared)
		{
			Status = GM->IsEscapeLiftActive()
				? TEXT("B1 备用电梯已开放，前往呼叫撤离")
				: TEXT("Boss 已击败，备用电梯正在启动");
		}
		else if (Phase == ERougePhase::ShopUnlocked && Ov == ERougeOverlay::None && !GM->IsLiftDeparting())
		{
			Status = GM->HasLift() ? TEXT("清场完成  ｜  蓝色商店可补给，绿色电梯可出发") : TEXT("到蓝色商店区按 E 进店");
		}
		else if (Phase == ERougePhase::Intermission)
		{
            Status = FString::Printf(TEXT("下一波 %.1f 秒后开始…"), FMath::Max(0.f, GM->GetIntermissionRemaining()));
			StatusColor = ColWarn;
		}
        if (Ov == ERougeOverlay::None && (Run.PendingLevelUps > 0 || Run.Draft.bActive)
            && (Phase == ERougePhase::Combat || Phase == ERougePhase::Intermission
                || Phase == ERougePhase::ShopUnlocked || Phase == ERougePhase::BossCleared))
        {
            if (!Status.IsEmpty()) Status += TEXT("\n");
            Status += FString::Printf(TEXT("升级可用 · 按 Tab 选择（%d）"),Run.PendingLevelUps + (Run.Draft.bActive ? 1 : 0));
            StatusColor = ColWarn;
        }
		HudStatus->SetColorAndOpacity(FSlateColor(StatusColor));
		HudStatus->SetText(FText::FromString(Status));
		HudStatus->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	// 顶部提示条：只在没有弹窗时显示（弹窗打开时让位给弹窗标题，避免与 HUD / 弹窗内容重叠）
	const bool bFault = GM->IsFaultTravel();
	HudBorder->SetVisibility(bFault ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* HintSlot = Cast<UCanvasPanelSlot>(HintBorder->Slot))
	{
		HintSlot->SetAnchors(bFault ? FAnchors(.5f, .72f) : FAnchors(.5f, 0.f));
		HintSlot->SetAlignment(FVector2D(.5f, bFault ? .5f : 0.f));
		HintSlot->SetPosition(bFault ? FVector2D::ZeroVector : FVector2D(0.f, 196.f));
	}
	HintBorder->SetBrushColor(bFault ? FLinearColor(.22f,.025f,.008f,.9f) : FLinearColor(0.f,0.f,0.f,.68f));
	FString Hint = bFault ? FString::Printf(TEXT("电梯失控  |  %s"), *GM->GetFaultReadout()) : GM->GetHintMessage();
	const FString SupportStatus = GM->GetSupportStatus();
	if (!bFault && !SupportStatus.IsEmpty())
	{
		if (!Hint.IsEmpty()) Hint += TEXT("  |  ");
		Hint += SupportStatus;
	}
	if (Hint != CachedHint)
	{
		CachedHint = Hint;
		HintText->SetText(FText::FromString(Hint));
	}
	const bool bShowHint = Ov == ERougeOverlay::None && !Hint.IsEmpty();
	HintBorder->SetVisibility(bShowHint ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	// 技能库列表：展开且没有弹窗时显示
	if (LibraryBorder)
	{
		const bool bShow = bLibraryVisible && Ov == ERougeOverlay::None;
		LibraryBorder->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	// M3：风险达到警告线时显示屏幕边缘红色窄带（占位反馈，弹窗打开时让位给弹窗）
	const bool bShowRiskEdge = Ov == ERougeOverlay::None && (bFault || GM->GetRun().IsRiskWarning());
	auto SetEdge = [bShowRiskEdge, bFault](UBorder* B)
	{
		if (B)
		{
			B->SetBrushColor(bFault ? FLinearColor(1.f,.18f,.025f,.8f) : FLinearColor(.85f,.08f,.06f,.55f));
			B->SetVisibility(bShowRiskEdge ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	};
	SetEdge(RiskEdgeTop);
	SetEdge(RiskEdgeBottom);
	SetEdge(RiskEdgeLeft);
	SetEdge(RiskEdgeRight);

	UpdateTurretHealthBars();
    UpdateDuelistLabels();
}

void URougeUIWidget::UpdateTurretHealthBars()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM || TurretBarBacks.Num() == 0)
	{
		return;
	}
	const ERougeOverlay Ov = GM->GetOverlay();
	const ERougePhase Phase = GM->GetPhase();
	const bool bAllow = Ov == ERougeOverlay::None && Phase != ERougePhase::NotStarted && Phase != ERougePhase::GameOver;
	APlayerController* PC = GetOwningPlayer();
	int32 Used = 0;
	if (bAllow && PC)
	{
		// ProjectWorldToScreen 返回的是视口像素坐标；UMG 画布使用局部坐标，需除以 DPI 缩放
		const float DpiScale = FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this));
		int32 ViewX = 0;
		int32 ViewY = 0;
		PC->GetViewportSize(ViewX, ViewY);
		auto AddBar = [&](ARougeTurret* Turret)
		{
			if (!IsValid(Turret) || Used >= TurretBarBacks.Num())
			{
				return;
			}
			FVector2D Screen;
			if (!UGameplayStatics::ProjectWorldToScreen(PC, Turret->GetHealthBarAnchor(), Screen))
			{
				return;
			}
			if (ViewX > 0 && ViewY > 0 && (Screen.X < -24.0 || Screen.Y < -24.0 || Screen.X > ViewX + 24.0 || Screen.Y > ViewY + 24.0))
			{
				return;
			}
			UBorder* Back = TurretBarBacks[Used];
			USizeBox* FillSize = TurretBarFillSizes[Used];
			UBorder* Fill = TurretBarFills[Used];
			const float Ratio = Turret->GetHealthRatio();
			FillSize->SetWidthOverride(FMath::Max(0.f, 80.f * Ratio));
			const FLinearColor Healthy = Turret->IsHeavy() ? FLinearColor(1.f, .55f, .08f, 1.f) : FLinearColor(.12f, .85f, 1.f, 1.f);
			Fill->SetBrushColor(Ratio <= .3f ? FLinearColor(1.f, .2f, .14f, 1.f) : Healthy);
			if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Back->Slot))
			{
				PanelSlot->SetPosition(Screen / DpiScale);
			}
			Back->SetVisibility(ESlateVisibility::HitTestInvisible);
			++Used;
		};
		for (ARougeTurret* Turret : GM->GetMachinistTurrets()) AddBar(Turret);
		for (ARougeTurret* Turret : GM->GetMachinistSupportTurrets()) AddBar(Turret);
	}
	for (int32 Index = Used; Index < TurretBarBacks.Num(); ++Index)
	{
		TurretBarBacks[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}


void URougeUIWidget::UpdateDuelistLabels()
{
    ARougeGameMode* GM = GameMode.Get();
    APlayerController* PC = GetOwningPlayer();
    int32 Used = 0;
    if (GM && PC && GM->GetOverlay() == ERougeOverlay::None && GM->GetPhase() == ERougePhase::Combat)
    {
        const float Dpi = FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this));
        int32 W=0,H=0; PC->GetViewportSize(W,H);
        const FLinearColor Colors[] = {
            FLinearColor(1,.38f,.08f), FLinearColor(.16f,.62f,1),
            FLinearColor(1,.2f,.13f), FLinearColor(.12f,.9f,.46f),
            FLinearColor(1,.75f,.12f), FLinearColor(.72f,.34f,1)
        };
        for (ARougeEnemy* Enemy : GM->GetActiveEnemies())
        {
            if (Used >= DuelistLabelBacks.Num() || !IsValid(Enemy) || !Enemy->IsDuelist() || Enemy->GetHP() <= 0) continue;
            const FVector Anchor = Enemy->GetDuelistLabelAnchor();
            const int32 Type = Enemy->GetDuelistArchetype()-1;
            if (Type < 0 || Type >= 6) continue;
            FVector Camera; FRotator Rotation; PC->GetPlayerViewPoint(Camera,Rotation);
            if (FVector::DistSquared(Camera,Anchor) > FMath::Square(3000.f)) continue;
            FCollisionQueryParams Query; Query.AddIgnoredActor(Enemy);
            if (GetWorld()->LineTraceTestByObjectType(Camera,Anchor,FCollisionObjectQueryParams(ECC_WorldStatic),Query)) continue;
            FVector2D Screen;
            if (!UGameplayStatics::ProjectWorldToScreen(PC,Anchor,Screen) || Screen.X < 0 || Screen.Y < 0 || Screen.X > W || Screen.Y > H) continue;
            const FName Id(*FString::Printf(TEXT("ARCH_%02d"),Type+1));
            DuelistLabelNames[Used]->SetText(FText::FromString(GM->GetCore().GetArchetypeDisplayName(Id)));
            if (DuelistIconTextures.IsValidIndex(Type) && DuelistIconTextures[Type])
                DuelistLabelImages[Used]->SetBrushFromTexture(DuelistIconTextures[Type], false);
            DuelistLabelIcons[Used]->SetBrushColor(Colors[Type]*.7f);
            const float Ratio = FMath::Clamp(float(Enemy->GetHP())/FMath::Max(1,Enemy->GetMaxHP()),0.f,1.f);
            DuelistLabelFillSizes[Used]->SetWidthOverride(132.f*Ratio);
            DuelistLabelFills[Used]->SetBrushColor(Ratio < .25f ? FLinearColor(1,.12f,.08f) : Colors[Type]);
            if (auto* LabelSlot = Cast<UCanvasPanelSlot>(DuelistLabelBacks[Used]->Slot)) LabelSlot->SetPosition(Screen/Dpi);
            DuelistLabelBacks[Used]->SetVisibility(ESlateVisibility::HitTestInvisible);
            ++Used;
        }
    }
    for (int32 I=Used; I<DuelistLabelBacks.Num(); ++I) DuelistLabelBacks[I]->SetVisibility(ESlateVisibility::Collapsed);
}
void URougeUIWidget::RefreshLibraryPanel()
{
	if (!LibraryScroll)
	{
		return;
	}
	LibraryScroll->ClearChildren();
	ARougeGameMode* GM = GameMode.Get();
	if (!GM)
	{
		return;
	}
	const FRougeRun& Run = GM->GetRun();
	const FRougeCore& Core = GM->GetCore();

	auto AddLine = [this](const FString& S, int32 Size, const FLinearColor& C, bool bBold)
	{
		UTextBlock* Line = MakeText(S, Size, C, bBold);
		if (UScrollBoxSlot* PanelSlot = Cast<UScrollBoxSlot>(LibraryScroll->AddChild(Line)))
		{
			PanelSlot->SetHorizontalAlignment(HAlign_Left);
			PanelSlot->SetPadding(FMargin(0.f, 3.f));
		}
	};

	AddLine(FString::Printf(TEXT("占格 %d/%d（硬上限 %d）"), Run.GetSlotsUsed(), Run.LibraryCap, Core.Growth.LibraryCapHard), 22, ColText, true);
	AddLine(FString::Printf(TEXT("主动 %d/%d（硬上限 %d）"), Run.GetActiveCount(), Run.ActiveCap, Core.Growth.ActiveCapHard), 22, ColText, true);
	AddLine(FString::Printf(TEXT("主导流派：%s"), *Core.GetArchetypeDisplayName(Run.GetDominantArchetype())), 22, ColTitle, true);
	AddLine(FString::Printf(TEXT("保底计数：%d/%d ｜ 待处理升级：%d ｜ 增幅器：%d"),
		Run.PityCounter, Core.Growth.PityInterval, Run.PendingLevelUps, Run.PendingRefreshBoosts), 20, ColDim, false);
	AddLine(FString::Printf(TEXT("通用独立计数：%d ｜ 被动 %d/%d ｜ 手枪伤害 %d"),
		Run.GetGenericCount(), Run.GetPassiveCount(), Run.PassiveCap, Run.GetFinalDamage(Run.GetPistolDamage())), 20, ColDim, false);
	if (const FRiskLineRow* Risk = Run.GetActiveRiskLine())
	{
		AddLine(FString::Printf(TEXT("风险线：%s ｜ 风险 %.0f/%.0f（警告 %.0f，致命 %.0f）"),
			*Risk->DisplayName.ToString(), Run.RiskValue, Risk->MaxValue,
			Risk->WarningThreshold, Risk->FatalThreshold), 20, ColWarn, false);
	}
	AddLine(FString::Printf(TEXT("手枪词条：%s"), *Run.GetAffixSummary(EWeaponTarget::Pistol)), 19, ColDim, false);
	AddLine(FString::Printf(TEXT("小刀词条：%s"), *Run.GetAffixSummary(EWeaponTarget::Knife)), 19, ColDim, false);
	AddLine(TEXT("—— 已学技能 ——"), 20, ColDim, false);
	for (const FRougeOwnedSkill& Owned : Run.Library)
	{
		const FSkillRow* Row = Core.FindSkill(Owned.SkillId);
		const FString ArchName = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
		AddLine(FString::Printf(TEXT("· %s  Lv%d（占 %d 格）"), *Core.GetSkillDisplayName(Owned.SkillId), Owned.Level, 1), 24, ColText, true);
		const int32 KeySlot = Run.GetActiveSlot(Owned.SkillId);
		const FString Type = KeySlot == INDEX_NONE ? TEXT("被动") :
			FString::Printf(TEXT("主动 %s"), FRougeRun::GetActiveKeyName(KeySlot));
		AddLine(FString::Printf(TEXT("    %s · %s"), *Type, *ArchName), 19, ColDim, false);
	}
	if (Run.Library.Num() == 0)
	{
		AddLine(TEXT("（空）"), 22, ColDim, false);
	}
}

// =====================================================================
// 弹窗：开局六选一
// =====================================================================

void URougeUIWidget::BuildStarterModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

    AddModalText(TEXT("开局六选一"),38,ColTitle,0.f,true);
    if (!Core.bValid)
    {
        AddModalText(TEXT("配置加载失败"),24,ColBad,12.f,true);
        return;
    }
    AddModalText(TEXT("选择一个启动技能开始战斗"),19,ColText,4.f,true);
    FVector2D View = UWidgetLayoutLibrary::GetViewportSize(this)
        / FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this));
    // 首次创建界面时视口可能尚未报告尺寸。
    if (View.X < 400.f || View.Y < 300.f) View = FVector2D(1600.f,900.f);
    const float PanelWidth = FMath::Clamp(View.X-72.f,200.f,1200.f);
    const float PanelHeight = FMath::Clamp(View.Y-155.f,80.f,480.f);
    const float CardWidth = (PanelWidth-36.f)/3.f;
    auto* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(PanelWidth);
    Frame->SetHeightOverride(PanelHeight);
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Frame->SetContent(Scale);
    auto* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>();
    Grid->SetSlotPadding(FMargin(5.f));
    Scale->SetContent(Grid);
    AddModalWidget(Frame,12.f);
    const TArray<FName> Cands = Run.GetStarterCandidates();
    for (int32 I=0; I<Cands.Num() && I<6; ++I)
    {
        const FSkillRow* Row = Core.FindSkill(Cands[I]);
        const FString Arch = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(CardWidth-12.f);
        Size->SetHeightOverride(220.f);
        auto* Card = WidgetTree->ConstructWidget<UBorder>();
        Card->SetBrushColor(FLinearColor(.025f,.055f,.105f,.98f));
        Card->SetPadding(FMargin(12.f));
        Size->SetContent(Card);
        auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->SetContent(Body);
        auto* Title = MakeText(Arch,23,ColTitle,true);
        Title->SetWrapTextAt(CardWidth-40.f);
        Body->AddChildToVerticalBox(Title);
        auto* Name = MakeText(Core.GetSkillDisplayName(Cands[I]),19,ColText,true);
        Name->SetWrapTextAt(CardWidth-40.f);
        Body->AddChildToVerticalBox(Name);
        FString Summary = Row ? Row->Description : FString();
        int32 End = INDEX_NONE;
        if (Summary.FindChar(TCHAR(0x3002),End)) Summary = Summary.Left(End+1);
        if (Summary.Len() > 40) Summary = Summary.Left(40)+TEXT("…");
        auto* Desc = MakeText(Summary,16,ColDim,false);
        Desc->SetWrapTextAt(CardWidth-40.f);
        Body->AddChildToVerticalBox(Desc);
        auto* Space = WidgetTree->ConstructWidget<USpacer>();
        Space->SetSize(FVector2D(1,2));
        if (auto* S = Body->AddChildToVerticalBox(Space)) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Btn = MakeButton(TEXT("选择"),18,CardWidth-40.f,34.f,true,BtnBlue);
        if (Row) Btn->SetToolTipText(FText::FromString(Row->Description));
        Body->AddChildToVerticalBox(Btn);
        if (auto* S = Grid->AddChildToUniformGrid(Size,I/3,I%3)) S->SetVerticalAlignment(VAlign_Fill);
        switch (I)
        {
        case 0: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter0); break;
        case 1: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter1); break;
        case 2: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter2); break;
        case 3: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter3); break;
        case 4: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter4); break;
        case 5: Btn->OnClicked.AddDynamic(this,&URougeUIWidget::OnStarter5); break;
        }
    }
    if (Cands.IsEmpty()) AddModalText(TEXT("没有可用的启动技能"),22,ColBad,8.f,true);
}

// =====================================================================
// 弹窗：升级三选一（含替换选丢弃）
// =====================================================================

void URougeUIWidget::BuildDraftModal()
{
	ARougeGameMode* GM = GameMode.Get();
	if (GM->IsReplacePickPending())
	{
		BuildDraftReplaceModal();
		return;
	}

	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const FRougeDraft& Draft = Run.Draft;

	AddModalText(TEXT("升级！三选一"), 46, ColTitle, 0.f, true);

    AddModalText(FString::Printf(TEXT("技能库 %d/%d · 主动 %d/%d · 刷新 %d 次"),
        Run.GetSlotsUsed(),Run.LibraryCap,Run.GetActiveCount(),Run.ActiveCap,Draft.RefreshesLeft),
        19,ColText,8.f,false);
    if (Draft.State == ESkillLibraryState::Full)
        AddModalText(TEXT("技能库已满，解锁新技能需要替换已有技能"),18,ColWarn,6.f,false);
    const float ViewWidth = UWidgetLayoutLibrary::GetViewportSize(this).X / FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this));
    const bool bHorizontal = ViewWidth >= 1120.f;
    UPanelWidget* Cards = bHorizontal ? static_cast<UPanelWidget*>(WidgetTree->ConstructWidget<UHorizontalBox>())
        : static_cast<UPanelWidget*>(WidgetTree->ConstructWidget<UVerticalBox>());
    AddModalWidget(Cards,16.f);
    const int32 NumCands = Draft.Candidates.Num();
    for (int32 i = 0; i < NumCands && i < 3; ++i)
	{
		const FRougeDraftCandidate& Cand = Draft.Candidates[i];
		const FSkillRow* Row = Core.FindSkill(Cand.SkillId);
		const FString Name = Core.GetSkillDisplayName(Cand.SkillId);
		const FString ArchName = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
		const FString TypeName = (Row && Row->SkillType == ESkillType::Active) ? TEXT("主动") : TEXT("被动");

		FString Line1;
		FString Line2;
		FLinearColor Bg = BtnBlue;
		if (Cand.Category == ERougeDraftCategory::GoldFallback)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 金币 +%d"), i + 1, Cand.ToLevel);
			Line2 = TEXT("没有可用技能时提供补给");
			Bg = BtnGold;
		}
		else if (Cand.Category == ERougeDraftCategory::NewUnlock)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 新技能「%s」"), i + 1, *Name);
			Line2 = FString::Printf(TEXT("%s · %s · 1 级进库（占 1 格）"), *ArchName, *TypeName);
			if (Run.IsSkillActiveType(Cand.SkillId))
				Line2 += FString::Printf(TEXT(" · %s 键"), FRougeRun::GetActiveKeyName(Run.GetFirstFreeActiveSlot()));
			Bg = BtnBlue;
		}
		else if (Cand.Category == ERougeDraftCategory::Upgrade)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 升级「%s」Lv%d → Lv%d"), i + 1, *Name, Cand.FromLevel, Cand.ToLevel);
			Line2 = FString::Printf(TEXT("%s · %s · 仍占 1 格"), *ArchName, *TypeName);
			Bg = Cand.ToLevel >= 3 ? BtnGold : BtnGreen;
		}
		else
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 替换解锁「%s」"), i + 1, *Name);
			Line2 = FString::Printf(TEXT("%s · %s · 1 级进库（点击后选择要丢弃的技能）"), *ArchName, *TypeName);
			Bg = BtnRed;
		}

        const float CardWidth = bHorizontal ? 348.f : FMath::Clamp(ViewWidth-100.f,200.f,620.f);
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(CardWidth);
        auto* Card = WidgetTree->ConstructWidget<UBorder>();
        Card->SetBrushColor(FLinearColor(Bg.R*.13f,Bg.G*.13f,Bg.B*.13f,.98f));
        Card->SetPadding(FMargin(12.f));
        Size->SetContent(Card);
        auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->SetContent(Body);
        auto AddCardText = [&](const FString& Value, int32 Font, FLinearColor Color, bool Bold)
        {
            auto* Label = MakeText(Value,Font,Color,Bold);
            Label->SetWrapTextAt(CardWidth-32.f);
            if (auto* S = Body->AddChildToVerticalBox(Label)) S->SetPadding(FMargin(0,0,0,7));
        };
        AddCardText(Line1,22,ColTitle,true);
        AddCardText(Line2,17,ColText,false);
        if (DraftDetailIds[i] != Cand.SkillId) { DraftDetailIds[i] = Cand.SkillId; bDraftDetails[i] = false; }
        if (bHorizontal)
        {
            auto* Space = WidgetTree->ConstructWidget<USpacer>();
            Space->SetSize(FVector2D(1,8));
            if (auto* S = Body->AddChildToVerticalBox(Space)) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        }
        if (Row && !Row->Description.IsEmpty())
        {
            FString Summary = Row->Description;
            int32 End = INDEX_NONE;
            if (!bDraftDetails[i])
            {
                if (Summary.FindChar(TCHAR(0x3002),End)) Summary = Summary.Left(End+1);
                if (Summary.Len() > 90) Summary = Summary.Left(90) + TEXT("…");
            }
            AddCardText(Summary,18,ColText,false);
            UButton* Detail = MakeButton(bDraftDetails[i] ? TEXT("收起详情") : TEXT("查看详情"),16,CardWidth-32.f,32.f,true,BtnBlue);
            Body->AddChildToVerticalBox(Detail);
            switch (i)
            {
            case 0: Detail->OnClicked.AddDynamic(this,&URougeUIWidget::OnDraftDetails0); break;
            case 1: Detail->OnClicked.AddDynamic(this,&URougeUIWidget::OnDraftDetails1); break;
            case 2: Detail->OnClicked.AddDynamic(this,&URougeUIWidget::OnDraftDetails2); break;
            }
        }
        else
        {
            auto* Space = WidgetTree->ConstructWidget<USpacer>();
            Space->SetSize(FVector2D(1,32));
            Body->AddChildToVerticalBox(Space);
        }
        UButton* Btn = MakeButton(TEXT("选择"),20,CardWidth-32.f,42.f,true,Bg);
        Body->AddChildToVerticalBox(Btn);
        if (auto* S = Cast<UHorizontalBoxSlot>(Cards->AddChild(Size))) S->SetPadding(FMargin(5));
        else if (auto* VerticalSlot = Cast<UVerticalBoxSlot>(Size->Slot)) VerticalSlot->SetPadding(FMargin(0,5));

		switch (i)
		{
		case 0: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft0); break;
		case 1: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft1); break;
		case 2: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft2); break;
		default: break;
		}
	}

	if (NumCands == 0)
	{
		AddModalText(TEXT("当前没有任何可选的候选（技能全部满级，或已达占格硬上限）。"), 28, ColBad, 26.f, true);
		UButton* SkipBtn = AddModalButton(TEXT("跳过本次升级"), 28, 360.f, 64.f, true, BtnBlue, 20.f);
		SkipBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnSkipClicked);
	}

	// 刷新（每次升级免费次数读 DT_GrowthParams.FreeRefreshCount；用完后按钮不可用）
	const bool bCanRefresh = Draft.RefreshesLeft > 0;
	const FString RefreshLabel = bCanRefresh
		? FString::Printf(TEXT("刷新候选（剩余 %d 次）"), Draft.RefreshesLeft)
		: FString(TEXT("刷新（次数已用完）"));
	UButton* RefreshBtn = AddModalButton(RefreshLabel, 26, 420.f, 60.f, bCanRefresh, bCanRefresh ? BtnBlue : BtnGray, 22.f);
	RefreshBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnRefreshClicked);

    AddModalText(TEXT("选择后恢复战斗"), 17, ColDim, 8.f, false);
	if (Draft.bPityActive)
	{
		AddModalText(FString::Printf(TEXT("★ 本次为保底三选一：1 号位必为「%s」流派专属技能（仍受池/上限/满库规则约束）"),
			*Core.GetArchetypeDisplayName(Run.GetPityArchetype())), 22, ColWarn, 8.f, true);
	}
	if (Draft.SlotWeightDominantBonus > 0.f)
	{
		AddModalText(FString::Printf(TEXT("★ 倾向增幅器已生效：本次刷新主导权重相对 +%.0f%%，用后消耗"),
			Draft.SlotWeightDominantBonus * 100.f), 22, ColWarn, 4.f, true);
	}
}

void URougeUIWidget::BuildDraftReplaceModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const FName NewSkillId = GM->GetPendingReplaceSkillId();
	const FSkillRow* NewRow = Core.FindSkill(NewSkillId);
	const FString NewName = Core.GetSkillDisplayName(NewSkillId);
	const FString NewArch = NewRow ? Core.GetArchetypeDisplayName(NewRow->ArchetypeId) : FString();
	const FString NewType = (NewRow && NewRow->SkillType == ESkillType::Active) ? TEXT("主动") : TEXT("被动");

	AddModalText(TEXT("选择要丢弃的技能"), 46, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("新技能「%s」（%s · %s）将以 1 级进库、占 1 格。\n被丢弃的技能将完全移除，不返还等级与占格；替换后的占格与主动数不得超过上限。"),
		*NewName, *NewArch, *NewType), 24, ColText, 12.f, false);

	const TArray<FName> Options = Run.GetValidDiscardOptions(NewSkillId);
	for (int32 i = 0; i < Options.Num() && i < 12; ++i)
	{
		const FName OldId = Options[i];
		const FSkillRow* OldRow = Core.FindSkill(OldId);
		const int32 OldLevel = Run.GetSkillLevel(OldId);
		const FString OldArch = OldRow ? Core.GetArchetypeDisplayName(OldRow->ArchetypeId) : FString();
		const int32 OldSlot = Run.GetActiveSlot(OldId);
		const FString OldType = OldSlot == INDEX_NONE ? TEXT("被动") :
			FString::Printf(TEXT("主动 %s"), FRougeRun::GetActiveKeyName(OldSlot));
		const FString Label = OldSlot != INDEX_NONE && Run.IsSkillActiveType(NewSkillId)
			? FString::Printf(TEXT("%s · %s Lv%d → %s Lv1"), FRougeRun::GetActiveKeyName(OldSlot),
				*Core.GetSkillDisplayName(OldId), OldLevel, *NewName)
			: FString::Printf(TEXT("丢弃「%s」Lv%d（%s · %s）"), *Core.GetSkillDisplayName(OldId), OldLevel, *OldType, *OldArch);
		UButton* Btn = AddModalButton(Label, 25, 900.f, 62.f, true, BtnRed, i == 0 ? 20.f : 8.f);
		switch (i)
		{
		case 0: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard0); break;
		case 1: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard1); break;
		case 2: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard2); break;
		case 3: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard3); break;
		case 4: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard4); break;
		case 5: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard5); break;
		case 6: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard6); break;
		case 7: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard7); break;
		case 8: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard8); break;
		case 9: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard9); break;
		case 10: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard10); break;
		case 11: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard11); break;
		default: break;
		}
	}
	if (Options.Num() == 0)
	{
		AddModalText(TEXT("没有可以丢弃的技能（不存在合法替换方案）。"), 26, ColBad, 22.f, true);
	}

	UButton* CancelBtn = AddModalButton(TEXT("返回（放弃这次替换）"), 26, 420.f, 58.f, true, BtnGray, 22.f);
	CancelBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnCancelReplaceClicked);
}

// =====================================================================
// 弹窗：层末商店
// =====================================================================

void URougeUIWidget::BuildShopModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

	AddModalText(FString::Printf(TEXT("补给商店 · %s"), *Core.GetFloorDisplayName(Run.GetFloorId())), 42, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("金币 %d · 商品 %d 件 · 可锁定 %d 件"),
		Run.Gold, Run.ShopStock.Num(), Core.Tuning.ShopLockCount), 23, ColText, 10.f, false);
    AddModalText(TEXT("锁定商品可在下次进店时保留"),17,ColDim,4.f,false);

	const float StatPct = Core.Tuning.StatBoostPistolDamagePct * 100.f;
	const int32 NumStock = FMath::Min(Run.ShopStock.Num(), 8);
	for (int32 i = 0; i < NumStock; ++i)
	{
		const FName ItemId = Run.ShopStock[i];
		const FShopItemRow* Row = Core.ShopItems.Find(ItemId);
		if (!Row)
		{
			continue;
		}
		const FString Name = Core.GetShopItemDisplayName(ItemId);
		const FString CatName = GetCategoryName(Row->Category);
		const int32 Price = Run.GetItemPrice(ItemId);
		const int32 Count = Run.GetItemPurchaseCount(ItemId);
		const int32 Limit = Run.GetItemPurchaseLimit(ItemId);
		const bool bSoldOut = Run.IsItemSoldOut(ItemId);
		const bool bLocked = Run.IsItemLocked(ItemId);
		const bool bEnabledCat = FRougeRun::IsCategoryEnabled(Row->Category);

        FString Reason;
        const bool bCanBuy = Run.CanBuyItem(ItemId,&Reason);
        FString Line1 = FString::Printf(TEXT("%s · %d 金币%s"),*Name,Price,bLocked ? TEXT(" · 已锁定") : TEXT(""));
        FString Effect;
        switch (Row->Category)
        {
        case EShopCategory::RiskMitigation:
        {
            float V = Core.Tuning.RiskMitigationAmount;
            if (Run.ActiveRiskLineId == FName(TEXT("RISK_03"))) V = Core.Tuning.FoundryShopCooling;
            else if (Run.ActiveRiskLineId == FName(TEXT("RISK_02"))) V = Core.Tuning.ThunderShopVent;
            Effect = FString::Printf(TEXT("风险值 -%.0f"),V); break;
        }
        case EShopCategory::RefreshTicket: Effect = TEXT("下次技能选择刷新 +1"); break;
        case EShopCategory::PassiveSlot: Effect = FString::Printf(TEXT("被动容量 +%d"),Core.Tuning.PassiveSlotIncrement); break;
        case EShopCategory::AffixReroll: Effect = TEXT("重塑一条武器词条"); break;
        case EShopCategory::StatBoost: Effect = FString::Printf(TEXT("所有对敌伤害 +%.0f%%"),StatPct); break;
        case EShopCategory::RefreshBoost: Effect = FString::Printf(TEXT("下次刷新主导权重 +%.0f%%"),Core.Growth.RefreshDominantBonus*100.f); break;
        case EShopCategory::Heal: Effect = TEXT("回复 35% 最大生命"); break;
        case EShopCategory::Revive: Effect = TEXT("重生次数 +1"); break;
        default: Effect = CatName; break;
        }
        FString State = bSoldOut ? TEXT(" · 售罄") : !bCanBuy ? (Price > Run.Gold ? TEXT(" · 金币不足") : TEXT(" · 不可购买")) : TEXT("");
        if (Limit > 0) State += FString::Printf(TEXT(" · 已购 %d/%d"),Count,Limit);
        if (!bEnabledCat) State = TEXT(" · 未开放");
        FString Line2 = Effect + State;
        FLinearColor Line2Color = bCanBuy ? ColOk : ColDim;

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		USizeBox* InfoSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
        const float ViewWidth = UWidgetLayoutLibrary::GetViewportSize(this).X / FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this));
        const float InfoWidth = FMath::Clamp(ViewWidth-340.f,180.f,580.f);
        InfoSize->SetWidthOverride(InfoWidth);
		UVerticalBox* InfoBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
        auto* Title = MakeText(Line1,21,ColText,true);
        Title->SetWrapTextAt(InfoWidth-8.f);
        auto* Detail = MakeText(Line2,17,Line2Color,false);
        Detail->SetWrapTextAt(InfoWidth-8.f);
        if (UVerticalBoxSlot* S = InfoBox->AddChildToVerticalBox(Title))
		{
			S->SetHorizontalAlignment(HAlign_Left);
		}
		if (UVerticalBoxSlot* S = InfoBox->AddChildToVerticalBox(Detail))
		{
			S->SetHorizontalAlignment(HAlign_Left);
			S->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
		InfoSize->SetContent(InfoBox);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(InfoSize))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}

		const FString BuyLabel = bCanBuy ? FString::Printf(TEXT("购买 %d 金币"), Price) : FString(TEXT("不可购买"));
		UButton* BuyBtn = MakeButton(BuyLabel, 17, 116.f, 48.f, bCanBuy, bCanBuy ? BtnGreen : BtnGray);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(BuyBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}
		switch (i)
		{
		case 0: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy0); break;
		case 1: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy1); break;
		case 2: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy2); break;
		case 3: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy3); break;
		case 4: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy4); break;
		case 5: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy5); break;
		case 6: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy6); break;
		case 7: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy7); break;
		default: break;
		}

		const FString LockLabel = bLocked ? FString(TEXT("已锁定·解锁")) : FString(TEXT("锁定"));
		UButton* LockBtn = MakeButton(LockLabel, 17, 92.f, 48.f, !bSoldOut, bLocked ? BtnGold : BtnBlue);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(LockBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock0); break;
		case 1: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock1); break;
		case 2: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock2); break;
		case 3: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock3); break;
		case 4: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock4); break;
		case 5: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock5); break;
		case 6: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock6); break;
		case 7: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock7); break;
		default: break;
		}

        auto* ProductCard = WidgetTree->ConstructWidget<UBorder>();
        ProductCard->SetBrushColor(FLinearColor(.035f,.055f,.085f,.96f));
        ProductCard->SetPadding(FMargin(12.f,8.f));
        ProductCard->SetContent(RowBox);
        AddModalWidget(ProductCard,7.f);
	}

	if (!GM->GetShopMessage().IsEmpty())
	{
		AddModalText(GM->GetShopMessage(), 25, ColWarn, 14.f, true);
	}

	// 底部按钮区
	UHorizontalBox* BtnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BtnRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	if (Run.bAscendConfirmPending)
	{
		const int32 NextIdx = Run.FloorIndex + 1;
		const FString NextText = Core.FloorOrder.IsValidIndex(NextIdx)
			? FString::Printf(TEXT("%s（%s）"), *Core.GetFloorDisplayName(Core.GetFloorIdByIndex(NextIdx)), *Core.GetFloorIdByIndex(NextIdx).ToString())
			: FString(TEXT("（无，已是最后一层）"));
		AddModalText(FString::Printf(TEXT("二次确认：现在从 %s 上楼，进入 %s？\n新层从第 1 波重新开始；本店未锁定商品与锁定状态将清空。"),
			*Core.GetFloorDisplayName(Run.GetFloorId()), *NextText), 26, ColWarn, 16.f, true);

		UButton* ConfirmBtn = MakeButton(TEXT("确认上楼"), 28, 320.f, 64.f, true, BtnGreen);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(ConfirmBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		ConfirmBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendConfirmClicked);

		UButton* CancelBtn = MakeButton(TEXT("取消"), 28, 220.f, 64.f, true, BtnGray);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(CancelBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		CancelBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendCancelClicked);
		AddModalWidget(BtnRow, 12.f);
	}
	else
	{
		UButton* LeaveBtn = MakeButton(TEXT("离开商店"), 27, 260.f, 62.f, true, BtnGray);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(LeaveBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		LeaveBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLeaveClicked);

		if (!GM->HasLift())
		{
			UButton* AscendBtn = MakeButton(TEXT("确认上楼"), 27, 280.f, 62.f, true, BtnGold);
			if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(AscendBtn))
			{
				S->SetPadding(FMargin(10.f, 0.f));
			}
			AscendBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendRequestClicked);
		}
		AddModalWidget(BtnRow, 18.f);

		AddModalText(FString::Printf(TEXT("词条概率 · 普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%%；风险线激活时缓解品稳定上架。"),
			Core.Tuning.AffixCommonChance * 100.f, Core.Tuning.AffixRareChance * 100.f,
			Core.Tuning.AffixEpicChance * 100.f), 19, ColDim, 14.f, false);
	}
}

// =====================================================================
// 弹窗：M3 武器词条重塑（选一条重塑 / 锁定另一条）
// =====================================================================

void URougeUIWidget::BuildAffixRerollModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const EWeaponTarget W = GM->GetPendingAffixWeapon();
	const FString WeaponName = W == EWeaponTarget::Knife ? TEXT("小刀") : TEXT("初始手枪");
	const TArray<FRougeAffix>& Arr = Run.GetAffixes(W);

	AddModalText(TEXT("武器词条重塑"), 46, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("武器：%s ｜ 点「重塑这条」，另一条会自动锁定；被锁定的词条要先解锁才能再重塑。"),
		*WeaponName), 24, ColText, 12.f, false);
	AddModalText(FString::Printf(TEXT("占位概率：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%% ｜ 效果：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%%"),
		Core.Tuning.AffixCommonChance * 100.f, Core.Tuning.AffixRareChance * 100.f, Core.Tuning.AffixEpicChance * 100.f,
		Core.Tuning.AffixCommonStatPct * 100.f, Core.Tuning.AffixRareStatPct * 100.f,
		Core.Tuning.AffixEpicStatPct * 100.f), 20, ColDim, 8.f, false);

	const int32 Num = FMath::Min(Arr.Num(), 4);
	for (int32 i = 0; i < Num; ++i)
	{
		const FRougeAffix& A = Arr[i];
		const FString Info = FString::Printf(TEXT("第 %d 条 ｜ %s词条 ｜ 伤害 +%.0f%% ｜ %s"),
			i + 1, *FRougeCore::GetAffixRarityName(A.Rarity), A.StatPct * 100.f,
			A.bLocked ? TEXT("已锁定") : TEXT("未锁定"));

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		USizeBox* InfoSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		InfoSize->SetWidthOverride(560.f);
		InfoSize->SetContent(MakeText(Info, 23, A.bLocked ? ColWarn : ColText, true));
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(InfoSize))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}

		UButton* RerollBtn = MakeButton(TEXT("重塑这条"), 22, 200.f, 58.f, !A.bLocked, A.bLocked ? BtnGray : BtnGreen);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(RerollBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix0); break;
		case 1: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix1); break;
		case 2: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix2); break;
		case 3: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix3); break;
		default: break;
		}

		const FString LockLabel = A.bLocked ? TEXT("解锁") : TEXT("锁定");
		UButton* LockBtn = MakeButton(LockLabel, 22, 150.f, 58.f, true, A.bLocked ? BtnGold : BtnBlue);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(LockBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock0); break;
		case 1: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock1); break;
		case 2: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock2); break;
		case 3: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock3); break;
		default: break;
		}
		AddModalWidget(RowBox, 12.f);
	}

	if (!GM->GetAffixMessage().IsEmpty())
	{
		AddModalText(GM->GetAffixMessage(), 25, ColWarn, 16.f, true);
	}
	UButton* BackBtn = AddModalButton(TEXT("返回商店"), 27, 320.f, 62.f, true, BtnGray, 20.f);
	BackBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixBackClicked);
}

// =====================================================================
// 弹窗：阵亡结算
// =====================================================================

void URougeUIWidget::BuildDeathModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

	const bool bRiskDeath = GM->IsRiskFatalDeath();
	AddModalText(bRiskDeath ? TEXT("风险失控") : TEXT("你已阵亡"), 56, ColBad, 0.f, true);
	if (bRiskDeath)
	{
		AddModalText(TEXT("风险值达到致命阈值，本局失败（商店的风险缓解品可降低风险值）。"), 24, ColWarn, 10.f, false);
	}
	AddModalText(FString::Printf(TEXT("%s（%s） ｜ 第 %d/%d 波 ｜ 剩余生命 %d/%d"),
		*Core.GetFloorDisplayName(Run.GetFloorId()), *Run.GetFloorId().ToString(),
		Run.WaveIndex, Run.GetWaveCount(), Run.PlayerHP, Run.GetPlayerMaxHP()), 26, ColText, 16.f, false);
	AddModalText(FString::Printf(TEXT("击杀 %d 只敌人 ｜ 等级 Lv%d ｜ 金币 %d ｜ 技能库 %d/%d 格 ｜ 主动 %d/%d"),
		GM->GetKillsThisRun(), Run.Level, Run.Gold, Run.GetSlotsUsed(), Run.LibraryCap, Run.GetActiveCount(), Run.ActiveCap), 26, ColText, 10.f, false);

	UButton* RestartBtn = AddModalButton(TEXT("重新开始"), 30, 380.f, 70.f, true, BtnBlue, 26.f);
	RestartBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnRestartClicked);
	AddModalText(TEXT("重新开始会重新载入关卡，回到开局六选一（本局技能库、金币、商品购买次数全部清空）。"), 20, ColDim, 16.f, false);
}

void URougeUIWidget::BuildVictoryModal()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM) return;
	const FRougeRun& Run = GM->GetRun();
	AddModalText(TEXT("成功撤离"), 58, ColOk, 0.f, true);
	AddModalText(TEXT("直升机已从楼顶接走你"), 28, ColText, 14.f, true);
	AddModalText(FString::Printf(TEXT("击败 Boss 并成功逃出地下设施\n等级 Lv%d  ｜  金币 %d  ｜  技能库 %d/%d 格"),
		Run.Level, Run.Gold, Run.GetSlotsUsed(), Run.LibraryCap), 25, ColText, 20.f, true);
	UButton* RestartBtn = AddModalButton(TEXT("再开一局"), 30, 380.f, 70.f, true, BtnBlue, 26.f);
	RestartBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnRestartClicked);
}

// =====================================================================
// 按钮回调：统一转发给 ARougeGameMode::UI_*（状态校验在 GameMode 内再做一次，防连点）
// =====================================================================

#define ROUGE_UI_FORWARD(Name, Method) \
	void URougeUIWidget::Name() { if (ARougeGameMode* GM = GameMode.Get()) { GM->Method(); } }

#define ROUGE_UI_FORWARD_IDX(Name, Method, Index) \
	void URougeUIWidget::Name() { if (ARougeGameMode* GM = GameMode.Get()) { GM->Method(Index); } }

ROUGE_UI_FORWARD_IDX(OnStarter0, UI_SelectStarter, 0)
ROUGE_UI_FORWARD_IDX(OnStarter1, UI_SelectStarter, 1)
ROUGE_UI_FORWARD_IDX(OnStarter2, UI_SelectStarter, 2)
ROUGE_UI_FORWARD_IDX(OnStarter3, UI_SelectStarter, 3)
ROUGE_UI_FORWARD_IDX(OnStarter4, UI_SelectStarter, 4)
ROUGE_UI_FORWARD_IDX(OnStarter5, UI_SelectStarter, 5)

ROUGE_UI_FORWARD_IDX(OnDraft0, UI_DraftPick, 0)
ROUGE_UI_FORWARD_IDX(OnDraft1, UI_DraftPick, 1)
ROUGE_UI_FORWARD_IDX(OnDraft2, UI_DraftPick, 2)

ROUGE_UI_FORWARD_IDX(OnDiscard0, UI_DraftPickDiscard, 0)
ROUGE_UI_FORWARD_IDX(OnDiscard1, UI_DraftPickDiscard, 1)
ROUGE_UI_FORWARD_IDX(OnDiscard2, UI_DraftPickDiscard, 2)
ROUGE_UI_FORWARD_IDX(OnDiscard3, UI_DraftPickDiscard, 3)
ROUGE_UI_FORWARD_IDX(OnDiscard4, UI_DraftPickDiscard, 4)
ROUGE_UI_FORWARD_IDX(OnDiscard5, UI_DraftPickDiscard, 5)
ROUGE_UI_FORWARD_IDX(OnDiscard6, UI_DraftPickDiscard, 6)
ROUGE_UI_FORWARD_IDX(OnDiscard7, UI_DraftPickDiscard, 7)
ROUGE_UI_FORWARD_IDX(OnDiscard8, UI_DraftPickDiscard, 8)
ROUGE_UI_FORWARD_IDX(OnDiscard9, UI_DraftPickDiscard, 9)
ROUGE_UI_FORWARD_IDX(OnDiscard10, UI_DraftPickDiscard, 10)
ROUGE_UI_FORWARD_IDX(OnDiscard11, UI_DraftPickDiscard, 11)

ROUGE_UI_FORWARD(OnRefreshClicked, UI_DraftRefresh)
ROUGE_UI_FORWARD(OnSkipClicked, UI_DraftSkip)
ROUGE_UI_FORWARD(OnCancelReplaceClicked, UI_DraftCancelReplace)

ROUGE_UI_FORWARD_IDX(OnShopBuy0, UI_ShopBuy, 0)
ROUGE_UI_FORWARD_IDX(OnShopBuy1, UI_ShopBuy, 1)
ROUGE_UI_FORWARD_IDX(OnShopBuy2, UI_ShopBuy, 2)
ROUGE_UI_FORWARD_IDX(OnShopBuy3, UI_ShopBuy, 3)
ROUGE_UI_FORWARD_IDX(OnShopBuy4, UI_ShopBuy, 4)
ROUGE_UI_FORWARD_IDX(OnShopBuy5, UI_ShopBuy, 5)
ROUGE_UI_FORWARD_IDX(OnShopBuy6, UI_ShopBuy, 6)
ROUGE_UI_FORWARD_IDX(OnShopBuy7, UI_ShopBuy, 7)

ROUGE_UI_FORWARD_IDX(OnShopLock0, UI_ShopToggleLock, 0)
ROUGE_UI_FORWARD_IDX(OnShopLock1, UI_ShopToggleLock, 1)
ROUGE_UI_FORWARD_IDX(OnShopLock2, UI_ShopToggleLock, 2)
ROUGE_UI_FORWARD_IDX(OnShopLock3, UI_ShopToggleLock, 3)
ROUGE_UI_FORWARD_IDX(OnShopLock4, UI_ShopToggleLock, 4)
ROUGE_UI_FORWARD_IDX(OnShopLock5, UI_ShopToggleLock, 5)
ROUGE_UI_FORWARD_IDX(OnShopLock6, UI_ShopToggleLock, 6)
ROUGE_UI_FORWARD_IDX(OnShopLock7, UI_ShopToggleLock, 7)

ROUGE_UI_FORWARD(OnShopLeaveClicked, UI_ShopLeave)
ROUGE_UI_FORWARD(OnAscendRequestClicked, UI_ShopRequestAscend)
ROUGE_UI_FORWARD(OnAscendConfirmClicked, UI_ShopConfirmAscend)
ROUGE_UI_FORWARD(OnAscendCancelClicked, UI_ShopCancelAscend)
ROUGE_UI_FORWARD(OnRestartClicked, UI_RestartRun)

// M3：武器词条重塑子界面
ROUGE_UI_FORWARD_IDX(OnAffix0, UI_AffixRerollPick, 0)
ROUGE_UI_FORWARD_IDX(OnAffix1, UI_AffixRerollPick, 1)
ROUGE_UI_FORWARD_IDX(OnAffix2, UI_AffixRerollPick, 2)
ROUGE_UI_FORWARD_IDX(OnAffix3, UI_AffixRerollPick, 3)

ROUGE_UI_FORWARD_IDX(OnAffixLock0, UI_AffixRerollToggleLock, 0)
ROUGE_UI_FORWARD_IDX(OnAffixLock1, UI_AffixRerollToggleLock, 1)
ROUGE_UI_FORWARD_IDX(OnAffixLock2, UI_AffixRerollToggleLock, 2)
ROUGE_UI_FORWARD_IDX(OnAffixLock3, UI_AffixRerollToggleLock, 3)

ROUGE_UI_FORWARD(OnAffixBackClicked, UI_AffixRerollBack)

#undef ROUGE_UI_FORWARD
#undef ROUGE_UI_FORWARD_IDX

void URougeUIWidget::OnDraftDetails0() { bDraftDetails[0] = !bDraftDetails[0]; RefreshUI(); }
void URougeUIWidget::OnDraftDetails1() { bDraftDetails[1] = !bDraftDetails[1]; RefreshUI(); }
void URougeUIWidget::OnDraftDetails2() { bDraftDetails[2] = !bDraftDetails[2]; RefreshUI(); }
