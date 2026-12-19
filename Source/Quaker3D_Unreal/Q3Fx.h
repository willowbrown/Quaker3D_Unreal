#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Fx.generated.h"

// A chunk of gore or a blood droplet: flies, falls, and settles as a flat stain.
UCLASS()
class AQ3Gib : public AActor
{
	GENERATED_BODY()
public:
	AQ3Gib();
	virtual void Tick(float Dt) override;
	void Init(const FVector& V, float Size, const FLinearColor& C, bool bBlood);
private:
	UPROPERTY() UStaticMeshComponent* Mesh;
	FVector Vel = FVector::ZeroVector, Axis = FVector::UpVector; float Spin = 0.f, Size = 10.f; bool bBlood = false, bLanded = false;
};

namespace Q3Fx
{
	extern float ShakeMag;                       // screen shake, decays by itself
	// these go through the director so every machine of a network game sees them (single player: local)
	void Blood(UWorld* W, const FVector& At, const FVector& Dir, int32 N, float Speed);
	void Gibs(UWorld* W, const FVector& At, const FLinearColor& C, float Mult);
	void Shake(UWorld* W, const FVector& At, float Mag);
	void Blast(UWorld* W, const FVector& At, float Radius, const FLinearColor& C, float Time);
	void Tracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& C, bool bThick);
	// this machine only
	void LocalBlood(UWorld* W, const FVector& At, const FVector& Dir, int32 N, float Speed);
	void LocalGibs(UWorld* W, const FVector& At, const FLinearColor& C, float Mult);
	void LocalShake(const FVector& At, const FVector& CamAt, float Mag);
	void LocalBlast(UWorld* W, const FVector& At, float Radius, const FLinearColor& C, float Time);
	void LocalTracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& C, bool bThick);
}
