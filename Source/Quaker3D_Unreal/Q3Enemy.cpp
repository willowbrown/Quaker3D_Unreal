#include "Q3Enemy.h"
#include "Q3Common.h"
#include "Q3Level.h"
#include "Q3Player.h"
#include "Q3GameMode.h"
#include "Q3Fx.h"
#include "Q3Sfx.h"
#include "Q3Rocket.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"

using namespace Q3;
static TArray<TWeakObjectPtr<AQ3Enemy>> GCorpses;

AQ3Enemy::AQ3Enemy()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(55.f, 115.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bRunPhysicsWithNoController = true; M->bOrientRotationToMovement = false;
	M->MaxWalkSpeed = 300.f; M->GravityScale = 1.4f;
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(20.f); SetNetCullDistanceSquared(4.0e10f);
}

void AQ3Enemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3Enemy, NetType); DOREPLIFETIME(AQ3Enemy, NetLevel); DOREPLIFETIME(AQ3Enemy, NetDiff);
	DOREPLIFETIME(AQ3Enemy, Health); DOREPLIFETIME(AQ3Enemy, MaxHealth); DOREPLIFETIME(AQ3Enemy, bDead);
}
void AQ3Enemy::OnRep_Look() { if (!Model) Configure(); }
void AQ3Enemy::OnRep_Dead() { if (bDead) DeathLook(); }
void AQ3Enemy::DeathLook()
{
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	Flash(false);
	for (UStaticMeshComponent* S : Parts) if (S && FMath::FRand() < .45f) S->SetVisibility(false);        // some parts flew off as gibs
}

