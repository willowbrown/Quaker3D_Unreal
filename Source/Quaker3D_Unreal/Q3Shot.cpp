#include "Q3Shot.h"
#include "Q3Sfx.h"
#include "Q3Common.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

static UMaterialInterface* GGlowBase = nullptr;
static UMaterialInterface* Mat4(const FLinearColor& C)                                         // glowing things use an emissive engine material, the rest the shaded one
{
	if (!GGlowBase || (C.R <= 1.f && C.G <= 1.f && C.B <= 1.f)) return Q3::Shared(C);
	static TMap<uint32, UMaterialInstanceDynamic*> Cache;
	const FColor K = C.ToFColor(false); const uint32 Key = ((uint32)K.R << 24) | ((uint32)K.G << 16) | ((uint32)K.B << 8) | (uint32)FMath::Clamp(FMath::RoundToInt(FMath::Max3(C.R, C.G, C.B)), 0, 255);
	if (UMaterialInstanceDynamic** F = Cache.Find(Key)) return *F;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GGlowBase, GetTransientPackage()); M->AddToRoot(); M->SetVectorParameterValue(TEXT("Color"), C); Cache.Add(Key, M); return M;
}

// ---------------------------------------------------------------------------------------------- particles
static UMaterialInterface* BeamMat(const FLinearColor& C)                                       // instanced meshes cannot use the emissive engine material, so a very bright shaded colour stands in
{
	static TMap<uint32, UMaterialInstanceDynamic*> Cache;
	const uint32 Key = GetTypeHash(FIntVector(FMath::RoundToInt(C.R * 100.f), FMath::RoundToInt(C.G * 100.f), FMath::RoundToInt(C.B * 100.f)));
	if (UMaterialInstanceDynamic** F = Cache.Find(Key)) return *F;
	UMaterialInstanceDynamic* M = Q3::Mat(GetTransientPackage(), C); M->AddToRoot(); Cache.Add(Key, M); return M;
}

AQ3Bit::AQ3Bit()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Gf(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (Gf.Succeeded()) { GlowRef = Gf.Object; GGlowBase = Gf.Object; }
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void AQ3Bit::Init(int32 InKind, const FLinearColor& C, const FVector& InVel, const FVector& Size, float InEnd, float InLife, float InGrav, float InDrag, int32 InFlags)
{
	Mesh->SetStaticMesh(InKind == 0 ? Q3::CubeMesh() : InKind == 1 ? Q3::SphereMesh() : Q3::CylMesh());
	Mesh->SetMaterial(0, Mat4(C));
	Vel = InVel; Scale0 = Size / 100.f; EndMul = InEnd; Life = FMath::Max(.01f, InLife); Grav = InGrav; Drag = InDrag; Flags = InFlags;
	Mesh->SetWorldScale3D(Scale0);
	if ((Flags & 1) && !Vel.IsNearlyZero()) SetActorRotation(Vel.Rotation());
	else if (!(Flags & 1) && InKind == 0) SetActorRotation(FRotator(FMath::FRand() * 360.f, FMath::FRand() * 360.f, FMath::FRand() * 360.f));
}

void AQ3Bit::AddLight(const FLinearColor& C, float Intensity, float Radius)
{
	Lt = NewObject<UPointLightComponent>(this);
	Lt->SetupAttachment(RootComponent); Lt->RegisterComponent();
	Lt->SetIntensity(Intensity); LtI = Intensity; Lt->SetAttenuationRadius(Radius); Lt->SetLightColor(C); Lt->SetCastShadows(false);
}

AQ3Bit* AQ3Bit::Make(UWorld* W, const FVector& At, int32 Kind, const FLinearColor& C, const FVector& Vel, const FVector& Size, float End, float Life, float Grav, float Drag, int32 Flags)
{
	if (!W) return nullptr;
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQ3Bit* B = W->SpawnActor<AQ3Bit>(At, FRotator::ZeroRotator, SP);
	if (B) B->Init(Kind, C, Vel, Size, End, Life, Grav, Drag, Flags);
	return B;
}

void AQ3Bit::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	if (Age >= Life) { Destroy(); return; }
	const float K = Age / Life;
	if (!bRest)
	{
		Vel.Z -= Grav * Dt; Vel *= FMath::Max(0.f, 1.f - Drag * Dt);
		const FVector A = GetActorLocation(); FVector B = A + Vel * Dt;
		if (Flags & 2)
		{
			FHitResult H; FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Bit), false, this);
			if (GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_WorldStatic, P))
			{
				Vel = FMath::GetReflectionVector(Vel, H.ImpactNormal) * .38f; B = H.ImpactPoint + H.ImpactNormal * 1.f;
				if (Vel.Size() < 90.f) { bRest = true; Vel = FVector::ZeroVector; }
			}
		}
		SetActorLocation(B);
		if ((Flags & 1) && Vel.SizeSquared() > 4.f) SetActorRotation(Vel.Rotation());
	}
	float S;
	if (Flags & 4) S = (1.f + (EndMul - 1.f) * FMath::Min(1.f, K / .4f)) * (1.f - FMath::SmoothStep(.6f, 1.f, K));
	else S = FMath::Lerp(1.f, EndMul, K);
	Mesh->SetWorldScale3D(Scale0 * FMath::Max(.001f, S));
	if (Lt) Lt->SetIntensity(LtI * (1.f - K));
}

