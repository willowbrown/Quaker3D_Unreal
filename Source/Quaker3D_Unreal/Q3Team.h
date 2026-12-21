#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Q3Team.generated.h"

// Team Battle: Red against Blue, nine classes, capture the enemy flag.
struct FQ3Class { const TCHAR* Name; int32 Hp; float Speed; TArray<int32> Guns; TArray<int32> Ammo; int32 ArmorTier; const TCHAR* Blurb; FLinearColor Color; };

namespace Q3Team
{
	constexpr int32 NumClasses = 9;
	const FQ3Class& Class(int32 I);
	inline FLinearColor Color(int32 T) { return T == 0 ? FLinearColor(.95f, .22f, .18f) : FLinearColor(.25f, .5f, 1.f); }
	inline const TCHAR* Name(int32 T) { return T == 0 ? TEXT("RED") : TEXT("BLUE"); }
	int32 TeamOf(const AActor* A);           // -1 when it has no team
	bool IsAttacker(int32 Cls);              // Runner, Burner, Bomber, Infiltrator go for the enemy flag
	bool IsSupport(int32 Cls);               // Builder and Healer stay with the pack
}

// One shot for any shooter that is not the player: bullet, rail, flame, chainsaw, lightning or rocket. Hurts whatever the shooter's team may hurt.
namespace Q3Combat
{
	void Splash(UWorld* W, const FVector& At, int32 Weapon, AActor* Shooter, AActor* Skip, float RadiusMul = 1.f, float DmgMul = 1.f);
	bool CanHurt(AActor* Shooter, AActor* Victim);
}

// The flag you carry back to your base: a pole with a glowing banner and a ring on the floor.
UCLASS()
class AQ3Flag : public AActor
{
	GENERATED_BODY()
public:
	AQ3Flag();
	void Init(int32 Team);
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	FVector Target = FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing = OnRep_Team) int32 FlagTeam = 0;
	UFUNCTION() void OnRep_Team();
private:
	bool bBuilt = false;
public:
};

// A computer player. Walks the grid with a flow field, shoots with its class's guns, takes the enemy flag.
UCLASS()
class AQ3Bot : public ACharacter
{
	GENERATED_BODY()
public:
	AQ3Bot();
	virtual void Tick(float Dt) override;
	virtual float TakeDamage(float Dmg, const FDamageEvent& Ev, AController* By, AActor* Causer) override;
	void Setup(int32 InTeam, int32 InCls);
	// a soldier that only mirrors a player of a Unity-hosted game (no thinking, no physics; the game mode moves it from the host's snapshots)
	bool bPuppet = false; FVector PupTarget = FVector::ZeroVector; float PupYaw = 0.f, PupPitch = 0.f, PupSpeed = 0.f; FString PupLook;
	void SetupPuppet(int32 InTeam, int32 InCls, const FString& Look);
	void Respawn(bool bAfterDeath = false);
	FString Label() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 Cls = 0;
	UPROPERTY(Replicated) bool bAimUp = false; float AimUntil = 0.f, RaiseK = 0.f;
	float SeenAt = -99.f, NextGren = 4.f; FVector SeenPos = FVector::ZeroVector; TWeakObjectPtr<AActor> SeenActor;
	void ThrowGrenade(float T);
	UPROPERTY(Replicated) bool bDuck = false; bool bHasCover = false, bPopped = true; float CoverAt = 0.f, CoverMax = 0.f, CoverBan = 0.f, StanceAt = 0.f, DuckK = 0.f; FVector CoverSpot = FVector::ZeroVector;     // crouching behind a crate while fighting
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 LookSeed = 0;                // each bot has its own random face and body
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	UPROPERTY(Replicated) bool bHasFlag = false;
	UPROPERTY(Replicated) bool bCloak = false;
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Dead();
	int32 Kills = 0, Deaths = 0;
	float Health = 100.f, Armor = 0.f, CloakE = 6.f; int32 ArmorTier = -1;
	float Acc = 0.f;
private:
	int32 Ammo[10] = { 0 }; bool bHas[10] = { false };
	float NextThink = 0.f, NextShot = 0.f, RespawnAt = 0.f, StrafeUntil = 0.f, StrafeDir = 1.f, SawAt = 0.f, SideUntil = 0.f, SideDir = 1.f, CheckAt = 0.f, AmmoAt = 0.f, WalkT = 0.f, SpotAt = 0.f;
	int32 TargetKind = 0; TWeakObjectPtr<AActor> Target; FVector Goal = FVector::ZeroVector, Spot = FVector::ZeroVector, LastPos = FVector::ZeroVector, LastGround = FVector::ZeroVector; bool bHaveGround = false; bool bHasSpot = false, bPassedVia = false; int32 ViaSeq = -1, Seq = 0;
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	UPROPERTY() USceneComponent* Model = nullptr;
	UPROPERTY() USceneComponent* LegL = nullptr; UPROPERTY() USceneComponent* LegR = nullptr;
	UPROPERTY() USceneComponent* ArmL = nullptr; UPROPERTY() USceneComponent* ArmR = nullptr; UPROPERTY() USceneComponent* ForeL = nullptr; UPROPERTY() USceneComponent* ForeR = nullptr; UPROPERTY() USceneComponent* Rifle = nullptr; UPROPERTY() USceneComponent* GripL = nullptr; UPROPERTY() USceneComponent* GripR = nullptr;
	UPROPERTY() UStaticMeshComponent* GunMesh = nullptr;
	void BuildModel();
	void Think(float T, float Dt);
	bool FindCover(const FVector& Me, const FVector& Foe, FVector& Out) const;
	FVector Goal2(float T);
	int32 PickGun(float D) const;
	void FireAt(const FVector& To, int32 W, float D);
	void Die(AActor* By);
};
