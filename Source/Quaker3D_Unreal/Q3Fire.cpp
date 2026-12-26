#include "Q3Fire.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UMaterialInterface* GFirePass = nullptr;
	UTexture2D* GFirePuff = nullptr;
	constexpr float FireRange = 2600.f;                                               // beyond this the flames are not simulated or drawn
	constexpr int32 FirePool[4] = { 30, 8, 10, 10 };                                  // flames, core, embers, smoke
	constexpr float FireRate[4] = { 30.f, 13.f, 4.5f, 4.f };                              // puffs per second at scale 1

	float FireHash(int32 X, int32 Y) { uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u; H = (H ^ (H >> 13)) * 1274126177u; return (float)((H ^ (H >> 16)) & 0xFFFF) / 65535.f; }
	float FireNoise(float X, float Y)
	{
		const int32 IX = FMath::FloorToInt(X), IY = FMath::FloorToInt(Y); const float FX = X - IX, FY = Y - IY, SX = FX * FX * (3.f - 2.f * FX), SY = FY * FY * (3.f - 2.f * FY);
		return FMath::Lerp(FMath::Lerp(FireHash(IX, IY), FireHash(IX + 1, IY), SX), FMath::Lerp(FireHash(IX, IY + 1), FireHash(IX + 1, IY + 1), SX), SY);
	}

	// the soft, blotchy blob every puff is drawn with (white, with a round soft-edged alpha broken up by noise)
	UTexture2D* FirePuffTexture()
	{
		if (GFirePuff) return GFirePuff;
		const int32 N = 64; TArray<uint8> Px; Px.SetNumUninitialized(N * N * 4);
		for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++)
		{
			const float U = (x + .5f) / N * 2.f - 1.f, V = (y + .5f) / N * 2.f - 1.f, R = FMath::Sqrt(U * U + V * V);
			const float Nz = FireNoise(x * .09f + 3.f, y * .09f + 7.f) * .55f + FireNoise(x * .22f + 11.f, y * .22f + 5.f) * .3f + .15f;
			float A = FMath::Clamp(1.f - R, 0.f, 1.f); A = A * A * (3.f - 2.f * A); A *= FMath::Lerp(.55f, 1.1f, Nz);
			uint8* Q = &Px[(y * N + x) * 4]; Q[0] = Q[1] = Q[2] = 255; Q[3] = (uint8)FMath::Clamp(A * 255.f, 0.f, 255.f);
		}
		UTexture2D* T = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		if (!T || !T->GetPlatformData() || T->GetPlatformData()->Mips.Num() == 0) return nullptr;
		{ FTexture2DMipMap& M0 = T->GetPlatformData()->Mips[0]; M0.BulkData.Lock(LOCK_READ_WRITE); void* P = M0.BulkData.Realloc((int64)N * N * 4); FMemory::Memcpy(P, Px.GetData(), (int64)N * N * 4); M0.BulkData.Unlock(); }
		T->Filter = TF_Bilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp; T->SRGB = true; T->NeverStream = true; T->UpdateResource(); T->AddToRoot();
		GFirePuff = T; return T;
	}

	struct FFireColKey { float T; FLinearColor C; };
	FLinearColor FireGrad(const FFireColKey* K, int32 N, float T)
	{
		if (T <= K[0].T) return K[0].C;
		for (int32 i = 1; i < N; i++) if (T <= K[i].T) return FMath::Lerp(K[i - 1].C, K[i].C, (T - K[i - 1].T) / FMath::Max(.0001f, K[i].T - K[i - 1].T));
		return K[N - 1].C;
	}
	float FireCurve(std::initializer_list<FVector2D> Keys, float T)
	{
		const FVector2D* P = Keys.begin(); const int32 N = (int32)Keys.size();
		if (T <= P[0].X) return P[0].Y;
		for (int32 i = 1; i < N; i++) if (T <= P[i].X) return FMath::Lerp(P[i - 1].Y, P[i].Y, (T - P[i - 1].X) / FMath::Max(.0001f, P[i].X - P[i - 1].X));
		return P[N - 1].Y;
	}
}

