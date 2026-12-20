#include "Q3Sfx.h"
#include "Q3Mode.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"

float Q3Sfx::Master = .8f, Q3Sfx::Effects = 1.f, Q3Sfx::Music = .4f;

namespace
{
	constexpr int32 Rate = 22050, Variants = 3;
	struct FClip { TArray<int16> Pcm; float Dur = 0.f; };
	TArray<FClip> GClips;                                                              // Count * Variants clips

	// white noise through a one-pole low-pass (Lp), with the high-passed remainder (Hp) for crack and hiss
	struct FNoise
	{
		FRandomStream R; float Y = 0.f, A = 1.f, Last = 0.f;
		FNoise(int32 Seed, float InA) : R(Seed), A(InA) {}
		float Raw() { return R.FRand() * 2.f - 1.f; }
		float operator()() { const float X = Raw(); Y += A * (X - Y); Last = X - Y; return Y; }
		float Hp() { (*this)(); return Last; }
	};
	float Sn(float Hz, float T) { return FMath::Sin(2.f * PI * Hz * T); }
	float Saw(float Hz, float T) { const float P = Hz * T; return 2.f * (P - FMath::FloorToFloat(P + .5f)); }
	float Ex(float T, float K) { return FMath::Exp(-T * K); }
	float Sweep(float F0, float F1, float T, float Dur) { const float K = T / Dur; return FMath::Lerp(F0, F1, K); }

	template <typename F> FClip Gen(float Dur, F Fn)
	{
		FClip C; C.Dur = Dur; const int32 N = (int32)(Dur * Rate); C.Pcm.SetNumUninitialized(N);
		for (int32 i = 0; i < N; i++) C.Pcm[i] = (int16)(FMath::Clamp(Fn(i / (float)Rate), -1.f, 1.f) * 30000.f);
		return C;
	}

	// a small room: four feedback combs plus a gentle low-pass, mixed under the dry sound, with the tail extending the clip
	void Room(FClip& C, float Mix, float TailSec)
	{
		const int32 N = C.Pcm.Num(), Ext = (int32)(TailSec * Rate), T = N + Ext;
		TArray<float> In; In.SetNumZeroed(T); for (int32 i = 0; i < N; i++) In[i] = C.Pcm[i] / 30000.f;
		TArray<float> Out; Out.SetNumZeroed(T);
		const float Delays[4] = { .0297f, .0371f, .0411f, .0437f }, Gain[4] = { .62f, .58f, .55f, .52f };
		for (int32 c = 0; c < 4; c++)
		{
			const int32 D = (int32)(Delays[c] * Rate); TArray<float> Buf; Buf.SetNumZeroed(T); float Lp = 0.f;
			for (int32 i = 0; i < T; i++) { const float Fb = i >= D ? Buf[i - D] : 0.f; Lp += .55f * (Fb - Lp); Buf[i] = In[i] + Lp * Gain[c]; Out[i] += Buf[i] * .25f; }
		}
		C.Pcm.SetNumUninitialized(T);
		for (int32 i = 0; i < T; i++) { const float Fade = i < N ? 1.f : FMath::Max(0.f, 1.f - (float)(i - N) / Ext); C.Pcm[i] = (int16)(FMath::Clamp((In[i] + Out[i] * Mix) * Fade, -1.f, 1.f) * 30000.f); }
		C.Dur = T / (float)Rate;
	}

