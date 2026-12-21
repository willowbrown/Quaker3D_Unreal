#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Human.h"
#include "Q3Preview.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

// The turning picture of your character on the Character screen: a body far below the map, a camera pointed at it and two lights.
UCLASS()
class AQ3Preview : public AActor
{
	GENERATED_BODY()
public:
	AQ3Preview();
	virtual void Tick(float Dt) override;
	void Setup();
	UPROPERTY() UTextureRenderTarget2D* RT = nullptr;
	float Yaw = 12.f; bool bShow = false; FString Dbg; int32 NTick = 0;
private:
	UPROPERTY() USceneCaptureComponent2D* Cap = nullptr;
	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() USceneComponent* BodyRoot = nullptr;
	Q3Human::FHuman PH;
	FString BuiltKey;
};