// ---------------------------------------------------------------------------------------------- beams
AQ3Beam::AQ3Beam()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	auto MakeI = [&](const TCHAR* Name) { UInstancedStaticMeshComponent* I = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name); I->SetupAttachment(RootComponent); I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetCastShadow(false); return I; };
	CoreI = MakeI(TEXT("Core")); GlowI = MakeI(TEXT("Glow")); HelixI = MakeI(TEXT("Helix"));
}

void AQ3Beam::Init(int32 InMode, const FVector& From, const FVector& To, const FLinearColor& Core, const FLinearColor& Glow, float Width, float InLife)
{
	Mode = InMode; P0 = From; P1 = To; W0 = Width; Life = InLife;
	CoreI->SetStaticMesh(Q3::CubeMesh()); CoreI->SetMaterial(0, BeamMat(Core * 9.f));
	GlowI->SetStaticMesh(Q3::CubeMesh()); GlowI->SetMaterial(0, BeamMat(Glow * 7.f));
	HelixI->SetStaticMesh(Q3::SphereMesh()); HelixI->SetMaterial(0, BeamMat(Glow * 9.f));
	SetActorLocation(From);
	if (Mode != 1) SetActorRotation((To - From).Rotation());
	for (int32 i = 0; i < 2; i++)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->RegisterComponent(); L->SetCastShadows(false);
		L->SetLightColor(Glow * .5f); L->SetIntensity(Mode == 1 ? 5000.f : 9000.f); L->SetAttenuationRadius(Mode == 1 ? 600.f : 800.f);
		if (i == 0) { L->SetRelativeLocation(FVector(Mode == 1 ? 0.f : 40.f, 0, 0)); LtA = L; }
		else { L->SetWorldLocation(To - (To - From).GetSafeNormal() * 30.f); LtB = L; }
	}
	Rebuild();
}

