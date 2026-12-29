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
	// the body melts away and leaves a bubbling puddle on the floor below it (this runs on every machine)
	SetActorHiddenInGame(true);
	FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(Q3Puddle), false, this);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) Q.AddIgnoredActor(*It);           // the floor, not the head of whoever stands below
	if (GetNetMode() != NM_DedicatedServer && GetWorld()->LineTraceSingleByChannel(H, GetActorLocation(), GetActorLocation() - FVector(0, 0, 1500.f), ECC_WorldStatic, Q))
		if (AQ3Puddle* Pool = GetWorld()->SpawnActor<AQ3Puddle>(H.ImpactPoint, FRotator::ZeroRotator))
			Pool->Init(bBoss ? 190.f : 80.f, FMath::Lerp(FLinearColor(.22f, .004f, .004f), GibColor, .2f));
}

// ------------------------------------------------------------------ the models (Unity units: 1 = 100 cm, model-local)
void AQ3Enemy::Humanoid(const FLinearColor& Skin)
{
	const bool bBossT = Type == EQ3Type::Boss, Undead = Type == EQ3Type::Undead;
	const FLinearColor Cloth(.22f, .26f, .15f), Helm(.2f, .24f, .17f), Grey(.52f, .6f, .5f), Dark = Skin * .55f, Light = FMath::Lerp(Skin, FLinearColor::White, .25f);
	const FLinearColor Bone(.92f, .87f, .72f), Metal(.18f, .18f, .2f);
	const FLinearColor Vein(.32f, .05f, .07f), Blood(.3f, .02f, .02f), Leather(.1f, .065f, .04f), Black(.015f, .015f, .02f), Rust(.28f, .17f, .1f), BrassC(.6f, .42f, .12f), Tongue(.5f, .08f, .1f);
	const FLinearColor Eye = Glow(Undead ? FLinearColor(.35f, 1.f, .2f) : bBossT ? FLinearColor(1.f, .35f, .05f) : FLinearColor(1.f, .9f, .1f));
	LegL = Pivot(this, Model, -.22f, -.35f, 0); LegR = Pivot(this, Model, .22f, -.35f, 0);
	for (USceneComponent* Lg : { LegL, LegR })
	{
		Prim(this, Lg, 3, 0, -.4f, 0, .3f, .42f, .3f, Undead ? Cloth : Dark);
		Prim(this, Lg, 0, 0, -.78f, .08f, .32f, .14f, .46f, Dark);
		if (Undead) Prim(this, Lg, 0, 0, -.78f, .08f, .34f, .16f, .48f, Metal);
		else for (int32 i = -1; i <= 1; i++) Cone(this, Lg, i * .1f, -.8f, .3f, 90, 0, 0, .035f, .14f, Bone);
		if (!Undead)
		{
			Prim(this, Lg, 1, 0, -.18f, .03f, .36f, .5f, .36f, Skin);                                  // thigh muscle
			Prim(this, Lg, 1, 0, -.4f, .1f, .24f, .2f, .2f, Light);                                     // knee
			Cone(this, Lg, 0, -.42f, .13f, 75, 0, 0, .05f, .2f, Bone);                                  // knee spike
			Prim(this, Lg, 1, 0, -.58f, -.05f, .26f, .3f, .26f, Skin);                                  // calf
			Prim(this, Lg, 3, 0, -.7f, 0, .3f, .05f, .3f, Rust);                                        // ankle band
			Prim(this, Lg, 0, 0, -.8f, .2f, .06f, .1f, .06f, Dark);                                     // toe
		}
		else
		{
			Prim(this, Lg, 1, 0, -.44f, .12f, .32f, .26f, .2f, Metal);                                  // knee pad
			Prim(this, Lg, 0, 0, -.62f, .02f, .33f, .3f, .32f, Leather);                                // boot shaft
			Prim(this, Lg, 0, 0, -.7f, .15f, .06f, .26f, .02f, Bone);                                   // laces
		}
	}
	Prim(this, Model, 0, 0, -.28f, 0, .6f, .25f, .4f, Dark);                                  // pelvis
	Prim(this, Model, 0, 0, -.08f, 0, .66f, .08f, .44f, Leather);                                 // belt
	Prim(this, Model, 0, 0, -.08f, .225f, .13f, .1f, .03f, BrassC);                                // buckle
	if (!Undead) for (int32 i = -1; i <= 1; i++) { Prim(this, Model, 0, i * .19f, -.38f, .21f, .16f, .34f, .025f, Leather, 6.f * i, 0, 0); Prim(this, Model, 0, i * .19f, -.36f, -.21f, .16f, .3f, .025f, Leather); }   // loincloth tatters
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
		for (int32 s = -1; s <= 1; s += 2)
		{
			Prim(this, Model, 1, s * .21f, .42f, .21f, .36f, .28f, .22f, Light);                         // pecs
			Prim(this, Model, 2, s * .1f, .66f, .2f, .045f, .17f, .045f, Bone, 0, 0, s * -72.f);           // collarbone
			Prim(this, Model, 1, s * .36f, .62f, -.05f, .3f, .24f, .26f, Skin);                           // trapezius and shoulder muscle
			Cone(this, Model, s * .62f, .84f, 0, 0, 0, -s * 32.f, .055f, .3f, Bone);                       // shoulder spike
			for (int32 r = 0; r < 3; r++) Prim(this, Model, 0, s * .07f, .2f - r * .1f, .3f, .12f, .075f, .04f, Light);   // abs
			for (int32 r = 0; r < 3; r++) Prim(this, Model, 2, s * .36f, .38f - r * .13f, .05f, .03f, .17f, .03f, Bone, 0, 0, s * 76.f);   // ribs showing at the sides
		}
		Prim(this, Model, 0, -.16f, .12f, .305f, .2f, .12f, .02f, Blood); Prim(this, Model, 0, .12f, .45f, .31f, .12f, .2f, .02f, Blood);   // gashes
		Prim(this, Model, 3, 0, .8f, .02f, .24f, .1f, .24f, Dark);                                     // neck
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
	if (!Undead)
	{
		Prim(this, Model, 0, 0, 1.08f, .25f, .5f, .07f, .1f, Dark);                                       // heavy brow
		Prim(this, Model, 0, 0, .95f, .3f, .08f, .08f, .08f, Dark);                                        // nose
		for (int32 s = -1; s <= 1; s += 2)
		{
			Prim(this, Model, 1, s * .13f, 1.03f, .24f, .18f, .15f, .1f, Black);                            // eye sockets
			Prim(this, Model, 1, s * .13f, 1.03f, .325f, .025f, .075f, .02f, Black);                        // slit pupils
			Prim(this, Model, 1, s * .2f, .92f, .2f, .15f, .1f, .1f, Light);                                // cheekbones
			Prim(this, Model, 1, s * .018f + s * .03f, .93f, .335f, .018f, .03f, .015f, Black);              // nostrils
			Cone(this, Model, s * .27f, 1.0f, -.02f, 0, 0, -s * 82.f, .05f, .22f, Skin);                    // pointed ears
		}
		for (int32 i = -2; i <= 2; i++) Cone(this, Model, i * .06f, .77f, .29f, 0, 0, 0, .022f, .07f, Bone);   // lower teeth
		Prim(this, Model, 0, 0, .8f, .24f, .14f, .03f, .1f, Tongue);                                        // tongue
		Prim(this, Model, 0, .17f, 1.2f, .12f, .02f, .24f, .02f, Blood);                                    // blood on the brow
	}
	else
	{
		for (int32 s = -1; s <= 1; s += 2)
		{
			Prim(this, Model, 1, s * .12f, .99f, .22f, .2f, .17f, .1f, Black);                              // empty sockets
			Prim(this, Model, 1, s * .27f, .66f, 0, .52f, .34f, .5f, Metal);                                // pauldrons
			Prim(this, Model, 0, s * .26f, 1.0f, .08f, .04f, .3f, .04f, Leather);                           // helmet strap
			Prim(this, Model, 0, s * .3f, .18f, .2f, .04f, .7f, .03f, Leather, 0, 0, s * 8.f);              // braces over the shoulders
		}
		Prim(this, Model, 0, 0, .93f, .27f, .06f, .1f, .03f, Black);                                        // nose hole
		Prim(this, Model, 0, 0, .46f, .2f, .74f, .46f, .1f, Metal);                                        // breastplate
		Prim(this, Model, 0, 0, .18f, .24f, .6f, .12f, .06f, Rust);                                        // lower plate
		Prim(this, Model, 0, 0, .3f, -.36f, .5f, .62f, .24f, Metal);                                       // backpack
		Prim(this, Model, 2, -.14f, .3f, -.5f, .2f, .22f, .2f, Rust);                                      // ammunition drum
		for (int32 i = 0; i < 9; i++) Prim(this, Model, 2, -.3f + i * .07f, .64f - i * .085f, .325f, .036f, .08f, .036f, BrassC, 0, 0, 34.f);   // bandolier
		for (int32 i = -2; i <= 2; i++) Prim(this, Model, 0, i * .15f, -.42f, .24f, .12f, .36f, .02f, FLinearColor(.14f, .17f, .1f), 4.f * i, 0, 0);   // ragged cloth
		Prim(this, Model, 0, .3f, .1f, .26f, .12f, .14f, .1f, Rust);                                       // pouch
	}
	ArmL = Pivot(this, Model, -.55f, .55f, 0); ArmR = Pivot(this, Model, .55f, .55f, 0);
	Prim(this, Model, 1, -.5f, .6f, 0, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? Metal : Dark);
	Prim(this, Model, 1, .5f, .6f, 0, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? .32f : .3f, Undead ? Metal : Dark);
	for (USceneComponent* Ar : { ArmL, ArmR })
	{
		Prim(this, Ar, 3, 0, -.38f, 0, .2f, .38f, .2f, Undead ? Cloth : Skin);
		Prim(this, Ar, 1, 0, -.78f, 0, .22f, .22f, .22f, Undead ? Grey : Dark);
		if (!Undead) for (int32 i = -1; i <= 1; i++) Cone(this, Ar, i * .07f, -.88f, .05f, 180, 0, 0, .03f, .22f, Bone);
		const float Sd = Ar == ArmL ? -1.f : 1.f;
		if (!Undead)
		{
			Prim(this, Ar, 1, 0, -.2f, 0, .27f, .32f, .27f, Skin);                                    // bicep
			Cone(this, Ar, 0, -.38f, -.1f, -80, 0, 0, .05f, .22f, Bone);                              // elbow spike
			Prim(this, Ar, 2, Sd * .07f, -.5f, .08f, .014f, .12f, .014f, Vein); Prim(this, Ar, 2, -Sd * .05f, -.55f, .08f, .012f, .1f, .012f, Vein);   // veins
			Prim(this, Ar, 3, 0, -.64f, 0, .24f, .07f, .24f, Rust);                                    // iron bracer
			Prim(this, Ar, 0, 0, -.85f, .02f, .16f, .1f, .14f, Dark);                                  // hand
			Prim(this, Ar, 0, Sd * -.11f, -.84f, .06f, .05f, .12f, .05f, Dark, 0, 0, Sd * 25.f);        // thumb
		}
		else
		{
			Prim(this, Ar, 3, 0, -.6f, 0, .25f, .06f, .25f, Leather);                                  // strapped cuff
			Prim(this, Ar, 0, 0, -.2f, .0f, .08f, .3f, .24f, Metal);                                   // armour plate on the upper arm
			Prim(this, Ar, 0, Sd * .05f, -.45f, .1f, .08f, .2f, .02f, Blood);                         // torn flesh
		}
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
	const FLinearColor Black(.015f, .015f, .02f), Blood(.3f, .02f, .02f), Gum(.45f, .08f, .1f), Claw(.12f, .1f, .08f), Vein(.3f, .05f, .07f), Scar(.5f, .3f, .28f);
	for (int32 s = -1; s <= 1; s += 2)
	{
		Prim(this, Model, 1, s * .13f, .1f, .96f, .17f, .14f, .1f, Black);                                  // eye sockets
		Prim(this, Model, 0, s * .13f, .2f, .97f, .2f, .04f, .1f, Dark, -14.f, 0, s * 14.f);                // angry brow ridge
		Prim(this, Model, 1, s * .06f, .02f, 1.33f, .04f, .04f, .03f, Black);                                // nostrils
		Prim(this, Model, 1, s * .24f, .1f, 1.1f, .08f, .1f, .12f, Light);                                  // cheek muscle
		Prim(this, Model, 1, s * .36f, -.03f, .5f, .3f, .55f, .55f, Skin);                                  // shoulder muscle
		Prim(this, Model, 1, s * .3f, -.05f, -.5f, .36f, .56f, .62f, Skin);                                 // haunch
		for (int32 r = 0; r < 5; r++) Prim(this, Model, 2, s * .33f, -.02f, .35f - r * .17f, .03f, .3f, .03f, Bone, 0, 0, s * 78.f);   // ribs under thin hide
		for (int32 r = 0; r < 4; r++) Prim(this, Model, 2, s * .22f, .02f, .24f - r * .16f, .012f, .1f, .012f, Vein, 0, 0, s * 40.f);  // veins
	}
	for (int32 i = 0; i < 8; i++) Cone(this, Model, 0, .27f - i * .008f, .62f - i * .21f, -8, 0, 0, .035f, .14f, Bone);   // spine ridge
	Prim(this, Model, 0, .12f, .06f, .2f, .02f, .24f, .02f, Scar, 0, 0, 20.f); Prim(this, Model, 0, -.15f, .02f, -.3f, .02f, .3f, .02f, Scar, 0, 0, -15.f);   // old scars
	Prim(this, Model, 0, -.1f, -.03f, .1f, .2f, .12f, .02f, Blood);                                         // open wound
	Prim(this, Model, 0, .05f, -.12f, 1.28f, .22f, .02f, .12f, Gum);                                        // lips
	Prim(this, Jaw, 0, 0, .05f, .2f, .2f, .03f, .3f, Gum);                                                    // lower gum
	Prim(this, Jaw, 0, 0, .03f, .12f, .12f, .03f, .16f, Gum, 0, 0, 0);                                       // tongue
	for (int32 i = -2; i <= 2; i++) Cone(this, Jaw, i * .04f, .0f, .3f, 0, 0, 0, .012f, .05f, Bone);           // small teeth
	Prim(this, Jaw, 2, .06f, -.12f, .36f, .012f, .15f, .012f, FLinearColor(.75f, .8f, .8f));                 // drool
	for (USceneComponent* Lg : Legs4)
	{
		Prim(this, Lg, 1, 0, -.18f, .02f, .24f, .3f, .24f, Skin);                                            // thigh
		Prim(this, Lg, 1, 0, -.52f, -.02f, .15f, .2f, .15f, Dark);                                          // hock
		for (int32 i = -1; i <= 1; i++) { Prim(this, Lg, 0, i * .07f, -.72f, .2f, .05f, .05f, .14f, Dark); Cone(this, Lg, i * .07f, -.72f, .3f, 90, 0, 0, .022f, .1f, Claw); }   // toes and claws
	}
	for (int32 i = 0; i < 4; i++) Cone(this, Tail, 0, .05f, -.2f - i * .15f, -105, 0, 0, .03f, .1f, Bone);   // tail barbs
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
	const FLinearColor Vein(.55f, .04f, .06f), Blood(.35f, .02f, .03f), Gum(.5f, .07f, .1f), Lid(.45f, .2f, .35f), Black(.01f, .01f, .015f), Slime(.6f, .75f, .55f);
	Prim(this, Model, 1, .1f, .795f, .965f, .07f, .1f, .03f, FLinearColor(1.f, 1.f, 1.f));                       // glint on the pupil
	for (int32 i = 0; i < 9; i++) { const float A = i * 0.698f; Prim(this, Model, 2, FMath::Cos(A) * .28f, -.02f + FMath::Sin(A) * .22f, .1f, .018f, .45f, .018f, Vein, 90, 0, 0); }   // veins on the body
	for (int32 i = 0; i < 10; i++) { const float A = i * 0.628f; Prim(this, Model, 1, FMath::Sin(A) * .72f, -.1f + FMath::Cos(A * 2.f) * .3f, FMath::Cos(A) * .7f, .12f, .12f, .12f, Dark); }   // warts
	for (int32 i = -2; i <= 2; i++) Prim(this, Model, 1, i * .17f, -.4f, .56f, .08f, .08f, .06f, Gum);          // gums behind the teeth
	Prim(this, Jaw, 0, 0, .0f, .25f, .8f, .06f, .5f, Gum);                                                       // tongue
	for (int32 i = -3; i <= 3; i++) Prim(this, Jaw, 2, i * .12f, -.04f, .3f, .012f, .14f, .012f, Slime);       // drool strings
	for (int32 t = 0; t < 4; t++)                                                                                // tentacles with suckers and tips
	{
		const float A = t * PI / 2 + .4f, X = FMath::Cos(A) * .3f, Z = FMath::Sin(A) * .3f;
		for (int32 k = 0; k < 4; k++) Prim(this, Model, 1, X * (1.f + k * .12f), -1.05f - k * .25f, Z * (1.f + k * .12f), .1f - k * .016f, .1f - k * .016f, .1f - k * .016f, k % 2 ? Dark : Lid);
		for (int32 k = 0; k < 3; k++) Prim(this, Model, 1, X * 1.1f + .07f, -.9f - k * .22f, Z * 1.1f, .04f, .04f, .04f, Gum);
	}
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
	Sc = bBoss ? FMath::Min(1.8f, 1.65f + .03f * (Level / 4)) : Type == EQ3Type::Undead ? 1.6f : 1.f;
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
	if (bPuppet)
	{
		const FVector Now = GetActorLocation(); const FVector Nx = FVector::DistSquared(Now, PupTarget) > 500.f * 500.f ? PupTarget : FMath::VInterpTo(Now, PupTarget, Dt, 14.f);
		SetActorLocation(Nx, false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation(FRotator(0.f, FMath::RInterpTo(GetActorRotation(), FRotator(0.f, PupYaw, 0.f), Dt, 12.f).Yaw, 0.f));
		Animate(Dt, false); return;
	}
	if (!HasAuthority()) { Animate(Dt, false); return; }                                                    // the server thinks, everybody else just shows it
	if (StaggerT > 0.f) { StaggerT -= Dt; Animate(Dt, false); return; }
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
	// floors are compared by where the feet are: a big monster's centre is far above a player's, even on the same floor
	const float Feet = Me.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Rise = (Tgt.Z - Pl->GetSimpleCollisionHalfHeight()) - Feet;
	const bool bSameFloor = FMath::Abs(Rise) < 280.f || Type == EQ3Type::Floater;
	const bool LOS = !GetWorld()->LineTraceTestByChannel(Me + FVector(0, 0, 30), Tgt, ECC_Visibility, P);
	if (!bAware) { if ((LOS && D < 2200.f) || D < 400.f) bAware = true; else { Animate(Dt, false); return; } }
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bEnraged = bBoss && Health < MaxHealth * .4f;

	bool bStraight = LOS && bSameFloor;
	if (bStraight && bBoss)                                                                              // a wide body needs a wide gap, not just a line of sight
	{
		FHitResult Hit; const float R = GetCapsuleComponent()->GetScaledCapsuleRadius() * .9f;
		bStraight = !GetWorld()->SweepSingleByObjectType(Hit, Me, FVector(Tgt.X, Tgt.Y, Me.Z), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(R), P);
	}
	FVector Dir = bStraight ? (Tgt - Me).GetSafeNormal2D() : GM->FlowDir(Type == EQ3Type::Floater ? Me : FVector(Me.X, Me.Y, Feet + 88.f));
	if (Dir.IsNearlyZero() && LOS && bSameFloor) Dir = (Tgt - Me).GetSafeNormal2D();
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
	if (bSameFloor && D <= Reach && FMath::Abs(Rise) < 250.f * Sc)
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
	if (!bRoared && D < 3400.f) Q3Sfx::Play(GetWorld(), Q3Sfx::Growl, GetActorLocation(), 1.f);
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
			if (It->bDead || FMath::Abs((It->GetActorLocation().Z - It->GetSimpleCollisionHalfHeight()) - At.Z) > 320.f) continue;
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
		Q3Fx::Tracer(GetWorld(), From, To, FLinearColor(1.f, .45f, .1f), true, -2);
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
	Q3Fx::Tracer(GetWorld(), From, To, FLinearColor(1.f, .85f, .35f), false, -1);
	if (bHit) UGameplayStatics::ApplyDamage(Pl, (float)FMath::RandRange(GunLo, GunHi), nullptr, this, nullptr);
}

float AQ3Enemy::TakeDamage(float Dmg, const FDamageEvent& Ev, AController* By, AActor* Causer)
{
	if (bDead || Dmg <= 0.f) return 0.f;
	Health -= Dmg; bAware = true;
	{ const float Tn = GetWorld()->GetTimeSeconds(); if (Tn >= NextPain && Health > 0.f) { NextPain = Tn + .25f; Q3Sfx::Play(GetWorld(), Q3Sfx::HitFlesh, GetActorLocation(), .5f); Q3Sfx::Play(GetWorld(), Type == EQ3Type::Hound ? Q3Sfx::Snarl : Type == EQ3Type::Floater ? Q3Sfx::Screech : Q3Sfx::Pain, GetActorLocation(), .55f); } }
	Flash(true); FlashT = .1f;
	if (!bBoss && Health > 0.f)
	{
		const float Tn = GetWorld()->GetTimeSeconds();
		if (Tn >= NextStagger)
		{
			NextStagger = Tn + .7f; StaggerT = Type == EQ3Type::Floater ? .15f : .22f;
			const FVector Away = (GetActorLocation() - (Causer ? Causer->GetActorLocation() : GetActorLocation())).GetSafeNormal2D();
			LaunchCharacter(Away * (Type == EQ3Type::Hound ? 140.f : 240.f), true, false);
		}
	}
	Q3Fx::Blood(GetWorld(), GetActorLocation(), (GetActorLocation() - (Causer ? Causer->GetActorLocation() : GetActorLocation() - FVector::UpVector)).GetSafeNormal(), FMath::Clamp(FMath::RoundToInt(Dmg / 6.f), 2, 14), 450.f);
	if (Health <= 0.f) Die();
	return Dmg;
}

void AQ3Enemy::Die()
{
	bDead = true;
	if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->EnemyDied();
	DeathLook();
	Q3Sfx::Play(GetWorld(), Type == EQ3Type::Hound ? Q3Sfx::Snarl : Type == EQ3Type::Floater ? Q3Sfx::Screech : Q3Sfx::Death, GetActorLocation(), bBoss ? 1.f : .8f);
	if (bBoss || Type == EQ3Type::Grunt) Q3Sfx::Play(GetWorld(), Q3Sfx::Growl, GetActorLocation(), bBoss ? .9f : .45f);
	GCorpses.RemoveAll([](const TWeakObjectPtr<AQ3Enemy>& E) { return !E.IsValid(); });
	GCorpses.Add(this);
	while (GCorpses.Num() > 36) { if (GCorpses[0].IsValid()) GCorpses[0]->Destroy(); GCorpses.RemoveAt(0); }
	SetLifeSpan(60.f);
}