// ------------------------------------------------------------------ the models (Unity units: 1 = 100 cm, model-local)
void AQ3Enemy::Humanoid(const FLinearColor& Skin)
{
	const bool bBossT = Type == EQ3Type::Boss, Undead = Type == EQ3Type::Undead;
	const FLinearColor Cloth(.22f, .26f, .15f), Helm(.2f, .24f, .17f), Grey(.52f, .6f, .5f), Dark = Skin * .55f, Light = FMath::Lerp(Skin, FLinearColor::White, .25f);
	const FLinearColor Bone(.92f, .87f, .72f), Metal(.18f, .18f, .2f);
	const FLinearColor Eye = Glow(Undead ? FLinearColor(.35f, 1.f, .2f) : bBossT ? FLinearColor(1.f, .35f, .05f) : FLinearColor(1.f, .9f, .1f));
	LegL = Pivot(this, Model, -.22f, -.35f, 0); LegR = Pivot(this, Model, .22f, -.35f, 0);
	for (USceneComponent* Lg : { LegL, LegR })
	{
		Prim(this, Lg, 3, 0, -.4f, 0, .3f, .42f, .3f, Undead ? Cloth : Dark);
		Prim(this, Lg, 0, 0, -.78f, .08f, .32f, .14f, .46f, Dark);
		if (Undead) Prim(this, Lg, 0, 0, -.78f, .08f, .34f, .16f, .48f, Metal);
		else for (int32 i = -1; i <= 1; i++) Cone(this, Lg, i * .1f, -.8f, .3f, 90, 0, 0, .035f, .14f, Bone);
	}
	Prim(this, Model, 0, 0, -.28f, 0, .6f, .25f, .4f, Dark);                                  // pelvis
	if (Undead)
	{
		Prim(this, Model, 0, 0, .25f, 0, .8f, .78f, .46f, Cloth);
		Prim(this, Model, 0, 0, .12f, 0, .84f, .06f, .5f, Metal);
		for (int32 i = 0; i < 4; i++) Prim(this, Model, 3, -.2f, .42f - i * .12f, .24f, .05f, .24f, .05f, Bone, 0, 0, 90);
		Prim(this, Model, 0, -.2f, .3f, .235f, .34f, .5f, .03f, Dark);
		Prim(this, Model, 0, .18f, .3f, .27f, .3f, .45f, .06f, Metal);
	}
	else
	{
		Prim(this, Model, 1, 0, .2f, 0, .9f, 1.f, .65f, Skin);
		Prim(this, Model, 1, 0, -.05f, .12f, .7f, .5f, .5f, Light);
		for (int32 i = 0; i < 3; i++) Cone(this, Model, 0, .7f - i * .35f, -.28f - i * .02f, -62, 0, 0, .07f, .32f, Dark);
	}
	if (Undead)                                                                                   // head
	{
		Prim(this, Model, 1, 0, .98f, .04f, .5f, .55f, .52f, Grey);
		Prim(this, Model, 1, 0, 1.17f, 0, .64f, .38f, .64f, Helm);
		Prim(this, Model, 0, 0, 1.06f, .03f, .62f, .05f, .6f, Helm);
		Prim(this, Model, 1, -.12f, .99f, .25f, .12f, .1f, .08f, Eye); Prim(this, Model, 1, .12f, .99f, .25f, .1f, .08f, .08f, Eye);
		Prim(this, Model, 0, 0, .83f, .26f, .22f, .09f, .05f, Dark);
		for (int32 i = -2; i <= 2; i++) Cone(this, Model, i * .045f, .86f, .285f, 180, 0, 0, .018f, .06f, Bone);
	}
	else
	{
		Prim(this, Model, 1, 0, .98f, .05f, .52f, .5f, .5f, Skin);
		Prim(this, Model, 1, -.13f, 1.03f, .28f, .12f, .09f, .08f, Eye); Prim(this, Model, 1, .13f, 1.03f, .28f, .12f, .09f, .08f, Eye);
		for (int32 i = -2; i <= 2; i++) Cone(this, Model, i * .07f, .84f, .3f, 180, 0, 0, .028f, .09f, Bone);
		const float HL = bBossT ? .55f : .4f;
		Cone(this, Model, -.2f, 1.2f, 0, 0, 0, 25, .07f, HL, Bone); Cone(this, Model, .2f, 1.2f, 0, 0, 0, -25, .07f, HL, Bone);
		if (bBossT)
		{
			Cone(this, Model, -.28f, 1.1f, -.05f, 0, 0, 65, .06f, .38f, Bone); Cone(this, Model, .28f, 1.1f, -.05f, 0, 0, -65, .06f, .38f, Bone);
			Cone(this, Model, -.75f, .85f, 0, 0, 0, 50, .1f, .5f, Bone); Cone(this, Model, .75f, .85f, 0, 0, 0, -50, .1f, .5f, Bone);
			Prim(this, Model, 1, 0, .35f, .3f, .28f, .28f, .28f, Eye);
		}
	}
	ArmL = Pivot(this, Model, -.55f, .55f, 0); ArmR = Pivot(this, Model, .55f, .55f, 0);
	Prim(this, Model, 1, -.5f, .6f, 0, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? Metal : Dark);
	Prim(this, Model, 1, .5f, .6f, 0, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? Metal : Dark);
	for (USceneComponent* Ar : { ArmL, ArmR })
	{
		Prim(this, Ar, 3, 0, -.38f, 0, .2f, .38f, .2f, Undead ? Cloth : Skin);
		Prim(this, Ar, 1, 0, -.78f, 0, .22f, .22f, .22f, Undead ? Grey : Dark);
		if (!Undead) for (int32 i = -1; i <= 1; i++) Cone(this, Ar, i * .07f, -.88f, .05f, 180, 0, 0, .03f, .22f, Bone);
	}
	if (Undead)                                                                                   // minigun
	{
		Prim(this, ArmR, 0, 0, -.62f, 0, .3f, .55f, .3f, Metal);
		Prim(this, ArmR, 1, .02f, -.55f, -.3f, .4f, .4f, .4f, Dark);
		for (int32 i = 0; i < 6; i++) { const float A = i * PI / 3.f; Prim(this, ArmR, 2, FMath::Cos(A) * .09f, -1.2f, FMath::Sin(A) * .09f, .045f, .45f, .045f, i % 2 == 0 ? Metal : Dark); }
		Prim(this, ArmR, 2, 0, -1.2f, 0, .12f, .45f, .12f, Dark);
	}
}

