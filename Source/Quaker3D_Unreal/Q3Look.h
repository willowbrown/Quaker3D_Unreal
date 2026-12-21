#pragma once
// What a person looks like: male or female, skin, hair, eyes and ten face sliders (0..100, 50 is average). Saved in the settings, sent to other players as short text,
// and made up at random for bots. Same format as the Unity edition.
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"
#include "Math/RandomStream.h"

struct FQ3Look
{
	static constexpr int32 NF = 10;
	static const TCHAR* FaceName(int32 I) { static const TCHAR* N[NF] = { TEXT("Eye size"), TEXT("Eye spacing"), TEXT("Brow height"), TEXT("Nose size"), TEXT("Lip fullness"), TEXT("Mouth width"), TEXT("Chin length"), TEXT("Jaw width"), TEXT("Forehead height"), TEXT("Cheek fullness") }; return N[I]; }
	static constexpr int32 NHair = 6, NHairCol = 8, NEye = 6;
	static const TCHAR* HairStyleName(int32 I) { static const TCHAR* N[NHair] = { TEXT("Buzz cut"), TEXT("Short"), TEXT("Side part"), TEXT("Long"), TEXT("Ponytail"), TEXT("Bun") }; return N[I]; }
	static const TCHAR* HairName(int32 I) { static const TCHAR* N[NHairCol] = { TEXT("Black"), TEXT("Dark brown"), TEXT("Brown"), TEXT("Auburn"), TEXT("Blonde"), TEXT("Ginger"), TEXT("Grey"), TEXT("White") }; return N[I]; }
	static const TCHAR* EyeName(int32 I) { static const TCHAR* N[NEye] = { TEXT("Brown"), TEXT("Dark"), TEXT("Blue"), TEXT("Green"), TEXT("Grey"), TEXT("Hazel") }; return N[I]; }

	int32 Female = 0, Skin = 30, HairStyle = 1, HairCol = 1, EyeCol = 0;
	int32 F[NF];
	FQ3Look() { for (int32 i = 0; i < NF; i++) F[i] = 50; }

	FLinearColor SkinColor() const
	{
		const FLinearColor A(.96f, .8f, .68f), B(.72f, .5f, .35f), C(.24f, .14f, .09f);
		return Skin < 50 ? FMath::Lerp(A, B, Skin / 50.f) : FMath::Lerp(B, C, (Skin - 50) / 50.f);
	}
	FLinearColor HairColor() const
	{
		static const FLinearColor H[NHairCol] = { { .04f, .035f, .03f }, { .16f, .09f, .05f }, { .3f, .19f, .09f }, { .38f, .13f, .07f }, { .8f, .65f, .32f }, { .7f, .3f, .1f }, { .5f, .5f, .52f }, { .88f, .88f, .86f } };
		return H[FMath::Clamp(HairCol, 0, NHairCol - 1)];
	}
	FLinearColor EyeColor() const
	{
		static const FLinearColor E[NEye] = { { .3f, .17f, .08f }, { .1f, .06f, .04f }, { .2f, .45f, .85f }, { .2f, .6f, .3f }, { .5f, .55f, .6f }, { .5f, .38f, .12f } };
		return E[FMath::Clamp(EyeCol, 0, NEye - 1)];
	}
	FLinearColor LipColor() const { return FMath::Lerp(SkinColor(), Female ? FLinearColor(.75f, .22f, .26f) : FLinearColor(.6f, .3f, .28f), Female ? .55f : .3f); }
	float Sl(int32 I) const { return (F[I] - 50) / 50.f; }                // -1..1

	FString ToStr() const
	{
		FString S = FString::Printf(TEXT("%d,%d,%d,%d,%d"), Female, Skin, HairStyle, HairCol, EyeCol);
		for (int32 i = 0; i < NF; i++) S += FString::Printf(TEXT(",%d"), F[i]);
		return S;
	}
	static FQ3Look Parse(const FString& S)
	{
		FQ3Look L; TArray<FString> P; S.ParseIntoArray(P, TEXT(","));
		auto G = [&](int32 I, int32 D, int32 Mx) { return P.IsValidIndex(I) && P[I].IsNumeric() ? FMath::Clamp(FCString::Atoi(*P[I]), 0, Mx) : D; };
		L.Female = G(0, 0, 1); L.Skin = G(1, 30, 100); L.HairStyle = G(2, 1, NHair - 1); L.HairCol = G(3, 1, NHairCol - 1); L.EyeCol = G(4, 0, NEye - 1);
		for (int32 i = 0; i < NF; i++) L.F[i] = G(5 + i, 50, 100);
		return L;
	}
	static FQ3Look Random(int32 Seed, int32 InFemale = -1)
	{
		FRandomStream R(Seed * 7919 + 13); FQ3Look L;
		L.Female = InFemale >= 0 ? InFemale : (R.FRand() < .5f ? 1 : 0);
		L.Skin = R.RandRange(0, 100); L.HairCol = R.RandRange(0, NHairCol - 1); L.EyeCol = R.RandRange(0, NEye - 1);
		L.HairStyle = L.Female ? R.RandRange(1, NHair - 1) : R.RandRange(0, 2);
		for (int32 i = 0; i < NF; i++) L.F[i] = FMath::Clamp(FMath::RoundToInt(50.f + (R.FRand() + R.FRand() - 1.f) * 55.f), 0, 100);
		return L;
	}
	static FQ3Look& Mine()
	{
		static FQ3Look M; static bool bLoaded = false;
		if (!bLoaded) { bLoaded = true; FString S; if (GConfig->GetString(TEXT("Quaker3D"), TEXT("Look"), S, GGameUserSettingsIni)) M = Parse(S); }
		return M;
	}
	static void SaveMine() { GConfig->SetString(TEXT("Quaker3D"), TEXT("Look"), *Mine().ToStr(), GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
};
