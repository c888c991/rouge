#include "RougeFeedback.h"
#include "RougeShapes.h"
#include "RougeTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Sound/SoundWave.h"

void ARougeFeedback::ElementMarker(FVector Point, int32 Element)
{
	if (Element < 0 || Element > 2) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Right = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
	const FVector Up = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Z);
	const FVector Facing = (ViewLocation - Point).GetSafeNormal();
	const FLinearColor Colors[] = { FLinearColor(5.f, .8f, .06f), FLinearColor(.18f, 1.8f, 3.f), FLinearColor(.8f, .55f, 5.f) };
	const FLinearColor Color = Colors[Element];
	auto AddBar = [this, &Point, &Right, &Up, &Facing, Color](FVector Center, float Length, float Angle)
	{
		const float Radians = FMath::DegreesToRadians(Angle);
		const FVector Axis = Right * FMath::Cos(Radians) + Up * FMath::Sin(Radians);
		FPiece& Piece = Place(Marks, Point + Right * Center.X + Up * Center.Y,
			FVector(Length, 4.f, 4.f), Color, .14f);
		Piece.Mesh->SetWorldRotation(FRotationMatrix::MakeFromXZ(Axis, Facing).Rotator());
	};
	if (Element == 0) // 火焰：收尖的三股火舌
	{
		AddBar({0.f, 0.f, 0.f}, 22.f, 90.f);
		AddBar({-5.f, -1.f, 0.f}, 15.f, 58.f);
		AddBar({5.f, -1.f, 0.f}, 15.f, 122.f);
	}
	else if (Element == 1) // 冰花：三軸雪晶
	{
		AddBar({0.f, 0.f, 0.f}, 21.f, 0.f);
		AddBar({0.f, 0.f, 0.f}, 21.f, 60.f);
		AddBar({0.f, 0.f, 0.f}, 21.f, 120.f);
	}
	else // 雷電：折線箭頭
	{
		AddBar({-3.f, 5.f, 0.f}, 13.f, 0.f);
		AddBar({3.f, 0.f, 0.f}, 13.f, 125.f);
		AddBar({-2.f, -6.f, 0.f}, 13.f, 0.f);
	}
}

void ARougeFeedback::HeatMarker(FVector Point)
{
	Place(Marks, Point, FVector(11.f), FLinearColor(6.f, 1.35f, .08f), .085f);
}

void ARougeFeedback::HeatBurst(FVector Point, float Radius)
{
	Point.Z -= 48.f;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const float Angle = Index * 2.f * PI / 12.f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		Place(Marks, Point + Out * Radius, FVector(13.f, 13.f, 9.f), FLinearColor(7.f, 1.7f, .09f), .22f);
		auto& Chip = Place(Debris, Point + Out * 18.f + FVector(0, 0, 18), FVector(8.f), FLinearColor(6.f, 2.5f, .12f), .28f);
		Chip.Velocity = Out * 310.f + FVector(0, 0, 240.f);
	}
	Sound(TEXT("Wall"), .72f);
}

void ARougeFeedback::BeaconMarker(FVector Point)
{
	// 青蓝色信标标记：挂在敌人头顶，区别于回炉者的橙色热标记
	Place(Marks, Point, FVector(9.f, 9.f, 9.f), FLinearColor(.08f, 2.4f, 3.6f), .16f);
}

void ARougeFeedback::Explosion(FVector Point, float Radius, float Power)
{
	// 机械大师的炮击/回收爆炸：白热核心 → 内层爆闪 → 地面青蓝冲击波环 → 径向喷射的火球碎片/钢屑/烟尘
	const float P = FMath::Clamp(Power, .35f, 1.6f);
	const float GroundZ = Point.Z - 40.f * P;

	// 1) 核心爆闪：小体积白芯 + 橙色内核，短促，由小扩大
	Place(Marks, Point, FVector(26.f) * P, FLinearColor(13.f, 12.f, 9.5f), .06f, .45f);
	Place(Marks, Point, FVector(54.f) * P, FLinearColor(11.f, 4.8f, .5f), .12f, .3f);

	// 2) 地面冲击波环：两圈贴地的青蓝碎片，沿圆周切向排布并向外扩大
	const int32 RingCount = 12;
	for (int32 RingIdx = 0; RingIdx < 2; ++RingIdx)
	{
		const float RingRadius = Radius * (RingIdx == 0 ? .72f : 1.f);
		const float StartScale = RingIdx == 0 ? .5f : .3f;
		const FLinearColor RingColor = RingIdx == 0 ? FLinearColor(1.1f, 6.2f, 9.5f) : FLinearColor(.22f, 3.1f, 5.4f);
		const float RingLife = RingIdx == 0 ? .17f : .28f;
		const FVector TileSize = FVector(34.f, 11.f, 8.f) * P;
		for (int32 Index = 0; Index < RingCount; ++Index)
		{
			const float Angle = (Index + RingIdx * .5f) * 2.f * PI / RingCount;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			FPiece& Mark = Place(Marks, FVector(Point.X + Out.X * RingRadius, Point.Y + Out.Y * RingRadius, GroundZ + 4.f),
				TileSize, RingColor, RingLife, StartScale);
			Mark.Mesh->SetWorldRotation(FRotator(0.f, Angle + 90.f, 0.f));
		}
	}

	// 3) 径向喷射的火球碎片：内层亮黄大块 + 外层橙红小块，带初速与重力抛射
	for (int32 Index = 0; Index < 14; ++Index)
	{
		const FVector Dir = FMath::VRand();
		const FVector Radial(Dir.X, Dir.Y, 0.f);
		const FVector Push = (Radial.GetSafeNormal() * FMath::FRandRange(.55f, 1.f) + FVector(0.f, 0.f, FMath::FRandRange(.15f, .8f))).GetSafeNormal();
		const float Size = FMath::FRandRange(10.f, 22.f) * P;
		FPiece& Chunk = Place(Debris, Point + Push * FMath::FRandRange(8.f, 24.f) * P,
			FVector(Size, Size * FMath::FRandRange(.7f, 1.1f), Size * FMath::FRandRange(.6f, 1.f)),
			FLinearColor(FMath::FRandRange(10.f, 12.f), FMath::FRandRange(4.2f, 5.6f), FMath::FRandRange(.6f, 1.4f)),
			FMath::FRandRange(.2f, .36f));
		Chunk.Velocity = Push * FMath::FRandRange(280.f, 560.f) * P;
	}
	for (int32 Index = 0; Index < 16; ++Index)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Push = (Out + FVector(0.f, 0.f, FMath::FRandRange(.25f, 1.1f))).GetSafeNormal();
		const float Size = FMath::FRandRange(4.5f, 10.f) * P;
		FPiece& Spark = Place(Debris, Point + Out * FMath::FRandRange(8.f, 22.f) * P + FVector(0.f, 0.f, FMath::FRandRange(-4.f, 12.f)),
			FVector(Size), FLinearColor(FMath::FRandRange(8.f, 9.5f), FMath::FRandRange(2.2f, 3.4f), FMath::FRandRange(.12f, .45f)),
			FMath::FRandRange(.34f, .58f));
		Spark.Velocity = Push * FMath::FRandRange(200.f, 440.f) * P;
	}

	// 4) 抛飞的钢灰残骸：少量冷色块，用来和炽热碎片拉开对比
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Angle = Index * 2.f * PI / 6.f + FMath::FRandRange(-.35f, .35f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Push = (Out + FVector(0.f, 0.f, FMath::FRandRange(.4f, .9f))).GetSafeNormal();
		const float Size = FMath::FRandRange(8.f, 14.f) * P;
		FPiece& Shard = Place(Debris, Point + Out * FMath::FRandRange(10.f, 26.f) * P + FVector(0.f, 0.f, FMath::FRandRange(4.f, 22.f)),
			FVector(Size, Size * .7f, Size * .45f), FLinearColor(.26f, .32f, .43f), FMath::FRandRange(.45f, .7f));
		Shard.Velocity = Push * FMath::FRandRange(220.f, 420.f) * P;
	}

	// 5) 烟尘团：中灰方块由小扩大、缓慢上浮后回落
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float Angle = Index * 2.f * PI / 5.f + FMath::FRandRange(-.3f, .3f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		FPiece& Puff = Place(Debris,
			Point + Out * FMath::FRandRange(10.f, 30.f) * P + FVector(0.f, 0.f, FMath::FRandRange(12.f, 34.f)),
			FVector(FMath::FRandRange(16.f, 26.f)) * P, FLinearColor(.16f, .17f, .19f), FMath::FRandRange(.42f, .62f), .4f);
		Puff.Velocity = Out * FMath::FRandRange(25.f, 65.f) * P + FVector(0.f, 0.f, FMath::FRandRange(60.f, 130.f));
	}

	Sound(TEXT("Impact"), FMath::FRandRange(.55f, .68f));
	Sound(TEXT("Wall"), FMath::FRandRange(.5f, .58f));
}

