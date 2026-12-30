#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"

// Everything in Quaker 3D is built in code: shapes come from the engine's basic cube and colours from a dynamic material.
namespace Q3
{
	constexpr float Cell = 400.f;        // one map cell, in cm
	// level heights (cm). The Unreal game uses 4.5 m rooms; a game joined on a Unity host uses Unity's 8 m rooms, so SetUnityHeights switches them
	inline float WallH = 450.f;
	inline float UpZ = 470.f;         // top of the slab between the floors = the upper floor level
	inline float UpTop = 920.f;       // underside of the upper ceiling

	inline UStaticMesh* CubeMesh() { static UStaticMesh* M = []{ UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")); if (S) S->AddToRoot(); return S; }(); return M; }
	inline UStaticMesh* SphereMesh() { static UStaticMesh* M = []{ UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")); if (S) S->AddToRoot(); return S; }(); return M; }
	inline UMaterialInstanceDynamic* Mat(UObject* Outer, const FLinearColor& C)
	{
		static UMaterialInterface* Base = []{ UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")); if (B) B->AddToRoot(); return B; }();
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Outer);
		if (M) M->SetVectorParameterValue(TEXT("Color"), C);
		return M;
	}
	inline void SetUnityHeights(bool bOn) { WallH = bOn ? 800.f : 450.f; UpZ = bOn ? 850.f : 470.f; UpTop = bOn ? 1650.f : 920.f; }
	inline FVector CellCentre(int32 X, int32 Y, float Z = 0.f) { return FVector((X + 0.5f) * Cell, (Y + 0.5f) * Cell, Z); }
	inline void WorldToCell(const FVector& P, int32& X, int32& Y) { X = FMath::FloorToInt(P.X / Cell); Y = FMath::FloorToInt(P.Y / Cell); }
}

struct FQ3Weapon
{
	const TCHAR* Name; float Rate; int32 Pellets; float Spread;       // seconds between shots, pellets per shot, degrees of spread
	int32 DmgMin, DmgMax, MaxAmmo, PickupAmmo, BoxAmmo;
	int32 Kind;                                                         // 0 bullet, 1 rocket, 2 rail, 3 flame, 4 chainsaw, 5 lightning
	float Splash; int32 SplashDmg;                                      // metres, damage
	FLinearColor Color;
};

namespace Q3Weapons
{
	constexpr int32 Count = 10;
	inline const FQ3Weapon& Get(int32 I)
	{
		static const FQ3Weapon W[Count] =
		{
			{ TEXT("Pistol"),          .30f, 1, 0.f,   25,  32,  400, 0,   60,  0, 0.f, 0,   FLinearColor(1.f, .9f, .4f) },
			{ TEXT("Shotgun"),         .75f, 8, 5.f,   11,  15,  150, 50,  20,  0, 0.f, 0,   FLinearColor(1.f, .6f, .2f) },
			{ TEXT("Machine Gun"),     .09f, 1, 1.6f,  16,  22,  999, 400, 150, 0, 0.f, 0,   FLinearColor(1.f, .95f, .5f) },
			{ TEXT("Rocket Launcher"), .75f, 1, 0.f,   120, 250, 300, 40,  15,  1, 7.f, 120, FLinearColor(1.f, .5f, .1f) },
			{ TEXT("Plasma Rifle"),    .075f,1, 1.f,   24,  32,  999, 400, 150, 0, 0.f, 0,   FLinearColor(.3f, .9f, 1.f) },
			{ TEXT("Railgun"),         1.0f, 1, 0.f,   380, 450, 100, 40,  15,  2, 0.f, 0,   FLinearColor(.7f, 1.f, 1.f) },
			{ TEXT("Flamethrower"),    .06f, 1, 0.f,   10,  14,  600, 250, 120, 3, 13.f, 0,  FLinearColor(1.f, .45f, .1f) },
			{ TEXT("Chainsaw"),        .10f, 1, 0.f,   16,  22,  1,   1,   0,   4, 3.f, 0,   FLinearColor(1.f, .55f, .15f) },
			{ TEXT("Minigun"),         .045f,1, 2.4f,  12,  16,  999, 450, 180, 0, 0.f, 0,   FLinearColor(1.f, .8f, .3f) },
			{ TEXT("Lightning Gun"),   .08f, 1, 0.f,   14,  20,  400, 150, 60,  5, 8.f, 0,   FLinearColor(.55f, .75f, 1.f) },
		};
		return W[FMath::Clamp(I, 0, Count - 1)];
	}
}

// ---------------------------------------------------------------- shared helpers for building models out of basic shapes
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

namespace Q3
{
	inline UStaticMesh* CylMesh() { static UStaticMesh* M = []{ UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); if (S) S->AddToRoot(); return S; }(); return M; }
	inline UStaticMesh* ConeMesh() { static UStaticMesh* M = []{ UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")); if (S) S->AddToRoot(); return S; }(); return M; }

	// One shared dynamic material per colour: a creature has dozens of parts and a level dozens of creatures.
	inline UMaterialInstanceDynamic* Shared(const FLinearColor& C)
	{
		static TMap<uint32, UMaterialInstanceDynamic*> Cache;
		const FColor K = C.ToFColor(false); const uint32 Key = ((uint32)K.R << 24) | ((uint32)K.G << 16) | ((uint32)K.B << 8) | (C.R > 1.f || C.G > 1.f || C.B > 1.f ? 1u : 0u);
		if (UMaterialInstanceDynamic** F = Cache.Find(Key)) return *F;
		UMaterialInstanceDynamic* M = Mat(GetTransientPackage(), C); M->AddToRoot(); Cache.Add(Key, M); return M;
	}

	// Unity-style coordinates (x right, y up, z forward, units = 100 cm) to Unreal (X forward, Y right, Z up, cm).
	inline FVector U2V(float X, float Y, float Z) { return FVector(Z * 100.f, X * 100.f, Y * 100.f); }

	inline USceneComponent* Pivot(AActor* Owner, USceneComponent* Parent, float X, float Y, float Z)
	{
		USceneComponent* P = NewObject<USceneComponent>(Owner);
		P->SetupAttachment(Parent); P->RegisterComponent(); P->SetRelativeLocation(U2V(X, Y, Z));
		return P;
	}

	// kind: 0 cube, 1 sphere, 2 cylinder (Unity height 2 x scale.y), 3 capsule (drawn as a cylinder)
	inline UStaticMeshComponent* Prim(AActor* Owner, USceneComponent* Parent, int32 Kind, float X, float Y, float Z, float SX, float SY, float SZ, const FLinearColor& C, float EX = 0.f, float EY = 0.f, float EZ = 0.f)
	{
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(Owner);
		S->SetStaticMesh(Kind == 0 ? CubeMesh() : Kind == 1 ? SphereMesh() : CylMesh());
		S->SetMaterial(0, Shared(C));
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false);
		S->SetupAttachment(Parent); S->RegisterComponent();
		S->SetRelativeLocation(U2V(X, Y, Z)); S->SetRelativeRotation(FRotator(EX, EY, -EZ));
		S->SetRelativeScale3D(Kind >= 2 ? FVector(SZ, SX, SY * 2.f) : FVector(SZ, SX, SY));
		return S;
	}
	inline UStaticMeshComponent* Cone(AActor* Owner, USceneComponent* Parent, float X, float Y, float Z, float EX, float EY, float EZ, float Radius, float Height, const FLinearColor& C)
	{
		USceneComponent* Pv = Pivot(Owner, Parent, X, Y, Z); Pv->SetRelativeRotation(FRotator(EX, EY, -EZ));
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(Owner);
		S->SetStaticMesh(ConeMesh()); S->SetMaterial(0, Shared(C));
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false);
		S->SetupAttachment(Pv); S->RegisterComponent();
		S->SetRelativeLocation(FVector(0, 0, Height * 50.f)); S->SetRelativeScale3D(FVector(Radius * 2.f, Radius * 2.f, Height));
		return S;
	}
	inline FLinearColor Glow(const FLinearColor& C) { return C * 3.f; }
}

struct FQ3Armor { const TCHAR* Name; int32 Points; float Absorb; FLinearColor Color; };
namespace Q3Armors
{
	constexpr int32 Count = 7;          // the last, Dragon Armor, lies only in a vault
	inline const FQ3Armor& Get(int32 I)
	{
		static const FQ3Armor A[Count] =
		{
			{ TEXT("Leather Vest"), 50,  .33f, FLinearColor(.55f, .35f, .18f) },
			{ TEXT("Kevlar Vest"),  75,  .45f, FLinearColor(.3f, .32f, .38f) },
			{ TEXT("Combat Armor"), 100, .55f, FLinearColor(.3f, .45f, .22f) },
			{ TEXT("Plate Armor"),  150, .65f, FLinearColor(.75f, .78f, .85f) },
			{ TEXT("Power Armor"),  200, .75f, FLinearColor(1.f, .55f, .1f) },
			{ TEXT("Titan Armor"),  300, .85f, FLinearColor(.2f, .9f, 1.f) },
			{ TEXT("Dragon Armor"), 500, .9f,  FLinearColor(.85f, .06f, .1f) },
		};
		return A[FMath::Clamp(I, 0, Count - 1)];
	}
}