void AQ3Enemy::BuildHound(const FLinearColor& Skin)
{
	const FLinearColor Dark = Skin * .55f, Light = FMath::Lerp(Skin, FLinearColor::White, .2f), Bone(.92f, .87f, .72f), Eye = Glow(FLinearColor(1.f, .15f, .1f));
	Prim(this, Model, 3, 0, -.15f, -.05f, .62f, .85f, .62f, Skin, 90, 0, 0);
	Prim(this, Model, 1, 0, -.05f, .45f, .7f, .7f, .6f, Light);
	Prim(this, Model, 1, 0, .02f, .88f, .5f, .5f, .5f, Skin);
	Prim(this, Model, 0, 0, -.06f, 1.2f, .3f, .2f, .45f, Skin);
	Prim(this, Model, 1, -.15f, .12f, 1.f, .1f, .08f, .08f, Eye); Prim(this, Model, 1, .15f, .12f, 1.f, .1f, .08f, .08f, Eye);
	Cone(this, Model, -.17f, .25f, .8f, -15, 0, 15, .07f, .3f, Dark); Cone(this, Model, .17f, .25f, .8f, -15, 0, -15, .07f, .3f, Dark);
	for (int32 i = -1; i <= 1; i += 2) Cone(this, Model, i * .1f, -.14f, 1.33f, 180, 0, 0, .025f, .1f, Bone);
	Jaw = Pivot(this, Model, 0, -.17f, .98f);
	Prim(this, Jaw, 0, 0, -.03f, .2f, .24f, .07f, .38f, Dark);
	for (int32 i = -1; i <= 1; i += 2) Cone(this, Jaw, i * .08f, 0, .36f, 0, 0, 0, .022f, .09f, Bone);
	for (float Z : { .5f, -.45f })
		for (float X : { -.28f, .28f })
		{
			USceneComponent* Lg = Pivot(this, Model, X, -.3f, Z); Legs4.Add(Lg);
			Prim(this, Lg, 3, 0, -.35f, 0, .2f, .36f, .2f, Dark);
			Prim(this, Lg, 0, 0, -.7f, .06f, .22f, .1f, .32f, Dark);
		}
	Tail = Pivot(this, Model, 0, .05f, -.8f);
	Cone(this, Tail, 0, 0, 0, -100, 0, 0, .1f, .8f, Dark);
	for (int32 i = 0; i < 5; i++) Cone(this, Model, 0, .24f, .6f - i * .28f, -12, 0, 0, .06f, .28f, Dark);
}