void ARougeFeedback::MortarLaunch(const FVector& Muzzle, const FVector& Direction, float Power)
{
	// 火力支援迫击炮开炮瞬间：炮口白热椭球爆闪 + 琥珀光晕 + 喷出的灰烟球 + 飞溅金色火星
	// 配色刻意压低 G/B（灰盒材质 BaseColor 钳制到 1，G 过高会变成发白的浅黄），保持琥珀橙调
	const FVector Aim = Direction.GetSafeNormal();
	const FVector Dir = Aim.IsNearlyZero() ? FVector(0.f, 0.f, 1.f) : Aim;
	const float P = FMath::Clamp(Power, .5f, 1.5f);
	const FRotator AimRot = Dir.Rotation();

	FPiece& Core = Place(Glow, Muzzle + Dir * 24.f, FVector(40.f, 40.f, 66.f) * P,
		FLinearColor(2.6f, 2.0f, 1.1f), .07f, .3f, EShape::Sphere);
	Core.Mesh->SetWorldRotation(AimRot);
	FPiece& Halo = Place(Glow, Muzzle + Dir * 16.f, FVector(80.f, 80.f, 52.f) * P,
		FLinearColor(2.2f, .5f, .06f), .14f, .25f, EShape::Sphere);
	Halo.Mesh->SetWorldRotation(AimRot);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector Push = FMath::VRandCone(Dir, .6f);
		const float Shade = FMath::FRandRange(.28f, .34f);
		FPiece& Puff = Place(Glow, Muzzle + Dir * FMath::FRandRange(10.f, 34.f),
			FVector(FMath::FRandRange(26.f, 40.f)) * P, FLinearColor(Shade, Shade * .97f, Shade * .94f),
			FMath::FRandRange(.42f, .66f), .3f, EShape::Sphere);
		Puff.Velocity = Push * FMath::FRandRange(70.f, 165.f) + FVector(0.f, 0.f, FMath::FRandRange(40.f, 100.f));
	}
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const FVector Push = FMath::VRandCone(Dir, .55f);
		const float Size = FMath::FRandRange(4.f, 8.f) * P;
		FPiece& Spark = Place(Debris, Muzzle + Dir * FMath::FRandRange(8.f, 20.f), FVector(Size),
			FLinearColor(FMath::FRandRange(2.2f, 2.6f), FMath::FRandRange(.6f, .95f), FMath::FRandRange(.08f, .18f)),
			FMath::FRandRange(.24f, .42f));
		Spark.Velocity = Push * FMath::FRandRange(210.f, 470.f) + FVector(0.f, 0.f, 50.f);
	}
	Sound(TEXT("Shot"), .6f);
}

void ARougeFeedback::MortarShot(const FVector& From, const FVector& To, float Radius, float Power, bool bOverfill)
{
	// 抛物线炮弹：细长发光弹体沿弹道拉伸朝向，飞行 0.2~0.44 s 后落地触发 MortarImpact；Tick 中沿轨迹留下发光余烬
	FPiece& Shell = Place(Debris, From, FVector(11.f, 11.f, 42.f) * (bOverfill ? 1.25f : 1.f),
		bOverfill ? FLinearColor(2.6f, .8f, .1f) : FLinearColor(2.2f, .52f, .05f), 999.f);
	Shell.bArc = true;
	Shell.ArcStart = From;
	Shell.ArcEnd = To;
	Shell.ArcElapsed = 0.f;
	Shell.ArcTrail = 0.f;
	Shell.ArcDuration = FMath::Clamp(.16f + FVector::Dist2D(From, To) / 2600.f, .2f, .44f);
	Shell.ArcRadius = Radius;
	Shell.ArcPower = Power;
	Shell.bArcOverfill = bOverfill;
	Shell.Mesh->SetWorldRotation((To - From).GetSafeNormal().Rotation());
}

