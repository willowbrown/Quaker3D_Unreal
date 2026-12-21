#include "Q3Preview.h"
#include "Q3Common.h"
#include "Q3Human.h"
#include "Q3Look.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"

AQ3Preview::AQ3Preview()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;                                                         // the menus pause the game; the picture must keep drawing
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AQ3Preview::Setup()
{
	SetActorLocation(FVector(0, 0, -30000.f));
	RT = NewObject<UTextureRenderTarget2D>(this);
	RT->RenderTargetFormat = RTF_RGBA8; RT->bAutoGenerateMips = false; RT->ClearColor = FLinearColor(.07f, .08f, .11f, 1.f);
	RT->InitAutoFormat(640, 900); RT->UpdateResourceImmediate(true);
	Pivot = Q3::Pivot(this, RootComponent, 0, 0, 0);
	// the camera stands in front of the body (it faces +X), a little above its middle, looking back at it
	Cap = NewObject<USceneCaptureComponent2D>(this);
	Cap->TextureTarget = RT; Cap->CaptureSource = SCS_FinalColorLDR; Cap->bCaptureEveryFrame = false; Cap->bCaptureOnMovement = false;
	Cap->FOVAngle = 30.f; Cap->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList; Cap->ShowOnlyActors.Add(this);
	Cap->SetupAttachment(RootComponent); Cap->RegisterComponent();
	Cap->SetRelativeLocation(FVector(340.f, 0, 66.f)); Cap->SetRelativeRotation(FRotator(-2.f, 180.f, 0));
	const FVector LightAt[2] = { FVector(260.f, 200.f, 200.f), FVector(240.f, -220.f, 110.f) };
	for (int32 i = 0; i < 2; i++)
	{
		UPointLightComponent* Pl = NewObject<UPointLightComponent>(this);
		Pl->SetupAttachment(RootComponent); Pl->RegisterComponent(); Pl->SetRelativeLocation(LightAt[i]);
		Pl->SetIntensity(i == 0 ? 45000.f : 20000.f); Pl->SetAttenuationRadius(1800.f); Pl->SetCastShadows(false); Pl->SetLightColor(i == 0 ? FLinearColor(1.f, .95f, .88f) : FLinearColor(.7f, .8f, 1.f));
	}
}

void AQ3Preview::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bShow || !Cap) return;
	{ static bool bY = false; if (!bY) { bY = true; float Yw; if (FParse::Value(FCommandLine::Get(), TEXT("-charyaw="), Yw)) Yaw = Yw; } }
	const FQ3Look& L = FQ3Look::Mine(); const FString Key = L.ToStr();
	if (!BodyRoot || Key != BuiltKey)
	{
		if (BodyRoot) { TArray<USceneComponent*> Kids; BodyRoot->GetChildrenComponents(true, Kids); for (USceneComponent* K : Kids) K->DestroyComponent(); BodyRoot->DestroyComponent(); }
		BodyRoot = Q3::Pivot(this, Pivot, 0, 0.f, 0); BuiltKey = Key;
		PH = Q3Human::Build(this, BodyRoot, FLinearColor(.25f, .5f, 1.f), FLinearColor(.72f, .62f, .38f), 1, L, false, nullptr);
		BodyRoot->SetRelativeLocation(FVector(0, 0, 70.f));
	}
	Pivot->SetRelativeRotation(FRotator(0, Yaw, 0));
	Q3Human::PoseArms(PH, BodyRoot, 0.f, FParse::Param(FCommandLine::Get(), TEXT("charaim")) ? 1.f : 0.f);
	Cap->CaptureScene(); ++NTick;
	{ TArray<USceneComponent*> Kids; if (BodyRoot) BodyRoot->GetChildrenComponents(true, Kids); Dbg = FString::Printf(TEXT("ticks=%d reg=%d tgt=%d show=%d kids=%d rt=%dx%d res=%d vis=%d loc=%.0f"), NTick, (int)Cap->IsRegistered(), (int)(Cap->TextureTarget == RT), Cap->ShowOnlyActors.Num(), Kids.Num(), RT ? RT->SizeX : 0, RT ? RT->SizeY : 0, RT && RT->GameThread_GetRenderTargetResource() ? 1 : 0, (int)Cap->IsVisible(), GetActorLocation().Z); }
}