void AQ3Beam::Rebuild()
{
	CoreI->ClearInstances(); GlowI->ClearInstances(); HelixI->ClearInstances();
	const float L = FVector::Dist(P0, P1);
	if (Mode == 1)                                                                                       // lightning: a jagged line that is drawn again every few frames
	{
		const FVector D = (P1 - P0) / FMath::Max(1.f, L), U = FVector::CrossProduct(D, FMath::Abs(D.Z) > .95f ? FVector::RightVector : FVector::UpVector).GetSafeNormal(), V = FVector::CrossProduct(D, U);
		const int32 N = FMath::Clamp(FMath::RoundToInt(L / 45.f), 5, 45); const float Amp = FMath::Min(70.f, L * .07f);
		auto Seg = [&](const FVector& A, const FVector& B, float W)
		{
			const FVector M = (A - P0 + B - P0) * .5f; const float Len = FVector::Dist(A, B);
			const FRotator R = (B - A).Rotation();
			CoreI->AddInstance(FTransform(R, M, FVector(Len / 100.f, W / 100.f, W / 100.f)));
			GlowI->AddInstance(FTransform(R, M, FVector(Len / 100.f, W * 2.8f / 100.f, W * 2.8f / 100.f)));
		};
		FVector Prev = P0, Pts[48]; Pts[0] = P0;
		for (int32 i = 1; i <= N; i++)
		{
			const float T = (float)i / N, Env = FMath::Sin(T * PI);
			FVector P = P0 + D * (L * T) + (U * FMath::FRandRange(-1.f, 1.f) + V * FMath::FRandRange(-1.f, 1.f)) * Amp * Env;
			if (i == N) P = P1;
			Pts[i] = P; Seg(Prev, P, 1.f); Prev = P;
		}
		for (int32 f = 0; f < 3; f++)                                                                      // forks
		{
			const int32 S = FMath::RandRange(1, FMath::Max(1, N - 2)); FVector Q = Pts[S];
			const FVector Dir = (D + (U * FMath::FRandRange(-1.f, 1.f) + V * FMath::FRandRange(-1.f, 1.f)) * .9f).GetSafeNormal();
			for (int32 j = 0; j < 5; j++)
			{
				const FVector Nx = Q + (Dir + FMath::VRand() * .5f).GetSafeNormal() * FMath::FRandRange(25.f, 55.f);
				Seg(Q, Nx, .6f * (1.f - j * .15f)); Q = Nx;
			}
		}
		return;
	}
	CoreI->AddInstance(FTransform(FRotator::ZeroRotator, FVector(L * .5f, 0, 0), FVector(L / 100.f, W0 / 100.f, W0 / 100.f)));
	GlowI->AddInstance(FTransform(FRotator::ZeroRotator, FVector(L * .5f, 0, 0), FVector(L / 100.f, W0 * 3.2f / 100.f, W0 * 3.2f / 100.f)));
	if (Mode == 0)                                                                                       // railgun: a spiral of glowing beads and rings of air round the beam
	{
		const int32 N = FMath::Min(220, FMath::RoundToInt(L / 38.f));
		for (int32 i = 0; i < N; i++)
		{
			const float X = 60.f + i * 38.f, A = i * .55f;
			HelixI->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, FMath::Cos(A) * 13.f, FMath::Sin(A) * 13.f), FVector(.045f)));
			HelixI->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, FMath::Cos(A + PI) * 13.f, FMath::Sin(A + PI) * 13.f), FVector(.045f)));
		}
	}
}

void AQ3Beam::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	if (Age >= Life) { Destroy(); return; }
	const float K = Age / Life;
	if (Mode == 1)
	{
		Redo -= Dt; if (Redo <= 0.f) { Redo = .035f; Rebuild(); }
		const float Fl = FMath::FRandRange(.5f, 1.f) * (1.f - K);
		LtA->SetIntensity(6000.f * Fl); LtB->SetIntensity(6000.f * Fl);
		return;
	}
	const float F = FMath::Pow(1.f - K, 1.5f), H = (1.f + K * 2.2f) * (1.f - K);
	CoreI->SetRelativeScale3D(FVector(1.f, F, F)); GlowI->SetRelativeScale3D(FVector(1.f, F, F));
	HelixI->SetRelativeScale3D(FVector(1.f, H, H));
	LtA->SetIntensity(9000.f * F); LtB->SetIntensity(9000.f * F);
}

// ---------------------------------------------------------------------------------------------- the effects themselves
namespace Q3Fx
{
	static const FLinearColor HotWhite(1.9f, 1.8f, 1.4f), HotYellow(1.6f, .95f, .18f), HotOrange(1.5f, .5f, .08f), HotRed(1.1f, .2f, .04f), SmokeGrey(.3f, .3f, .32f), SmokeDark(.15f, .15f, .16f), Dust(.22f, .19f, .15f), Brass(.45f, .28f, .07f), ShellRed(.5f, .06f, .05f), Blue(.8f, 1.6f, 3.f), BlueWhite(2.2f, 2.8f, 3.f);

