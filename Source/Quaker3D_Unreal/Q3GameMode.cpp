#include "Q3GameMode.h"
#include "Q3Mode.h"
#include "Q3Common.h"
#include "Q3Player.h"
#include "Q3Enemy.h"
#include "Q3Pickup.h"
#include "Q3Preview.h"
#include "Q3Look.h"
#include "Q3Secret.h"
#include "Q3Door.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Q3Rocket.h"
#include "Q3Hud.h"
#include "Q3Controller.h"
#include "Q3Sfx.h"
#include "Q3Fx.h"
#include "Q3Shot.h"
#include "Net/UnrealNetwork.h"
#include "Engine/NetDriver.h"
#include "Q3Save.h"
#include "Q3Team.h"
#include "Q3Trees.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DateTime.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "Q3Fire.h"
#include "Q3UnityLink.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "UnrealClient.h"

// ------------------------------------------------------------------ the level actor
AQ3LevelActor::AQ3LevelActor()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TreeMat(TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Masked.Widget3DPassThrough_Masked"));      // the picture material for the photo trees (a hard reference, so it is cooked)
	if (TreeMat.Succeeded()) Q3Trees::PassMat = TreeMat.Object;
	PrimaryActorTick.bCanEverTick = true;
	Walls = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Walls"));
	Floors = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Floors"));
	Ceils = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ceils"));
	Steps = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Steps"));
	RootComponent = Walls;
	Floors->SetupAttachment(Walls); Ceils->SetupAttachment(Walls); Steps->SetupAttachment(Walls);
}

// A staircase (18 solid steps) or a ramp (24 smaller ones) rising to the upper floor. Every step is a solid block from the ground up,
// so nobody can walk, jump or squeeze into the stair body from any side.
void AQ3LevelActor::BuildLink(const FQ3Link& L, float Rise)
{
	const int32 N = FMath::Max(L.bRamp ? 24 : 18, FMath::CeilToInt(Rise / 36.f));   // never a step taller than a character can walk up (Unity's tall floors need more steps)
	const float Run = L.Len * Q3::Cell, StepLen = Run / N;
	const FVector Dir(L.DX, L.DZ, 0.f);
	const FVector Origin = Q3::CellCentre(L.X, L.Z) - Dir * (Q3::Cell * .5f);
	const FRotator Rot(0.f, FMath::RadiansToDegrees(FMath::Atan2((float)L.DZ, (float)L.DX)), 0.f);
	for (int32 i = 0; i < N; i++)
	{
		const float Hgt = Rise * (i + 1) / N;
		const FVector C = Origin + Dir * (StepLen * (i + .5f)) + FVector(0, 0, Hgt * .5f);
		Steps->AddInstance(FTransform(Rot, C, FVector((StepLen + 2.f) / 100.f, Q3::Cell / 100.f, Hgt / 100.f)));
	}
}

void AQ3LevelActor::Build(const FQ3Level& L)
{
	if (L.bOutdoor) { BuildOutdoor(L); return; }
	const uint8 Hue = (uint8)((L.Level * 23 + 10) % 256);
	UInstancedStaticMeshComponent* Comp[4] = { Walls, Floors, Ceils, Steps };
	const FLinearColor Col[4] = { FLinearColor::MakeFromHSV8(Hue, 110, 150), FLinearColor::MakeFromHSV8(Hue, 70, 90), FLinearColor::MakeFromHSV8(Hue, 90, 60), FLinearColor::MakeFromHSV8(Hue, 60, 130) };
	for (int32 i = 0; i < 4; i++)
	{
		Comp[i]->SetStaticMesh(Q3::CubeMesh());
		Comp[i]->SetMaterial(0, Q3::Mat(this, Col[i]));
		Comp[i]->SetCollisionProfileName(TEXT("BlockAll"));
		Comp[i]->SetCastShadow(false);
		Comp[i]->ClearInstances();
	}
	const float K = Q3::Cell / 100.f;
	const FLinearColor Glow = FLinearColor(1.f, .75f + .2f * FMath::Sin(L.Level * .7f), .5f + .3f * FMath::Cos(L.Level * 1.3f));
	auto Light = [&](const FVector& At)
	{
		UPointLightComponent* Lt = NewObject<UPointLightComponent>(this);
		Lt->SetupAttachment(RootComponent); Lt->RegisterComponent();
		Lt->SetWorldLocation(At);
		Lt->SetIntensity(900.f); Lt->SetAttenuationRadius(1000.f); Lt->SetLightColor(Glow); Lt->SetCastShadows(false);
	};
	auto Slab = [&](UInstancedStaticMeshComponent* C, const FVector& At) { C->AddInstance(FTransform(FRotator::ZeroRotator, At, FVector(K, K, .2f))); };
	const float WallTopLow = Q3::UpZ;                       // the lower walls reach the underside of the upper floor's top, so there is no gap
	if (GetNetMode() != NM_Client) for (const FIntPoint& Dr : L.DoorCells)
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQ3LockedDoor* D = GetWorld()->SpawnActor<AQ3LockedDoor>(Q3::CellCentre(Dr.X, Dr.Y, WallTopLow * .5f), FRotator::ZeroRotator, SP)) D->Init(L.Level, WallTopLow);
	}
	if (GetNetMode() != NM_Client) for (const FIntPoint& Sw : L.SecretWalls)
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQ3SecretWall* W = GetWorld()->SpawnActor<AQ3SecretWall>(Q3::CellCentre(Sw.X, Sw.Y, WallTopLow * .5f), FRotator::ZeroRotator, SP)) W->Init(L.Level, WallTopLow);
	}

	for (int32 Y = 0; Y < L.Size; Y++)
		for (int32 X = 0; X < L.Size; X++)
		{
			const FVector C = Q3::CellCentre(X, Y);
			const bool bSolid = L.Solid(X, Y);
			if (!bSolid)
			{
				if (L.Walkable(X, Y))                       // ground floor with a ceiling (which is also the upper floor's slab)
				{
					Slab(Floors, C + FVector(0, 0, -10.f));
					Slab(Ceils, C + FVector(0, 0, Q3::WallH + 10.f));
					if (X % 2 == 0 && Y % 2 == 0) Light(C + FVector(0, 0, Q3::WallH - 80.f));
				}
			}
			else
			{
				bool Edge = false;
				for (int32 dy = -1; dy <= 1 && !Edge; dy++) for (int32 dx = -1; dx <= 1; dx++) if (!L.Solid(X + dx, Y + dy)) { Edge = true; break; }
				if (L.IsSecret(X, Y) || L.IsDoor(X, Y))     // the doorway behind a cracked wall or vault door needs its own floor and ceiling
				{
					Slab(Floors, C + FVector(0, 0, -10.f));
					Slab(Ceils, C + FVector(0, 0, Q3::WallH + 10.f));
				}
				else if (Edge) Walls->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, WallTopLow * .5f), FVector(K, K, WallTopLow / 100.f)));
			}
			if (!L.bStairs) continue;
			// ---- upper floor
			const TCHAR U = L.UAt(X, Y);
			if (U != TEXT('#'))
			{
				if (U != TEXT('w') && bSolid) Slab(Ceils, C + FVector(0, 0, Q3::WallH + 10.f));            // the floor over solid rock below
				Slab(Ceils, C + FVector(0, 0, Q3::UpTop + 10.f));                                          // upper ceiling (also closes the stairwell)
				if (U != TEXT('w') && X % 2 == 0 && Y % 2 == 0) Light(C + FVector(0, 0, Q3::UpTop - 80.f));
			}
			else
			{
				bool Edge = false;
				for (int32 dy = -1; dy <= 1 && !Edge; dy++) for (int32 dx = -1; dx <= 1; dx++) if (L.UAt(X + dx, Y + dy) != TEXT('#')) { Edge = true; break; }
				if (Edge) Walls->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, Q3::UpZ + (Q3::UpTop - Q3::UpZ) * .5f), FVector(K, K, (Q3::UpTop - Q3::UpZ) / 100.f)));
			}
		}
	for (const FQ3Link& Lk : L.Links) BuildLink(Lk);
	// ---- surface detail: mortar courses and brick tones, cracks, moss, stains, plinth and cornice on the walls; flagstones on the floors; beams on the ceilings
	{
		enum { MORTAR, BRICK_D, BRICK_L, MOSS, CRACK, PLINTH, CORNICE, STAIN, JOINT, FLAG_D, FLAG_L, BEAM, CEIL_D, DET_N };
		auto Tint = [](const FLinearColor& C, float F) { return FLinearColor(C.R * F, C.G * F, C.B * F, 1.f); };
		const FLinearColor Wc = Col[0], Fc = Col[1], Cc = Col[2];
		const FLinearColor DetCol[DET_N] = { Tint(Wc, .32f), Tint(Wc, .62f), Tint(Wc, 1.35f), FLinearColor(.05f, .1f, .025f), Tint(Wc, .16f), Tint(Wc, 1.2f), Tint(Wc, .75f), Tint(Wc, .5f),
			Tint(Fc, .3f), Tint(Fc, .7f), Tint(Fc, 1.35f), FLinearColor(.07f, .04f, .02f), Tint(Cc, .6f) };
		UInstancedStaticMeshComponent* DI[DET_N]; TArray<FTransform> DT[DET_N];
		for (int32 i = 0; i < DET_N; i++)
		{
			DI[i] = NewObject<UInstancedStaticMeshComponent>(this);
			DI[i]->SetStaticMesh(Q3::CubeMesh()); DI[i]->SetMaterial(0, Q3::Shared(DetCol[i]));
			DI[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision); DI[i]->SetCastShadow(false);
			DI[i]->SetupAttachment(RootComponent); DI[i]->RegisterComponent();
		}
		FRandomStream R(L.Level * 7919 + 13);
		auto Box = [&](int32 K_, const FVector& At, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator) { DT[K_].Add(FTransform(Rot, At, Size / 100.f)); };
		const float H = Q3::WallH;
		auto Face = [&](int32 X, int32 Y, float Z0, int32 dx, int32 dy)                       // one wall face, looking toward (dx,dy)
		{
			const FVector C = Q3::CellCentre(X, Y), N(dx, dy, 0.f);
			const bool bX = dx != 0;
			auto At = [&](float U, float Z, float Th) { return FVector(C.X, C.Y, 0.f) + N * (200.f + Th * .5f) + (bX ? FVector(0, U, Z) : FVector(U, 0, Z)); };
			auto Sz = [&](float Len, float Th, float Ht) { return bX ? FVector(Th, Len, Ht) : FVector(Len, Th, Ht); };
			for (int32 r = 0; r < 15; r++)
			{
				const float Zb = Z0 + r * 30.f;
				Box(MORTAR, At(0, Zb + 1.5f, 1.4f), Sz(400.f, 1.4f, 2.6f));
				const float Off = (r % 2) * 30.f;
				for (float U = -170.f + Off; U < 200.f; U += 60.f)
				{
					Box(MORTAR, At(U - 30.f, Zb + 16.5f, 1.4f), Sz(2.6f, 1.4f, 28.f));
					const float Pr = R.FRand();
					if (Pr < .36f) Box(Pr < .16f ? BRICK_D : BRICK_L, At(U, Zb + 16.5f, 1.f), Sz(54.f, 1.f, 25.f));
				}
			}
			Box(PLINTH, At(0, Z0 + 14.f, 8.f), Sz(400.f, 8.f, 28.f));
			Box(CORNICE, At(0, Z0 + H - 9.f, 6.f), Sz(400.f, 6.f, 18.f));
			for (int32 i = 0; i < 5; i++) Box(MOSS, At(R.FRandRange(-160.f, 160.f), Z0 + R.FRandRange(32.f, 90.f), 1.8f), Sz(R.FRandRange(26.f, 80.f), 1.8f, R.FRandRange(10.f, 38.f)));
			for (int32 i = 0; i < 3; i++) { const float Len = R.FRandRange(70.f, 190.f); Box(STAIN, At(R.FRandRange(-170.f, 170.f), Z0 + H - 18.f - Len * .5f, 1.2f), Sz(R.FRandRange(7.f, 16.f), 1.2f, Len)); }
			for (int32 c = 0; c < 2; c++)
			{
				float U = R.FRandRange(-150.f, 150.f), Z = Z0 + R.FRandRange(110.f, 360.f), A = R.FRandRange(60.f, 120.f);
				for (int32 s = 0; s < 5; s++)
				{
					const float Len = R.FRandRange(22.f, 46.f), Rad = FMath::DegreesToRadians(A);
					const FVector Mid = At(U + FMath::Cos(Rad) * Len * .5f, Z + FMath::Sin(Rad) * Len * .5f, 1.6f);
					Box(CRACK, Mid, Sz(Len, 1.6f, 1.4f), bX ? FRotator(0, 0, A) : FRotator(A, 0, 0));
					U += FMath::Cos(Rad) * Len; Z += FMath::Sin(Rad) * Len; A += R.FRandRange(-35.f, 35.f);
				}
			}
		};
		auto FloorAndCeiling = [&](int32 X, int32 Y, float Z0)
		{
			const FVector C = Q3::CellCentre(X, Y);
			for (int32 k = -1; k <= 1; k++) { Box(JOINT, FVector(C.X, C.Y + k * 100.f, Z0 + .35f), FVector(400.f, 1.8f, .7f)); Box(JOINT, FVector(C.X + k * 100.f, C.Y, Z0 + .35f), FVector(1.8f, 400.f, .7f)); }
			for (int32 i = 0; i < 4; i++) for (int32 j = 0; j < 4; j++)
			{
				const float Pr = R.FRand();
				if (Pr < .5f) Box(Pr < .22f ? FLAG_D : FLAG_L, FVector(C.X - 150.f + i * 100.f, C.Y - 150.f + j * 100.f, Z0 + .3f), FVector(95.f, 95.f, .5f));
			}
			Box(BEAM, FVector(C.X, C.Y, Z0 + H - 12.f), FVector(400.f, 28.f, 24.f));
			for (int32 i = 0; i < 4; i++) if (R.FRand() < .6f) Box(CEIL_D, FVector(C.X - 150.f + i * 100.f, C.Y + 100.f * (R.FRand() < .5f ? -1 : 1), Z0 + H - .3f), FVector(95.f, 95.f, .5f));
		};
		static const int32 DX4[4] = { 1, -1, 0, 0 }, DY4[4] = { 0, 0, 1, -1 };
		for (int32 Y = 0; Y < L.Size; Y++)
			for (int32 X = 0; X < L.Size; X++)
			{
				// a cracked wall or vault door cell is floor once opened, so no brickwork is hung on it (it would be left floating in the doorway)
				auto Open = [&](int32 Ox, int32 Oy) { return (L.Walkable(Ox, Oy) && !L.Solid(Ox, Oy)) || L.IsSecret(Ox, Oy) || L.IsDoor(Ox, Oy); };
				if (Open(X, Y)) FloorAndCeiling(X, Y, 0.f);
				else if (L.Solid(X, Y)) for (int32 k = 0; k < 4; k++) if (Open(X + DX4[k], Y + DY4[k])) Face(X, Y, 0.f, DX4[k], DY4[k]);
				if (!L.bStairs) continue;
				if (L.UWalkable(X, Y)) FloorAndCeiling(X, Y, Q3::UpZ);
				else if (L.UAt(X, Y) == TEXT('#')) for (int32 k = 0; k < 4; k++) if (L.UWalkable(X + DX4[k], Y + DY4[k])) Face(X, Y, Q3::UpZ, DX4[k], DY4[k]);
			}
		for (int32 i = 0; i < DET_N; i++) DI[i]->AddInstances(DT[i], false);
	}
	// braziers: a few floor cells, hugging a wall
	for (int32 Y = 1; Y < L.Size - 1; Y++) for (int32 X = 1; X < L.Size - 1; X++)
	{
		if (!L.Walkable(X, Y) || (X * 7 + Y * 13 + L.Level * 5) % 17 != 0) continue;
		static const int32 DXs[4] = { 1, -1, 0, 0 }, DYs[4] = { 0, 0, 1, -1 };
		for (int32 k = 0; k < 4; k++) if (L.Solid(X + DXs[k], Y + DYs[k])) { AddBrazier(Q3::CellCentre(X, Y) + FVector(DXs[k] * 135.f, DYs[k] * 135.f, 0.f)); break; }
	}
}

