#include "Q3Pickup.h"
#include "Q3GunModel.h"
#include "Q3Common.h"
#include "Q3Player.h"
#include "Q3Team.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AQ3Pickup::AQ3Pickup()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	bReplicates = true; SetReplicateMovement(false); bAlwaysRelevant = true;
}

void AQ3Pickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AQ3Pickup, CodeNet); DOREPLIFETIME(AQ3Pickup, bTaken); }
void AQ3Pickup::OnRep_Code() { Init((TCHAR)CodeNet); }
void AQ3Pickup::OnRep_Taken() { SetActorHiddenInGame(bTaken); }

void AQ3Pickup::Init(TCHAR C)
{
	if (bBuilt) return;
	bBuilt = true; Code = C; CodeNet = (int32)C;
	FLinearColor Col(1.f, 1.f, 1.f); float S = .4f;
	if (C == 'H') Col = FLinearColor(.9f, .1f, .1f);
	else if (C == 'A') Col = FLinearColor(.9f, .75f, .1f);
	else if (C == 'k') { Col = FLinearColor(1.f, .75f, .1f) * 2.f; S = .45f; }
	else if (C >= 'a' && C <= 'f') { Col = Q3Armors::Get(C - 'a').Color; S = .5f; }
	else if (C >= '1' && C <= '9') { Col = Q3Weapons::Get(C - '0').Color; S = .5f; }
	if (C >= '1' && C <= '9') { Q3Gun::Build(this, Mesh, C - '0'); Mesh->SetWorldScale3D(FVector(1.1f)); }      // a real-looking gun, spinning over the floor
	else
	{
		Mesh->SetStaticMesh(Q3::CubeMesh());
		Mesh->SetMaterial(0, Q3::Mat(this, Col));
		Mesh->SetWorldScale3D(C == 'k' ? FVector(.22f, .22f, .75f) : FVector(S, S, S));
	}
	Spin = FMath::FRand() * 6.f; BaseZ = GetActorLocation().Z;
}

void AQ3Pickup::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bTaken) { if (HasAuthority()) { TakenT -= Dt; if (TakenT <= 0.f) { bTaken = false; SetActorHiddenInGame(false); } } return; }
	Spin += Dt;
	FVector L = GetActorLocation(); L.Z = BaseZ + 12.f * FMath::Sin(Spin * 2.5f);
	SetActorLocation(L); SetActorRotation(FRotator(20.f, Spin * 120.f, 0.f));
	if (!HasAuthority()) return;                                                         // only the server hands things out
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		AQ3Player* P = *It;
		if (!P->bDead && FVector::Dist2D(P->GetActorLocation(), L) < 130.f && FMath::Abs(P->GetActorLocation().Z - L.Z) < 200.f && P->GiveItem(Code)) { if (bRespawn) { bTaken = true; TakenT = 25.f; SetActorHiddenInGame(true); } else Destroy(); return; }
	}
	if (Code == TEXT('H') && bRespawn)                                                  // bots heal on health boxes too
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It)
			if (!It->bDead && FVector::Dist2D(It->GetActorLocation(), L) < 130.f && It->Health < Q3Team::Class(It->Cls).Hp) { It->Health = FMath::Min((float)Q3Team::Class(It->Cls).Hp, It->Health + 25.f); bTaken = true; TakenT = 25.f; SetActorHiddenInGame(true); return; }
}