void ARougeFeedback::MortarImpact(const FVector& Point, float Radius, float Power, bool bOverfill)
{
	// 迫击炮命中：琥珀/橙红火球 + 贴地火色气浪环 + 三层渐细火柱 + 高抛火花残骸 + 灰烟柱
	const float P = FMath::Clamp(Power, .5f, 1.5f);
	// 贴地测量：从弹着点向下探测静态地面，避免气浪环与火柱悬空
	float GroundZ = Point.Z - 48.f;
	if (const UWorld* World = GetWorld())
	{
		FHitResult FloorHit;
		if (World->LineTraceSingleByObjectType(FloorHit, Point + FVector(0.f, 0.f, 80.f), Point - FVector(0.f, 0.f, 400.f),
			FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			GroundZ = FloorHit.ImpactPoint.Z;
		}
	}
	const FVector Base(Point.X, Point.Y, GroundZ + 4.f);

	// 1) 白热爆闪 + 琥珀主火球
	FPiece& Flash = Place(Glow, Point + FVector(0.f, 0.f, 16.f * P), FVector(80.f) * P,
		FLinearColor(2.6f, 2.0f, 1.1f), .07f, .3f, EShape::Sphere);
	Flash.bResting = true;
	FPiece& Fireball = Place(Glow, Point + FVector(0.f, 0.f, 24.f * P), FVector(138.f) * P,
		FLinearColor(2.f, .38f, .035f), .2f, .42f, EShape::Sphere);
	Fireball.bResting = true;
	FPiece& HotCore = Place(Glow, Point + FVector(0.f, 0.f, 30.f * P), FVector(74.f) * P,
		FLinearColor(2.5f, .85f, .14f), .12f, .35f, EShape::Sphere);
	HotCore.bResting = true;

	// 2) 四散火团：绕主火球炸开的橙红/深橙球体，带轻微上浮与漂移，制造爆炸体积感
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float Angle = Index * 2.f * PI / 5.f + FMath::FRandRange(-.3f, .3f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float Size = FMath::FRandRange(48.f, 70.f) * P;
		FPiece& Blob = Place(Glow, Point + Out * FMath::FRandRange(30.f, 56.f) * P + FVector(0.f, 0.f, FMath::FRandRange(14.f, 46.f) * P),
			FVector(Size), FLinearColor(FMath::FRandRange(1.4f, 1.9f), FMath::FRandRange(.2f, .32f), FMath::FRandRange(.02f, .05f)),
			FMath::FRandRange(.2f, .3f), .25f, EShape::Sphere);
		Blob.Velocity = Out * FMath::FRandRange(40.f, 110.f) + FVector(0.f, 0.f, FMath::FRandRange(35.f, 90.f));
	}

	// 3) 地面气浪环：内外两圈贴地火色条块，沿圆周切向排布并向外扩张
	const int32 RingCount = 20;
	for (int32 RingIdx = 0; RingIdx < 2; ++RingIdx)
	{
		const float RingRadius = Radius * (RingIdx == 0 ? .56f : .94f);
		const float StartScale = RingIdx == 0 ? .4f : .22f;
		const FLinearColor RingColor = RingIdx == 0 ? FLinearColor(2.3f, .7f, .12f) : FLinearColor(1.5f, .26f, .03f);
		const float RingLife = RingIdx == 0 ? .16f : .32f;
		const FVector TileSize = FVector(36.f, 10.f, 9.f) * P;
		for (int32 Index = 0; Index < RingCount; ++Index)
		{
			const float Angle = (Index + RingIdx * .5f) * 2.f * PI / RingCount;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			FPiece& Mark = Place(Marks, FVector(Point.X + Out.X * RingRadius, Point.Y + Out.Y * RingRadius, GroundZ + 4.f),
				TileSize, RingColor, RingLife, StartScale);
			Mark.Mesh->SetWorldRotation(FRotator(0.f, Angle + 90.f, 0.f));
		}
	}

	// 4) 竖向着尘火柱：三层渐细圆柱自下而上叠成火柱，快速膨胀后消散
	{
		struct FColumn { float CenterZ; float Width; float Height; FLinearColor Color; float From; };
		const FColumn Columns[] = {
			{Base.Z + 46.f * P, 104.f, 104.f, FLinearColor(1.9f, .33f, .035f), .42f},
			{Base.Z + 104.f * P, 68.f, 82.f, FLinearColor(2.1f, .48f, .06f), .34f},
			{Base.Z + 152.f * P, 40.f, 62.f, FLinearColor(2.2f, .72f, .12f), .28f},
		};
		for (const FColumn& Column : Columns)
		{
			FPiece& Pillar = Place(Plumes, FVector(Point.X, Point.Y, Column.CenterZ),
				FVector(Column.Width * P, Column.Width * P, Column.Height * P), Column.Color, .22f, Column.From, EShape::Cylinder);
			Pillar.Velocity = FVector(0.f, 0.f, 85.f * P); // 火舌整体向上窜起后消散
		}
	}

	// 5) 抛射火球碎片：向上偏置的亮橙/深橙块，带初速与重力
	const int32 ChunkCount = bOverfill ? 20 : 16;
	for (int32 Index = 0; Index < ChunkCount; ++Index)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Push = (Out * FMath::FRandRange(.4f, .95f) + FVector(0.f, 0.f, FMath::FRandRange(.35f, 1.f))).GetSafeNormal();
		const float Size = FMath::FRandRange(9.f, 19.f) * P;
		FPiece& Chunk = Place(Debris, Point + Push * FMath::FRandRange(8.f, 24.f) * P,
			FVector(Size, Size * FMath::FRandRange(.7f, 1.1f), Size * FMath::FRandRange(.6f, 1.f)),
			FLinearColor(FMath::FRandRange(1.7f, 2.2f), FMath::FRandRange(.28f, .5f), FMath::FRandRange(.03f, .07f)),
			FMath::FRandRange(.24f, .42f));
		Chunk.Velocity = Push * FMath::FRandRange(270.f, 540.f) * P;
	}

	// 6) 高抛金色火花：拉出弹着点上空的火雨
	const int32 SparkCount = bOverfill ? 28 : 20;
	for (int32 Index = 0; Index < SparkCount; ++Index)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Push = (Out * FMath::FRandRange(.3f, 1.f) + FVector(0.f, 0.f, FMath::FRandRange(.55f, 1.5f))).GetSafeNormal();
		const float Size = FMath::FRandRange(4.f, 8.f) * P;
		FPiece& Spark = Place(Debris, Point + Out * FMath::FRandRange(6.f, 22.f) * P + FVector(0.f, 0.f, FMath::FRandRange(4.f, 24.f)),
			FVector(Size), FLinearColor(FMath::FRandRange(2.3f, 2.7f), FMath::FRandRange(.68f, .95f), FMath::FRandRange(.08f, .16f)),
			FMath::FRandRange(.38f, .68f));
		Spark.Velocity = Push * FMath::FRandRange(240.f, 520.f) * P;
	}

	// 7) 抛飞的钢灰残骸
	for (int32 Index = 0; Index < 7; ++Index)
	{
		const float Angle = Index * 2.f * PI / 7.f + FMath::FRandRange(-.35f, .35f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Push = (Out + FVector(0.f, 0.f, FMath::FRandRange(.45f, .95f))).GetSafeNormal();
		const float Size = FMath::FRandRange(8.f, 14.f) * P;
		FPiece& Shard = Place(Debris, Point + Out * FMath::FRandRange(10.f, 26.f) * P + FVector(0.f, 0.f, FMath::FRandRange(6.f, 24.f)),
			FVector(Size, Size * .7f, Size * .45f), FLinearColor(.26f, .32f, .43f), FMath::FRandRange(.5f, .78f));
		Shard.Velocity = Push * FMath::FRandRange(230.f, 430.f) * P;
	}

	// 8) 烟柱：绕中心升腾扩散的灰烟球，比火柱更高、停留更久
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float Angle = Index * 2.f * PI / 8.f + FMath::FRandRange(-.3f, .3f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float Size = FMath::FRandRange(46.f, 72.f) * P;
		const float Shade = FMath::FRandRange(.34f, .42f);
		FPiece& Smoke = Place(Glow, Point + Out * FMath::FRandRange(16.f, 46.f) * P + FVector(0.f, 0.f, FMath::FRandRange(118.f, 182.f) * P),
			FVector(Size), FLinearColor(Shade, Shade * .97f, Shade * .95f), FMath::FRandRange(.66f, .98f), .22f, EShape::Sphere);
		Smoke.Velocity = Out * FMath::FRandRange(30.f, 78.f) * P + FVector(0.f, 0.f, FMath::FRandRange(90.f, 150.f));
	}

	// 9) 过量填充强化弹：追加第三圈金白气浪环 + 更多高抛火花
	if (bOverfill)
	{
		const int32 ExtraCount = 18;
		const FVector TileSize = FVector(34.f, 10.f, 9.f) * P;
		for (int32 Index = 0; Index < ExtraCount; ++Index)
		{
			const float Angle = Index * 2.f * PI / ExtraCount;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const float RingRadius = Radius * 1.1f;
			FPiece& Mark = Place(Marks, FVector(Point.X + Out.X * RingRadius, Point.Y + Out.Y * RingRadius, GroundZ + 4.f),
				TileSize, FLinearColor(2.5f, .82f, .16f), .34f, .18f);
			Mark.Mesh->SetWorldRotation(FRotator(0.f, Angle + 90.f, 0.f));
		}
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			FPiece& Spark = Place(Debris, Point + Out * FMath::FRandRange(10.f, 26.f) * P + FVector(0.f, 0.f, 20.f),
				FVector(FMath::FRandRange(5.f, 8.f)), FLinearColor(2.5f, .85f, .16f), FMath::FRandRange(.4f, .62f));
			Spark.Velocity = (Out * .5f + FVector(0.f, 0.f, 1.2f)).GetSafeNormal() * FMath::FRandRange(320.f, 560.f);
		}
	}

	Sound(TEXT("Impact"), FMath::FRandRange(.62f, .76f));
	Sound(TEXT("Wall"), FMath::FRandRange(.55f, .66f));
}

