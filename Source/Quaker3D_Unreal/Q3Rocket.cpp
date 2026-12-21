#include "Q3Rocket.h"
#include "Q3Common.h"
#include "Q3Player.h"
#include "Q3Enemy.h"
#include "Q3Team.h"
#include "Q3Sfx.h"
#include "Q3Fx.h"
#include "Q3GunModel.h"
#include "Q3Shot.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AQ3Rocket::AQ3Rocket()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(60.f);
}

void AQ3Rocket::Tick(float Dt)
{
	Super::Tick(Dt);
	if (TrailAge == 0.f) Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::Whoosh, GetActorLocation(), .5f);
	if (!bModel)                                                                                // a missile, not a ball: body, red nose, tail fins and a burning exhaust
	{
		bModel = true;
		Q3Gun::FBuilder B{ this, Mesh, false };
		const FLinearColor Body(.55f, .56f, .52f), Red(.7f, .08f, .06f), Dark(.12f, .12f, .14f), Fire = FLinearColor(1.f, .5f, .1f);
		B.P(2, 0, 0, 0, 58, 9.f, 9.f, Body);                                                    // body
		B.P(4, 40, 0, 0, 24, 9.f, 9.f, Red);                                                    // nose cone
		B.P(2, 12, 0, 0, 5.f, 9.8f, 9.8f, Dark);                                                // band
		B.P(2, -24, 0, 0, 8.f, 8.f, 8.f, Dark);                                                 // motor
		for (int32 i = 0; i < 4; i++) { const float A = i * 90.f; B.P(0, -22, 0, 0, 14.f, 1.2f, 15.f, Red, 0, 0, A); }   // four fins
		B.P(4, -42, 0, 0, 30, 9.f, 9.f, Q3::Glow(Fire), 0, 180.f);                              // flame
		B.P(4, -52, 0, 0, 26, 5.f, 5.f, Q3::Glow(FLinearColor(1.f, .9f, .5f)), 0, 180.f);       // white-hot core
		UPointLightComponent* Lt = NewObject<UPointLightComponent>(this);
		Lt->SetupAttachment(Mesh); Lt->RegisterComponent(); Lt->SetRelativeLocation(FVector(-60.f, 0, 0));
		Lt->SetIntensity(2500.f); Lt->SetAttenuationRadius(700.f); Lt->SetLightColor(FLinearColor(1.f, .55f, .2f)); Lt->SetCastShadows(false);
	}
	{
		const FVector Fw = GetActorForwardVector();
		if (!bFlash) { bFlash = true; Q3Fx::LocalMuzzle(GetWorld(), GetActorLocation(), Fw, 3); }
		TrailAge += Dt; TrailT -= Dt; if (TrailT <= 0.f && TrailAge > .12f) { TrailT = .022f; Q3Fx::LocalSmoke(GetWorld(), GetActorLocation() - Fw * 52.f, -Fw * 40.f, 11.f, 1.0f); if (FMath::FRand() < .5f) Q3Fx::LocalSparks(GetWorld(), GetActorLocation() - Fw * 55.f, -Fw, 1, false, FLinearColor(1.f, .5f, .1f)); }
	}
	if (bVisual)
	{
		const FVector A = GetActorLocation(), B = A + Vel * Dt;
		if (FVector::DotProduct(VisEnd - B, Vel) <= 0.f)
		{
			const FQ3Weapon& W = Q3Weapons::Get(Weapon); Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::Explosion, VisEnd, 1.f); Q3Fx::Blast(GetWorld(), VisEnd, W.Splash * 100.f * .6f, W.Color, .45f); Destroy(); return;
		}
		SetActorLocation(B); return;
	}
	if (!HasAuthority()) return;
	Life -= Dt;
	const FVector A = GetActorLocation(), B = A + Vel * Dt;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Rocket), true, this);
	if (Shooter.IsValid()) P.AddIgnoredActor(Shooter.Get());
	FHitResult H; bool bHit = GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_Visibility, P);
	FVector Hit = bHit ? H.ImpactPoint + H.ImpactNormal * 12.f : B; AActor* Direct = bHit ? H.GetActor() : nullptr;
	auto Near = [&](AActor* V)                                                                  // people are hit by distance: the player's capsule is not traced
	{
		if (!V || V == Shooter.Get() || !Q3Combat::CanHurt(Shooter.Get(), V)) return;
		const FVector C = V->GetActorLocation(), AB = B - A; const float T = FMath::Clamp(FVector::DotProduct(C - A, AB) / FMath::Max(1.f, AB.SizeSquared()), 0.f, 1.f);
		if (FVector::Dist(C, A + AB * T) < 75.f) { bHit = true; Hit = A + AB * T; Direct = V; }
	};
	for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (!It->bDead) Near(*It);
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead) Near(*It);
	if (bHit || Life <= 0.f)
	{
		const FVector At = Hit;
		if (Shooter.IsValid())
		{
			const FQ3Weapon& W = Q3Weapons::Get(Weapon);
			AController* Ctl = Cast<APawn>(Shooter.Get()) ? Cast<APawn>(Shooter.Get())->GetController() : nullptr;
			if (Direct && (Cast<AQ3Enemy>(Direct) || Cast<AQ3Bot>(Direct) || Cast<AQ3Player>(Direct)) && Q3Combat::CanHurt(Shooter.Get(), Direct) && Direct != Shooter.Get())
				UGameplayStatics::ApplyDamage(Direct, (float)FMath::RandRange(W.DmgMin, W.DmgMax) * DmgMul, Ctl, Shooter.Get(), nullptr);
			if (AQ3Player* Sp = Cast<AQ3Player>(Shooter.Get())) Sp->Explode(At, Weapon, Direct);
			else { Q3Sfx::Play(GetWorld(), Q3Sfx::Explosion, At, 1.f); Q3Fx::Blast(GetWorld(), At, W.Splash * 100.f * RadMul * .6f, W.Color, .45f); Q3Combat::Splash(GetWorld(), At, Weapon, Shooter.Get(), Direct, RadMul, DmgMul); Q3Fx::Shake(GetWorld(), At, 10.f); }
		}
		Destroy();
		return;
	}
	SetActorLocation(B); if (!Vel.IsNearlyZero()) SetActorRotation(Vel.Rotation());
}

AQ3Blast::AQ3Blast()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void AQ3Blast::Init(float Radius, const FLinearColor& C, float Time)
{
	R = Radius; Total = Time;
	Mesh->SetStaticMesh(Q3::SphereMesh());
	Mesh->SetMaterial(0, Q3::Mat(this, C * 2.5f));
	Mesh->SetWorldScale3D(FVector(R / 100.f * .3f));
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent); L->RegisterComponent();
	L->SetIntensity(Radius * 150.f); L->SetAttenuationRadius(Radius * 5.f + 200.f); L->SetLightColor(C); L->SetCastShadows(false);
}

void AQ3Blast::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	const float K = FMath::Clamp(T / FMath::Max(.01f, Total), 0.f, 1.f);
	Mesh->SetWorldScale3D(FVector(R / 100.f * (.3f + .7f * K) * (1.f - K * .5f)));
	if (T >= Total) Destroy();
}
