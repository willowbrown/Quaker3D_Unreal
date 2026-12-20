#pragma once
#include "CoreMinimal.h"

// Sound effects, synthesised in code (no audio files), like the Unity version.
namespace Q3Sfx
{
	enum : int32 { Shot0 = 0, Explosion = 6, Hurt = 7, Death = 8, Pickup = 9, Flame = 10, Chainsaw = 11, Minigun = 12, Zap = 13, Footstep = 14, Ricochet = 15, Growl = 16, Snarl = 17, Screech = 18, Pain = 19, Click = 20, Switch = 21, Land = 22, Jump = 23, HitFlesh = 24, Whoosh = 25, PickHealth = 26, PickAmmo = 27, PickArmor = 28, Whisper = 29, Creak = 30, Chains = 31, Moan = 32, Scratch = 33, Thump = 34, Heartbeat = 35, Howl = 36, Count = 37 };
	extern float Master, Effects, Music;                                   // 0..1, set from the options
	void Play(UWorld* W, int32 Id, const FVector& At, float Vol = 1.f, AActor* SkipOwner = nullptr);    // world sound: gets quieter with distance; in a network game everybody hears it
	void LocalPlay(UWorld* W, int32 Id, const FVector& At, float Vol = 1.f);   // this machine only
	void MusicTick(UWorld* W, int32 Mode);                            // call every frame: 0 = dark ambience (menus), 1 = battle (team and deathmatch), 2 = eerie (single player and co-op dungeon levels)
	void AmbientTick(UWorld* W, int32 Mode);                         // call every frame: 0 = dungeon bed (drips, rumble, torches), 1 = outdoor bed (wind, birds), -1 = silence
	void EerieTick(UWorld* W, bool bActive, bool bSpooky, float Health, bool bDead);   // single player: now and then a far-off whisper, creak, chain rattle, moan, scratch, thump or howl from around you, and a heartbeat when health is low
	void Play2D(UWorld* W, int32 Id, float Vol = 1.f);
	inline int32 ForWeapon(int32 W) { static const int32 M[10] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 13 }; return M[FMath::Clamp(W, 0, 9)]; }
}
