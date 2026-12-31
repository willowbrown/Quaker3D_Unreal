#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Q3Level.h"
#include "Q3Team.h"
#include "Q3GameMode.generated.h"

class UInstancedStaticMeshComponent;
class AQ3Flag;

enum class EQ3Menu : uint8 { None, Main, Pause, Options, Levels, Class, Over, Multi, Character };

// Holds the walls, floors, ceilings and stairs of one dungeon as instanced meshes.
UCLASS()
class AQ3LevelActor : public AActor
{
	GENERATED_BODY()
public:
	AQ3LevelActor();
	void Build(const FQ3Level& L);
	virtual void Tick(float Dt) override;
	UPROPERTY() UInstancedStaticMeshComponent* Walls;
	UPROPERTY() UInstancedStaticMeshComponent* Floors;
	UPROPERTY() UInstancedStaticMeshComponent* Ceils;
	UPROPERTY() UInstancedStaticMeshComponent* Steps;
private:
	void BuildLink(const FQ3Link& L, float Rise = 470.f);
public:
	void BuildOutdoor(const FQ3Level& L);
private:
	void AddBrazier(const FVector& At);
};

UCLASS()
class AQ3GameMode : public AActor
{
	GENERATED_BODY()
public:
	AQ3GameMode();
	static AQ3GameMode* Get(UWorld* W);
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	void Init(const FString& Options);                       // called by AQ3Mode::InitGame (server and single player)
	AActor* GetStart() const { return Start; }
	bool IsServer() const { return GetNetMode() != NM_Client; }
	bool IsNetGame() const { return bUnity || GetNetMode() != NM_Standalone; }      // a game joined on a Unity host counts as a network game

	// ---- the match, replicated to everybody
	UPROPERTY(ReplicatedUsing = OnRep_Setup) int32 SetupSeq = 0;          // bumped on every level load: clients rebuild the scenery
	UPROPERTY(Replicated) int32 GameKind = 0;                             // 0 co-op, 1 PvP deathmatch, 2 Team Battle
	UPROPERTY(Replicated) int32 LevelIndex = 0;
	UPROPERTY(Replicated) int32 Difficulty = 1;
	UPROPERTY(Replicated) int32 Alive = 0;
	UPROPERTY(Replicated) int32 TotalEnemies = 0;
	UPROPERTY(Replicated) int32 SecretsFound = 0;
	UPROPERTY(Replicated) int32 SecretsTotal = 0;
	UPROPERTY(Replicated) float LevelClock = 0.f;                           // seconds spent on this level (single player and co-op), for the rating
	UPROPERTY(Replicated) bool bTeam = false;
	UPROPERTY(Replicated) bool bMatchOver = false;
	UPROPERTY(Replicated) int32 Winner = -1;
	UPROPERTY(Replicated) FString OverText;
	UPROPERTY(Replicated) int32 TeamScore[2];
	UPROPERTY(Replicated) int32 CapLimit = 3;
	UPROPERTY(Replicated) float MatchLeft = 600.f;
	UPROPERTY(Replicated) int32 FlagState[2];                             // per flag (flag 0 is Red's): 0 at base, 1 carried, 2 dropped
	UPROPERTY(Replicated) FVector FlagPos[2];
	UPROPERTY(Replicated) int32 FragLimit = 15;
	UPROPERTY(ReplicatedUsing = OnRep_Event) FString EventText;
	UPROPERTY(Replicated) int32 EventSeq = 0;
	UFUNCTION() void OnRep_Setup();
	UFUNCTION() void OnRep_Event();
	bool bFriendlyFire = false;
	int32 Kills = 0;