// ------------------------------------------------------------------ the director: one on every machine (replicated from the server)
int32 AQ3GameMode::PendingHostKind = -1, AQ3GameMode::PendingHostLevel = 0, AQ3GameMode::PendingHostCls = 1;

AQ3GameMode::AQ3GameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bReplicates = true; bAlwaysRelevant = true; SetReplicatingMovement(false);
	SetNetUpdateFrequency(20.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	TeamScore[0] = TeamScore[1] = 0; FlagState[0] = FlagState[1] = 0; FlagPos[0] = FlagPos[1] = FVector::ZeroVector;
	FlagHome[0] = FlagHome[1] = FVector::ZeroVector;
}

void AQ3GameMode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3GameMode, SetupSeq); DOREPLIFETIME(AQ3GameMode, GameKind); DOREPLIFETIME(AQ3GameMode, LevelIndex); DOREPLIFETIME(AQ3GameMode, Difficulty);
	DOREPLIFETIME(AQ3GameMode, Alive); DOREPLIFETIME(AQ3GameMode, TotalEnemies); DOREPLIFETIME(AQ3GameMode, bTeam); DOREPLIFETIME(AQ3GameMode, bMatchOver);
	DOREPLIFETIME(AQ3GameMode, Winner); DOREPLIFETIME(AQ3GameMode, OverText); DOREPLIFETIME(AQ3GameMode, TeamScore); DOREPLIFETIME(AQ3GameMode, CapLimit);
	DOREPLIFETIME(AQ3GameMode, MatchLeft); DOREPLIFETIME(AQ3GameMode, FlagState); DOREPLIFETIME(AQ3GameMode, FlagPos); DOREPLIFETIME(AQ3GameMode, FragLimit);
	DOREPLIFETIME(AQ3GameMode, SecretsFound); DOREPLIFETIME(AQ3GameMode, SecretsTotal); DOREPLIFETIME(AQ3GameMode, LevelClock); DOREPLIFETIME(AQ3GameMode, EventText); DOREPLIFETIME(AQ3GameMode, EventSeq);
}

AQ3GameMode* AQ3GameMode::Get(UWorld* W)
{
	static TWeakObjectPtr<AQ3GameMode> Cache;
	if (!W) return nullptr;
	if (Cache.IsValid() && Cache->GetWorld() == W) return Cache.Get();
	for (TActorIterator<AQ3GameMode> It(W); It; ++It) { Cache = *It; return *It; }
	return nullptr;
}

void AQ3GameMode::OnRep_Setup() { if (!HasAuthority()) BuildLocal(); }
void AQ3GameMode::OnRep_Event() { EventUntil = FPlatformTime::Seconds() + 4.0; }

