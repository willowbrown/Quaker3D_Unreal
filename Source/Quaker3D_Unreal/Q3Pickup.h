#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Pickup.generated.h"

UCLASS()
class AQ3Pickup : public AActor
{
	GENERATED_BODY()
public:
	AQ3Pickup();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Init(TCHAR InCode);
	TCHAR Code = 'H'; bool bRespawn = false;
	bool bPuppet = false;                                                                  // a pickup of a Unity-hosted game: the host decides who gets it and when it is back
	UPROPERTY(ReplicatedUsing = OnRep_Code) int32 CodeNet = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Taken) bool bTaken = false;
	UFUNCTION() void OnRep_Code();
	UFUNCTION() void OnRep_Taken();
private:
	UPROPERTY() UStaticMeshComponent* Mesh;
	float Spin = 0.f, BaseZ = 55.f, TakenT = 0.f; bool bBuilt = false;
};
