#include "Q3Grenade.h"
#include "Q3Common.h"
#include "Q3Player.h"
#include "Q3Team.h"
#include "Q3Sfx.h"
#include "Q3Fx.h"
#include "Q3Shot.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AQ3Grenade::AQ3Grenade()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(60.f);
}

void AQ3Grenade::Throw(AActor* InShooter, const FVector& InFrom, const FVector& InTo)
{
	Shooter = InShooter; From = InFrom; To = InTo; const float D = FVector::Dist(From, To); Flight = FlightTime(D); ApexH = Apex(D);
	SetActorLocation(From);
}

void AQ3Grenade::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBuilt)                                                                                 // an olive-green egg with a pin ring
	{
		bBuilt = true;
		Q3::Prim(this, RootComponent, 1, 0, 0, 0, .1f, .13f, .1f, FLinearColor(.12f, .17f, .08f));
		Q3::Prim(this, RootComponent, 2, 0, .075f, 0, .03f, .02f, .03f, FLinearColor(.5f, .5f, .52f));
	}
	if (!HasAuthority()) return;                                                                 // the server flies it, everybody else receives the position
	Age += Dt; const float S = FMath::Clamp(Age / Flight, 0.f, 1.f);
	SetActorLocation(FMath::Lerp(From, To, S) + FVector(0, 0, 4.f * ApexH * S * (1.f - S)));
	AddActorLocalRotation(FRotator(540.f * Dt, 360.f * Dt, 0));
	if (S < 1.f) return;
	const FVector At = To + FVector(0, 0, 30.f);
	Q3Sfx::Play(GetWorld(), Q3Sfx::Explosion, At, 1.f);
	Q3Fx::Blast(GetWorld(), At, Radius * .55f, FLinearColor(1.f, .6f, .15f), .45f);
	AController* Ctl = Cast<APawn>(Shooter.Get()) ? Cast<APawn>(Shooter.Get())->GetController() : nullptr;
	auto Hit = [&](AActor* V)
	{
		if (!V || !Shooter.IsValid() || !Q3Combat::CanHurt(Shooter.Get(), V)) return;
		const float D = FVector::Dist(V->GetActorLocation(), At); if (D >= Radius) return;
		UGameplayStatics::ApplyDamage(V, FMath::Max(5.f, Damage * (1.f - D / Radius)), Ctl, Shooter.Get(), nullptr);
	};
	for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (!It->bDead) Hit(*It);
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead) Hit(*It);
	Destroy();
}
