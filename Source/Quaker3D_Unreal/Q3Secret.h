#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Secret.generated.h"

// A cracked wall hiding a one-cell alcove with a prize. Shoot or blast it open. Server owns it, clients see it through replication.
UCLASS()
class AQ3SecretWall : public AActor
{
	GENERATED_BODY()
public:
	AQ3SecretWall();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Init(int32 InLevel, float InHeight);                 // server
	void Crack(float Dmg);                                    // server: a bullet or blast hit it
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 LevelNo = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) float Height = 450.f;
	UFUNCTION() void OnRep_Look();
private:
	void BuildLook();
	UPROPERTY() UStaticMeshComponent* Mesh;
	float Hp = 45.f; bool bBuilt = false, bOpened = false;
};
