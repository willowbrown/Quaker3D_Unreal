#pragma once
// A Team Battle soldier: one of the Microsoft Rocketbox military avatars (MIT licence, see ThirdParty-Rocketbox.txt).
// The pose is set bone by bone: the avatar's own idle / walk / run / crouch animation, then the arms reach for the game's rifle.
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "Q3Soldier.generated.h"

class UAnimSequence;

UCLASS()
class UQ3SoldierMesh : public UPoseableMeshComponent
{
	GENERATED_BODY()
public:
	// Adds a soldier under Model. Returns null if the avatar assets are missing (the old block soldier is then kept).
	static UQ3SoldierMesh* Attach(AActor* Owner, USceneComponent* Model, bool bFemale, uint32 Variant, const FLinearColor& TeamColor);
	static UQ3SoldierMesh* Find(const USceneComponent* Model);

	void Animate(float Now);
	void Hold(const USceneComponent* GripL, const USceneComponent* GripR, const FTransform& ModelT);

private:
	UPROPERTY() UAnimSequence* Idle = nullptr;
	UPROPERTY() UAnimSequence* Walk = nullptr;
	UPROPERTY() UAnimSequence* Run = nullptr;
	UPROPERTY() UAnimSequence* Crouch = nullptr;
	UAnimSequence* Playing = nullptr;
	float AnimTime = 0.f, LastNow = -1.f, Speed = 0.f;
	FVector LastAt = FVector::ZeroVector;

	void Sample(const UAnimSequence* Seq, float Time);
	void Reach(const TCHAR* Side, const FVector& Target, const FVector& Pole);
};
