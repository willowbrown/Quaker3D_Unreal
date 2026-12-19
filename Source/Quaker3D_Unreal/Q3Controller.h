#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Q3Controller.generated.h"

// Keeps ticking while the game is paused so the menus can read the mouse, and applies the menu's input mode.
UCLASS()
class AQ3Controller : public APlayerController
{
	GENERATED_BODY()
public:
	AQ3Controller();
	virtual void PlayerTick(float Dt) override;
private:
	int32 Applied = -1; bool bOverShown = false;
};