void AQ3Enemy::BuildFloater(const FLinearColor& Skin)
{
	const FLinearColor Dark = Skin * .55f, Bone(.92f, .87f, .72f), White(.95f, .95f, .9f), Iris = Glow(FLinearColor(1.f, .1f, .05f));
	Prim(this, Model, 1, 0, 0, 0, 1.5f, 1.4f, 1.5f, Skin);
	Prim(this, Model, 1, 0, .1f, .55f, .7f, .7f, .55f, White);
	Prim(this, Model, 1, 0, .1f, .78f, .34f, .34f, .2f, Iris);
	Prim(this, Model, 1, 0, .1f, .88f, .14f, .22f, .1f, FLinearColor::Black);
	Jaw = Pivot(this, Model, 0, -.3f, .35f);
	Prim(this, Jaw, 1, 0, -.12f, .15f, 1.f, .25f, .8f, Dark);
	for (int32 i = -3; i <= 3; i++) Cone(this, Jaw, i * .12f, -.02f, .45f, 0, 0, 0, .04f, .2f, Bone);
	for (int32 i = -3; i <= 3; i++) Cone(this, Model, i * .1f, -.3f, .6f, 180, 0, 0, .03f, .13f, Bone);
	Cone(this, Model, -.3f, .65f, .1f, 0, 0, 20, .1f, .5f, Bone); Cone(this, Model, .3f, .65f, .1f, 0, 0, -20, .1f, .5f, Bone);
	for (int32 i = 1; i < 7; i++) { const float A = (i * 45.f + 22.f) * PI / 180.f; Cone(this, Model, FMath::Sin(A) * .72f, .05f, FMath::Cos(A) * .72f, 90, i * 45.f + 22.f, 0, .09f, .38f, Dark); }
	for (int32 i = 0; i < 4; i++) { const float A = i * PI / 2 + .4f; Prim(this, Model, 3, FMath::Cos(A) * .3f, -.85f, FMath::Sin(A) * .3f, .12f, .3f, .12f, Dark); }
}

void AQ3Enemy::Build(const FLinearColor& Skin)
{
	Model = Pivot(this, GetCapsuleComponent(), 0, 0, 0);
	Model->SetRelativeScale3D(FVector(Sc));
	if (Type == EQ3Type::Hound) { Model->SetRelativeLocation(U2V(0, -.1f * 0.f, 0)); BuildHound(Skin); }
	else if (Type == EQ3Type::Floater) { Model->SetRelativeLocation(U2V(0, .35f * Sc, 0)); BuildFloater(Skin); }
	else { Model->SetRelativeLocation(U2V(0, .1f * Sc, 0)); Humanoid(Skin); }
	ModelBase = Model->GetRelativeLocation();
	TArray<UStaticMeshComponent*> All; GetComponents<UStaticMeshComponent>(All);
	for (UStaticMeshComponent* S : All) { Parts.Add(S); OrigMats.Add(S->GetMaterial(0)); }
}

void AQ3Enemy::Setup(int32 Level, int32 Diff, EQ3Type InType) { NetLevel = Level; NetDiff = Diff; NetType = (int32)InType; Configure(); }