void AQ3GameMode::LoadSettings()
{
	FString Sec = TEXT("Quaker3D");
	GConfig->GetFloat(*Sec, TEXT("Sens"), Sens, GGameUserSettingsIni);
	GConfig->GetFloat(*Sec, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->GetFloat(*Sec, TEXT("Master"), MasterVol, GGameUserSettingsIni);
	GConfig->GetFloat(*Sec, TEXT("Fx"), FxVol, GGameUserSettingsIni);
	GConfig->GetFloat(*Sec, TEXT("Music"), MusicVol, GGameUserSettingsIni);
	GConfig->GetFloat(*Sec, TEXT("Aim"), AimStrength, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->GetBool(*Sec, TEXT("Public"), bPublic, GGameUserSettingsIni);
	GConfig->GetInt(*Sec, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
	Difficulty = FMath::Clamp(Difficulty, 0, 3);
}

void AQ3GameMode::SaveSettings() const
{
	FString Sec = TEXT("Quaker3D");
	GConfig->SetFloat(*Sec, TEXT("Sens"), Sens, GGameUserSettingsIni);
	GConfig->SetFloat(*Sec, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->SetFloat(*Sec, TEXT("Master"), MasterVol, GGameUserSettingsIni);
	GConfig->SetFloat(*Sec, TEXT("Fx"), FxVol, GGameUserSettingsIni);
	GConfig->SetFloat(*Sec, TEXT("Music"), MusicVol, GGameUserSettingsIni);
	GConfig->SetFloat(*Sec, TEXT("Aim"), AimStrength, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetBool(*Sec, TEXT("Public"), bPublic, GGameUserSettingsIni);
	GConfig->SetInt(*Sec, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AQ3GameMode::Init(const FString& Options)
{
	LoadSettings();
	int32 L = 1, D = Difficulty;
	bool bDirect = FParse::Value(FCommandLine::Get(), TEXT("level="), L) || FParse::Param(FCommandLine::Get(), TEXT("nomenu"));
	FParse::Value(FCommandLine::Get(), TEXT("difficulty="), D);
	Difficulty = FMath::Clamp(D, 0, 3);
	FString HostArg;                                                                              // test / dedicated-style start: -host=coop|pvp|team
	if (FParse::Value(FCommandLine::Get(), TEXT("host="), HostArg)) { PendingHostKind = HostArg == TEXT("pvp") ? 1 : HostArg == TEXT("team") ? 2 : 0; PendingHostLevel = FMath::Clamp(L - 1, 0, Q3Levels::Count - 1); FParse::Value(FCommandLine::Get(), TEXT("cls="), PendingHostCls); }
	if (PendingHostKind >= 0) bDirect = true;
	// A finished (Shipping) build ignores "?listen" on the command line, so a server asked for with -host or -dedicated opens itself here.
	static bool bSelfHosted = false;                                                             // once only: if the port is taken, do not reload for ever
	if (!bSelfHosted && GetNetMode() == NM_Standalone && (Q3Dedicated() || FCString::Stristr(FCommandLine::Get(), TEXT("-host="))))
	{ bSelfHosted = true; if (PendingHostKind < 0) PendingHostKind = 0; UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("listen")); }
	Menu = bDirect ? EQ3Menu::None : EQ3Menu::Main;
	FString MenuArg; if (FParse::Value(FCommandLine::Get(), TEXT("menu="), MenuArg)) { MenuBack = EQ3Menu::Pause; Menu = MenuArg == TEXT("options") ? EQ3Menu::Options : MenuArg == TEXT("levels") ? EQ3Menu::Levels : MenuArg == TEXT("multi") ? EQ3Menu::Multi : EQ3Menu::Pause; if (Menu == EQ3Menu::Multi) LanSearch(); }
	if (PendingHostKind == 2) { StartTeam(PendingHostCls); }
	else if (PendingHostKind == 1) LoadLevel(PendingHostLevel, false, 1);
	else LoadLevel(PendingHostKind == 0 ? PendingHostLevel : FMath::Clamp(L - 1, 0, Q3Levels::Count - 1), false, 0);
}

// ---- menu flow
void AQ3GameMode::OpenMenu(EQ3Menu M)
{
	if (M == EQ3Menu::Options || M == EQ3Menu::Levels || M == EQ3Menu::Multi || M == EQ3Menu::Character) { if (Menu == EQ3Menu::Main || Menu == EQ3Menu::Pause) MenuBack = Menu; }
	Menu = M;
	if (M == EQ3Menu::Character && !Preview && GetWorld()) { Preview = GetWorld()->SpawnActor<AQ3Preview>(); if (Preview) Preview->Setup(); }
	if (Preview) Preview->bShow = M == EQ3Menu::Character;
}
void AQ3GameMode::CloseMenu() { Menu = EQ3Menu::None; MenuClosedAt = FPlatformTime::Seconds(); SaveSettings(); }
bool AQ3GameMode::JustClosedMenu() const { return FPlatformTime::Seconds() - MenuClosedAt < .35; }
void AQ3GameMode::OnEscape()
{
	switch (Menu)
	{
	case EQ3Menu::None: OpenMenu(EQ3Menu::Pause); break;
	case EQ3Menu::Pause: CloseMenu(); break;
	case EQ3Menu::Options: case EQ3Menu::Levels: case EQ3Menu::Multi: SaveSettings(); Menu = MenuBack; break;
	case EQ3Menu::Character: FQ3Look::SaveMine(); Menu = MenuBack; if (Preview) Preview->bShow = false; break;
	case EQ3Menu::Class: if (bTeam) CloseMenu(); else Menu = EQ3Menu::Main; break;
	default: break;
	}
}
void AQ3GameMode::StartGame(int32 Index)
{
	SaveSettings();
	LoadLevel(Index, true, 0);
	CloseMenu();
}
void AQ3GameMode::StartPvp(int32 Index)
{
	SaveSettings();
	LoadLevel(Index, true, 1);
	CloseMenu();
}

// ---- network: host and join
void AQ3GameMode::HostGame(int32 Kind, int32 Level, int32 Cls)
{
	SaveSettings();
	PendingHostKind = Kind; PendingHostLevel = Level; PendingHostCls = Cls;
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("listen"));
}
void AQ3GameMode::JoinGame(const FString& Address)
{
	FString A = Address; A.TrimStartAndEndInline();
	if (A.IsEmpty()) return;
	if (!A.Contains(TEXT(":"))) A += TEXT(":7777");
	PendingHostKind = -1;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->ClientTravel(A, TRAVEL_Absolute);
}
void AQ3GameMode::LeaveGame()
{
	PendingHostKind = -1;
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")));
}

// ---- scenery and actors
void AQ3GameMode::ClearLocal()
{
	for (TActorIterator<AQ3Blast> It(GetWorld()); It; ++It) It->Destroy();
	for (AActor* A : SkyActors) if (A) A->Destroy();
	SkyActors.Reset();
	if (LevelActor) { LevelActor->Destroy(); LevelActor = nullptr; }
	for (TActorIterator<AQ3Fire> It(GetWorld()); It; ++It) It->Destroy();        // destroying the level actor only detaches its flames, which left them floating in the next level
}

void AQ3GameMode::ClearActors()
{
	for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3LockedDoor> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) It->bHasKey = false;
	for (TActorIterator<AQ3Rocket> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AQ3Flag> It(GetWorld()); It; ++It) It->Destroy();
	Bots.Reset(); Flags[0] = Flags[1] = nullptr;
	if (Start) { Start->Destroy(); Start = nullptr; }
	ClearLocal();
}

// The scenery every machine builds for itself from the level number (the generator is seeded, so all machines get the same level).
void AQ3GameMode::BuildLocal()
{
	ClearLocal();
	Q3::SetUnityHeights(bUnity);                                                                     // a Unity host builds 8 m rooms
	Lvl = GameKind == 2 ? Q3Levels::GenerateOutdoor() : Q3Levels::Generate(LevelIndex, Difficulty, bUnity, GameKind == 1);
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	LevelActor = GetWorld()->SpawnActor<AQ3LevelActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
	LevelActor->Build(Lvl);
	Seen[0].Init(GameKind == 2, Lvl.Size * Lvl.Size); if (Lvl.bStairs) Seen[1].Init(false, Lvl.Size * Lvl.Size); else Seen[1].Reset();
	if (GameKind == 2)
	{
		BuildSky();
		for (int32 T = 0; T < 2; T++)
		{
			FlagHome[T] = Q3::CellCentre(Lvl.FlagCell[T].X, Lvl.FlagCell[T].Y, 0.f);
			TeamSpawns[T].Reset(); for (const FIntPoint& P : Lvl.Spawn[T]) TeamSpawns[T].Add(Q3::CellCentre(P.X, P.Y, 100.f));
		}
	}
	if (GameKind != 2 && GetWorld()) if (APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, SP))     // gloom: a fixed, dim exposure so the dark stays dark and only the torches glow
	{
		float Bias = 2.f; FParse::Value(FCommandLine::Get(), TEXT("dbias="), Bias);
		PP->bUnbound = true; FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 1.f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = Bias;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = .9f;
		SkyActors.Add(PP);
	}
	if (GameKind != 2 && GetWorld()) if (AExponentialHeightFog* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 100.f), FRotator::ZeroRotator, SP))     // a faint cold haze: distant corridors fade into the dark
	{
		float Dens = .0035f; FParse::Value(FCommandLine::Get(), TEXT("fogd="), Dens);
		UExponentialHeightFogComponent* Fc = Fog->GetComponent();
		Fc->SetFogDensity(Dens); Fc->SetFogHeightFalloff(.05f); Fc->SetStartDistance(250.f); Fc->SetFogMaxOpacity(.9f);
		Fc->SetFogInscatteringColor(FLinearColor(.05f, .06f, .09f)); Fc->SetVolumetricFog(false);
		SkyActors.Add(Fog);
	}
	OpenCells.Reset(); FieldCells.Reset();
	for (int32 Y = 0; Y < Lvl.Size; Y++) for (int32 X = 0; X < Lvl.Size; X++)
	{
		if (Lvl.At(X, Y) == TEXT('.') && GameKind != 2) OpenCells.Add(Q3::CellCentre(X, Y, 55.f));
		if (GameKind == 2 && Lvl.At(X, Y) == TEXT('.')) { const FVector C = Q3::CellCentre(X, Y, 100.f); if (FVector::Dist2D(C, FlagHome[0]) > 1800.f && FVector::Dist2D(C, FlagHome[1]) > 1800.f) FieldCells.Add(C); }
		if (Lvl.bStairs && Lvl.UAt(X, Y) == TEXT('.')) OpenCells.Add(Q3::CellCentre(X, Y, Q3::UpZ + 55.f));
	}
	Dist.Reset(); FlowT = 1.f; BotFields.Reset();
}

// Server: the pickups and monsters of the current dungeon level.
void AQ3GameMode::FillWorld(int32 Index)
{
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FVector StartAt(Q3::Cell * 2.5f, Q3::Cell * 2.5f, 100.f);
	for (int32 Floor = 0; Floor < (Lvl.bStairs ? 2 : 1); Floor++)
		for (int32 Y = 0; Y < Lvl.Size; Y++)
			for (int32 X = 0; X < Lvl.Size; X++)
			{
				const TCHAR C = Floor == 0 ? Lvl.At(X, Y) : Lvl.UAt(X, Y);
				if (C == TEXT('#') || C == TEXT('.') || C == TEXT('=') || C == TEXT('w')) continue;
				const float Z0 = Floor == 0 ? 0.f : Q3::UpZ;
				if (C == TEXT('P')) { StartAt = Q3::CellCentre(X, Y, 100.f); continue; }
				if (C == TEXT('E') || C == TEXT('B'))
				{
					if (GameKind == 1) continue;                                                    // deathmatch: no monsters
					if (AQ3Enemy* E = GetWorld()->SpawnActor<AQ3Enemy>(Q3::CellCentre(X, Y, Z0 + 110.f), FRotator(0, FMath::FRand() * 360.f, 0), SP))
					{
						const int32 Mix = (TotalEnemies + Index) % (Index >= 1 ? 4 : 3);
						E->Setup(Index, Difficulty, C == TEXT('B') ? EQ3Type::Boss : Mix == 3 ? EQ3Type::Undead : (EQ3Type)Mix); LevelEnemies.Add(E); Alive++; TotalEnemies++;
					}
					continue;
				}
				if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(Q3::CellCentre(X, Y, Z0 + 55.f), FRotator::ZeroRotator, SP)) { P->Init(C); P->bRespawn = GameKind == 1; LevelPickups.Add(P); }
			}
	for (const FQ3Loot& I : Lvl.Loot)                                                   // after the grid's items, so saved pickup numbers stay put
		if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(Q3::CellCentre(I.X, I.Y, 55.f) + FVector(I.OX, I.OY, 0.f), FRotator::ZeroRotator, SP)) { P->Init(I.Code); P->bRespawn = GameKind == 1; LevelPickups.Add(P); }
	Start = GetWorld()->SpawnActor<APlayerStart>(StartAt, FRotator::ZeroRotator, SP);
	NextDrop = 6.f; Drops.Reset();
	if (FParse::Param(FCommandLine::Get(), TEXT("showcase")))                                      // test: one of each creature in an arc in front of the player
	{
		const EQ3Type Ty[6] = { EQ3Type::Grunt, EQ3Type::Hound, EQ3Type::Floater, EQ3Type::Undead, EQ3Type::Boss, EQ3Type::Grunt };
		for (int32 i = 0; i < 5; i++)
		{
			const float A = FMath::DegreesToRadians(-48.f + i * 24.f);
			if (AQ3Enemy* E = GetWorld()->SpawnActor<AQ3Enemy>(StartAt + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (Ty[i] == EQ3Type::Boss ? 900.f : 520.f), FRotator(0, 180.f + FMath::RadiansToDegrees(A), 0), SP)) { E->Setup(Index, Difficulty, Ty[i]); Alive++; TotalEnemies++; }
		}
	}
}

