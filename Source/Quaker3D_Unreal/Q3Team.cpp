#include "Q3Team.h"
#include "Q3UnityLink.h"
#include "Q3Grenade.h"
#include "Q3Trees.h"
#include "Q3Common.h"
#include "Q3Human.h"
#include "Q3Look.h"
#include "Q3GameMode.h"
#include "Q3Player.h"
#include "Q3Enemy.h"
#include "Q3Pickup.h"
#include "Q3Rocket.h"
#include "Q3Sfx.h"
#include "Q3Fx.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#define QUAKER_SUN_BIAS -0.95f
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Q3Mirror.h"

// ------------------------------------------------------------------ the nine classes
const FQ3Class& Q3Team::Class(int32 I)
{
	static const FQ3Class C[NumClasses] =
	{
		{ TEXT("Runner"),      85,  1.35f, { 0, 1 },    { 200, 40 },       -1, TEXT("Fastest class, double jump. Fast flag carrier."),           FLinearColor(1.f, .9f, .2f) },
		{ TEXT("Trooper"),     125, .95f,  { 0, 1, 3 }, { 150, 30, 24 },    1, TEXT("All-rounder with rockets and armor."),                      FLinearColor(.35f, .6f, .3f) },
		{ TEXT("Burner"),      110, 1.05f, { 0, 6 },    { 150, 450 },      -1, TEXT("Flamethrower. Deadly up close."),                           FLinearColor(1.f, .45f, .1f) },
		{ TEXT("Bomber"),      110, 1.0f,  { 0, 3 },    { 150, 45 },       -1, TEXT("Rockets with a bigger, stronger blast."),                   FLinearColor(.7f, .1f, .1f) },
		{ TEXT("Tank"),        220, .7f,   { 0, 1, 8 }, { 100, 30, 450 },   2, TEXT("Slow and tough, with a minigun."),                          FLinearColor(.45f, .47f, .5f) },
		{ TEXT("Builder"),     120, 1.0f,  { 0, 1, 7 }, { 150, 40, 1 },     0, TEXT("Chainsaw. Refills ammo of nearby teammates."),              FLinearColor(.9f, .7f, .15f) },
		{ TEXT("Healer"),      110, 1.05f, { 0, 4 },    { 200, 300 },      -1, TEXT("Heals nearby teammates. Plasma rifle."),                    FLinearColor(.95f, .95f, .95f) },
		{ TEXT("Marksman"),    80,  1.0f,  { 0, 5 },    { 200, 30 },       -1, TEXT("Railgun. Hold right mouse to zoom."),                       FLinearColor(.4f, .45f, .2f) },
		{ TEXT("Infiltrator"), 90,  1.15f, { 0, 2 },    { 150, 300 },      -1, TEXT("Press left Ctrl to turn invisible to the enemy (toggle)."), FLinearColor(.4f, .2f, .6f) },
	};
	return C[FMath::Clamp(I, 0, NumClasses - 1)];
}

int32 Q3Team::TeamOf(const AActor* A)
{
	if (const AQ3Player* P = Cast<AQ3Player>(A)) return P->Team;
	if (const AQ3Bot* B = Cast<AQ3Bot>(A)) return B->Team;
	return -1;
}
bool Q3Team::IsAttacker(int32 C) { return C == 0 || C == 2 || C == 3 || C == 8; }
bool Q3Team::IsSupport(int32 C) { return C == 5 || C == 6; }

bool Q3Combat::CanHurt(AActor* Shooter, AActor* Victim)
{
	if (!Shooter || !Victim || Shooter == Victim) return Shooter == Victim;
	const int32 A = Q3Team::TeamOf(Shooter), B = Q3Team::TeamOf(Victim);
	if (A < 0 || B < 0) return true;
	AQ3GameMode* GM = AQ3GameMode::Get(Shooter->GetWorld());
	if (!GM) return true;
	if (!GM->bTeam) return !(GM->GameKind == 0 && Cast<AQ3Player>(Shooter) && Cast<AQ3Player>(Victim));      // co-op: friends do not hurt each other; deathmatch: everybody does
	return A != B || GM->bFriendlyFire;
}

void Q3Combat::Splash(UWorld* W, const FVector& At, int32 WI, AActor* Shooter, AActor* Skip, float RadiusMul, float DmgMul)
{
	const FQ3Weapon& Wp = Q3Weapons::Get(WI);
	const float R = Wp.Splash * 100.f * RadiusMul;
	AController* Ctl = Shooter ? Cast<APawn>(Shooter) ? Cast<APawn>(Shooter)->GetController() : nullptr : nullptr;
	auto Hit = [&](AActor* V, const FVector& P)
	{
		if (!V || V == Skip || !CanHurt(Shooter, V)) return;
		const float D = FVector::Dist(P, At);
		if (D < R) UGameplayStatics::ApplyDamage(V, Wp.SplashDmg * DmgMul * (1.f - D / R), Ctl, Shooter, nullptr);
	};
	for (TActorIterator<AQ3Enemy> It(W); It; ++It) if (!It->bDead) Hit(*It, It->GetActorLocation());
	for (TActorIterator<AQ3Bot> It(W); It; ++It) if (!It->bDead) Hit(*It, It->GetActorLocation());
	for (TActorIterator<AQ3Player> It(W); It; ++It) if (!It->bDead) Hit(*It, It->GetActorLocation());
}

// ------------------------------------------------------------------ the flag
AQ3Flag::AQ3Flag()
{
	PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	bReplicates = true; SetReplicateMovement(true); bAlwaysRelevant = true;
}
void AQ3Flag::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AQ3Flag, FlagTeam); }
void AQ3Flag::OnRep_Team() { Init(FlagTeam); }

void AQ3Flag::Init(int32 Team)
{
	if (bBuilt) return;
	bBuilt = true; FlagTeam = Team;
	const FLinearColor Col = Q3Team::Color(Team);
	Q3::Prim(this, RootComponent, 2, 0, .03f, 0, 1.7f, .006f, 1.7f, Q3::Glow(Col * .7f));
	Q3::Prim(this, RootComponent, 2, 0, 1.3f, 0, .09f, 1.3f * .5f, .09f, FLinearColor(.75f, .75f, .8f));
	Q3::Prim(this, RootComponent, 0, .5f, 2.15f, 0, 1.f, .75f, .05f, Col * 1.1f);      // a flat team colour: the glow made it burn out to white
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent); L->RegisterComponent(); L->SetRelativeLocation(FVector(0, 0, 200.f));
	L->SetIntensity(2500.f); L->SetAttenuationRadius(900.f); L->SetLightColor(Col); L->SetCastShadows(false);
	Target = GetActorLocation();
}

void AQ3Flag::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority()) return;                                                                  // the server moves it, everybody else receives the position
	SetActorLocation(FMath::VInterpTo(GetActorLocation(), Target, Dt, 14.f));
	AddActorLocalRotation(FRotator(0, 60.f * Dt, 0));
}

// ------------------------------------------------------------------ bots
AQ3Bot::AQ3Bot()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 650.f; M->JumpZVelocity = 620.f; M->GravityScale = 1.4f; M->bOrientRotationToMovement = false;
	M->BrakingDecelerationWalking = 2600.f; M->GroundFriction = 9.f;
	M->bRunPhysicsWithNoController = true;                                                          // bots have no controller: without this the movement component never runs and they stand still
	AutoPossessAI = EAutoPossessAI::Disabled;
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(30.f); SetNetCullDistanceSquared(4.0e10f);
}

void AQ3Bot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3Bot, Team); DOREPLIFETIME(AQ3Bot, Cls); DOREPLIFETIME(AQ3Bot, LookSeed); DOREPLIFETIME(AQ3Bot, bAimUp); DOREPLIFETIME(AQ3Bot, bDuck); DOREPLIFETIME(AQ3Bot, bDead); DOREPLIFETIME(AQ3Bot, bHasFlag); DOREPLIFETIME(AQ3Bot, bCloak);
}

void AQ3Bot::OnRep_Look() { if (!Model) BuildModel(); }
void AQ3Bot::OnRep_Dead()
{
	if (!Model) return;
	if (bDead) { Model->SetRelativeRotation(FRotator(0, 0, 90.f)); Model->SetRelativeLocation(FVector(0, 0, -60.f)); }
	else { Model->SetRelativeRotation(FRotator::ZeroRotator); Model->SetRelativeLocation(FVector::ZeroVector); }
}

void AQ3Bot::BuildModel()
{
	const FLinearColor TC = Q3Team::Color(Team), CC = Q3Team::Class(Cls).Color;
	Model = Q3::Pivot(this, GetCapsuleComponent(), 0, 0, 0);
	const FQ3Look Lk = PupLook.IsEmpty() ? FQ3Look::Random(LookSeed) : FQ3Look::Parse(PupLook);
	const Q3Human::FHuman H = Q3Human::Build(this, Model, TC, CC, Cls, Lk, Cls == 1 || Cls == 4 || Cls == 5, &Parts);
	Q3Human::UseSoldier(this, Model, H, Lk, TC, &Parts);
	LegL = H.LegL; LegR = H.LegR; ArmL = H.ArmL; ArmR = H.ArmR; GunMesh = H.Gun; ForeL = H.ForeL; ForeR = H.ForeR; Rifle = H.Rifle; GripL = H.GripL; GripR = H.GripR;
}

void AQ3Bot::Setup(int32 InTeam, int32 InCls)
{
	Team = InTeam; Cls = InCls; if (!LookSeed) LookSeed = FMath::RandRange(1, 1000000);
	if (!Model) BuildModel();
	Respawn();
}

void AQ3Bot::SetupPuppet(int32 InTeam, int32 InCls, const FString& Look)
{
	bPuppet = true; Team = InTeam; Cls = InCls; PupLook = Look; PupTarget = GetActorLocation(); SetReplicates(false);
	GetCharacterMovement()->SetMovementMode(MOVE_None); GetCharacterMovement()->bRunPhysicsWithNoController = false;
	if (!Model) BuildModel();
}

FString AQ3Bot::Label() const { return FString::Printf(TEXT("Bot %s"), Q3Team::Class(Cls).Name); }