	FClip MakeClip(int32 Id, int32 V)
	{
		const int32 Sd = Id * 31 + V * 7 + 1; const float Dv = 1.f + (V - 1) * .06f;                  // each variant is a little different
		FClip C;
		switch (Id)
		{
		case 0:  { FNoise N(Sd, .9f); C = Gen(.3f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 170) * .85f + Sn(Sweep(300.f, 80.f, t, .08f) * Dv, t) * Ex(t, 38) * .8f + N() * Ex(t, 14) * .35f; }); Room(C, .55f, .35f); break; }       // pistol
		case 1:  { FNoise N(Sd, .8f); C = Gen(.55f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 70) * 1.f + Sn(Sweep(150.f, 38.f, t, .15f) * Dv, t) * Ex(t, 13) * 1.f + N() * Ex(t, 6) * .7f; }); Room(C, .7f, .6f); break; }                 // shotgun
		case 2:  { FNoise N(Sd, .95f); C = Gen(.18f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 220) * .8f + Sn(Sweep(340.f, 110.f, t, .05f) * Dv, t) * Ex(t, 55) * .65f + N() * Ex(t, 20) * .3f; }); Room(C, .5f, .3f); break; }          // machine gun
		case 3:  { FNoise N(Sd, .25f); C = Gen(.9f, [N, Dv](float t) mutable { return N() * 3.5f * FMath::Min(t * 25.f, 1.f) * Ex(t, 3.2f) + Sn(55.f * Dv, t) * Ex(t, 5) * .6f + N.Hp() * Ex(t, 60) * .5f; }); Room(C, .5f, .5f); break; }   // rocket launch
		case 4:  { FNoise N(Sd, .6f); float Ph = 0; C = Gen(.32f, [N, Ph, Dv](float t) mutable { Ph += 2 * PI * (1900.f * Dv * Ex(t, 9) + 280.f + 90.f * FMath::Sin(t * 70.f)) / Rate; return FMath::Sin(Ph) * Ex(t, 8) * .6f + N.Hp() * Ex(t, 25) * .25f + Sn(70, t) * Ex(t, 14) * .3f; }); Room(C, .4f, .3f); break; }      // plasma
		case 5:  { FNoise N(Sd, .9f); float Ph = 0; C = Gen(.9f, [N, Ph, Dv](float t) mutable { Ph += 2 * PI * (60.f + 4200.f * Ex(t, 30)) * Dv / Rate; return FMath::Sin(Ph) * Ex(t, 6) * .55f + N.Hp() * Ex(t, 14) * .6f + Sn(880.f * Dv, t) * Ex(t, 4.5f) * .22f + Sn(1320.f, t) * Ex(t, 5.f) * .12f; }); Room(C, .7f, .7f); break; }   // railgun
		case 6:  { FNoise N(Sd, .06f), M(Sd + 1, .5f); FRandomStream Rr(Sd); C = Gen(1.9f, [N, M, Rr, Dv](float t) mutable { const float Deb = Rr.FRand() < .004f * Ex(t, 1.6f) * 4.f ? Rr.FRand() * 2.f - 1.f : 0.f; return N() * 11.f * Ex(t, 2.3f) + Sn(Sweep(70.f, 26.f, t, 1.2f) * Dv, t) * Ex(t, 2.4f) * .95f + M.Hp() * Ex(t, 28) * .8f + Deb * .9f * Ex(t, 1.2f) + M() * Ex(t, 4) * .4f; }); Room(C, .8f, .9f); break; }   // explosion
		case 7:  { FNoise N(Sd, .3f); C = Gen(.38f, [N, Dv](float t) mutable { const float F0 = (140.f - 45.f * t / .38f) * Dv; const float V = Saw(F0, t) * .55f + Saw(F0 * 2.01f, t) * .2f; return (V * (.6f + .4f * Sn(11, t)) + N() * .5f) * FMath::Min(1.f, t * 60.f) * Ex(t, 7.5f) * .75f; }); Room(C, .3f, .2f); break; }                // hurt grunt
		case 8:  { FNoise N(Sd, .2f); C = Gen(.9f, [N, Dv](float t) mutable { const float F0 = (95.f - 50.f * FMath::Min(1.f, t / .8f)) * Dv; const float V = Saw(F0, t) * .5f + Saw(F0 * 1.5f, t) * .18f + Sn(F0 * 3.f, t) * .12f; return (V * (.7f + .3f * Sn(7, t)) + N() * .6f * Ex(t, 3)) * FMath::Min(1.f, t * 25.f) * Ex(t, 2.8f) * .75f; }); Room(C, .45f, .5f); break; }   // death groan
		case 9:  C = Gen(.5f, [Dv](float t) { const float T2 = FMath::Fmod(t, .12f); return ((t < .12f ? Sn(660.f * Dv, t) + Sn(1320.f, t) * .3f : Sn(990.f * Dv, t) + Sn(1980.f, t) * .25f) * Ex(T2, 14) + Sn(2640.f, t) * Ex(t, 9) * .1f) * .5f * Ex(t, 4); }); Room(C, .35f, .35f); break;    // pickup chime
		case 10: { FNoise N(Sd, .18f), P(Sd + 2, 1.f); FRandomStream Rr(Sd); C = Gen(.45f, [N, P, Rr](float t) mutable { const float Pop = Rr.FRand() < .02f ? (Rr.FRand() * 2.f - 1.f) : 0.f; return N() * 4.f * FMath::Min(t * 40.f, 1.f) * Ex(t, 3.f) + Pop * .5f + Sn(60, t) * Ex(t, 6) * .3f; }); break; }                           // flame
		case 11: { FNoise N(Sd, .5f); C = Gen(.18f, [N, Dv](float t) mutable { return (Saw(78.f * Dv, t) * .45f + Saw(156.f * Dv + 12.f * Sn(30, t), t) * .25f + N() * .5f) * (.7f + .3f * Sn(55, t)) * FMath::Min(1.f, t * 60.f) * Ex(t, 5.f) * .9f; }); break; }   // chainsaw
		case 12: { FNoise N(Sd, .9f); C = Gen(.1f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 120) * .75f + Sn(Sweep(260.f, 90.f, t, .05f) * Dv, t) * Ex(t, 50) * .6f + N() * Ex(t, 30) * .25f; }); Room(C, .4f, .2f); break; }          // minigun
		case 13: { FNoise N(Sd, .8f); C = Gen(.32f, [N, Dv](float t) mutable { const float Am = .5f + .5f * Sn(110.f * Dv, t); return N.Hp() * Am * Ex(t, 13) * .8f + Saw(300.f + 120.f * Sn(80, t), t) * Ex(t, 11) * .3f + Sn(55, t) * Ex(t, 9) * .4f; }); Room(C, .4f, .3f); break; }                // lightning zap
		case 14: { FNoise N(Sd, .22f), S(Sd + 5, 1.f); C = Gen(.2f, [N, S, Dv](float t) mutable { return N() * 6.f * Ex(t, 38) * .8f + Sn(75.f * Dv, t) * Ex(t, 30) * .6f + S.Hp() * Ex(t, 70) * .22f; }); Room(C, .25f, .15f); break; }               // footstep
		case 16: { FNoise N(Sd, .12f), H(Sd + 3, .5f); C = Gen(1.1f, [N, H, Dv](float t) mutable { const float Env = FMath::Min(1.f, t * 8.f) * Ex(FMath::Max(0.f, t - .4f), 2.6f); const float F0 = (62.f + 10.f * Sn(5.f, t)) * Dv; const float V = Saw(F0, t) * .5f + Saw(F0 * 2.f, t) * .25f + Sn(F0 * 3.f, t) * .12f; return (V * (.55f + .45f * Sn(19.f, t)) + N() * 2.2f * (.6f + .4f * Sn(23.f, t)) + H.Hp() * .12f) * Env * .8f; }); Room(C, .5f, .6f); break; }   // growl
		case 17: { FNoise N(Sd, .35f), H(Sd + 4, .7f); C = Gen(.5f, [N, H, Dv](float t) mutable { const float Bk = FMath::Fmod(t, .22f); const float Env = Ex(Bk, 14.f) * FMath::Min(1.f, Bk * 120.f) * (t < .44f ? 1.f : Ex(t - .44f, 20.f)); const float F0 = (210.f - 90.f * Bk / .22f) * Dv; return (Saw(F0, t) * .45f + Saw(F0 * 1.5f, t) * .2f + N() * 1.6f + H.Hp() * .35f) * Env * .8f; }); Room(C, .45f, .35f); break; }   // snarl and bark
		case 18: { FNoise N(Sd, .7f); float Ph = 0; C = Gen(.8f, [N, Ph, Dv](float t) mutable { const float F = (1500.f - 700.f * t / .8f + 120.f * Sn(14.f, t)) * Dv; Ph += 2 * PI * F / Rate; const float Env = FMath::Min(1.f, t * 30.f) * Ex(t, 2.2f); return (FMath::Sin(Ph + 2.5f * FMath::Sin(Ph * .5f)) * .5f + N.Hp() * .25f * Sn(40.f, t)) * Env * .8f; }); Room(C, .5f, .5f); break; }   // screech
		case 19: { FNoise N(Sd, .4f); C = Gen(.26f, [N, Dv](float t) mutable { const float F0 = (210.f - 80.f * t / .26f) * Dv; return (Saw(F0, t) * .4f + N() * .9f) * FMath::Min(1.f, t * 90.f) * Ex(t, 13.f) * .8f + Sn(80.f, t) * Ex(t, 40.f) * .5f; }); Room(C, .25f, .15f); break; }   // pain
		case 20: { FNoise N(Sd, .8f); C = Gen(.12f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 150) * .5f + Sn(1800.f * Dv, t) * Ex(t, 120) * .25f + (t > .06f ? (N.Hp() * Ex(t - .06f, 200) * .35f + Sn(900.f, t) * Ex(t - .06f, 150) * .2f) : 0.f); }); Room(C, .2f, .1f); break; }   // dry fire click
		case 21: { FNoise N(Sd, .7f); C = Gen(.2f, [N, Dv](float t) mutable { const float A = N.Hp() * Ex(t, 90) * .45f + Sn(220.f * Dv, t) * Ex(t, 70) * .3f; const float B = t > .11f ? (N.Hp() * Ex(t - .11f, 110) * .5f + Sn(520.f * Dv, t) * Ex(t - .11f, 90) * .2f) : 0.f; return A + B; }); Room(C, .2f, .12f); break; }   // weapon switch, a two part clack
		case 22: { FNoise N(Sd, .25f); C = Gen(.25f, [N, Dv](float t) mutable { return Sn(62.f * Dv, t) * Ex(t, 30) * .7f + N() * 3.f * Ex(t, 45) * .6f + N.Hp() * Ex(t, 110) * .2f; }); Room(C, .25f, .15f); break; }   // landing thud
		case 23: { FNoise N(Sd, .3f); C = Gen(.22f, [N, Dv](float t) mutable { return N() * 2.f * FMath::Sin(PI * FMath::Min(1.f, t / .22f)) * .35f + Saw((150.f - 40.f * t / .22f) * Dv, t) * FMath::Sin(PI * FMath::Min(1.f, t / .22f)) * .1f; }); break; }   // jump effort and cloth
		case 24: { FNoise N(Sd, .2f); C = Gen(.2f, [N, Dv](float t) mutable { return Sn(Sweep(130.f, 55.f, t, .08f) * Dv, t) * Ex(t, 28) * .7f + N() * 3.f * Ex(t, 35) * .55f + N.Hp() * Ex(t, 90) * .25f; }); Room(C, .2f, .12f); break; }   // bullet hitting flesh
		case 25: { FNoise N(Sd, .15f); C = Gen(.7f, [N, Dv](float t) mutable { const float E = FMath::Sin(PI * FMath::Min(1.f, t / .7f)); return N() * 5.f * E * E * (.6f + .4f * Sn(9.f, t)) * .45f + N.Hp() * E * .1f; }); break; }   // rocket whoosh
		case 26: C = Gen(.55f, [Dv](float t) { const float E = Ex(t, 5.f); return (Sn(523.f * Dv, t) + .4f * Sn(784.f, t) * (t > .08f ? 1.f : 0.f)) * E * .35f + Sn(1046.f, t) * Ex(t, 9) * .12f; }); Room(C, .3f, .3f); break;   // health: soft rising chime
		case 27: { FNoise N(Sd, .6f); C = Gen(.2f, [N, Dv](float t) mutable { const float B = t > .07f ? (t - .07f) : -1.f; return N.Hp() * Ex(t, 120) * .4f + Sn(330.f * Dv, t) * Ex(t, 70) * .3f + (B >= 0.f ? N.Hp() * Ex(B, 130) * .45f + Sn(480.f, t) * Ex(B, 80) * .25f : 0.f); }); Room(C, .2f, .12f); break; }   // ammo: metal clack
		case 28: { FNoise N(Sd, .5f); C = Gen(.7f, [N, Dv](float t) mutable { return (Sn(310.f * Dv, t) + .7f * Sn(497.f, t) + .5f * Sn(803.f, t) + .35f * Sn(1291.f, t)) * Ex(t, 6.f) * .22f + N.Hp() * Ex(t, 70) * .35f; }); Room(C, .4f, .4f); break; }   // armour: heavy metal clank
		default: { FNoise N(Sd, 1.f); C = Gen(.25f, [N, Dv](float t) mutable { return N.Hp() * Ex(t, 140) * .35f + Sn(Sweep(2600.f, 1000.f, t, .2f) * Dv, t) * Ex(t, 17) * .3f; }); Room(C, .4f, .2f); break; }                                 // ricochet
		}
		return C;
	}

	void Build()
	{
		const double T0 = FPlatformTime::Seconds();
		GClips.SetNum(Q3Sfx::Count * Variants);
		for (int32 i = 0; i < Q3Sfx::Count; i++) for (int32 v = 0; v < Variants; v++) GClips[i * Variants + v] = MakeClip(i, v);
		UE_LOG(LogTemp, Display, TEXT("Q3 audio: %d effect clips built in %.0f ms"), GClips.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
	}

	// Pan -1..1, Dark 0..1 (how much high end the distance has taken away)
	void Emit(UWorld* W, int32 Id, float Vol, float Pan = 0.f, float Dark = 0.f)
	{
		if (!W || Id < 0 || IsRunningDedicatedServer() || Q3Dedicated()) return;
		if (GClips.Num() == 0) Build();
		if (Id >= Q3Sfx::Count) return;
		const float V = FMath::Clamp(Vol * Q3Sfx::Effects * Q3Sfx::Master, 0.f, 1.f);
		if (V <= .003f) return;
		const FClip& C = GClips[Id * Variants + FMath::RandRange(0, Variants - 1)];
		const float Pitch = FMath::FRandRange(.94f, 1.06f), A = FMath::Lerp(1.f, .12f, Dark);
		const int32 N = (int32)(C.Pcm.Num() / Pitch);
		TArray<int16> St; St.SetNumUninitialized(N * 2);
		const float Ang = (Pan + 1.f) * PI * .25f, Gl = FMath::Cos(Ang), Gr = FMath::Sin(Ang); float Lp = 0.f;
		for (int32 i = 0; i < N; i++)
		{
			const float P = i * Pitch; const int32 I0 = (int32)P; const float Fr = P - I0;
			const float X = (C.Pcm[I0] * (1.f - Fr) + C.Pcm[FMath::Min(I0 + 1, C.Pcm.Num() - 1)] * Fr);
			Lp += A * (X - Lp);
			St[i * 2] = (int16)(Lp * Gl * 1.41f); St[i * 2 + 1] = (int16)(Lp * Gr * 1.41f);
		}
		USoundWaveProcedural* S = NewObject<USoundWaveProcedural>();
		S->SetSampleRate(Rate); S->NumChannels = 2; S->Duration = N / (float)Rate; S->SoundGroup = SOUNDGROUP_Default; S->bLooping = false;
		S->QueueAudio((const uint8*)St.GetData(), St.Num() * sizeof(int16));
		UGameplayStatics::PlaySound2D(W, S, V);
	}

	// ---------------------------------------------------------------- music and ambience: procedural loops
	struct FLoop { TArray<int16> Pcm; TWeakObjectPtr<UAudioComponent> Comp; int32 Mode = -2; };
	FLoop GMusic[2], GAmb[2];

	TArray<int16> ToStereo(const TArray<float>& E, float Level)
	{
		const int32 N = E.Num(); float Pk = .001f; for (float X : E) Pk = FMath::Max(Pk, FMath::Abs(X));
		TArray<int16> Out; Out.SetNumUninitialized(N * 2);
		for (int32 i = 0; i < N; i++)
		{
			const float Fade = FMath::Min(1.f, FMath::Min(i, N - i) / (float)(Rate / 2)); const int16 V = (int16)(E[i] / Pk * Level * Fade * 30000.f);
			Out[i * 2] = V; Out[i * 2 + 1] = V;
		}
		return Out;
	}

	// four-chord progressions; each bar of the loop moves to the next chord and the pad cross-fades between them
	TArray<int16> MakeMusic(bool bBattle)
	{
		const float Dur = bBattle ? 38.4f : 48.f; const int32 N = (int32)(Dur * Rate);
		TArray<float> M; M.SetNumZeroed(N); FRandomStream R(bBattle ? 77 : 33);
		static const float Am[8] = { 110.f, 130.81f, 146.83f, 164.81f, 196.f, 220.f, 261.63f, 329.63f };
		static const float Dark[4][4] = { { 55.f, 82.41f, 110.f, 130.81f }, { 43.65f, 87.31f, 130.81f, 174.61f }, { 73.42f, 110.f, 146.83f, 174.61f }, { 41.2f, 82.41f, 123.47f, 164.81f } };     // Am F Dm E
		static const float Bat[4][4]  = { { 55.f, 82.41f, 110.f, 130.81f }, { 43.65f, 87.31f, 130.81f, 174.61f }, { 65.41f, 98.f, 130.81f, 164.81f }, { 49.f, 98.f, 123.47f, 146.83f } };       // Am F C G
		const float (*Ch)[4] = bBattle ? Bat : Dark;
		const float Bpm = 100.f, Beat = 60.f / Bpm, ChordLen = Dur / 4.f;
		float LpA = 0.f, Wind = 0.f, Wlp = 0.f;
		for (int32 i = 0; i < N; i++)
		{
			const float t = i / (float)Rate; float S = 0.f;
			const int32 Ci = (int32)(t / ChordLen) % 4, Cn = (Ci + 1) % 4; const float Ct = FMath::Fmod(t, ChordLen);
			const float X = FMath::Clamp((Ct - (ChordLen - 1.6f)) / 1.6f, 0.f, 1.f), Xs = X * X * (3.f - 2.f * X);        // cross-fade over the last 1.6 s of each chord
			const float Cut = .02f + .015f * (1.f + Sn(.06f, t));
			float Pad = 0.f; for (int32 k = 0; k < 4; k++) { Pad += (Saw(Ch[Ci][k] * 1.003f, t) + Saw(Ch[Ci][k] * .997f, t)) * (1.f - Xs) + (Saw(Ch[Cn][k] * 1.003f, t) + Saw(Ch[Cn][k] * .997f, t)) * Xs; }
			LpA += Cut * (Pad - LpA); S += LpA * (bBattle ? .17f : .26f);
			const float Root = Ch[Ci][0] * (1.f - Xs) + Ch[Cn][0] * Xs;
			if (!bBattle)
			{
				S += Sn(Root, t) * (.16f + .06f * Sn(.11f, t));                                                                  // sub drone follows the chord
				Wind += .002f * ((R.FRand() * 2.f - 1.f) - Wind); Wlp += .02f * (Wind * 40.f - Wlp); S += Wlp * (.08f + .07f * Sn(.07f, t));
				const float Hb = FMath::Fmod(t, 3.2f); S += Sn(48.f, Hb) * Ex(Hb, 9) * .22f + (Hb > .35f ? Sn(48.f, Hb - .35f) * Ex(Hb - .35f, 10) * .16f : 0.f);      // heartbeat
				const float Mt = FMath::Fmod(t + 7.f, 11.f); S += (Sn(412.f, Mt) + .5f * Sn(691.f, Mt) + .35f * Sn(1103.f, Mt)) * Ex(Mt, 1.6f) * .035f;              // distant metal
				const float Sw = FMath::Fmod(t, 16.f) / 16.f; S += Saw(Root * 1.5f, t) * FMath::Sin(Sw * PI) * FMath::Sin(Sw * PI) * .045f;                           // slow horn swell
			}
			else
			{
				const float Bt = FMath::Fmod(t, Beat); const int32 BI = (int32)(t / Beat);
				if (BI % 2 == 0 || BI % 8 == 7) S += Sn(Sweep(130.f, 42.f, Bt, .09f), Bt) * Ex(Bt, 11) * .55f;                      // kick
				if (BI % 2 == 1) S += (R.FRand() * 2.f - 1.f) * Ex(Bt, 17) * .26f + Sn(190.f, Bt) * Ex(Bt, 24) * .2f;                // snare
				const float H8 = FMath::Fmod(t, Beat * .5f); S += (R.FRand() * 2.f - 1.f) * Ex(H8, 70) * (BI % 2 ? .06f : .04f);       // hats
				static const int32 Riff[16] = { 0, 0, 2, 0, 3, 0, 2, 0, 0, 0, 4, 0, 3, 2, 1, 0 };
				const float E8 = Beat * .5f; const int32 Ei = (int32)(t / E8) % 16; const float Et = FMath::Fmod(t, E8);
				S += Saw(Am[Riff[Ei]] * .5f * (Root * 2.f / 110.f), t) * Ex(Et, 7) * .2f * FMath::Min(1.f, Et * 80.f);                // bass riff follows the chord
			}
			const float Ph = bBattle ? Beat * 2.f : 3.2f; const int32 Ni = (int32)(t / Ph); const float Nt = FMath::Fmod(t, Ph);
			FRandomStream Nr(Ni * 13 + 5); if (Nr.FRand() < (bBattle ? .7f : .55f)) { const float F = Am[Nr.RandRange(2, 7)] * (bBattle ? 2.f : 1.f); S += (Sn(F, t) + .3f * Sn(F * 2.f, t) + .12f * Sn(F * 3.f, t)) * Ex(Nt, bBattle ? 3.f : 1.1f) * FMath::Min(1.f, Nt * 30.f) * (bBattle ? .1f : .14f); }
			M[i] = S;
		}
		TArray<float> E = M; const int32 D1 = (int32)(.43f * Rate), D2 = (int32)(.77f * Rate);
		for (int32 i = 0; i < N; i++) { if (i >= D1) E[i] += M[i - D1] * .3f; if (i >= D2) E[i] += M[i - D2] * .18f; }
		return ToStereo(E, .85f);
	}

	// ambient beds, 36 s loops: 0 = dungeon (rumble, drips, torch crackle, far-off moans), 1 = outdoors (wind gusts, birdsong, rustling leaves)
	TArray<int16> MakeAmbient(bool bOutdoor)
	{
		const float Dur = 36.f; const int32 N = (int32)(Dur * Rate);
		TArray<float> M; M.SetNumZeroed(N); FRandomStream R(bOutdoor ? 501 : 502);
		FNoise Lo(R.RandRange(1, 9999), .01f), Mid(R.RandRange(1, 9999), .08f), Hi(R.RandRange(1, 9999), .9f);
		auto Event = [&](float At, float Len, auto&& Fn) { const int32 S0 = (int32)(At * Rate), L = (int32)(Len * Rate); for (int32 k = 0; k < L && S0 + k < N; k++) M[S0 + k] += Fn(k / (float)Rate); };
		for (int32 i = 0; i < N; i++)
		{
			const float t = i / (float)Rate; float S;
			if (!bOutdoor) S = Lo() * 14.f * (.7f + .3f * Sn(.09f, t)) + Mid() * 1.6f * (.5f + .5f * Sn(.13f, t + 2.f));
			else { const float G = .35f + .65f * FMath::Pow(.5f + .5f * Sn(.11f, t), 2.f) * (.7f + .3f * Sn(.31f, t)); S = Mid() * 3.2f * G + Lo() * 10.f * G * .6f + Hi.Hp() * .05f * (.4f + .6f * Sn(.8f, t) * Sn(.8f, t)) * G; }
			M[i] = S * (bOutdoor ? .35f : .3f);
		}
		if (!bOutdoor)
		{
			for (float At = 1.2f; At < Dur - 2.f; At += R.FRandRange(1.8f, 5.2f))                                                       // water drips with a little echo
			{
				const float F = R.FRandRange(1100.f, 2300.f), V = R.FRandRange(.25f, .55f);
				Event(At, .9f, [=](float u) { const float G = FMath::Sin(2.f * PI * (F + 600.f * Ex(u, 60)) * u) * Ex(u, 38) * V; const float E1 = u > .17f ? FMath::Sin(2.f * PI * F * (u - .17f)) * Ex(u - .17f, 40) * V * .35f : 0.f; const float E2 = u > .31f ? FMath::Sin(2.f * PI * F * (u - .31f)) * Ex(u - .31f, 44) * V * .15f : 0.f; return (G + E1 + E2) * .55f; });
			}
			for (float At = 0.6f; At < Dur - 1.f; At += R.FRandRange(.5f, 2.4f))                                                       // torch crackle
			{
				FNoise Pn(R.RandRange(1, 99999), .9f); const float V = R.FRandRange(.1f, .5f), D = R.FRandRange(60.f, 160.f);
				Event(At, .12f, [=](float u) mutable { return Pn.Hp() * Ex(u, D) * V * .4f; });
			}
			for (int32 k = 0; k < 3; k++)                                                                                              // far-off moans
			{
				const float At = 4.f + k * 11.f + R.FRandRange(-1.5f, 1.5f), F0 = R.FRandRange(70.f, 110.f); FNoise Mn(R.RandRange(1, 99999), .05f);
				Event(At, 4.2f, [=](float u) mutable { const float Env = FMath::Sin(PI * u / 4.2f); const float F = F0 * (1.f + .25f * Sn(.4f, u) - .15f * u / 4.2f); return (Saw(F, u) * .5f + Sn(F * 2.f, u) * .3f + Mn() * 5.f) * Env * Env * .06f; });
			}
		}
		else
		{
			for (float At = .5f; At < Dur - 2.f; At += R.FRandRange(2.5f, 7.f))                                                        // birds, in short groups of chirps
			{
				const int32 Count = R.RandRange(2, 5); const float Base = R.FRandRange(2600.f, 4600.f), Gap = R.FRandRange(.11f, .2f), V = R.FRandRange(.08f, .2f), Slope = R.FRandRange(-1.f, 1.f);
				for (int32 c = 0; c < Count; c++)
					Event(At + c * Gap, .1f, [=](float u) { const float F = Base * (1.f + Slope * .35f * (u / .1f - .3f) + .08f * Sn(60.f, u)); return Sn(F, u) * FMath::Sin(PI * FMath::Min(1.f, u / .09f)) * V; });
			}
			for (float At = 3.f; At < Dur - 3.f; At += R.FRandRange(9.f, 17.f))                                                        // a far-off crow
				Event(At, .5f, [=](float u) { const float F = 520.f * (1.f - .35f * u / .5f); return (Saw(F, u) * .5f + Sn(F * 2.f, u) * .2f) * FMath::Sin(PI * u / .5f) * .05f; });
		}
		return ToStereo(M, bOutdoor ? .55f : .6f);
	}

	void LoopTick(UWorld* W, FLoop& L, TArray<int16> (*Make)(bool), bool bFlag, int32 Mode, float Vol)
	{
		UAudioComponent* Cur = L.Comp.Get();
		if (Mode < 0 || Vol <= .003f) { if (Cur && Cur->IsPlaying()) Cur->FadeOut(1.2f, 0.f); L.Mode = -2; return; }
		if (Cur && L.Mode == Mode && Cur->IsPlaying()) { Cur->SetVolumeMultiplier(Vol); return; }
		if (Cur) Cur->FadeOut(1.2f, 0.f);
		if (L.Pcm.Num() == 0) { const double T0 = FPlatformTime::Seconds(); L.Pcm = Make(bFlag); UE_LOG(LogTemp, Display, TEXT("Q3 audio: loop built in %.0f ms, %.0f s long"), (FPlatformTime::Seconds() - T0) * 1000.0, L.Pcm.Num() / 2.0 / Rate); }
		USoundWaveProcedural* S = NewObject<USoundWaveProcedural>();
		S->SetSampleRate(Rate); S->NumChannels = 2; S->Duration = L.Pcm.Num() / 2.f / Rate; S->SoundGroup = SOUNDGROUP_Default; S->bLooping = false;
		S->QueueAudio((const uint8*)L.Pcm.GetData(), L.Pcm.Num() * sizeof(int16));
		L.Comp = UGameplayStatics::SpawnSound2D(W, S, Vol, 1.f, 0.f, nullptr, false, true); L.Mode = Mode;
	}
}