void AQ3GameMode::LoadLevel(int32 Index, bool bResetPlayer, int32 Kind)
{
	if (!IsServer()) return;
	ClearActors();
	GameKind = Kind; bTeam = false; bMatchOver = false; Winner = -1; OverText.Empty(); LevelIndex = Index;
	TeamScore[0] = TeamScore[1] = 0; Alive = 0; TotalEnemies = 0; Kills = 0; SecretsFound = 0; LevelClock = 0.f; LevelEnemies.Reset(); LevelPickups.Reset();
	BuildLocal();
	FillWorld(Index);
	SecretsTotal = Lvl.SecretWalls.Num();
	UE_LOG(LogTemp, Display, TEXT("Q3 level %d size=%d stairs=%d links=%d enemies=%d kind=%d secrets=%d doors=%d"), Index + 1, Lvl.Size, Lvl.bStairs ? 1 : 0, Lvl.Links.Num(), TotalEnemies, Kind, Lvl.SecretWalls.Num(), Lvl.DoorCells.Num());
	++SetupSeq;
	int32 N = 0;
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It, ++N)
	{
		AQ3Player* Pl = *It;
		if (bResetPlayer) { Pl->ResetForNewGame(); Pl->Kills = 0; Pl->Deaths = 0; }
		const FVector At = Kind == 1 ? FreeSpawn(Pl) : Start->GetActorLocation() + FVector((N % 3) * 90.f, (N / 3) * 90.f, 0.f);
		Pl->TeleportTo(At, FRotator::ZeroRotator);
		Pl->GetCharacterMovement()->StopMovementImmediately();
		Pl->ClientRespawned(FRotator::ZeroRotator);
	}
}

void AQ3GameMode::Announce(const FString& S) { EventText = S; ++EventSeq; EventUntil = FPlatformTime::Seconds() + 4.0; UE_LOG(LogTemp, Display, TEXT("Q3 %s"), *S); }

// ---- effects that every machine plays itself
void AQ3GameMode::McBlast_Implementation(FVector At, float Radius, FLinearColor C, float Time) { Q3Fx::LocalBlast(GetWorld(), At, Radius, C, Time); }
void AQ3GameMode::McBlood_Implementation(FVector At, FVector Dir, int32 N, float Speed) { Q3Fx::LocalBlood(GetWorld(), At, Dir, N, Speed); }
void AQ3GameMode::McGibs_Implementation(FVector At, FLinearColor C, float Mult) { Q3Fx::LocalGibs(GetWorld(), At, C, Mult); }
void AQ3GameMode::McSfx_Implementation(int32 Id, FVector At, float Vol, AActor* Skip)
{
	if (const AQ3Player* Me = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0))) if (Skip == Me) return;
	Q3Sfx::LocalPlay(GetWorld(), Id, At, Vol);
}
void AQ3GameMode::McTracer_Implementation(FVector From, FVector To, FLinearColor C, bool bThick, int32 Weapon) { Q3Fx::LocalTracer(GetWorld(), From, To, C, bThick, Weapon); }
void AQ3GameMode::McShake_Implementation(FVector At, float Mag)
{
	if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0)) Q3Fx::LocalShake(At, Me->GetActorLocation(), Mag);
}

