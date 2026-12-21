#pragma once
#include "CoreMinimal.h"

class FSocket;
class FInternetAddr;

// The Unity game's network protocol, spoken from the Unreal game, so an Unreal player can join a game hosted by the Unity version (for example on an
// Android phone). Everything here is plain UDP; the numbers are what .NET's BinaryWriter writes (little endian, 7-bit length strings).
// Coordinates in these structs are Unity's: x right, y up, z forward, metres. The game mode converts them.
struct FUPlayer
{
	int32 Id = 0; FString Name, Look; FVector Pos = FVector::ZeroVector; float Yaw = 0.f, Pitch = 0.f;
	int32 Hp = 0, Kills = 0, Deaths = 0, Stance = 0, RespawnIn = 0, Team = 0, Cls = 0, Armor = 0, ArmorTier = -1; uint8 Seq = 0;
	bool bAlive = false, bFlag = false, bUnseen = false, bBot = false; uint16 Owned = 0; int32 Ammo[10] = { 0 };
};

struct FUSnap
{
	int32 Level = 0, Phase = 0, Winner = -1; float PhaseLeft = 0.f;
	int32 Score[2] = { 0, 0 }, CapLimit = 3; float MatchLeft = -1.f;
	int32 FlagState[2] = { 0, 0 }, FlagCarrier[2] = { -1, -1 }; FVector FlagPos[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FString Event; TArray<FUPlayer> Players;
	struct FEnemy { bool bAlive = false; FVector Pos = FVector::ZeroVector; float Yaw = 0.f; int32 Pct = 100; };
	TArray<FEnemy> Enemies; TArray<uint8> PickupOn; TArray<int32> Drops;      // dungeon modes: the monsters, whether each pickup is lying there, and the cell of each drop
};

struct FUShot { int32 Who = 0; FVector From = FVector::ZeroVector, To = FVector::ZeroVector; bool bHit = false; int32 Weapon = 0; };

class FQ3UnityLink
{
public:
	enum class EState { Idle, Connecting, Joined, Failed };
	~FQ3UnityLink() { Close(false); }
	bool Open(const FString& Address, const FString& Name, const FString& Look);       // false: the address is bad (Status says why)
	void Close(bool bSayGoodbye);
	void Pump();                                                                        // receive everything that has arrived; keeps knocking until the host answers
	void SendInput(const FVector& UPos, float UYaw, float UPitch, bool bCloak, int32 Stance);
	void SendFire(const FVector& UDir, int32 Weapon);
	void SendChoose(int32 Cls, int32 Team);

	EState State = EState::Idle; FString Status;
	int32 LocalId = -1, Mode = 0, Level = 0, Difficulty = 1;
	bool bNewSnap = false; FUSnap Snap; double LastRecv = 0.0;
	TArray<FUShot> Shots;                                                               // shots to draw, collected since the last time the game took them
private:
	void Begin(uint8 Msg); void SendBuf(); void WriteVec(const FVector& V); void WriteString(const FString& S);
	void Handle(const uint8* D, int32 N);
	FSocket* Sock = nullptr; TSharedPtr<FInternetAddr> Server; TArray<uint8> Out; FString JoinText; double JoinStart = 0.0, NextJoin = 0.0, NextInput = 0.0;
};