void AQ3Bot::Respawn(bool bAfterDeath)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const FQ3Class& C = Q3Team::Class(Cls);
	bHaveGround = false; bDead = false; Health = (float)C.Hp; Armor = C.ArmorTier >= 0 ? (float)Q3Armors::Get(C.ArmorTier).Points : 0.f; ArmorTier = C.ArmorTier;
	CloakE = 6.f; bCloak = false; bHasFlag = false; NextShot = 0.f; ++Seq; Target.Reset(); bHasSpot = false;
	for (int32 i = 0; i < 10; i++) { bHas[i] = false; Ammo[i] = 0; }
	for (int32 i = 0; i < C.Guns.Num(); i++) { bHas[C.Guns[i]] = true; Ammo[C.Guns[i]] = C.Ammo[i]; }
	if (Model) { Model->SetRelativeRotation(FRotator::ZeroRotator); Model->SetRelativeLocation(FVector::ZeroVector); }
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (GM) { const FVector At = bAfterDeath ? GM->FieldSpawn(this) : GM->TeamSpawn(Team, this); if (bAfterDeath && FParse::Param(FCommandLine::Get(), TEXT("botlog"))) UE_LOG(LogTemp, Display, TEXT("Q3 RESPAWN team=%d at %.0f,%.0f flags %.0f,%.0f / %.0f,%.0f"), Team, At.X, At.Y, GM->FlagHome[0].X, GM->FlagHome[0].Y, GM->FlagHome[1].X, GM->FlagHome[1].Y); TeleportTo(At, FRotator(0, Team == 0 ? 0.f : 180.f, 0)); }
	LastPos = GetActorLocation();
}

float AQ3Bot::TakeDamage(float D, const FDamageEvent& Ev, AController* By, AActor* Causer)
{
	if (bPuppet || bDead || D <= 0.f) return 0.f;
	if (Causer && Causer != this && !Q3Combat::CanHurt(Causer, this)) return 0.f;
	const float Soak = ArmorTier >= 0 ? FMath::Min(Armor, D * Q3Armors::Get(ArmorTier).Absorb) : 0.f;
	Armor -= Soak; if (Armor <= .5f) { Armor = 0.f; ArmorTier = -1; }
	Health -= D - Soak;
	Q3Fx::Blood(GetWorld(), GetActorLocation(), FVector::UpVector, 4, 260.f);
	if (Health <= 0.f) Die(Causer);
	return D;
}

void AQ3Bot::Die(AActor* By)
{
	bDead = true; ++Deaths;
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (AQ3Bot* B = Cast<AQ3Bot>(By)) { if (B != this) B->Kills++; } else if (AQ3Player* P = Cast<AQ3Player>(By)) P->Kills++;
	if (GM && bHasFlag) GM->DropFlagOf(this);
	bHasFlag = false; bCloak = false; SetActorHiddenInGame(false);
	Q3Sfx::Play(GetWorld(), Q3Sfx::Death, GetActorLocation(), .8f);
	Q3Fx::Gibs(GetWorld(), GetActorLocation(), FLinearColor(.5f, .02f, .02f), .5f);
	if (Model) { Model->SetRelativeRotation(FRotator(0, 0, 90.f)); Model->SetRelativeLocation(FVector(0, 0, -60.f)); }
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	RespawnAt = GetWorld()->GetTimeSeconds() + 4.f;
}

int32 AQ3Bot::PickGun(float D) const
{
	static const float GMin[10] = { 0, 0, 0, 350, 0, 800, 0, 0, 0, 0 }, GMax[10] = { 3500, 1300, 4000, 2800, 4000, 7000, 900, 340, 4000, 1300 };
	static const int32 Near[10] = { 7, 6, 1, 9, 8, 4, 2, 3, 5, 0 }, Mid[10] = { 8, 4, 2, 3, 1, 9, 6, 7, 0, 5 }, Far[10] = { 5, 3, 8, 4, 2, 0, 1, 9, 6, 7 };
	const int32* Order = D < 500.f ? Near : D < 1800.f ? Mid : Far;
	for (int32 i = 0; i < 10; i++) { const int32 G = Order[i]; if (bHas[G] && D >= GMin[G] && D <= GMax[G] && (G == 7 || Ammo[G] > 0)) return G; }
	const FQ3Class& C = Q3Team::Class(Cls); return C.Guns.Last();
}

void AQ3Bot::FireAt(const FVector& To, int32 W, float D)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const FQ3Weapon& Wp = Q3Weapons::Get(W);
	const FVector Eye = GetActorLocation() + FVector(0, 0, 60.f);
	const FVector Base = (To - Eye).GetSafeNormal();
	const FVector Muzzle = Eye + Base * 70.f;
	Q3Sfx::Play(GetWorld(), Q3Sfx::ForWeapon(W), Eye, .7f);
	const float DmgScale = .7f;
	auto Dmg = [&]() { return (float)FMath::RandRange(Wp.DmgMin, Wp.DmgMax) * DmgScale; };
	if (Wp.Kind == 1)
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Dir = FMath::VRandCone(Base, FMath::DegreesToRadians(2.f + D / 700.f));
		if (AQ3Rocket* R = GetWorld()->SpawnActor<AQ3Rocket>(Muzzle, Dir.Rotation(), SP)) { R->Shooter = this; R->Vel = Dir * 7500.f; R->Weapon = W; R->RadMul = Cls == 3 ? 1.35f : 1.f; R->DmgMul = (Cls == 3 ? 1.3f : 1.f) * DmgScale; }
		if (W != 7 && Ammo[W] > 0) Ammo[W]--;
		return;
	}
	if (W != 7) Ammo[W] = FMath::Max(0, Ammo[W] - 1);
	if (Wp.Kind == 3 || Wp.Kind == 4)                                                                  // flame and chainsaw: hurt everything in front, close up
	{
		const float Range = Wp.Splash * 100.f;
		TArray<AActor*> Vs; for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (*It != this && !It->bDead) Vs.Add(*It);
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead) Vs.Add(*It);
		for (AActor* V : Vs)
		{
			const FVector O = V->GetActorLocation() - Eye; const float Dd = O.Size();
			if (Dd > Range || Dd < 1.f || FVector::DotProduct(Base, O / Dd) < (Wp.Kind == 4 ? .8f : .88f) || !Q3Combat::CanHurt(this, V)) continue;
			UGameplayStatics::ApplyDamage(V, Dmg(), nullptr, this, nullptr);
		}
		if (Wp.Kind == 3) Q3Fx::Tracer(GetWorld(), Eye + Base * 70.f, Eye + Base * FMath::FRandRange(450.f, Range * .9f), Wp.Color, false, W);
		else Q3Fx::Tracer(GetWorld(), Eye + Base * 70.f, Eye + Base * 125.f, Wp.Color, false, W);
		return;
	}
	const bool bPierce = Wp.Kind == 2; const int32 Pellets = Wp.Pellets;
	const float Range = Wp.Kind == 5 ? 1800.f : Wp.Kind == 2 ? 30000.f : 6000.f;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3BotShot), true, this);
	for (int32 k = 0; k < Pellets; k++)
	{
		const float Spread = FMath::DegreesToRadians(Wp.Spread + 1.6f + D / 700.f);
		const FVector Dir = FMath::VRandCone(Base, Spread);
		FHitResult H; FVector End = Eye + Dir * Range;
		if (GetWorld()->LineTraceSingleByChannel(H, Eye, End, ECC_WorldStatic, P)) End = H.ImpactPoint;
		const float Reach = FVector::Dist(Eye, End);
		auto Try = [&](AActor* V)
		{
			if (!V || V == this || !Q3Combat::CanHurt(this, V)) return;
			const FVector C = V->GetActorLocation(); const float T = FVector::DotProduct(C - Eye, Dir);
			if (T < 0.f || T > Reach + 40.f) return;
			if (FVector::Dist(C, Eye + Dir * T) < 52.f) UGameplayStatics::ApplyDamage(V, Dmg(), nullptr, this, nullptr);
		};
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (!It->bDead) Try(*It);
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead) Try(*It);
		(void)bPierce;
		Q3Fx::Tracer(GetWorld(), Muzzle, End, Wp.Color, bPierce, W);
	}
}

// Lob a grenade at the spot where the enemy it just lost sight of is probably still crouching.
void AQ3Bot::ThrowGrenade(float T)
{
	FVector Aim = SeenPos;
	if (AActor* Foe = SeenActor.Get())
	{
		if (AQ3Bot* Fb = Cast<AQ3Bot>(Foe)) { if (Fb->bDead) return; } else if (AQ3Player* Fp = Cast<AQ3Player>(Foe)) { if (Fp->bDead) return; }
		if (FVector::Dist2D(Foe->GetActorLocation(), SeenPos) < 400.f) Aim = Foe->GetActorLocation();           // still close to where it was seen: the bot hears it
	}
	Aim += FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f);
	const FVector Me = GetActorLocation(), From = Me + FVector(0, 0, 70.f), To = FVector(Aim.X, Aim.Y, Aim.Z - 80.f);
	const float D = FVector::Dist(From, To); if (D < 600.f || D > 2400.f) return;
	const float Ap = AQ3Grenade::Apex(D); FCollisionQueryParams P(SCENE_QUERY_STAT(Q3GrenadeArc), false, this);
	for (int32 i = 1; i < 14; i++)                                                                       // is the way up and over clear?
	{
		const float S = i / 14.f; const FVector Pt = FMath::Lerp(From, To, S) + FVector(0, 0, 4.f * Ap * S * (1.f - S));
		if (GetWorld()->OverlapBlockingTestByChannel(Pt, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(25.f), P)) { NextGren = T + 1.5f; return; }
	}
	NextGren = T + 7.f + FMath::FRand() * 5.f;
	FRotator R = GetActorRotation(); R.Yaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y - Me.Y, To.X - Me.X)); SetActorRotation(R);
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AQ3Grenade* G = GetWorld()->SpawnActor<AQ3Grenade>(From, FRotator::ZeroRotator, SP)) { G->Throw(this, From, To); AimUntil = T + 2.5f; if (FParse::Param(FCommandLine::Get(), TEXT("botlog"))) UE_LOG(LogTemp, Display, TEXT("Q3 GRENADE cls=%d dist=%.0f"), Cls, D); }
}

