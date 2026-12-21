#include "Q3Trees.h"
#include "Modules/ModuleManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/Base64.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TextureResource.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	struct FTreePic { UTexture2D* Tex = nullptr; UMaterialInstanceDynamic* Mat = nullptr; float Aspect = .5f; };
	TArray<FTreePic> GPics; bool GTried = false, GOk = false;

	// next mip down: 2x2 pixels become one, colours weighted by how solid each pixel is so that the see-through parts do not darken the edges
	void Reduce(const TArray<uint8>& S, int32 W, int32 H, TArray<uint8>& D, int32& NW, int32& NH)
	{
		NW = FMath::Max(1, W / 2); NH = FMath::Max(1, H / 2); D.SetNumUninitialized(NW * NH * 4);
		for (int32 y = 0; y < NH; y++) for (int32 x = 0; x < NW; x++)
		{
			float Sum[3] = { 0, 0, 0 }, A = 0.f, Plain[3] = { 0, 0, 0 };
			for (int32 j = 0; j < 2; j++) for (int32 i = 0; i < 2; i++)
			{
				const int32 sx = FMath::Min(W - 1, x * 2 + i), sy = FMath::Min(H - 1, y * 2 + j); const uint8* P = &S[(sy * W + sx) * 4];
				for (int32 c = 0; c < 3; c++) { Sum[c] += P[c] * P[3]; Plain[c] += P[c]; } A += P[3];
			}
			uint8* Q = &D[(y * NW + x) * 4];
			for (int32 c = 0; c < 3; c++) Q[c] = (uint8)FMath::Clamp(A > 0.f ? Sum[c] / A : Plain[c] / 4.f, 0.f, 255.f);
			Q[3] = (uint8)FMath::Clamp(A / 4.f * 1.15f, 0.f, 255.f);                                   // a touch of extra cover, so far trees keep their body
		}
	}

	bool LoadSet(int32 Num, FString (*GetFn)(int32), TArray<FTreePic>& Out, const FLinearColor& Tint)
	{
		if (!Q3Trees::PassMat) { UE_LOG(LogTemp, Warning, TEXT("Q3 trees: the engine material was not found")); return false; }
		IImageWrapperModule& IW = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		for (int32 I = 0; I < Num; I++)
		{
			TArray<uint8> Bytes; if (!FBase64::Decode(GetFn(I), Bytes)) { UE_LOG(LogTemp, Warning, TEXT("Q3 trees: picture %d is damaged"), I); return false; }
			TSharedPtr<IImageWrapper> W = IW.CreateImageWrapper(EImageFormat::PNG);
			TArray64<uint8> Raw;
			if (!W.IsValid() || !W->SetCompressed(Bytes.GetData(), Bytes.Num()) || !W->GetRaw(ERGBFormat::BGRA, 8, Raw)) { UE_LOG(LogTemp, Warning, TEXT("Q3 trees: picture %d would not decode"), I); return false; }
			const int32 Wd = W->GetWidth(), Ht = W->GetHeight();
			UTexture2D* T = UTexture2D::CreateTransient(Wd, Ht, PF_B8G8R8A8);
			if (!T || !T->GetPlatformData() || T->GetPlatformData()->Mips.Num() == 0) return false;
			FTexturePlatformData* PD = T->GetPlatformData();
			{ FTexture2DMipMap& M0 = PD->Mips[0]; M0.BulkData.Lock(LOCK_READ_WRITE); void* P = M0.BulkData.Realloc((int64)Wd * Ht * 4); FMemory::Memcpy(P, Raw.GetData(), (int64)Wd * Ht * 4); M0.BulkData.Unlock(); }
			TArray<uint8> Cur; Cur.Append(Raw.GetData(), (int32)Raw.Num()); int32 CW = Wd, CH = Ht;
			while (CW > 1 || CH > 1)
			{
				TArray<uint8> Next; int32 NW, NH; Reduce(Cur, CW, CH, Next, NW, NH);
				FTexture2DMipMap* M = new FTexture2DMipMap(NW, NH); PD->Mips.Add(M);
				M->BulkData.Lock(LOCK_READ_WRITE); void* P = M->BulkData.Realloc((int64)NW * NH * 4); FMemory::Memcpy(P, Next.GetData(), (int64)NW * NH * 4); M->BulkData.Unlock();
				Cur = MoveTemp(Next); CW = NW; CH = NH;
			}
			T->Filter = TF_Trilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp; T->SRGB = true; T->NeverStream = true;
			T->UpdateResource(); T->AddToRoot();
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Q3Trees::PassMat, GetTransientPackage());
			Mid->SetTextureParameterValue(TEXT("SlateUI"), T); Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Tint); Mid->AddToRoot();
			FTreePic P; P.Tex = T; P.Mat = Mid; P.Aspect = (float)Wd / (float)Ht; Out.Add(P);
		}
		return Out.Num() > 0;
	}

	TArray<FTreePic> GBushPics;
	bool Init()
	{
		if (GTried) return GOk;
		GTried = true;
		GOk = LoadSet(Q3TreeData::Count(), &Q3TreeData::Get, GPics, FLinearColor(1.25f, 1.32f, 1.2f, 1.f));
		if (GOk) LoadSet(Q3BushData::Count(), &Q3BushData::Get, GBushPics, FLinearColor(1.15f, 1.25f, 1.1f, 1.f));          // the bushes are optional: without them the caller draws its old ones
		UE_LOG(LogTemp, Display, TEXT("Q3 trees: %d photo trees and %d photo bushes ready"), GPics.Num(), GBushPics.Num());
		return GOk;
	}
}