	void LocalSmoke(UWorld* W, const FVector& At, const FVector& Drift, float Size, float Life)
	{
		AQ3Bit::Make(W, At, 1, FMath::FRand() < .5f ? SmokeGrey : SmokeDark, Drift + FMath::VRand() * 18.f + FVector(0, 0, 30.f), FVector(Size), 3.f, Life, -20.f, 1.2f, 4);
	}

	void LocalMuzzle(UWorld* W, const FVector& At, const FVector& Dir, int32 Weapon)
	{
		static float Last = -1.f; const float T = W->GetTimeSeconds(); if (T - Last < .03f) return; Last = T;          // a shotgun fires eight pellets at once: one flash
		const float S = Weapon == 1 ? 1.6f : Weapon == 8 ? 1.f : Weapon == 2 ? 1.1f : Weapon == 0 ? 1.f : .9f;
		if (AQ3Bit* B = AQ3Bit::Make(W, At + Dir * 6.f, 1, HotWhite, Dir * 40.f, FVector(14.f * S), .2f, .06f, 0.f, 0.f, 0)) B->AddLight(FLinearColor(1.f, .75f, .4f), 7000.f * S, 520.f);
		for (int32 i = 0; i < 6; i++)                                                                                   // a star of flame spikes
		{
			const FVector D = (Dir + FMath::VRand() * .42f).GetSafeNormal(), Ln = D * FMath::FRandRange(16.f, 34.f) * S;
			AQ3Bit::Make(W, At + D * Ln.Size() * .5f, 0, i % 2 ? HotYellow : HotOrange, D * 3.f, FVector(Ln.Size(), 3.4f * S, 3.4f * S), .1f, .055f, 0.f, 0.f, 1);
		}
		if (Weapon != 4 && Weapon != 5 && FMath::FRand() < .45f) LocalSmoke(W, At + Dir * 12.f, Dir * 90.f, 2.6f * S, .55f);
	}

	void LocalSparks(UWorld* W, const FVector& At, const FVector& Normal, int32 N, bool bEnergy, const FLinearColor& C)
	{
		const FLinearColor Col = bEnergy ? (C.B > C.R ? Blue : HotYellow) : HotYellow;
		for (int32 i = 0; i < N; i++)
		{
			const FVector D = (Normal * 1.1f + FMath::VRand() * .9f).GetSafeNormal();
			AQ3Bit::Make(W, At + Normal * 2.f, 0, i % 3 == 0 ? HotWhite : Col, D * FMath::FRandRange(250.f, 1100.f), FVector(FMath::FRandRange(3.f, 7.f), .7f, .7f), .25f, FMath::FRandRange(.2f, .5f), 1700.f, .4f, 3);
		}
	}

	void LocalImpact(UWorld* W, const FVector& At, const FLinearColor& C)
	{
		{ static double Last = 0.0; const double Now = FPlatformTime::Seconds(); if (Now - Last > .07) { Last = Now; Q3Sfx::LocalPlay(W, Q3Sfx::Ricochet, At, .45f); } }
		const bool bEnergy = C.B > C.R;
		LocalSparks(W, At, FVector(0, 0, 1.f), bEnergy ? 9 : 6, bEnergy, C);
		if (AQ3Bit* B = AQ3Bit::Make(W, At, 1, bEnergy ? BlueWhite : HotWhite, FVector::ZeroVector, FVector(bEnergy ? 22.f : 12.f), .1f, .07f, 0.f, 0.f, 0)) B->AddLight(C, 2500.f, 380.f);
		AQ3Bit::Make(W, At, 1, Dust, FMath::VRand() * 20.f + FVector(0, 0, 40.f), FVector(4.f), 3.f, .45f, -10.f, 1.5f, 4);
	}

