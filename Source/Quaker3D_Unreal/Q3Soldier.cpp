#include "Q3Soldier.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationAsset.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

static const float Q3SoldierScale = .95f;

// The FBX importer may write the spaces in the 3ds Max bone names as dashes, so look for either.
static FName Q3Bone(const UPoseableMeshComponent* M, const FString& Name)
{
	const FName Spaced(*Name);
	return M->GetBoneIndex(Spaced) != INDEX_NONE ? Spaced : FName(*Name.Replace(TEXT(" "), TEXT("-")));
}

template <class T> static T* Q3Asset(const TCHAR* Folder, const FString& Name)
{
	return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Rocketbox/%s/%s.%s"), Folder, *Name, *Name), nullptr, LOAD_NoWarn);
}

UQ3SoldierMesh* UQ3SoldierMesh::Attach(AActor* Owner, USceneComponent* Model, bool bFemale, uint32 Variant, const FLinearColor& TeamColor)
{
	const FString Name = bFemale ? FString::Printf(TEXT("Military_Female_0%u"), 1 + Variant % 2) : FString::Printf(TEXT("Military_Male_0%u"), 1 + Variant % 6);
	USkeletalMesh* Mesh = Q3Asset<USkeletalMesh>(TEXT("Meshes"), Name);
	if (!Mesh) return nullptr;
	const FString G = bFemale ? TEXT("f_") : TEXT("m_");
	UQ3SoldierMesh* S = NewObject<UQ3SoldierMesh>(Owner);
	S->Idle = Q3Asset<UAnimSequence>(TEXT("Anims"), G + TEXT("idle_neutral_01"));
	S->Walk = Q3Asset<UAnimSequence>(TEXT("Anims"), G + TEXT("walk_neutral"));
	S->Run = Q3Asset<UAnimSequence>(TEXT("Anims"), G + TEXT("run_neutral"));
	S->Crouch = Q3Asset<UAnimSequence>(TEXT("Anims"), G + TEXT("crouch_idle"));
	S->SetupAttachment(Model);
	S->SetSkinnedAssetAndUpdate(Mesh);
	S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	S->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));          // the avatars face +Y
	S->SetRelativeScale3D(FVector(Q3SoldierScale));
	S->RegisterComponent();

	// wash the helmet and webbing in the team colour (the soldiers without a helmet get it on the uniform)
	const TArray<FName> Slots = S->GetMaterialSlotNames();
	bool bHelmet = false;
	for (const FName& N : Slots) bHelmet |= N.ToString().Contains(TEXT("helmet"));
	const float Peak = FMath::Max3(TeamColor.R, TeamColor.G, TeamColor.B);
	const FLinearColor Wash = TeamColor * (2.6f / FMath::Max(Peak, .1f));
	for (int32 i = 0; i < Slots.Num(); i++)
	{
		const FString N = Slots[i].ToString();
		const float Amount = N.Contains(TEXT("helmet")) ? .85f : N.Contains(TEXT("equipment")) ? .55f : (!bHelmet && N.Contains(TEXT("body"))) ? .6f : 0.f;
		if (Amount <= 0.f) continue;
		if (UMaterialInstanceDynamic* M = S->CreateAndSetMaterialInstanceDynamic(i)) { M->SetVectorParameterValue(TEXT("Team"), Wash); M->SetScalarParameterValue(TEXT("TeamAmount"), Amount); }
	}
	S->Sample(S->Idle, 0.f);
	return S;
}

UQ3SoldierMesh* UQ3SoldierMesh::Find(const USceneComponent* Model)
{
	for (USceneComponent* C : Model->GetAttachChildren()) if (UQ3SoldierMesh* S = Cast<UQ3SoldierMesh>(C)) return S;
	return nullptr;
}

// Sets every bone from the animation. Only rotations are taken (plus the hips' height), so each avatar keeps its own proportions.
void UQ3SoldierMesh::Sample(const UAnimSequence* Seq, float Time)
{
	const USkeletalMesh* Mesh = Cast<USkeletalMesh>(GetSkinnedAsset());
	if (!Seq || !Mesh || !Seq->GetSkeleton()) return;
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const FReferenceSkeleton& Skel = Seq->GetSkeleton()->GetReferenceSkeleton();
	const TArray<FTransform>& Rest = Ref.GetRefBonePose();
	if (BoneSpaceTransforms.Num() != Rest.Num()) return;
	const FAnimExtractContext Ctx(static_cast<double>(Time), false);
	for (int32 i = 0; i < Rest.Num(); i++)
	{
		const FName Name = Ref.GetBoneName(i);
		const int32 K = Skel.FindBoneIndex(Name);
		if (K == INDEX_NONE) { BoneSpaceTransforms[i] = Rest[i]; continue; }
		FTransform A;
		Seq->GetBoneTransform(A, FSkeletonPoseBoneIndex(K), Ctx, false);
		FTransform B = Rest[i];
		B.SetRotation(A.GetRotation());
		const FString S = Name.ToString().Replace(TEXT("-"), TEXT(" "));
		if (i == 0 || S == TEXT("Bip01") || S == TEXT("Bip01 Pelvis")) B.SetTranslation(A.GetTranslation());
		BoneSpaceTransforms[i] = B;
	}
	RefreshBoneTransforms();
}

