#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RougeFeedback.generated.h"

class USoundWave;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
struct FGreyboxTuningRow;

// 仅负责世界中的短时表现。两组循环复用的方块不参与伤害判定。
UCLASS()
class ARougeFeedback : public AActor
{
	GENERATED_BODY()

public:
	ARougeFeedback();
	void Initialize(const FGreyboxTuningRow& Settings);
	void Sound(FName Name, float Pitch = 1.f);
	void Eject(const FVector& Eye, const FVector& Aim);
	void Wall(const FHitResult& Hit);
	void Blood(FVector Point, FVector Direction, bool bKilled, bool bElite);
	void HeatMarker(FVector Point);
    void CombatTrace(const FVector& From, const FVector& To, const FLinearColor& Color, float Width);
    void SummonRift(const FVector& Center, const FLinearColor& Color, bool bArrival);
    void CoreOrbit(const FVector& Center, float Time, bool bUnlocked);
	void ElementMarker(FVector Point, int32 Element);
	void HeatBurst(FVector Point, float Radius);
	// 疾风剑豪技能特效：起风斩直线风刃 / 旋风斩范围环（bSecond = 3 级回风二段）
	void WindSlash(const FVector& Origin, const FVector& Direction, float Length, float Width);
	void WindTempest(const FVector& Origin, float Radius, bool bSecond);
	// 惊雷使技能特效：落雷 / 电弧弹射（bSelfDetonate = 原地引爆闪光）/ 雷环 / 电荷标记 / 雷殛
	void ThunderBolt(const FVector& Target);
	void ThunderArc(const FVector& From, const FVector& To, bool bSelfDetonate);
	void ThunderRing(const FVector& Origin, float Radius);
	void ThunderMarker(const FVector& Point);
	void ThunderFatal(const FVector& Point);
	void BeaconMarker(FVector Point);
	/** 机械大师炮击 / 炮台爆炸：白热核心闪光 + 双层冲击波环 + 飞散火花残骸 + 烟尘，Power 控制规模（1=回收协议爆炸） */
	void Explosion(FVector Point, float Radius, float Power = 1.f);
	/** 火力支援迫击炮开炮瞬间：炮口爆闪 + 喷出的烟团 + 琥珀火星 */
	void MortarLaunch(const FVector& Muzzle, const FVector& Direction, float Power = 1.f);
	/** 火力支援迫击炮：抛物线炮弹从炮口飞向命中点，落地时播放 MortarImpact（伤害仍在发射瞬间结算） */
	void MortarShot(const FVector& From, const FVector& To, float Radius, float Power, bool bOverfill);
	/** 火力支援迫击炮命中：琥珀火球 + 双层地面气浪环 + 竖向着尘火柱 + 烟柱 + 高抛火花残骸（与回收协议的青蓝爆炸区分） */
	void MortarImpact(const FVector& Point, float Radius, float Power, bool bOverfill);
	void CritSpark(FVector Point);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece
	{
		UStaticMeshComponent* Mesh = nullptr;
		FVector Velocity = FVector::ZeroVector;
		FVector Size = FVector(1);
		float Life = 0;
		float MaxLife = 1;
		float ExpandFrom = 1;
		bool bResting = false;
		/** 迫击炮弹：沿抛物线从 ArcStart 飞至 ArcEnd，落地后触发延迟爆炸 */
		bool bArc = false;
		FVector ArcStart = FVector::ZeroVector;
		FVector ArcEnd = FVector::ZeroVector;
		float ArcElapsed = 0;
		float ArcDuration = 0;
		float ArcRadius = 0;
		float ArcPower = 1;
		bool bArcOverfill = false;
		/** 炮弹拖尾余烬的累计计时 */
		float ArcTrail = 0;
	};

	/** 炮弹飞行期间不做物理；落地后再播爆炸，避免在遍历碎片池时改动池 */
	struct FArcImpact
	{
		FVector Point = FVector::ZeroVector;
		float Radius = 0;
		float Power = 1;
		bool bOverfill = false;
	};
	TArray<FArcImpact> PendingImpacts;

	/** 炮弹飞行时沿弹道留下的发光余烬（遍历结束后再写入池） */
	struct FTrailEmber
	{
		FVector Point = FVector::ZeroVector;
		float Size = 8.f;
	};
	TArray<FTrailEmber> PendingTrails;

	struct FPool
	{
		TArray<FPiece> Items;
		int32 Cursor = 0;
		int32 Limit = 0;
	};

	// 半透明自发光面片（M_WindFX + /Engine/BasicShapes/Plane）：按时间缓出插值位置/缩放，旋转与透明度按进度线性插值
	struct FWindFx
	{
		UStaticMeshComponent* Mesh = nullptr;
		UMaterialInstanceDynamic* Material = nullptr;
		FVector Pos0 = FVector::ZeroVector;
		FVector Pos1 = FVector::ZeroVector;
		FVector Scale0 = FVector::OneVector;
		FVector Scale1 = FVector::OneVector;
		FRotator Rot0 = FRotator::ZeroRotator;
		FRotator Rot1 = FRotator::ZeroRotator;
		FLinearColor Color = FLinearColor::White;
		float Opacity0 = 0;
		float Opacity1 = 0;
		float Duration = 0;
		float EaseTime = 0;
		float Time = 0;
		bool bActive = false;
	};

	FPool Debris;
	FPool Marks;
	TArray<FWindFx> WindFx;
	int32 WindCursor = 0;
	FPool Glow;    // 球体：爆闪 / 火球 / 烟团
	FPool Plumes;  // 圆柱：火柱 / 烟柱
	UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Sounds;
	UPROPERTY() TObjectPtr<UMaterialInterface> WindMaterial;
	UPROPERTY() TObjectPtr<UStaticMesh> WindPlane;
	float Volume = 0;
	float DebrisLife = 0;
	float MarkLife = 0;
	float BloodLife = 0;
	/** 扩展形状：同池槽位固定用同一种基础体（方块碎片 / 圆球爆闪 / 圆柱火柱） */
	enum class EShape : uint8 { Box, Sphere, Cylinder };
	/** ExpandFrom < 1 时：从 Size*ExpandFrom 在 Life 前 60% 内扩大到 Size，用于爆闪/冲击波/火球/烟团 */
	FPiece& Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life,
		float ExpandFrom = 1.f, EShape Shape = EShape::Box);
	FWindFx& SpawnWindFx(const FVector& Pos0, const FVector& Pos1, const FVector& Scale0, const FVector& Scale1,
		const FRotator& Rot0, const FRotator& Rot1, const FLinearColor& Color, float Opacity0, float Opacity1,
		float Duration, float EaseTime);
};
