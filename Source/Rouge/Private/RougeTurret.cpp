#include "RougeTurret.h"
#include "RougeGameMode.h"
#include "RougeShapes.h"

ARougeTurret::ARougeTurret()
{
	PrimaryActorTick.bCanEverTick = true;
	TurretRoot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretRoot"));
	SetRootComponent(TurretRoot);
}

void ARougeTurret::Init(ARougeGameMode* InMode, bool bInHeavy)
{
	Mode = InMode;
	bHeavy = bInHeavy;
	CurrentYaw = DesiredYaw = GetActorRotation().Yaw;

	using RougeShapes::Box;
	using RougeShapes::Cylinder;
	using RougeShapes::Sphere;
	const FLinearColor Graphite(.045f, .055f, .075f);
	const FLinearColor Dark(.09f, .11f, .14f);
	const FLinearColor Steel(.22f, .3f, .4f);
	const FLinearColor LightSteel(.38f, .48f, .6f);
	const FLinearColor Cyan(.08f, 1.5f, 2.4f);
	const FLinearColor Amber(1.f, .42f, .04f);

	Head = NewObject<USceneComponent>(this, TEXT("Head"));
	Head->SetupAttachment(TurretRoot);
	Head->RegisterComponent();

	if (bHeavy)
	{
		// ---------------- 火力支援炮台：大口径迫击炮 + 四腿重底座 + 琥珀警示灯 ----------------
		Head->SetRelativeLocation(FVector(0, 0, 82.f));

		// 底座：双层圆台 + 四个地脚螺栓
		Cylinder(TurretRoot, TEXT("BasePlate"), {0, 0, 7}, {128, 128, 14}, Graphite);
		Cylinder(TurretRoot, TEXT("BaseRing"), {0, 0, 20}, {104, 104, 12}, Steel);
		for (int32 i = 0; i < 4; ++i)
		{
			const float Angle = i * 90.f + 45.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			Cylinder(TurretRoot, FName(*FString::Printf(TEXT("Bolt%d"), i)), {FMath::Cos(Rad) * 54.f, FMath::Sin(Rad) * 54.f, 28}, {16, 16, 6}, LightSteel);
		}
		// 四条斜撑支腿
		for (int32 i = 0; i < 4; ++i)
		{
			const float Angle = i * 90.f + 45.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			Cylinder(TurretRoot, FName(*FString::Printf(TEXT("Strut%d"), i)),
				{FMath::Cos(Rad) * 37.f, FMath::Sin(Rad) * 37.f, 44}, {16, 16, 68}, Dark, FRotator(-36.f, Angle, 0.f));
			Box(TurretRoot, FName(*FString::Printf(TEXT("Pad%d"), i)),
				{FMath::Cos(Rad) * 62.f, FMath::Sin(Rad) * 62.f, 20}, {26, 18, 8}, Steel, 0.f);
		}
		// 立柱与回转台
		Cylinder(TurretRoot, TEXT("Column"), {0, 0, 52}, {54, 54, 50}, Graphite);
		Cylinder(TurretRoot, TEXT("ColumnBand"), {0, 0, 60}, {64, 64, 8}, Steel);
		Cylinder(TurretRoot, TEXT("Turntable"), {0, 0, 78}, {84, 84, 14}, Steel);

		// 炮座（随 Head 旋转）
		BodyCore = Box(Head, TEXT("Cradle"), {0, 0, 18}, {58, 62, 34}, Graphite);
		Box(Head, TEXT("CradleTop"), {0, 0, 38}, {48, 52, 8}, Steel);
		Box(Head, TEXT("SideL"), {-2, -36, 18}, {40, 12, 28}, Steel);
		Box(Head, TEXT("SideR"), {-2, 36, 18}, {40, 12, 28}, Steel);
		Box(Head, TEXT("Rear"), {-36, 0, 18}, {26, 40, 22}, Steel);
		// 弹药鼓
		Cylinder(Head, TEXT("DrumL"), {-4, -52, 18}, {30, 30, 24}, Dark);
		Cylinder(Head, TEXT("DrumR"), {-4, 52, 18}, {30, 30, 24}, Dark);
		Cylinder(Head, TEXT("DrumCapL"), {-4, -52, 31}, {18, 18, 4}, LightSteel);
		Cylinder(Head, TEXT("DrumCapR"), {-4, 52, 31}, {18, 18, 4}, LightSteel);
		// 炮管（仰角 42°）
		const FRotator TubeRot(-48.f, 0.f, 0.f);
		Cylinder(Head, TEXT("Breech"), {8, 0, 27}, {44, 44, 44}, Dark, TubeRot);
		Cylinder(Head, TEXT("Tube"), {38, 0, 52}, {30, 30, 96}, Steel, TubeRot);
		Cylinder(Head, TEXT("TubeBand"), {52, 0, 65}, {36, 36, 12}, Graphite, TubeRot);
		Cylinder(Head, TEXT("Muzzle"), {68, 0, 80}, {42, 42, 20}, Dark, TubeRot);
		Cylinder(Head, TEXT("MuzzleLip"), {78, 0, 89}, {46, 46, 6}, LightSteel, TubeRot);
		// 侧护板
		Box(Head, TEXT("ShieldL"), {24, -28, 28}, {28, 8, 34}, Steel, -48.f);
		Box(Head, TEXT("ShieldR"), {24, 28, 28}, {28, 8, 34}, Steel, -48.f);
		// 警示灯与天线
		Box(Head, TEXT("LampBase"), {-16, 0, 44}, {16, 18, 10}, Dark);
		Lamp = Sphere(Head, TEXT("Lamp"), {-16, 0, 52}, {18, 18, 18}, Amber);
		Cylinder(Head, TEXT("Antenna"), {-38, -22, 66}, {4, 4, 42}, Steel);
		Sphere(Head, TEXT("AntennaTip"), {-38, -22, 88}, {7, 7, 7}, Amber);

		MuzzleAnchor = NewObject<USceneComponent>(this, TEXT("MuzzleAnchor"));
		MuzzleAnchor->SetupAttachment(Head);
		MuzzleAnchor->RegisterComponent();
		MuzzleAnchor->SetRelativeLocation(FVector(84, 0, 96));
		Flash = Sphere(Head, TEXT("Flash"), {84, 0, 96}, {38, 38, 38}, FLinearColor(2.8f, .92f, .2f));
		Flash->SetVisibility(false);
	}
	else
	{
		// ---------------- 哨戒炮台：三脚底座 + 双联枪管 + 青蓝信号灯 ----------------
		Head->SetRelativeLocation(FVector(0, 0, 66.f));

		// 底座：圆盘 + 台阶 + 三脚架
		Cylinder(TurretRoot, TEXT("BasePlate"), {0, 0, 6}, {98, 98, 12}, Graphite);
		Cylinder(TurretRoot, TEXT("BaseRing"), {0, 0, 17}, {80, 80, 10}, Steel);
		for (int32 i = 0; i < 3; ++i)
		{
			const float Angle = i * 120.f + 30.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			Cylinder(TurretRoot, FName(*FString::Printf(TEXT("Leg%d"), i)),
				{FMath::Cos(Rad) * 29.f, FMath::Sin(Rad) * 29.f, 34}, {12, 12, 50}, Steel, FRotator(-34.f, Angle, 0.f));
			Box(TurretRoot, FName(*FString::Printf(TEXT("Foot%d"), i)),
				{FMath::Cos(Rad) * 44.f, FMath::Sin(Rad) * 44.f, 17}, {22, 16, 8}, Dark, 0.f);
		}
		// 立柱与回转环
		Cylinder(TurretRoot, TEXT("Column"), {0, 0, 40}, {38, 38, 42}, Graphite);
		Cylinder(TurretRoot, TEXT("ColumnRing"), {0, 0, 50}, {46, 46, 8}, Steel);
		Cylinder(TurretRoot, TEXT("Collar"), {0, 0, 61}, {54, 54, 10}, LightSteel);
		Cylinder(Head, TEXT("Turret"), {0, 0, 5}, {56, 56, 10}, Steel);

		// 机身
		BodyCore = Box(Head, TEXT("Body"), {0, 0, 24}, {50, 42, 28}, Graphite);
		Box(Head, TEXT("BodyTop"), {0, 0, 41}, {46, 36, 8}, Steel);
		Box(Head, TEXT("BodyFront"), {18, 0, 36}, {14, 38, 10}, Steel);
		Box(Head, TEXT("ArmorL"), {0, -24, 24}, {34, 8, 22}, Steel);
		Box(Head, TEXT("ArmorR"), {0, 24, 24}, {34, 8, 22}, Steel);
		Box(Head, TEXT("ArmorLTrim"), {-6, -28, 36}, {18, 4, 6}, LightSteel);
		Box(Head, TEXT("ArmorRTrim"), {-6, 28, 36}, {18, 4, 6}, LightSteel);
		Box(Head, TEXT("AmmoBox"), {-26, -6, 26}, {20, 18, 20}, Dark);
		Box(Head, TEXT("AmmoStrip"), {-36, -6, 30}, {4, 12, 8}, Amber);
		Box(Head, TEXT("VentA"), {-26, 16, 34}, {12, 6, 6}, Dark);
		// 双联枪管
		const FRotator BarrelRot(90.f, 0.f, 0.f); // 圆柱轴沿 X
		Box(Head, TEXT("Coax"), {26, 0, 24}, {22, 30, 20}, Dark);
		Cylinder(Head, TEXT("BarrelL"), {56, -8, 24}, {9, 9, 56}, Steel, BarrelRot);
		Cylinder(Head, TEXT("BarrelR"), {56, 8, 24}, {9, 9, 56}, Steel, BarrelRot);
		Cylinder(Head, TEXT("SleeveL"), {38, -8, 24}, {15, 15, 14}, Dark, BarrelRot);
		Cylinder(Head, TEXT("SleeveR"), {38, 8, 24}, {15, 15, 14}, Dark, BarrelRot);
		Box(Head, TEXT("Clamp"), {64, 0, 24}, {10, 34, 12}, Steel);
		Cylinder(Head, TEXT("BrakeL"), {87, -8, 24}, {16, 16, 14}, Dark, BarrelRot);
		Cylinder(Head, TEXT("BrakeR"), {87, 8, 24}, {16, 16, 14}, Dark, BarrelRot);
		Cylinder(Head, TEXT("BarrelTipL"), {95, -8, 24}, {11, 11, 4}, LightSteel, BarrelRot);
		Cylinder(Head, TEXT("BarrelTipR"), {95, 8, 24}, {11, 11, 4}, LightSteel, BarrelRot);
		// 传感器与信号灯
		Box(Head, TEXT("Sensor"), {-8, 0, 47}, {14, 20, 8}, Dark);
		Lamp = Sphere(Head, TEXT("Lamp"), {-8, 0, 53}, {15, 15, 15}, Cyan);
		Cylinder(Head, TEXT("Antenna"), {-22, -14, 58}, {4, 4, 38}, Steel);
		Sphere(Head, TEXT("AntennaTip"), {-22, -14, 79}, {6, 6, 6}, Cyan);

		MuzzleAnchor = NewObject<USceneComponent>(this, TEXT("MuzzleAnchor"));
		MuzzleAnchor->SetupAttachment(Head);
		MuzzleAnchor->RegisterComponent();
		MuzzleAnchor->SetRelativeLocation(FVector(96, 0, 24));
		Flash = Sphere(Head, TEXT("Flash"), {98, 0, 24}, {22, 22, 22}, FLinearColor(.3f, 3.4f, 5.f));
		Flash->SetVisibility(false);
	}
	RefreshLamp();
}