AQ3Fire::AQ3Fire()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pm(TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));      // a hard reference, so it is cooked
	if (Pm.Succeeded()) { GFirePass = Pm.Object; GFirePass->AddToRoot(); }
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Lt = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Lt->SetupAttachment(RootComponent); Lt->SetRelativeLocation(FVector(0, 0, 50.f));
	Lt->SetIntensity(1800.f); Lt->SetAttenuationRadius(950.f); Lt->SetLightColor(FLinearColor(1.f, .55f, .2f)); Lt->SetCastShadows(false);
	Ph = FMath::FRand() * 10.f;
}

void AQ3Fire::Init(float InScale) { Scale = InScale; }

AQ3Fire::FPuff* AQ3Fire::Take(int32 Layer)
{
	TArray<FPuff>& P = Pool[Layer];
	if (P.Num() < FirePool[Layer] && GFirePass && GFirePuff)                                                  // pools grow on demand, so far-away fires cost nothing
	{
		static UStaticMesh* Plane = []{ UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")); if (S) S->AddToRoot(); return S; }();   // rooted: joining a server changes the map
		if (!Plane) return nullptr;
		FPuff F; F.Layer = Layer;
		F.C = NewObject<UStaticMeshComponent>(this);
		F.C->SetStaticMesh(Plane); F.C->SetCollisionEnabled(ECollisionEnabled::NoCollision); F.C->SetCastShadow(false); F.C->SetMobility(EComponentMobility::Movable);
		F.M = UMaterialInstanceDynamic::Create(GFirePass, this); F.M->SetTextureParameterValue(TEXT("SlateUI"), GFirePuff);
		F.C->SetMaterial(0, F.M); F.C->SetupAttachment(RootComponent); F.C->RegisterComponent(); F.C->SetVisibility(false);
		Comps.Add(F.C);
		P.Add(F);
		return &P.Last();
	}
	for (FPuff& F : P) if (!F.bLive) return &F;
	return nullptr;
}

void AQ3Fire::Emit(int32 Layer)
{
	FPuff* F = Take(Layer); if (!F) return;
	const float S = Scale; const FVector O = GetActorLocation();
	F->bLive = true; F->Age = 0.f; F->Roll = FMath::FRand() * 360.f; F->Spin = FMath::FRandRange(-50.f, 50.f); F->Seed = FMath::FRand() * 20.f;
	const float A = FMath::FRand() * 2.f * PI, Rr = FMath::Sqrt(FMath::FRand());
	switch (Layer)
	{
	case 0:  F->Life = FMath::FRandRange(.6f, 1.1f);  F->Size = FMath::FRandRange(38.f, 62.f) * S;  F->P = O + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rr * 13.f * S;  F->V = FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(60.f, 150.f) * S);  break;
	case 1:  F->Life = .38f;                          F->Size = FMath::FRandRange(24.f, 36.f) * S;  F->P = O + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rr * 5.f * S;   F->V = FVector(0.f, 0.f, 30.f * S);  break;
	case 2:  F->Life = FMath::FRandRange(1.2f, 2.4f); F->Size = FMath::FRandRange(3.f, 5.5f) * S;   F->P = O + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rr * 10.f * S;  F->V = FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(80.f, 220.f) * S);  break;
	default: F->Life = FMath::FRandRange(1.4f, 2.2f); F->Size = FMath::FRandRange(50.f, 85.f) * S;  F->P = O + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rr * 8.f * S + FVector(0, 0, 40.f * S);  F->V = FVector(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), 50.f * S);  break;
	}
}

