#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Q3Enemy.generated.h"

UENUM() enum class EQ3Type : uint8 { Grunt, Hound, Floater, Boss, Soldier, Undead };

UCLASS()
class AQ3Enemy : public ACharacter
{
	GENERATED_BODY()
public:
	AQ3Enemy();
	virtual void Tick(float Dt) override;
	virtual float TakeDamage(float Dmg, const FDamageEvent& Ev, AController* By, AActor* Causer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Setup(int32 Level, int32 Diff, EQ3Type InType);      // server
	// a monster of a Unity-hosted game: the game mode moves it from the host's snapshots, it does no thinking of its own
	bool bPuppet = false; FVector PupTarget = FVector::ZeroVector; float PupYaw = 0.f;
	void PuppetDie() { if (!bDead) { bDead = true; DeathLook(); } }

	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 NetType = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 NetLevel = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 NetDiff = 1;
	UPROPERTY(Replicated) float Health = 50.f;
	UPROPERTY(Replicated) float MaxHealth = 50.f;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Dead();
	EQ3Type Type = EQ3Type::Grunt;
	bool bBoss = false;
	int32 DmgLo = 6, DmgHi = 10, GunLo = 1, GunHi = 3; float Speed = 300.f, Reach = 220.f, Sc = 1.f, BodyR = 50.f;
	int32 Pct() const { return FMath::Clamp(FMath::CeilToInt(100.f * Health / FMath::Max(1.f, MaxHealth)), 0, 100); }
	FLinearColor GibColor = FLinearColor::Red;
private:
	float StaggerT = 0.f, NextStagger = 0.f;       // a flinch when hit: the monster stops for a moment and is shoved back
	float AtkT = 0.f, DieT = 0.f, FlashT = 0.f, Phase = 0.f, SpeedSm = 0.f, Seed = 0.f;
	bool bAware = false, bRoared = false;
	float NextPain = 0.f, NextSlam = 0.f, NextBall = 0.f, BallAt = 0.f, RestUntil = 0.f, NextShot = 0.f; int32 BallsLeft = 0, BurstLeft = 0;
	FVector LastPos = FVector::ZeroVector;
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	TArray<UMaterialInterface*> OrigMats;
	UPROPERTY() USceneComponent* Model = nullptr;
	UPROPERTY() USceneComponent* LegL = nullptr; UPROPERTY() USceneComponent* LegR = nullptr;
	UPROPERTY() USceneComponent* ArmL = nullptr; UPROPERTY() USceneComponent* ArmR = nullptr;
	UPROPERTY() USceneComponent* Jaw = nullptr; UPROPERTY() USceneComponent* Tail = nullptr;
	UPROPERTY() TArray<USceneComponent*> Legs4;
	FVector ModelBase = FVector::ZeroVector;
	void Configure();
	void DeathLook();
	void Build(const FLinearColor& Skin);
	void Humanoid(const FLinearColor& Skin);
	void BuildHound(const FLinearColor& Skin);
	void BuildFloater(const FLinearColor& Skin);
	void Animate(float Dt, bool bAttacking);
	void Flash(bool bOn);
	void BossAttacks(class AQ3Player* Pl, float D);
	void Minigun(class AQ3Player* Pl);
	void Die();
};
