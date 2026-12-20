#include "GreyboxCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "RougeGameMode.h"
#include "RougeTuningLibrary.h"

AGreyboxCharacter::AGreyboxCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	// 身体不跟随视角转动，视角只驱动相机
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = 600.f;
		Movement->JumpZVelocity = 420.f;
		Movement->AirControl = 0.2f;
		Movement->bOrientRotationToMovement = false;
	}
}

void AGreyboxCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyTuning();
}

void AGreyboxCharacter::ApplyTuning()
{
	const FGreyboxTuningRow Tuning = URougeTuningLibrary::GetGreyboxTuning(this);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = Tuning.PlayerWalkSpeed;
		Movement->JumpZVelocity = Tuning.PlayerJumpZVelocity;
	}
}

void AGreyboxCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	const FGreyboxTuningRow Tuning = URougeTuningLibrary::GetGreyboxTuning(this);

	// 鼠标视角：直接读鼠标增量，不依赖输入资产
	float MouseX = 0.f;
	float MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);
	if (MouseX != 0.f)
	{
		AddControllerYawInput(MouseX * Tuning.MouseSensitivity);
	}
	if (MouseY != 0.f)
	{
		AddControllerPitchInput(-MouseY * Tuning.MouseSensitivity);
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

	// 空格跳跃：按住期间保持跳跃请求，落地后自动再跳
	if (PC->IsInputKeyDown(EKeys::SpaceBar))
	{
		Jump();
	}
	else
	{
		StopJumping();
	}

	// M2：左键射击（是否允许开火、射击间隔、射线命中都在 ARougeGameMode 内判定）
	if (PC->IsInputKeyDown(EKeys::LeftMouseButton) && FirstPersonCamera)
	{
		if (ARougeGameMode* RougeGM = Cast<ARougeGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr))
		{
			RougeGM->TryPlayerFire(FirstPersonCamera->GetComponentLocation(), FirstPersonCamera->GetForwardVector());
		}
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
