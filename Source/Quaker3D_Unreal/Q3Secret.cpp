#include "Q3Secret.h"
#include "Q3Common.h"
#include "Q3Fx.h"
#include "Q3Sfx.h"
#include "Q3GameMode.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AQ3SecretWall::AQ3SecretWall()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCastShadow(false);
	bReplicates = true; SetReplicateMovement(false); bAlwaysRelevant = true;
}

void AQ3SecretWall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3SecretWall, LevelNo); DOREPLIFETIME(AQ3SecretWall, Height);
}

void AQ3SecretWall::Init(int32 InLevel, float InHeight) { LevelNo = InLevel; Height = InHeight; BuildLook(); }
void AQ3SecretWall::OnRep_Look() { BuildLook(); }

// Same wall hue as the level, a little paler, with dark cracks across all four faces.
void AQ3SecretWall::BuildLook()
{
	if (bBuilt) return;
	bBuilt = true;
	const uint8 Hue = (uint8)((LevelNo * 23 + 10) % 256);
	const float K = Q3::Cell / 100.f, H = Height / 100.f;
	Mesh->SetStaticMesh(Q3::CubeMesh());
	Mesh->SetMaterial(0, Q3::Mat(this, FLinearColor::MakeFromHSV8(Hue, 70, 170)));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetWorldScale3D(FVector(K, K, H));
	const FLinearColor Dark(.01f, .01f, .012f);
	const float Half = Q3::Cell * .5f + 1.5f;
	for (int32 Side = 0; Side < 4; Side++)
	{
		const FRotator Face(0.f, Side * 90.f, 0.f);
		const struct { float Y, Z, Len, Roll; } Bars[3] = { { -30.f, 170.f, 190.f, 12.f }, { 25.f, 120.f, 150.f, -18.f }, { 0.f, 250.f, 120.f, 35.f } };
		for (const auto& B : Bars)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(RootComponent); C->RegisterComponent();
			C->SetStaticMesh(Q3::CubeMesh()); C->SetMaterial(0, Q3::Shared(Dark));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			const FVector Local = Face.RotateVector(FVector(Half, B.Y, B.Z - Height * .5f));
			C->SetWorldLocation(GetActorLocation() + Local);
			C->SetWorldRotation(Face + FRotator(0.f, 0.f, B.Roll));
			C->SetWorldScale3D(FVector(.02f, .05f, B.Len / 100.f));
		}
	}
}

void AQ3SecretWall::Crack(float Dmg)
{
	if (!HasAuthority() || bOpened || Dmg <= 0.f) return;
	Hp -= Dmg;
	if (Hp > 0.f)
	{
		Q3Fx::Blast(GetWorld(), GetActorLocation() + FVector(0, 0, 0), 14.f, FLinearColor(.7f, .65f, .55f), .2f);
		return;
	}
	bOpened = true;
	const FVector At = GetActorLocation();
	Q3Fx::Blast(GetWorld(), At, 260.f, FLinearColor(.75f, .7f, .6f), .45f);
	Q3Fx::Gibs(GetWorld(), At, FLinearColor(.5f, .47f, .42f), 1.2f);
	Q3Fx::Shake(GetWorld(), At, 22.f);
	Q3Sfx::Play(GetWorld(), Q3Sfx::Thump, At, 1.f);
	Q3Sfx::Play(GetWorld(), Q3Sfx::Explosion, At, .5f);
	if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->SecretFound();
	Destroy();
}