void AQ3Fire::Step(float Dt, const FVector& Cam, bool bDraw)
{
	static const FFireColKey FlameCol[] = { { 0.f, FLinearColor(1.f, .8f, .35f) }, { .35f, FLinearColor(1.f, .62f, .12f) }, { .75f, FLinearColor(.85f, .2f, .04f) }, { 1.f, FLinearColor(.35f, .05f, .02f) } };
	static const FFireColKey CoreCol[] = { { 0.f, FLinearColor(1.f, .85f, .5f) }, { 1.f, FLinearColor(1.f, .6f, .2f) } };
	static const FFireColKey EmbCol[] = { { 0.f, FLinearColor(1.f, .8f, .3f) }, { 1.f, FLinearColor(.9f, .2f, .05f) } };
	for (int32 L = 0; L < 4; L++)
	{
		Acc[L] += FireRate[L] * (L == 3 ? 1.f : (.5f + Scale * .5f)) * Dt;
		while (Acc[L] >= 1.f) { Acc[L] -= 1.f; Emit(L); }
		for (FPuff& F : Pool[L])
		{
			if (!F.bLive) continue;
			F.Age += Dt;
			if (F.Age >= F.Life) { F.bLive = false; if (F.C) F.C->SetVisibility(false); continue; }
			const float K = F.Age / F.Life;
			const float Sway = (L == 2 ? 60.f : L == 0 ? 55.f : 25.f) * Scale;                          // gentle side to side wander, stronger for embers
			F.V.X += FMath::Sin(Clock * (L == 2 ? 4.f : 7.f) + F.Seed) * Sway * Dt;
			F.V.Y += FMath::Cos(Clock * (L == 2 ? 3.f : 6.f) + F.Seed * 1.7f) * Sway * Dt;
			F.V.Z += (L == 0 ? 150.f : L == 1 ? 100.f : L == 2 ? 40.f : 80.f) * Dt;                       // hot air keeps lifting them
			F.P += F.V * Dt; F.Roll += F.Spin * Dt;
			if (!bDraw || !F.C) continue;
			FLinearColor Col; float Sz, Al;
			if (L == 0) { Col = FireGrad(FlameCol, 4, K) * .62f; Al = FireCurve({ {0.f, 0.f}, {.12f, .95f}, {.6f, .6f}, {1.f, 0.f} }, K); Sz = F.Size * FireCurve({ {0.f, .7f}, {.25f, 1.f}, {1.f, .15f} }, K); }
			else if (L == 1) { Col = FireGrad(CoreCol, 2, K) * .8f; Al = .9f * (1.f - K); Sz = F.Size * (1.f - .4f * K); }
			else if (L == 2) { Col = FireGrad(EmbCol, 2, K) * 1.6f; Al = FireCurve({ {0.f, 1.f}, {.6f, 1.f}, {1.f, 0.f} }, K); Sz = F.Size; }
			else { Col = FLinearColor(.12f, .1f, .1f); Al = .3f * FireCurve({ {0.f, 0.f}, {.25f, 1.f}, {1.f, 0.f} }, K); Sz = F.Size * FireCurve({ {0.f, .5f}, {1.f, 1.6f} }, K); }
			Col.A = Al; F.M->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Col);
			FVector To = (Cam - F.P); if (!To.Normalize()) To = FVector::UpVector;
			const FQuat Q = FRotationMatrix::MakeFromZ(To).ToQuat() * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(F.Roll));
			F.C->SetWorldTransform(FTransform(Q, F.P, FVector(Sz / 100.f)));
			if (!F.C->IsVisible()) F.C->SetVisibility(true);
		}
	}
}

void AQ3Fire::Tick(float Dt)
{
	Super::Tick(Dt);
	if (GetNetMode() == NM_DedicatedServer) return;
	Clock += Dt;
	const float N = .5f + .5f * FMath::Sin(Clock * 13.f + Ph) * FMath::Sin(Clock * 7.3f + Ph * 1.7f);
	Lt->SetIntensity(1500.f + 600.f * N);                                                             // the warm light flickers all the time
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector(0, 0, 100000.f);
	if (FVector::DistSquared(Cam, GetActorLocation()) > FireRange * FireRange)
	{
		if (bShown) { for (UStaticMeshComponent* C : Comps) C->SetVisibility(false); for (int32 L = 0; L < 4; L++) for (FPuff& F : Pool[L]) F.bLive = false; bShown = false; bWarm = false; }
		return;
	}
	bShown = true;
	if (!GFirePuff) FirePuffTexture();
	if (!GFirePass || !GFirePuff) return;
	if (!bWarm) { bWarm = true; for (int32 i = 0; i < 24; i++) Step(.05f, Cam, false); }                // start already burning
	Step(FMath::Min(Dt, .1f), Cam, true);
}
