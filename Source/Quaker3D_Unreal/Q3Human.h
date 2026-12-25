#pragma once
// A detailed soldier built from primitives (Unity-style axes: X right, Y up, Z forward, metres). Used for bots and for the other players you see in multiplayer.
#include "Q3Look.h"
#include "Q3Common.h"
#include "Q3Soldier.h"
#include "Engine/World.h"

namespace Q3Human
{
	struct FHuman { USceneComponent* LegL = nullptr; USceneComponent* LegR = nullptr; USceneComponent* ArmL = nullptr; USceneComponent* ArmR = nullptr; UStaticMeshComponent* Gun = nullptr;
					  USceneComponent* ForeL = nullptr; USceneComponent* ForeR = nullptr; USceneComponent* Rifle = nullptr; USceneComponent* GripL = nullptr; USceneComponent* GripR = nullptr; };

	inline FHuman Build(AActor* O, USceneComponent* Model, const FLinearColor& TC, const FLinearColor& CC, int32 Cls, const FQ3Look& L, bool bHelmet, TArray<UStaticMeshComponent*>* Parts)
	{
		FHuman H;
		auto A = [&](USceneComponent* Par, int32 K, float X, float Y, float Z, float SX, float SY, float SZ, const FLinearColor& C, float EX = 0.f, float EY = 0.f, float EZ = 0.f)
		{
			UStaticMeshComponent* M = Q3::Prim(O, Par, K, X, Y, Z, SX, SY, SZ, C, EX, EY, EZ);
			if (Parts) Parts->Add(M);
			return M;
		};
		auto Tn = [](const FLinearColor& C, float F) { return FLinearColor(C.R * F, C.G * F, C.B * F, 1.f); };
		const bool Fm = L.Female != 0;
		const FLinearColor Skin = L.SkinColor(), SkinDk = Tn(Skin, .86f), Hair = L.HairColor();
		const FLinearColor Olive(.12f, .14f, .09f), Uniform = FMath::Lerp(Tn(TC, .3f), Olive, .6f), Pants = FMath::Lerp(Tn(TC, .22f), FLinearColor(.1f, .11f, .09f), .65f);
		const FLinearColor Vest(.08f, .09f, .065f), Boot(.035f, .028f, .022f), Leather(.07f, .045f, .03f), Brass(.6f, .42f, .12f), Steel(.35f, .36f, .4f), White(.9f, .9f, .88f), Black(.012f, .012f, .015f);
		const FLinearColor Helm = Cls == 5 ? FLinearColor(.95f, .78f, .08f) : FMath::Lerp(Tn(CC, .3f), FLinearColor(.14f, .16f, .1f), .55f), Pack(.1f, .11f, .075f), Gun(.045f, .045f, .05f), Wood(.28f, .17f, .09f);
		const float B = Cls == 4 ? 1.25f : Cls == 0 ? .92f : 1.f;


		const float Sh = Fm ? .86f : 1.f, Hp = Fm ? 1.12f : 1.f;                                                 // shoulder width, hip width
		const float WaistW = Fm ? .27f : .3f, ChestW = (Fm ? .42f : .54f), ShoulderW = (Fm ? .46f : .6f);              // broad at the top, narrow at the waist

		// legs: long and slender, with a thigh, knee, calf and a boot
		H.LegL = Q3::Pivot(O, Model, -.115f * B * Hp, -.25f, 0); H.LegR = Q3::Pivot(O, Model, .115f * B * Hp, -.25f, 0);
		for (int32 s = -1; s <= 1; s += 2)
		{
			USceneComponent* Lg = s < 0 ? H.LegL : H.LegR;
			A(Lg, 1, 0, -.16f, 0, .135f * B * Hp, .42f, .14f * B * Hp, Pants);                          // thigh
			A(Lg, 0, s * .085f * B, -.17f, 0, .035f, .1f, .12f, Tn(Pants, .8f));                       // cargo pocket
			A(Lg, 1, 0, -.345f, .005f, .095f * B, .11f, .1f * B, Pants);                             // knee
			A(Lg, 1, 0, -.47f, 0, .092f * B, .3f, .092f * B, Pants);                                   // shin
			A(Lg, 1, 0, -.42f, -.02f, .1f * B, .17f, .105f * B, Pants);                               // calf
			A(Lg, 1, 0, -.345f, .062f, .1f * B, .1f, .05f, Vest);                                      // knee pad
			A(Lg, 0, 0, -.52f, 0, .145f * B, .03f, .15f * B, Tn(Pants, .6f));                          // trouser bloused over the boot
			A(Lg, 0, 0, -.57f, .03f, .15f * B, .14f, .24f * B, Boot);                                  // boot
			A(Lg, 1, 0, -.6f, .13f, .14f * B, .09f, .12f, Boot);                                       // toe cap
			A(Lg, 0, 0, -.645f, .045f, .16f * B, .035f, .28f * B, Black);                              // sole
			A(Lg, 0, 0, -.55f, .12f, .09f, .02f, .06f, Tn(Boot, 3.f));                                 // laces
		}
		// hips and pelvis (shown, with the belt on the narrow waist above them), then the torso widening to the shoulders
		A(Model, 1, 0, -.085f, 0, .38f * B * Hp, .22f, .25f * B, Pants);                                  // hips
		A(Model, 1, 0, -.02f, 0, (WaistW + .05f) * B, .12f, .235f * B, Pants);                           // lower belly
		A(Model, 0, 0, .0f, 0, (WaistW + .03f) * B, .05f, .25f * B, Leather);                             // belt on the waist
		A(Model, 0, 0, .0f, .125f * B, .06f, .035f, .015f, Brass);                                       // buckle
		for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * (WaistW * .5f + .02f) * B, -.01f, .07f, .07f, .09f, .06f, Leather);          // belt pouches
		A(Model, 1, 0, .1f, 0, WaistW * B, .22f, .22f * B, Uniform);                                      // waist
		A(Model, 1, 0, .27f, 0, ChestW * B, .3f, .27f * B, Uniform);                                      // rib cage
		A(Model, 1, 0, .41f, -.005f, ShoulderW * B, .12f, .22f * B, Uniform);                             // shoulders, the broadest part
		for (int32 s = -1; s <= 1; s += 2) A(Model, 1, s * .075f * B, .34f, .1f * B, Fm ? .15f : .17f, .14f, .1f, Uniform);   // chest muscle, or bust
		A(Model, 1, 0, .26f, .008f, ChestW * B * 1.03f, .25f, .275f * B, Vest);                                  // tactical vest (slim, following the body)
		A(Model, 1, 0, .3f, .128f * B, ChestW * B * .36f, .14f, .04f, Tn(Vest, 1.3f));                             // front plate
		for (int32 i = -1; i <= 1; i++) A(Model, 0, i * .09f * B, .14f, .115f * B, .07f, .1f, .05f, Tn(Vest, .8f));   // magazine pouches
		for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .11f * B, .39f, 0, .06f, .03f, .24f * B, Vest);               // shoulder straps
		A(Model, 0, -.12f * B, .34f, .14f * B, .09f, .06f, .012f, Tn(TC, 1.3f));                                   // team patch
		A(Model, 0, 0, .39f, .13f * B, .025f, .045f, .008f, Steel);                                                // dog tags
		A(Model, 0, 0, .24f, -.2f * B, .3f * B, .34f, .16f * B, Pack);                                             // backpack
		A(Model, 2, 0, .45f, -.2f * B, .11f, .3f * B, .11f, Tn(Pack, .7f), 0, 0, 90.f);                          // bedroll
		A(Model, 0, 0, .1f, -.28f * B, .24f * B, .11f, .06f, Tn(Pack, 1.3f));                                      // rear pouch
		A(Model, 2, 0, .46f, 0, .1f, .09f, .1f, SkinDk);                                                           // neck
		for (int32 s = -1; s <= 1; s += 2) A(Model, 1, s * .07f, .44f, -.005f, .1f, .07f, .1f, Uniform);            // trapezius

		// head and face: an egg shape; every feature sits on its surface, so the sliders can reshape the face
		{
			const float Fo = L.Sl(8), Ja = L.Sl(7), Ch = L.Sl(6), Ck = L.Sl(9), Es = L.Sl(0), Sp = L.Sl(1), Br = L.Sl(2), No = L.Sl(3), Li = L.Sl(4), Mo = L.Sl(5);
			const float rx = .12f * (Fm ? .94f : 1.f), ry = .14f + Fo * .017f, rz = .13f; const FVector Hc(0, .6f + Fo * .005f, .01f);
			auto Zs = [&](float dx, float dy) { return Hc.Z + rz * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square(dx / rx) - FMath::Square(dy / ry))); };
			const FLinearColor LipC = L.LipColor(), EyeC = L.EyeColor(), Pupil(.02f, .02f, .02f);
			A(Model, 1, Hc.X, Hc.Y, Hc.Z, rx * 2, ry * 2, rz * 2, Skin);                                                                   // skull
			A(Model, 1, 0, Hc.Y - .077f, Hc.Z + .015f, .144f + Ja * .029f + (Fm ? -.014f : .01f), .105f, .19f, Skin);                       // jaw
			A(Model, 1, 0, Hc.Y - .12f - Ch * .015f, Hc.Z + .072f, .058f + Ja * .01f, .043f + Ch * .012f, .048f, Skin);                     // chin
			const float Ckr = .034f + Ck * .01f;
			for (int32 s = -1; s <= 1; s += 2)
			{
				A(Model, 1, s * .062f, Hc.Y - .036f, Zs(.062f, -.036f) - .014f, Ckr * 2.f, Ckr * 1.5f, Ckr * 1.3f, Skin);                  // cheek
				A(Model, 1, s * (rx - .002f), Hc.Y - .01f, Hc.Z - .005f, .025f, .058f, .038f, SkinDk);                                    // ear
			}
			const float Ex = .046f + Sp * .01f, Ey = Hc.Y + .02f, Esz = .034f + Es * .007f;
			for (int32 s = -1; s <= 1; s += 2)
			{
				const float Z = Zs(Ex, .02f);
				A(Model, 1, s * Ex, Ey, Z - .002f, Esz * 1.5f, Esz * (Fm ? 1.f : .85f), .02f, White);                                       // eye white
				A(Model, 1, s * Ex, Ey, Z + .004f, Esz * .85f, Esz * .85f, .015f, EyeC);                                                     // iris
				A(Model, 1, s * Ex, Ey, Z + .008f, Esz * .4f, Esz * .4f, .012f, Pupil);                                                      // pupil
				A(Model, 0, s * Ex, Ey + .029f + Br * .01f + Esz * .3f, Zs(Ex, .05f + Br * .01f) + .001f, Esz * 1.9f, Fm ? .007f : .011f, .015f, Hair, 0, 0, s * (Fm ? -6.f : 4.f));   // brow
			}
			const float Ns = .024f + No * .007f;
			A(Model, 1, 0, Hc.Y - .015f, Zs(0, -.015f) + .003f, Ns * .8f, Ns * 1.5f, Ns * 1.3f, SkinDk);                                       // nose bridge
			A(Model, 1, 0, Hc.Y - .032f, Zs(0, -.032f) + .005f, Ns * 1.3f, Ns * .9f, Ns * 1.1f, SkinDk);                                       // nose tip
			const float Ly = Hc.Y - .065f, Lw = .062f + Mo * .017f, Lt = .014f + Li * .007f;
			A(Model, 1, 0, Ly + .004f, Zs(0, -.061f) + .0015f, Lw, Lt * .8f, .02f, LipC);                                                       // upper lip
			A(Model, 1, 0, Ly - .007f - Li * .002f, Zs(0, -.072f) + .0015f, Lw * .92f, Lt * 1.1f, .022f, LipC);                               // lower lip
			// hair
			const float Top = Hc.Y + ry * .5f; const float HY = ry * 1.5f;
			auto Cap = [&](float XOff, float YOff, float ZOff, float WX, float WY, float WZ) { A(Model, 1, XOff, Top + YOff, Hc.Z + ZOff, rx * WX, HY * WY, rz * WZ, Hair); };
			switch (L.HairStyle)
			{
			case 0: Cap(0, 0, -.007f, 2.06f, 1.f, 1.98f); break;                                                                                      // buzz cut
			case 1: Cap(0, .007f, -.01f, 2.14f, 1.f, 2.06f); break;
			case 2: Cap(0, .01f, -.01f, 2.16f, 1.f, 2.08f); A(Model, 1, .05f, Top + .05f, Hc.Z + .05f, rx * 1.2f, HY * .6f, rz, Hair); break;
			case 3: Cap(0, .01f, -.01f, 2.18f, 1.f, 2.1f); A(Model, 1, 0, Hc.Y - .1f, Hc.Z - .078f, rx * 2.f, .24f, rz * 1.f, Hair);
					for (int32 s = -1; s <= 1; s += 2) A(Model, 1, s * (rx + .002f), Hc.Y - .06f, Hc.Z - .01f, .04f, .15f, .07f, Hair); break;                  // long: down behind the head and over the shoulders
			case 4: Cap(0, .01f, -.01f, 2.16f, 1.f, 2.08f); A(Model, 1, 0, Hc.Y - .03f, Hc.Z - .15f, .05f, .16f, .05f, Hair, 25.f, 0, 0); break;      // ponytail
			default: Cap(0, .01f, -.01f, 2.16f, 1.f, 2.08f); A(Model, 1, 0, Hc.Y + ry * .95f, Hc.Z - .05f, .085f, .085f, .085f, Hair); break;      // bun
			}
		}
		if (bHelmet)
		{
			A(Model, 1, 0, .69f, 0, .31f, .2f, .33f, Helm);                                               // helmet
			A(Model, 0, 0, .625f, 0, .32f, .025f, .34f, Tn(Helm, .8f));                                    // brim
			A(Model, 2, 0, .655f, 0, .315f, .03f, .335f, CC);                                              // class colour band
			A(Model, 0, 0, .715f, .155f, .06f, .05f, .04f, Black);                                         // night-vision mount
			for (int32 s = -1; s <= 1; s += 2) A(Model, 0, s * .105f, .55f, .07f, .012f, .1f, .012f, Leather);    // chin strap
		}
		else A(Model, 2, 0, .655f, 0, .26f, .012f, .27f, CC);                                              // a headband in the class colour

		// arms: slender, with a shoulder, upper arm, elbow, bare forearm and a real hand
		H.ArmL = Q3::Pivot(O, Model, -(ShoulderW * .5f + .02f) * B, .38f, 0); H.ArmR = Q3::Pivot(O, Model, (ShoulderW * .5f + .02f) * B, .38f, 0);
		for (int32 s = -1; s <= 1; s += 2)
		{
			USceneComponent* Ar0 = s < 0 ? H.ArmL : H.ArmR; const float T = Fm ? .86f : 1.f;
			USceneComponent* Fore = Q3::Pivot(O, Ar0, 0, -.29f, 0); USceneComponent* Ar = Q3::Pivot(O, Fore, 0, .29f, 0);          // elbow joint, then the forearm and hand built in arm coordinates
			if (s < 0) H.ForeL = Fore; else H.ForeR = Fore;
			A(Ar0, 1, 0, -.01f, 0, .14f * T, .16f, .14f * T, Uniform);                                    // shoulder cap
			A(Ar0, 1, 0, -.15f, 0, .095f * T, .3f, .095f * T, Uniform);                                   // upper arm
			A(Ar0, 1, 0, -.29f, -.005f, .085f * T, .09f, .085f * T, Uniform);                             // elbow
			A(Ar, 2, 0, -.34f, 0, .1f * T, .02f, .1f * T, Tn(Uniform, .8f));                              // rolled cuff
			A(Ar, 1, 0, -.43f, 0, .082f * T, .25f, .082f * T, Skin);                                     // forearm
			A(Ar, 1, 0, -.55f, 0, .062f * T, .07f, .06f * T, Skin);                                      // wrist
			A(Ar, 1, 0, -.6f, .008f, .088f * T, .11f, .04f, Skin);                                       // palm
			A(Ar, 1, 0, -.585f, -.006f, .082f * T, .09f, .03f, SkinDk);                                   // back of the hand
			for (int32 i = 0; i < 4; i++)                                                                // four fingers of three joints, curled round the rifle
			{
				const float X = (-.033f + i * .022f) * T, Ln = i == 0 ? .8f : i == 3 ? .85f : 1.f;
				A(Ar, 1, X, -.66f * 1.f - .0f, .012f, .02f, .052f * Ln, .02f, Skin);
				A(Ar, 1, X, -.7f - .01f * (Ln - 1.f), .03f + .0f, .018f, .04f * Ln, .018f, Skin, -35.f, 0, 0);
				A(Ar, 1, X, -.725f - .01f * (Ln - 1.f), .052f, .016f, .028f * Ln, .016f, Skin, -70.f, 0, 0);
			}
			A(Ar, 1, s * .048f, -.6f, .03f, .026f, .06f, .026f, Skin, 0, 0, s * 25.f);                  // thumb base
			A(Ar, 1, s * .045f, -.64f, .045f, .022f, .04f, .022f, Skin, -30.f, 0, s * 20.f);             // thumb tip
		}
		A(H.ArmL, 0, 0, -.11f, 0, .135f, .07f, .135f, Tn(TC, 1.3f));                                    // team armband
		A(H.ArmR, 0, .068f, -.1f, 0, .02f, .1f, .08f, Tn(CC, 1.2f));                                    // sleeve patch
		// the rifle: held at the shoulder, right hand on the grip, left hand under the handguard (the arms are solved to reach those places: see PoseArms)
		H.Rifle = Q3::Pivot(O, Model, Fm ? .06f : .08f, .36f, .3f);
		H.Gun = A(H.Rifle, 0, 0, 0, .1f, .06f, .08f, .4f, Gun);                                           // receiver
		A(H.Rifle, 0, 0, -.01f, .4f, .065f, .065f, .26f, Wood);                                           // handguard
		A(H.Rifle, 2, 0, .01f, .64f, .028f, .15f, .028f, Steel, 90.f, 0, 0);                              // barrel
		A(H.Rifle, 0, 0, -.1f, .16f, .04f, .13f, .06f, Gun, -12.f, 0, 0);                                 // magazine
		A(H.Rifle, 0, 0, -.01f, -.18f, .055f, .1f, .24f, Wood);                                           // stock, against the shoulder
		A(H.Rifle, 0, 0, -.075f, -.03f, .04f, .09f, .04f, Gun, 15.f, 0, 0);                               // pistol grip
		A(H.Rifle, 0, 0, .06f, .1f, .03f, .04f, .03f, Steel);                                              // sight
		H.GripR = Q3::Pivot(O, H.Rifle, 0, -.08f, -.03f); H.GripL = Q3::Pivot(O, H.Rifle, 0, -.06f, .3f);
		switch (Cls)
		{
		case 1: A(Model, 0, 0, .3f, .15f * B, .2f * B, .15f, .03f, Tn(CC, .45f)); A(Model, 0, 0, .15f, .14f * B, .2f * B, .08f, .03f, Tn(CC, .45f)); break;                                                                       // armour plate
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

	// Team Battle: swap the block body for an avatar soldier, keeping the rifle.
	inline void UseSoldier(AActor* O, USceneComponent* Model, const FHuman& H, const FQ3Look& L, const FLinearColor& TC, TArray<UStaticMeshComponent*>* Parts)
	{
		if (!H.Rifle || !UQ3SoldierMesh::Attach(O, Model, L.Female != 0, GetTypeHash(L.ToStr()), TC)) return;
		TArray<USceneComponent*> Kids; Model->GetChildrenComponents(true, Kids);
		for (USceneComponent* K : Kids)
			if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(K)) if (!M->IsAttachedTo(H.Rifle)) { if (Parts) Parts->Remove(M); M->DestroyComponent(); }
	}

	// Two-bone arm:the upper arm (29 cm) and forearm (31 cm to the palm) reach for a grip on the rifle, elbow down and out. World space, so the body can be tilted and scaled.
	inline void Reach(USceneComponent* Sh, USceneComponent* Fore, USceneComponent* Tgt, float Side, const FTransform& ModelT)
	{
		const float A = 29.f, Bn = 31.f;
		const FVector S = Sh->GetComponentLocation(), D = Tgt->GetComponentLocation() - S;
		const float L = FMath::Clamp((float)D.Size(), FMath::Abs(A - Bn) + 2.f, A + Bn - .5f); const FVector U = D.IsNearlyZero() ? FVector::ForwardVector : D.GetSafeNormal();
		const float CosT = FMath::Clamp((A * A + L * L - Bn * Bn) / (2.f * A * L), -1.f, 1.f), SinT = FMath::Sqrt(1.f - CosT * CosT);
		FVector Pole = ModelT.TransformVectorNoScale(FVector(-.25f, Side * .7f, -1.f)); Pole -= U * FVector::DotProduct(Pole, U); Pole = Pole.GetSafeNormal();
		const FVector E = S + U * (A * CosT) + Pole * (A * SinT), T = S + U * L; const FVector Fw = ModelT.GetUnitAxis(EAxis::X);
		Sh->SetWorldRotation(FRotationMatrix::MakeFromZX(-(E - S).GetSafeNormal(), Fw).ToQuat());
		Fore->SetWorldRotation(FRotationMatrix::MakeFromZX(-(T - E).GetSafeNormal(), Fw).ToQuat());
	}
	inline void PoseArms(const FHuman& H, USceneComponent* Model, float AimPitch, float Raise = 1.f)
	{
		if (!H.Rifle || !Model) return;
		UQ3SoldierMesh* Soldier = UQ3SoldierMesh::Find(Model);
		if (Soldier) Soldier->Animate(Model->GetWorld()->GetTimeSeconds());
		const float Lift = Soldier ? (Model->GetRelativeScale3D().Z < .92f ? -14.f : 8.f) : 0.f;                              // the avatars' shoulders sit a little higher than the block soldier's
		H.Rifle->SetRelativeLocation(FMath::Lerp(Q3::U2V(.13f, .36f, .24f), Q3::U2V(.05f, .6f, .26f), Raise) + FVector(0, 0, Lift));            // low ready, then the stock at the shoulder with the sights at eye level
		H.Rifle->SetRelativeRotation(FRotator(FMath::Lerp(-32.f, AimPitch, Raise), 0, 0));
		const FTransform T = Model->GetComponentTransform();
		if (Soldier) { Soldier->Hold(H.GripL, H.GripR, T); return; }
		Reach(H.ArmL, H.ForeL, H.GripL, -1.f, T); Reach(H.ArmR, H.ForeR, H.GripR, 1.f, T);
	}
}
