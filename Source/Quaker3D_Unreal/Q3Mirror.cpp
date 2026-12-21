#include "Q3Mirror.h"
#include "Q3Common.h"
#include "Q3Trees.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

AQ3Mirror::AQ3Mirror()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AQ3Mirror::Setup(AActor* InParent, const FVector& InCentre, const FVector& InNormal, float InW, float InH)
{
	Parent = InParent; Centre = InCentre; Normal = InNormal.GetSafeNormal(); W = InW; H = InH;
	if (!Q3Trees::PassMat) return;
	RT = NewObject<UTextureRenderTarget2D>(this);
	RT->RenderTargetFormat = RTF_RGBA8; RT->bAutoGenerateMips = false; RT->ClearColor = FLinearColor(.05f, .05f, .06f, 1.f);
	RT->InitAutoFormat(1024, 1024); RT->UpdateResourceImmediate(true);
	Mat = UMaterialInstanceDynamic::Create(Q3Trees::PassMat, this);
	Mat->SetTextureParameterValue(TEXT("SlateUI"), RT); Mat->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(1.f, 1.f, 1.f, 1.f));

	const FVector Up(0, 0, 1);
	const FVector Along = FVector::CrossProduct(Up, Normal).GetSafeNormal();                           // along the wall
	auto Part = [&](UStaticMesh* M, UMaterialInterface* Ma, const FVector& At, const FRotator& R, const FVector& Sc)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(M); C->SetMaterial(0, Ma); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		C->SetupAttachment(RootComponent); C->RegisterComponent(); C->SetWorldTransform(FTransform(R, At, Sc)); return C;
	};
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane) return;
	Panel = Part(Plane, Mat, Centre, FRotationMatrix::MakeFromZX(Normal, Along).Rotator(), FVector(W / 100.f, -H / 100.f, 1.f));
	UMaterialInterface* Frame = Q3::Shared(FLinearColor(.08f, .07f, .06f));                              // a dark frame down both sides
	for (int32 s = -1; s <= 1; s += 2) Part(Q3::CubeMesh(), Frame, Centre + Along * (s * (W * .5f + 6.f)) - Normal * 2.f, FRotationMatrix::MakeFromZX(Normal, Along).Rotator(), FVector(.12f, H / 100.f, .08f));

	if (IsRunningDedicatedServer()) return;
	Cap = NewObject<USceneCaptureComponent2D>(this);
	Cap->TextureTarget = RT; Cap->CaptureSource = SCS_FinalColorLDR; Cap->bCaptureEveryFrame = false; Cap->bCaptureOnMovement = false;
	Cap->bUseCustomProjectionMatrix = true; Cap->bAlwaysPersistRenderingState = true; Cap->MaxViewDistanceOverride = 9000.f;
	Cap->HiddenComponents.Add(Panel);
	Cap->SetupAttachment(RootComponent); Cap->RegisterComponent();
	bAny = true;
}

void AQ3Mirror::EndPlay(const EEndPlayReason::Type Why) { bAny = false; Super::EndPlay(Why); }

void AQ3Mirror::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Parent.IsValid()) { Destroy(); return; }
	if (!Cap || !RT) return;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector E = PC->PlayerCameraManager->GetCameraLocation(); const FRotator ER = PC->PlayerCameraManager->GetCameraRotation();
	const float D = FVector::DotProduct(E - Centre, Normal);                                            // distance in front of the mirror
	if (D < 40.f || D > 3200.f) return;
	const FVector ToM = (Centre - E).GetSafeNormal();
	if (FVector::DotProduct(ER.Vector(), ToM) < .05f) return;                                            // not looking towards it
	const FVector Pv = E - Normal * (2.f * D);                                                           // your reflection point, behind the wall
	const FRotator Rot = FRotationMatrix::MakeFromX(Normal).Rotator();
	const FRotationMatrix RM(Rot); const FVector Right = RM.GetScaledAxis(EAxis::Y), Up = RM.GetScaledAxis(EAxis::Z);
	const FVector Cc = Centre - Pv; const float Cx = FVector::DotProduct(Cc, Right), Cy = FVector::DotProduct(Cc, Up);
	const float Tl = (Cx - W * .5f) / D, Tr = (Cx + W * .5f) / D, Tb = (Cy - H * .5f) / D, Tt = (Cy + H * .5f) / D, Near = D - 1.f;     // the near plane is the mirror: nothing behind it is drawn
	Cap->SetWorldLocationAndRotation(Pv, Rot);
	Cap->CustomProjectionMatrix = FMatrix(FPlane(2.f / (Tr - Tl), 0, 0, 0), FPlane(0, 2.f / (Tt - Tb), 0, 0), FPlane(-(Tr + Tl) / (Tr - Tl), -(Tt + Tb) / (Tt - Tb), 0, 1), FPlane(0, 0, Near, 0));
	Cap->CaptureScene();
}
