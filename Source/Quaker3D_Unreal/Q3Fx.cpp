#include "Q3Fx.h"
#include "Kismet/GameplayStatics.h"
#include "Q3Common.h"
#include "Engine/World.h"
#include "Q3GameMode.h"
#include "Q3Rocket.h"
#include "Q3Shot.h"

float Q3Fx::ShakeMag = 0.f;
static TArray<TWeakObjectPtr<AQ3Gib>> GStains;

AQ3Gib::AQ3Gib()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void AQ3Gib::Init(const FVector& V, float InSize, const FLinearColor& C, bool bInBlood)
{
	Vel = V; Size = InSize; bBlood = bInBlood;
	Axis = FMath::VRand(); Spin = FMath::FRandRange(200.f, 700.f);
	Mesh->SetStaticMesh(Q3::CubeMesh());
	Mesh->SetMaterial(0, Q3::Shared(C));
	Mesh->SetWorldScale3D(FVector(Size / 100.f));
	SetLifeSpan(bBlood ? 2.5f : 30.f);
}

void AQ3Gib::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bLanded) return;
	Vel.Z -= 1900.f * Dt;
	const FVector A = GetActorLocation(), B = A + Vel * Dt;
	FHitResult H; FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Gib), false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_WorldStatic, P))
	{
		bLanded = true; SetActorTickEnabled(false);
		SetActorLocation(H.ImpactPoint + H.ImpactNormal * (bBlood ? 1.f : Size * .3f));
		if (bBlood) { SetActorRotation(FRotator::ZeroRotator); SetActorScale3D(FVector(Size / 100.f * FMath::FRandRange(2.f, 4.f), Size / 100.f * FMath::FRandRange(2.f, 4.f), .012f)); }
		SetLifeSpan(bBlood ? 4.f : 25.f);
		GStains.Add(this);
		GStains.RemoveAll([](const TWeakObjectPtr<AQ3Gib>& G) { return !G.IsValid(); });
		while (GStains.Num() > 180) { if (GStains[0].IsValid()) GStains[0]->Destroy(); GStains.RemoveAt(0); }
		return;
	}
	SetActorLocation(B);
	AddActorLocalRotation(FQuat(Axis, FMath::DegreesToRadians(Spin * Dt)));
}

static constexpr float PuddleBubbling = 4.f, PuddleLife = 5.5f;

AQ3Puddle::AQ3Puddle()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AQ3Puddle::Add(UStaticMesh* M, UMaterialInterface* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M); C->SetMaterial(0, Mat); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
	C->SetupAttachment(RootComponent); C->RegisterComponent(); C->SetWorldScale3D(FVector::ZeroVector);
	return C;
}

void AQ3Puddle::Init(float Radius, const FLinearColor& C)
{
	R = Radius;
	UMaterialInterface* Wet = Q3::Shared(C);
	for (int32 i = 0; i < 6; i++)                                                       // one round pool and a few blots round its edge
	{
		const float A = FMath::FRand() * 2.f * PI, Off = i == 0 ? 0.f : R * FMath::FRandRange(.55f, .85f), S = i == 0 ? R * 2.f : R * FMath::FRandRange(.5f, 1.f);
		DiscAt.Add(FVector4(FMath::Cos(A) * Off, FMath::Sin(A) * Off, S, S * FMath::FRandRange(.75f, 1.f)));
		Discs.Add(Add(Q3::CylMesh(), Wet));
	}
	UMaterialInterface* Froth = Q3::Shared(FMath::Lerp(C, FLinearColor::White, .12f));
	for (int32 i = 0; i < 9; i++)
	{
		FBubble B; B.Age = -FMath::FRandRange(0.f, .7f); Bubbles.Add(B);
		Domes.Add(Add(Q3::SphereMesh(), Froth));
	}
	SetLifeSpan(PuddleLife);
}

