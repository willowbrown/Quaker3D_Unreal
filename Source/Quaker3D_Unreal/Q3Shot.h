#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Shot.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

// One short-lived particle: a spark, a puff of smoke, a flame, a shell casing, a streak of tracer fire.
// Kind 0 cube, 1 sphere, 2 cylinder. Size is in cm (full size). Flags: 1 stretch along the way it flies, 2 bounce off walls and come to rest, 4 puff (swells, then shrinks away).
UCLASS()
class AQ3Bit : public AActor
{
	GENERATED_BODY()
public:
	AQ3Bit();
	virtual void Tick(float Dt) override;
	void Init(int32 InKind, const FLinearColor& C, const FVector& InVel, const FVector& Size, float InEnd, float InLife, float InGrav, float InDrag, int32 InFlags);
	void AddLight(const FLinearColor& C, float Intensity, float Radius);
	static AQ3Bit* Make(UWorld* W, const FVector& At, int32 Kind, const FLinearColor& C, const FVector& Vel, const FVector& Size, float End, float Life, float Grav, float Drag, int32 Flags);
private:
	UPROPERTY() UStaticMeshComponent* Mesh;
	UPROPERTY() UPointLightComponent* Lt = nullptr;
	UPROPERTY() UMaterialInterface* GlowRef = nullptr;
	FVector Vel = FVector::ZeroVector, Scale0 = FVector::OneVector; float EndMul = 1.f, Life = 1.f, Age = 0.f, Grav = 0.f, Drag = 0.f, LtI = 0.f; int32 Flags = 0; bool bRest = false;
};

// A straight beam (a railgun shot, an enemy fireball) or a jagged flickering one (the lightning gun).
UCLASS()
class AQ3Beam : public AActor
{
	GENERATED_BODY()
public:
	AQ3Beam();
	virtual void Tick(float Dt) override;
	void Init(int32 InMode, const FVector& From, const FVector& To, const FLinearColor& Core, const FLinearColor& Glow, float Width, float InLife);
private:
	void Rebuild();
	UPROPERTY() UInstancedStaticMeshComponent* CoreI;
	UPROPERTY() UInstancedStaticMeshComponent* GlowI;
	UPROPERTY() UInstancedStaticMeshComponent* HelixI;
	UPROPERTY() UPointLightComponent* LtA = nullptr;
	UPROPERTY() UPointLightComponent* LtB = nullptr;
	FVector P0 = FVector::ZeroVector, P1 = FVector::ZeroVector; float W0 = 3.f, Life = .5f, Age = 0.f, Redo = 0.f; int32 Mode = 0;
};

namespace Q3Fx
{
	void LocalTracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& C, bool bThick, int32 Weapon);
	void LocalMuzzle(UWorld* W, const FVector& At, const FVector& Dir, int32 Weapon);
	void LocalSparks(UWorld* W, const FVector& At, const FVector& Normal, int32 N, bool bEnergy, const FLinearColor& C);
	void LocalImpact(UWorld* W, const FVector& At, const FLinearColor& C);
	void LocalExplosion(UWorld* W, const FVector& At, float Radius);
	void LocalFlame(UWorld* W, const FVector& From, const FVector& To);
	void LocalSaw(UWorld* W, const FVector& From, const FVector& To);
	void LocalSmoke(UWorld* W, const FVector& At, const FVector& Drift, float Size, float Life);
	void LocalShell(UWorld* W, const FVector& At, const FVector& Dir, bool bShotgun);
}