	// ---- levels (server)
	void LoadLevel(int32 Index, bool bResetPlayer, int32 Kind = 0);
	void RestartLevel() { if (GameKind == 2) StartTeam(0); else LoadLevel(LevelIndex, true, GameKind); }
	void NextLevel();                                          // after the last level: back to the first, one difficulty harder
	void SecretFound();
	void Say(const FString& S);                 // a message in the middle of the screen (everybody in a network game)
	void EnemyDied() { Alive = FMath::Max(0, Alive - 1); Kills++; }
	FVector FlowDir(const FVector& From) const;      // unit direction (in the plane) along the shortest path to the nearest player, across stairs too
	FQ3Level Lvl;
	bool bCleared() const { return GameKind == 0 && TotalEnemies > 0 && Alive == 0; }

	// ---- menus and settings (local to each machine)
	EQ3Menu Menu = EQ3Menu::None, MenuBack = EQ3Menu::Main;
	double MenuClosedAt = 0.0;
	float Sens = 0.09f, Fov = 100.f, MasterVol = .8f, FxVol = 1.f, MusicVol = .4f, AimStrength = .5f; bool bInvertY = false;
	void OpenMenu(EQ3Menu M);
	UPROPERTY() class AQ3Preview* Preview = nullptr;          // the character screen's picture
	void CloseMenu();
	void OnEscape();
	void StartGame(int32 Index);                              // single player or host: co-op on level Index
	void StartPvp(int32 Index);
	void LoadSettings();
	void SaveSettings() const;
	bool JustClosedMenu() const;
	int32 MapMode = 1; TArray<bool> Seen[2];                   // automap: M cycles off / mini map / full map
	void UpdateAutomap();
	void SaveGame(); bool LoadGame(); bool HasSave() const;   // single player only, one slot
	FString SaveMsg; double SaveMsgUntil = 0.0;
	TArray<TWeakObjectPtr<class AQ3Enemy>> LevelEnemies; TArray<TWeakObjectPtr<class AQ3Pickup>> LevelPickups;

	// ---- network: host and join
	static int32 PendingHostKind, PendingHostLevel, PendingHostCls;       // survive the level reload that starts a listen server
	void HostGame(int32 Kind, int32 Level, int32 Cls);
	void JoinGame(const FString& Address);
	void LeaveGame();
	// LAN browser
	struct FLanGame { FString Address, Name; int32 Kind = 0, Players = 0; bool bOnline = false; };
	TArray<FLanGame> LanGames; double LanSearchUntil = 0.0;
	void LanSearch();
	void LanTick();
	// online browser (Q3ServerList.cpp): hosts that choose to be listed check in; the menu reads the list
	TArray<FLanGame> OnlineGames; FString OnlineStatus; int32 ServerPage = 0;
	bool bPublic = false;                                                 // "show my game in the online list", off until the player turns it on
	static FString ServerListUrl();
	void OnlineSearch();
	void OnlineAnnounce();
	void OnlineRemove();
	void FindPublicIp();
	double NextAnnounce = 0.0; int32 ListedPort = 0, SearchSeq = 0; bool bListed = false; FString PublicIp;