void UQ3SoldierMesh::Animate(float Now)
{
	const AActor* Owner = GetOwner();
	const USceneComponent* Model = GetAttachParent();
	if (!Owner || !Model) return;
	const float Dt = LastNow < 0.f ? 0.f : FMath::Min(Now - LastNow, .1f);
	const FVector At = Owner->GetActorLocation();
	if (Dt > 0.f) Speed = FMath::FInterpTo(Speed, (float)(FVector::Dist2D(At, LastAt) / Dt), Dt, 8.f);      // measured, so it works for network puppets too
	LastNow = Now; LastAt = At;

	const bool bDown = !FMath::IsNearlyZero(Model->GetRelativeRotation().Roll, 1.f);                         // fallen: keep the last pose
	if (bDown) return;
	const float Squash = Model->GetRelativeScale3D().Z;
	UAnimSequence* Want = Squash < .92f ? Crouch : Speed > 330.f ? Run : Speed > 40.f ? Walk : Idle;
	if (Want != Playing) { Playing = Want; AnimTime = 0.f; }
	if (!Want || Want->GetPlayLength() <= 0.f) return;
	const float Pace = Want == Walk ? FMath::Clamp(Speed / 140.f, .6f, 2.f) : Want == Run ? FMath::Clamp(Speed / 380.f, .7f, 1.8f) : 1.f;
	AnimTime = FMath::Fmod(AnimTime + Dt * Pace, Want->GetPlayLength());
	Sample(Want, AnimTime);

	// undo the body squash used for the block soldier (the crouch animation does the ducking), then stand the boots on the floor under the hips
	SetRelativeScale3D(FVector(Q3SoldierScale, Q3SoldierScale, Q3SoldierScale / FMath::Max(Squash, .3f)));
	const FVector Hips = GetBoneLocationByName(Q3Bone(this, TEXT("Bip01 Pelvis")), EBoneSpaces::ComponentSpace);
	const FVector Off = GetRelativeRotation().RotateVector(FVector(Hips.X, Hips.Y, 0.f) * Q3SoldierScale);
	const float Floor = At.Z - Owner->GetSimpleCollisionHalfHeight();
	const float Z = (Floor - Model->GetComponentLocation().Z) / FMath::Max(Squash, .3f);
	SetRelativeLocation(FVector(-Off.X, -Off.Y, Z));
}

// Two-bone reach: turn the upper arm so the elbow lands where it must, then the forearm so the hand reaches the grip.
void UQ3SoldierMesh::Reach(const TCHAR* Side, const FVector& Target, const FVector& Pole)
{
	const FName Up = Q3Bone(this, FString::Printf(TEXT("Bip01 %s UpperArm"), Side)), Fore = Q3Bone(this, FString::Printf(TEXT("Bip01 %s Forearm"), Side)), Hand = Q3Bone(this, FString::Printf(TEXT("Bip01 %s Hand"), Side));
	if (GetBoneIndex(Up) == INDEX_NONE || GetBoneIndex(Fore) == INDEX_NONE || GetBoneIndex(Hand) == INDEX_NONE) return;
	auto At = [&](FName B) { return GetBoneLocationByName(B, EBoneSpaces::WorldSpace); };
	auto Turn = [&](FName B, const FVector& From, const FVector& To)
	{
		const FQuat Now = GetBoneRotationByName(B, EBoneSpaces::WorldSpace).Quaternion();
		SetBoneRotationByName(B, (FQuat::FindBetweenVectors(From, To) * Now).Rotator(), EBoneSpaces::WorldSpace);
		RefreshBoneTransforms();
	};
	const FVector S = At(Up);
	const float A = FVector::Dist(S, At(Fore)), B = FVector::Dist(At(Fore), At(Hand));
	const FVector D = Target - S;
	const float L = FMath::Clamp((float)D.Size(), FMath::Abs(A - B) + 2.f, A + B - .5f);
	const FVector U = D.GetSafeNormal();
	const float CosT = FMath::Clamp((A * A + L * L - B * B) / (2.f * A * L), -1.f, 1.f), SinT = FMath::Sqrt(1.f - CosT * CosT);
	const FVector P = (Pole - U * FVector::DotProduct(Pole, U)).GetSafeNormal();
	const FVector Elbow = S + U * (A * CosT) + P * (A * SinT);
	Turn(Up, At(Fore) - S, Elbow - S);
	Turn(Fore, At(Hand) - At(Fore), S + U * L - At(Fore));
}

void UQ3SoldierMesh::Hold(const USceneComponent* GripL, const USceneComponent* GripR, const FTransform& ModelT)
{
	if (!GripL || !GripR) return;
	const USceneComponent* Model = GetAttachParent();
	if (Model && !FMath::IsNearlyZero(Model->GetRelativeRotation().Roll, 1.f)) return;
	Reach(TEXT("L"), GripL->GetComponentLocation(), ModelT.TransformVectorNoScale(FVector(-.25f, -.7f, -1.f)));
	Reach(TEXT("R"), GripR->GetComponentLocation(), ModelT.TransformVectorNoScale(FVector(-.25f, .7f, -1.f)));
}