FVector AQ3Bot::Goal2(float T)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const int32 Own = Team, Foe = 1 - Own; const FVector Me = GetActorLocation();
	const FQ3Class& C = Q3Team::Class(Cls);
	if (bHasFlag) return GM->FlagHome[Own];
	if (Health < C.Hp * .35f)
	{
		float Bd = 2500.f * 2500.f; FVector Hp = FVector::ZeroVector; bool bFound = false;
		for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) if (It->Code == TEXT('H') && !It->IsHidden()) { const float D = FVector::DistSquared(It->GetActorLocation(), Me); if (D < Bd) { Bd = D; Hp = It->GetActorLocation(); bFound = true; } }
		if (bFound) return Hp;
	}
	if (GM->FlagState[Own] == 1 && GM->FlagCarrier[Own].IsValid() && GM->FlagCarrier[Own]->GetActorLocation().Z < 260.f) return GM->FlagCarrier[Own]->GetActorLocation();     // get our flag back
	const bool bAtt = Q3Team::IsAttacker(Cls);
	if (GM->FlagState[Own] == 2 && (!bAtt || FVector::DistSquared(GM->FlagPos[Own], Me) < 900.f * 900.f)) return GM->FlagPos[Own];
	auto Mates = [&](TFunctionRef<void(AActor*, bool)> F)
	{
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (*It != this && !It->bDead && It->Team == Own) F(*It, It->bHasFlag);
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (!It->bDead && It->Team == Own) F(*It, It->bHasFlag);
	};
	if (Q3Team::IsSupport(Cls))                                                                      // stay with the teammate who is furthest forward
	{
		AActor* Lead = nullptr; float Best = 1e18f;
		Mates([&](AActor* Q, bool bFlag) { const float D = bFlag ? -1.f : FVector::DistSquared(Q->GetActorLocation(), GM->FlagHome[Foe]); if (D < Best) { Best = D; Lead = Q; } });
		if (Lead) return Lead->GetActorLocation();
	}
	if (bAtt)
	{
		if (GM->FlagState[Foe] == 1 && GM->FlagCarrier[Foe].IsValid() && GM->FlagCarrier[Foe].Get() != this) return GM->FlagCarrier[Foe]->GetActorLocation();    // escort our carrier
		if (GM->Lvl.bOutdoor)                                                                        // each attacker takes its own lane across the field
		{
			if (ViaSeq != Seq) { ViaSeq = Seq; bPassedVia = false; }
			const float Cx = 60.f * Q3::Cell * .5f; const FVector Via(Cx, Cls == 8 ? 11200.f : Cls == 2 ? 8000.f : 4800.f, Me.Z);
			if (!bPassedVia && FMath::Abs(Me.X - Cx) < 1400.f) bPassedVia = true;
			if (!bPassedVia && FMath::Sign(Me.X - Cx) == (Own == 0 ? -1.f : 1.f)) return Via;
		}
		return GM->FlagPos[Foe];
	}
	if (!bHasSpot || T >= SpotAt || (FVector::Dist2D(Spot, Me) < 150.f && T >= SpotAt - 4.f))                // defender: wander around our own flag
	{
		SpotAt = T + 6.f + FMath::FRand() * 6.f; bHasSpot = false;
		const FVector Home = GM->FlagHome[Own];
		for (int32 i = 0; i < 12 && !bHasSpot; i++)
		{
			const FVector Cc = Home + FVector(FMath::FRandRange(-1400.f, 1400.f), FMath::FRandRange(-1400.f, 1400.f), 0.f);
			if (GM->BotSpotUsable(Cc, Home)) { Spot = FVector(Cc.X, Cc.Y, Me.Z); bHasSpot = true; }
		}
		if (!bHasSpot) Spot = FVector(Home.X, Home.Y, Me.Z);
	}
	return Spot;
}

// The nearest crate with room behind it, away from the enemy: stand there and the crate is between you.
bool AQ3Bot::FindCover(const FVector& Me, const FVector& Foe, FVector& Out) const
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld()); if (!GM) return false;
	float Best = 1400.f; bool bFound = false;
	for (const FQ3Crate& Cr : GM->Lvl.Crates)
	{
		const FVector Cp(Cr.X, Cr.Y, Me.Z); if (FVector::Dist2D(Cp, Me) > Best + 300.f) continue;
		FVector Away = Cp - Foe; Away.Z = 0.f; if (Away.SizeSquared() < 10000.f) continue; Away.Normalize();
		FVector S = Cp + Away * (FMath::Max(Cr.SX, Cr.SY) * 55.f + 34.f + 45.f); S.Z = Me.Z;
		const TCHAR Ch = GM->Lvl.At((int32)(S.X / Q3::Cell), (int32)(S.Y / Q3::Cell)); if (Ch != TEXT('.') && Ch != TEXT(',')) continue;
		const float D = FVector::Dist2D(S, Me); if (D >= Best) continue;
		if (FVector::DotProduct((Cp - Me).GetSafeNormal2D(), (Foe - Me).GetSafeNormal2D()) < -.2f && D > 400.f) continue;
		Best = D; Out = S; bFound = true;
	}
	return bFound;
}

void AQ3Bot::Think(float T, float Dt)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const FQ3Class& C = Q3Team::Class(Cls);
	const FVector Me = GetActorLocation(), Eye = Me + FVector(0, 0, 60.f);
	if (T >= AmmoAt) { AmmoAt = T + 1.f; for (int32 g : C.Guns) if (Q3Weapons::Get(g).Kind != 4) Ammo[g] = Q3Weapons::Get(g).MaxAmmo; }

	if (T >= NextThink)                                                                              // look around and decide about four times a second
	{
		NextThink = T + .22f + FMath::FRand() * .08f;
		AActor* Best = nullptr; float Bd = 1e18f; const float Reach = Cls == 7 ? 7000.f : 4200.f;
		FCollisionQueryParams P(SCENE_QUERY_STAT(Q3BotSee), true, this);
		auto Consider = [&](AActor* Q, bool bCl)
		{
			const FVector Pq = Q->GetActorLocation(); const float D = FVector::Dist(Me, Pq);
			if (D > Reach || D >= Bd || (bCl && D > 600.f) || Pq.Z - 88.f > 183.f) return;                // nobody standing on a roof can be seen
			P.ClearIgnoredActors(); P.AddIgnoredActor(this); P.AddIgnoredActor(Q);
			for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) P.AddIgnoredActor(*It);
			FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, Eye, Pq, ECC_Visibility, P)) return;
			Best = Q; Bd = D;
		};
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (It->Team != Team && !It->bDead) Consider(*It, It->bCloak);
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (It->Team != Team && !It->bDead) Consider(*It, It->bCloak);
		if (Best) { SeenPos = Best->GetActorLocation(); SeenAt = T; SeenActor = Best; }
		if (Best != Target.Get()) { Target = Best; SawAt = T; }
		Goal = Goal2(T);
	}

	AActor* Tg = Target.Get();
	if (Tg) { if (AQ3Bot* Tb = Cast<AQ3Bot>(Tg)) { if (Tb->bDead) Tg = nullptr; } else if (AQ3Player* Tp = Cast<AQ3Player>(Tg)) { if (Tp->bDead) Tg = nullptr; } }
	const float Td = Tg ? FVector::Dist(Me, Tg->GetActorLocation()) : 0.f;
	const float Range = Cls == 2 ? 500.f : Cls == 5 ? 300.f : Cls == 7 ? 3000.f : (Cls == 3 || Cls == 1) ? 1300.f : Cls == 0 ? 800.f : Cls == 6 ? 1400.f : 1200.f;

	FVector Move = FVector::ZeroVector;
	const float Speed = 700.f * C.Speed * .92f * (bHasFlag ? 1.1f : 1.f);
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	FVector ToGoal = Goal - Me; ToGoal.Z = 0.f;
	const bool bAtGoal = ToGoal.Size() < 130.f;
	bool bInCover = false;
	if (Tg && !bHasFlag && !(Q3Team::IsAttacker(Cls) && Td > 700.f) && !(Q3Team::IsSupport(Cls) && Td > Range * 1.8f))
	{
		FVector Flat = Tg->GetActorLocation() - Me; Flat.Z = 0.f; const FVector Fd = Flat.GetSafeNormal();
		if (bHasCover && T >= CoverMax) { bHasCover = false; CoverBan = T + 5.f; }                      // no camping: after seven seconds in cover it moves on for five
		if (!bHasCover && T >= CoverBan && T >= CoverAt && !Q3Team::IsAttacker(Cls)) { CoverAt = T + 1.f; if (Td > 350.f && FindCover(Me, Tg->GetActorLocation(), CoverSpot)) { bHasCover = true; CoverMax = T + 7.f; } }
		if (bHasCover) { FVector Tc = CoverSpot - Me; Tc.Z = 0.f; if (Tc.Size() > 50.f) Move = Tc.GetSafeNormal(); else bInCover = true; }
		else {
		if (T >= StrafeUntil) { StrafeUntil = T + .7f + FMath::FRand() * 1.2f; StrafeDir = FMath::FRand() < .5f ? -1.f : 1.f; }
		float Closing = FMath::Clamp((Td - Range) * .0035f, -1.f, 1.f); if (Cls == 7) Closing = 0.f;
		Move = FVector(-Fd.Y, Fd.X, 0.f) * StrafeDir * .8f + Fd * Closing;
		}
	}
	else if (!bAtGoal) Move = GM->BotPathDir(Me, Goal);
	if (!Tg) bHasCover = false;

	if (T >= CheckAt)                                                                                // stuck? shuffle sideways for a moment
	{
		CheckAt = T + 1.f;
		if (Move.SizeSquared() > .1f && FVector::Dist2D(Me, LastPos) < Speed * .25f) { SideUntil = T + .8f; SideDir = FMath::FRand() < .5f ? -1.f : 1.f; bHasSpot = false; if (FMath::FRand() < .5f) Jump(); }
		LastPos = Me;
	}
	if (T < SideUntil && Move.SizeSquared() > .01f) { const FVector M = Move.GetSafeNormal(); Move = FVector(-M.Y, M.X, 0.f) * SideDir + M * .3f; }
	{                                                                                                // bots never climb the stairs: they do not step into a stair cell, and one that still ends up on a stair or roof is put back on the ground
		auto OnStair = [&](const FVector& Pt) { return GM->Lvl.At((int32)(Pt.X / Q3::Cell), (int32)(Pt.Y / Q3::Cell)) == TEXT('='); };
		const float Rd = 60.f; const bool bTouch = OnStair(Me) || OnStair(Me + FVector(Rd, 0, 0)) || OnStair(Me - FVector(Rd, 0, 0)) || OnStair(Me + FVector(0, Rd, 0)) || OnStair(Me - FVector(0, Rd, 0));
		if (bTouch || Me.Z > 170.f) { if (bHaveGround) { TeleportTo(LastGround, GetActorRotation()); GetCharacterMovement()->Velocity = FVector::ZeroVector; } return; }
		LastGround = Me; bHaveGround = true;
		if (Move.SizeSquared() > .001f)
		{
			const FVector D = Move.GetSafeNormal(), Pp(-D.Y, D.X, 0.f); const float Ahead = Q3::Cell * .75f;
			if (OnStair(Me + D * Ahead)) Move = !OnStair(Me + Pp * Ahead) ? Pp : !OnStair(Me - Pp * Ahead) ? -Pp : FVector::ZeroVector;
		}
	}
	if (Move.SizeSquared() > .001f) AddMovementInput(Move.SizeSquared() > 1.f ? Move.GetSafeNormal() : Move, 1.f);
	if (bInCover) { if (T >= StanceAt) { bPopped = !bPopped; if (FParse::Param(FCommandLine::Get(), TEXT("botlog"))) UE_LOG(LogTemp, Display, TEXT("Q3 COVER cls=%d popped=%d at %.0f,%.0f cover %.0f,%.0f"), Cls, (int)bPopped, Me.X, Me.Y, CoverSpot.X, CoverSpot.Y); StanceAt = T + (bPopped ? .9f + FMath::FRand() * .7f : .8f + FMath::FRand() * .7f); } bDuck = !bPopped; }      // behind a crate: duck out of sight, stand to fire a burst over it, duck again
	else { bDuck = false; bPopped = true; StanceAt = 0.f; }

	if (Cls == 8)                                                                                    // cloak: invisible while sneaking, visible when it has to shoot
	{
		const bool bWant = CloakE > .6f && (!Tg || Td > 1500.f) && (bHasFlag || !bAtGoal);
		if (bWant || (bCloak && CloakE > 0.f && (!Tg || Td > 1500.f))) { bCloak = CloakE > 0.f; CloakE = FMath::Max(0.f, CloakE - Dt); } else { bCloak = false; CloakE = FMath::Min(6.f, CloakE + .7f * Dt); }
	}

	FRotator R = GetActorRotation();
	if (Tg)
	{
		const FVector To = (Tg->GetActorLocation()) - Eye; const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		R.Yaw = FMath::FixedTurn(R.Yaw, WantYaw, 420.f * Dt); SetActorRotation(R);
		const float Err = FMath::Abs(FRotator::NormalizeAxis(R.Yaw - WantYaw));
		if (Err < 7.f && T >= NextShot && T - SawAt > .5f && !bCloak && !bDuck)
		{
			const int32 W = PickGun(Td);
			FireAt(Tg->GetActorLocation(), W, Td);
			NextShot = T + Q3Weapons::Get(W).Rate * (1.05f + FMath::FRand() * .35f);
			AimUntil = T + 2.5f;
		}
	}
	else
	{
		if (Move.SizeSquared() > .01f) R.Yaw = FMath::FixedTurn(R.Yaw, FMath::RadiansToDegrees(FMath::Atan2(Move.Y, Move.X)), 360.f * Dt);
		else R.Yaw += 35.f * Dt;                                                                     // standing guard: look around
		if (!bInCover && !bHasFlag && !bCloak && T >= NextGren && T - SeenAt < 5.f) ThrowGrenade(T);                  // an enemy that ducked out of sight behind cover gets a grenade lobbed over it
		SetActorRotation(R);
	}
}