void ARougeTurret::SetMaxHealth(int32 InMaxHP)
{
	MaxHP = FMath::Max(1, InMaxHP);
	HP = MaxHP;
}

void ARougeTurret::ApplyDamage(int32 Amount)
{
	if (HP <= 0 || Amount <= 0) return;
	HP = FMath::Max(0, HP - Amount);
	HitFlash = .18f;
	if (BodyCore) BodyCore->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(4.f, 1.3f, .5f));
}

FVector ARougeTurret::GetHealthBarAnchor() const
{
	return GetActorLocation() + FVector(0.f, 0.f, bHeavy ? 200.f : 166.f);
}

FVector ARougeTurret::GetMuzzleLocation() const
{
	if (MuzzleAnchor) return MuzzleAnchor->GetComponentLocation();
	return GetActorLocation() + FVector(0, 0, bHeavy ? 110.f : 90.f);
}

FVector ARougeTurret::GetAimDirection() const
{
	if (Head) return Head->GetForwardVector();
	return GetActorRotation().Vector();
}

void ARougeTurret::AimAt(const FVector& TargetLocation, float DeltaSeconds)
{
	if (!Head) return;
	const FVector Origin = GetActorLocation() + FVector(0, 0, bHeavy ? 98.f : 74.f);
	const FVector Delta = TargetLocation - Origin;
	DesiredYaw = Delta.Rotation().Yaw;
	DesiredPitch = bHeavy ? 0.f : FMath::Clamp(Delta.Rotation().Pitch, -18.f, 22.f);
	const float ActorYaw = GetActorRotation().Yaw;
	CurrentYaw = FMath::FInterpTo(CurrentYaw, DesiredYaw, DeltaSeconds, 10.f);
	Head->SetRelativeRotation(FRotator(bHeavy ? 0.f : DesiredPitch, CurrentYaw - ActorYaw, 0.f));
}

