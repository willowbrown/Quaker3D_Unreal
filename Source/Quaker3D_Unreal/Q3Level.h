#pragma once
#include "CoreMinimal.h"

// A staircase (3 cells) or a ramp (5 cells, gentler) joining the ground floor to the upper floor.
// X,Z = first cell of the climb, DX,DZ = direction, Len = cells it covers. The foot is one cell before it, the landing one cell after.
struct FQ3Link { int32 X = 0, Z = 0, DX = 0, DZ = 0, Len = 3; bool bRamp = false; };

struct FQ3Loot { int32 X = 0, Y = 0; TCHAR Code = 'H'; float OX = 0, OY = 0; };   // a further item sharing a cell, OX,OY cm from its middle
struct FQ3Crate { float X = 0, Y = 0, SX = 1, SY = 1, Yaw = 0; };       // a low crate on the Open Field (cm)

// A generated dungeon: a ground floor plus (when a staircase fits) an upper floor.
// Ground: '#' wall, '.' floor, '=' stairs, P player start, E enemy, B boss, H health, A ammo, 1-9 weapons, a-f armor.
// Upper: the same, plus 'w' = stairwell (open, the stairs rise through it).
struct FQ3Level
{
	int32 Size = 0;
	int32 Level = 0;
	bool bStairs = false;
	TArray<TCHAR> G, U;        // Size * Size each, index y * Size + x
	TArray<FQ3Link> Links;
	TArray<FIntPoint> DoorCells;          // locked vault doors: a gold key opens each, the prize sits two cells behind
	TArray<FIntPoint> SecretWalls;        // wall cells that are really cracked walls (shoot them open); the alcove prize is one cell behind each
	TArray<FQ3Loot> Loot;                 // the rest of a secret or vault stash (the grid holds one item per cell)
	// Open Field (Team Battle): 60 x 40 cells padded with rock to a square. ',' is floor inside a building (it gets a roof), 'R'/'U' the Red/Blue flag, 'r'/'u' spawn points.
	bool bOutdoor = false; TArray<bool> Roof; TArray<FQ3Crate> Crates; TArray<FIntPoint> Spawn[2]; FIntPoint FlagCell[2];

	TCHAR At(int32 X, int32 Y) const { return (X < 0 || Y < 0 || X >= Size || Y >= Size) ? TEXT('#') : G[Y * Size + X]; }
	TCHAR UAt(int32 X, int32 Y) const { return (!bStairs || X < 0 || Y < 0 || X >= Size || Y >= Size) ? TEXT('#') : U[Y * Size + X]; }
	void Set(int32 X, int32 Y, TCHAR C) { G[Y * Size + X] = C; }
	bool Walkable(int32 X, int32 Y) const { const TCHAR C = At(X, Y); return C != TEXT('#') && C != TEXT('='); }       // ground floor, on foot
	bool UWalkable(int32 X, int32 Y) const { const TCHAR C = UAt(X, Y); return C != TEXT('#') && C != TEXT('w'); }      // upper floor, on foot
	bool Solid(int32 X, int32 Y) const { return At(X, Y) == TEXT('#'); }
	bool IsSecret(int32 X, int32 Y) const { for (const FIntPoint& P : SecretWalls) if (P.X == X && P.Y == Y) return true; return false; }
	bool IsDoor(int32 X, int32 Y) const { for (const FIntPoint& P : DoorCells) if (P.X == X && P.Y == Y) return true; return false; }
};

namespace Q3Levels
{
	FQ3Level GenerateOutdoor();
	constexpr int32 Count = 24;
	extern const TCHAR* const Names[Count];

	inline bool IsBoss(int32 L) { return L % 4 == 3; }
	inline const TCHAR* DifficultyName(int32 D) { return D == 0 ? TEXT("Easy") : D == 2 ? TEXT("Hard") : D == 3 ? TEXT("Really Hard") : TEXT("Medium"); }
	inline float HpMul(int32 D) { return D == 0 ? 0.7f : D == 2 ? 1.4f : D == 3 ? 1.9f : 1.f; }
	inline float SpeedMul(int32 D) { return D == 0 ? 0.8f : D == 2 ? 1.2f : D == 3 ? 1.3f : 1.f; }
	inline float DamageMul(int32 D) { return D == 0 ? 0.6f : D == 2 ? 1.5f : D == 3 ? 2.2f : 1.f; }
	inline float CountMul(int32 D) { return D == 0 ? 0.7f : D == 2 ? 1.4f : D == 3 ? 1.8f : 1.f; }
	inline int32 PickupBonus(int32 D) { return D == 0 ? 1 : D == 2 ? -1 : D == 3 ? -2 : 0; }
	inline int32 EnemyHp(int32 L) { return 40 + L * 8; }
	inline float EnemySpeed(int32 L) { return 3.f + FMath::Min(L, 14) * 0.25f; }      // metres per second
	inline int32 DmgMin(int32 L) { return 6 + FMath::Min(L, 16); }
	inline int32 DmgMax(int32 L) { return 10 + FMath::Min(L, 16) + FMath::Min(L, 16) / 2; }
	inline int32 BossHp(int32 L) { return 300 + L * 50; }

	FQ3Level Generate(int32 Level, int32 Difficulty, bool bCompat = false, bool bPvp = false);
}
