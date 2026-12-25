#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RougeTypes.h"
#include "RougeUIWidget.generated.h"

class ARougeGameMode;
class UCanvasPanel;
class UOverlay;
class UBorder;
class UTextBlock;
class UVerticalBox;
class UScrollBox;
class UButton;
class USizeBox;
class UProgressBar;
class UImage;
class UTexture2D;

/**
 * 《余烬回路》M2 占位界面（纯 C++ 构建的 UMG 控件树，不依赖蓝图资产与外部素材）：
 *  - 常显 HUD（楼层/波次/金币/经验/血量/占格/主动数/剩余敌人）；
 *  - Tab 开关的纯文字技能库列表（名称 + 等级）；
 *  - 全屏弹窗层：开局六选一 / 升级三选一（含刷新、替换选丢弃）/ 层末商店（购买、锁定、离开、确认上楼二次确认）/ 阵亡结算。
 * 本类只负责显示与把按钮点击转发回 ARougeGameMode 的 UI_* 方法；不保存任何规则状态。
 */
UCLASS()
class ROUGE_API URougeUIWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 由 ARougeGameMode 在 CreateWidget 之后、AddToViewport 之前调用 */
	void InitForGameMode(ARougeGameMode* InGameMode);

	/** 弹窗内容整体重建 + HUD/技能库刷新（状态变化时调用；一帧内多次调用只做最后一次也可以） */
	void RefreshUI();

	/** 每帧刷新 HUD 文字 / 顶部提示（只改文本，不重建控件） */
	void UpdateHudTexts();

	/** Tab：开关纯文字技能库列表 */
	void ToggleLibraryPanel();

	// ---- 按钮点击回调（动态委托要求 UFUNCTION；统一转给 ARougeGameMode 带下标参数的 UI_* 方法） ----
	UFUNCTION() void OnStarter0();
	UFUNCTION() void OnStarter1();
	UFUNCTION() void OnStarter2();
	UFUNCTION() void OnStarter3();
	UFUNCTION() void OnStarter4();
	UFUNCTION() void OnStarter5();

	UFUNCTION() void OnDraft0();
	UFUNCTION() void OnDraft1();
	UFUNCTION() void OnDraft2();
    UFUNCTION() void OnDraftDetails0();
    UFUNCTION() void OnDraftDetails1();
    UFUNCTION() void OnDraftDetails2();

	UFUNCTION() void OnDiscard0();
	UFUNCTION() void OnDiscard1();
	UFUNCTION() void OnDiscard2();
	UFUNCTION() void OnDiscard3();
	UFUNCTION() void OnDiscard4();
	UFUNCTION() void OnDiscard5();
	UFUNCTION() void OnDiscard6();
	UFUNCTION() void OnDiscard7();
	UFUNCTION() void OnDiscard8();
	UFUNCTION() void OnDiscard9();
	UFUNCTION() void OnDiscard10();
	UFUNCTION() void OnDiscard11();

	UFUNCTION() void OnRefreshClicked();
	UFUNCTION() void OnSkipClicked();
	UFUNCTION() void OnCancelReplaceClicked();

	UFUNCTION() void OnShopBuy0();
	UFUNCTION() void OnShopBuy1();
	UFUNCTION() void OnShopBuy2();
	UFUNCTION() void OnShopBuy3();
	UFUNCTION() void OnShopBuy4();
	UFUNCTION() void OnShopBuy5();
	UFUNCTION() void OnShopBuy6();
	UFUNCTION() void OnShopBuy7();

	UFUNCTION() void OnShopLock0();
	UFUNCTION() void OnShopLock1();
	UFUNCTION() void OnShopLock2();
	UFUNCTION() void OnShopLock3();
	UFUNCTION() void OnShopLock4();
	UFUNCTION() void OnShopLock5();
	UFUNCTION() void OnShopLock6();
	UFUNCTION() void OnShopLock7();

	UFUNCTION() void OnShopLeaveClicked();
	UFUNCTION() void OnAscendRequestClicked();
	UFUNCTION() void OnAscendConfirmClicked();
	UFUNCTION() void OnAscendCancelClicked();

	UFUNCTION() void OnRestartClicked();

	// ---- M3：武器词条重塑子界面 ----
	UFUNCTION() void OnAffix0();
	UFUNCTION() void OnAffix1();
	UFUNCTION() void OnAffix2();
	UFUNCTION() void OnAffix3();
	UFUNCTION() void OnAffixLock0();
	UFUNCTION() void OnAffixLock1();
	UFUNCTION() void OnAffixLock2();
	UFUNCTION() void OnAffixLock3();
	UFUNCTION() void OnAffixBackClicked();

