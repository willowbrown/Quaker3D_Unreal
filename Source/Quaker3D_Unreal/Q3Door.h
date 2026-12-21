#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Door.generated.h"

// A locked iron door that seals a vault. Walk up to it carrying the gold key and it slides open (the key is used up).
UCLASS()
class AQ3LockedDoor : public AActor
{
	GENERATED_BODY()
public:
	AQ3LockedDoor();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Init(int32 InLevel, float InHeight);                // server
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 LevelNo = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) float Height = 450.f;
	UPROPERTY(ReplicatedUsing = OnRep_Open) bool bOpen = false;
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Open();
private:
	void BuildLook();
	UPROPERTY() UStaticMeshComponent* Mesh;
	TArray<UStaticMeshComponent*> Trim;
	FVector Home = FVector::ZeroVector; float Slide = 0.f, NextHint = 0.f; bool bBuilt = false, bHomeSet = false;
};