void ARougeFeedback::CritSpark(FVector Point)
{
	// 精准射击暴击：亮金色星芒标记，区别于信标的青蓝与炮击的环形
	Place(Marks, Point, FVector(15.f, 15.f, 15.f), FLinearColor(6.f, 4.2f, .8f), .1f);
	Place(Marks, Point + FVector(0.f, 0.f, 14.f), FVector(7.f, 7.f, 7.f), FLinearColor(7.f, 6.4f, 3.f), .13f);
}

ARougeFeedback::ARougeFeedback()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

void ARougeFeedback::Initialize(const FGreyboxTuningRow& Settings)
{
	Debris.Limit = FMath::Clamp(Settings.MaxChips, 1, 512);
	Marks.Limit = FMath::Clamp(Settings.MaxMarks, 1, 256);
	Glow.Limit = 96;   // 爆闪/火球/烟团球体槽
	Plumes.Limit = 32; // 火柱圆柱槽
	Volume = Settings.CombatVolume;
	DebrisLife = Settings.ChipLifetime;
	MarkLife = Settings.MarkLifetime;
	BloodLife = Settings.DeathTime;
	WindMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/Materials/M_WindFX.M_WindFX"));
	WindPlane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	for (const TCHAR* Name : {TEXT("Shot"), TEXT("Reload"), TEXT("Latch"), TEXT("Empty"),
		TEXT("Slash"), TEXT("Impact"), TEXT("Kill"), TEXT("Wall")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Greybox/Audio/S_M45_%s.S_M45_%s"), Name, Name);
		Sounds.Add(FName(Name), LoadObject<USoundWave>(nullptr, *Path));
	}
}

void ARougeFeedback::Sound(FName Name, float Pitch)
{
	if (USoundWave* Clip = Sounds.FindRef(Name))
	{
		UGameplayStatics::PlaySound2D(this, Clip, Volume, Pitch);
	}
}

ARougeFeedback::FPiece& ARougeFeedback::Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life, float ExpandFrom, EShape Shape)
{
	if (Pool.Cursor == Pool.Items.Num())
	{
		auto& Slot = Pool.Items.AddDefaulted_GetRef();
		if (Shape == EShape::Sphere) Slot.Mesh = RougeShapes::Sphere(RootComponent, NAME_None, Point, Size, Color);
		else if (Shape == EShape::Cylinder) Slot.Mesh = RougeShapes::Cylinder(RootComponent, NAME_None, Point, Size, Color);
		else Slot.Mesh = RougeShapes::Box(RootComponent, NAME_None, Point, Size, Color);
	}
	FPiece& Piece = Pool.Items[Pool.Cursor];
	Pool.Cursor = (Pool.Cursor + 1) % Pool.Limit;
	Piece.Mesh->SetWorldLocationAndRotation(Point, FRotator::ZeroRotator);
	Piece.Size = Size;
	Piece.MaxLife = FMath::Max(Life, .001f);
	Piece.ExpandFrom = ExpandFrom;
	Piece.Mesh->SetWorldScale3D(Size * ExpandFrom / 100.);
	Piece.Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color));
	Piece.Mesh->SetVisibility(true);
	Piece.Life = Life;
	Piece.Velocity = FVector::ZeroVector;
	Piece.bResting = false;
	Piece.bArc = false;
	Piece.ArcStart = FVector::ZeroVector;
	Piece.ArcEnd = FVector::ZeroVector;
	Piece.ArcElapsed = 0.f;
	Piece.ArcDuration = 0.f;
	Piece.ArcRadius = 0.f;
	Piece.ArcPower = 1.f;
	Piece.bArcOverfill = false;
	Piece.ArcTrail = 0.f;
	return Piece;
}