void ARougeTurret::PulseFire()
{
	Glow = .14f;
	if (Flash)
	{
		Flash->SetVisibility(true);
		Flash->SetRelativeScale3D(FVector(bHeavy ? .66f : .22f));
	}
	RefreshLamp();
}

void ARougeTurret::SetSilenced(bool bSilenced)
{
	if (bSilencedVisual == bSilenced) return;
	bSilencedVisual = bSilenced;
	RefreshLamp();
}

void ARougeTurret::RefreshLamp()
{
	if (!Lamp) return;
	FVector Color;
	if (bSilencedVisual)
	{
		Color = FVector(.05f, .09f, .12f);
	}
	else if (Glow > 0.f)
	{
		Color = bHeavy ? FVector(9.f, 3.2f, .1f) : FVector(.22f, 4.2f, 6.f);
	}
	else
	{
		Color = bHeavy ? FVector(1.f, .42f, .04f) : FVector(.08f, 1.5f, 2.4f);
	}
	Lamp->SetVectorParameterValueOnMaterials(TEXT("Color"), Color);
}

void ARougeTurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HitFlash > 0.f)
	{
		HitFlash = FMath::Max(0.f, HitFlash - DeltaSeconds);
		if (HitFlash <= 0.f && BodyCore) BodyCore->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(.045f, .055f, .075f));
	}
	if (Glow > 0.f)
	{
		Glow = FMath::Max(0.f, Glow - DeltaSeconds);
		if (Flash)
		{
			const float Peak = bHeavy ? .66f : .22f;
			Flash->SetRelativeScale3D(FVector(FMath::Lerp(.02f, Peak, Glow / .14f)));
		}
		if (Glow <= 0.f)
		{
			if (Flash) Flash->SetVisibility(false);
			RefreshLamp();
		}
	}
}
