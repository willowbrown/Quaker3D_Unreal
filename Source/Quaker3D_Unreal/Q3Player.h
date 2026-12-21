#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Q3Player.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// A human player. The server owns the rules (health, ammo, shots, damage); the owning machine reads the input and shows the first-person view;
// everybody else sees a soldier body.
UCLASS()
class AQ3Player : public ACharacter
{
	GENERATED_BODY()
public:
	AQ3Player();
	virtual void Tick(float Dt) override;
	virtual float TakeDamage(float Dmg, const FDamageEvent& Ev, AController* By, AActor* Causer) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY() UCameraComponent* Cam;
	UPROPERTY() UPointLightComponent* Torch;
	UPROPERTY() UPointLightComponent* GunLight;
	UPROPERTY() USceneComponent* Gun;
	UPROPERTY() TArray<USceneComponent*> GunModels;
	int32 GunShown = -1;
	UPROPERTY() UMaterialInstanceDynamic* GunMat;

	// ---- state everybody sees
	UPROPERTY(Replicated) float Health = 100.f;
	UPROPERTY(Replicated) float MaxHealth = 100.f;
	UPROPERTY(Replicated) int32 ArmorTier = -1;
	UPROPERTY(ReplicatedUsing = OnRep_Cur) int32 Cur = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	UPROPERTY(Replicated) int32 Stance = 0;                      // 0 stand, 1 sit (Z), 2 lie prone (X)
	UPROPERTY(Replicated) int32 Team = 0;
	UPROPERTY(Replicated) int32 Cls = 1;
	UPROPERTY(Replicated) int32 Kills = 0;
	UPROPERTY(Replicated) int32 Deaths = 0;
	UPROPERTY(Replicated) bool bHasFlag = false;
	UPROPERTY(Replicated) bool bCloak = false;
	// ---- state only the owner needs
	UPROPERTY(Replicated) float Armor = 0.f;                     // points left
	UPROPERTY(Replicated) bool bHasKey = false;                    // carrying the gold key to a locked door
	UPROPERTY(Replicated) uint8 bHas[10] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	UPROPERTY(Replicated) int32 Ammo[10] = { 50, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	UPROPERTY(Replicated) float CloakE = 6.f;
	UPROPERTY(Replicated) float ClassSpeed = 1.f;
	UPROPERTY(Replicated) float RespawnIn = 0.f;                 // seconds until you come back
	UPROPERTY(Replicated) int32 NextCls = 1;
	UPROPERTY(Replicated) FString LookStr;                       // how this person looks (see Q3Look.h)
	UFUNCTION() void OnRep_Cur();
	UFUNCTION() void OnRep_Dead();

	float RespawnAt = -1.f;                                      // server time
	float FlashT = 0.f, DamageT = 0.f;
	void SetStance(int32 S);
	bool RoomFor(int32 S) const;
	FVector AimDir(const FVector& Fwd) const;
	FVector EyePos() const;
	float FeetZ() const;
	FVector AimFwd() const;
	void Select(int32 I);
	bool bCloakKey = false;
	bool IsFiring() const { return bFiring; }

	bool GiveItem(TCHAR Code);                                   // true when it was picked up
	bool GiveItemInner(TCHAR Code);
	void ResetForNewGame();
	void Explode(const FVector& At, int32 W, AActor* Direct);   // rocket blast: damages enemies, rocket-jumps the player

	// ---- remote calls
	UFUNCTION(Server, Reliable) void ServerSetFiring(bool bOn);
	UFUNCTION(Server, Reliable) void ServerSelect(int32 I);
	UFUNCTION(Server, Reliable) void ServerSetLook(const FString& S);
	UFUNCTION(Server, Reliable) void ServerSetStance(int32 S);
	UFUNCTION(Server, Reliable) void ServerSetSprint(bool bOn);
	UFUNCTION(Server, Reliable) void ServerSetCloak(bool bOn);
	UFUNCTION(Server, Reliable) void ServerChooseClass(int32 C);
	UFUNCTION(Server, Reliable) void ServerNextLevel();
	UFUNCTION(Server, Reliable) void ServerRestart();
	UFUNCTION(Server, Reliable) void ServerSetAim(float K);
	UFUNCTION(Client, Reliable) void ClientRespawned(FRotator Rot);
	UFUNCTION(Client, Reliable) void ClientLaunch(FVector V);
	UFUNCTION(Client, Unreliable) void ClientHurt();
	UFUNCTION(Client, Unreliable) void ClientSfx(int32 Id, float Vol);
protected:
	virtual void BeginPlay() override;
private:
	float Cool = 0.f; float BobT = 0.f; bool bInputSet = false;
	UPROPERTY(Replicated) bool bAimUp = false; float AimUntil = 0.f, RaiseK = 0.f;
	bool bFiring = false, bWantCloak = false, bSprinting = false;                // the server's copy of what the owner is doing
	bool bLastFire = false, bLastSprint = false, bLastCloak = false;             // the owner's: what it told the server last
	int32 AppliedStance = 0;
	bool bViewInit = false, bViewLocal = false, bLookSent = false; int32 BodyKey = -1;
	UPROPERTY() USceneComponent* Body = nullptr;
	UPROPERTY() USceneComponent* BodyForeL = nullptr; UPROPERTY() USceneComponent* BodyForeR = nullptr; UPROPERTY() USceneComponent* BodyRifle = nullptr; UPROPERTY() USceneComponent* BodyGripL = nullptr; UPROPERTY() USceneComponent* BodyGripR = nullptr; UPROPERTY() USceneComponent* BodyArmL = nullptr; UPROPERTY() USceneComponent* BodyArmR = nullptr;
	UPROPERTY() USceneComponent* BodyLegL = nullptr;
	UPROPERTY() USceneComponent* BodyLegR = nullptr;
	float WalkT = 0.f, AimK = .5f, LastAimSent = -1.f, StepD = 0.f;
	void UpdateView();
	void BuildBody();
	void ServerTick(float Dt);
	void FireServer();
	void HitScan(const FVector& Muzzle, const FVector& Eye, const FVector& Dir, float Range, int32 Dmg, bool bPierce, const FLinearColor& Col);
	void Melee(int32 W);
	void Die(AActor* Killer);
	void ApplyMoveParams();
};
