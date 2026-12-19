#pragma once
#include "CoreMinimal.h"

// Sound effects, synthesised in code (no audio files), like the Unity version.
namespace Q3Sfx
{
	enum : int32 { Shot0 = 0, Explosion = 6, Hurt = 7, Death = 8, Pickup = 9, Flame = 10, Chainsaw = 11, Minigun = 12, Zap = 13, Footstep = 14, Ricochet = 15, Count = 16 };
	extern float Master, Effects, Music;                                   // 0..1, set from the options
	void Play(UWorld* W, int32 Id, const FVector& At, float Vol = 1.f, AActor* SkipOwner = nullptr);    // world sound: gets quieter with distance; in a network game everybody hears it
	void LocalPlay(UWorld* W, int32 Id, const FVector& At, float Vol = 1.f);   // this machine only
	void MusicTick(UWorld* W, int32 Mode);                            // call every frame: 0 = dark ambience (dungeon and menus), 1 = battle (team and deathmatch)
	void Play2D(UWorld* W, int32 Id, float Vol = 1.f);
	inline int32 ForWeapon(int32 W) { static const int32 M[10] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 13 }; return M[FMath::Clamp(W, 0, 9)]; }
}