void ARougeFeedback::Eject(const FVector& Eye, const FVector& Aim)
{
	const FRotationMatrix Basis(Aim.Rotation());
	const FVector Right = Basis.GetUnitAxis(EAxis::Y);
	const FVector Up = Basis.GetUnitAxis(EAxis::Z);
	auto& Case = Place(Debris, Eye + Aim * 35 + Right * 15 - Up * 10,
		{3,1.3,1.3}, FLinearColor(1,.52,.06), DebrisLife);
	Case.Velocity = Right * 145 + Up * 120 - Aim * 18;
}

void ARougeFeedback::Wall(const FHitResult& Hit)
{
	Sound(TEXT("Wall"), FMath::FRandRange(.9f,1.1f));
	const FVector N = Hit.ImpactNormal;
	auto& Mark = Place(Marks, Hit.ImpactPoint + N * .2, {.25,6,6}, FLinearColor(.012,.008,.006), MarkLife);
	Mark.Mesh->SetWorldRotation(N.Rotation());
	for (int32 I = 0; I < 6; ++I)
	{
		auto& Chip = Place(Debris, Hit.ImpactPoint + N * 2, FVector(FMath::FRandRange(1.4f,3.8f)),
			I == 0 ? FLinearColor(3,1,.05) : FLinearColor(.24,.21,.18), BloodLife);
		Chip.Velocity = FMath::VRandCone(N, 1.3f) * FMath::FRandRange(100.f,320.f);
	}
}

void ARougeFeedback::Blood(FVector Point, FVector Direction, bool bKilled, bool bElite)
{
	Sound(bKilled ? TEXT("Kill") : TEXT("Impact"), bElite ? .8f : 1.f);
	const int32 Count = bKilled ? (bElite ? 36 : 26) : 9;
	for (int32 I = 0; I < Count; ++I)
	{
		const bool bArmor = bKilled && I % 3 == 0;
		const double Side = bArmor ? FMath::FRandRange(10.f,23.f) : FMath::FRandRange(3.f,8.f);
		const FVector Scatter = FMath::VRand();
		FLinearColor Color = I % 2 ? FLinearColor(1.15f,.005f,.01f) : FLinearColor(.44f,.003f,.008f);
		if (bArmor) Color = bElite ? FLinearColor(1,.44,.02) : FLinearColor(.06,.07,.09);
		auto& Piece = Place(Debris, Point + Scatter * (bKilled ? 30 : 9), FVector(Side),
			Color, bKilled ? DebrisLife : BloodLife);
		Piece.Velocity = Scatter * FMath::FRandRange(110.f,330.f) + Direction * (bKilled ? 125 : 45);
		Piece.Velocity.Z += bKilled ? 205 : 85;
	}
}

ARougeFeedback::FWindFx& ARougeFeedback::SpawnWindFx(const FVector& Pos0, const FVector& Pos1,
	const FVector& Scale0, const FVector& Scale1, const FRotator& Rot0, const FRotator& Rot1,
	const FLinearColor& Color, float Opacity0, float Opacity1, float Duration, float EaseTime)
{
	// 池上限 192 片；用满后循环覆盖最旧的一片
	constexpr int32 WindLimit = 192;
	FWindFx* Slot = nullptr;
	if (WindFx.Num() < WindLimit)
	{
		Slot = &WindFx.AddDefaulted_GetRef();
		Slot->Mesh = NewObject<UStaticMeshComponent>(this);
		Slot->Mesh->SetupAttachment(RootComponent);
		Slot->Mesh->SetStaticMesh(WindPlane);
		Slot->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slot->Mesh->SetGenerateOverlapEvents(false);
		Slot->Mesh->SetCastShadow(false);
		Slot->Mesh->SetTranslucentSortPriority(50);
		Slot->Mesh->RegisterComponent();
		Slot->Material = Slot->Mesh->CreateDynamicMaterialInstance(0, WindMaterial);
	}
	else
	{
		WindCursor = (WindCursor + 1) % WindLimit;
		Slot = &WindFx[WindCursor];
	}
	Slot->Pos0 = Pos0;
	Slot->Pos1 = Pos1;
	Slot->Scale0 = Scale0;
	Slot->Scale1 = Scale1;
	Slot->Rot0 = Rot0;
	Slot->Rot1 = Rot1;
	Slot->Color = Color;
	Slot->Opacity0 = Opacity0;
	Slot->Opacity1 = Opacity1;
	Slot->Duration = FMath::Max(0.02f, Duration);
	Slot->EaseTime = FMath::Max(0.01f, EaseTime);
	Slot->Time = 0.f;
	Slot->bActive = true;
	if (Slot->Material)
	{
		Slot->Material->SetVectorParameterValue(TEXT("Color"), Color);
		Slot->Material->SetScalarParameterValue(TEXT("Opacity"), Opacity0);
	}
	Slot->Mesh->SetWorldLocationAndRotation(Pos0, Rot0);
	Slot->Mesh->SetWorldScale3D(Scale0);
	Slot->Mesh->SetVisibility(true);
	return *Slot;
}