void AQ3Bot::Tick(float Dt)
{
	Super::Tick(Dt);
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (!GM || !GM->bTeam || !Model) return;
	const float T = GetWorld()->GetTimeSeconds();
	if (Cls == 8) { const AQ3Player* Me = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0)); SetActorHiddenInGame(bCloak && (!Me || Me->Team != Team)); }
	const float V = (bPuppet ? PupSpeed : GetVelocity().Size2D()) / 700.f; WalkT += Dt * (2.f + V * 9.f);
	const float Sw = FMath::Sin(WalkT) * 38.f * FMath::Min(1.f, V * 1.5f);
	if (LegL) LegL->SetRelativeRotation(FRotator(Sw, 0, 0)); if (LegR) LegR->SetRelativeRotation(FRotator(-Sw, 0, 0));
	DuckK = FMath::FInterpConstantTo(DuckK, bDuck ? 1.f : 0.f, Dt, 5.f); Model->SetRelativeScale3D(FVector(1.f, 1.f, 1.f - .3f * DuckK)); Model->SetRelativeLocation(FVector(0, 0, -.5f * 88.f * .3f * DuckK * 1.f));
	if (Rifle) { Q3Human::FHuman Hh; Hh.ArmL = ArmL; Hh.ArmR = ArmR; Hh.ForeL = ForeL; Hh.ForeR = ForeR; Hh.Rifle = Rifle; Hh.GripL = GripL; Hh.GripR = GripR; if (HasAuthority()) bAimUp = GetWorld()->GetTimeSeconds() < AimUntil; RaiseK = FMath::FInterpConstantTo(RaiseK, bAimUp ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 5.f); Q3Human::PoseArms(Hh, Model, bPuppet ? PupPitch : 0.f, RaiseK); }
	if (bPuppet)
	{
		const FVector Now = GetActorLocation(); const FVector Nx = FVector::DistSquared(Now, PupTarget) > 400.f * 400.f ? PupTarget : FMath::VInterpTo(Now, PupTarget, Dt, 16.f);
		PupSpeed = FVector::Dist2D(Nx, Now) / FMath::Max(Dt, .001f); SetActorLocation(Nx, false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation(FRotator(0.f, FMath::RInterpTo(GetActorRotation(), FRotator(0.f, PupYaw, 0.f), Dt, 16.f).Yaw, 0.f));
		return;
	}
	if (!HasAuthority()) return;
	if (bDead) { if (T >= RespawnAt && !GM->bMatchOver) Respawn(true); return; }
	if (GM->bMatchOver || FParse::Param(FCommandLine::Get(), TEXT("freeze"))) return;
	Think(T, Dt);
}