	void LocalShell(UWorld* W, const FVector& At, const FVector& Dir, bool bShotgun)
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
		AQ3Bit::Make(W, At - Dir * 18.f, 0, bShotgun ? ShellRed : Brass, Right * FMath::FRandRange(160.f, 300.f) + FVector(0, 0, FMath::FRandRange(180.f, 320.f)) - Dir * 60.f, bShotgun ? FVector(4.6f, 1.7f, 1.7f) : FVector(2.6f, .8f, .8f), 1.f, 4.f, 1500.f, 0.f, 2);
	}

	void LocalFlame(UWorld* W, const FVector& From, const FVector& To)
	{
		const FVector Dir = (To - From).GetSafeNormal();
		for (int32 i = 0; i < 6; i++)
		{
			const float Life = FMath::FRandRange(.3f, .75f), Sp = FMath::FRandRange(1300.f, 2000.f);
			const FLinearColor& C = Life < .36f ? HotYellow : Life < .5f ? HotOrange : HotRed;
			AQ3Bit* B = AQ3Bit::Make(W, From + Dir * FMath::FRandRange(10.f, 60.f), 1, C, (Dir + FMath::VRand() * .12f).GetSafeNormal() * Sp + FVector(0, 0, 80.f), FVector(FMath::FRandRange(5.f, 10.f)), FMath::FRandRange(4.f, 6.5f), Life, -260.f, 1.6f, 4);
			if (B && i == 0) B->AddLight(FLinearColor(1.f, .5f, .15f), 2200.f, 800.f);
		}
		LocalSparks(W, From + Dir * 160.f, Dir, 2, false, HotOrange);
		if (FMath::FRand() < .4f) LocalSmoke(W, From + Dir * FMath::FRandRange(250.f, 500.f), FVector(0, 0, 80.f), 24.f, 1.2f);
	}

	void LocalSaw(UWorld* W, const FVector& From, const FVector& To)
	{
		const FVector Dir = (To - From).GetSafeNormal();
		LocalSparks(W, To, -Dir, 7, false, HotYellow);
		if (AQ3Bit* B = AQ3Bit::Make(W, To, 1, HotYellow, FVector::ZeroVector, FVector(10.f), .1f, .06f, 0.f, 0.f, 0)) B->AddLight(FLinearColor(1.f, .7f, .3f), 2000.f, 300.f);
	}

	void LocalExplosion(UWorld* W, const FVector& At, float R)
	{
		const float S = FMath::Clamp(R / 400.f, .5f, 3.f);
		for (int32 i = 0; i < 13; i++)                                                                                  // the fireball
		{
			const FVector D = FMath::VRand(); const float Life = FMath::FRandRange(.45f, .95f);
			AQ3Bit::Make(W, At + D * R * .22f, 1, i < 4 ? HotWhite : i < 8 ? HotYellow : i < 11 ? HotOrange : HotRed, D * FMath::FRandRange(180.f, 520.f) * S + FVector(0, 0, 160.f), FVector(R * FMath::FRandRange(.24f, .4f)), FMath::FRandRange(1.6f, 2.4f), Life, -120.f, 1.4f, 4);
		}
		for (int32 i = 0; i < 7; i++)                                                                                   // the smoke that is left
		{
			const FVector D = FMath::VRand();
			AQ3Bit::Make(W, At + D * R * .3f + FVector(0, 0, R * .15f), 1, i % 2 ? SmokeGrey : SmokeDark, FVector(D.X, D.Y, FMath::Abs(D.Z) + .6f) * FMath::FRandRange(80.f, 260.f) * S, FVector(R * FMath::FRandRange(.3f, .5f)), FMath::FRandRange(2.2f, 3.2f), FMath::FRandRange(1.6f, 2.8f), -35.f, .6f, 4);
		}
		for (int32 i = 0; i < 26; i++)                                                                                  // sparks and burning bits
		{
			const FVector D = (FMath::VRand() + FVector(0, 0, .5f)).GetSafeNormal();
			AQ3Bit::Make(W, At, 0, i % 3 == 0 ? HotWhite : i % 3 == 1 ? HotYellow : HotOrange, D * FMath::FRandRange(700.f, 2300.f) * S, FVector(FMath::FRandRange(10.f, 24.f), 2.f, 2.f), .2f, FMath::FRandRange(.5f, 1.3f), 1500.f, .25f, 3);
		}
		for (int32 i = 0; i < 9; i++)                                                                                   // chunks
		{
			const FVector D = (FMath::VRand() + FVector(0, 0, .8f)).GetSafeNormal(); const float Sz = FMath::FRandRange(6.f, 15.f);
			AQ3Bit::Make(W, At, 0, SmokeDark, D * FMath::FRandRange(500.f, 1500.f) * S, FVector(Sz), 1.f, 3.5f, 1700.f, .1f, 2);
		}
		AQ3Bit::Make(W, At + FVector(0, 0, 8.f), 2, FLinearColor(1.1f, .95f, .75f), FVector::ZeroVector, FVector(R * .2f, R * .2f, 4.f), 11.f, .35f, 0.f, 0.f, 0);   // the shock wave along the floor
	}
}