void AQ3Enemy::Configure()
{
	const int32 Level = NetLevel, Diff = NetDiff; const EQ3Type InType = (EQ3Type)NetType;
	Type = InType; bBoss = Type == EQ3Type::Boss;
	Sc = bBoss ? FMath::Min(3.4f, 2.3f + .45f * (Level / 4)) : Type == EQ3Type::Undead ? 1.6f : 1.f;
	const float Hue = FMath::Fmod(Level * .05f, 1.f);
	FLinearColor Skin;
	switch (Type)
	{
	case EQ3Type::Grunt: Skin = FLinearColor::MakeFromHSV8((uint8)(FMath::Fmod(.02f + Hue, 1.f) * 255), 190, 180); break;
	case EQ3Type::Hound: Skin = FLinearColor::MakeFromHSV8((uint8)(FMath::Fmod(.08f + Hue, 1.f) * 255), 128, 97); break;
	case EQ3Type::Floater: Skin = FLinearColor::MakeFromHSV8((uint8)(FMath::Fmod(.75f + Hue, 1.f) * 255), 153, 153); break;
	case EQ3Type::Undead: Skin = FLinearColor(.45f, .55f, .4f); break;
	default: Skin = FLinearColor::MakeFromHSV8((uint8)(.78f * 255), 204, 107); break;
	}
	GibColor = Skin;
	// stats
	const float Spd = Type == EQ3Type::Hound ? 1.35f : Type == EQ3Type::Floater ? .85f : Type == EQ3Type::Undead ? .8f : 1.f;
	MaxHealth = (bBoss ? Q3Levels::BossHp(Level) : Q3Levels::EnemyHp(Level)) * Q3Levels::HpMul(Diff) * (Type == EQ3Type::Hound ? .7f : Type == EQ3Type::Undead ? 1.5f : 1.f);
	Speed = Q3Levels::EnemySpeed(Level) * 100.f * Q3Levels::SpeedMul(Diff) * (bBoss ? .75f : Spd);
	const float DM = Q3Levels::DamageMul(Diff) * (bBoss ? 1.8f : 1.f);
	DmgLo = FMath::Max(1, FMath::RoundToInt(Q3Levels::DmgMin(Level) * DM)); DmgHi = FMath::Max(DmgLo + 1, FMath::RoundToInt(Q3Levels::DmgMax(Level) * DM));
	BodyR = bBoss ? FMath::Min(150.f, 48.f * Sc) : Type == EQ3Type::Undead ? 85.f : 50.f;
	Reach = bBoss ? 150.f * Sc : Type == EQ3Type::Hound ? 240.f : 220.f;
	if (bBoss) MaxHealth *= (Level == Q3Levels::Count - 1 ? 5.f : 3.5f);
	if (Type == EQ3Type::Undead) { MaxHealth *= 1.6f; GunLo = FMath::Max(1, FMath::RoundToInt(DmgLo * .3f)); GunHi = FMath::Max(GunLo + 1, FMath::RoundToInt(DmgHi * .38f)); }
	if (HasAuthority()) { MaxHealth = FMath::RoundToFloat(MaxHealth); Health = MaxHealth; }

	float R = 55.f * Sc, HH = 115.f * Sc;
	if (Type == EQ3Type::Hound) { R = 60.f; HH = 80.f; } else if (Type == EQ3Type::Floater) { R = 85.f; HH = 95.f; }
	GetCapsuleComponent()->SetCapsuleSize(R, FMath::Max(R, HH));
	if (HasAuthority()) AddActorWorldOffset(FVector(0, 0, FMath::Max(R, HH) - 88.f));
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	if (Type == EQ3Type::Floater) { GetCharacterMovement()->SetMovementMode(MOVE_Flying); GetCharacterMovement()->GravityScale = 0.f; GetCharacterMovement()->BrakingDecelerationFlying = 2000.f; }
	Seed = FMath::FRand() * 10.f;
	Build(Skin);
}

// ------------------------------------------------------------------ animation
void AQ3Enemy::Flash(bool bOn)
{
	for (int32 i = 0; i < Parts.Num(); i++) if (Parts[i]) Parts[i]->SetMaterial(0, bOn ? Shared(FLinearColor(3.f, 3.f, 3.f)) : OrigMats[i]);
}