// ------------------------------------------------------------------ the Open Field in the world
void AQ3LevelActor::BuildOutdoor(const FQ3Level& L)
{
	const float K = Q3::Cell / 100.f, RoofTop = Q3::WallH + 40.f; const int32 S = L.Size;
	auto Make = [&](const FLinearColor& C, bool bShadow)
	{
		UInstancedStaticMeshComponent* M = NewObject<UInstancedStaticMeshComponent>(this);
		M->SetupAttachment(RootComponent); M->RegisterComponent();
		M->SetStaticMesh(Q3::CubeMesh()); M->SetMaterial(0, Q3::Mat(this, C));
		M->SetCollisionProfileName(TEXT("BlockAll")); M->SetCastShadow(bShadow); M->ClearInstances();
		return M;
	};
	for (UInstancedStaticMeshComponent* Cp : { Walls, Floors, Ceils, Steps }) { Cp->SetStaticMesh(Q3::CubeMesh()); Cp->SetCollisionProfileName(TEXT("BlockAll")); Cp->ClearInstances(); }
	Walls->SetMaterial(0, Q3::Mat(this, FLinearColor(.62f, .58f, .52f) * .7f)); Walls->SetCastShadow(true);
	Floors->SetMaterial(0, Q3::Mat(this, FLinearColor(.52f, .47f, .40f) * .6f)); Ceils->SetMaterial(0, Q3::Mat(this, FLinearColor(.27f, .26f, .25f)));
	Steps->SetMaterial(0, Q3::Mat(this, FLinearColor(.5f, .45f, .4f)));
	UInstancedStaticMeshComponent* Grass = Make(FLinearColor(.16f, .32f, .1f), false);
	UInstancedStaticMeshComponent* RoofRed = Make(FLinearColor(.36f, .12f, .10f), true), *RoofBlue = Make(FLinearColor(.13f, .20f, .42f), true), *Wood = Make(FLinearColor(.58f, .40f, .22f) * .6f, true);
	Grass->AddInstance(FTransform(FRotator::ZeroRotator, FVector(60 * Q3::Cell * .5f, 40 * Q3::Cell * .5f, -10.f), FVector(60 * K, 40 * K, .2f)));
	for (int32 Y = 0; Y < 40; Y++) for (int32 X = 0; X < 60; X++)
	{
		const FVector C = Q3::CellCentre(X, Y);
		if (L.Solid(X, Y))
		{
			bool Edge = false; for (int32 dy = -1; dy <= 1 && !Edge; dy++) for (int32 dx = -1; dx <= 1; dx++) if (!L.Solid(X + dx, Y + dy)) { Edge = true; break; }
			if (Edge) Walls->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, RoofTop * .5f), FVector(K, K, RoofTop / 100.f)));
			continue;
		}
		if (!L.Roof[Y * S + X]) continue;
		Floors->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, -8.f), FVector(K, K, .2f)));            // stone floor inside the buildings
		UInstancedStaticMeshComponent* R = X < 19 ? RoofRed : X > 40 ? RoofBlue : Ceils;                               // the roof: you can walk on it
		R->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, Q3::WallH + 20.f), FVector(K, K, .4f)));
	}
	for (const FQ3Link& Lk : L.Links) BuildLink(Lk, RoofTop);
	for (const FQ3Crate& Cr : L.Crates) Wood->AddInstance(FTransform(FRotator(0, Cr.Yaw, 0), FVector(Cr.X, Cr.Y, 60.f), FVector(Cr.SX, Cr.SY, 1.2f)));
	for (int32 T = 0; T < 2; T++)                                                                                       // a tall glowing beacon over each headquarters
	{
		const FVector At = FVector((T == 0 ? 9.f : 51.f) * Q3::Cell, 20.f * Q3::Cell, 0.f);
		Q3::Prim(this, RootComponent, 2, At.Y / 100.f, (RoofTop + 700.f) / 100.f, At.X / 100.f, .8f, 7.f, .8f, Q3::Glow(Q3Team::Color(T)));
		UPointLightComponent* Lt = NewObject<UPointLightComponent>(this);
		Lt->SetupAttachment(RootComponent); Lt->RegisterComponent(); Lt->SetWorldLocation(At + FVector(0, 0, RoofTop + 300.f));
		Lt->SetIntensity(9000.f); Lt->SetAttenuationRadius(2400.f); Lt->SetLightColor(Q3Team::Color(T)); Lt->SetCastShadows(false);
	}

	// ---- scenery: ground patches and paths, grass, flowers, rocks, bushes, a pine forest round the field, distant hills, brick joints and windows on the buildings, roof tiles
	{
		enum { DIRT, GRASS_D, GRASS_L, PATH, BLADE0, BLADE1, BLADE2, FLOWER_Y, FLOWER_W, FLOWER_R, ROCK, ROCK_D, BUSH, TRUNK, PINE, LEAF, HILL, HILL2, MORTAR, BRICK_D, BRICK_L, GLASS, FRAME, TILE_R, TILE_B, FAR, DN };
		struct FD { int32 Kind; FLinearColor Col; };
		const FD Def[DN] = { {0, {.22f, .15f, .08f}}, {0, {.09f, .2f, .05f}}, {0, {.22f, .36f, .1f}}, {0, {.3f, .22f, .12f}}, {2, {.1f, .26f, .05f}}, {2, {.17f, .34f, .07f}}, {2, {.24f, .38f, .1f}},
			{1, {.9f, .75f, .1f}}, {1, {.9f, .9f, .85f}}, {1, {.8f, .12f, .1f}}, {1, {.22f, .21f, .2f}}, {0, {.12f, .12f, .12f}}, {1, {.06f, .17f, .05f}}, {3, {.17f, .1f, .05f}}, {2, {.04f, .13f, .06f}}, {1, {.07f, .2f, .06f}},
			{2, {.2f, .24f, .31f}}, {2, {.12f, .2f, .12f}}, {0, {.3f, .27f, .24f}}, {0, {.36f, .3f, .26f}}, {0, {.8f, .72f, .62f}}, {0, {.02f, .03f, .05f}}, {0, {.55f, .5f, .42f}}, {0, {.16f, .05f, .04f}}, {0, {.06f, .09f, .2f}}, {0, {.12f, .22f, .08f}} };
		UInstancedStaticMeshComponent* DI[DN]; TArray<FTransform> DT[DN];
		for (int32 i = 0; i < DN; i++)
		{
			DI[i] = NewObject<UInstancedStaticMeshComponent>(this);
			DI[i]->SetStaticMesh(Def[i].Kind == 0 ? Q3::CubeMesh() : Def[i].Kind == 1 ? Q3::SphereMesh() : Def[i].Kind == 2 ? Q3::ConeMesh() : Q3::CylMesh());
			DI[i]->SetMaterial(0, Q3::Shared(Def[i].Col));
			DI[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision); DI[i]->SetCastShadow(i == TRUNK || i == PINE || i == LEAF || i == ROCK || i == BUSH);
				if (i == BLADE0 || i == BLADE1 || i == BLADE2) DI[i]->SetCullDistances(0, 9000);                                // far blades are not drawn: thousands of them would only cost speed
			DI[i]->SetupAttachment(RootComponent); DI[i]->RegisterComponent();
		}
		FRandomStream R(99173);
		auto Box = [&](int32 K_, const FVector& At, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator) { DT[K_].Add(FTransform(Rot, At, Size / 100.f)); };
		const float FW = 60 * Q3::Cell, FH = 40 * Q3::Cell;
		auto FreeSpot = [&](FVector& P) -> bool                                                                     // open grass, not inside a building or wall
		{
			for (int32 t = 0; t < 12; t++)
			{
				P = FVector(R.FRandRange(300.f, FW - 300.f), R.FRandRange(300.f, FH - 300.f), 0.f);
				const int32 cx = (int32)(P.X / Q3::Cell), cy = (int32)(P.Y / Q3::Cell);
				if (L.At(cx, cy) == TEXT('.') && !L.Roof[cy * S + cx]) return true;
			}
			return false;
		};
		Box(FAR, FVector(FW * .5f, FH * .5f, -16.f), FVector(240000.f, 240000.f, 20.f));                               // grass all the way to the horizon
		for (int32 i = 0; i < 160; i++)                                                                              // patches of dirt and darker and lighter grass
		{
			FVector P; if (!FreeSpot(P)) continue;
			const float Sx = R.FRandRange(300.f, 1100.f), Sy = R.FRandRange(300.f, 1100.f); const float Pr = R.FRand();
			Box(Pr < .3f ? DIRT : Pr < .65f ? GRASS_D : GRASS_L, P + FVector(0, 0, .4f), FVector(Sx, Sy, .5f), FRotator(0, R.FRandRange(0.f, 90.f), 0));
		}
		for (int32 z = 17; z <= 22; z++) { Box(PATH, FVector(15 * Q3::Cell, (z + .5f) * Q3::Cell, .7f), FVector(34 * Q3::Cell, Q3::Cell * .8f, .5f)); break; }   // the trodden track between the two bases
		Box(PATH, FVector(FW * .5f, FH * .5f, .7f), FVector(34.f * Q3::Cell, 520.f, .5f));
		for (int32 i = 0; i < 7500; i++)                                                                              // grass tufts, clumps of tilted blades
		{
			FVector P; if (!FreeSpot(P)) continue;
			for (int32 b = 0; b < 8; b++)
			{
				const float H = R.FRandRange(22.f, 52.f), Wd = R.FRandRange(3.f, 6.f);
				const FVector At = P + FVector(R.FRandRange(-26.f, 26.f), R.FRandRange(-26.f, 26.f), H * .5f);
				Box(BLADE0 + R.RandRange(0, 2), At, FVector(Wd, Wd, H), FRotator(R.FRandRange(-12.f, 12.f), R.FRandRange(0.f, 360.f), R.FRandRange(-12.f, 12.f)));
			}
		}
		for (int32 i = 0; i < 420; i++) { FVector P; if (FreeSpot(P)) { const int32 K_ = FLOWER_Y + R.RandRange(0, 2); Box(K_, P + FVector(0, 0, 22.f), FVector(8.f, 8.f, 6.f)); Box(BLADE1, P + FVector(0, 0, 10.f), FVector(2.f, 2.f, 20.f)); } }
		for (int32 i = 0; i < 90; i++)                                                                               // rocks
		{
			FVector P; if (!FreeSpot(P)) continue;
			const float W = R.FRandRange(35.f, 130.f), D = W * R.FRandRange(.6f, 1.1f), Ht = W * R.FRandRange(.4f, .8f);
			Box(R.FRand() < .7f ? ROCK : ROCK_D, P + FVector(0, 0, Ht * .35f), FVector(W, D, Ht), FRotator(R.FRandRange(-8.f, 8.f), R.FRandRange(0.f, 360.f), R.FRandRange(-8.f, 8.f)));
		}
		TArray<FVector> BushSpots; for (int32 i = 0; i < 70; i++) { FVector P; if (FreeSpot(P)) BushSpots.Add(P); }
		const bool bPhotoBushes = Q3Trees::AddBushes(this, RootComponent, BushSpots);                                   // photo bushes if they could be built
		if (!bPhotoBushes) for (const FVector& BP : BushSpots) { const float W = R.FRandRange(70.f, 150.f); Box(BUSH, BP + FVector(0, 0, W * .3f), FVector(W, W * R.FRandRange(.8f, 1.2f), W * .65f)); }
		const bool bPhotoTrees = Q3Trees::Build(this, RootComponent, 220, FW, FH);                                  // photographed spruce trees if they could be built
		for (int32 i = 0; i < (bPhotoTrees ? 0 : 260); i++)                                                          // else: cone pines on every side beyond the field walls
		{
			const int32 Side = R.RandRange(0, 3); const float Off = R.FRandRange(500.f, 4200.f);
			FVector P = Side == 0 ? FVector(-Off, R.FRandRange(-4200.f, FH + 4200.f), 0.f) : Side == 1 ? FVector(FW + Off, R.FRandRange(-4200.f, FH + 4200.f), 0.f)
				: Side == 2 ? FVector(R.FRandRange(-4200.f, FW + 4200.f), -Off, 0.f) : FVector(R.FRandRange(-4200.f, FW + 4200.f), FH + Off, 0.f);
			const float Ht = R.FRandRange(1100.f, 2300.f), Rd = Ht * R.FRandRange(.14f, .2f);
			Box(TRUNK, P + FVector(0, 0, Ht * .2f), FVector(Rd * .22f, Rd * .22f, Ht * .4f));
			for (int32 t = 0; t < 4; t++) { const float Fr = t / 4.f; const float Hh = Ht * (.36f + (1.f - Fr) * .1f); Box(R.FRand() < .5f ? PINE : LEAF, P + FVector(0, 0, Ht * (.22f + Fr * .5f) + Hh * .5f), FVector(Rd * 2.f * (1.f - Fr * .7f), Rd * 2.f * (1.f - Fr * .7f), Hh)); }
		}
		for (int32 i = 0; i < 34; i++)                                                                               // hills fading into the haze
		{
			const float A = i * (2.f * PI / 34.f) + R.FRandRange(-.05f, .05f), Rad = R.FRandRange(34000.f, 46000.f), Wd = R.FRandRange(9000.f, 18000.f), Ht = R.FRandRange(2600.f, 7200.f);
			Box(i % 3 ? HILL : HILL2, FVector(FW * .5f + FMath::Cos(A) * Rad * 1.4f, FH * .5f + FMath::Sin(A) * Rad, Ht * .5f - 100.f), FVector(Wd, Wd * R.FRandRange(.7f, 1.2f), Ht), FRotator(0, R.FRandRange(0.f, 360.f), 0));
		}
		static const int32 DX4[4] = { 1, -1, 0, 0 }, DY4[4] = { 0, 0, 1, -1 };
		for (int32 Y = 0; Y < 40; Y++) for (int32 X = 0; X < 60; X++)
		{
			if (!L.Solid(X, Y)) continue;
			for (int32 k = 0; k < 4; k++)
			{
				if (L.Solid(X + DX4[k], Y + DY4[k]) || X + DX4[k] < 0 || Y + DY4[k] < 0 || X + DX4[k] >= 60 || Y + DY4[k] >= 40) continue;
				const FVector C = Q3::CellCentre(X, Y), N(DX4[k], DY4[k], 0.f); const bool bX = DX4[k] != 0;
				auto At = [&](float U, float Z, float Th) { return FVector(C.X, C.Y, 0.f) + N * (200.f + Th * .5f) + (bX ? FVector(0, U, Z) : FVector(U, 0, Z)); };
				auto Sz = [&](float Len, float Th, float Ht) { return bX ? FVector(Th, Len, Ht) : FVector(Len, Th, Ht); };
				for (int32 r = 0; r < 12; r++)
				{
					const float Zb = r * 40.f, Off = (r % 2) * 40.f;
					Box(MORTAR, At(0, Zb + 2.f, 1.4f), Sz(400.f, 1.4f, 3.f));
					for (float U = -160.f + Off; U < 200.f; U += 80.f)
					{
						Box(MORTAR, At(U - 40.f, Zb + 21.f, 1.4f), Sz(3.f, 1.4f, 37.f));
						const float Pr = R.FRand(); if (Pr < .34f) Box(Pr < .15f ? BRICK_D : BRICK_L, At(U, Zb + 21.f, 1.f), Sz(74.f, 1.f, 35.f));
					}
				}
				if (!L.Roof[(Y + DY4[k]) * S + X + DX4[k]] && R.FRand() < .3f)                                    // a window on the outside of the buildings
				{
					const float U = R.FRandRange(-110.f, 110.f);
					Box(GLASS, At(U, 270.f, 2.f), Sz(70.f, 2.f, 100.f));
					Box(FRAME, At(U, 324.f, 3.f), Sz(86.f, 3.f, 8.f)); Box(FRAME, At(U, 216.f, 4.f), Sz(90.f, 4.f, 8.f));
					Box(FRAME, At(U - 38.f, 270.f, 3.f), Sz(8.f, 3.f, 112.f)); Box(FRAME, At(U + 38.f, 270.f, 3.f), Sz(8.f, 3.f, 112.f)); Box(FRAME, At(U, 270.f, 3.f), Sz(5.f, 3.f, 100.f));
				}
				Box(BRICK_L, At(0, 14.f, 8.f), Sz(400.f, 8.f, 28.f));
			}
		}
		for (int32 Y = 0; Y < 40; Y++) for (int32 X = 0; X < 60; X++)                                                 // roof tiles
		{
			if (L.Solid(X, Y) || !L.Roof[Y * S + X] || !(X < 19 || X > 40)) continue;
			const FVector C = Q3::CellCentre(X, Y);
			for (int32 i = 0; i < 16; i++) Box(X < 19 ? TILE_R : TILE_B, FVector(C.X - 187.5f + i * 25.f, C.Y, Q3::WallH + 40.4f), FVector(1.8f, 400.f, .8f));
		}
		for (int32 i = 0; i < DN; i++) DI[i]->AddInstances(DT[i], false);
	}
	// a floor-to-ceiling mirror on the north wall of the town hall, between its two doors (the walls are four metres to a cell: cells 29 and 30 of the wall at row 15)
	if (!IsRunningDedicatedServer()) if (AQ3Mirror* Mr = GetWorld()->SpawnActor<AQ3Mirror>()) Mr->Setup(this, FVector(12000.f, 6403.f, Q3::WallH * .5f), FVector(0, 1, 0), 800.f, Q3::WallH);
}