void AQ3GameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (IsServer() && GameKind == 0 && TotalEnemies > 0 && !bCleared()) LevelClock += Dt;
	Q3Sfx::Master = MasterVol; Q3Sfx::Effects = FxVol; Q3Sfx::Music = MusicVol;
	Q3Sfx::MusicTick(GetWorld(), Menu != EQ3Menu::None ? 0 : (GameKind == 1 || GameKind == 2) ? 1 : 2);      // menus: dark, team and deathmatch: battle, single player and co-op: eerie
	Q3Sfx::AmbientTick(GetWorld(), Menu == EQ3Menu::None ? (GameKind == 2 ? 1 : 0) : -1);
	LanTick();
	{ static bool bGc = false; if (!bGc && FParse::Param(FCommandLine::Get(), TEXT("gencheck"))) { bGc = true; GenCheck(); } }      // test flag
	{ FString UArg; static bool bUj = false; if (!bUj && FParse::Value(FCommandLine::Get(), TEXT("joinunity="), UArg) && GetWorld()->GetRealTimeSeconds() > 4.f) { bUj = true; UE_LOG(LogTemp, Display, TEXT("Q3 joining Unity host %s"), *UArg); JoinAny(UArg); } }      // test flag
	if (ULink.IsValid()) UnityTick(Dt);
	AQ3Player* LocalP = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0));
	Q3Sfx::EerieTick(GetWorld(), Menu == EQ3Menu::None, GameKind == 0 && !IsNetGame(), LocalP ? LocalP->Health : 100.f, LocalP && LocalP->bDead);
	{ // test flags: -map=N sets the automap mode; -savetest saves at 3 s, walks away, loads at 5 s and logs the result
		static bool bInit = false; static int32 St = 0; static FVector P0;
		if (!bInit) { bInit = true; int32 M; if (FParse::Value(FCommandLine::Get(), TEXT("map="), M)) MapMode = M; }
		static bool bTeamStarted = false; int32 TC = -1;
		if (IsServer() && !bTeamStarted && FParse::Value(FCommandLine::Get(), TEXT("team="), TC) && LocalP) { bTeamStarted = true; StartTeam(FMath::Clamp(TC, 0, 8)); if (FParse::Param(FCommandLine::Get(), TEXT("fieldview"))) { { float Fx = 6800.f, Fy = 8000.f, Fyaw = 30.f; FParse::Value(FCommandLine::Get(), TEXT("fx="), Fx); FParse::Value(FCommandLine::Get(), TEXT("fy="), Fy); FParse::Value(FCommandLine::Get(), TEXT("fyaw="), Fyaw); LocalP->TeleportTo(FVector(Fx, Fy, 100.f), FRotator::ZeroRotator); if (APlayerController* Pc = Cast<APlayerController>(LocalP->GetController())) Pc->SetControlRotation(FRotator(8.f, Fyaw, 0.f)); } } UE_LOG(LogTemp, Display, TEXT("Q3 team test started class=%d bots=%d"), TC, Bots.Num()); }
		if (IsServer() && bTeam && LocalP && FParse::Param(FCommandLine::Get(), TEXT("tmtest"))) { static int32 Ts = 0; const float Tn = GetWorld()->GetTimeSeconds(); if (Ts == 0 && Tn > 6.f) { Ts = 1; LocalP->TeleportTo(FlagHome[1] + FVector(0, 0, 100.f), FRotator::ZeroRotator); } else if (Ts == 1 && Tn > 8.f) { Ts = 2; UE_LOG(LogTemp, Display, TEXT("Q3 TMTEST hasFlag=%d state=%d"), LocalP->bHasFlag, FlagState[1]); LocalP->TeleportTo(FlagHome[0] + FVector(0, 0, 100.f), FRotator::ZeroRotator); } else if (Ts == 2 && Tn > 10.f) { Ts = 3; UE_LOG(LogTemp, Display, TEXT("Q3 TMTEST score red=%d blue=%d hasFlag=%d"), TeamScore[0], TeamScore[1], LocalP->bHasFlag); } }
			if (IsServer() && bTeam && LocalP && FParse::Param(FCommandLine::Get(), TEXT("armorlook")))      // test flag: step onto the town hall armor and log what happens
			{
				static int32 As = 0; const float Tn = GetWorld()->GetTimeSeconds();
				if (As == 0 && Tn > 6.f) { As = 1; UE_LOG(LogTemp, Display, TEXT("Q3 ARMOR before tier=%d armor=%.0f"), LocalP->ArmorTier, LocalP->Armor); LocalP->TeleportTo(Q3::CellCentre(28, 17, 100.f), FRotator::ZeroRotator); }
				else if (As == 1 && Tn > 8.f) { As = 2; UE_LOG(LogTemp, Display, TEXT("Q3 ARMOR after tier=%d armor=%.0f"), LocalP->ArmorTier, LocalP->Armor); }
			}
			if (IsServer() && LocalP && FParse::Param(FCommandLine::Get(), TEXT("pickshow")))      // test flag: one of every health, ammo and armor pickup in a row in front of the player
			{
				static bool bShown = false;
				if (!bShown && GetWorld()->GetTimeSeconds() > 5.f)
				{
					bShown = true; const FVector ShowAt = LocalP->GetActorLocation(); FRotator Yw(0, LocalP->GetActorRotation().Yaw, 0); const FVector Fw = Yw.Vector(), Rt = FRotationMatrix(Yw).GetScaledAxis(EAxis::Y);
					const TCHAR Codes[8] = { TEXT('H'), TEXT('A'), TEXT('c'), TEXT('f'), TEXT('H'), TEXT('A'), TEXT('b'), TEXT('e') };
					FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					for (int32 i = 0; i < 4; i++) if (AQ3Pickup* Pk = GetWorld()->SpawnActor<AQ3Pickup>(ShowAt + Fw * 250.f + Rt * (i - 1.5f) * 75.f - FVector(0, 0, 30.f), FRotator::ZeroRotator, SP)) Pk->Init(Codes[i]);
				}
			}
			if (IsServer() && bTeam && LocalP && FParse::Param(FCommandLine::Get(), TEXT("mirrorlook")))      // test flag: stand in the town hall facing its mirror
			{
				static bool bMl = false;
				if (!bMl && GetWorld()->GetTimeSeconds() > 6.f) { bMl = true; LocalP->TeleportTo(FVector(11800.f, 6950.f, 100.f), FRotator(0, -90.f, 0)); if (AController* Ct = LocalP->GetController()) Ct->SetControlRotation(FRotator(0, -90.f, 0)); }
			}
			if (IsServer() && bTeam && LocalP && FParse::Param(FCommandLine::Get(), TEXT("flaglook")))      // test flag: stand a few metres from the red flag, facing it
			{
				static bool bFl = false;
				if (!bFl && GetWorld()->GetTimeSeconds() > 5.f) { bFl = true; const FVector F0 = FlagHome[0]; UE_LOG(LogTemp, Display, TEXT("Q3 FLAG0 %.0f,%.0f,%.0f  state=%d actor=%s hidden=%d"), F0.X, F0.Y, F0.Z, FlagState[0], Flags[0] ? *Flags[0]->GetActorLocation().ToString() : TEXT("none"), Flags[0] ? (int)Flags[0]->IsHidden() : -1); LocalP->TeleportTo(F0 + FVector(0.f, -250.f, 100.f), FRotator(0, 90.f, 0)); if (AController* Ct = LocalP->GetController()) Ct->SetControlRotation(FRotator(0, 90.f, 0)); }
			}
			if (IsServer() && LocalP && FParse::Param(FCommandLine::Get(), TEXT("firelook")))      // test flag: stand a few metres from the nearest brazier, facing it
			{
				static bool bFi = false;
				if (!bFi && GetWorld()->GetTimeSeconds() > 5.f)
				{
					bFi = true; AQ3Fire* Best = nullptr; float BD = 1e12f;
					for (TActorIterator<AQ3Fire> It(GetWorld()); It; ++It) { const float D = FVector::DistSquared(It->GetActorLocation(), LocalP->GetActorLocation()); if (D < BD) { BD = D; Best = *It; } }
					if (Best)
					{
						const FVector Fp = Best->GetActorLocation(); FVector Dr = (LocalP->GetActorLocation() - Fp); Dr.Z = 0.f; Dr = Dr.GetSafeNormal();
						const FRotator Rt = (-Dr).Rotation(); LocalP->TeleportTo(Fp + Dr * 300.f + FVector(0, 0, 0.f), Rt); if (AController* Ct = LocalP->GetController()) Ct->SetControlRotation(FRotator(8.f, Rt.Yaw, 0.f));
						UE_LOG(LogTemp, Display, TEXT("Q3 FIRELOOK at %s"), *Fp.ToString());
					}
				}
			}
			if (IsServer() && bTeam && FParse::Param(FCommandLine::Get(), TEXT("botlog")))      // test flag: where are the bots every 4 seconds
			{
				static float NextLog = 0.f; const float Tn = GetWorld()->GetTimeSeconds();
				if (Tn >= NextLog)
				{
					NextLog = Tn + 4.f; int32 NB = 0, NP = 0; float MaxZ = 0.f;
					for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) NP++;
					for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) { NB++; if (!It->bDead) MaxZ = FMath::Max(MaxZ, It->GetActorLocation().Z); if (NB <= 3) UE_LOG(LogTemp, Display, TEXT("Q3 BOT t=%.0f team=%d cls=%d pos=%.0f,%.0f dead=%d"), Tn, It->Team, It->Cls, It->GetActorLocation().X, It->GetActorLocation().Y, It->bDead ? 1 : 0); }
					int32 NArm = 0, NAll = 0; for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) { NAll++; if (It->Code >= TEXT('a') && It->Code <= TEXT('f')) NArm++; }
					UE_LOG(LogTemp, Display, TEXT("Q3 BOTS t=%.0f bots=%d players=%d pickups=%d armor=%d maxZ=%.0f"), Tn, NB, NP, NAll, NArm, MaxZ);
				}
			}
		if (LocalP && FParse::Param(FCommandLine::Get(), TEXT("savetest")))
		{
			const float Ts = GetWorld()->GetTimeSeconds();
			if (St == 0 && Ts > 3.f) { St = 1; P0 = LocalP->GetActorLocation(); LocalP->bHasKey = true; for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) { It->Crack(999.f); break; } SaveGame(); LocalP->bHasKey = false; LocalP->Health = 33.f; UE_LOG(LogTemp, Display, TEXT("Q3 SAVETEST saved at %s alive=%d"), *P0.ToString(), Alive); }
			else if (St == 1 && Ts > 4.f) { St = 2; LocalP->SetActorLocation(P0 + FVector(0, 0, 3000.f)); }
			else if (St == 2 && Ts > 5.f) { St = 3; const bool Ok = LoadGame(); int32 NW = 0; for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) NW++; if (AQ3Player* KP = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0))) UE_LOG(LogTemp, Display, TEXT("Q3 SAVETEST key=%d secrets=%d/%d walls=%d"), KP->bHasKey ? 1 : 0, SecretsFound, SecretsTotal, NW); AQ3Player* NP = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0)); UE_LOG(LogTemp, Display, TEXT("Q3 SAVETEST load=%d dist=%.0f hp=%.0f alive=%d"), Ok, NP ? FVector::Dist(NP->GetActorLocation(), P0) : -1.f, NP ? NP->Health : -1.f, Alive); }
		}
		if (IsServer() && GameKind == 1 && FParse::Param(FCommandLine::Get(), TEXT("pvptest")))                // test: put the second player 150 cm in front of the first, who faces him
		{
			static bool bDone = false; TArray<AQ3Player*> L; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) L.Add(*It);
			if (!bDone && L.Num() >= 2 && GetWorld()->GetTimeSeconds() > 8.f) { bDone = true; if (!L[0]->IsLocallyControlled()) Swap(L[0], L[1]); const FVector A = L[0]->GetActorLocation(); L[1]->TeleportTo(A + FVector(150.f, 0, 0), FRotator::ZeroRotator); L[0]->ClientRespawned(FRotator::ZeroRotator); UE_LOG(LogTemp, Display, TEXT("Q3 PVPTEST placed the players")); }
		}
		static bool bListAsked = false;                                                                  // test: -listservers asks the online list once
		if (!bListAsked && FParse::Param(FCommandLine::Get(), TEXT("listservers")) && GetWorld()->GetTimeSeconds() > 2.f) { bListAsked = true; OnlineSearch(); }
		FString JoinArg; static bool bJoined = false;                                                     // test: -join=ip connects after 3 seconds
		if (!bJoined && FParse::Value(FCommandLine::Get(), TEXT("join="), JoinArg) && GetWorld()->GetTimeSeconds() > 3.f) { bJoined = true; UE_LOG(LogTemp, Display, TEXT("Q3 joining %s"), *JoinArg); JoinGame(JoinArg); }
		static double NetLogAt = 0.0; const double Now2 = FPlatformTime::Seconds();
		if (FParse::Param(FCommandLine::Get(), TEXT("netlog")) && Now2 > NetLogAt) { NetLogAt = Now2 + 3.0; int32 NP = 0, NE = 0, NK = 0, NB = 0; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) NP++; for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It) NE++; for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) NK++; for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) NB++; UE_LOG(LogTemp, Display, TEXT("Q3 NETLOG mode=%d role=%d kind=%d level=%d players=%d enemies=%d pickups=%d bots=%d lvlSize=%d local=%s hp=%.0f team=%d score=%d:%d kd=%d:%d cur=%d ammo=%d firing=%d"), (int32)GetNetMode(), (int32)GetLocalRole(), GameKind, LevelIndex + 1, NP, NE, NK, NB, Lvl.Size, LocalP ? *LocalP->GetActorLocation().ToString() : TEXT("none"), LocalP ? LocalP->Health : -1.f, LocalP ? LocalP->Team : -1, TeamScore[0], TeamScore[1], LocalP ? LocalP->Kills : -1, LocalP ? LocalP->Deaths : -1, LocalP ? LocalP->Cur : -1, LocalP ? LocalP->Ammo[LocalP->Cur] : -1, LocalP ? (int32)LocalP->IsFiring() : -1); }
	}
	// test flags: -secretlook faces the first cracked wall from the room beside it; -secretopen then blasts it open and logs the count
	{
		static bool bLook = false, bOpen = false; static float T2 = 0.f; T2 += Dt;
		if (!bLook && T2 > 3.f && Lvl.SecretWalls.Num() > 0 && FParse::Param(FCommandLine::Get(), TEXT("secretlook")))
		{
			bLook = true; const FIntPoint W = Lvl.SecretWalls[0];
			static const int32 Dx[4] = { 1, -1, 0, 0 }, Dy[4] = { 0, 0, 1, -1 };
			for (int32 D = 0; D < 4; D++) if (Lvl.At(W.X - Dx[D], W.Y - Dy[D]) == TEXT('.'))
			{
				const FVector From = Q3::CellCentre(W.X - Dx[D], W.Y - Dy[D], 100.f) - FVector(Dx[D], Dy[D], 0.f) * 120.f, To = Q3::CellCentre(W.X, W.Y, 100.f);
				if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0)) { Me->SetActorLocation(From); if (AController* C = Me->GetController()) C->SetControlRotation((To - From).Rotation()); }
				break;
			}
		}
		static bool bDoorLook = false;
		if (!bDoorLook && T2 > 3.f && Lvl.DoorCells.Num() > 0 && FParse::Param(FCommandLine::Get(), TEXT("doorlook")))
		{
			bDoorLook = true; const FIntPoint W = Lvl.DoorCells[0];
			{ int32 Keys = 0, Prizes = 0; for (TActorIterator<AQ3Pickup> Pk(GetWorld()); Pk; ++Pk) { if (Pk->Code == TEXT('k')) { Keys++; UE_LOG(LogTemp, Display, TEXT("Q3 key at cell %d,%d"), (int32)(Pk->GetActorLocation().X / Q3::Cell), (int32)(Pk->GetActorLocation().Y / Q3::Cell)); } const int32 PX = (int32)(Pk->GetActorLocation().X / Q3::Cell), PY = (int32)(Pk->GetActorLocation().Y / Q3::Cell); if (FMath::Abs(PX - W.X) + FMath::Abs(PY - W.Y) <= 3 && Pk->Code != TEXT('k')) Prizes++; } UE_LOG(LogTemp, Display, TEXT("Q3 vault: door at %d,%d keys=%d pickups near door=%d"), W.X, W.Y, Keys, Prizes); }
			static const int32 Dx[4] = { 1, -1, 0, 0 }, Dy[4] = { 0, 0, 1, -1 };
			for (int32 D = 0; D < 4; D++) if (Lvl.At(W.X - Dx[D], W.Y - Dy[D]) == TEXT('.'))
			{
				const FVector From = Q3::CellCentre(W.X - Dx[D], W.Y - Dy[D], 100.f) - FVector(Dx[D], Dy[D], 0.f) * 60.f, To = Q3::CellCentre(W.X, W.Y, 100.f);
				if (AQ3Player* Me = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0)))
				{
					if (FParse::Param(FCommandLine::Get(), TEXT("givekey"))) Me->bHasKey = true;
					Me->SetActorLocation(From + FVector(Dx[D], Dy[D], 0.f) * 180.f);
					if (AController* C = Me->GetController()) C->SetControlRotation((To - From).Rotation());
				}
				break;
			}
		}
		static bool bRate = false; if (!bRate && T2 > 4.f && FParse::Param(FCommandLine::Get(), TEXT("ratetest"))) { bRate = true; for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It) { UGameplayStatics::ApplyDamage(*It, 99999.f, nullptr, nullptr, nullptr); } }
		if (!bOpen && T2 > 8.f && FParse::Param(FCommandLine::Get(), TEXT("secretopen")))
		{
			bOpen = true;
			for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) It->Crack(999.f);
			UE_LOG(LogTemp, Display, TEXT("Q3 secrets: found %d of %d"), SecretsFound, SecretsTotal);
		}
	}
	// test flag: -shot=N takes a screenshot after N seconds, then quits
	static float ShotAt = -1.f; static bool bShot = false, bQuit = false; static float Age = 0.f; Age += Dt;
	if (ShotAt < 0.f) { ShotAt = 0.f; FParse::Value(FCommandLine::Get(), TEXT("shot="), ShotAt); }
	static FString ShotFile; if (ShotFile.IsEmpty()) { ShotFile = TEXT("F:/source/repos/q3dU_shot.png"); FString F; if (FParse::Value(FCommandLine::Get(), TEXT("shotfile="), F)) ShotFile = F; }
	if (ShotAt > 0.f && !bShot && Age > ShotAt) { bShot = true; FScreenshotRequest::RequestScreenshot(ShotFile, false, false); }
	if (bShot && !bQuit && Age > ShotAt + 2.f) { bQuit = true; UE_LOG(LogTemp, Display, TEXT("Q3 enemies=%d lights ok level=%d"), Alive, LevelIndex + 1); FPlatformMisc::RequestExit(false); }
	if (IsServer() && !bUnity)
	{
		FlowT += Dt;
		if (FlowT > .2f) { FlowT = 0.f; Flood(); }
		MatchTick(Dt);
		if (GameKind != 2 && (Menu == EQ3Menu::None || IsNetGame())) DropTick(Dt);
	}
	if (Menu == EQ3Menu::None || IsNetGame()) UpdateAutomap();
}

