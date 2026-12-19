#pragma once
#include "Q3Common.h"

// Weapon models, built from basic shapes in code. Centimetres, +X is the way the gun points, +Y is right, +Z is up. The origin is near the grip.
namespace Q3Gun
{
	struct FBuilder
	{
		AActor* Owner; USceneComponent* Root; bool bView = false;
		// kind: 0 box, 1 sphere, 2 cylinder along X (size = length, diameter), 3 cylinder upright (size = diameter, height), 4 cone with its tip pointing +X (size = length, base diameter)
		UStaticMeshComponent* P(int32 Kind, float X, float Y, float Z, float A, float B, float C, const FLinearColor& Col, float Pitch = 0.f, float Yaw = 0.f, float Roll = 0.f)
		{
			UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(Owner);
			FVector Sc; FRotator Rot(Pitch, Yaw, Roll);
			switch (Kind)
			{
			case 0: S->SetStaticMesh(Q3::CubeMesh()); Sc = FVector(A, B, C) / 100.f; break;
			case 1: S->SetStaticMesh(Q3::SphereMesh()); Sc = FVector(A, B, C) / 100.f; break;
			case 2: S->SetStaticMesh(Q3::CylMesh()); Sc = FVector(B, B, A) / 100.f; Rot = FRotator(Pitch + 90.f, Yaw, Roll); break;
			case 3: S->SetStaticMesh(Q3::CylMesh()); Sc = FVector(A, A, B) / 100.f; break;
			default: S->SetStaticMesh(Q3::ConeMesh()); Sc = FVector(B, B, A) / 100.f; Rot = FRotator(Pitch - 90.f, Yaw, Roll); break;
			}
			S->SetMaterial(0, Q3::Shared(Col));
			if (bView) S->SetLightingChannels(false, true, false);                       // the view model is lit by its own little light, not the torch
			S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false);
			S->SetupAttachment(Root); S->RegisterComponent();
			S->SetRelativeLocation(FVector(X, Y, Z)); S->SetRelativeRotation(Rot); S->SetRelativeScale3D(Sc);
			return S;
		}
	};

	inline USceneComponent* Build(AActor* Owner, USceneComponent* Parent, int32 W, bool bHands = false)
	{
		USceneComponent* R = NewObject<USceneComponent>(Owner);
		R->SetupAttachment(Parent); R->RegisterComponent();
		FBuilder B{ Owner, R, bHands };
		const FLinearColor Steel(.15f, .15f, .17f), Metal(.32f, .33f, .37f), Light(.6f, .61f, .65f), Wood(.42f, .23f, .1f), Brass(.7f, .5f, .15f), Olive(.2f, .27f, .12f);
		const FLinearColor Hot = Q3Weapons::Get(W).Color;
		switch (W)
		{
		case 0: // pistol
			B.P(0, 6, 0, 3.5f, 24, 3.6f, 5.f, Metal);                                      // slide
			B.P(0, 5, 0, -.4f, 22, 3.f, 2.4f, Steel);                                      // frame
			B.P(2, 19, 0, 3.4f, 6, 1.7f, 1.7f, Steel);                                     // barrel
			B.P(0, -4, 0, -7.f, 3.f, 3.4f, 12.f, Wood, 12.f);
			B.P(0, 4, 0, -2.f, 5.f, .8f, 3.f, Steel);                                      // trigger guard
			B.P(0, 17, 0, 6.6f, 1.2f, 1.2f, 1.2f, Light);                                  // front sight
			B.P(0, -4, 0, 6.6f, 1.4f, 2.2f, 1.2f, Light);                                  // rear sight
			break;
		case 1: // pump shotgun
			B.P(2, 26, 0, 3.f, 56, 3.2f, 3.2f, Metal);                                     // barrel
			B.P(2, 22, 0, -1.4f, 40, 2.8f, 2.8f, Steel);                                   // magazine tube
			B.P(0, 20, 0, -1.8f, 14, 5.f, 4.4f, Wood);                                     // pump
			B.P(0, 0, 0, 2.5f, 18, 4.4f, 7.f, Steel);                                      // receiver
			B.P(0, 0, 0, -3.f, 6.f, 1.f, 3.f, Metal);                                      // trigger guard
			B.P(0, -17, 0, 1.2f, 22, 4.f, 6.5f, Wood, -7.f);                                // stock
			B.P(0, -4, 0, -6.f, 4.f, 3.4f, 10.f, Wood, 14.f);                              // grip
			B.P(1, 54, 0, 3.4f, 1.f, 1.f, 1.f, Brass);                                     // bead sight
			B.P(2, 4, 0, 6.5f, 3.f, 1.f, 1.f, Brass);                                      // ejection port glint
			break;
		case 2: // machine gun
			B.P(0, 0, 0, 3.f, 30, 5.2f, 7.5f, Metal);                                      // receiver
			B.P(2, 30, 0, 3.4f, 28, 2.6f, 2.6f, Steel);                                    // barrel
			B.P(2, 22, 0, 3.4f, 18, 4.6f, 4.6f, Light);                                    // barrel shroud
			B.P(0, 2, 0, -6.f, 5.f, 3.6f, 14.f, Steel, 12.f);                              // box magazine
			B.P(0, -17, 0, 1.f, 20, 4.f, 6.f, Wood);                                       // stock
			B.P(0, -4, 0, -5.f, 3.6f, 3.4f, 9.f, Wood, 14.f);                              // grip
			B.P(0, 14, 0, 8.f, 8.f, 1.6f, 1.8f, Light);                                    // top rail
			B.P(0, 28, 0, 6.5f, 1.2f, 1.2f, 3.f, Steel);                                   // front sight post
			B.P(0, 6, 0, -1.f, 8.f, 5.4f, 1.f, Brass);                                     // ejection plate
			break;
		case 3: // rocket launcher
			B.P(2, 4, 0, 5.f, 70, 11.f, 11.f, Olive);                                      // tube
			B.P(2, 38, 0, 5.f, 4.f, 13.f, 13.f, Steel);                                    // front ring
			B.P(2, -30, 0, 5.f, 4.f, 13.f, 13.f, Steel);                                   // rear ring
			B.P(4, 46, 0, 5.f, 12, 8.f, 8.f, Hot, 0, 0, 0);                                // warhead peeking out
			B.P(4, -34, 0, 5.f, 7, 9.f, 9.f, Steel, 0, 180.f);                          // exhaust cone, flaring back
			B.P(2, 20, 0, 5.f, 3.f, 11.6f, 11.6f, Hot);                                    // warning stripe
			B.P(0, 0, 0, -5.f, 14, 4.f, 6.f, Steel);                                       // grip block
			B.P(0, -3, 0, -12.f, 3.6f, 3.4f, 10.f, Wood, 14.f);                            // grip
			B.P(0, 14, 0, 12.f, 20, 3.4f, 4.f, Steel);                                     // sight rail
			B.P(2, 14, 0, 14.5f, 16, 3.f, 3.f, Light);                                     // scope
			break;
		case 4: // plasma rifle
			B.P(0, 0, 0, 3.f, 34, 6.f, 8.f, Metal);                                        // body
			B.P(2, 26, 0, 4.f, 26, 4.f, 4.f, Steel);                                       // emitter barrel
			for (int32 i = 0; i < 4; i++) B.P(2, 18.f + i * 6.f, 0, 4.f, 2.4f, 7.f, 7.f, Light);  // cooling rings
			B.P(1, 40, 0, 4.f, 6.f, 6.f, 6.f, Q3::Glow(Hot));                                  // plasma ball at the muzzle
			B.P(0, 0, 0, 7.5f, 22, 3.f, 1.6f, Q3::Glow(Hot));                                  // glowing power strip
			B.P(3, 4.f, 0, 8.5f, 4.f, 3.f, 6.f, Q3::Glow(Hot));                                // fuel cell
			B.P(0, -15, 0, 2.f, 14, 4.f, 6.f, Steel);                                      // stock
			B.P(0, -3, 0, -6.f, 3.6f, 3.4f, 10.f, Steel, 14.f);                            // grip
			break;
		case 5: // railgun
			B.P(0, 20, 3.6f, 3.f, 56, 1.6f, 5.f, Light);                                   // right rail
			B.P(0, 20, -3.6f, 3.f, 56, 1.6f, 5.f, Light);                                  // left rail
			B.P(2, 20, 0, 3.f, 54, 2.6f, 2.6f, Q3::Glow(Hot));                                 // glowing core
			for (int32 i = 0; i < 4; i++) B.P(0, 6.f + i * 12.f, 0, 3.f, 3.f, 10.f, 11.f, Metal);   // coil blocks
			B.P(0, -8, 0, 2.f, 24, 6.f, 9.f, Metal);                                       // rear body
			B.P(0, -22, 0, 1.f, 12, 4.f, 6.f, Steel);                                      // stock
			B.P(0, -3, 0, -6.f, 3.6f, 3.4f, 10.f, Steel, 14.f);                            // grip
			B.P(2, 0, 0, 9.f, 22, 3.f, 3.f, Steel);                                        // scope
			B.P(1, 40, 0, 3.f, 3.f, 3.f, 3.f, Q3::Glow(Hot));                                  // charged tip
			break;
		case 6: // flamethrower
			B.P(2, 26, 0, 3.f, 58, 3.f, 3.f, Metal);                                       // wand
			B.P(4, 56, 0, 3.f, 8.f, 6.f, 6.f, Steel);                                      // nozzle
			B.P(1, 62, 0, 3.f, 3.f, 3.f, 3.f, Q3::Glow(FLinearColor(1.f, .5f, .1f)));          // pilot flame
			B.P(2, 4, 0, -4.5f, 32, 10.f, 10.f, FLinearColor(.65f, .1f, .08f));            // fuel tank
			B.P(1, 20, 0, -4.5f, 10.f, 10.f, 10.f, FLinearColor(.65f, .1f, .08f));         // tank cap, front
			B.P(1, -12, 0, -4.5f, 10.f, 10.f, 10.f, FLinearColor(.65f, .1f, .08f));        // tank cap, rear
			B.P(2, 4, 0, -4.5f, 2.f, 11.f, 11.f, Steel);                                   // tank band
			B.P(0, 6, 0, 3.f, 14, 5.f, 6.f, Metal);                                        // valve body
			B.P(3, 4.f, 0, 8.f, 5.f, 2.f, 1.f, Brass);                                     // valve
			B.P(0, -3, 0, -9.f, 3.6f, 3.4f, 10.f, Wood, 14.f);                             // grip
			B.P(2, 14, 0, -1.f, 20, 1.2f, 1.2f, Steel);                                    // fuel line
			break;
		case 7: // chainsaw
			B.P(0, 0, 0, 3.f, 26, 11.f, 12.f, FLinearColor(.9f, .42f, .08f));              // engine housing
			B.P(0, 3, 0, 9.5f, 12, 7.f, 1.6f, Steel);                                      // vents
			B.P(0, 30, 0, 3.f, 44, 1.8f, 8.f, Light);                                      // guide bar
			B.P(0, 31, 0, 3.f, 44, 2.6f, 9.f, Steel);                                      // chain
			for (int32 i = 0; i < 9; i++) { B.P(0, 12.f + i * 4.6f, 0, 7.6f, 1.8f, 3.f, 2.2f, Light); B.P(0, 12.f + i * 4.6f, 0, -1.6f, 1.8f, 3.f, 2.2f, Light); }   // teeth
			B.P(1, 52, 0, 3.f, 5.f, 3.f, 9.f, Light);                                      // bar tip
			B.P(0, -12, 0, 8.f, 3.f, 3.f, 14.f, Steel);                                    // rear handle, upright
			B.P(0, -8, 0, 15.f, 14.f, 3.f, 3.f, Steel);                                    // rear handle, top
			B.P(0, 6, 0, 11.5f, 3.f, 3.f, 8.f, Steel);                                     // front handle
			B.P(0, 10, 0, 14.f, 12.f, 3.f, 2.6f, Steel);                                   // front handle bar
			B.P(1, -6, 0, 7.f, 4.f, 4.f, 4.f, FLinearColor(.75f, .1f, .1f));               // pull-start knob
			B.P(0, 2, 0, -5.f, 12.f, 9.f, 2.f, FLinearColor(.75f, .35f, .08f));            // base plate
			break;
		case 8: // minigun
		{
			for (int32 i = 0; i < 6; i++)
			{
				const float A = i * PI / 3.f; B.P(2, 22, FMath::Cos(A) * 3.2f, 3.f + FMath::Sin(A) * 3.2f, 46, 1.9f, 1.9f, i % 2 ? Metal : Steel);   // six barrels
			}
			B.P(2, 4, 0, 3.f, 3.f, 10.f, 10.f, Metal); B.P(2, 22, 0, 3.f, 3.f, 10.f, 10.f, Metal); B.P(2, 44, 0, 3.f, 3.f, 10.f, 10.f, Metal);   // clamps
			B.P(2, 10, 0, 3.f, 20, 4.f, 4.f, Steel);                                       // hub
			B.P(2, -10, 0, 3.f, 22, 10.f, 10.f, Steel);                                    // motor housing
			B.P(2, -22, 0, 3.f, 6.f, 8.f, 8.f, Steel);                                     // rear cap
			B.P(0, -6, 6.f, -5.f, 12, 8.f, 9.f, FLinearColor(.3f, .26f, .1f));             // ammo drum feed
			B.P(0, -12, 0, 12.f, 20, 2.f, 3.f, Steel);                                     // carry handle
			B.P(0, -3, 0, -9.f, 3.6f, 3.4f, 12.f, Wood, 12.f);                             // grip
			B.P(0, 6, 0, -5.f, 3.f, 3.f, 6.f, Steel);                                      // second handle
			break;
		}
		default: // lightning gun
			B.P(0, 0, 0, 3.f, 30, 6.f, 8.f, Metal);                                        // body
			B.P(0, -14, 0, 2.f, 12, 4.f, 6.f, Steel);                                      // stock
			for (int32 i = 0; i < 4; i++) B.P(2, 12.f + i * 6.f, 0, 3.f, 3.f, 10.f - i * 1.2f, 10.f - i * 1.2f, Brass);   // copper coils
			B.P(2, 24, 0, 3.f, 22, 3.f, 3.f, Steel);                                       // spine
			B.P(2, 38, 3.6f, 3.f, 22, 1.4f, 1.4f, Light, 0, 5.f);                          // prong
			B.P(2, 38, -3.6f, 3.f, 22, 1.4f, 1.4f, Light, 0, -5.f);                        // prong
			B.P(1, 50, 0, 3.f, 6.f, 6.f, 6.f, Q3::Glow(Hot));                                  // charge ball
			B.P(0, 0, 0, 7.5f, 14, 3.f, 1.4f, Q3::Glow(Hot));                                  // glowing strip
			B.P(0, -3, 0, -6.f, 3.6f, 3.4f, 10.f, Steel, 14.f);                            // grip
			break;
		}
		if (bHands)
		{
			struct FH { float X, Y, Z; bool bOn; };
			static const FH Rh[10] = { {-3,0,-9,1}, {-4,0,-8,1}, {-5,0,-8,1}, {-3,0,-12,1}, {-3,0,-9,1}, {-3,0,-9,1}, {-3,0,-12,1}, {-12,0,8,1}, {-3,0,-9,1}, {-3,0,-9,1} };
			static const FH Lh[10] = { {0,0,0,0}, {20,0,-3,1}, {22,0,-1,1}, {14,0,-3,1}, {22,0,0,1}, {12,0,-4,1}, {30,0,1.5f,1}, {6,0,11.5f,1}, {6,0,-5,1}, {20,0,.5f,1} };
			const FLinearColor Skin(.82f, .58f, .44f), Sleeve(.16f, .2f, .12f), Cuff(.1f, .1f, .08f);
			const int32 I = FMath::Clamp(W, 0, 9);
			auto Hand = [&](const FH& H, bool bRight)
			{
				const float S = bRight ? 1.f : -1.f;
				B.P(0, H.X, H.Y, H.Z, 8.f, 6.2f, 5.f, Skin);                                                  // palm
				B.P(0, H.X + 3.2f, H.Y - S * 3.4f, H.Z, 2.2f, 1.8f, 4.4f, Skin);                              // fingers wrapped round
				B.P(0, H.X + 4.6f, H.Y - S * 1.4f, H.Z, 1.6f, 4.6f, 4.2f, Skin);                              // finger tips
				B.P(0, H.X + 1.f, H.Y + S * 3.2f, H.Z + 2.2f, 5.f, 1.8f, 2.2f, Skin, 0, 0, 0);                // thumb
				B.P(0, H.X - 5.f, H.Y + S * 1.f, H.Z - 1.f, 4.f, 6.4f, 5.6f, Cuff);                           // cuff
				B.P(0, H.X - 20.f, H.Y + S * 6.f, H.Z - 6.f, 30.f, 7.f, 6.f, Sleeve, 14.f, -S * 15.f);        // forearm, running back toward the shoulder
			};
			Hand(Rh[I], true);
			if (Lh[I].bOn) Hand(Lh[I], false);
		}
		return R;
	}
}