void AQ3Enemy::Animate(float Dt, bool bAtk)
{
	if (!Model) return;
	const float T = GetWorld()->GetTimeSeconds() + Seed;
	const float Sp = FMath::Min(GetVelocity().Size2D() / 100.f, 30.f);                                    // metres per second
	SpeedSm = FMath::Lerp(SpeedSm, Sp, FMath::Clamp(Dt * 8.f, 0.f, 1.f));
	Phase += SpeedSm * Dt * (Type == EQ3Type::Hound ? 2.4f : 1.7f);
	const float Amp = FMath::Clamp(SpeedSm / 2.5f, 0.f, 1.f);
	auto Pit = [](USceneComponent* C, float P, float Y = 0.f, float R = 0.f) { if (C) C->SetRelativeRotation(FRotator(P, Y, -R)); };
	switch (Type)
	{
	case EQ3Type::Grunt: case EQ3Type::Boss: case EQ3Type::Undead:
	{
		const float Sw = FMath::Sin(Phase) * 45.f * Amp;
		Pit(LegL, Sw); Pit(LegR, -Sw);
		if (Type == EQ3Type::Undead) { Pit(ArmR, -90.f); Pit(ArmL, -70.f, 0, 15.f); }
		else if (bAtk) { const float A = -75.f + FMath::Sin(T * 10.f) * 35.f; Pit(ArmL, A); Pit(ArmR, -A - 150.f); }
		else { Pit(ArmL, -Sw * .8f); Pit(ArmR, Sw * .8f); }
		Model->SetRelativeLocation(ModelBase + FVector(0, 0, FMath::Abs(FMath::Sin(Phase)) * 7.f * Amp * Sc));
		Model->SetRelativeRotation(FRotator(Amp * 8.f + (bAtk ? 12.f : 0.f), 0, 0));
		break;
	}
	case EQ3Type::Hound:
	{
		const float S = FMath::Sin(Phase) * 40.f * Amp;
		if (Legs4.Num() == 4) { Pit(Legs4[0], S); Pit(Legs4[1], -S); Pit(Legs4[2], -S); Pit(Legs4[3], S); }
		Pit(Tail, -30.f, FMath::Sin(T * 6.f) * 30.f);
		Pit(Jaw, bAtk ? 22.f + FMath::Sin(T * 12.f) * 14.f : 3.f);
		Model->SetRelativeLocation(ModelBase + FVector(0, 0, FMath::Abs(FMath::Sin(Phase * 2.f)) * 6.f * Amp));
		Model->SetRelativeRotation(FRotator(bAtk ? -8.f : 0.f, 0, 0));
		break;
	}
	case EQ3Type::Floater:
		Model->SetRelativeLocation(ModelBase + FVector(0, 0, FMath::Sin(T * 2.f) * 20.f));
		Model->SetRelativeRotation(FRotator(Amp * 12.f, 0, -FMath::Sin(T * 1.3f) * 4.f));
		Pit(Jaw, bAtk ? 28.f + FMath::Sin(T * 11.f) * 12.f : 6.f);
		break;
	default: break;
	}
}

// ------------------------------------------------------------------ behaviour
void AQ3Enemy::Tick(float Dt)
{
	Super::Tick(Dt);
	if (FlashT > 0.f) { FlashT -= Dt; if (FlashT <= 0.f) Flash(false); }
	if (bDead)
	{
		DieT += Dt;
		const float K = FMath::Clamp(DieT / .35f, 0.f, 1.f);
		if (Model && K < 1.f) SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 90.f * K));       // topple onto the side
		return;
	}
	static const bool bFreeze = FParse::Param(FCommandLine::Get(), TEXT("freeze"));
	if (bFreeze) { Animate(Dt, false); return; }
	if (!HasAuthority()) { Animate(Dt, false); return; }                                                    // the server thinks, everybody else just shows it
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (!GM) return;
	// the nearest living player, preferring one on this floor
	AQ3Player* Pl = nullptr; float Best = FLT_MAX;
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D2 = FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) + (FMath::Abs(It->GetActorLocation().Z - GetActorLocation().Z) > 280.f ? 250000.f : 0.f);
		if (D2 < Best) { Best = D2; Pl = *It; }
	}
	if (!Pl) { Animate(Dt, false); return; }

	const FVector Me = GetActorLocation(), Tgt = Pl->GetActorLocation();
	const float D = FVector::Dist2D(Me, Tgt);
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3See), true, this); P.AddIgnoredActor(Pl);
	const bool bSameFloor = FMath::Abs(Tgt.Z - Me.Z) < 280.f || Type == EQ3Type::Floater;
	const bool LOS = !GetWorld()->LineTraceTestByChannel(Me + FVector(0, 0, 30), Tgt, ECC_Visibility, P);
	if (!bAware) { if ((LOS && D < 2200.f) || D < 400.f) bAware = true; else { Animate(Dt, false); return; } }
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bEnraged = bBoss && Health < MaxHealth * .4f;

	FVector Dir = (LOS && bSameFloor) ? (Tgt - Me).GetSafeNormal2D() : GM->FlowDir(Me);
	if (Type == EQ3Type::Floater)                                                                      // hovers about eye height above the floor it is over
	{
		const float FloorZ = (Me.Z > Q3::UpZ * .5f) ? Q3::UpZ : 0.f;
		AddMovementInput(FVector(0, 0, FMath::Clamp((FloorZ + 150.f - Me.Z) * .02f, -1.f, 1.f)), 1.f);
	}
	float Stop = bBoss ? 300.f * Sc : (Type == EQ3Type::Undead ? 1300.f : 120.f);
	bool bRangedHold = false;
	if (bBoss && bSameFloor && LOS) BossAttacks(Pl, D);
	if (Type == EQ3Type::Undead && bSameFloor && LOS && D < 3200.f) { Minigun(Pl); if (D < 1300.f) bRangedHold = true; }

	const float Boost = bEnraged ? 1.35f : 1.f;
	GetCharacterMovement()->MaxWalkSpeed = Speed * Boost;
	if (!bRangedHold && (D > Reach * .8f || !LOS || !bSameFloor) && !Dir.IsNearlyZero()) AddMovementInput(Dir, 1.f);
	if (!Dir.IsNearlyZero() || LOS)
	{
		const FVector Face = (LOS && bSameFloor) ? (Tgt - Me).GetSafeNormal2D() : Dir;
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Face.Rotation().Yaw, 0.f), Dt, 9.f));
	}

	AtkT -= Dt;
	bool bAtk = false;
	if (bSameFloor && D <= Reach && FMath::Abs(Tgt.Z - Me.Z) < 250.f * Sc)
	{
		bAtk = true;
		if (AtkT <= 0.f && Type != EQ3Type::Undead)
		{
			AtkT = bBoss ? 1.2f : .9f;
			UGameplayStatics::ApplyDamage(Pl, (float)FMath::RandRange(DmgLo, DmgHi), nullptr, this, nullptr);
		}
	}
	Animate(Dt, bAtk);
}

