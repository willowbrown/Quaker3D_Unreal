#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Fire.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;

// Real-looking fire for the braziers, the same recipe as the Unity game: soft flame puffs that rise, shrink and cool from white-yellow through
// orange to dark red, a bright core, flying embers and a little smoke. Every puff is a camera-facing picture of a soft blob drawn from a pool,
// and the whole thing only runs while the player is near.
UCLASS()
class AQ3Fire : public AActor
{
	GENERATED_BODY()
public:
	AQ3Fire();
	virtual void Tick(float Dt) override;
	void Init(float InScale);
private:
	struct FPuff
	{
		UStaticMeshComponent* C = nullptr; UMaterialInstanceDynamic* M = nullptr;
		FVector P = FVector::ZeroVector, V = FVector::ZeroVector; float Age = 0.f, Life = 0.f, Size = 1.f, Roll = 0.f, Spin = 0.f, Seed = 0.f; int32 Layer = 0; bool bLive = false;
	};
	void Step(float Dt, const FVector& Cam, bool bDraw);
	void Emit(int32 Layer);
	FPuff* Take(int32 Layer);
	UPROPERTY() UPointLightComponent* Lt = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Comps;
	TArray<FPuff> Pool[4];
	float Acc[4] = { 0, 0, 0, 0 }, Scale = 1.f, Ph = 0.f, Clock = 0.f; bool bWarm = false, bShown = false;
};