void ARougeFeedback::WindSlash(const FVector& Origin, const FVector& Direction, float Length, float Width)
{
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	FVector Dir = Direction;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	const float Yaw = Dir.Rotation().Yaw;
	const float W = FMath::Max(20.f, Width);
	const float L = FMath::Max(100.f, Length);
	// 1) 贴地风刃轨迹：沿施放方向迅速伸展的横向光带（暗青色）
	{
		const FVector Z(0.f, 0.f, -84.f);
		SpawnWindFx(Origin + Z + Dir * 30.f, Origin + Z + Dir * (L * 0.5f + 30.f),
			FVector(0.3f, W * 0.55f / 100.f, 1.f), FVector(L / 100.f, W * 0.55f / 100.f, 1.f),
			FRotator(0.f, Yaw, 0.f), FRotator(0.f, Yaw, 0.f),
			FLinearColor(0.18f, 0.95f, 1.50f), 0.45f, 0.f, 0.34f, 0.12f);
	}
	// 2) 贴地高亮窄带：强调「贯穿」的锋利中心线
	{
		const FVector Z(0.f, 0.f, -82.f);
		SpawnWindFx(Origin + Z + Dir * 30.f, Origin + Z + Dir * (L * 0.45f + 30.f),
			FVector(0.2f, W * 0.24f / 100.f, 1.f), FVector(L * 0.92f / 100.f, W * 0.24f / 100.f, 1.f),
			FRotator(0.f, Yaw, 0.f), FRotator(0.f, Yaw, 0.f),
			FLinearColor(1.30f, 4.6f, 6.2f), 0.95f, 0.f, 0.30f, 0.10f);
	}
	// 3) 竖直风刃锋面：宽=Width、高 140cm，从身前冲到最大长度（面向玩家可见）；
	//    后面叠两片错位残影，形成前快后慢的风刃层
	{
		const FVector Z(0.f, 0.f, -8.f);
		const FRotator BladeRot(0.f, Yaw + 90.f, 90.f);
		for (int32 Layer = 0; Layer < 3; ++Layer)
		{
			const float K = static_cast<float>(Layer);
			const float ScaleX = W * (1.45f - 0.18f * K) / 100.f;
			const float ScaleY = 1.4f - 0.25f * K;
			const float Alpha = 1.0f - 0.3f * K;
			const FLinearColor Color = Layer == 0 ? FLinearColor(1.35f, 4.9f, 6.6f) : FLinearColor(0.55f, 2.6f, 3.7f);
			SpawnWindFx(Origin + Z + Dir * FMath::Max(40.f, 70.f - 55.f * K), Origin + Z + Dir * FMath::Max(80.f, L - 75.f * K),
				FVector(ScaleX, ScaleY, 1.f), FVector(ScaleX, ScaleY, 1.f),
				BladeRot, BladeRot, Color, Alpha, 0.f, 0.30f + 0.04f * K, 0.20f);
		}
	}
}

void ARougeFeedback::WindTempest(const FVector& Origin, float Radius, bool bSecond)
{
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float R = FMath::Max(60.f, Radius);
	const int32 Segments = 24;
	const float Step = 2.f * PI / Segments;
	const float Arc = 2.f * PI * R / Segments;
	// 普通旋风斩：青白色环墙 + 贴地环带，顺时针扭转扩散；3 级回风二段：更亮、更白、反向旋转
	const FLinearColor WallColor = bSecond ? FLinearColor(1.30f, 4.2f, 5.4f) : FLinearColor(0.35f, 2.4f, 3.5f);
	const FLinearColor GroundColor = bSecond ? FLinearColor(1.00f, 3.4f, 4.2f) : FLinearColor(0.25f, 1.6f, 2.3f);
	const float Spin = bSecond ? -120.f : 80.f;
	const float StartRadius = R * (bSecond ? 0.30f : 0.40f);
	const float Duration = bSecond ? 0.38f : 0.42f;
	const float EaseTime = bSecond ? 0.14f : 0.16f;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * Step;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float AngleDeg = FMath::RadiansToDegrees(Angle);
		const FVector Pos0 = Origin + Radial * StartRadius;
		const FVector Pos1 = Origin + Radial * R;
		// 环墙：竖直切向面片（法线沿半径），高 130cm，中心在腰腹高度
		{
			const FVector Z(0.f, 0.f, -22.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.35f / 100.f, 1.3f, 1.f), FVector(Arc * 1.35f / 100.f, 1.3f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 90.f), FRotator(0.f, AngleDeg + 90.f + Spin, 90.f),
				WallColor, bSecond ? 0.92f : 0.95f, 0.f, Duration, EaseTime);
		}
		// 贴地环带：水平切向面片，让半径在地面上清晰可读
		{
			const FVector Z(0.f, 0.f, -86.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.35f / 100.f, 0.26f, 1.f), FVector(Arc * 1.35f / 100.f, 0.26f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 0.f), FRotator(0.f, AngleDeg + 90.f + Spin, 0.f),
				GroundColor, bSecond ? 0.62f : 0.55f, 0.f, Duration, EaseTime);
		}
	}
}

// =====================================================================
// 惊雷使（ARCH_02）特效：复用 M_WindFX + T_WindStreak 做黄白电弧
// =====================================================================

void ARougeFeedback::ThunderBolt(const FVector& Target)
{
	// 落雷：一串沿竖直方向抖动下落的亮黄方片（不透明、最醒目）+ 面向镜头的薄光晕 + 命中闪光
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	FVector P = Target + FVector(0.f, 0.f, 470.f);
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const FVector Next = Target + FVector(FMath::FRandRange(-26.f, 26.f), FMath::FRandRange(-26.f, 26.f),
			470.f - (Index + 1) * 47.f);
		Place(Marks, (P + Next) * .5f, FVector(13.f, 13.f, 58.f), Gold, .13f);
		P = Next;
	}
	Place(Marks, Target, FVector(36.f), FLinearColor(1.6f, 1.3f, 0.28f), .11f);
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	FVector CamLoc = Target + FVector(0.f, 0.f, 120.f);
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}
	FVector ToCam = CamLoc - Target;
	ToCam.Z = 0.f;
	const float FaceYaw = ToCam.IsNearlyZero() ? 0.f : ToCam.Rotation().Yaw + 90.f;
	const float Height = 460.f;
	const FVector Center = Target + FVector(0.f, 0.f, Height * 0.5f + 20.f);
	SpawnWindFx(Center, Center,
		FVector(1.5f, Height / 100.f, 1.f), FVector(1.0f, Height / 100.f, 1.f),
		FRotator(0.f, FaceYaw, 90.f), FRotator(0.f, FaceYaw, 90.f),
		FLinearColor(0.20f, 0.38f, 0.95f), 0.30f, 0.f, 0.22f, 0.05f);
	SpawnWindFx(Center, Center,
		FVector(0.8f, Height / 100.f, 1.f), FVector(0.3f, Height / 100.f, 1.f),
		FRotator(0.f, FaceYaw, 90.f), FRotator(0.f, FaceYaw, 90.f),
		FLinearColor(1.25f, 0.98f, 0.22f), 0.55f, 0.f, 0.20f, 0.05f);
}

