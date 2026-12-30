#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Q3Save.generated.h"

USTRUCT() struct FQ3EnemySave { GENERATED_BODY() UPROPERTY() bool bDead = false; UPROPERTY() float Health = 0.f; UPROPERTY() FVector Pos = FVector::ZeroVector; };

// A level is rebuilt from its number (the generator is seeded), so a save only holds what changed: you, which monsters are alive and
// where, which pickups were taken, and what you have explored.
UCLASS()
class UQ3SaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Level = 0;
	UPROPERTY() int32 Difficulty = 1;
	UPROPERTY() int32 Cur = 0;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 ArmorTier = -1;
	UPROPERTY() FString LevelName;
	UPROPERTY() FString Stamp;
	UPROPERTY() FVector Pos = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Pitch = 0.f;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float MaxHealth = 100.f;
	UPROPERTY() float Armor = 0.f;
	UPROPERTY() TArray<bool> Has;
	UPROPERTY() TArray<int32> Ammo;
	UPROPERTY() TArray<FQ3EnemySave> Enemies;
	UPROPERTY() TArray<bool> PickupTaken;
	UPROPERTY() TArray<bool> Seen0;
	UPROPERTY() TArray<bool> Seen1;
	UPROPERTY() bool bHasKey = false;
	UPROPERTY() TArray<FIntPoint> OpenedSecrets;       // cracked walls already broken open
	UPROPERTY() TArray<FIntPoint> OpenedDoors;
	UPROPERTY() int32 SecretsFound = 0;
	UPROPERTY() float LevelClock = 0.f;
};