bool Q3Trees::Build(AActor* Owner, USceneComponent* Root, int32 Count, float FW, float FH)
{
	if (!Owner || !Init()) return false;
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane) return false;
	FRandomStream R(7711); int32 Made = 0;
	for (int32 i = 0; i < Count; i++)
	{
		const int32 Side = R.RandRange(0, 3); const float Off = R.FRandRange(500.f, 4200.f);
		const FVector P = Side == 0 ? FVector(-Off, R.FRandRange(-4200.f, FH + 4200.f), 0.f) : Side == 1 ? FVector(FW + Off, R.FRandRange(-4200.f, FH + 4200.f), 0.f)
			: Side == 2 ? FVector(R.FRandRange(-4200.f, FW + 4200.f), -Off, 0.f) : FVector(R.FRandRange(-4200.f, FW + 4200.f), FH + Off, 0.f);
		const FTreePic& Pic = GPics[R.RandRange(0, GPics.Num() - 1)];
		const float Ht = R.FRandRange(1500.f, 2700.f), Wd = Ht * Pic.Aspect * R.FRandRange(.9f, 1.15f), Yaw = R.FRandRange(0.f, 180.f);
		for (int32 k = 0; k < 2; k++)                                                                  // two pictures crossed, so the tree has body from every side
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
			C->SetStaticMesh(Plane); C->SetMaterial(0, Pic.Mat);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			C->SetupAttachment(Root); C->RegisterComponent();
			C->SetWorldTransform(FTransform(FRotator(0.f, Yaw + k * 90.f, 90.f), P + FVector(0.f, 0.f, Ht * .5f - 40.f), FVector(Wd / 100.f, Ht / 100.f, 1.f)));
		}
		Made++;
	}
	UE_LOG(LogTemp, Display, TEXT("Q3 trees: %d photo trees placed"), Made);
	return true;
}

// Photo bushes at the given spots: three pictures crossed like a star, so the bush has body from every side.
bool Q3Trees::AddBushes(AActor* Owner, USceneComponent* Root, const TArray<FVector>& Spots)
{
	if (!Owner || !Init() || GBushPics.Num() == 0) return false;
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane) return false;
	FRandomStream R(5521);
	for (const FVector& P : Spots)
	{
		const FTreePic& Pic = GBushPics[R.RandRange(0, GBushPics.Num() - 1)];
		const float Wd = R.FRandRange(130.f, 260.f), Ht = Wd / Pic.Aspect, Yaw = R.FRandRange(0.f, 180.f);
		for (int32 k = 0; k < 3; k++)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
			C->SetStaticMesh(Plane); C->SetMaterial(0, Pic.Mat);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			C->SetupAttachment(Root); C->RegisterComponent();
			C->SetWorldTransform(FTransform(FRotator(0.f, Yaw + k * 60.f, 90.f), P + FVector(0.f, 0.f, Ht * .5f - 6.f), FVector(Wd / 100.f, Ht / 100.f, 1.f)));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Q3 trees: %d photo bushes placed (first at %.0f,%.0f)"), Spots.Num(), Spots.Num() ? Spots[0].X : 0.f, Spots.Num() ? Spots[0].Y : 0.f);
	return true;
}