void ARougeFeedback::ThunderArc(const FVector& From, const FVector& To, bool bSelfDetonate)
{
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	if (bSelfDetonate)
	{
		// 原地引爆：一圈向外炸开的亮黄碎片 + 命中闪光
		Place(Marks, From, FVector(34.f), FLinearColor(1.6f, 1.3f, 0.28f), .09f);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const float Angle = Index * 2.f * PI / 8.f + FMath::FRandRange(-0.2f, 0.2f);
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			Place(Marks, From + Out * FMath::FRandRange(34.f, 62.f) + FVector(0.f, 0.f, FMath::FRandRange(-10.f, 24.f)),
				FVector(16.f), Gold, .11f);
		}
		return;
	}
	// 两名敌人之间的弹射电弧：沿连线的亮黄方片折线 + 命中端闪光 + 薄光带
	const FVector Delta = To - From;
	const float Dist = Delta.Size2D();
	if (Dist < 8.f)
	{
		Place(Marks, To, FVector(20.f), Gold, .09f);
		return;
	}
	FVector Dir = Delta;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	const FVector Perp(-Dir.Y, Dir.X, 0.f);
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Dist / 55.f), 3, 9);
	for (int32 Index = 1; Index <= Count; ++Index)
	{
		const float T = static_cast<float>(Index) / (Count + 1);
		const FVector Point = From + Delta * T + Perp * FMath::FRandRange(-18.f, 18.f)
			+ FVector(0.f, 0.f, FMath::FRandRange(-8.f, 16.f));
		Place(Marks, Point, FVector(15.f), Gold, .13f);
	}
	Place(Marks, To, FVector(26.f), FLinearColor(1.6f, 1.3f, 0.28f), .10f);
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float Yaw = Dir.Rotation().Yaw;
	const FVector Mid = From + Delta * .5f;
	SpawnWindFx(Mid, Mid,
		FVector(Dist / 100.f, 0.32f, 1.f), FVector(Dist / 100.f, 0.15f, 1.f),
		FRotator(0.f, Yaw, 90.f), FRotator(0.f, Yaw, 90.f),
		FLinearColor(0.20f, 0.38f, 0.95f), 0.32f, 0.f, 0.14f, 0.03f);
	SpawnWindFx(Mid, Mid,
		FVector(Dist / 100.f, 0.13f, 1.f), FVector(Dist / 100.f, 0.06f, 1.f),
		FRotator(0.f, Yaw, 90.f), FRotator(0.f, Yaw, 90.f),
		FLinearColor(1.25f, 0.98f, 0.22f), 0.6f, 0.f, 0.14f, 0.03f);
}

void ARougeFeedback::ThunderRing(const FVector& Origin, float Radius)
{
	// 雷环：贴地亮黄方片环（不透明，环绕玩家）+ 向外扩散的薄金环带与低矮电栅
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	const float R = FMath::Max(60.f, Radius);
	const int32 Segments = 24;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * 2.f * PI / Segments;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Point = Origin + Radial * R;
		Place(Marks, FVector(Point.X, Point.Y, 8.f), FVector(26.f, 18.f, 8.f), Gold, .34f);
		Place(Marks, FVector(Point.X, Point.Y, 20.f), FVector(16.f, 12.f, 12.f),
			FLinearColor(1.05f, 0.82f, 0.15f), .30f);
	}
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float Step = 2.f * PI / Segments;
	const float Arc = 2.f * PI * R / Segments;
	const float StartRadius = R * 0.62f;
	const float GroundZ = 5.f - Origin.Z;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * Step;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float AngleDeg = FMath::RadiansToDegrees(Angle);
		const FVector Pos0 = Origin + Radial * StartRadius;
		const FVector Pos1 = Origin + Radial * R;
		{
			const FVector Z(0.f, 0.f, GroundZ);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.25f / 100.f, 0.28f, 1.f), FVector(Arc * 1.25f / 100.f, 0.28f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 0.f), FRotator(0.f, AngleDeg + 90.f, 0.f),
				FLinearColor(1.25f, 0.98f, 0.24f), 0.55f, 0.f, 0.30f, 0.12f);
		}
		{
			const FVector Z(0.f, 0.f, GroundZ + 18.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.25f / 100.f, 0.38f, 1.f), FVector(Arc * 1.25f / 100.f, 0.38f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 90.f), FRotator(0.f, AngleDeg + 90.f, 90.f),
				FLinearColor(0.20f, 0.38f, 0.95f), 0.34f, 0.f, 0.30f, 0.12f);
		}
	}
}

void ARougeFeedback::ThunderMarker(const FVector& Point)
{
	Place(Marks, Point, FVector(6.5f), FLinearColor(2.4f, 1.95f, 0.5f), .16f);
}

void ARougeFeedback::ThunderFatal(const FVector& Point)
{
	// 雷殛：自身落雷 + 8 道向外电弧 + 大闪光
	ThunderBolt(Point + FVector(0.f, 0.f, 20.f));
	Place(Marks, Point, FVector(54.f), FLinearColor(7.f, 6.f, 1.4f), .14f);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float Angle = Index * 2.f * PI / 8.f + 0.2f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		ThunderArc(Point, Point + Out * FMath::FRandRange(140.f, 210.f), false);
	}
}

