#include "Q3Controller.h"
#include "Q3GameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AQ3Controller::AQ3Controller()
{
	bShouldPerformFullTickWhenPaused = true;
}

void AQ3Controller::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (!GM || !IsLocalController()) return;
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right) || (GM->Menu != EQ3Menu::None && WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))) GM->OnEscape();
	if (GM->bMatchOver && GM->Menu != EQ3Menu::Over && !bOverShown) { bOverShown = true; GM->Menu = EQ3Menu::Over; }
	if (!GM->bMatchOver) { bOverShown = false; if (GM->Menu == EQ3Menu::Over) GM->CloseMenu(); }
	const int32 M = (int32)GM->Menu;
	if (M != Applied)
	{
		Applied = M;
		const bool bMenu = GM->Menu != EQ3Menu::None;
		if (!GM->IsNetGame()) UGameplayStatics::SetGamePaused(this, bMenu);                // other people keep playing, so a network game never pauses
		bShowMouseCursor = bMenu;
		if (bMenu) { FInputModeGameAndUI Mode; Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); Mode.SetHideCursorDuringCapture(false); SetInputMode(Mode); }
		else SetInputMode(FInputModeGameOnly());
	}
}
