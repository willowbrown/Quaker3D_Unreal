#pragma once
// A detailed soldier built from primitives (Unity-style axes: X right, Y up, Z forward, metres). Used for bots and for the other players you see in multiplayer.
#include "Q3Common.h"

namespace Q3Human
{
	struct FHuman { USceneComponent* LegL = nullptr; USceneComponent* LegR = nullptr; USceneComponent* ArmL = nullptr; USceneComponent* ArmR = nullptr; UStaticMeshComponent* Gun = nullptr; };

	inline FHuman Build(AActor* O, USceneComponent* Model, const FLinearColor& TC, const FLinearColor& CC, int32 Cls, int32 Seed, TArray<UStaticMeshComponent*>* Parts)
	{
		FHuman H;
		auto A = [&](USceneComponent* Par, int32 K, float X, float Y, float Z, float SX, float SY, float SZ, const FLinearColor& C, float EX = 0.f, float EY = 0.f, float EZ = 0.f)
		{
			UStaticMeshComponent* M = Q3::Prim(O, Par, K, X, Y, Z, SX, SY, SZ, C, EX, EY, EZ);
			if (Parts) Parts->Add(M);
			return M;
		};
		auto Tn = [](const FLinearColor& C, float F) { return FLinearColor(C.R * F, C.G * F, C.B * F, 1.f); };
		static const FLinearColor SkinTones[4] = { { .8f, .6f, .45f }, { .62f, .43f, .31f }, { .4f, .27f, .19f }, { .88f, .7f, .58f } };
		static const FLinearColor HairTones[4] = { { .05f, .03f, .02f }, { .2f, .12f, .05f }, { .33f, .24f, .1f }, { .1f, .1f, .12f } };
		const int32 Sd = FMath::Abs(Seed);
		const FLinearColor Skin = SkinTones[Sd % 4], Hair = HairTones[(Sd / 4) % 4];
		const FLinearColor Olive(.12f, .14f, .09f), Uniform = FMath::Lerp(Tn(TC, .3f), Olive, .6f), Pants = FMath::Lerp(Tn(TC, .22f), FLinearColor(.1f, .11f, .09f), .65f);
		const FLinearColor Vest(.08f, .09f, .065f), Boot(.035f, .028f, .022f), Glove(.035f, .035f, .04f), Leather(.07f, .045f, .03f), Brass(.6f, .42f, .12f), Steel(.35f, .36f, .4f), White(.9f, .9f, .88f), Black(.012f, .012f, .015f);
		const FLinearColor Helm = Cls == 5 ? FLinearColor(.95f, .78f, .08f) : FMath::Lerp(Tn(CC, .3f), FLinearColor(.14f, .16f, .1f), .55f), Pack(.1f, .11f, .075f), Gun(.045f, .045f, .05f), Wood(.28f, .17f, .09f);
		const float B = Cls == 4 ? 1.25f : Cls == 0 ? .92f : 1.f;

		H.LegL = Q3::Pivot(O, Model, -.15f * B, -.25f, 0); H.LegR = Q3::Pivot(O, Model, .15f * B, -.25f, 0);
		for (int32 s = -1; s <= 1; s += 2)
		{
			USceneComponent* Lg = s < 0 ? H.LegL : H.LegR;
			A(Lg, 0, 0, -.15f, 0, .2f * B, .32f, .22f * B, Pants);                                     // thigh
			A(Lg, 0, s * .105f * B, -.17f, 0, .04f, .12f, .14f, Tn(Pants, .8f));                       // cargo pocket
			A(Lg, 1, 0, -.32f, .09f, .15f * B, .15f, .1f, Vest);                                       // knee pad
			A(Lg, 0, 0, -.46f, 0, .16f * B, .26f, .18f * B, Pants);                                    // shin
			A(Lg, 0, 0, -.5f, 0, .19f * B, .03f, .2f * B, Tn(Pants, .6f));                             // trouser bloused over the boot
			A(Lg, 0, 0, -.57f, .03f, .18f * B, .16f, .27f * B, Boot);                                  // boot
			A(Lg, 1, 0, -.6f, .15f, .17f * B, .1f, .12f, Boot);                                        // toe cap
			A(Lg, 0, 0, -.645f, .045f, .19f * B, .035f, .31f * B, Black);                              // sole
			A(Lg, 0, 0, -.55f, .13f, .1f, .02f, .06f, Tn(Boot, 3.f));                                  // laces
		}
		A(Model, 0, 0, -.1f, 0, .44f * B, .16f, .27f * B, Pants);                                       // hips
		A(Model, 0, 0, -.015f, 0, .47f * B, .05f, .3f * B, Leather);                                    // belt
		A(Model, 0, 0, -.015f, .152f * B, .07f, .04f, .015f, Brass);                                    // buckle
		for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .2f * B, -.02f, .1f, .08f, .1f, .07f, Leather);       // belt pouches
		A(Model, 0, 0, .07f, 0, .44f * B, .2f, .25f * B, Uniform);                                      // abdomen
		A(Model, 0, 0, .27f, 0, .5f * B, .26f, .28f * B, Uniform);                                      // chest
		A(Model, 0, 0, .26f, .02f, .52f * B, .28f, .31f * B, Vest);                                     // tactical vest
		A(Model, 0, 0, .28f, .18f * B, .34f * B, .24f, .04f, Tn(Vest, 1.3f));                            // front plate
		for (int32 i = -1; i <= 1; i++) A(Model, 0, i * .12f * B, .15f, .19f * B, .09f, .12f, .06f, Tn(Vest, .8f));   // magazine pouches
		for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .14f * B, .41f, 0, .08f, .04f, .3f * B, Vest);              // shoulder straps
		A(Model, 0, -.14f * B, .36f, .178f * B, .1f, .07f, .012f, Tn(TC, 1.3f));                        // team patch
		A(Model, 0, 0, .4f, .17f * B, .03f, .05f, .008f, Steel);                                        // dog tags
		A(Model, 0, 0, .25f, -.24f * B, .34f * B, .38f, .17f * B, Pack);                                // backpack
		A(Model, 2, 0, .49f, -.24f * B, .12f, .34f * B, .12f, Tn(Pack, .7f), 0, 0, 90.f);               // bedroll
		A(Model, 0, 0, .12f, -.33f * B, .26f * B, .12f, .06f, Tn(Pack, 1.3f));                          // rear pouch
		A(Model, 2, 0, .46f, 0, .11f, .1f, .11f, Skin);                                                 // neck
		A(Model, 1, 0, .6f, .01f, .24f, .28f, .26f, Skin);                                              // head
		A(Model, 1, 0, .53f, .03f, .2f, .14f, .2f, Skin);                                               // jaw
		A(Model, 0, 0, .585f, .135f, .035f, .06f, .05f, Tn(Skin, .88f));                                // nose
		A(Model, 1, 0, .53f, .125f, .1f, .04f, .04f, Tn(Skin, .95f));                                   // chin
		for (int32 s = -1; s <= 1; s += 2)
		{
			A(Model, 1, s * .125f, .59f, 0, .035f, .07f, .05f, Tn(Skin, .9f));                          // ear
			A(Model, 1, s * .055f, .62f, .112f, .045f, .03f, .02f, White);                              // eye
			A(Model, 1, s * .055f, .62f, .125f, .022f, .022f, .012f, Black);                            // pupil
			A(Model, 0, s * .055f, .65f, .118f, .07f, .012f, .02f, Hair);                               // brow
		}
		A(Model, 0, 0, .525f, .125f, .08f, .012f, .015f, FLinearColor(.4f, .18f, .17f));                // mouth
		A(Model, 1, 0, .67f, -.04f, .25f, .14f, .25f, Hair);                                            // hair at the back
		if (Sd % 3 == 0) A(Model, 1, 0, .52f, .045f, .205f, .12f, .2f, Tn(Hair, 1.5f));                 // stubble
		A(Model, 1, 0, .69f, 0, .32f, .2f, .34f, Helm);                                                  // helmet
		A(Model, 0, 0, .625f, 0, .33f, .025f, .35f, Tn(Helm, .8f));                                      // brim
		A(Model, 2, 0, .655f, 0, .325f, .03f, .345f, CC);                                                // class colour band
		A(Model, 0, 0, .715f, .155f, .06f, .05f, .04f, Black);                                           // night-vision mount
		for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .11f, .55f, .07f, .012f, .1f, .012f, Leather);    // chin strap

		H.ArmL = Q3::Pivot(O, Model, -.34f * B, .38f, 0); H.ArmR = Q3::Pivot(O, Model, .34f * B, .38f, 0);
		for (int32 s = -1; s <= 1; s += 2)
		{
			USceneComponent* Ar = s < 0 ? H.ArmL : H.ArmR;
			A(Ar, 1, 0, -.01f, 0, .17f, .17f, .17f, Uniform);                                           // shoulder
			A(Ar, 0, 0, -.14f, 0, .12f, .26f, .12f, Uniform);                                           // upper arm
			A(Ar, 1, 0, -.285f, -.04f, .12f, .1f, .1f, Vest);                                           // elbow pad
			A(Ar, 0, 0, -.42f, 0, .1f, .25f, .1f, Uniform);                                             // forearm
			A(Ar, 0, 0, -.5f, 0, .088f, .1f, .088f, Skin);                                              // rolled sleeve, bare wrist
			A(Ar, 0, 0, -.58f, .01f, .1f, .1f, .11f, Glove);                                            // glove
			A(Ar, 0, 0, -.63f, .035f, .09f, .05f, .09f, Glove);                                         // knuckles
			A(Ar, 0, s * .055f, -.6f, .05f, .03f, .06f, .045f, Glove);                                  // thumb
		}
		A(H.ArmL, 0, 0, -.11f, 0, .135f, .07f, .135f, Tn(TC, 1.3f));                                    // team armband
		A(H.ArmR, 0, .068f, -.1f, 0, .02f, .1f, .08f, Tn(CC, 1.2f));                                    // sleeve patch
		H.Gun = A(H.ArmR, 0, 0, -.5f, .3f, .09f, .1f, .5f, Gun);                                         // the rifle: body
		A(H.ArmR, 0, 0, -.49f, .5f, .075f, .08f, .2f, Wood);                                             // handguard
		A(H.ArmR, 2, 0, -.5f, .68f, .03f, .18f, .03f, Steel, 90.f, 0, 0);                                // barrel
		A(H.ArmR, 0, 0, -.58f, .24f, .045f, .13f, .07f, Gun, -10.f, 0, 0);                               // magazine
		A(H.ArmR, 0, 0, -.52f, 0, .06f, .1f, .2f, Wood);                                                 // stock
		A(H.ArmR, 0, 0, -.44f, .4f, .03f, .04f, .03f, Steel);                                            // sight
		switch (Cls)
		{
		case 1: A(Model, 0, 0, .3f, .2f * B, .3f * B, .2f, .035f, Tn(CC, .45f)); A(Model, 0, 0, .12f, .2f * B, .3f * B, .12f, .035f, Tn(CC, .45f)); break;                                                                       // armour plate
		case 2: A(Model, 2, 0, .22f, -.36f * B, .16f, .3f, .16f, FLinearColor(.8f, .15f, .1f)); A(Model, 2, .1f, .3f, -.3f, .03f, .2f, .03f, Black, 60.f, 0, 0); break;   // fuel tank and hose
		case 3: A(Model, 2, .26f * B, .5f, .05f, .08f, .5f, .08f, FLinearColor(.25f, .27f, .25f), 90.f, 0, 0); break;                              // rocket tube
		case 4: for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .3f * B, .43f, 0, .2f, .1f, .3f, CC); break;                                    // heavy shoulder armour
		case 5: A(Model, 0, 0, .65f, 0, .4f, .02f, .42f, Helm); break;                                                                               // hard hat brim
		case 6: A(Model, 0, 0, .3f, .2f * B, .2f, .07f, .02f, White); A(Model, 0, 0, .3f, .2f * B, .07f, .2f, .02f, White); break;                    // white cross
		case 7: A(Model, 0, 0, .64f, .14f, .2f, .06f, .04f, FLinearColor(.1f, .8f, .9f)); break;                                                   // scope visor
		case 8: A(Model, 0, 0, .54f, .105f, .22f, .18f, .1f, Black); A(Model, 0, 0, .63f, .125f, .24f, .05f, .03f, Black); break;                      // mask and glasses
		}
		return H;
	}
}