void AQ3Enemy::BossAttacks(AQ3Player* Pl, float D)
{
	const float T = GetWorld()->GetTimeSeconds(), Rage = (Health < MaxHealth * .4f) ? .6f : 1.f;
	if (!bRoared && D < 3400.f) Q3Sfx::Play(GetWorld(), Q3Sfx::Death, GetActorLocation(), 1.f);
	if (!bRoared && D < 3400.f) { bRoared = true; NextSlam = T + 2.5f; NextBall = T + 1.6f; Q3Fx::Shake(GetWorld(), GetActorLocation(), 8.f); }
	if (!bRoared) return;
	if (T >= NextSlam && D < 800.f + Sc * 160.f)                                                           // the ground stomp
	{
		NextSlam = T + 5.5f * Rage;
		const FVector At = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 10.f);
		Q3Fx::Blast(GetWorld(), At, 500.f + Sc * 160.f, FLinearColor(1.f, .45f, .1f), .5f);
		Q3Sfx::Play(GetWorld(), Q3Sfx::Explosion, At, 1.f);
		Q3Fx::Shake(GetWorld(), At, 14.f);
		const float R = 800.f + Sc * 160.f;
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
		{
			if (It->bDead || FMath::Abs(It->GetActorLocation().Z - GetActorLocation().Z) > 320.f) continue;
			const float Dd = FVector::Dist2D(It->GetActorLocation(), At); if (Dd > R) continue;
			UGameplayStatics::ApplyDamage(*It, FMath::RandRange(DmgHi * 1.1f, DmgHi * 1.7f) * (1.f - .6f * Dd / R), nullptr, this, nullptr);
		}
		return;
	}
	if (BallsLeft > 0)                                                                                    // a volley of three fireballs
	{
		if (T < BallAt) return;
		BallsLeft--; BallAt = T + .35f;
		const FVector From = GetActorLocation() + FVector(0, 0, 50.f * Sc) + GetActorForwardVector() * 150.f * Sc, Aim = Pl->GetActorLocation();
		bool bHit = FMath::FRand() < .65f; FVector To = bHit ? Aim : Aim + FMath::VRand() * 260.f;
		FHitResult H; FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Ball), true, this); P.AddIgnoredActor(Pl);
		if (GetWorld()->LineTraceSingleByChannel(H, From, Aim, ECC_Visibility, P)) { To = H.ImpactPoint; bHit = false; }
		DrawDebugLine(GetWorld(), From, To, FColor(255, 120, 20), false, .25f, 0, 14.f);
		Q3Fx::Blast(GetWorld(), To, 120.f, FLinearColor(1.f, .45f, .1f), .35f);
		if (bHit) UGameplayStatics::ApplyDamage(Pl, (float)FMath::RandRange(DmgLo, DmgHi), nullptr, this, nullptr);
	}
	else if (T >= NextBall && D > 700.f && D < 3600.f) { BallsLeft = 3; BallAt = T; NextBall = T + 4.2f * Rage; }
}

