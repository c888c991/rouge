#include "GreyboxCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "RougeGameMode.h"
#include "RougeShapes.h"
#include "RougeTuningLibrary.h"

AGreyboxCharacter::AGreyboxCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	Grip = CreateDefaultSubobject<USceneComponent>(TEXT("Grip"));
	Grip->SetupAttachment(FirstPersonCamera);
	WMAk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WMAk"));
	WMAa12 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WMAa12"));
	WMAwp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WMAwp"));
	Pistol = CreateDefaultSubobject<USceneComponent>(TEXT("Pistol"));
	Pistol->SetupAttachment(Grip);
	Knife = CreateDefaultSubobject<USceneComponent>(TEXT("Knife"));
	Knife->SetupAttachment(Grip);
	for (UStaticMeshComponent* GunMesh : {WMAk.Get(), WMAa12.Get(), WMAwp.Get()})
	{
		GunMesh->SetupAttachment(Grip);
		GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GunMesh->SetGenerateOverlapEvents(false);
		GunMesh->SetCastShadow(false);
	}
	// 枪口闪光跟随当前装备的武器（PoseWeapons 中按枪型调整偏移）
	Flash = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzleFlash"));
	Flash->SetupAttachment(Grip);
	Flash->SetRelativeLocation(FVector(21,0,2));

	// 身体不跟随视角转动，视角只驱动相机
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
	}
}

void AGreyboxCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyTuning();
	if (GetWorld()->GetAuthGameMode<ARougeGameMode>()) BuildWeapons();
}

void AGreyboxCharacter::ApplyTuning()
{
	const FGreyboxTuningRow Tuning = URougeTuningLibrary::GetGreyboxTuning(this);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		MouseSensitivity = Tuning.MouseSensitivity;
		BobHeight = Tuning.WalkBob;
		StrideLength = FMath::Max(1.f, Tuning.StrideLength);
		Movement->MaxAcceleration = Tuning.MoveAcceleration;
		Movement->BrakingDecelerationWalking = Tuning.MoveBrake;
		Movement->MaxWalkSpeed = Tuning.PlayerWalkSpeed;
		Movement->JumpZVelocity = Tuning.PlayerJumpZVelocity;
		Movement->GravityScale = Tuning.JumpGravityScale;
		Movement->AirControl = Tuning.JumpAirControl;
		Movement->GroundFriction = Tuning.GroundGrip;
		Movement->BrakingFrictionFactor = 1.f;
		LandingDepth = Tuning.LandingDip;
		LandingDuration = Tuning.LandingDuration;
	}
}

void AGreyboxCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	LandingStrength = FMath::Clamp(-GetVelocity().Z / GetCharacterMovement()->JumpZVelocity, 0., 1.);
	LandingRemaining = LandingDuration;
}

void AGreyboxCharacter::UpdateMotion(float Dt)
{
	const float Speed = GetVelocity().Size2D();
	const float Ratio = Speed / FMath::Max(1.f, GetCharacterMovement()->MaxWalkSpeed);
	const float Weight = GetCharacterMovement()->IsMovingOnGround() ? FMath::Min(Ratio, 1.f) : 0.f;
	WalkBlend = FMath::FInterpTo(WalkBlend, Weight, Dt, 12.f);
	Stride = FMath::Fmod(Stride + Speed * Dt * 2.f * PI / StrideLength, 2.f * PI);
	const float Lift = WalkBlend * BobHeight * FMath::Sin(2.f * Stride);
	LandingRemaining = FMath::Max(0.f, LandingRemaining - Dt);
	const float Dip = LandingRemaining > 0 ?
		LandingDepth * LandingStrength * FMath::Square(FMath::Sin(PI * LandingRemaining / LandingDuration)) : 0.f;
	const auto* Mode = GetWorld()->GetAuthGameMode<ARougeGameMode>();
	const float LiftMotion = Mode ? Mode->GetLiftCameraOffset() : 0.f;
	FirstPersonCamera->SetRelativeLocation(FVector(0, 0, 70 + Lift - Dip + LiftMotion));
}

void AGreyboxCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	UpdateMotion(DeltaSeconds);

	// 鼠标视角：直接读鼠标增量，不依赖输入资产
	float MouseX = 0.f;
	float MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);
	const float TurnRate = MouseX / FMath::Max(DeltaSeconds, UE_SMALL_NUMBER);
	AimSway = FMath::FInterpTo(AimSway, FMath::Clamp(TurnRate / 60.f, -3.f, 3.f), DeltaSeconds, 12.f);
	if (MouseX != 0.f)
	{
		AddControllerYawInput(MouseX * MouseSensitivity);
	}
	if (MouseY != 0.f)
	{
		AddControllerPitchInput(-MouseY * MouseSensitivity);
	}

	const auto* GameMode = GetWorld()->GetAuthGameMode<ARougeGameMode>();
	const bool bLiftLocked = GameMode && GameMode->IsLiftDeparting();
	// WASD 移动：沿当前视角的水平朝向
	float Forward = 0.f;
	float Right = 0.f;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))
	{
		Forward += 1.f;
	}
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))
	{
		Forward -= 1.f;
	}
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right))
	{
		Right += 1.f;
	}
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))
	{
		Right -= 1.f;
	}

	if (!bLiftLocked && (Forward != 0.f || Right != 0.f))
	{
		const FRotator YawRotation(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(ForwardDir, Forward);
		AddMovementInput(RightDir, Right);
	}

	// 每次按键只起跳一次。
	if (!bLiftLocked && PC->WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		Jump();
	}
	else if (PC->WasInputKeyJustReleased(EKeys::SpaceBar))
	{
		StopJumping();
	}

	if (auto* Mode = GetWorld()->GetAuthGameMode<ARougeGameMode>())
	{
		EWeaponTarget Select = EWeaponTarget::None;
		if (PC->WasInputKeyJustPressed(EKeys::One)) Select = EWeaponTarget::Pistol;
		if (PC->WasInputKeyJustPressed(EKeys::Two)) Select = EWeaponTarget::Knife;
		Mode->UpdateWeapon(DeltaSeconds, FirstPersonCamera->GetComponentLocation(), FirstPersonCamera->GetForwardVector(),
			Select, PC->IsInputKeyDown(EKeys::R), PC->IsInputKeyDown(EKeys::LeftMouseButton));
		const FVector SkillStart = FirstPersonCamera->GetComponentLocation();
		const FVector SkillAim = FirstPersonCamera->GetForwardVector();
		if (PC->WasInputKeyJustPressed(EKeys::X)) Mode->DispatchSkillInput(0, SkillStart, SkillAim);
		if (PC->WasInputKeyJustPressed(EKeys::C)) Mode->DispatchSkillInput(1, SkillStart, SkillAim);
		if (PC->WasInputKeyJustPressed(EKeys::V)) Mode->DispatchSkillInput(2, SkillStart, SkillAim);
		PoseWeapons(*Mode);
	}

	// M2：Tab 开关技能库列表（边沿触发：按下瞬间切换一次，按住不连翻）
	const bool bTabDown = PC->IsInputKeyDown(EKeys::Tab);
	if (!bLiftLocked && bTabDown && !bTabWasDown)
	{
		if (ARougeGameMode* RougeGM = Cast<ARougeGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr))
		{
			RougeGM->ToggleLibraryPanel();
		}
	}
	bTabWasDown = bTabDown;
}