void AQ3GameMode::BuildSky()
{
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0, 0, 3000.f), FRotator(-48.f, -35.f, 0), SP))
	{
		Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		UDirectionalLightComponent* D = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		D->SetIntensity(7.f); D->SetLightColor(FLinearColor(1.f, .92f, .78f)); D->SetAtmosphereSunLight(true); D->SetCastShadows(true); D->SetDynamicShadowCascades(3);
		SkyActors.Add(Sun);
	}
	if (ADirectionalLight* Fill = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0, 0, 3200.f), FRotator(-32.f, 145.f, 0), SP))     // soft fill from the other side, so shaded walls are not black
	{
		Fill->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		UDirectionalLightComponent* D = Cast<UDirectionalLightComponent>(Fill->GetLightComponent());
		D->SetIntensity(3.f); D->SetLightColor(FLinearColor(.75f, .85f, 1.f)); D->SetCastShadows(false); D->SetAtmosphereSunLightIndex(1);
		SkyActors.Add(Fill);
	}
	if (APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, SP))
	{
		PP->bUnbound = true; FPostProcessSettings& S = PP->Settings;                             // fixed daylight exposure: no waiting for the eye to adjust
		S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 1.f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = QUAKER_SUN_BIAS;
		SkyActors.Add(PP);
	}
	if (AExponentialHeightFog* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 0), FRotator::ZeroRotator, SP))                  // aerial haze: distance fades the hills and the forest
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetFogDensity(.0018f); F->SetFogHeightFalloff(.5f); F->SetFogInscatteringColor(FLinearColor(.45f, .6f, .85f)); F->SetStartDistance(7000.f); F->SetFogMaxOpacity(.7f);
		SkyActors.Add(Fog);
	}
	if (AVolumetricCloud* Cl = GetWorld()->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, SP))                        // real volumetric clouds
	{
		static UMaterialInterface* CloudMat = []{ UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")); if (M) M->AddToRoot(); return M; }();
		if (CloudMat) { if (UVolumetricCloudComponent* VC = Cl->FindComponentByClass<UVolumetricCloudComponent>()) VC->SetMaterial(CloudMat); }
		SkyActors.Add(Cl);
	}
	if (ASkyAtmosphere* A = GetWorld()->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, SP)) SkyActors.Add(A);
	if (ASkyLight* SL = GetWorld()->SpawnActor<ASkyLight>(FVector(0, 0, 1000.f), FRotator::ZeroRotator, SP))
	{
		SL->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		USkyLightComponent* C = SL->GetLightComponent(); C->SetIntensity(2.6f); C->SetRealTimeCaptureEnabled(true); C->RecaptureSky();
		SkyActors.Add(SL);
	}
}

// ------------------------------------------------------------------ the Open Field and the match (everything here runs on the server only)
static FString PlayerLabel(const AQ3Player* P)
{
	AQ3GameMode* GM = AQ3GameMode::Get(P->GetWorld());
	if (GM && !GM->IsNetGame()) return TEXT("You");
	if (const APlayerState* PS = P->GetPlayerState()) return FString::Printf(TEXT("Player %d"), PS->GetPlayerId());
	return TEXT("Player");
}

void AQ3GameMode::LoadOutdoor()
{
	ClearActors();
	GameKind = 2; bTeam = true; bMatchOver = false; Winner = -1; OverText.Empty(); LevelIndex = 0; TeamScore[0] = TeamScore[1] = 0; MatchLeft = 600.f; CapLimit = 3;
	Alive = 0; TotalEnemies = 0; Kills = 0; LevelEnemies.Reset(); LevelPickups.Reset(); Drops.Reset();
	BuildLocal();
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Y = 0; Y < 40; Y++) for (int32 X = 0; X < 60; X++)
	{
		const TCHAR C = Lvl.At(X, Y);
		if (C == TEXT('H') || C == TEXT('A') || (C >= TEXT('a') && C <= TEXT('f'))) if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(Q3::CellCentre(X, Y, 55.f), FRotator::ZeroRotator, SP)) { P->Init(C); P->bRespawn = true; }
	}
	for (int32 T = 0; T < 2; T++)
	{
		FlagPos[T] = FlagHome[T]; FlagState[T] = 0; FlagCarrier[T].Reset();
		Flags[T] = GetWorld()->SpawnActor<AQ3Flag>(FlagHome[T], FRotator::ZeroRotator, SP); Flags[T]->Init(T);
	}
	Start = GetWorld()->SpawnActor<APlayerStart>(TeamSpawns[0][0], FRotator::ZeroRotator, SP);
	++SetupSeq;
	UE_LOG(LogTemp, Display, TEXT("Q3 open field loaded: crates=%d spawns=%d/%d"), Lvl.Crates.Num(), TeamSpawns[0].Num(), TeamSpawns[1].Num());
}

FVector AQ3GameMode::TeamSpawn(int32 Team, AActor* Who) const
{
	const TArray<FVector>& List = TeamSpawns[Team & 1]; if (List.Num() == 0) return FVector(800, 800, 100.f);
	FVector Pick = List[0]; float BestD = -1.f;
	for (int32 i = 0; i < 8; i++)
	{
		const FVector C = List[FMath::RandRange(0, List.Num() - 1)]; float D = 1e9f;
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (*It != Who && !It->bDead) D = FMath::Min(D, FVector::DistSquared(It->GetActorLocation(), C));
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (*It != Who && !It->bDead) D = FMath::Min(D, FVector::DistSquared(It->GetActorLocation(), C));
		if (D > BestD) { BestD = D; Pick = C; }
		if (D > 600.f * 600.f) break;
	}
	return Pick;
}

