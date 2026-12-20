#include "Q3Mode.h"
#include "Q3GameMode.h"
#include "Q3Player.h"
#include "Q3Hud.h"
#include "Q3Controller.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

bool Q3Dedicated() { static const bool B = FParse::Param(FCommandLine::Get(), TEXT("dedicated")); return B; }

AQ3Mode::AQ3Mode()
{
	DefaultPawnClass = AQ3Player::StaticClass();
	HUDClass = AQ3Hud::StaticClass();
	PlayerControllerClass = AQ3Controller::StaticClass();
	bUseSeamlessTravel = false;
}

void AQ3Mode::InitGame(const FString& Map, const FString& Options, FString& Err)
{
	Super::InitGame(Map, Options, Err);
	if (Q3Dedicated() && GEngine) { GEngine->bUseFixedFrameRate = true; GEngine->FixedFrameRate = 30.f; }       // a server does not need to spin flat out
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Director = GetWorld()->SpawnActor<AQ3GameMode>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
	if (Director) Director->Init(Options);
}

AActor* AQ3Mode::ChoosePlayerStart_Implementation(AController* P) { return Director ? Director->GetStart() : nullptr; }

void AQ3Mode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

void AQ3Mode::RestartPlayer(AController* NewPlayer)
{
	if (Q3Dedicated() && NewPlayer && NewPlayer->IsLocalController()) return;                   // the dedicated host has no player of its own
	Super::RestartPlayer(NewPlayer);
}

void AQ3Mode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (Director) if (AQ3Player* P = Cast<AQ3Player>(NewPlayer->GetPawn())) Director->OnPlayerJoined(P);
}

void AQ3Mode::Logout(AController* Exiting)
{
	if (Director) if (AQ3Player* P = Cast<AQ3Player>(Exiting->GetPawn())) { if (P->bHasFlag) Director->DropFlagOf(P); }
	Super::Logout(Exiting);
	if (Director) Director->SyncBots();
}
