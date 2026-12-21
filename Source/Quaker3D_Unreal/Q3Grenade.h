#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Grenade.generated.h"

// A hand grenade a bot lobs over cover. It flies a fixed arc from the thrower's hand to the spot it was aimed at and goes off on landing.
UCLASS()
class AQ3Grenade : public AActor
{
	GENERATED_BODY()
public:
	AQ3Grenade();
	virtual void Tick(float Dt) override;
	void Throw(AActor* InShooter, const FVector& InFrom, const FVector& InTo);
	static float FlightTime(float Dist) { return FMath::Clamp(Dist / 1100.f, .8f, 2.f); }
	static float Apex(float Dist) { return 320.f + Dist * .08f; }
	static constexpr float Radius = 500.f, Damage = 85.f;
private:
	TWeakObjectPtr<AActor> Shooter; FVector From = FVector::ZeroVector, To = FVector::ZeroVector; float Age = 0.f, Flight = 1.f, ApexH = 400.f; bool bBuilt = false;
	UPROPERTY() USceneComponent* Spin = nullptr;
};