// A defeated soldier comes back at a random spot on the open field, far from the living, and never in a headquarters.
FVector AQ3GameMode::FieldSpawn(AActor* Who) const
{
	if (FieldCells.Num() == 0) return TeamSpawn(Who ? (Who->IsA<AQ3Bot>() ? Cast<AQ3Bot>(Who)->Team : Cast<AQ3Player>(Who)->Team) : 0, Who);
	FVector Pick = FieldCells[0]; float BestD = -1.f;
	for (int32 i = 0; i < 14; i++)
	{
		const FVector C = FieldCells[FMath::RandRange(0, FieldCells.Num() - 1)]; float D = 1e9f;
		for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It) if (*It != Who && !It->bDead) D = FMath::Min(D, FVector::DistSquared(It->GetActorLocation(), C));
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (*It != Who && !It->bDead) D = FMath::Min(D, FVector::DistSquared(It->GetActorLocation(), C));
		if (D > BestD) { BestD = D; Pick = C; }
		if (D > 1200.f * 1200.f) break;
	}
	return Pick;
}

FVector AQ3GameMode::FreeSpawn(AActor* Who) const
{
	if (OpenCells.Num() == 0) return Start ? Start->GetActorLocation() : FVector(1000, 1000, 100.f);
	FVector Pick = OpenCells[0]; float BestD = -1.f;
	for (int32 i = 0; i < 10; i++)
	{
		const FVector C = OpenCells[FMath::RandRange(0, OpenCells.Num() - 1)]; float D = 1e9f;
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (*It != Who && !It->bDead) D = FMath::Min(D, FVector::DistSquared(It->GetActorLocation(), C));
		if (D > BestD) { BestD = D; Pick = C; }
		if (D > 1500.f * 1500.f) break;
	}
	return FVector(Pick.X, Pick.Y, Pick.Z + 45.f);
}

void AQ3GameMode::ApplyClass(AQ3Player* P)
{
	const FQ3Class& C = Q3Team::Class(P->Cls);
	P->MaxHealth = (float)C.Hp; P->Health = (float)C.Hp; P->ClassSpeed = C.Speed;
	for (int32 i = 0; i < 10; i++) { P->bHas[i] = false; P->Ammo[i] = 0; }
	for (int32 i = 0; i < C.Guns.Num(); i++) { P->bHas[C.Guns[i]] = true; P->Ammo[C.Guns[i]] = C.Ammo[i]; }
	P->ArmorTier = C.ArmorTier; P->Armor = C.ArmorTier >= 0 ? (float)Q3Armors::Get(C.ArmorTier).Points : 0.f;
	P->CloakE = 6.f; P->bCloak = false; P->bHasFlag = false;
	P->JumpMaxCount = P->Cls == 0 ? 2 : 1;
	P->Select(C.Guns.Last());
}

void AQ3GameMode::SyncBots()
{
	if (!bTeam || !IsServer()) return;
	bool Have[2][9] = {}; bool Held[2][9] = {};
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) Held[It->Team & 1][FMath::Clamp(It->Cls, 0, 8)] = true;
	Bots.RemoveAll([](const TWeakObjectPtr<AQ3Bot>& B) { return !B.IsValid(); });
	for (TWeakObjectPtr<AQ3Bot>& B : Bots)
	{
		if (Held[B->Team & 1][B->Cls]) { B->Destroy(); continue; }                                  // a person holds this class now: the bot steps aside
		Have[B->Team & 1][B->Cls] = true;
	}
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 T = 0; T < 2; T++) for (int32 C = 0; C < 9; C++)
	{
		if (Have[T][C] || Held[T][C]) continue;
		if (AQ3Bot* B = GetWorld()->SpawnActor<AQ3Bot>(TeamSpawn(T, nullptr), FRotator::ZeroRotator, SP)) { B->Setup(T, C); Bots.Add(B); }
	}
	Bots.RemoveAll([](const TWeakObjectPtr<AQ3Bot>& B) { return !B.IsValid() || B->IsActorBeingDestroyed(); });
}

void AQ3GameMode::RespawnPlayer(AQ3Player* P, bool bAfterDeath)
{
	if (!P) return;
	if (P->bHasFlag) DropFlagOf(P);
	P->ResetForNewGame();
	FVector At; float Yaw = 0.f;
	if (GameKind == 2) { P->Cls = P->NextCls; ApplyClass(P); At = bAfterDeath && FieldCells.Num() > 0 ? FieldSpawn(P) : TeamSpawn(P->Team, P); Yaw = FMath::FRandRange(-180.f, 180.f); }
	else if (GameKind == 1) At = FreeSpawn(P);
	else At = Start ? Start->GetActorLocation() : FVector(1000, 1000, 100.f);
	P->RespawnAt = -1.f;
	P->TeleportTo(At, FRotator(0, Yaw, 0));
	P->GetCharacterMovement()->StopMovementImmediately();
	P->ClientRespawned(FRotator(0, Yaw, 0));
	if (GameKind == 2) SyncBots();
}

void AQ3GameMode::OnPlayerJoined(AQ3Player* P)
{
	if (!P || !IsServer()) return;
	if (GameKind == 2)
	{
		int32 N[2] = { 0, 0 }; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) if (*It != P) N[It->Team & 1]++;
		P->Team = N[1] < N[0] ? 1 : 0;                                                              // the side with fewer people (the first player is Red)
		if (P->NextCls < 0 || P->NextCls > 8) P->NextCls = 1;
		P->Cls = P->NextCls;
	}
	RespawnPlayer(P);
	UE_LOG(LogTemp, Display, TEXT("Q3 player joined: %s team=%d kind=%d"), *PlayerLabel(P), P->Team, GameKind);
	if (IsNetGame()) Announce(FString::Printf(TEXT("%s joined"), *PlayerLabel(P)));
}

void AQ3GameMode::StartTeam(int32 Cls)
{
	if (!IsServer()) return;
	SaveSettings();
	LoadOutdoor();
	int32 N = 0;
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It, ++N)
	{
		AQ3Player* P = *It; P->Kills = 0; P->Deaths = 0; P->Team = N % 2; P->NextCls = Cls; P->Cls = Cls;
		RespawnPlayer(P);
	}
	SyncBots();
	CloseMenu();
}

void AQ3GameMode::ChooseClass(AQ3Player* P, int32 Cls)
{
	if (bUnity && P && ULink.IsValid()) { P->NextCls = FMath::Clamp(Cls, 0, 8); ULink->SendChoose(P->NextCls, P->Team); return; }      // the Unity host decides
	if (!P || !IsServer() || GameKind != 2) return;
	P->NextCls = FMath::Clamp(Cls, 0, 8);
	const FVector Home = FlagHome[P->Team & 1];
	if (P->bDead || FVector::Dist2D(P->GetActorLocation(), Home) < 1200.f) { if (!bMatchOver) RespawnPlayer(P); }     // in your own base: change at once
	else SyncBots();
}

void AQ3GameMode::DropFlagOf(AActor* Carrier)
{
	for (int32 F = 0; F < 2; F++)
	{
		if (FlagCarrier[F].Get() != Carrier || FlagState[F] != 1) continue;
		FlagState[F] = 2; FlagReturnAt[F] = (float)FPlatformTime::Seconds() + 20.f; FlagCarrier[F].Reset();
		const FVector P = Carrier->GetActorLocation(); FlagPos[F] = FVector(P.X, P.Y, FMath::Max(0.f, P.Z - 88.f));
		const AQ3Player* Pl = Cast<AQ3Player>(Carrier); const AQ3Bot* Bt = Cast<AQ3Bot>(Carrier);
		Announce(FString::Printf(TEXT("%s dropped the %s flag"), Pl ? *PlayerLabel(Pl) : Bt ? *Bt->Label() : TEXT("Someone"), Q3Team::Name(F)));
	}
	if (AQ3Player* Pl = Cast<AQ3Player>(Carrier)) Pl->bHasFlag = false; else if (AQ3Bot* B = Cast<AQ3Bot>(Carrier)) B->bHasFlag = false;
}

void AQ3GameMode::ReturnFlag(int32 F)
{
	if (AActor* C = FlagCarrier[F].Get()) { if (AQ3Player* Pl = Cast<AQ3Player>(C)) Pl->bHasFlag = false; else if (AQ3Bot* B = Cast<AQ3Bot>(C)) B->bHasFlag = false; }
	FlagState[F] = 0; FlagCarrier[F].Reset(); FlagPos[F] = FlagHome[F];
}

// A player died (server): credit the kill and decide when and where they come back.
void AQ3GameMode::OnPlayerDied(AQ3Player* P, AActor* By)
{
	if (AQ3Player* K = Cast<AQ3Player>(By)) { if (K != P) K->Kills++; else if (GameKind == 1) K->Kills--; }
	else if (AQ3Bot* Bk = Cast<AQ3Bot>(By)) Bk->Kills++;
	if (P->bHasFlag) DropFlagOf(P);
	const float Now = (float)FPlatformTime::Seconds();
	if (GameKind == 2) P->RespawnAt = Now + 4.f;
	else if (GameKind == 1) P->RespawnAt = Now + 3.f;
	else if (IsNetGame()) P->RespawnAt = Now + 6.f;                                                   // co-op with friends: you come back (R restarts a single-player game)
	else P->RespawnAt = -1.f;
	if (GameKind == 1 && By && By != P) Announce(FString::Printf(TEXT("%s fragged %s"), Cast<AQ3Player>(By) ? *PlayerLabel(Cast<AQ3Player>(By)) : TEXT("Something"), *PlayerLabel(P)));
}