void AQ3Puddle::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	const float Grow = FMath::Clamp(Age / .5f, 0.f, 1.f), Drain = 1.f - FMath::Clamp((Age - PuddleBubbling) / (PuddleLife - PuddleBubbling), 0.f, 1.f), K = Grow * Drain;
	for (int32 i = 0; i < Discs.Num(); i++)
	{
		const FVector4& D = DiscAt[i];
		Discs[i]->SetRelativeLocation(FVector(D.X * K, D.Y * K, .8f + i * .12f));
		Discs[i]->SetRelativeScale3D(FVector(D.Z * K / 100.f, D.W * K / 100.f, .012f));
	}
	for (int32 i = 0; i < Domes.Num(); i++)
	{
		FBubble& B = Bubbles[i];
		B.Age += Dt;
		if (B.Age >= B.Life)                                                            // popped: a new one swells somewhere else
		{
			const float A = FMath::FRand() * 2.f * PI, Off = FMath::Sqrt(FMath::FRand()) * R * .75f;
			B.Age = 0.f; B.Life = FMath::FRandRange(.3f, .7f); B.Size = FMath::FRandRange(9.f, 24.f); B.At = FVector2D(FMath::Cos(A), FMath::Sin(A)) * Off;
		}
		const float S = B.Age > 0.f && Age < PuddleBubbling ? B.Size * FMath::Sqrt(B.Age / B.Life) * Grow : 0.f;
		Domes[i]->SetRelativeLocation(FVector(B.At.X, B.At.Y, 1.5f));
		Domes[i]->SetRelativeScale3D(FVector(S / 100.f, S / 100.f, S * .8f / 100.f));
	}
}

namespace Q3Fx
{
	void LocalBlood(UWorld* W, const FVector& At, const FVector& Dir, int32 N, float Speed)
	{
		for (int32 i = 0; i < N; i++)
			if (AQ3Gib* G = W->SpawnActor<AQ3Gib>(At + FMath::VRand() * 12.f, FRotator::ZeroRotator))
				G->Init((Dir + FMath::VRand() * .8f).GetSafeNormal() * Speed * FMath::FRandRange(.4f, 1.f) + FVector(0, 0, Speed * .3f), FMath::FRandRange(5.f, 11.f), FLinearColor(.45f + FMath::FRand() * .2f, .02f, .02f), true);
	}
	void LocalGibs(UWorld* W, const FVector& At, const FLinearColor& C, float Mult)
	{
		LocalBlood(W, At, FVector::UpVector, FMath::RoundToInt(40 * Mult), 650.f * FMath::Sqrt(Mult));
		for (int32 i = 0; i < FMath::RoundToInt(10 * Mult); i++)
			if (AQ3Gib* G = W->SpawnActor<AQ3Gib>(At + FMath::VRand() * 40.f, FRotator::ZeroRotator))
				G->Init(FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(300.f, 800.f)), FMath::FRandRange(18.f, 36.f), i % 3 == 0 ? FLinearColor(.55f, .05f, .05f) : C, false);
	}
	void LocalShake(const FVector& At, const FVector& CamAt, float Mag)
	{
		ShakeMag = FMath::Max(ShakeMag, Mag * FMath::Clamp(1.2f - FVector::Dist(At, CamAt) / 4000.f, 0.f, 1.f));
	}
	void LocalBlast(UWorld* W, const FVector& At, float Radius, const FLinearColor& C, float Time)
	{
		if (Radius <= 12.f) { LocalImpact(W, At, C); return; }                                  // a bullet hitting something
		if (Time >= .4f && Radius >= 150.f) LocalExplosion(W, At, Radius);                       // rockets and bosses: fire, smoke, sparks and chunks as well as the flash
		if (AQ3Blast* B = W->SpawnActor<AQ3Blast>(At, FRotator::ZeroRotator)) B->Init(Radius, C, Time);
	}
	static AQ3GameMode* Net(UWorld* W) { AQ3GameMode* D = AQ3GameMode::Get(W); return (D && D->IsNetGame() && D->HasAuthority()) ? D : nullptr; }
	void Blood(UWorld* W, const FVector& At, const FVector& Dir, int32 N, float Speed) { if (AQ3GameMode* D = Net(W)) D->McBlood(At, Dir, N, Speed); else LocalBlood(W, At, Dir, N, Speed); }
	void Gibs(UWorld* W, const FVector& At, const FLinearColor& C, float Mult) { if (AQ3GameMode* D = Net(W)) D->McGibs(At, C, Mult); else LocalGibs(W, At, C, Mult); }
	void Blast(UWorld* W, const FVector& At, float Radius, const FLinearColor& C, float Time) { if (AQ3GameMode* D = Net(W)) D->McBlast(At, Radius, C, Time); else LocalBlast(W, At, Radius, C, Time); }
	void Tracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& C, bool bThick, int32 Weapon) { if (AQ3GameMode* D = Net(W)) D->McTracer(From, To, C, bThick, Weapon); else LocalTracer(W, From, To, C, bThick, Weapon); }
	void Shake(UWorld* W, const FVector& At, float Mag) { if (AQ3GameMode* D = Net(W)) D->McShake(At, Mag); else if (const APawn* P = UGameplayStatics::GetPlayerPawn(W, 0)) LocalShake(At, P->GetActorLocation(), Mag); }
}
