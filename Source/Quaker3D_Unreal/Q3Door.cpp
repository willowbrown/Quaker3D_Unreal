#include "Q3Door.h"
#include "Q3Common.h"
#include "Q3Fx.h"
#include "Q3Sfx.h"
#include "Q3GameMode.h"
#include "Q3Player.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AQ3LockedDoor::AQ3LockedDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCastShadow(false);
	bReplicates = true; SetReplicateMovement(false); bAlwaysRelevant = true;
}

void AQ3LockedDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3LockedDoor, LevelNo); DOREPLIFETIME(AQ3LockedDoor, Height); DOREPLIFETIME(AQ3LockedDoor, bOpen);
}

void AQ3LockedDoor::Init(int32 InLevel, float InHeight) { LevelNo = InLevel; Height = InHeight; BuildLook(); }
void AQ3LockedDoor::OnRep_Look() { BuildLook(); }
void AQ3LockedDoor::OnRep_Open() { if (bOpen) Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); }

// Dark iron with riveted bands and a gold lock plate on every face.
void AQ3LockedDoor::BuildLook()
{
	if (bBuilt) return;
	bBuilt = true; Home = GetActorLocation(); bHomeSet = true;
	const float K = Q3::Cell / 100.f, H = Height / 100.f;
	Mesh->SetStaticMesh(Q3::CubeMesh());
	Mesh->SetMaterial(0, Q3::Mat(this, FLinearColor(.07f, .07f, .085f)));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetWorldScale3D(FVector(K * .98f, K * .98f, H));
	const FLinearColor Gold(1.f, .72f, .12f), Band(.16f, .16f, .19f);
	const float Half = Q3::Cell * .49f + 2.f;
	for (int32 Side = 0; Side < 4; Side++)
	{
		const FRotator Face(0.f, Side * 90.f, 0.f);
		struct FPart { float Y, Z, SY, SZ; FLinearColor C; };
		const FPart Parts[] = {
			{ 0.f, 110.f, 330.f, 26.f, Band }, { 0.f, 290.f, 330.f, 26.f, Band }, { -150.f, 200.f, 26.f, 330.f, Band }, { 150.f, 200.f, 26.f, 330.f, Band },     // frame
			{ 0.f, 200.f, 70.f, 90.f, Gold },                                                                                                                       // lock plate
			{ 0.f, 200.f, 22.f, 30.f, FLinearColor(.02f, .02f, .02f) } };                                                                                          // keyhole
		for (const FPart& P : Parts)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(RootComponent); C->RegisterComponent();
			C->SetStaticMesh(Q3::CubeMesh()); C->SetMaterial(0, Q3::Shared(P.C));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			const bool bKeyhole = &P == &Parts[5];
			C->SetWorldLocation(Home + Face.RotateVector(FVector(Half + (bKeyhole ? 3.f : 0.f), P.Y, P.Z - Height * .5f)));
			C->SetWorldRotation(Face);
			C->SetWorldScale3D(FVector(.04f, P.SY / 100.f, P.SZ / 100.f));
			Trim.Add(C);
		}
	}
}

void AQ3LockedDoor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBuilt) return;
	if (bOpen)
	{
		if (Slide < 1.f) { Slide = FMath::Min(1.f, Slide + Dt / .9f); SetActorLocation(Home + FVector(0.f, 0.f, (Height - 20.f) * Slide)); }
		return;
	}
	if (!HasAuthority()) return;
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const float Now = GetWorld()->GetTimeSeconds();
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		AQ3Player* P = *It;
		if (P->bDead || FVector::Dist2D(P->GetActorLocation(), Home) > Q3::Cell * .5f + 130.f || FMath::Abs(P->GetActorLocation().Z - Home.Z) > Height) continue;
		if (P->bHasKey)
		{
			P->bHasKey = false; bOpen = true; OnRep_Open();
			Q3Sfx::Play(GetWorld(), Q3Sfx::Thump, Home, 1.f); Q3Sfx::Play(GetWorld(), Q3Sfx::Chains, Home, .8f);
			if (GM) GM->Say(TEXT("DOOR UNLOCKED"));
			return;
		}
		if (Now >= NextHint) { NextHint = Now + 4.f; if (GM) GM->Say(TEXT("LOCKED  -  find the gold key")); Q3Sfx::Play(GetWorld(), Q3Sfx::Click, Home, 1.f); }
	}
}