void AGreyboxCharacter::BuildWeapons()
{
	using RougeShapes::Box;
	const FLinearColor Graphite(.045f,.055f,.075f);
	const FLinearColor Steel(.24f,.32f,.42f);
	const FLinearColor Amber(1,.42f,.04f);
	Box(Pistol, TEXT("Slide"), {8,0,2}, {23,4,4}, Steel);
	Box(Pistol, TEXT("Frame"), {7,0,-1}, {19,3.8,2.2}, Graphite);
	Box(Pistol, TEXT("Handle"), {0,0,-6}, {5,3.6,12}, Graphite, -15);
	Box(Pistol, TEXT("Magazine"), {-1.5,0,-12}, {6,4,1.5}, Steel);
	Box(Pistol, TEXT("Muzzle"), {20,0,2}, {2,3,3}, Graphite);
	Box(Pistol, TEXT("RearSight"), {-2,0,4.5}, {2,3,1}, Graphite);
	Box(Pistol, TEXT("FrontSight"), {18,0,4.6}, {1,.7,1.2}, Amber);
	Box(Pistol, TEXT("Rail"), {0,0,1}, {5,4.2,.6}, Amber);
	Box(Knife, TEXT("Hilt"), {0,0,0}, {13,3,3}, Graphite);
	Box(Knife, TEXT("Guard"), {6,0,0}, {1.5,4,8}, Amber);
	Box(Knife, TEXT("Blade"), {17,0,.5}, {21,1,4}, Steel);
	Box(Knife, TEXT("Edge"), {17,0,-1.7}, {21,.6,.7}, FLinearColor::White);
	Box(Knife, TEXT("Tip"), {29,0,1.4}, {5,.8,1.7}, Steel, 12);
	Knife->SetRelativeRotation(FRotator(26,-12,0));
	Knife->SetVisibility(false, true);
	const FLinearColor Fire(8, 2.4f, .07f);
	Box(Flash, TEXT("FireCenter"), {5,0,0}, {10,3,3}, FLinearColor(10,8,2));
	Box(Flash, TEXT("FireCross"), {3,0,0}, {4,9,2}, Fire);
	Box(Flash, TEXT("FireSpike"), {3,0,0}, {4,2,10}, Fire);
	Box(Flash, TEXT("FireTip"), {12,0,0}, {3,1.5,1.5}, Fire);
	Flash->SetVisibility(false, true);

	// ---- M5.6 武器大师三把枪：使用素材包导入的静态网格（AK / AA12 / AWP），挂在 Grip 下 ----
	struct FGunMeshSetup
	{
		UStaticMeshComponent* Comp;
		const TCHAR* MeshPath;
		float Scale;
		float OffsetX;
		float OffsetZ;
	};
	// 素材包模型为米制导入（已 *100 转厘米）；整体放大 30% 并拉近到持枪视角：三把枪把模型原点放在相机前 20cm、下方 10.5cm，
	// 枪托落到相机身后/画面外，画面里保留机匣到枪管的前段（类似近距离持枪构图）；三把枪只在缩放比例上区分（AK 52.4 / AA12 53.9 / AWP 61.1 cm 长）
	const FGunMeshSetup GunSetups[] = {
		{WMAk.Get(), TEXT("/Game/Weapons/SM_WM_AK.SM_WM_AK"), .299f, -4.01f, 4.50f},
		{WMAa12.Get(), TEXT("/Game/Weapons/SM_WM_AA12.SM_WM_AA12"), .312f, -4.01f, 4.50f},
		{WMAwp.Get(), TEXT("/Game/Weapons/SM_WM_AWP.SM_WM_AWP"), .338f, -4.01f, 4.50f},
	};
	for (const FGunMeshSetup& Setup : GunSetups)
	{
		if (UStaticMesh* GunAsset = LoadObject<UStaticMesh>(nullptr, Setup.MeshPath))
		{
			Setup.Comp->SetStaticMesh(GunAsset);
			Setup.Comp->SetRelativeLocation(FVector(Setup.OffsetX, 0.f, Setup.OffsetZ));
			Setup.Comp->SetRelativeRotation(FRotator::ZeroRotator);
			Setup.Comp->SetRelativeScale3D(FVector(Setup.Scale));
		}
	}
	for (USceneComponent* Gun : {WMAk.Get(), WMAa12.Get(), WMAwp.Get()})
	{
		Gun->SetVisibility(false, true);
	}
	Grip->SetRelativeLocation(FVector(29,13,-13));

	// 太刀：疾风剑豪专属近战外观（/Game/Weapons/Katana/SM_Katana，CC0，见 ArtSource/Weapons/Katana/README.md）
	// 模型为低模分材质槽，这里逐个槽换成灰盒纯色实例以匹配关卡风格；资产缺失时保持原有小刀方块。
	if (UStaticMesh* KatanaMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/Katana/SM_Katana.SM_Katana")))
	{
		Katana = NewObject<UStaticMeshComponent>(this, TEXT("Katana"));
		Katana->SetupAttachment(Grip);
		Katana->SetStaticMesh(KatanaMesh);
		Katana->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Katana->SetGenerateOverlapEvents(false);
		Katana->SetCastShadow(false);
		UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/Materials/M_GreyboxColor.M_GreyboxColor"));
		const TArray<FStaticMaterial>& Slots = KatanaMesh->GetStaticMaterials();
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			const FName SlotName = Slots[Slot].MaterialSlotName;
			FLinearColor Color(0.5f, 0.56f, 0.66f, 1.f);
			if (SlotName == TEXT("light_metal")) Color = FLinearColor(0.95f, 1.08f, 1.28f);
			else if (SlotName == TEXT("metal")) Color = FLinearColor(0.34f, 0.42f, 0.56f);
			else if (SlotName == TEXT("dark_metal")) Color = FLinearColor(0.2f, 0.26f, 0.36f);
			else if (SlotName == TEXT("Golden")) Color = FLinearColor(1.55f, 0.98f, 0.22f);
			else if (SlotName == TEXT("Guard")) Color = FLinearColor(0.08f, 0.1f, 0.14f);
			else if (SlotName == TEXT("handle_stripes")) Color = FLinearColor(0.045f, 0.05f, 0.07f);
			else if (SlotName == TEXT("triangles")) Color = FLinearColor(0.86f, 0.92f, 1.f);
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Katana->SetMaterial(Slot, MID);
			}
		}
		// 模型原始约 1.1 单位长（导入后按 cm 计约 1.1 cm），缩放 90 倍得约 100 cm。
		// 实测 SM_Katana 包围盒 y∈[-0.499, +0.608]：导入器把 OBJ 的 Y 取反了，
		// 所以 UE 局部 **+Y 是刀柄**（约 +0.38~+0.61）、**-Y 是刀身与刀尖**（约 -0.50~-0.40），原点在刀身靠刀镡处。
		// 要让局部 -Y（刀身）朝向握点 +X（前）：R(Yaw)·(0,-1,0) = (sinYaw, -cosYaw) = (1,0) → Yaw=90；
		// 取 82 让刀尖略偏左，横过屏幕中线；刀镡落在握点附近。
		// 刃口：网格里刃在局部 -X 侧（x≈-0.05 处 z=0 收薄，刀背在 x≈-0.01 处厚 ±0.0025），Yaw 82 会让刃朝左；
		// 左→右横斩要刃口领先（朝右），所以绕刀身长轴（局部 Y）翻 180°：Pitch 180 把刃翻到局部 +X 侧 → 世界朝右。
		Katana->SetRelativeLocationAndRotation(FVector(44.f, 6.f, -2.f), FRotator(180.f, 82.f, 0.f));
		Katana->SetRelativeScale3D(FVector(90.f));
		Katana->RegisterComponent();
		Katana->SetVisibility(false, true);
	}
}

