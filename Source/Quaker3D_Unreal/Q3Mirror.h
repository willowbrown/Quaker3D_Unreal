#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Mirror.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// A floor-to-ceiling mirror on a wall. A second camera stands where your eyes would be if you were behind the wall (your reflection point),
// looks back through the mirror's rectangle, and draws into a picture shown on the panel. It only draws while you are in front of it and facing it.
UCLASS()
class AQ3Mirror : public AActor
{
	GENERATED_BODY()
public:
	AQ3Mirror();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	// Centre of the panel, the direction it faces (into the room), its width along the wall and its height. Parent: the level actor; the mirror goes when that goes.
	void Setup(AActor* InParent, const FVector& InCentre, const FVector& InNormal, float InW, float InH);
	static inline bool bAny = false;          // a mirror exists: the local player then gets a body that only the mirror can see
private:
	TWeakObjectPtr<AActor> Parent;
	FVector Centre = FVector::ZeroVector, Normal = FVector(0, 1, 0); float W = 800.f, H = 450.f;
	UPROPERTY() UStaticMeshComponent* Panel = nullptr;
	UPROPERTY() USceneCaptureComponent2D* Cap = nullptr;
	UPROPERTY() UTextureRenderTarget2D* RT = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* Mat = nullptr;
};