// Undead soldiers: a spin-up, a long burst from the minigun, then a short rest. About half the rounds find you.
void AQ3Enemy::Minigun(AQ3Player* Pl)
{
	const float T = GetWorld()->GetTimeSeconds();
	if (T < RestUntil) return;
	if (BurstLeft <= 0) { BurstLeft = 18; NextShot = T + .45f; }
	if (T < NextShot) return;
	NextShot = T + .085f; BurstLeft--;
	if (BurstLeft <= 0) RestUntil = T + 1.3f;
	const FVector From = GetActorLocation() + FVector(0, 0, 30.f * Sc) + GetActorForwardVector() * 120.f * Sc, Aim = Pl->GetActorLocation();
	bool bHit = FMath::FRand() < .5f; FVector To = bHit ? Aim : Aim + FMath::VRand() * 180.f;
	FHitResult H; FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Gun), true, this); P.AddIgnoredActor(Pl);
	if (GetWorld()->LineTraceSingleByChannel(H, From, Aim, ECC_Visibility, P)) { To = H.ImpactPoint; bHit = false; }
	Q3Sfx::Play(GetWorld(), Q3Sfx::Minigun, From, .6f);
	DrawDebugLine(GetWorld(), From, To, FColor(255, 220, 90), false, .06f, 0, 2.5f);
	if (bHit) UGameplayStatics::ApplyDamage(Pl, (float)FMath::RandRange(GunLo, GunHi), nullptr, this, nullptr);
}

float AQ3Enemy::TakeDamage(float Dmg, const FDamageEvent& Ev, AController* By, AActor* Causer)
{
	if (bDead || Dmg <= 0.f) return 0.f;
	Health -= Dmg; bAware = true;
	Flash(true); FlashT = .1f;
	Q3Fx::Blood(GetWorld(), GetActorLocation(), (GetActorLocation() - (Causer ? Causer->GetActorLocation() : GetActorLocation() - FVector::UpVector)).GetSafeNormal(), FMath::Clamp(FMath::RoundToInt(Dmg / 6.f), 2, 14), 450.f);
	if (Health <= 0.f) Die();
	return Dmg;
}

void AQ3Enemy::Die()
{
	bDead = true;
	if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->EnemyDied();
	DeathLook();
	Q3Sfx::Play(GetWorld(), Q3Sfx::Death, GetActorLocation(), bBoss ? 1.f : .8f);
	Q3Fx::Gibs(GetWorld(), GetActorLocation(), GibColor, bBoss ? Sc * 1.2f : 1.f);
	GCorpses.RemoveAll([](const TWeakObjectPtr<AQ3Enemy>& E) { return !E.IsValid(); });
	GCorpses.Add(this);
	while (GCorpses.Num() > 36) { if (GCorpses[0].IsValid()) GCorpses[0]->Destroy(); GCorpses.RemoveAt(0); }
	SetLifeSpan(60.f);
}