private:
	// ---- 构建 ----
	void BuildStaticUI();
	UBorder* MakeTextPanel(const FString& InitialText, int32 FontSize, const FLinearColor& Color, bool bBold, const FLinearColor& BgColor);

	UTextBlock* MakeText(const FString& Str, int32 FontSize, const FLinearColor& Color, bool bBold, bool bCenter = false);
	UButton* MakeButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor);
	/** 往弹窗纵向容器里加一段文字（水平居中） */
	UTextBlock* AddModalText(const FString& Str, int32 FontSize, const FLinearColor& Color, float PaddingTop, bool bBold = false, bool bCenter = true);
	/** 往弹窗纵向容器里加一个按钮（水平居中），返回按钮由调用方绑定 OnClicked */
	UButton* AddModalButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor, float PaddingTop);
	/** 往弹窗纵向容器里加一个任意控件（水平居中） */
	template <typename TWidget>
	TWidget* AddModalWidget(TWidget* Widget, float PaddingTop);

	// ---- 各弹窗内容 ----
	void BuildStarterModal();
	void BuildDraftModal();
	void BuildDraftReplaceModal();
	void BuildShopModal();
	void BuildAffixRerollModal();
	void BuildDeathModal();
	void BuildVictoryModal();
	void RefreshLibraryPanel();
	/** 每帧把场上炮台头顶投影到屏幕，更新血条位置、填充比例与颜色（池：2 哨戒 + 1 火力支援 + 1 余量） */
	void UpdateTurretHealthBars();
    void UpdateDuelistLabels();

	static FString GetCategoryName(EShopCategory Category);

	TWeakObjectPtr<ARougeGameMode> GameMode;

	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas;
	UPROPERTY() TObjectPtr<UBorder> HudBorder;
	UPROPERTY() TObjectPtr<UTextBlock> Reticle;
	UPROPERTY() TObjectPtr<UTextBlock> WeaponText;
	UPROPERTY() TObjectPtr<UProgressBar> ExperienceBar;
	UPROPERTY() TObjectPtr<UTextBlock> HudLine1;
	UPROPERTY() TObjectPtr<UTextBlock> HudLine2;
	UPROPERTY() TObjectPtr<UTextBlock> HudLine3;
	UPROPERTY() TObjectPtr<UTextBlock> HudStatus;
	UPROPERTY() TObjectPtr<UTextBlock> HudLine4;
	/** M3：风险警告时的屏幕边缘色块（四条窄带，占位反馈） */
	UPROPERTY() TObjectPtr<UBorder> RiskEdgeTop;
	UPROPERTY() TObjectPtr<UBorder> RiskEdgeBottom;
	UPROPERTY() TObjectPtr<UBorder> RiskEdgeLeft;
	UPROPERTY() TObjectPtr<UBorder> RiskEdgeRight;
	UPROPERTY() TObjectPtr<UBorder> HintBorder;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;
	UPROPERTY() TObjectPtr<UBorder> LibraryBorder;
	UPROPERTY() TObjectPtr<UScrollBox> LibraryScroll;
	UPROPERTY() TObjectPtr<UOverlay> ModalRoot;
	UPROPERTY() TObjectPtr<UVerticalBox> ModalContent;

	// ---- 炮台血条池（深色底 + 彩色填充，位置/宽度每帧按炮台血量更新）----
	UPROPERTY() TArray<TObjectPtr<UBorder>> TurretBarBacks;
	UPROPERTY() TArray<TObjectPtr<USizeBox>> TurretBarFillSizes;
	UPROPERTY() TArray<TObjectPtr<UBorder>> TurretBarFills;

    UPROPERTY() TArray<TObjectPtr<UBorder>> DuelistLabelBacks;
    UPROPERTY() TArray<TObjectPtr<UTextBlock>> DuelistLabelNames;
    UPROPERTY() TArray<TObjectPtr<UBorder>> DuelistLabelIcons;
    UPROPERTY() TArray<TObjectPtr<UImage>> DuelistLabelImages;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> DuelistIconTextures;
    UPROPERTY() TArray<TObjectPtr<USizeBox>> DuelistLabelFillSizes;
    UPROPERTY() TArray<TObjectPtr<UBorder>> DuelistLabelFills;

	/** 技能库列表是否展开（Tab 切换；弹窗打开时暂时隐藏） */
	bool bLibraryVisible = false;
    bool bDraftDetails[3] = {false,false,false};
    FName DraftDetailIds[3] = {NAME_None,NAME_None,NAME_None};

	/** 上一帧的提示文字（避免每帧重复 SetText） */
	FString CachedHint;
};