// ---- path finding. Two layers (ground floor, upper floor) joined through the stairs.
int32 AQ3GameMode::FindLink(int32 X, int32 Y, bool) const
{
	for (int32 i = 0; i < Lvl.Links.Num(); i++)
	{
		const FQ3Link& L = Lvl.Links[i];
		for (int32 k = 0; k < L.Len; k++) if (L.X + k * L.DX == X && L.Z + k * L.DZ == Y) return i;
	}
	return -1;
}

void AQ3GameMode::Flood()
{
	if (Lvl.Size == 0) return;
	const int32 S = Lvl.Size, SS = S * S;
	TArray<int32> Srcs;                                                    // every living player is a source: monsters head for the nearest one
	for (TActorIterator<AQ3Player> PIt(GetWorld()); PIt; ++PIt)
	{
		if (PIt->bDead) continue;
		const FVector P = PIt->GetActorLocation();
		int32 PX, PY; Q3::WorldToCell(P, PX, PY);
		const bool bUp = Lvl.bStairs && P.Z > Q3::UpZ * .5f;
		int32 Src = -1;
		const int32 Li = Lvl.bStairs ? FindLink(PX, PY, bUp) : -1;
		if (Li >= 0)                                                          // on the stairs: start from the end you are nearer to
		{
			const FQ3Link& L = Lvl.Links[Li];
			Src = bUp ? SS + (L.Z + L.Len * L.DZ) * S + (L.X + L.Len * L.DX) : (L.Z - L.DZ) * S + (L.X - L.DX);
		}
		else if (bUp ? Lvl.UWalkable(PX, PY) : Lvl.Walkable(PX, PY)) Src = (bUp ? SS : 0) + PY * S + PX;
		if (Src >= 0) Srcs.Add(Src);
	}
	if (Srcs.Num() == 0) return;

	Dist.Init(-1, 2 * SS);
	TArray<int32> Q; Q.Reserve(2 * SS);
	for (int32 Sr : Srcs) if (Dist[Sr] < 0) { Dist[Sr] = 0; Q.Add(Sr); }
	static const int32 DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
	auto Cross = [&](int32 Node) -> int32
	{
		for (const FQ3Link& L : Lvl.Links)
		{
			const int32 Foot = (L.Z - L.DZ) * S + (L.X - L.DX), Land = SS + (L.Z + L.Len * L.DZ) * S + (L.X + L.Len * L.DX);
			if (Node == Foot) return Land;
			if (Node == Land) return Foot;
		}
		return -1;
	};
	for (int32 H = 0; H < Q.Num(); H++)
	{
		const int32 C = Q[H], Lay = C / SS, X = (C % SS) % S, Y = (C % SS) / S;
		for (int32 K = 0; K < 4; K++)
		{
			const int32 NX = X + DX[K], NY = Y + DY[K];
			if (!(Lay ? Lvl.UWalkable(NX, NY) : Lvl.Walkable(NX, NY))) continue;
			const int32 N = Lay * SS + NY * S + NX;
			if (Dist[N] >= 0) continue;
			Dist[N] = Dist[C] + 1; Q.Add(N);
		}
		const int32 Cr = Cross(C);
		if (Cr >= 0 && Dist[Cr] < 0) { Dist[Cr] = Dist[C] + 4; Q.Add(Cr); }       // (the climb counts a few cells; an approximation is fine)
	}
}