void AGreyboxCharacter::PoseWeapons(const ARougeGameMode& Mode)
{
	// M5.6：持枪时由武器大师的枪模型接管，初始手枪 / 小刀隐藏
	const EWMGun Gun = Mode.GetWMGun();
	const bool bGun = Gun != EWMGun::None;
	USceneComponent* ActiveGun = Gun == EWMGun::AK ? WMAk.Get()
		: (Gun == EWMGun::AA12 ? WMAa12.Get() : (Gun == EWMGun::AWP ? WMAwp.Get() : nullptr));
	const bool bKnife = !bGun && Mode.HasKnife();
	// 持有疾风剑豪技能时普通小刀外观换成太刀（太刀资产缺失则退回小刀方块）
	const bool bKatana = bKnife && Katana != nullptr && Mode.HasWindSkill();
	const bool bShowKnife = bKnife && !bKatana;
	if (Knife->IsVisible() != bShowKnife)
	{
		Knife->SetVisibility(bShowKnife, true);
	}
	if (Katana && Katana->IsVisible() != bKatana)
	{
		Katana->SetVisibility(bKatana, true);
	}
	const bool bShowPistol = !bKnife && !bGun;
	if (Pistol->IsVisible() != bShowPistol) Pistol->SetVisibility(bShowPistol, true);
	for (USceneComponent* Root : {WMAk.Get(), WMAa12.Get(), WMAwp.Get()})
	{
		const bool bShow = Root == ActiveGun;
		if (Root->IsVisible() != bShow) Root->SetVisibility(bShow, true);
	}
	FVector FlashOffset(21,0,2);
	// 枪口位置 = 挂点偏移 + 枪管末端（与 BuildWeapons 中的摆位一致）
	if (Gun == EWMGun::AK) FlashOffset = FVector(31.58f,0.f,12.43f);
	else if (Gun == EWMGun::AA12) FlashOffset = FVector(35.81f,0.f,10.74f);
	else if (Gun == EWMGun::AWP) FlashOffset = FVector(39.15f,0.f,8.56f);
	Flash->SetRelativeLocation(FlashOffset);
	const float Progress = Mode.ActionProgress();
	const float Arc = FMath::Sin(PI * Progress);
	// 太刀：右手持握在右下，刀身略向左上倾，便于横扫覆盖屏幕中部
	FVector Offset = bKatana ? FVector(33.f, 17.f, -21.f) : (bGun ? FVector(24,12.5,-15) : FVector(29,13,-13));
	Offset.Y += WalkBlend * FMath::Sin(Stride) - .24f * AimSway;
	Offset.Z -= WalkBlend * .7f * FMath::Sin(Stride * 2.f);
	FRotator Pose = bKatana ? FRotator(8.f, -14.f - AimSway, -14.f + WalkBlend * FMath::Cos(Stride))
		: FRotator(0,(bGun ? -4.f : -8.f) - AimSway,WalkBlend * FMath::Cos(Stride));
	const auto& Tuning = Mode.GetCore().Tuning;
	const bool bShooting = Mode.GetAction() == ECombatAction::Shot;
	// 枪械开火间隔各不相同，闪光按开火动作的前半段显示；手枪仍用调参表的 FlashSeconds
	const bool bLit = bShooting && (bGun ? Progress < .55f : Progress * Tuning.PistolFireInterval < Tuning.FlashSeconds);
	if (Flash->IsVisible() != bLit) Flash->SetVisibility(bLit, true);
	FirstPersonCamera->ClearAdditiveOffset();
	switch (Mode.GetAction())
	{
	case ECombatAction::Shot:
		{
		const float Kick = FMath::Square(1.f - Progress);
		const float KickScale = Gun == EWMGun::AWP ? 1.8f : (Gun == EWMGun::AA12 ? 1.35f : (Gun == EWMGun::AK ? 1.f : 1.f));
		Offset.X -= 5 * KickScale * Kick;
		Pose.Pitch += Tuning.PistolKick * KickScale * Kick;
		Pose.Roll += 4 * KickScale * Kick;
		const FRotator Recoil(Tuning.CameraKick * KickScale * Kick, 0, 0);
		FirstPersonCamera->AddAdditiveOffset(FTransform(Recoil), 0.f);
		}
		break;
	case ECombatAction::Swap:
		Offset.Z -= 30 * Arc;
		break;
	case ECombatAction::Reload:
		Offset += FVector(-4,-6,-6) * Arc;
		Pose.Roll = -70 * Arc;
		Pose.Pitch = 33 * Arc;
		break;
	case ECombatAction::Swing:
	case ECombatAction::Recover:
	{
		const float Stroke = Mode.GetAction() == ECombatAction::Swing ? Progress : 1 - Progress;
		if (bKatana)
		{
			// 太刀横斩：先极短回拉到左侧蓄势（前 22%），再**从左前方向右前方**大弧度横扫
			const float Windup = 0.22f;
			const float Reach = FMath::Clamp(Stroke / Windup, 0.f, 1.f);                     // 0 待机 → 1 左侧蓄势
			const float Sweep = FMath::Clamp((Stroke - Windup) / (1.f - Windup), 0.f, 1.f);  // 0 左侧 → 1 右侧
			Offset += FVector(0.f, -32.f, 0.f) * Reach + FVector(10.f, 42.f, 5.f) * Sweep;
			Pose.Pitch = 8.f - 16.f * Sweep;
			Pose.Yaw = -14.f - 58.f * Reach + 110.f * Sweep;   // -14 → -72（左蓄势）→ +38（右收刀）
			Pose.Roll = -14.f + 54.f * Reach - 84.f * Sweep;
		}
		else
		{
			Offset += FVector(9,-17,6) * Stroke;
			Pose.Yaw -= 35 * Stroke;
			Pose.Roll = 75 * Stroke;
		}
		break;
	}
	default: break;
	}
	Grip->SetRelativeLocationAndRotation(Offset, Pose);
}