// ---------------------------------------------------------------------------------------------- what a shot looks like, by weapon
void Q3Fx::LocalTracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& C, bool bThick, int32 Weapon)
{
	const FVector Ray = To - From; const float L = Ray.Size();
	if (L < 1.f || !W) return;
	const FVector Dir = Ray / L;
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	switch (Weapon)
	{
	case 4:                                                                                        // plasma: a bolt of blue-white fire with a halo, flying fast
	{
		const float Sp = 9000.f, Life = FMath::Max(.02f, L / Sp);
		if (AQ3Bit* B = AQ3Bit::Make(W, From, 1, BlueWhite, Dir * Sp, FVector(46.f, 13.f, 13.f), 1.f, Life, 0.f, 0.f, 1)) B->AddLight(FLinearColor(.4f, .8f, 1.f), 6000.f, 520.f);
		AQ3Bit::Make(W, From, 1, Blue * .6f, Dir * Sp, FVector(80.f, 28.f, 28.f), 1.f, Life, 0.f, 0.f, 1);
		LocalMuzzle(W, From, Dir, 4);
		break;
	}
	case 5:                                                                                        // railgun: a white-hot line, a blue glow round it, and a spiral that drifts apart
	{
		if (AQ3Beam* B = W->SpawnActor<AQ3Beam>(From, FRotator::ZeroRotator, SP)) B->Init(0, From, To, FLinearColor(3.f, 3.f, 3.f), Blue, 2.f, .75f);
		LocalMuzzle(W, From, Dir, 5);
		break;
	}
	case 9:                                                                                        // lightning: a jagged bolt that flickers
	{
		if (AQ3Beam* B = W->SpawnActor<AQ3Beam>(From, FRotator::ZeroRotator, SP)) B->Init(1, From, To, FLinearColor(3.f, 3.f, 3.2f), FLinearColor(.5f, 1.f, 3.f), 1.3f, .24f);
		LocalSparks(W, To, -Dir, 4, true, Blue);
		break;
	}
	case 6: LocalFlame(W, From, To); break;
	case 7: LocalSaw(W, From, To); break;
	case -2:                                                                                       // an enemy's ball of fire
	{
		if (AQ3Beam* B = W->SpawnActor<AQ3Beam>(From, FRotator::ZeroRotator, SP)) B->Init(2, From, To, HotYellow, HotOrange, 16.f, .28f);
		break;
	}
	default:                                                                                       // bullets: a short bright streak flying much faster than the eye can follow, a flash, a casing
	{
		const float Len = Weapon == 1 ? 90.f : 210.f, Sp = 17000.f;
		AQ3Bit::Make(W, From + Dir * Len * .5f, 0, Weapon == 1 ? HotOrange : HotYellow, Dir * Sp, FVector(Len, Weapon == 8 ? 1.6f : 1.4f, Weapon == 8 ? 1.6f : 1.4f), 1.f, FMath::Max(.015f, (L - Len * .5f) / Sp), 0.f, 0.f, 1);
		LocalMuzzle(W, From, Dir, Weapon);
		if (Weapon == 0 || Weapon == 1 || Weapon == 2 || (Weapon == 8 && FMath::FRand() < .5f)) { static float LastShell = -1.f; const float T = W->GetTimeSeconds(); if (T - LastShell > .03f) { LastShell = T; LocalShell(W, From, Dir, Weapon == 1); } }
		break;
	}
	}
}