FVector AQ3GameMode::FlowDir(const FVector& From) const
{
	const int32 S = Lvl.Size, SS = S * S;
	if (Dist.Num() != 2 * SS) return FVector::ZeroVector;
	int32 X, Y; Q3::WorldToCell(From, X, Y);
	const bool bUp = Lvl.bStairs && From.Z > Q3::UpZ * .5f;
	const int32 Li = Lvl.bStairs ? FindLink(X, Y, bUp) : -1;
	if (Li >= 0)                                                          // on a staircase: walk to whichever end is nearer the player
	{
		const FQ3Link& L = Lvl.Links[Li];
		const int32 Foot = (L.Z - L.DZ) * S + (L.X - L.DX), Land = SS + (L.Z + L.Len * L.DZ) * S + (L.X + L.Len * L.DX);
		const int32 DF = Dist[Foot], DL = Dist[Land];
		const bool bToLand = DL >= 0 && (DF < 0 || DL < DF);
		if (DF < 0 && DL < 0) return FVector::ZeroVector;
		const int32 T = bToLand ? Land : Foot;
		return (Q3::CellCentre((T % SS) % S, (T % SS) / S) - From).GetSafeNormal2D();
	}
	if (!(bUp ? Lvl.UWalkable(X, Y) : Lvl.Walkable(X, Y))) return FVector::ZeroVector;
	const int32 Here = (bUp ? SS : 0) + Y * S + X;
	if (Dist[Here] < 0) return FVector::ZeroVector;
	int32 Best = Dist[Here], BX = X, BY = Y;
	for (int32 dy = -1; dy <= 1; dy++)
		for (int32 dx = -1; dx <= 1; dx++)
		{
			if (!dx && !dy) continue;
			const int32 NX = X + dx, NY = Y + dy;
			if (!(bUp ? Lvl.UWalkable(NX, NY) : Lvl.Walkable(NX, NY))) continue;
			const int32 D = Dist[(bUp ? SS : 0) + NY * S + NX];
			if (D < 0) continue;
			if (dx && dy && !(bUp ? (Lvl.UWalkable(X + dx, Y) && Lvl.UWalkable(X, Y + dy)) : (Lvl.Walkable(X + dx, Y) && Lvl.Walkable(X, Y + dy)))) continue;     // no cutting corners
			if (D < Best) { Best = D; BX = NX; BY = NY; }
		}
	for (const FQ3Link& L : Lvl.Links)                                    // the foot or the landing of a staircase: the other floor may be the way
	{
		const int32 Foot = (L.Z - L.DZ) * S + (L.X - L.DX), Land = SS + (L.Z + L.Len * L.DZ) * S + (L.X + L.Len * L.DX);
		const int32 Other = Here == Foot ? Land : (Here == Land ? Foot : -1);
		if (Other >= 0 && Dist[Other] >= 0 && Dist[Other] + 3 < Best) { return (Q3::CellCentre((Other % SS) % S, (Other % SS) / S) - From).GetSafeNormal2D(); }
	}
	if (BX == X && BY == Y) return FVector::ZeroVector;
	return (Q3::CellCentre(BX, BY) - From).GetSafeNormal2D();
}

// ------------------------------------------------------------------ braziers: a bowl on a stand with flickering flames and a warm light
void AQ3LevelActor::AddBrazier(const FVector& At)
{
	auto P = [&](int32 Kind, float DX, float DZ, float SX, float SY, float SZ, const FLinearColor& C) { return Q3::Prim(this, RootComponent, Kind, (At.Y + 0) / 100.f + DX, (At.Z + DZ) / 100.f, At.X / 100.f, SX, SY, SZ, C); };
	P(2, 0, 45.f, .12f, .45f, .12f, FLinearColor(.1f, .1f, .12f));                 // stand
	P(2, 0, 95.f, .55f, .1f, .55f, FLinearColor(.14f, .14f, .16f));                // bowl
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;       // real flames: soft puffs, a core, embers and smoke (see Q3Fire.cpp)
	if (AQ3Fire* Fire = GetWorld()->SpawnActor<AQ3Fire>(At + FVector(0, 0, 100.f), FRotator::ZeroRotator, SP)) { Fire->Init(1.2f); Fire->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform); }
}

void AQ3LevelActor::Tick(float Dt)
{
	Super::Tick(Dt);
}

// ------------------------------------------------------------------ health, ammo and armor boxes that turn up while you play
void AQ3GameMode::DropTick(float Dt)
{
	NextDrop -= Dt;
	if (NextDrop > 0.f || OpenCells.Num() == 0) return;
	const float DM = Difficulty == 0 ? .8f : Difficulty == 2 ? 1.3f : Difficulty == 3 ? 1.7f : 1.f;
	NextDrop = FMath::FRandRange(6.f, 12.f) * DM;
	Drops.RemoveAll([](const TWeakObjectPtr<AQ3Pickup>& P) { return !P.IsValid(); });
	if (Drops.Num() >= 10) return;
	bool bLow = false;
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead && It->Health < 60.f) bLow = true;
	const float Roll = FMath::FRand(), HealthShare = bLow ? .45f : .28f;
	TCHAR Code = Roll < HealthShare ? TEXT('H') : Roll < HealthShare + .34f ? (TCHAR)(TEXT('a') + FMath::Min(FMath::RandRange(0, 5), FMath::RandRange(0, 5))) : TEXT('A');
	for (int32 Try = 0; Try < 25; Try++)
	{
		const FVector C = OpenCells[FMath::RandRange(0, OpenCells.Num() - 1)];
		bool bOk = true;
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead && FVector::DistSquared(It->GetActorLocation(), C) < 600.f * 600.f) { bOk = false; break; }
		if (!bOk) continue;
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(C, FRotator::ZeroRotator, SP)) { P->Init(Code); P->SetLifeSpan(60.f); Drops.Add(P); }
		return;
	}
}

// ------------------------------------------------------------------ automap
void AQ3GameMode::UpdateAutomap()
{
	APawn* Pl = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pl || Lvl.Size == 0) return;
	const int32 S = Lvl.Size; const FVector P = Pl->GetActorLocation();
	const int32 F = (Lvl.bStairs && P.Z > Q3::UpZ * .5f) ? 1 : 0;
	if (Seen[F].Num() != S * S) return;
	int32 CX, CY; Q3::WorldToCell(P, CX, CY);
	for (int32 dy = -5; dy <= 5; dy++) for (int32 dx = -5; dx <= 5; dx++)
	{
		const int32 X = CX + dx, Y = CY + dy;
		if (X < 0 || Y < 0 || X >= S || Y >= S || dx * dx + dy * dy > 27) continue;
		Seen[F][Y * S + X] = true;
	}
}

// ------------------------------------------------------------------ save and load
static const TCHAR* GSlot = TEXT("Quaker3D");
bool AQ3GameMode::HasSave() const { return UGameplayStatics::DoesSaveGameExist(GSlot, 0); }

void AQ3GameMode::SaveGame()
{
	if (IsNetGame()) return;
	AQ3Player* Pl = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Pl || Pl->bDead || GameKind != 0 || bTeam) { SaveMsg = TEXT("You can't save right now"); SaveMsgUntil = FPlatformTime::Seconds() + 2.5; return; }
	UQ3SaveGame* D = Cast<UQ3SaveGame>(UGameplayStatics::CreateSaveGameObject(UQ3SaveGame::StaticClass()));
	D->Level = LevelIndex; D->Difficulty = Difficulty; D->Cur = Pl->Cur; D->Kills = Kills; D->ArmorTier = Pl->ArmorTier;
	D->LevelName = Q3Levels::Names[LevelIndex]; D->Stamp = FDateTime::Now().ToString(TEXT("%d %b %Y, %H:%M"));
	D->Pos = Pl->GetActorLocation(); const FRotator R = Pl->GetControlRotation(); D->Yaw = R.Yaw; D->Pitch = R.Pitch;
	D->Health = Pl->Health; D->MaxHealth = Pl->MaxHealth; D->Armor = Pl->Armor;
	for (int32 i = 0; i < 10; i++) { D->Has.Add(Pl->bHas[i] != 0); D->Ammo.Add(Pl->Ammo[i]); }
	for (const TWeakObjectPtr<AQ3Enemy>& E : LevelEnemies) { FQ3EnemySave S; if (E.IsValid()) { S.bDead = E->bDead; S.Health = E->Health; S.Pos = E->GetActorLocation(); } else S.bDead = true; D->Enemies.Add(S); }
	for (const TWeakObjectPtr<AQ3Pickup>& P : LevelPickups) D->PickupTaken.Add(!P.IsValid());
	D->Seen0 = Seen[0]; D->Seen1 = Seen[1];
	D->bHasKey = Pl->bHasKey; D->SecretsFound = SecretsFound; D->LevelClock = LevelClock;
	for (const FIntPoint& C : Lvl.SecretWalls)                                  // a wall that is no longer there has been broken open
	{
		bool bThere = false; for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) if (FVector::Dist2D(It->GetActorLocation(), Q3::CellCentre(C.X, C.Y)) < Q3::Cell * .5f) bThere = true;
		if (!bThere) D->OpenedSecrets.Add(C);
	}
	for (const FIntPoint& C : Lvl.DoorCells)
		for (TActorIterator<AQ3LockedDoor> It(GetWorld()); It; ++It) if (It->bOpen && FVector::Dist2D(It->GetActorLocation(), Q3::CellCentre(C.X, C.Y)) < Q3::Cell * .5f) D->OpenedDoors.Add(C);
	const bool bOk = UGameplayStatics::SaveGameToSlot(D, GSlot, 0);
	SaveMsg = bOk ? FString::Printf(TEXT("Game saved  -  %s"), *D->LevelName) : TEXT("Could not save the game");
	SaveMsgUntil = FPlatformTime::Seconds() + 2.5;
}

