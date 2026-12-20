#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Q3Mode.generated.h"

// true when started with -dedicated: a server with no local player, no window and no sound
bool Q3Dedicated();

// The thin Unreal game mode (it only exists on the server / single player). All of the game's rules live in AQ3GameMode, the replicated director.
UCLASS()
class AQ3Mode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AQ3Mode();
	virtual void InitGame(const FString& Map, const FString& Options, FString& Err) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* P) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
private:
	UPROPERTY() class AQ3GameMode* Director = nullptr;
};
