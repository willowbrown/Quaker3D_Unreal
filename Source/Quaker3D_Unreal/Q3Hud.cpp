#include "Q3Hud.h"
#include "Q3Look.h"
#include "Q3Preview.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Q3Common.h"
#include "Q3Level.h"
#include "Q3Player.h"
#include "Q3GameMode.h"
#include "Q3Enemy.h"
#include "Q3Team.h"
#include "Q3Sfx.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "HAL/PlatformTime.h"

void AQ3Hud::Shadow(const FString& T, const FLinearColor& C, float X, float Y, UFont* F, float Scale)
{
	DrawText(T, FLinearColor(0, 0, 0, .75f), X + 2.f * Sc, Y + 2.f * Sc, F, Scale);
	DrawText(T, C, X, Y, F, Scale);
}

void AQ3Hud::CentredText(const FString& T, float Y, const FLinearColor& C, UFont* F, float Scale)
{
	float W = 0, H = 0; GetTextSize(T, W, H, F, Scale);
	Shadow(T, C, (Canvas->SizeX - W) * .5f, Y, F, Scale);
}

// a vertical gradient from Top to Bot
void AQ3Hud::Gradient(float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bot)
{
	const int32 N = 12;
	for (int32 i = 0; i < N; i++) DrawRect(FMath::Lerp(Top, Bot, (i + .5f) / N), X, Y + H * i / N, W, H / N + 1.f);
}

// a dark glass panel with a bevelled edge and gold corner brackets
void AQ3Hud::Panel(float X, float Y, float W, float H, float A)
{
	Gradient(X, Y, W, H, FLinearColor(.13f, .13f, .16f, A), FLinearColor(.02f, .02f, .03f, A));
	DrawRect(FLinearColor(1, 1, 1, .18f), X, Y, W, 1.f); DrawRect(FLinearColor(0, 0, 0, .6f), X, Y + H - 1.f, W, 1.f);
	DrawRect(FLinearColor(1, 1, 1, .06f), X, Y, 1.f, H); DrawRect(FLinearColor(0, 0, 0, .4f), X + W - 1.f, Y, 1.f, H);
	const FLinearColor G(.95f, .72f, .25f, .85f); const float L = 10.f * Sc, T = 2.f;
	DrawRect(G, X, Y, L, T); DrawRect(G, X, Y, T, L); DrawRect(G, X + W - L, Y, L, T); DrawRect(G, X + W - T, Y, T, L);
	DrawRect(G, X, Y + H - T, L, T); DrawRect(G, X, Y + H - L, T, L); DrawRect(G, X + W - L, Y + H - T, L, T); DrawRect(G, X + W - T, Y + H - L, T, L);
}

