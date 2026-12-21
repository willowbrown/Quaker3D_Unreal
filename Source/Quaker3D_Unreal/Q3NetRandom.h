#pragma once
#include "CoreMinimal.h"

// The random numbers of .NET's System.Random(seed), exactly. The Unity game builds its maps with them, so the Unreal game must draw the same
// numbers to build the same Open Field (this is what lets an Unreal client stand in the same world as a Unity host).
struct FNetRandom
{
	explicit FNetRandom(int32 InSeed)
	{
		const int32 Sub = InSeed == MIN_int32 ? MAX_int32 : FMath::Abs(InSeed);
		int32 Mj = 161803398 - Sub; Seeds[55] = Mj; int32 Mk = 1; Seeds[0] = 0;
		for (int32 i = 1; i < 55; i++) { const int32 Ii = (21 * i) % 55; Seeds[Ii] = Mk; Mk = Mj - Mk; if (Mk < 0) Mk += MAX_int32; Mj = Seeds[Ii]; }
		for (int32 k = 1; k < 5; k++) for (int32 i = 1; i < 56; i++) { Seeds[i] -= Seeds[1 + (i + 30) % 55]; if (Seeds[i] < 0) Seeds[i] += MAX_int32; }
		INext = 0; INextP = 21;
	}
	double Sample() { return Internal() * (1.0 / (double)MAX_int32); }
	float NextDouble() { return (float)Sample(); }
	int32 Next(int32 Min, int32 MaxExclusive) { const int64 Range = (int64)MaxExclusive - Min; return (int32)(Sample() * (double)Range) + Min; }
private:
	int32 Internal()
	{
		int32 A = INext, B = INextP; if (++A >= 56) A = 1; if (++B >= 56) B = 1;
		int32 R = Seeds[A] - Seeds[B]; if (R == MAX_int32) R--; if (R < 0) R += MAX_int32;
		Seeds[A] = R; INext = A; INextP = B; return R;
	}
	int32 Seeds[56]; int32 INext, INextP;
};