	// ---- Team Battle (Open Field): Red against Blue, nine classes, capture the enemy flag; both sides are filled with bots
	FVector FlagHome[2];
	FString JoinText;
	TArray<FVector> TeamSpawns[2];
	double EventUntil = 0.0;
	void StartTeam(int32 Cls);
	void LoadOutdoor();
	void ChooseClass(class AQ3Player* P, int32 Cls);
	void ApplyClass(class AQ3Player* P);
	void SyncBots();
	void RespawnPlayer(class AQ3Player* P, bool bAfterDeath = false);
	FVector FieldSpawn(AActor* Who) const;                 // a random spot on the open field, far from everybody and away from both bases
	TArray<FVector> FieldCells;
	void OnPlayerJoined(class AQ3Player* P);
	void OnPlayerDied(class AQ3Player* P, AActor* By);
	void MatchTick(float Dt);
	void Announce(const FString& S);
	FVector TeamSpawn(int32 Team, AActor* Who) const;
	FVector FreeSpawn(AActor* Who) const;                                   // PvP / co-op: a random open cell away from everybody
	void DropFlagOf(AActor* Carrier);
	FVector BotPathDir(const FVector& From, const FVector& Goal);
	bool BotSpotUsable(const FVector& C, const FVector& Home);
	TArray<TWeakObjectPtr<class AQ3Bot>> Bots;
	// ---- joining a game hosted by the Unity version (see Q3UnityLink.h): this machine only draws and plays; the Unity host runs the rules
	bool bUnity = false; FString UnityStatus;
	TSharedPtr<class FQ3UnityLink> ULink;
	void JoinUnity(const FString& Address);
	void JoinAny(const FString& Address);
	void UnityFieldPickups();
	bool bUFallback = false; double UFallbackAt = 0; FString UFallbackAddr;                       // "Join" tries a Unity host first, then an Unreal one
	void UnityFire(class AQ3Player* P, int32 Weapon);
	void UnityTick(float Dt);
	void StartUnityClient();
	void StopUnity();
	void GenCheck();                                                                    // test: counts what the generator makes for every level, to compare with the Unity game
	void UnityLoadDungeon(int32 Level);                                                 // Co-op / PvP: build the Unity host's dungeon and fill it with puppets
	TArray<TCHAR> UPoolCode; int32 ULevelPickups = 0;
	TArray<TWeakObjectPtr<class AQ3Enemy>> UEnemies; TArray<TWeakObjectPtr<class AQ3Pickup>> UPickups; TArray<FVector> UOpen; int32 ULoadedLevel = -1;
	void UnityApply();
	TMap<int32, TWeakObjectPtr<class AQ3Bot>> Puppets; TMap<int32, FString> PuppetKey; uint8 ULocalSeq = 255; FString ULastEvent; bool bUDead = false;
	// multicast effects: every machine plays them (on a single player game they just run here)
	UFUNCTION(NetMulticast, Unreliable) void McBlast(FVector At, float Radius, FLinearColor C, float Time);
	UFUNCTION(NetMulticast, Unreliable) void McBlood(FVector At, FVector Dir, int32 N, float Speed);
	UFUNCTION(NetMulticast, Unreliable) void McGibs(FVector At, FLinearColor C, float Mult);
	UFUNCTION(NetMulticast, Unreliable) void McSfx(int32 Id, FVector At, float Vol, AActor* Skip);
	UFUNCTION(NetMulticast, Unreliable) void McShake(FVector At, float Mag);
	UFUNCTION(NetMulticast, Unreliable) void McTracer(FVector From, FVector To, FLinearColor C, bool bThick, int32 Weapon);
private:
	UPROPERTY() AQ3LevelActor* LevelActor = nullptr;
	UPROPERTY() AActor* Start = nullptr;
	UPROPERTY() TArray<AActor*> SkyActors;
	TArray<int32> Dist; float FlowT = 0.f;       // Dist: 2 layers of Size*Size, layer 1 = the upper floor
	void Flood();
	void ClearActors();                                                     // server: every gameplay actor
	void ClearLocal();                                                      // every machine: scenery
	void BuildLocal();                                                      // every machine: scenery for the current level / mode
	void DropTick(float Dt);
	TArray<FVector> OpenCells; float NextDrop = 6.f; TArray<TWeakObjectPtr<class AQ3Pickup>> Drops;
	int32 FindLink(int32 X, int32 Y, bool bUpper) const;
	UPROPERTY() AQ3Flag* Flags[2] = { nullptr, nullptr };
public:
	TWeakObjectPtr<AActor> FlagCarrier[2]; float FlagReturnAt[2] = { 0, 0 };
private:
	TMap<int32, TArray<int16>> BotFields;
	const TArray<int16>& BotField(int32 CX, int32 CY);
	bool BotWalk(int32 X, int32 Y) const { return Lvl.Walkable(X, Y); }
	void BuildSky();
	void ReturnFlag(int32 F);
	void FillWorld(int32 Index);                                            // server: spawn the pickups and monsters of the current level
	class FSocket* LanSock = nullptr; class FSocket* LanListen = nullptr;
};
