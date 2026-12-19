#include "Q3Sfx.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"

float Q3Sfx::Master = .8f, Q3Sfx::Effects = 1.f;

namespace
{
	constexpr int32 Rate = 22050;
	struct FClip { TArray<int16> Pcm; float Dur = 0.f; };
	TArray<FClip> GClips;

	struct FNoise
	{
		FRandomStream R; float Y = 0.f, A = 1.f;
		FNoise(int32 Seed, float InA) : R(Seed), A(InA) {}
		float operator()() { const float X = R.FRand() * 2.f - 1.f; Y += A * (X - Y); return Y; }
	};
	float Sn(float Hz, float T) { return FMath::Sin(2.f * PI * Hz * T); }
	float Saw(float Hz, float T) { const float P = Hz * T; return 2.f * (P - FMath::FloorToFloat(P + .5f)); }
	float Ex(float T, float K) { return FMath::Exp(-T * K); }

	template <typename F> FClip Gen(float Dur, F Fn)
	{
		FClip C; C.Dur = Dur; const int32 N = (int32)(Dur * Rate); C.Pcm.SetNumUninitialized(N);
		for (int32 i = 0; i < N; i++) C.Pcm[i] = (int16)(FMath::Clamp(Fn(i / (float)Rate), -1.f, 1.f) * 30000.f);
		return C;
	}

	void Build()
	{
		GClips.SetNum(Q3Sfx::Count);
		{ FNoise N(1, 1.f); GClips[0] = Gen(.18f, [N](float t) mutable { return N() * Ex(t, 28) * .9f + Sn(140, t) * Ex(t, 30) * .8f; }); }
		{ FNoise N(2, .9f); GClips[1] = Gen(.4f, [N](float t) mutable { return N() * Ex(t, 9) + Sn(90, t) * Ex(t, 14) * .9f; }); }
		{ FNoise N(3, 1.f); GClips[2] = Gen(.1f, [N](float t) mutable { return N() * Ex(t, 40) * .8f + Sn(180, t) * Ex(t, 50) * .5f; }); }
		{ FNoise N(4, .2f); GClips[3] = Gen(.5f, [N](float t) mutable { return N() * 3.f * FMath::Min(t * 30, 1.f) * Ex(t, 4) + Sn(60, t) * Ex(t, 6) * .6f; }); }
		{ FNoise N(5, 1.f); float Ph = 0; GClips[4] = Gen(.22f, [N, Ph](float t) mutable { Ph += 2 * PI * FMath::Lerp(1400.f, 250.f, t / .22f) / Rate; return FMath::Sin(Ph) * Ex(t, 10) * .7f + N() * .15f * Ex(t, 20); }); }
		{ FNoise N(6, 1.f); float Ph = 0; GClips[5] = Gen(.6f, [N, Ph](float t) mutable { Ph += 2 * PI * (120 + 2000 * Ex(t, 7)) / Rate; return FMath::Sin(Ph) * Ex(t, 5) * .7f + N() * .6f * Ex(t, 30); }); }
		{ FNoise N(7, .08f); GClips[6] = Gen(1.f, [N](float t) mutable { return N() * 9.f * Ex(t, 3.2f) + Sn(45, t) * Ex(t, 4) * .8f; }); }
		{ FNoise N(8, 1.f); GClips[7] = Gen(.28f, [N](float t) mutable { return Saw(FMath::Lerp(190.f, 90.f, t / .28f), t) * Ex(t, 9) * .6f + N() * .15f * Ex(t, 20); }); }
		{ FNoise N(9, .2f); GClips[8] = Gen(.55f, [N](float t) mutable { return N() * 4.f * Ex(t, 5) + Saw(FMath::Lerp(240.f, 60.f, t / .55f), t) * Ex(t, 6) * .5f; }); }
		GClips[9] = Gen(.22f, [](float t) { return (t < .11f ? Sn(660, t) : Sn(990, t)) * Ex(FMath::Fmod(t, .11f), 18) * .5f; });
		{ FNoise N(11, .35f); GClips[10] = Gen(.25f, [N](float t) mutable { return N() * 3.2f * FMath::Min(t * 40.f, 1.f) * Ex(t, 7) + Sn(70, t) * Ex(t, 9) * .4f; }); }
		{ FNoise N(12, .6f); GClips[11] = Gen(.14f, [N](float t) mutable { return (Saw(88, t) * .55f + Saw(176, t) * .25f + N() * .5f) * FMath::Min(1.f, t * 60.f) * Ex(t, 6); }); }
		{ FNoise N(13, .9f); GClips[12] = Gen(.08f, [N](float t) mutable { return N() * Ex(t, 55) * .85f + Sn(95, t) * Ex(t, 45) * .7f; }); }
		{ FNoise N(14, 1.f); GClips[13] = Gen(.2f, [N](float t) mutable { return N() * Ex(t, 22) * .8f + Saw(310 + 120 * FMath::Sin(t * 90.f), t) * Ex(t, 11) * .45f + Sn(55, t) * Ex(t, 8) * .4f; }); }
	}

	void Emit(UWorld* W, int32 Id, float Vol)
	{
		if (!W || Id < 0) return;
		if (GClips.Num() == 0) Build();
		if (Id >= GClips.Num()) return;
		const float V = FMath::Clamp(Vol * Q3Sfx::Effects * Q3Sfx::Master, 0.f, 1.f);
		if (V <= .003f) return;
		const FClip& C = GClips[Id];
		USoundWaveProcedural* S = NewObject<USoundWaveProcedural>();
		S->SetSampleRate(Rate); S->NumChannels = 1; S->Duration = C.Dur; S->SoundGroup = SOUNDGROUP_Default; S->bLooping = false;
		S->QueueAudio((const uint8*)C.Pcm.GetData(), C.Pcm.Num() * sizeof(int16));
		UGameplayStatics::PlaySound2D(W, S, V);
	}
}

void Q3Sfx::Play2D(UWorld* W, int32 Id, float Vol) { Emit(W, Id, Vol); }

void Q3Sfx::LocalPlay(UWorld* W, int32 Id, const FVector& At, float Vol)
{
	if (!W) return;
	FVector Ear = At;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0)) if (PC->PlayerCameraManager) Ear = PC->PlayerCameraManager->GetCameraLocation();
	const float D = FVector::Dist(Ear, At);
	Emit(W, Id, Vol * FMath::Clamp(1.1f - D / 3500.f, 0.f, 1.f));
}

#include "Q3GameMode.h"
void Q3Sfx::Play(UWorld* W, int32 Id, const FVector& At, float Vol, AActor* SkipOwner)
{
	if (!W) return;
	AQ3GameMode* D = AQ3GameMode::Get(W);
	if (D && D->IsNetGame() && D->HasAuthority()) D->McSfx(Id, At, Vol, SkipOwner); else LocalPlay(W, Id, At, Vol);
}
