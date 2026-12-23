#include "GreyboxCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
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
	Pistol = CreateDefaultSubobject<USceneComponent>(TEXT("Pistol"));
	Pistol->SetupAttachment(Grip);
	Knife = CreateDefaultSubobject<USceneComponent>(TEXT("Knife"));
	Knife->SetupAttachment(Grip);
	Flash = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzleFlash"));
	Flash->SetupAttachment(Pistol);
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
	FirstPersonCamera->SetRelativeLocation(FVector(0, 0, 70 + Lift - Dip));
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

	if (Forward != 0.f || Right != 0.f)
	{
		const FRotator YawRotation(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(ForwardDir, Forward);
		AddMovementInput(RightDir, Right);
	}

	// 每次按键只起跳一次。
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar))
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
		if (PC->WasInputKeyJustPressed(EKeys::Q)) Mode->DispatchSkillInput(0, SkillStart, SkillAim);
		if (PC->WasInputKeyJustPressed(EKeys::F)) Mode->DispatchSkillInput(1, SkillStart, SkillAim);
		if (PC->WasInputKeyJustPressed(EKeys::G)) Mode->DispatchSkillInput(2, SkillStart, SkillAim);
		PoseWeapons(*Mode);
	}

	// M2：Tab 开关技能库列表（边沿触发：按下瞬间切换一次，按住不连翻）
	const bool bTabDown = PC->IsInputKeyDown(EKeys::Tab);
	if (bTabDown && !bTabWasDown)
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
	Grip->SetRelativeLocation(FVector(29,13,-13));
}

void AGreyboxCharacter::PoseWeapons(const ARougeGameMode& Mode)
{
	const bool bKnife = Mode.HasKnife();
	if (Knife->IsVisible() != bKnife)
	{
		Knife->SetVisibility(bKnife, true);
		Pistol->SetVisibility(!bKnife, true);
	}
	const float Progress = Mode.ActionProgress();
	const float Arc = FMath::Sin(PI * Progress);
	FVector Offset(29,13,-13);
	Offset.Y += WalkBlend * FMath::Sin(Stride) - .24f * AimSway;
	Offset.Z -= WalkBlend * .7f * FMath::Sin(Stride * 2.f);
	FRotator Pose(0,-8 - AimSway,WalkBlend * FMath::Cos(Stride));
	const auto& Tuning = Mode.GetCore().Tuning;
	const bool bShooting = Mode.GetAction() == ECombatAction::Shot;
	const bool bLit = bShooting && Progress * Tuning.PistolFireInterval < Tuning.FlashSeconds;
	if (Flash->IsVisible() != bLit) Flash->SetVisibility(bLit, true);
	FirstPersonCamera->ClearAdditiveOffset();
	switch (Mode.GetAction())
	{
	case ECombatAction::Shot:
		{
		const float Kick = FMath::Square(1.f - Progress);
		Offset.X -= 5 * Kick;
		Pose.Pitch += Tuning.PistolKick * Kick;
		Pose.Roll += 4 * Kick;
		const FRotator Recoil(Tuning.CameraKick * Kick, 0, 0);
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
		Offset += FVector(9,-17,6) * Stroke;
		Pose.Yaw -= 35 * Stroke;
		Pose.Roll = 75 * Stroke;
		break;
	}
	default: break;
	}
	Grip->SetRelativeLocationAndRotation(Offset, Pose);
}