// a status bar: dark well, glossy fill, quarter ticks
void AQ3Hud::StatBar(float X, float Y, float W, float H, float Frac, const FLinearColor& C)
{
	DrawRect(FLinearColor(0, 0, 0, .8f), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
	DrawRect(FLinearColor(.12f, .12f, .13f, 1.f), X, Y, W, H);
	const float F = FMath::Clamp(Frac, 0.f, 1.f);
	if (F > 0.f) { Gradient(X, Y, W * F, H, C * 1.35f + FLinearColor(.08f, .08f, .08f, 0), C * .55f); DrawRect(FLinearColor(1, 1, 1, .22f), X, Y, W * F, H * .22f); }
	for (int32 i = 1; i < 4; i++) DrawRect(FLinearColor(0, 0, 0, .55f), X + W * i / 4.f, Y, 2.f, H);
}

void AQ3Hud::Vignette(float W, float H, float Strength)
{
	for (int32 i = 0; i < 12; i++)
	{
		const float T = (12 - i) * .014f * Strength, Th = (i + 1) * 7.f * Sc * (H / 720.f > 1.f ? 1.f : 1.f);
		DrawRect(FLinearColor(0, 0, 0, T), 0, 0, W, Th * .6f); DrawRect(FLinearColor(0, 0, 0, T), 0, H - Th * .6f, W, Th * .6f);
		DrawRect(FLinearColor(0, 0, 0, T), 0, 0, Th, H); DrawRect(FLinearColor(0, 0, 0, T), W - Th, 0, Th, H);
	}
}

bool AQ3Hud::Button(const FString& T, float X, float Y, float W, float H, bool bOn)
{
	const bool bHover = MX >= X && MX <= X + W && MY >= Y && MY <= Y + H;
	DrawRect(FLinearColor(0, 0, 0, .55f), X + 3.f, Y + 4.f, W, H);                                           // drop shadow
	if (bHover && bOn) Gradient(X, Y, W, H, FLinearColor(.98f, .55f, .14f, .97f), FLinearColor(.5f, .2f, .03f, .97f));
	else Gradient(X, Y, W, H, FLinearColor(.2f, .2f, .23f, .94f), FLinearColor(.06f, .06f, .08f, .94f));
	DrawRect(FLinearColor(1, 1, 1, bHover && bOn ? .45f : .2f), X, Y, W, 1.f);                                // bevel highlight
	DrawRect(FLinearColor(0, 0, 0, .7f), X, Y + H - 2.f, W, 2.f);
	const FLinearColor Edge(.95f, .75f, .25f, bOn ? (bHover ? 1.f : .6f) : .2f);
	DrawRect(Edge, X, Y, W, 1.f); DrawRect(Edge, X, Y + H - 1.f, W, 1.f); DrawRect(Edge, X, Y, 1.f, H); DrawRect(Edge, X + W - 1.f, Y, 1.f, H);
	if (bOn) DrawRect(FLinearColor(.95f, .5f, .1f, bHover ? 1.f : .7f), X, Y, 4.f * Sc, H);                   // accent bar
	float TW = 0, TH = 0; GetTextSize(T, TW, TH, Med, Sc);
	Shadow(T, bOn ? (bHover ? FLinearColor(1, 1, 1) : FLinearColor(.92f, .92f, .92f)) : FLinearColor(.45f, .45f, .45f), X + (W - TW) * .5f, Y + (H - TH) * .5f, Med, Sc);
	return bHover && bClick && bOn;
}

void AQ3Hud::Slider(const FString& Label, float X, float Y, float TrackW, float& Val, float Mn, float Mx, const FString& Txt)
{
	Shadow(Label, FLinearColor(1, 1, 1), X, Y, Med, Sc);
	const float TX = X + 300.f * Sc, TY = Y + 10.f * Sc;
	DrawRect(FLinearColor(0, 0, 0, .8f), TX - 2.f, TY - 2.f, TrackW + 4.f, 8.f * Sc + 4.f); DrawRect(FLinearColor(.14f, .14f, .16f, 1.f), TX, TY, TrackW, 8.f * Sc);
	if (bDown && MX >= TX - 10.f && MX <= TX + TrackW + 10.f && MY >= Y - 8.f * Sc && MY <= Y + 36.f * Sc)
		Val = FMath::Lerp(Mn, Mx, FMath::Clamp((MX - TX) / TrackW, 0.f, 1.f));
	const float K = (Val - Mn) / (Mx - Mn);
	Gradient(TX, TY, TrackW * K, 8.f * Sc, FLinearColor(1.f, .6f, .15f), FLinearColor(.55f, .22f, .04f));
	Gradient(TX + TrackW * K - 7.f * Sc, TY - 8.f * Sc, 14.f * Sc, 24.f * Sc, FLinearColor(1.f, .92f, .6f), FLinearColor(.7f, .5f, .15f)); DrawRect(FLinearColor(0, 0, 0, .6f), TX + TrackW * K - 7.f * Sc, TY + 15.f * Sc, 14.f * Sc, 1.f);
	DrawText(Txt, FLinearColor(1.f, .85f, .4f), TX + TrackW + 20.f * Sc, Y, Med, Sc);
}

void AQ3Hud::DrawMenu(AQ3GameMode* GM, APlayerController* PC)
{
	{                                                                                                         // test flags: -charpage opens the Character screen, -charlook=a_b_c sets the look
		static bool bCp = false; FString Lk;
		if (!bCp && FPlatformTime::Seconds() - GStartTime > 4.0 && GM->Menu == EQ3Menu::Main)
		{
			bCp = true;
			if (FParse::Value(FCommandLine::Get(), TEXT("charlook="), Lk)) FQ3Look::Mine() = FQ3Look::Parse(Lk.Replace(TEXT("_"), TEXT(",")));
			if (FParse::Param(FCommandLine::Get(), TEXT("charpage"))) GM->OpenMenu(EQ3Menu::Character);
		}
	}
	const float W = Canvas->SizeX, H = Canvas->SizeY;
	const float A0 = GM->Menu == EQ3Menu::Main ? .84f : .72f;
	Gradient(0, 0, W, H, FLinearColor(.07f, .045f, .04f, A0), FLinearColor(.0f, .0f, .0f, A0));
	Vignette(W, H, 2.2f);
	{ const float Tm = (float)FPlatformTime::Seconds(); for (int32 i = 0; i < 56; i++) { const float Fx = FMath::Frac(i * .6180339f), Ph = FMath::Frac(Tm * (.025f + .02f * (i % 5)) + i * .137f); const float Px = Fx * W + FMath::Sin(Tm * .6f + i) * 24.f * Sc, Py = H * (1.05f - Ph * 1.1f), Sz = (2.f + (i % 3)) * Sc; DrawRect(FLinearColor(1.f, .5f + .25f * Fx, .12f, (1.f - Ph) * .55f), Px, Py, Sz, Sz); } }
	const float BW = 380.f * Sc, BH = 54.f * Sc, BX = (W - BW) * .5f;
	const FString Diffs[4] = { TEXT("Easy"), TEXT("Medium"), TEXT("Hard"), TEXT("Really Hard") };
	float Y = GM->Menu == EQ3Menu::Main ? H * .255f : H * .30f;
	auto Next = [&]() { const float Cur = Y; Y += BH + 14.f * Sc; return Cur; };

	switch (GM->Menu)
	{
	case EQ3Menu::Main:
		CentredText(TEXT("QUAKER 3D"), H * .06f + 4.f * Sc, FLinearColor(.45f, .12f, .02f), Big, 4.5f * Sc);
		CentredText(TEXT("QUAKER 3D"), H * .06f, FLinearColor(1.f, .78f, .25f), Big, 4.5f * Sc);
		Gradient(W * .5f - 300.f * Sc, H * .06f + 112.f * Sc, 600.f * Sc, 3.f * Sc, FLinearColor(.95f, .55f, .1f, 0.f), FLinearColor(.95f, .55f, .1f, 1.f));
		CentredText(TEXT("Unreal Engine edition"), H * .06f + 120.f * Sc, FLinearColor(.8f, .8f, .8f), Med, Sc);
		{
			const float Yr = Next();
			if (Button(TEXT("New Game"), BX, Yr, BW * .5f - 5.f * Sc, BH)) GM->StartGame(0);
			if (Button(Diffs[GM->Difficulty], BX + BW * .5f + 5.f * Sc, Yr, BW * .5f - 5.f * Sc, BH)) { GM->Difficulty = (GM->Difficulty + 1) % 4; GM->SaveSettings(); }
		}
		if (GM->HasSave() && !GM->IsNetGame() && Button(TEXT("Load Game"), BX, Next(), BW, BH)) { if (GM->LoadGame()) GM->CloseMenu(); }
		if (Button(TEXT("Team Battle  -  Open Field"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Class);
		if (Button(TEXT("Multiplayer  -  LAN or IP"), BX, Next(), BW, BH)) { GM->OpenMenu(EQ3Menu::Multi); GM->LanSearch(); }
		if (Button(TEXT("Level Select"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Levels);
		{
			const float Yr = Next(); FQ3Look& Lk = FQ3Look::Mine();
			if (Button(FString::Printf(TEXT("Character: %s"), Lk.Female ? TEXT("Female") : TEXT("Male")), BX, Yr, BW * .5f - 5.f * Sc, BH)) { Lk.Female ^= 1; Lk.HairStyle = Lk.Female ? 4 : 1; FQ3Look::SaveMine(); }
			if (Button(TEXT("Customize..."), BX + BW * .5f + 5.f * Sc, Yr, BW * .5f - 5.f * Sc, BH)) GM->OpenMenu(EQ3Menu::Character);
		}
		if (Button(TEXT("Options"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Options);
		if (Button(TEXT("Quit"), BX, Next(), BW, BH)) PC->ConsoleCommand(TEXT("quit"));
		break;
	case EQ3Menu::Pause:
		CentredText(TEXT("PAUSED"), H * .12f, FLinearColor(1.f, .75f, .2f), Big, 2.2f * Sc);
		Y = H * .27f;
		if (Button(TEXT("Resume"), BX, Next(), BW, BH)) GM->CloseMenu();
		if (GM->IsServer() && Button(GM->GameKind == 2 ? TEXT("Restart Match") : TEXT("Restart Level"), BX, Next(), BW, BH)) { if (GM->GameKind == 2) GM->StartTeam(1); else { GM->RestartLevel(); GM->CloseMenu(); } }
		if (GM->bTeam && Button(TEXT("Change Class"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Class);
		if (!GM->IsNetGame() && GM->GameKind == 0 && !GM->bTeam && Button(TEXT("Save Game  (F5)"), BX, Next(), BW, BH)) { GM->SaveGame(); GM->CloseMenu(); }
		if (!GM->IsNetGame() && GM->HasSave() && Button(TEXT("Load Game  (F9)"), BX, Next(), BW, BH)) { if (GM->LoadGame()) GM->CloseMenu(); }
		if (!GM->IsNetGame() && Button(TEXT("Level Select"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Levels);
		if (Button(TEXT("Options"), BX, Next(), BW, BH)) GM->OpenMenu(EQ3Menu::Options);
		if (Button(GM->IsNetGame() ? TEXT("Leave Game") : TEXT("Main Menu"), BX, Next(), BW, BH)) { if (GM->IsNetGame()) GM->LeaveGame(); else { GM->LoadLevel(0, true); GM->OpenMenu(EQ3Menu::Main); } }
		if (Button(TEXT("Quit"), BX, Next(), BW, BH)) PC->ConsoleCommand(TEXT("quit"));
		break;
	case EQ3Menu::Options:
	{
		CentredText(TEXT("OPTIONS"), H * .10f, FLinearColor(1.f, .75f, .2f), Big, 2.f * Sc);
		const float X = W * .5f - 380.f * Sc; const float TW = 360.f * Sc;
		Y = H * .2f;
		Slider(TEXT("Master volume"), X, Y, TW, GM->MasterVol, 0.f, 1.f, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(GM->MasterVol * 100.f))); Y += 56.f * Sc;
		Slider(TEXT("Effects volume"), X, Y, TW, GM->FxVol, 0.f, 1.f, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(GM->FxVol * 100.f))); Y += 56.f * Sc;
		Slider(TEXT("Music volume"), X, Y, TW, GM->MusicVol, 0.f, 1.f, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(GM->MusicVol * 100.f))); Y += 56.f * Sc;
		Slider(TEXT("Mouse sensitivity"), X, Y, TW, GM->Sens, 0.02f, 0.30f, FString::Printf(TEXT("%.2f"), GM->Sens)); Y += 56.f * Sc;
		Slider(TEXT("Field of view"), X, Y, TW, GM->Fov, 70.f, 120.f, FString::Printf(TEXT("%d"), FMath::RoundToInt(GM->Fov))); Y += 66.f * Sc;
		if (Button(FString::Printf(TEXT("Invert mouse Y:  %s"), GM->bInvertY ? TEXT("ON") : TEXT("OFF")), BX, Y, BW, BH)) GM->bInvertY = !GM->bInvertY; Y += BH + 14.f * Sc;
		if (Button(FString::Printf(TEXT("Difficulty:  %s"), *Diffs[GM->Difficulty]), BX, Y, BW, BH)) GM->Difficulty = (GM->Difficulty + 1) % 4; Y += BH + 6.f * Sc;
		CentredText(TEXT("Difficulty applies from the next level you load."), Y, FLinearColor(.65f, .65f, .65f), Med, .8f * Sc); Y += 60.f * Sc;
		if (Button(TEXT("Back"), BX, Y, BW, BH)) { GM->SaveSettings(); GM->Menu = GM->MenuBack; }
		break;
	}
	case EQ3Menu::Character:
	{
		FQ3Look& L = FQ3Look::Mine();
		CentredText(TEXT("CREATE YOUR CHARACTER"), H * .04f, FLinearColor(1.f, .75f, .2f), Big, 1.7f * Sc);
		const float LX = W * .5f - 600.f * Sc, TW = 230.f * Sc, BW2 = 150.f * Sc, BH2 = 40.f * Sc; float Yc = H * .14f;
		if (Button(FString::Printf(TEXT("%s"), L.Female ? TEXT("Female") : TEXT("Male")), LX, Yc, BW2, BH2)) { L.Female ^= 1; L.HairStyle = L.Female ? 4 : 1; }
		if (Button(FString::Printf(TEXT("Hair: %s"), FQ3Look::HairStyleName(L.HairStyle)), LX + BW2 + 8.f * Sc, Yc, BW2 + 40.f * Sc, BH2)) L.HairStyle = (L.HairStyle + 1) % FQ3Look::NHair;
		if (Button(FString::Printf(TEXT("Hair colour: %s"), FQ3Look::HairName(L.HairCol)), LX + BW2 * 2.f + 56.f * Sc, Yc, BW2 + 70.f * Sc, BH2)) L.HairCol = (L.HairCol + 1) % FQ3Look::NHairCol;
		Yc += BH2 + 8.f * Sc;
		if (Button(FString::Printf(TEXT("Eyes: %s"), FQ3Look::EyeName(L.EyeCol)), LX, Yc, BW2 + 70.f * Sc, BH2)) L.EyeCol = (L.EyeCol + 1) % FQ3Look::NEye;
		Yc += BH2 + 14.f * Sc;
		auto Sl = [&](const TCHAR* Name, int32& V) { float F = (float)V; Slider(Name, LX, Yc, TW, F, 0.f, 100.f, FString::FromInt(FMath::RoundToInt(F))); V = FMath::RoundToInt(F); Yc += 36.f * Sc; };
		Sl(TEXT("Skin tone"), L.Skin);
		for (int32 i = 0; i < FQ3Look::NF; i++) Sl(FQ3Look::FaceName(i), L.F[i]);
		const float PX = W * .5f + 40.f * Sc, PY = H * .13f, PH = H * .72f, PW = PH * 640.f / 900.f;
		if (GM->Preview && GM->Preview->RT)
		{
			DrawRect(FLinearColor(0, 0, 0, .8f), PX - 3.f, PY - 3.f, PW + 6.f, PH + 6.f);
			DrawTexture(GM->Preview->RT, PX, PY, PW, PH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
			static float LastMX = 0.f;
			if (bDown && MX >= PX && MX <= PX + PW && MY >= PY && MY <= PY + PH) GM->Preview->Yaw += (MX - LastMX) * .6f;
			LastMX = MX;
			CentredText(TEXT("Drag to turn"), PY + PH + 6.f * Sc, FLinearColor(.7f, .7f, .7f), Med, .8f * Sc);
			if (FParse::Param(FCommandLine::Get(), TEXT("previewdebug"))) CentredText(GM->Preview->Dbg, PY + PH + 30.f * Sc, FLinearColor(1.f, 1.f, .3f), Med, .7f * Sc);
		}
		const float By = H - 70.f * Sc;
		if (Button(TEXT("Randomize"), W * .5f - 300.f * Sc, By, 280.f * Sc, BH)) { const FQ3Look R = FQ3Look::Random(FMath::RandRange(1, 100000), L.Female); L.Skin = R.Skin; L.HairStyle = R.HairStyle; L.HairCol = R.HairCol; L.EyeCol = R.EyeCol; for (int32 i = 0; i < FQ3Look::NF; i++) L.F[i] = R.F[i]; }
		if (Button(TEXT("Done"), W * .5f + 20.f * Sc, By, 280.f * Sc, BH)) { FQ3Look::SaveMine(); GM->Menu = GM->MenuBack; if (GM->Preview) GM->Preview->bShow = false; }
		break;
	}
	case EQ3Menu::Levels:
	{
		CentredText(TEXT("SELECT LEVEL"), H * .05f, FLinearColor(1.f, .75f, .2f), Big, 2.f * Sc);
		const int32 Cols = 4; const float CW = 270.f * Sc, CH = 50.f * Sc, Gap = 12.f * Sc;
		const float GX = (W - (Cols * CW + (Cols - 1) * Gap)) * .5f; const float GY = H * .17f;
		for (int32 i = 0; i < Q3Levels::Count; i++)
			if (Button(FString::Printf(TEXT("%d  %s"), i + 1, Q3Levels::Names[i]), GX + (i % Cols) * (CW + Gap), GY + (i / Cols) * (CH + Gap), CW, CH)) GM->StartGame(i);
		if (Button(TEXT("Back"), BX, H - 86.f * Sc, BW, BH)) GM->Menu = GM->MenuBack;
		break;
	}
	case EQ3Menu::Class:
	{
		AQ3Player* Me = Cast<AQ3Player>(GetOwningPawn()); const int32 MyTeam = Me ? Me->Team : 0;
		const FLinearColor TCol = Q3Team::Color(MyTeam);
		CentredText(GM->bTeam ? FString::Printf(TEXT("%s TEAM  -  choose your class"), Q3Team::Name(MyTeam)) : FString(TEXT("TEAM BATTLE  -  choose your class")), H * .04f, TCol + FLinearColor(.2f, .2f, .2f), Big, 1.6f * Sc);
		CentredText(TEXT("Capture the enemy flag 3 times (or lead after 10 minutes). Bots fill every other class on both teams."), H * .04f + 70.f * Sc, FLinearColor(.75f, .75f, .75f), Med, .75f * Sc);
		const float CW = 330.f * Sc, CH = 150.f * Sc, Gap = 14.f * Sc; const float GX = (W - (3 * CW + 2 * Gap)) * .5f, GY = H * .2f;
		for (int32 i = 0; i < 9; i++)
		{
			const FQ3Class& C = Q3Team::Class(i); const float BX2 = GX + (i % 3) * (CW + Gap), BY2 = GY + (i / 3) * (CH + Gap);
			if (Button(TEXT(""), BX2, BY2, CW, CH)) { if (!GM->bTeam) GM->StartTeam(i); else { if (Me) Me->ServerChooseClass(i); GM->CloseMenu(); } }
			DrawRect(C.Color, BX2 + 2.f, BY2 + 2.f, 10.f * Sc, CH - 4.f);
			static const int32 Dummy = 0; (void)Dummy;
			FString Guns; for (int32 g : C.Guns) if (g != 0) Guns += (Guns.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(Q3Weapons::Get(g).Name);
			DrawText(C.Name, (GM->bTeam && Me && i == Me->NextCls) ? FLinearColor(1.f, .9f, .4f) : FLinearColor::White, BX2 + 22.f * Sc, BY2 + 8.f * Sc, Big, .85f * Sc);
			DrawText(FString::Printf(TEXT("%d health, speed %.2fx"), C.Hp, C.Speed), FLinearColor(.9f, .9f, .9f), BX2 + 22.f * Sc, BY2 + 50.f * Sc, Med, .75f * Sc);
			DrawText(Guns, FLinearColor(1.f, .8f, .4f), BX2 + 22.f * Sc, BY2 + 78.f * Sc, Med, .75f * Sc);
			DrawText(C.Blurb, FLinearColor(.7f, .7f, .7f), BX2 + 22.f * Sc, BY2 + 108.f * Sc, Med, .62f * Sc);
		}
		if (Button(TEXT("Back"), BX, H - 80.f * Sc, BW, BH)) { if (GM->bTeam) GM->CloseMenu(); else GM->Menu = EQ3Menu::Main; }
		if (GM->bTeam) CentredText(TEXT("A new class starts when you next respawn (at once if you are in your own base)."), H - 120.f * Sc, FLinearColor(.65f, .65f, .65f), Med, .7f * Sc);
		break;
	}
	case EQ3Menu::Multi:
	{
		CentredText(TEXT("MULTIPLAYER"), H * .05f, FLinearColor(1.f, .75f, .2f), Big, 2.f * Sc);
		const float X = W * .5f - 440.f * Sc; float Yy = H * .17f;
		DrawText(TEXT("Host a game on this computer (others join over your network):"), FLinearColor(.85f, .85f, .85f), X, Yy, Med, .85f * Sc); Yy += 34.f * Sc;
		const float HW = 280.f * Sc;
		if (Button(TEXT("Co-op  (level 1)"), X, Yy, HW, BH)) GM->HostGame(0, 0, 1);
		if (Button(TEXT("Deathmatch  (PvP)"), X + HW + 14.f * Sc, Yy, HW, BH)) GM->HostGame(1, 4, 1);
		if (Button(TEXT("Team Battle"), X + (HW + 14.f * Sc) * 2.f, Yy, HW, BH)) GM->HostGame(2, 0, 1);
		Yy += BH + 8.f * Sc;
		if (Button(GM->bPublic ? TEXT("Show my game in the online list:  ON  (others see your IP address)") : TEXT("Show my game in the online list:  OFF"), X, Yy, 868.f * Sc, 40.f * Sc)) { GM->bPublic = !GM->bPublic; GM->SaveSettings(); }
		Yy += 54.f * Sc;
		DrawText(TEXT("Join a game by address (type the host's IP address, then Enter):"), FLinearColor(.85f, .85f, .85f), X, Yy, Med, .85f * Sc); Yy += 34.f * Sc;
		static const struct { FKey K; const TCHAR* C; } Typed[] = { { EKeys::Zero, TEXT("0") }, { EKeys::One, TEXT("1") }, { EKeys::Two, TEXT("2") }, { EKeys::Three, TEXT("3") }, { EKeys::Four, TEXT("4") }, { EKeys::Five, TEXT("5") }, { EKeys::Six, TEXT("6") }, { EKeys::Seven, TEXT("7") }, { EKeys::Eight, TEXT("8") }, { EKeys::Nine, TEXT("9") }, { EKeys::NumPadZero, TEXT("0") }, { EKeys::NumPadOne, TEXT("1") }, { EKeys::NumPadTwo, TEXT("2") }, { EKeys::NumPadThree, TEXT("3") }, { EKeys::NumPadFour, TEXT("4") }, { EKeys::NumPadFive, TEXT("5") }, { EKeys::NumPadSix, TEXT("6") }, { EKeys::NumPadSeven, TEXT("7") }, { EKeys::NumPadEight, TEXT("8") }, { EKeys::NumPadNine, TEXT("9") }, { EKeys::Period, TEXT(".") }, { EKeys::Decimal, TEXT(".") }, { EKeys::Semicolon, TEXT(":") } };
		for (const auto& T : Typed) if (PC->WasInputKeyJustPressed(T.K) && GM->JoinText.Len() < 24) GM->JoinText += T.C;
		if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && GM->JoinText.Len() > 0) GM->JoinText.LeftChopInline(1);
		DrawRect(FLinearColor(.05f, .05f, .07f, .95f), X, Yy, 520.f * Sc, BH);
		DrawText(GM->JoinText + ((int32)(FPlatformTime::Seconds() * 2.0) % 2 ? TEXT("_") : TEXT(" ")), FLinearColor::White, X + 12.f * Sc, Yy + 12.f * Sc, Med, Sc);
		if (Button(TEXT("Join"), X + 540.f * Sc, Yy, 200.f * Sc, BH, GM->JoinText.Len() > 0) || PC->WasInputKeyJustPressed(EKeys::Enter)) { if (GM->JoinText.Len() > 0) GM->JoinAny(GM->JoinText); }
			if (Button(TEXT("Join a game hosted by the Unity version (Co-op, PvP or Team Battle)"), X, Yy + BH + 8.f * Sc, 740.f * Sc, BH, GM->JoinText.Len() > 0)) GM->JoinUnity(GM->JoinText);
			if (!GM->UnityStatus.IsEmpty()) DrawText(GM->UnityStatus, FLinearColor(1.f, .85f, .4f), X, Yy + 2.f * BH + 16.f * Sc, Med, .8f * Sc);
			Yy += 2.f * BH + 56.f * Sc;
		DrawText(TEXT("Servers (on your network and online):"), FLinearColor(.85f, .85f, .85f), X, Yy, Med, .85f * Sc);
		if (Button(TEXT("Search again"), X + 540.f * Sc, Yy - 8.f * Sc, 200.f * Sc, 40.f * Sc)) GM->LanSearch();
		Yy += 40.f * Sc;
		TArray<AQ3GameMode::FLanGame> All = GM->LanGames; All.Append(GM->OnlineGames);
		const int32 Rows = FMath::Max(1, (int32)((H - 92.f * Sc - Yy) / (48.f * Sc))), Pages = FMath::Max(1, FMath::DivideAndRoundUp(All.Num(), Rows));
		GM->ServerPage %= Pages;
		if (Pages > 1 && Button(FString::Printf(TEXT("More  (%d/%d)"), GM->ServerPage + 1, Pages), X + 754.f * Sc, Yy - 48.f * Sc, 160.f * Sc, 40.f * Sc)) GM->ServerPage = (GM->ServerPage + 1) % Pages;
		for (int32 i = GM->ServerPage * Rows; i < All.Num() && i < (GM->ServerPage + 1) * Rows; i++)
		{
			const auto& G = All[i]; static const TCHAR* Kinds[3] = { TEXT("Co-op"), TEXT("Deathmatch"), TEXT("Team Battle") };
			if (Button(FString::Printf(TEXT("%s:  %s   -   %d player(s)   -   %s"), G.bOnline ? *G.Name : TEXT("LAN"), Kinds[FMath::Clamp(G.Kind, 0, 2)], G.Players, *G.Address), X, Yy, 868.f * Sc, 42.f * Sc)) GM->JoinGame(G.Address);
			Yy += 48.f * Sc;
		}
		const FString Note = !GM->OnlineStatus.IsEmpty() ? GM->OnlineStatus : All.Num() == 0 ? FString(TEXT("none found")) : FString();
		if (!Note.IsEmpty()) DrawText(Note, FLinearColor(.6f, .6f, .6f), X, Yy, Med, .8f * Sc);
		if (Button(TEXT("Back"), BX, H - 86.f * Sc, BW, BH)) GM->Menu = GM->MenuBack;
		break;
	}
	case EQ3Menu::Over:
	{
		const bool bDraw = GM->Winner == 2;
		if (GM->GameKind == 2)
		{
			CentredText(bDraw ? FString(TEXT("A DRAW")) : FString::Printf(TEXT("%s TEAM WINS"), Q3Team::Name(GM->Winner)), H * .12f, bDraw ? FLinearColor::White : Q3Team::Color(GM->Winner), Big, 3.f * Sc);
			CentredText(FString::Printf(TEXT("RED %d  :  %d BLUE"), GM->TeamScore[0], GM->TeamScore[1]), H * .12f + 130.f * Sc, FLinearColor(1.f, .85f, .4f), Big, 1.4f * Sc);
		}
		else CentredText(GM->OverText, H * .12f, FLinearColor(1.f, .85f, .4f), Big, 2.2f * Sc);
		Y = H * .5f;
		if (!GM->IsNetGame() && GM->GameKind == 0 && GM->HasSave() && Button(TEXT("Load Game"), BX, Next(), BW, BH)) { if (GM->LoadGame()) GM->CloseMenu(); }
		if (GM->IsServer()) { if (Button(TEXT("Play Again"), BX, Next(), BW, BH)) { if (GM->GameKind == 2) GM->StartTeam(1); else GM->RestartLevel(); GM->CloseMenu(); } }
		else CentredText(TEXT("Waiting for the host to start the next round"), Y, FLinearColor(.75f, .75f, .75f), Med, .9f * Sc);
		if (Button(GM->IsNetGame() ? TEXT("Leave Game") : TEXT("Main Menu"), BX, Next(), BW, BH)) { if (GM->IsNetGame()) GM->LeaveGame(); else { GM->LoadLevel(0, true); GM->OpenMenu(EQ3Menu::Main); } }
		break;
	}
	default: break;
	}
}

void AQ3Hud::DrawAutomap(AQ3GameMode* GM, AQ3Player* P)
{
	if (GM->MapMode == 0 || GM->Lvl.Size == 0) return;
	const FQ3Level& L = GM->Lvl; const int32 S = L.Size; const float W = Canvas->SizeX, H = Canvas->SizeY, Z = Sc;
	const int32 F = (L.bStairs && P->GetActorLocation().Z > Q3::UpZ * .5f) ? 1 : 0;
	if (GM->Seen[F].Num() != S * S) return;
	const float PX = P->GetActorLocation().X / Q3::Cell, PY = P->GetActorLocation().Y / Q3::Cell;
	float Bx, By, Size, MapCell, VX, VY;                      // the box; the cell size; the world cell at the box's bottom-left
	if (GM->MapMode == 1) { Size = 210.f * Z; Bx = W - Size - 20.f * Z; By = 60.f * Z; const float View = 21.f; MapCell = Size / View; VX = PX - View / 2.f; VY = PY - View / 2.f; }
	else { Size = FMath::Min(H, W) * .8f; Bx = (W - Size) * .5f; By = (H - Size) * .5f; MapCell = Size / S; VX = 0.f; VY = 0.f; }
	DrawRect(FLinearColor(0, 0, 0, GM->MapMode == 2 ? .72f : .55f), Bx, By, Size, Size);
	// screen x grows with the grid y (to the right), screen y grows upward with the grid x (the way you face at the start)
	auto ToScreen = [&](float GX, float GY) { return FVector2D(Bx + (GY - VY) * MapCell, By + Size - (GX - VX) * MapCell); };
	const int32 X0 = FMath::Max(0, FMath::FloorToInt(VX)), X1 = FMath::Min(S - 1, FMath::CeilToInt(VX + Size / MapCell)), Y0 = FMath::Max(0, FMath::FloorToInt(VY)), Y1 = FMath::Min(S - 1, FMath::CeilToInt(VY + Size / MapCell));
	for (int32 X = X0; X <= X1; X++) for (int32 Y = Y0; Y <= Y1; Y++)
	{
		if (!GM->Seen[F][Y * S + X]) continue;
		const TCHAR C = F == 0 ? L.At(X, Y) : L.UAt(X, Y);
		FLinearColor Col = C == TEXT('#') ? FLinearColor(.6f, .43f, .27f) : C == TEXT('=') ? FLinearColor(1.f, .67f, .16f) : C == TEXT('w') ? FLinearColor::Black : FLinearColor(.2f, .18f, .17f, .92f);
		if (C == TEXT('#'))
		{
			bool bEdge = false; for (int32 k = 0; k < 4 && !bEdge; k++) { const int32 NX = X + (k == 0 ? 1 : k == 1 ? -1 : 0), NY = Y + (k == 2 ? 1 : k == 3 ? -1 : 0); if ((F == 0 ? L.At(NX, NY) : L.UAt(NX, NY)) != TEXT('#')) bEdge = true; }
			if (!bEdge) continue;
		}
		const FVector2D S0 = ToScreen(X + 1.f, Y);
		float RX = S0.X, RY = S0.Y, RW = MapCell + .5f, RH = MapCell + .5f;
		if (RX < Bx) { RW -= Bx - RX; RX = Bx; } if (RY < By) { RH -= By - RY; RY = By; }
		if (RX + RW > Bx + Size) RW = Bx + Size - RX; if (RY + RH > By + Size) RH = By + Size - RY;
		if (RW > 0.f && RH > 0.f) DrawRect(Col, RX, RY, RW, RH);
	}
	auto Inside = [&](const FVector2D& Q) { return Q.X >= Bx && Q.X <= Bx + Size && Q.Y >= By && Q.Y <= By + Size; };
	for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It)                         // living enemies on this floor: red dots
	{
		if (It->bDead) continue;
		const FVector Lo = It->GetActorLocation(); if ((L.bStairs && Lo.Z > Q3::UpZ * .5f ? 1 : 0) != F) continue;
		const FVector2D Q = ToScreen(Lo.X / Q3::Cell, Lo.Y / Q3::Cell); if (!Inside(Q)) continue;
		const float D = (It->bBoss ? 14.f : 8.f) * Z; DrawRect(FLinearColor(1.f, .08f, .05f), Q.X - D / 2, Q.Y - D / 2, D, D);
	}
	for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It)                              // bots: team coloured dots (cloaked enemies stay hidden)
	{
		if (It->bDead || (It->bCloak && It->Team != P->Team)) continue;
		const FVector2D Q = ToScreen(It->GetActorLocation().X / Q3::Cell, It->GetActorLocation().Y / Q3::Cell); if (!Inside(Q)) continue;
		const float D = 9.f * Z; DrawRect(FLinearColor::White, Q.X - D / 2 - 1.f, Q.Y - D / 2 - 1.f, D + 2.f, D + 2.f); DrawRect(Q3Team::Color(It->Team), Q.X - D / 2 + 1.f, Q.Y - D / 2 + 1.f, D - 2.f, D - 2.f);
	}
	{ // you: an arrow pointing the way you face
		const FVector2D Q = ToScreen(PX, PY); const float Yaw = FMath::DegreesToRadians(P->GetControlRotation().Yaw); const float A = FMath::Max(14.f * Z, MapCell * 1.3f);
		const FVector2D Dir(FMath::Sin(Yaw), -FMath::Cos(Yaw)), Side(-Dir.Y, Dir.X);
		const FVector2D Tip = Q + Dir * A * .6f, Tail = Q - Dir * A * .4f;
		const FLinearColor G(.4f, 1.f, .5f);
		DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, G, 3.f * Z); DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * A * .4f + Side.X * A * .3f, Tip.Y - Dir.Y * A * .4f + Side.Y * A * .3f, G, 3.f * Z); DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * A * .4f - Side.X * A * .3f, Tip.Y - Dir.Y * A * .4f - Side.Y * A * .3f, G, 3.f * Z);
	}
	const FLinearColor Edge(1, 1, 1, .5f); DrawRect(Edge, Bx, By, Size, 2.f); DrawRect(Edge, Bx, By + Size - 2.f, Size, 2.f); DrawRect(Edge, Bx, By, 2.f, Size); DrawRect(Edge, Bx + Size - 2.f, By, 2.f, Size);
	DrawText(FString(L.bStairs ? (F == 1 ? TEXT("UPPER FLOOR") : TEXT("GROUND FLOOR")) : TEXT("LEVEL MAP")) + (GM->MapMode == 2 ? TEXT("   [M] close") : TEXT("")), FLinearColor(1.f, .85f, .5f), Bx + 8.f * Z, By + 4.f * Z, Med, .8f * Z);
}

void AQ3Hud::DrawHUD()
{
	Super::DrawHUD();
	APlayerController* PC = GetOwningPlayerController();
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (!GM || !Canvas || !PC) return;
	Big = GEngine->GetLargeFont(); Med = GEngine->GetMediumFont();
	const float W = Canvas->SizeX, H = Canvas->SizeY; const float S = FMath::Max(1.f, H / 720.f); Sc = S;

	if (GM->Menu != EQ3Menu::None)
	{
		PC->GetMousePosition(MX, MY);
		{ // controller: the left stick moves the pointer, A clicks
			FVector2D St(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), -PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
			if (St.Size() > .25f) { PadX = FMath::Clamp(MX + (float)St.X * 900.f * GetWorld()->GetDeltaSeconds() * 1.f, 0.f, W); PadY = FMath::Clamp(MY + (float)St.Y * 900.f * GetWorld()->GetDeltaSeconds() * 1.f, 0.f, H); PC->SetMouseLocation((int32)PadX, (int32)PadY); MX = PadX; MY = PadY; }
		}
		bClick = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom); bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		DrawMenu(GM, PC);
		return;
	}
	AQ3Player* P = Cast<AQ3Player>(GetOwningPawn());
	if (!P) return;
	const FLinearColor White(1, 1, 1), Red(1, .25f, .2f), Gold(1.f, .85f, .3f), Cyan(.4f, .9f, 1.f);

	Vignette(W, H, P->Health < 30.f ? 1.4f + .8f * FMath::Abs(FMath::Sin((float)FPlatformTime::Seconds() * 4.f)) : 1.f);
	if (P->DamageT > 0.f) DrawRect(FLinearColor(.8f, 0, 0, FMath::Min(.5f, P->DamageT)), 0, 0, W, H);
	{                                                                                                     // crosshair: outlined arms with a gap and a centre dot
		const float Gp = 6.f * S, Ln = 11.f * S, Th = 2.f * S, Cx = W * .5f, Cy = H * .5f; const FLinearColor Ol(0, 0, 0, .85f);
		auto Arm = [&](float X, float Y, float Wd, float Ht) { DrawRect(Ol, X - 1.f, Y - 1.f, Wd + 2.f, Ht + 2.f); DrawRect(FLinearColor(1, 1, 1, .95f), X, Y, Wd, Ht); };
		Arm(Cx - Gp - Ln, Cy - Th * .5f, Ln, Th); Arm(Cx + Gp, Cy - Th * .5f, Ln, Th); Arm(Cx - Th * .5f, Cy - Gp - Ln, Th, Ln); Arm(Cx - Th * .5f, Cy + Gp, Th, Ln);
		DrawRect(FLinearColor(1, .3f, .2f, .9f), Cx - 1.f * S, Cy - 1.f * S, 2.f * S, 2.f * S);
	}

	const FQ3Weapon& Wp = Q3Weapons::Get(P->Cur);
	{                                                                                                     // bottom left: health and armour
		const float PX = 18.f * S, PY = H - 112.f * S, PW = 330.f * S, PH = 96.f * S;
		Panel(PX, PY, PW, PH);
		const float Hp = P->Health / FMath::Max(1.f, P->MaxHealth); const FLinearColor HC = Hp > .6f ? FLinearColor(.25f, .8f, .25f) : Hp > .3f ? FLinearColor(.95f, .75f, .15f) : FLinearColor(.9f, .15f, .1f);
		DrawRect(FLinearColor(.9f, .2f, .15f), PX + 16.f * S, PY + 22.f * S, 22.f * S, 8.f * S); DrawRect(FLinearColor(.9f, .2f, .15f), PX + 23.f * S, PY + 15.f * S, 8.f * S, 22.f * S);          // red cross
		Shadow(FString::Printf(TEXT("%d"), FMath::CeilToInt(P->Health)), P->Health < 30.f ? Red : White, PX + 52.f * S, PY + 2.f * S, Big, 1.6f * S);
		StatBar(PX + 16.f * S, PY + 50.f * S, PW - 32.f * S, 12.f * S, Hp, HC);
		const FQ3Armor& Ar = Q3Armors::Get(FMath::Max(0, P->ArmorTier));
		if (P->Armor > 0.f) { StatBar(PX + 16.f * S, PY + 72.f * S, PW - 32.f * S, 8.f * S, P->Armor / 150.f, Ar.Color + FLinearColor(.15f, .15f, .15f)); Shadow(FString::Printf(TEXT("%s %d"), Ar.Name, FMath::CeilToInt(P->Armor)), Ar.Color + FLinearColor(.25f, .25f, .25f), PX + 150.f * S, PY + 12.f * S, Med, .85f * S); }
		else StatBar(PX + 16.f * S, PY + 72.f * S, PW - 32.f * S, 8.f * S, 0.f, FLinearColor(.4f, .5f, .6f));
	}
	{                                                                                                     // bottom right: weapon, ammo and the ten slots
		const float PW = 372.f * S, PH = 96.f * S, PX = W - PW - 18.f * S, PY = H - 112.f * S;
		Panel(PX, PY, PW, PH);
		const bool bLow = P->Cur != 7 && P->Ammo[P->Cur] <= 5;
		Shadow(Wp.Name, Wp.Color + FLinearColor(.15f, .15f, .15f), PX + 18.f * S, PY + 8.f * S, Med, .95f * S);
		Shadow(P->Cur == 7 ? FString(TEXT("--")) : FString::FromInt(P->Ammo[P->Cur]), bLow ? Red : White, PX + PW - 150.f * S, PY + 2.f * S, Big, 1.5f * S);
		for (int32 i = 0; i < 10; i++)
		{
			const float CX = PX + 18.f * S + i * 34.f * S, CY = PY + 60.f * S, CW = 28.f * S, CH = 24.f * S; const bool bCur = i == P->Cur;
			Gradient(CX, CY, CW, CH, bCur ? FLinearColor(.95f, .65f, .15f, .95f) : FLinearColor(.2f, .2f, .22f, P->bHas[i] ? .9f : .35f), bCur ? FLinearColor(.5f, .3f, .05f, .95f) : FLinearColor(.05f, .05f, .06f, P->bHas[i] ? .9f : .35f));
			DrawRect(FLinearColor(1, 1, 1, bCur ? .5f : .15f), CX, CY, CW, 1.f);
			DrawRect(P->bHas[i] ? FLinearColor(.95f, .75f, .25f, bCur ? 1.f : .45f) : FLinearColor(.3f, .3f, .3f, .3f), CX, CY + CH - 2.f, CW, 2.f);
			float TW = 0, TH = 0; const FString Nm = FString::FromInt((i + 1) % 10); GetTextSize(Nm, TW, TH, Med, .85f * S);
			DrawText(Nm, !P->bHas[i] ? FLinearColor(.3f, .3f, .3f) : (bCur ? FLinearColor(0.05f, .03f, 0) : White), CX + (CW - TW) * .5f, CY + (CH - TH) * .5f, Med, .85f * S);
		}
	}

	DrawAutomap(GM, P);
	if (GM->bTeam)
	{
		const float Cx = W * .5f;
		auto Side = [&](const FString& T, const FLinearColor& C, float X, float Y, UFont* F, float Sz, bool bRight) { float TW = 0, TH = 0; GetTextSize(T, TW, TH, F, Sz); DrawText(T, C, bRight ? X - TW : X, Y, F, Sz); };
		Side(FString::Printf(TEXT("RED %d"), GM->TeamScore[0]), Q3Team::Color(0), Cx - 30.f * S, 6.f * S, Big, 1.3f * S, true);
		CentredText(TEXT(":"), 6.f * S, White, Big, 1.3f * S);
		Side(FString::Printf(TEXT("%d BLUE"), GM->TeamScore[1]), Q3Team::Color(1), Cx + 30.f * S, 6.f * S, Big, 1.3f * S, false);
		const int32 Sec = FMath::Max(0, FMath::CeilToInt(GM->MatchLeft));
		CentredText(FString::Printf(TEXT("first to %d     %d:%02d"), GM->CapLimit, Sec / 60, Sec % 60), 52.f * S, White, Med, .85f * S);
		for (int32 F = 0; F < 2; F++)
		{
			const FString St = GM->FlagState[F] == 0 ? FString(TEXT("at base")) : GM->FlagState[F] == 1 ? FString(TEXT("TAKEN")) : FString(TEXT("DROPPED"));
			Side(FString::Printf(TEXT("%s flag: %s"), Q3Team::Name(F), *St), Q3Team::Color(F) + FLinearColor(.15f, .15f, .15f), Cx - 215.f * S + F * 230.f * S, 78.f * S, Med, .8f * S, false);
		}
		if (FPlatformTime::Seconds() < GM->EventUntil) CentredText(GM->EventText, 108.f * S, FLinearColor(1.f, 1.f, .2f), Big, S);
		if (P->bHasFlag) CentredText(TEXT("YOU HAVE THE ENEMY FLAG - run it back to your base!"), H * .66f, Q3Team::Color(1 - P->Team), Big, S);
		if (P->Cls == 8) DrawText(FString::Printf(TEXT("%s  %ds"), P->bCloak ? TEXT("CLOAKED") : TEXT("Cloak (left Ctrl)"), FMath::CeilToInt(P->CloakE)), P->bCloak ? Cyan : White, 24.f * S, H - 150.f * S, Med, S);
		Shadow(FString::Printf(TEXT("Class: %s   [C] change class   K %d  D %d"), Q3Team::Class(P->Cls).Name, P->Kills, P->Deaths), White, 24.f * S, H - 128.f * S, Med, .8f * S);
	}
	else if (GM->GameKind == 1)
	{
		Shadow(FString::Printf(TEXT("DEATHMATCH  -  first to %d frags"), GM->FragLimit), Gold, 24.f * S, 18.f * S, Big, S);
		Shadow(FString::Printf(TEXT("Your frags: %d   deaths: %d"), P->Kills, P->Deaths), White, 24.f * S, 56.f * S, Med, S);
		if (FPlatformTime::Seconds() < GM->EventUntil) CentredText(GM->EventText, 108.f * S, FLinearColor(1.f, 1.f, .2f), Big, S);
	}
	else
	{
	const bool bUpstairs = GM->Lvl.bStairs && P->GetActorLocation().Z > Q3::UpZ * .5f;
	Shadow(FString::Printf(TEXT("Level %d  -  %s%s"), GM->LevelIndex + 1, Q3Levels::Names[GM->LevelIndex], GM->Lvl.bStairs ? (bUpstairs ? TEXT("   (upper floor)") : TEXT("   (ground floor)")) : TEXT("")), Gold, 24.f * S, 18.f * S, Big, S);
	Shadow(FString::Printf(TEXT("Enemies left: %d"), GM->Alive), White, 24.f * S, 56.f * S, Med, S);
	if (GM->SecretsTotal > 0) Shadow(FString::Printf(TEXT("Secrets: %d / %d"), GM->SecretsFound, GM->SecretsTotal), GM->SecretsFound >= GM->SecretsTotal ? Gold : White, 24.f * S, 86.f * S, Med, .85f * S);
	if (P->bHasKey) Shadow(TEXT("GOLD KEY"), Gold, 24.f * S, 112.f * S, Med, .85f * S);
	}

	// boss health bar
	{
		static const TCHAR* BossNames[6] = { TEXT("THE WARDEN"), TEXT("THE IRON COLOSSUS"), TEXT("THE OVERLORD"), TEXT("THE GARGOYLE KING"), TEXT("THE DOOM WYRM"), TEXT("THE DREAD EMPEROR") };
		AQ3Enemy* Boss = nullptr; float Bd = 5500.f;
		for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It) if (It->bBoss && !It->bDead) { const float Dd = FVector::Dist(It->GetActorLocation(), P->GetActorLocation()); if (Dd < Bd) { Bd = Dd; Boss = *It; } }
		if (Boss)
		{
			const float BW = FMath::Min(W * .5f, 640.f * S), BH = 20.f * S, BX = (W - BW) * .5f, BY = 96.f * S;
			CentredText(BossNames[FMath::Clamp(GM->LevelIndex / 4, 0, 5)], BY - 34.f * S, Red, Med, S);
			DrawRect(FLinearColor(0, 0, 0, .75f), BX - 3.f, BY - 3.f, BW + 6.f, BH + 6.f);
			const float F = Boss->Pct() / 100.f;
			DrawRect(F > .4f ? FLinearColor(.8f, .08f, .06f) : FLinearColor(1.f, .45f, .05f), BX, BY, BW * F, BH);
		}
	}
	if (GM->IsNetGame() && GM->GameKind != 2 && FPlatformTime::Seconds() < GM->EventUntil) CentredText(GM->EventText, H * .12f + 70.f * S, FLinearColor(1.f, 1.f, .2f), Med, S);
	if (GM->IsNetGame() && GetOwningPlayerController() && GetOwningPlayerController()->IsInputKeyDown(EKeys::Tab))        // hold Tab: who is in the game
	{
		float Ty = H * .25f; DrawRect(FLinearColor(0, 0, 0, .6f), W * .5f - 260.f * S, Ty - 10.f * S, 520.f * S, 40.f * S * (1 + 8));
		DrawText(TEXT("PLAYER                     KILLS   DEATHS"), Gold, W * .5f - 240.f * S, Ty, Med, S); Ty += 34.f * S;
		for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
		{
			const FString Nm = FString::Printf(TEXT("%s%s"), It->GetPlayerState() ? *FString::Printf(TEXT("Player %d"), It->GetPlayerState()->GetPlayerId()) : TEXT("Player"), It->IsLocallyControlled() ? TEXT(" (you)") : TEXT(""));
			DrawText(FString::Printf(TEXT("%-26s %4d   %5d"), *Nm, It->Kills, It->Deaths), GM->bTeam ? Q3Team::Color(It->Team) : White, W * .5f - 240.f * S, Ty, Med, .9f * S); Ty += 30.f * S;
		}
	}
	if (FPlatformTime::Seconds() < GM->SaveMsgUntil) CentredText(GM->SaveMsg, H * .2f, FLinearColor(.6f, 1.f, .6f), Big, S);
	if (P->bDead) CentredText(P->RespawnIn > 0.f ? FString::Printf(TEXT("YOU DIED  -  respawning in %d"), FMath::Max(1, FMath::CeilToInt(P->RespawnIn))) : FString(TEXT("YOU DIED  -  press R")), H * .4f, Red, Big, 1.5f * S);
	else if (GM->bCleared() && GM->LevelIndex == Q3Levels::Count - 1 && GM->Difficulty >= 3)
	{
		// the whole game beaten on the hardest setting: fireworks, and the honours due
		const double Now = FPlatformTime::Seconds();
		DrawRect(FLinearColor(0.f, 0.f, .03f, .7f), 0.f, 0.f, W, H);
		static int32 LastBang[9] = { -1, -1, -1, -1, -1, -1, -1, -1, -1 };
		for (int32 R = 0; R < 9; R++)                                                  // nine rockets, each going up again and again
		{
			const double Period = 2.6 + .23 * R, T = Now + R * .71; const int32 Shot = (int32)(T / Period); const float A = (float)(T - Shot * Period);
			FRandomStream Rs((Shot % 100000) * 31 + R * 7919);
			const float Bx = W * Rs.FRandRange(.08f, .92f), By = H * Rs.FRandRange(.1f, .55f);
			const FLinearColor C = FLinearColor::MakeFromHSV8((uint8)Rs.RandRange(0, 255), 210, 255);
			if (A < .7f)                                                                // the climb, with a short tail
			{
				for (int32 i = 0; i < 6; i++) { const float Kt = FMath::Max(0.f, A / .7f - i * .03f), E = 1.f - (1.f - Kt) * (1.f - Kt); DrawRect(FLinearColor(1.f, .85f, .5f, 1.f - i / 6.f), Bx, H + (By - H) * E, 4.f * S, 4.f * S); }
				continue;
			}
			if (LastBang[R] != Shot) { LastBang[R] = Shot; Q3Sfx::Play2D(GetWorld(), Q3Sfx::Explosion, .25f); }
			const float Bt = A - .7f, Life = 1.6f; if (Bt > Life) continue;
			const float Fade = 1.f - Bt / Life, Reach = (170.f + Rs.FRandRange(0.f, 110.f)) * S * (1.f - FMath::Exp(-3.f * Bt));
			for (int32 i = 0; i < 70; i++)
			{
				const float Ang = i * 2.39996f, Far = Reach * (i % 3 == 0 ? .55f : 1.f) * Rs.FRandRange(.85f, 1.1f);
				for (int32 Tail = 0; Tail < 3; Tail++)
				{
					const float F = Far * (1.f - Tail * .07f), Sz = (5.f - Tail) * S;
					DrawRect(FLinearColor(C.R, C.G, C.B, Fade * (1.f - Tail * .3f)), Bx + FMath::Cos(Ang) * F, By + FMath::Sin(Ang) * F + 70.f * S * Bt * Bt, Sz, Sz);
				}
			}
		}
		const FLinearColor Shine = FMath::Lerp(Gold, FLinearColor::White, .5f + .5f * (float)FMath::Sin(FMath::Fmod(Now * 4.0, 2.0 * PI)));
		CentredText(TEXT("CHAMPION OF QUAKER 3D"), H * .2f, Shine, Big, 1.8f * S);
		CentredText(FString::Printf(TEXT("You conquered all %d levels on REALLY HARD"), Q3Levels::Count), H * .2f + 90.f * S, White, Big, S);
		const TCHAR* Honours[4] = { TEXT("Slayer of the Final Boss"), TEXT("Master of the Dungeons"), TEXT("Unbroken on the hardest setting"), TEXT("A Legend of Quaker 3D") };
		for (int32 i = 0; i < 4; i++) CentredText(FString::Printf(TEXT("*  %s  *"), Honours[i]), H * .2f + (160.f + 38.f * i) * S, Gold, Med, S);
		const int32 Secs = FMath::RoundToInt(GM->LevelClock);
		CentredText(FString::Printf(TEXT("Final level:  %d monsters,  secrets %d / %d,  time %d:%02d"), GM->TotalEnemies, GM->SecretsFound, GM->SecretsTotal, Secs / 60, Secs % 60), H * .2f + 326.f * S, FLinearColor(.85f, .85f, .85f), Med, S);
		CentredText(TEXT("press N to play again from level 1"), H * .2f + 372.f * S, White, Med, S);
	}
	else if (GM->bCleared())
	{
		CentredText(TEXT("LEVEL CLEAR"), H * .26f, Gold, Big, 1.3f * S);
		const int32 Secs = FMath::RoundToInt(GM->LevelClock), Par = 90 + 12 * GM->TotalEnemies;
		const bool bAllSecrets = GM->SecretsFound >= GM->SecretsTotal;
		const TCHAR* Rank = Secs <= Par ? (bAllSecrets ? TEXT("S") : TEXT("A")) : Secs <= Par * 3 / 2 ? TEXT("B") : TEXT("C");
		const FLinearColor Dim(.85f, .85f, .85f);
		CentredText(FString::Printf(TEXT("Monsters   %d / %d"), GM->TotalEnemies, GM->TotalEnemies), H * .26f + 62.f * S, Dim, Med, S);
		CentredText(FString::Printf(TEXT("Secrets    %d / %d"), GM->SecretsFound, GM->SecretsTotal), H * .26f + 94.f * S, bAllSecrets && GM->SecretsTotal > 0 ? Gold : Dim, Med, S);
		CentredText(FString::Printf(TEXT("Time   %d:%02d     (par %d:%02d)"), Secs / 60, Secs % 60, Par / 60, Par % 60), H * .26f + 126.f * S, Dim, Med, S);
		CentredText(FString::Printf(TEXT("Rank  %s"), Rank), H * .26f + 168.f * S, Gold, Big, 1.2f * S);
		const bool bLast = GM->LevelIndex == Q3Levels::Count - 1;
		CentredText(!bLast ? FString(TEXT("press N for the next level")) : FString::Printf(TEXT("ALL LEVELS CLEARED!  press N to start again on %s"), Q3Levels::DifficultyName(GM->Difficulty + 1)), H * .26f + 224.f * S, bLast ? Gold : White, Med, S);
	}
}