void ARougeFeedback::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (FWindFx& Fx : WindFx)
	{
		if (!Fx.bActive)
		{
			continue;
		}
		Fx.Time += DeltaSeconds;
		const float Progress = FMath::Clamp(Fx.Time / Fx.Duration, 0.f, 1.f);
		const float EaseRaw = FMath::Clamp(Fx.Time / Fx.EaseTime, 0.f, 1.f);
		const float Ease = 1.f - FMath::Square(1.f - EaseRaw);   // 缓出：先快后慢
		const FVector Pos = FMath::Lerp(Fx.Pos0, Fx.Pos1, Ease);
		const FVector Scale = FMath::Lerp(Fx.Scale0, Fx.Scale1, Ease);
		const FRotator Rot = Fx.Rot0 + (Fx.Rot1 - Fx.Rot0) * Progress;
		const float Opacity = FMath::Lerp(Fx.Opacity0, Fx.Opacity1, Progress);
		Fx.Mesh->SetWorldLocationAndRotation(Pos, Rot);
		Fx.Mesh->SetWorldScale3D(Scale);
		if (Fx.Material)
		{
			Fx.Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		}
		if (Progress >= 1.f)
		{
			Fx.bActive = false;
			Fx.Mesh->SetVisibility(false);
		}
	}
	for (FPool* Pool : {&Debris, &Marks, &Glow, &Plumes})
	{
		for (FPiece& Piece : Pool->Items)
		{
			if (Piece.Life <= 0) continue;
			Piece.Life -= DeltaSeconds;
			if (Piece.Life <= 0)
			{
				Piece.Mesh->SetVisibility(false);
				continue;
			}
			// 迫击炮弹：按抛物线飞向命中点，到点后登记爆炸（等遍历结束再播放，避免改动碎片池）
			if (Pool == &Debris && Piece.bArc)
			{
				Piece.ArcElapsed += DeltaSeconds;
				const float U = FMath::Clamp(Piece.ArcElapsed / FMath::Max(Piece.ArcDuration, .01f), 0.f, 1.f);
				const float Dist = FVector::Dist2D(Piece.ArcStart, Piece.ArcEnd);
				const float Height = FMath::Clamp(Dist * .16f, 70.f, 300.f);
				const FVector Flat = FMath::Lerp(Piece.ArcStart, Piece.ArcEnd, U);
				FVector Pos = Flat;
				Pos.Z += Height * 4.f * U * (1.f - U);
				const FVector Tangent = (Piece.ArcEnd - Piece.ArcStart) + FVector(0.f, 0.f, Height * 4.f * (1.f - 2.f * U));
				if (!Tangent.IsNearlyZero()) Piece.Mesh->SetWorldRotation(Tangent.Rotation());
				Piece.Mesh->SetWorldLocation(Pos);
				// 沿弹道留下发光余烬（收集到 PendingTrails，遍历结束再写入 Glow 池）
				Piece.ArcTrail += DeltaSeconds;
				if (Piece.ArcTrail >= .016f)
				{
					Piece.ArcTrail = 0.f;
					PendingTrails.Add({Pos - Tangent.GetSafeNormal() * 8.f, FMath::FRandRange(7.f, 12.f)});
				}
				if (U >= 1.f)
				{
					PendingImpacts.Add({Piece.ArcEnd, Piece.ArcRadius, Piece.ArcPower, Piece.bArcOverfill});
					Piece.bArc = false;
					Piece.Life = 0.f;
					Piece.Mesh->SetVisibility(false);
				}
				continue;
			}
			// 爆闪/冲击波/烟团：在生命前 60% 内由 ExpandFrom 扩大到 1
			if (Piece.ExpandFrom != 1.f)
			{
				const float Age = 1.f - Piece.Life / Piece.MaxLife;
				const float Grow = FMath::Clamp(Age / .6f, 0.f, 1.f);
				Piece.Mesh->SetWorldScale3D(Piece.Size * FMath::Lerp(Piece.ExpandFrom, 1.f, FMath::Sqrt(Grow)) / 100.);
			}
			if (Piece.bResting) continue;
			// Debris 全部参与抛射物理；其余池只有带初速的烟团等会漂移
			if (Pool != &Debris && Piece.Velocity.IsNearlyZero()) continue;
			const FVector Start = Piece.Mesh->GetComponentLocation();
			Piece.Velocity.Z += GetWorld()->GetGravityZ() * DeltaSeconds;
			const FVector End = Start + Piece.Velocity * DeltaSeconds;
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				Piece.Mesh->SetWorldLocation(Hit.ImpactPoint + Hit.ImpactNormal * Piece.Mesh->Bounds.BoxExtent.GetMin());
				Piece.Velocity = Piece.Velocity.MirrorByVector(Hit.ImpactNormal) * .36;
				Piece.bResting = Piece.Velocity.SizeSquared() < FMath::Square(75.);
			}
			else
			{
				Piece.Mesh->SetWorldLocation(End);
				Piece.Mesh->AddLocalRotation(FRotator(360,180,470) * DeltaSeconds);
			}
		}
	}
	// 炮弹余烬：遍历结束后再写入 Glow 池
	if (PendingTrails.Num() > 0)
	{
		TArray<FTrailEmber> Trails = MoveTemp(PendingTrails);
		PendingTrails.Reset();
		for (const FTrailEmber& Trail : Trails)
		{
			Place(Glow, Trail.Point, FVector(Trail.Size), FLinearColor(2.3f, .62f, .08f), .16f, .55f, EShape::Sphere);
		}
	}
	// 炮弹落地：在遍历碎片池之后再播命中爆炸
	if (PendingImpacts.Num() > 0)
	{
		TArray<FArcImpact> Impacts = MoveTemp(PendingImpacts);
		PendingImpacts.Reset();
		for (const FArcImpact& Impact : Impacts)
		{
			MortarImpact(Impact.Point, Impact.Radius, Impact.Power, Impact.bOverfill);
		}
	}
}

// 短时轨迹只负责显示，不参与伤害判定。
void ARougeFeedback::CombatTrace(const FVector& From, const FVector& To, const FLinearColor& Color, float Width)
{
    const FVector Delta = To - From;
    const float Length = Delta.Size();
    if (Length < 1.f) return;
    auto& Beam = Place(Marks,(From+To)*.5f,FVector(Length,Width,Width),Color,.13f);
    Beam.Mesh->SetWorldRotation(Delta.Rotation());
    Place(Glow,From,FVector(Width*5.f),Color,.09f,.55f,EShape::Sphere);
    for (int32 I=1; I<=5; ++I)
        Place(Marks,FMath::Lerp(From,To,I/6.f),FVector(Width*2.f),Color,.18f);
}

void ARougeFeedback::SummonRift(const FVector& Center, const FLinearColor& Color, bool bArrival)
{
    const FVector Ground = Center - FVector(0,0,82);
    const int32 Count = bArrival ? 24 : 16;
    const float Radius = bArrival ? 105.f : 88.f;
    for (int32 I=0; I<Count; ++I)
    {
        const float Angle = 2.f*PI*I/Count;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        auto& Rim = Place(Marks,Ground+Radial*Radius,FVector(24,5,4),Color,.23f);
        Rim.Mesh->SetWorldRotation(FRotator(0,FMath::RadiansToDegrees(Angle)+90.f,0));
        auto& Spark = Place(Debris,Ground+Radial*(Radius*.65f)+FVector(0,0,12.f+(I%4)*19.f),
            FVector(5,5,bArrival ? 22.f : 13.f),Color,.28f);
        Spark.Velocity = FVector(0,0,bArrival ? 330.f : 160.f) + Radial*(bArrival ? 95.f : -30.f);
    }
    if (bArrival)
    {
        Place(Glow,Center,FVector(90),Color,.24f,.35f,EShape::Sphere);
        Sound(TEXT("Latch"),.75f);
    }
}

void ARougeFeedback::CoreOrbit(const FVector& Center, float Time, bool bUnlocked)
{
    const FLinearColor Color = bUnlocked ? FLinearColor(.2f,3,4) : FLinearColor(4,.8f,.12f);
    for (int32 I=0; I<8; ++I)
    {
        const float A = Time*2.f + I*2.f*PI/8.f;
        const FVector Offset(FMath::Cos(A)*46.f,FMath::Sin(A)*46.f,FMath::Sin(A*2.f)*19.f);
        Place(Marks,Center+Offset,FVector(7,7,12),Color,.22f);
    }
    Place(Glow,Center,FVector(19),Color,.22f,.65f,EShape::Sphere);
}
