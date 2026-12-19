#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Q3Hud.generated.h"

class AQ3GameMode;

UCLASS()
class AQ3Hud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	float MX = 0, MY = 0, Sc = 1.f, PadX = 0, PadY = 0; bool bClick = false, bDown = false;
	UPROPERTY() UFont* Med = nullptr;
	UPROPERTY() UFont* Big = nullptr;
	void DrawMenu(AQ3GameMode* GM, APlayerController* PC);
	void DrawAutomap(AQ3GameMode* GM, class AQ3Player* P);
	void CentredText(const FString& T, float Y, const FLinearColor& C, UFont* F, float Scale);
	bool Button(const FString& T, float X, float Y, float W, float H, bool bOn = true);
	void Slider(const FString& Label, float X, float Y, float TrackW, float& Val, float Mn, float Mx, const FString& Txt);
};