bool AQ3GameMode::LoadGame()
{
	if (IsNetGame()) return false;
	UQ3SaveGame* D = HasSave() ? Cast<UQ3SaveGame>(UGameplayStatics::LoadGameFromSlot(GSlot, 0)) : nullptr;
	if (!D || D->Level < 0 || D->Level >= Q3Levels::Count) { SaveMsg = TEXT("No saved game found"); SaveMsgUntil = FPlatformTime::Seconds() + 2.5; return false; }
	Difficulty = FMath::Clamp(D->Difficulty, 0, 3);
	LoadLevel(D->Level, true);
	AQ3Player* Pl = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Pl)
	{
		Pl->MaxHealth = D->MaxHealth; Pl->Health = D->Health; Pl->Armor = D->Armor; Pl->ArmorTier = D->ArmorTier; Pl->Cur = FMath::Clamp(D->Cur, 0, 9);
		for (int32 i = 0; i < 10 && i < D->Has.Num() && i < D->Ammo.Num(); i++) { Pl->bHas[i] = D->Has[i]; Pl->Ammo[i] = D->Ammo[i]; }
		Pl->bHasKey = D->bHasKey;
		Pl->TeleportTo(D->Pos, FRotator::ZeroRotator);
		Pl->ClientRespawned(FRotator(D->Pitch, D->Yaw, 0.f));
	}
	for (int32 i = 0; i < LevelEnemies.Num() && i < D->Enemies.Num(); i++)
	{
		AQ3Enemy* E = LevelEnemies[i].Get(); if (!E) continue;
		if (D->Enemies[i].bDead) { E->Destroy(); Alive = FMath::Max(0, Alive - 1); }
		else { E->Health = D->Enemies[i].Health; E->SetActorLocation(D->Enemies[i].Pos); }
	}
	for (int32 i = 0; i < LevelPickups.Num() && i < D->PickupTaken.Num(); i++) if (D->PickupTaken[i] && LevelPickups[i].IsValid()) LevelPickups[i]->Destroy();
	for (const FIntPoint& C : D->OpenedSecrets)
		for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) if (FVector::Dist2D(It->GetActorLocation(), Q3::CellCentre(C.X, C.Y)) < Q3::Cell * .5f) It->Destroy();
	for (const FIntPoint& C : D->OpenedDoors)
		for (TActorIterator<AQ3LockedDoor> It(GetWorld()); It; ++It) if (FVector::Dist2D(It->GetActorLocation(), Q3::CellCentre(C.X, C.Y)) < Q3::Cell * .5f) { It->bOpen = true; It->OnRep_Open(); }
	SecretsFound = D->SecretsFound; LevelClock = D->LevelClock;
	if (D->Seen0.Num() == Seen[0].Num()) Seen[0] = D->Seen0;
	if (D->Seen1.Num() == Seen[1].Num()) Seen[1] = D->Seen1;
	Kills = D->Kills;
	SaveMsg = TEXT("Game loaded"); SaveMsgUntil = FPlatformTime::Seconds() + 2.5;
	return true;
}

// ------------------------------------------------------------------ LAN games: a host answers a broadcast, a searcher collects the answers
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "IPAddress.h"
static const int32 GLanPort = 7778;

void AQ3GameMode::EndPlay(const EEndPlayReason::Type Why)
{
	OnlineRemove();
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (SS) { if (LanSock) { SS->DestroySocket(LanSock); LanSock = nullptr; } if (LanListen) { SS->DestroySocket(LanListen); LanListen = nullptr; } }
	if (ULink.IsValid()) ULink->Close(true);
	Super::EndPlay(Why);
}

void AQ3GameMode::LanSearch()
{
	ServerPage = 0; OnlineSearch();
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS) return;
	if (LanSock) { SS->DestroySocket(LanSock); LanSock = nullptr; }
	LanGames.Reset();
	LanSock = SS->CreateSocket(NAME_DGram, TEXT("q3lansearch"), false);
	if (!LanSock) return;
	LanSock->SetNonBlocking(true); LanSock->SetBroadcast(true);
	TSharedRef<FInternetAddr> Any = SS->CreateInternetAddr(); Any->SetAnyAddress(); Any->SetPort(0);
	LanSock->Bind(*Any);
	const FTCHARToUTF8 Msg(TEXT("Q3?")); int32 Sent = 0;
	for (int32 k = 0; k < 1; k++)                                                                  // the LAN broadcast address, and this machine (so a game hosted here shows up too)
	{
		TSharedRef<FInternetAddr> To = SS->CreateInternetAddr();
		bool bOk = false; To->SetIp(k == 0 ? TEXT("255.255.255.255") : TEXT("127.0.0.1"), bOk); To->SetPort(GLanPort);
		if (bOk) LanSock->SendTo((const uint8*)Msg.Get(), Msg.Length(), Sent, *To);
	}
	LanSearchUntil = FPlatformTime::Seconds() + 3.0;
}

void AQ3GameMode::LanTick()
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS) return;
	// hosting a public game: check in with the online list (-public is for dedicated servers, the menu switch for everyone else)
	if (GetNetMode() == NM_ListenServer && HasAuthority() && (bPublic || FParse::Param(FCommandLine::Get(), TEXT("public"))) && FPlatformTime::Seconds() >= NextAnnounce)
	{ NextAnnounce = FPlatformTime::Seconds() + 30.0; OnlineAnnounce(); }
	// hosting: answer
	if (GetNetMode() == NM_ListenServer && HasAuthority())
	{
		if (!LanListen)
		{
			LanListen = SS->CreateSocket(NAME_DGram, TEXT("q3lanhost"), false);
			if (LanListen)
			{
				LanListen->SetNonBlocking(true); LanListen->SetReuseAddr(true); LanListen->SetBroadcast(true);
				TSharedRef<FInternetAddr> A = SS->CreateInternetAddr(); A->SetAnyAddress(); A->SetPort(GLanPort);
				if (!LanListen->Bind(*A)) { SS->DestroySocket(LanListen); LanListen = nullptr; static bool bTold = false; if (!bTold) { bTold = true; UE_LOG(LogTemp, Warning, TEXT("Q3 LAN: could not open the discovery port")); } }
				else UE_LOG(LogTemp, Display, TEXT("Q3 LAN: hosting, answering searches"));
			}
		}
		uint32 Size = 0;
		while (LanListen && LanListen->HasPendingData(Size))
		{
			uint8 Buf[128]; int32 Read = 0; TSharedRef<FInternetAddr> From = SS->CreateInternetAddr();
			if (!LanListen->RecvFrom(Buf, sizeof(Buf) - 1, Read, *From) || Read <= 0) break;
			Buf[Read] = 0;
			if (FString(UTF8_TO_TCHAR((const char*)Buf)) != TEXT("Q3?")) continue;
			int32 N = 0; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) N++;
			const FTCHARToUTF8 Rep(*FString::Printf(TEXT("Q3!|Quaker3D game|%d|%d|%d"), GameKind, N, 7777)); int32 Sent = 0;
			LanListen->SendTo((const uint8*)Rep.Get(), Rep.Length(), Sent, *From);
		}
	}
	// searching: collect
	if (LanSock)
	{
		uint32 Size = 0;
		while (LanSock->HasPendingData(Size))
		{
			uint8 Buf[160]; int32 Read = 0; TSharedRef<FInternetAddr> From = SS->CreateInternetAddr();
			if (!LanSock->RecvFrom(Buf, sizeof(Buf) - 1, Read, *From) || Read <= 0) break;
			Buf[Read] = 0;
			TArray<FString> P; FString(UTF8_TO_TCHAR((const char*)Buf)).ParseIntoArray(P, TEXT("|"));
			if (P.Num() < 5 || P[0] != TEXT("Q3!")) continue;
			FLanGame G; From->SetPort(FCString::Atoi(*P[4])); G.Address = From->ToString(true); G.Name = P[1]; G.Kind = FCString::Atoi(*P[2]); G.Players = FCString::Atoi(*P[3]);
			bool bHave = false; for (const FLanGame& E : LanGames) if (E.Address == G.Address) bHave = true;
			if (!bHave) LanGames.Add(G);
		}
		if (FPlatformTime::Seconds() > LanSearchUntil) { SS->DestroySocket(LanSock); LanSock = nullptr; }
	}
}

void AQ3GameMode::NextLevel()
{
	const bool bFinished = GameKind == 0 && LevelIndex == Q3Levels::Count - 1;
	const bool bHarder = bFinished && Difficulty < 3;
	if (bHarder) { Difficulty++; SaveSettings(); }
	LoadLevel((LevelIndex + 1) % Q3Levels::Count, false, GameKind);
	if (bHarder) Say(FString::Printf(TEXT("ALL %d LEVELS CLEARED  -  now on %s"), Q3Levels::Count, Q3Levels::DifficultyName(Difficulty)));
	else if (bFinished) Say(FString::Printf(TEXT("ALL %d LEVELS CLEARED ON REALLY HARD"), Q3Levels::Count));
}

void AQ3GameMode::SecretFound()
{
	++SecretsFound;
	Say(FString::Printf(TEXT("SECRET FOUND  (%d / %d)"), SecretsFound, SecretsTotal));
	Q3Sfx::Play2D(GetWorld(), Q3Sfx::PickArmor, 1.f);
}

void AQ3GameMode::Say(const FString& S)
{
	if (IsNetGame()) Announce(S); else { SaveMsg = S; SaveMsgUntil = FPlatformTime::Seconds() + 3.5; }
}
