#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Rocket.generated.h"


UCLASS()
class AQ3Rocket : public AActor
{
	GENERATED_BODY()
public:
	AQ3Rocket();
	virtual void Tick(float Dt) override;
	TWeakObjectPtr<AActor> Shooter; FVector Vel; int32 Weapon = 3; float RadMul = 1.f, DmgMul = 1.f;
	bool bVisual = false; FVector VisEnd = FVector::ZeroVector;                                  // a missile only drawn for a shot the Unity host fired: flies to VisEnd, blows up, hurts nobody
private:
	UPROPERTY() UStaticMeshComponent* Mesh;
	float Life = 6.f, TrailT = 0.f, TrailAge = 0.f; bool bModel = false, bFlash = false;
};

// A short-lived glowing sphere: explosions and muzzle flashes.
UCLASS()
class AQ3Blast : public AActor
{
	GENERATED_BODY()
public:
	AQ3Blast();
	virtual void Tick(float Dt) override;
	void Init(float Radius, const FLinearColor& C, float Time);
private:
	UPROPERTY() UStaticMeshComponent* Mesh;
	float T = 0.f, Total = .4f, R = 100.f;
};