void AQ3GameMode::MatchTick(float Dt)
{
	const float Now = (float)FPlatformTime::Seconds();
	TArray<AQ3Player*> Players; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) Players.Add(*It);
	// players that are waiting to come back
	for (AQ3Player* P : Players) if (P->bDead && P->RespawnAt > 0.f && Now >= P->RespawnAt && !bMatchOver) RespawnPlayer(P, true);
	if (GameKind == 0 && IsNetGame() && Players.Num() > 0 && !bMatchOver)                              // co-op: everybody dead = start the level again
	{
		bool AnyAlive = false; for (AQ3Player* P : Players) if (!P->bDead) AnyAlive = true;
		static float AllDeadAt = -1.f;
		if (!AnyAlive) { if (AllDeadAt < 0.f) AllDeadAt = Now + 3.f; else if (Now >= AllDeadAt) { AllDeadAt = -1.f; RestartLevel(); return; } } else AllDeadAt = -1.f;
	}
	if (GameKind == 1 && !bMatchOver)                                                                  // deathmatch: first to the frag limit
	{
		for (AQ3Player* P : Players) if (P->Kills >= FragLimit) { bMatchOver = true; Winner = 0; OverText = FString::Printf(TEXT("%s wins with %d frags"), *PlayerLabel(P), P->Kills); Announce(OverText); }
	}
	if (!bTeam) return;
	if (bMatchOver) return;
	MatchLeft -= Dt;

	struct FUnit { AActor* A; int32 Team; FVector Pos; bool* HasFlag; float* Health; float MaxHp; int32 Cls; FString Name; float Facing; };
	TArray<FUnit> U;
	for (AQ3Player* Pl : Players) if (!Pl->bDead) U.Add({ Pl, Pl->Team, Pl->GetActorLocation(), &Pl->bHasFlag, &Pl->Health, Pl->MaxHealth, Pl->Cls, PlayerLabel(Pl), (float)Pl->GetControlRotation().Yaw });
	for (TWeakObjectPtr<AQ3Bot>& B : Bots) if (B.IsValid() && !B->bDead) U.Add({ B.Get(), B->Team, B->GetActorLocation(), &B->bHasFlag, &B->Health, (float)Q3Team::Class(B->Cls).Hp, B->Cls, B->Label(), (float)B->GetActorRotation().Yaw });

	for (FUnit& H : U)
	{
		if (H.Cls == 6)                                                                              // Healer: heals nearby teammates
			for (FUnit& Q : U) if (&Q != &H && Q.Team == H.Team && *Q.Health < Q.MaxHp && FVector::DistSquared(Q.Pos, H.Pos) < 900.f * 900.f)
				*Q.Health = FMath::Min(Q.MaxHp, *Q.Health + 8.f * Dt);
		if (H.Cls == 5 && FMath::Fmod(Now, 1.f) < Dt)                                                // Builder: tops up the ammo of nearby teammates
			for (FUnit& Q : U) if (&Q != &H && Q.Team == H.Team && FVector::DistSquared(Q.Pos, H.Pos) < 700.f * 700.f)
				if (AQ3Player* P2 = Cast<AQ3Player>(Q.A)) for (int32 w = 0; w < 10; w++) if (P2->bHas[w] && Q3Weapons::Get(w).Kind != 4) P2->Ammo[w] = FMath::Min(Q3Weapons::Get(w).MaxAmmo, P2->Ammo[w] + FMath::Max(1, Q3Weapons::Get(w).BoxAmmo / 6));
	}
	for (int32 F = 0; F < 2; F++)
	{
		if (FlagState[F] == 1)
		{
			AActor* C = FlagCarrier[F].Get(); const FUnit* Cu = nullptr; for (const FUnit& X : U) if (X.A == C) Cu = &X;
			if (!Cu) DropFlagOf(C ? C : (Players.Num() ? Players[0] : nullptr));
			else FlagPos[F] = Cu->Pos - FVector(0, 0, 100.f) - FRotator(0, Cu->Facing, 0).Vector() * 55.f;
		}
		for (FUnit& Q : U)
		{
			if (FlagState[F] == 1 && Q.Team != F) continue;
			if (FVector::Dist2D(Q.Pos, FlagPos[F]) > 180.f || FMath::Abs(Q.Pos.Z - 88.f - FlagPos[F].Z) > 220.f) continue;
			if (Q.Team == F)
			{
				if (FlagState[F] == 2) { ReturnFlag(F); Announce(FString::Printf(TEXT("%s returned the %s flag"), *Q.Name, Q3Team::Name(F))); }
				else if (FlagState[F] == 0 && *Q.HasFlag)
				{
					const int32 Enemy = 1 - Q.Team; *Q.HasFlag = false; ReturnFlag(Enemy); TeamScore[Q.Team]++;
					Announce(FString::Printf(TEXT("%s captured the %s flag!  %s scores"), *Q.Name, Q3Team::Name(Enemy), Q3Team::Name(Q.Team)));
				}
			}
			else if (FlagState[F] != 1 && !*Q.HasFlag)
			{
				FlagState[F] = 1; FlagCarrier[F] = Q.A; *Q.HasFlag = true;
				Announce(FString::Printf(TEXT("%s took the %s flag!"), *Q.Name, Q3Team::Name(F)));
			}
		}
		if (FlagState[F] == 2 && Now >= FlagReturnAt[F]) { ReturnFlag(F); Announce(FString::Printf(TEXT("The %s flag returned to its base"), Q3Team::Name(F))); }
		if (Flags[F]) Flags[F]->Target = FlagPos[F];
	}
	const int32 W = TeamScore[0] >= CapLimit ? 0 : TeamScore[1] >= CapLimit ? 1 : MatchLeft <= 0.f ? (TeamScore[0] > TeamScore[1] ? 0 : TeamScore[1] > TeamScore[0] ? 1 : 2) : -1;
	if (W >= 0) { bMatchOver = true; Winner = W; OverText = W == 2 ? TEXT("Time up - a draw") : FString::Printf(TEXT("%s wins!"), Q3Team::Name(W)); Announce(OverText); }
}

// ------------------------------------------------------------------ the bots' map: a flow field per goal cell, shared by everyone heading for the same place
const TArray<int16>& AQ3GameMode::BotField(int32 CX, int32 CY)
{
	const int32 S = Lvl.Size, Key = CY * S + CX;
	if (const TArray<int16>* F = BotFields.Find(Key)) return *F;
	if (BotFields.Num() > 80) BotFields.Reset();
	TArray<int16>& F = BotFields.Add(Key); F.Init(-1, S * S);
	if (!BotWalk(CX, CY)) return F;
	TArray<FIntPoint> Q; Q.Add(FIntPoint(CX, CY)); F[Key] = 0;
	for (int32 H = 0; H < Q.Num(); H++)
	{
		const FIntPoint C = Q[H];
		for (int32 dy = -1; dy <= 1; dy++) for (int32 dx = -1; dx <= 1; dx++)
		{
			if (!dx && !dy) continue;
			const int32 NX = C.X + dx, NY = C.Y + dy;
			if (!BotWalk(NX, NY) || F[NY * S + NX] >= 0) continue;
			if (dx && dy && (!BotWalk(C.X + dx, C.Y) || !BotWalk(C.X, C.Y + dy))) continue;           // no cutting corners
			F[NY * S + NX] = F[C.Y * S + C.X] + 1; Q.Add(FIntPoint(NX, NY));
		}
	}
	return F;
}

bool AQ3GameMode::BotSpotUsable(const FVector& C, const FVector& Home)
{
	int32 HX, HY, CX, CY; Q3::WorldToCell(Home, HX, HY); Q3::WorldToCell(C, CX, CY);
	if (!BotWalk(CX, CY)) return false;
	const TArray<int16>& F = BotField(HX, HY); const int16 V = F[CY * Lvl.Size + CX];
	return V >= 0 && V < 7;
}

FVector AQ3GameMode::BotPathDir(const FVector& From, const FVector& Goal)
{
	const int32 S = Lvl.Size; int32 PX, PY, GX, GY; Q3::WorldToCell(From, PX, PY); Q3::WorldToCell(Goal, GX, GY);
	PX = FMath::Clamp(PX, 0, S - 1); PY = FMath::Clamp(PY, 0, S - 1); GX = FMath::Clamp(GX, 0, S - 1); GY = FMath::Clamp(GY, 0, S - 1);
	FVector Flat = Goal - From; Flat.Z = 0.f;
	if (PX == GX && PY == GY) return Flat.GetSafeNormal();
	const TArray<int16>& F = BotField(GX, GY);
	if (F[PY * S + PX] < 0) return Flat.GetSafeNormal();                                              // no way there from here: head for the goal anyway
	FIntPoint Cur(PX, PY), First = Cur, Second = Cur;
	for (int32 Step = 0; Step < 2; Step++)
	{
		int32 Best = F[Cur.Y * S + Cur.X]; FIntPoint Nx = Cur;
		for (int32 dy = -1; dy <= 1; dy++) for (int32 dx = -1; dx <= 1; dx++)
		{
			if (!dx && !dy) continue;
			const int32 NX = Cur.X + dx, NY = Cur.Y + dy;
			if (!BotWalk(NX, NY) || F[NY * S + NX] < 0 || F[NY * S + NX] >= Best) continue;
			if (dx && dy && (!BotWalk(Cur.X + dx, Cur.Y) || !BotWalk(Cur.X, Cur.Y + dy))) continue;
			Best = F[NY * S + NX]; Nx = FIntPoint(NX, NY);
		}
		(Step == 0 ? First : Second) = Nx; Cur = Nx; if (Cur.X == GX && Cur.Y == GY) break;
	}
	auto Clear = [&](const FVector& A, const FVector& B)
	{
		FVector D = B - A; D.Z = 0.f; const float Len = D.Size(); if (Len < 1.f) return true;
		const int32 N = FMath::CeilToInt(Len / 120.f);
		for (int32 i = 1; i <= N; i++)
		{
			const FVector P = A + D * ((float)i / N); int32 X, Y;
			for (const FVector2D& O : { FVector2D(0, 0), FVector2D(50, 0), FVector2D(-50, 0), FVector2D(0, 50), FVector2D(0, -50) }) { Q3::WorldToCell(P + FVector(O.X, O.Y, 0), X, Y); if (!BotWalk(X, Y)) return false; }
		}
		return true;
	};
	const FVector W1 = Q3::CellCentre(First.X, First.Y), W2 = Q3::CellCentre(Second.X, Second.Y);
	FVector Aim = W1;
	if (Second != First && Clear(From, W2)) Aim = W2;
	if (Cur.X == GX && Cur.Y == GY && Clear(From, Goal)) Aim = Goal;
	FVector D = Aim - From; D.Z = 0.f; return D.GetSafeNormal();
}