void Q3Sfx::Play2D(UWorld* W, int32 Id, float Vol) { Emit(W, Id, Vol); }

void Q3Sfx::LocalPlay(UWorld* W, int32 Id, const FVector& At, float Vol)
{
	if (!W) return;
	FVector Ear = At, Right = FVector::RightVector;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0)) if (PC->PlayerCameraManager) { Ear = PC->PlayerCameraManager->GetCameraLocation(); Right = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetScaledAxis(EAxis::Y); }
	const float D = FVector::Dist(Ear, At);
	const FVector Dir = D > 1.f ? (At - Ear) / D : FVector::ZeroVector;
	const float Pan = D < 150.f ? 0.f : FMath::Clamp((float)FVector::DotProduct(Dir, Right) * .9f, -.9f, .9f);
	Emit(W, Id, Vol * FMath::Clamp(1.1f - D / 3500.f, 0.f, 1.f), Pan, FMath::Clamp(D / 4500.f, 0.f, .9f));
}

void Q3Sfx::MusicTick(UWorld* W, int32 Mode)
{
	if (!W || IsRunningDedicatedServer() || Q3Dedicated()) return;
	const float Vol = FMath::Clamp(Master * Music, 0.f, 1.f);
	for (int32 s = 0; s < 2; s++) LoopTick(W, GMusic[s], MakeMusic, s == 1, Mode == s ? s : -1, Vol);
}

void Q3Sfx::AmbientTick(UWorld* W, int32 Mode)
{
	if (!W || IsRunningDedicatedServer() || Q3Dedicated()) return;
	const float Vol = FMath::Clamp(Master * Effects * .7f, 0.f, 1.f);
	for (int32 s = 0; s < 2; s++) LoopTick(W, GAmb[s], MakeAmbient, s == 1, Mode == s ? s : -1, Vol);
}

#include "Q3GameMode.h"
void Q3Sfx::Play(UWorld* W, int32 Id, const FVector& At, float Vol, AActor* SkipOwner)
{
	if (!W) return;
	AQ3GameMode* D = AQ3GameMode::Get(W);
	if (D && D->IsNetGame() && D->HasAuthority()) D->McSfx(Id, At, Vol, SkipOwner); else LocalPlay(W, Id, At, Vol);
}
