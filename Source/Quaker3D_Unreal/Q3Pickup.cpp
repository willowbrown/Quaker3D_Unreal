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

#include "Q3Trees.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// The classic medical symbol, drawn in code: a snake coiled round a staff inside a ring, on white (the picture on the medkit).
	UMaterialInstanceDynamic* GSnakeMat = nullptr; bool GSnakeTried = false;
	UMaterialInstanceDynamic* SnakeMaterial()
	{
		if (GSnakeTried) return GSnakeMat;
		GSnakeTried = true;
		if (!Q3Trees::PassMat) return nullptr;
		const int32 N = 128; const float K = N / 64.f;
		TArray<FColor> Px; Px.Init(FColor(250, 250, 252, 255), N * N);
		auto Disc = [&](float Cx, float Cy, float R, FColor C)                                          // coordinates are on a 64 x 64 grid, y up
		{
			for (int32 y = FMath::Max(0, (int32)((Cy - R - 1) * K)); y <= FMath::Min(N - 1, (int32)((Cy + R + 1) * K)); y++)
				for (int32 x = FMath::Max(0, (int32)((Cx - R - 1) * K)); x <= FMath::Min(N - 1, (int32)((Cx + R + 1) * K)); x++)
				{ const float Ux = (x + .5f) / K, Uy = (y + .5f) / K; if ((Ux - Cx) * (Ux - Cx) + (Uy - Cy) * (Uy - Cy) <= R * R) Px[(N - 1 - y) * N + x] = C; }
		};
		auto Box = [&](float X0, float Y0, float X1, float Y1, FColor C)
		{
			for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++) { const float Ux = (x + .5f) / K, Uy = (y + .5f) / K; if (Ux >= X0 && Ux <= X1 && Uy >= Y0 && Uy <= Y1) Px[(N - 1 - y) * N + x] = C; }
		};
		const FColor Red(205, 20, 20, 255), Staff(64, 66, 77, 255), Dark(92, 9, 9, 255);
		for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++) { const float Ux = (x + .5f) / K - 31.5f, Uy = (y + .5f) / K - 31.5f, D = FMath::Sqrt(Ux * Ux + Uy * Uy); if (D >= 27.f && D <= 30.5f) Px[(N - 1 - y) * N + x] = Red; }
		Box(30.f, 6.f, 33.f, 55.f, Staff); Disc(31.5f, 56.f, 3.4f, Staff);                              // staff and knob
		for (int32 Pass = 0; Pass < 2; Pass++)                                                          // the snake: outline first, then the body
			for (float T = 0.f; T <= 1.f; T += .004f)
			{
				const float Y = 11.f + 38.f * T, X = 31.5f + 12.5f * FMath::Sin(T * PI * 3.f + .5f) * (1.f - .2f * T), R = 1.7f + 2.1f * T + (Pass == 0 ? 1.1f : 0.f);
				Disc(X, Y, R, Pass == 0 ? Dark : Red);
			}
		const float Hx = 31.5f + 12.5f * FMath::Sin(PI * 3.f + .5f) * .8f;
		Disc(Hx + 1.f, 51.5f, 5.4f, Dark); Disc(Hx + 1.f, 51.5f, 4.4f, Red); Disc(Hx + 2.5f, 53.f, 1.2f, FColor(0, 0, 0, 255)); Box(Hx + 5.f, 50.f, Hx + 8.f, 51.f, FColor(230, 25, 25, 255));
		UTexture2D* T = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		if (!T || !T->GetPlatformData() || T->GetPlatformData()->Mips.Num() == 0) return nullptr;
		{ FTexture2DMipMap& M0 = T->GetPlatformData()->Mips[0]; M0.BulkData.Lock(LOCK_READ_WRITE); void* P = M0.BulkData.Realloc((int64)N * N * 4); FMemory::Memcpy(P, Px.GetData(), (int64)N * N * 4); M0.BulkData.Unlock(); }
		T->Filter = TF_Bilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp; T->SRGB = true; T->NeverStream = true; T->UpdateResource(); T->AddToRoot();
		GSnakeMat = UMaterialInstanceDynamic::Create(Q3Trees::PassMat, GetTransientPackage());
		GSnakeMat->SetTextureParameterValue(TEXT("SlateUI"), T); GSnakeMat->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(1.f, 1.f, 1.f, 1.f)); GSnakeMat->AddToRoot();
		return GSnakeMat;
	}

	// A medical box: white case with a red cross-band, the snake picture on both faces and a handle.
	void BuildMedkit(AActor* O, USceneComponent* Root)
	{
		Q3Gun::FBuilder B{ O, Root, false };
		const FLinearColor White(.9f, .91f, .93f), Red(.75f, .06f, .06f), Grey(.25f, .26f, .3f);
		B.P(0, 0, 0, 0, 16.f, 44.f, 32.f, White);                                                      // the case
		B.P(0, 0, 0, 0, 16.6f, 44.6f, 5.f, Red);                                                       // red band round the middle
		B.P(0, 0, 0, 19.f, 10.f, 18.f, 3.f, Grey);                                                     // handle on top
		B.P(0, 0, -11.f, 17.f, 10.f, 3.f, 4.f, Grey); B.P(0, 0, 11.f, 17.f, 10.f, 3.f, 4.f, Grey);
		B.P(0, 0, -21.f, 0, 17.f, 2.5f, 33.f, Grey); B.P(0, 0, 21.f, 0, 17.f, 2.5f, 33.f, Grey);       // end caps
		UMaterialInstanceDynamic* Snake = SnakeMaterial(); UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		if (Snake && Plane)
			for (int32 Side = 0; Side < 2; Side++)
			{
				UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(O);
				S->SetStaticMesh(Plane); S->SetMaterial(0, Snake); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false);
				S->SetupAttachment(Root); S->RegisterComponent();
				S->SetRelativeLocation(FVector(Side == 0 ? 8.4f : -8.4f, 0, 0)); S->SetRelativeRotation(FRotator(Side == 0 ? -90.f : 90.f, Side == 0 ? 0.f : 180.f, 0.f)); S->SetRelativeScale3D(FVector(.27f, .27f, 1.f));
			}
	}

	// Body armor: a vest with a front plate, shoulder pads, a neck hole and a belt, in the colour of its tier; the higher tiers add side plates, a gem and spikes.
	void BuildVest(AActor* O, USceneComponent* Root, int32 Tier, const FLinearColor& C)
	{
		Q3Gun::FBuilder B{ O, Root, false };
		const FLinearColor D = C * .55f, L = FMath::Lerp(C, FLinearColor::White, .4f), Hole(.02f, .02f, .03f);
		const float Sh = 3.f + Tier;
		B.P(0, 0, 0, -2.f, 13.f, 40.f, 44.f, C);                                                        // body
		B.P(0, 0, 0, 22.f, 13.5f, 14.f, 4.f, Hole);                                                     // neck hole
		B.P(0, 0, -23.f - Sh * .3f, 20.f, 15.f, 11.f + Sh, 9.f, D, 0, 0, -20.f);                        // shoulder pads (they grow with the tier)
		B.P(0, 0, 23.f + Sh * .3f, 20.f, 15.f, 11.f + Sh, 9.f, D, 0, 0, 20.f);
		B.P(0, 0, 0, -23.f, 14.f, 42.f, 5.f, D);                                                        // belt
		B.P(0, 7.f, 0, 2.f, 3.f, 26.f, 28.f, Tier >= 1 ? L : D);                                        // front plate
		B.P(0, 6.8f, -17.f, 4.f, 1.f, 3.f, 34.f, L * .8f); B.P(0, 6.8f, 17.f, 4.f, 1.f, 3.f, 34.f, L * .8f);  // strap lines
		if (Tier >= 2) { B.P(0, 0, -21.f, -8.f, 14.f, 4.f, 18.f, D); B.P(0, 0, 21.f, -8.f, 14.f, 4.f, 18.f, D); }   // side plates
		if (Tier >= 4) B.P(1, 9.f, 0, 8.f, 7.f, 7.f, 7.f, FLinearColor::White * 1.5f);                  // chest gem
		if (Tier >= 5) { B.P(4, 0, -26.f, 28.f, 12.f, 5.f, 5.f, L, 90.f, 0, 0); B.P(4, 0, 26.f, 28.f, 12.f, 5.f, 5.f, L, 90.f, 0, 0); }   // shoulder spikes
		if (Tier >= 6) { const FLinearColor Gold(2.2f, 1.5f, .2f); B.P(0, 7.4f, 0, 17.f, 3.f, 40.f, 3.f, Gold); B.P(0, 7.4f, 0, -13.f, 3.f, 40.f, 3.f, Gold); B.P(1, 10.f, 0, 8.f, 9.f, 9.f, 9.f, Gold); }   // Dragon Armor: gold trim
	}

	// The Dragon Heart: a glowing red jewel inside a golden crown of points.
	void BuildHeart(AActor* O, USceneComponent* Root)
	{
		Q3Gun::FBuilder B{ O, Root, false };
		const FLinearColor Ruby(3.f, .08f, .15f), Gold(2.f, 1.35f, .15f);
		B.P(1, 0, -7.f, 6.f, 18.f, 18.f, 18.f, Ruby); B.P(1, 0, 7.f, 6.f, 18.f, 18.f, 18.f, Ruby);        // the two lobes
		B.P(0, 0, 0, -2.f, 15.f, 18.f, 18.f, Ruby, 0, 0, 45.f);                                            // and the point below
		B.P(0, 0, 0, -20.f, 30.f, 30.f, 5.f, Gold);                                                        // golden base
		for (int32 i = 0; i < 6; i++) { const float A = i * PI / 3.f; B.P(4, 17.f * FMath::Cos(A), 17.f * FMath::Sin(A), -9.f, 18.f, 7.f, 7.f, Gold, 90.f); }
	}

	// An ammunition crate with the kinds of ammunition in it: brass bullets, red shotgun shells, a rocket and a blue energy cell.
	void BuildAmmoCrate(AActor* O, USceneComponent* Root)
	{
		Q3Gun::FBuilder B{ O, Root, false };
		const FLinearColor Olive(.2f, .26f, .12f), Dark(.1f, .13f, .07f), Yellow(.9f, .75f, .1f), Brass(.85f, .62f, .2f), Steel(.5f, .52f, .56f), Shell(.8f, .12f, .08f), Blue(.2f, .5f, 1.f), RocketRed(.75f, .08f, .06f);
		B.P(0, 0, 0, -6.f, 24.f, 40.f, 14.f, Olive);                                                    // the crate
		B.P(0, 0, 0, 1.5f, 25.f, 41.f, 3.f, Dark);                                                      // lid rim
		B.P(0, 12.5f, 0, -6.f, 1.f, 30.f, 5.f, Yellow);                                                 // stencilled stripe on the front
		B.P(0, 0, -16.f, -6.f, 25.f, 3.f, 15.f, Dark); B.P(0, 0, 16.f, -6.f, 25.f, 3.f, 15.f, Dark);    // straps
		const float BY[4] = { -9.f, -3.5f, 2.f, 7.5f };
		for (int32 i = 0; i < 4; i++) { B.P(3, 4.f, BY[i], 11.f, 5.f, 12.f, 0, Brass); B.P(4, 4.f, BY[i], 18.f, 5.f, 5.f, 5.f, Steel, 90.f, 0, 0); }      // bullets standing on the lid
		const float SY[2] = { 12.5f, 17.5f };
		for (int32 i = 0; i < 2; i++) { B.P(3, 4.f, SY[i], 14.f, 5.f, 14.f, 0, Shell); B.P(3, 4.f, SY[i], 8.5f, 5.5f, 3.f, 0, Brass); }               // two shotgun shells
		B.P(2, -6.f, 0, 6.f, 36.f, 6.f, 6.f, Steel, 0, 90.f, 0);                                         // a small rocket lying on the lid
		B.P(4, -6.f, 22.f, 6.f, 8.f, 6.f, 6.f, RocketRed, 0, 90.f, 0);
		B.P(3, 4.f, -16.f, 10.f, 7.f, 10.f, 0, Blue * 1.6f);                                            // an energy cell
	}
}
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
	else if (C >= 'a' && C <= 'g') { Col = Q3Armors::Get(C - 'a').Color; S = .5f; }
	else if (C >= '1' && C <= '9') { Col = Q3Weapons::Get(C - '0').Color; S = .5f; }
	if (C >= '1' && C <= '9') { Q3Gun::Build(this, Mesh, C - '0'); Mesh->SetWorldScale3D(FVector(1.1f)); }      // a real-looking gun, spinning over the floor
	else if (C == 'H') { BuildMedkit(this, Mesh); Mesh->SetWorldScale3D(FVector(1.f)); }                      // a medical box with the snake on it
	else if (C == 'A') { BuildAmmoCrate(this, Mesh); Mesh->SetWorldScale3D(FVector(1.f)); }                   // an ammunition crate with the ammunition in view
	else if (C >= 'a' && C <= 'g') { BuildVest(this, Mesh, C - 'a', Col); Mesh->SetWorldScale3D(FVector(C == 'g' ? 1.3f : 1.f)); }   // a vest of body armor in its tier colour
	else if (C == 'M') { BuildMedkit(this, Mesh); Mesh->SetWorldScale3D(FVector(1.5f)); }                     // mega health: a big medical box
	else if (C == 'N') { BuildAmmoCrate(this, Mesh); Mesh->SetWorldScale3D(FVector(1.4f)); }                  // ammunition cache: a big crate
	else if (C == 'Q') { BuildHeart(this, Mesh); Mesh->SetWorldScale3D(FVector(1.2f)); }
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
	if (bTaken) { if (HasAuthority() && !bPuppet) { TakenT -= Dt; if (TakenT <= 0.f) { bTaken = false; SetActorHiddenInGame(false); } } return; }
	Spin += Dt;
	FVector L = GetActorLocation(); L.Z = BaseZ + 12.f * FMath::Sin(Spin * 2.5f);
	SetActorLocation(L); SetActorRotation(FRotator(20.f, Spin * 120.f, 0.f));
	if (!HasAuthority() || bPuppet) return;                                              // only the server hands things out
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		AQ3Player* P = *It;
		if (!P->bDead && FVector::Dist2D(P->GetActorLocation(), L) < 130.f && FMath::Abs(P->GetActorLocation().Z - L.Z) < 200.f && P->GiveItem(Code)) { if (bRespawn) { bTaken = true; TakenT = 25.f; SetActorHiddenInGame(true); } else Destroy(); return; }
	}
	if (Code == TEXT('H') && bRespawn)                                                  // bots heal on health boxes too
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It)
			if (!It->bDead && FVector::Dist2D(It->GetActorLocation(), L) < 130.f && It->Health < Q3Team::Class(It->Cls).Hp) { It->Health = FMath::Min((float)Q3Team::Class(It->Cls).Hp, It->Health + 25.f); bTaken = true; TakenT = 25.f; SetActorHiddenInGame(true); return; }
}
