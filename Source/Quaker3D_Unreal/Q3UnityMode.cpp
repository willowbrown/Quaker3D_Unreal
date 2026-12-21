#include "Q3GameMode.h"
#include "Q3UnityLink.h"
#include "Q3Player.h"
#include "Q3Team.h"
#include "Q3Pickup.h"
#include "Q3Enemy.h"
#include "Q3Level.h"
#include "Q3Rocket.h"
#include "Q3NetRandom.h"
#include "Q3Look.h"
#include "Q3Common.h"
#include "Q3Fx.h"
#include "Q3Shot.h"
#include "Q3Sfx.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Joining a game hosted by the Unity version. The Unity host runs every rule (health, ammo, damage, flags, bots); this machine builds the same Open Field,
// moves and aims its own soldier, asks the host to fire, and draws what the host's snapshots say. The two games' worlds are the same grid with the axes
// swapped: Unity (x right, y up, z forward, metres) is Unreal (X, Z, Y, centimetres).
namespace
{
	constexpr int32 UnityOpenField = 24, UnityTeamMode = 2;
	FVector UCentre(const FVector& U) { return FVector(U.X * 100.f, U.Z * 100.f, (U.Y - 1.f) * 100.f + 88.f); }     // a player's position is the middle of a 2 m capsule
	FVector UGround(const FVector& U) { return FVector(U.X * 100.f, U.Z * 100.f, U.Y * 100.f); }
	float YawToUe(float UnityYaw) { return 90.f - UnityYaw; }
}

void AQ3GameMode::JoinUnity(const FString& Address)
{
	if (!ULink.IsValid()) ULink = MakeShared<FQ3UnityLink>();
	if (!ULink->Open(Address, TEXT("Unreal player"), FQ3Look::Mine().ToStr())) { UnityStatus = ULink->Status; return; }
	UnityStatus = ULink->Status;
}

void AQ3GameMode::StartUnityClient()
{
	bUnity = true; SaveSettings();
	Difficulty = ULink->Difficulty;
	if (ULink->Mode == 2)
	{
		LoadOutdoor();                                                                              // the same field the Unity host built (its crates come from .NET's random numbers, see Q3NetRandom.h)
		UnityFieldPickups();                                                                        // the host owns the pickups: rebuild them as puppets in its order
		ULoadedLevel = 24;
	}
	else UnityLoadDungeon(ULink->Level);
	ULocalSeq = 255; bUDead = false; ULastEvent.Empty();
	if (AQ3Player* P = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0))) { P->ResetForNewGame(); P->Kills = 0; P->Deaths = 0; }
	UGameplayStatics::SetGamePaused(this, false);                                                  // the menu paused the game; a network game never pauses
	CloseMenu(); UnityStatus.Empty();
	UE_LOG(LogTemp, Display, TEXT("Q3 UNITY joined as id %d (mode %d level %d)"), ULink->LocalId, ULink->Mode, ULink->Level);
}

void AQ3GameMode::StopUnity()
{
	if (ULink.IsValid()) ULink->Close(true);
	for (auto& E : Puppets) if (E.Value.IsValid()) E.Value->Destroy();
	Puppets.Reset(); PuppetKey.Reset(); bUnity = false;
	LeaveGame();                                                                                    // back to the main menu
}

void AQ3GameMode::UnityFire(AQ3Player* P, int32 Weapon)
{
	if (!ULink.IsValid() || !P) return;
	const FVector D = P->AimFwd();
	ULink->SendFire(FVector(D.X, D.Z, D.Y), Weapon);
}

void AQ3GameMode::UnityTick(float Dt)
{
	FQ3UnityLink& L = *ULink; L.Pump();
	if (bUFallback && !bUnity && L.State == FQ3UnityLink::EState::Connecting && FPlatformTime::Seconds() > UFallbackAt) { bUFallback = false; L.Close(true); UnityStatus.Empty(); JoinGame(UFallbackAddr); return; }
	if (L.State != FQ3UnityLink::EState::Connecting) bUFallback = false;
	if (!bUnity)
	{
		if (L.State == FQ3UnityLink::EState::Connecting || L.State == FQ3UnityLink::EState::Failed) UnityStatus = L.Status;
		if (L.State == FQ3UnityLink::EState::Joined)
		{
			if (L.Mode < 0 || L.Mode > 2 || (L.Mode == UnityTeamMode) != (L.Level == UnityOpenField))
			{
				UnityStatus = FString::Printf(TEXT("Unknown game type (mode %d, level %d)."), L.Mode, L.Level);
				L.Close(true); L.State = FQ3UnityLink::EState::Failed; return;
			}
			StartUnityClient();
		}
		return;
	}
	if (L.State != FQ3UnityLink::EState::Joined) { UE_LOG(LogTemp, Display, TEXT("Q3 UNITY left: %s"), *L.Status); StopUnity(); return; }
	if (L.bNewSnap) { L.bNewSnap = false; UnityApply(); }
	// what to draw: the shots everybody fired
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FUShot& S : L.Shots)
	{
		const FQ3Weapon& W = Q3Weapons::Get(S.Weapon); const FVector A = UGround(S.From), B = UGround(S.To);
		if (W.Kind == 1 && FVector::DistSquared(A, B) > 200.f * 200.f)                                   // the host fires rockets as instant shots: draw the missile flying there, with its smoke trail
		{
			FActorSpawnParameters RP; RP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Dir = (B - A).GetSafeNormal();
			if (AQ3Rocket* Rk = GetWorld()->SpawnActor<AQ3Rocket>(A + Dir * 60.f, Dir.Rotation(), RP)) { Rk->Weapon = S.Weapon; Rk->Vel = Dir * 4500.f; Rk->bVisual = true; Rk->VisEnd = B; }
		}
		else Q3Fx::LocalTracer(GetWorld(), A, B, W.Color, W.Kind == 2, S.Weapon);
		if (S.bHit) Q3Fx::LocalBlood(GetWorld(), B, (A - B).GetSafeNormal(), 5, 260.f);
		if (S.Who != L.LocalId) { Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::ForWeapon(S.Weapon), A, .8f); if (TWeakObjectPtr<AQ3Bot>* E = Puppets.Find(S.Who)) if (E->IsValid()) (*E)->AimUntil = (float)Now + 2.5f; }
	}
	L.Shots.Reset();
	// where this machine's soldier is
	if (AQ3Player* LP = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FRotator R = LP->GetController() ? LP->GetController()->GetControlRotation() : LP->GetActorRotation();
		const FVector C = LP->GetActorLocation();
		const FVector UPos(C.X / 100.f, LP->FeetZ() / 100.f + 1.f, C.Y / 100.f);
		L.SendInput(UPos, FRotator::NormalizeAxis(90.f - R.Yaw), -FRotator::NormalizeAxis(R.Pitch), LP->Cls == 8 && LP->bCloakKey, LP->Stance);
	}
}

void AQ3GameMode::UnityApply()
{
	FQ3UnityLink& L = *ULink; const FUSnap& S = L.Snap;
	if (GameKind != 2 && S.Level != ULoadedLevel) UnityLoadDungeon(S.Level);                      // the host moved on to the next level
	if (GameKind == 2)
	{
		TeamScore[0] = S.Score[0]; TeamScore[1] = S.Score[1]; CapLimit = FMath::Max(1, S.CapLimit); MatchLeft = S.MatchLeft < 0.f ? 0.f : S.MatchLeft;
		bMatchOver = S.Phase == 1; Winner = S.Winner;
		OverText = bMatchOver ? (S.Winner == 0 ? TEXT("RED WINS") : S.Winner == 1 ? TEXT("BLUE WINS") : TEXT("MATCH OVER")) : FString();
	}
	else
	{
		bMatchOver = S.Phase == 1; Winner = S.Winner; OverText.Empty();
		if (bMatchOver) { if (GameKind == 0) OverText = TEXT("LEVEL CLEARED"); else for (const FUPlayer& W : S.Players) if (W.Id == S.Winner) OverText = W.Name + TEXT(" WINS"); }
	}
	if (S.Event.IsEmpty()) ULastEvent.Empty(); else if (S.Event != ULastEvent) { ULastEvent = S.Event; Announce(S.Event); }

	AQ3Player* LP = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0));
	TSet<int32> InSnap;
	for (const FUPlayer& P : S.Players)
	{
		InSnap.Add(P.Id);
		if (P.Id == L.LocalId)
		{
			if (!LP) continue;
			const FQ3Class& Cl = Q3Team::Class(P.Cls);
			if (GameKind == 2) { LP->Team = P.Team; LP->Cls = P.Cls; LP->NextCls = P.Cls; LP->MaxHealth = (float)Cl.Hp; LP->ClassSpeed = Cl.Speed; LP->bHasFlag = P.bFlag; LP->bCloak = P.bUnseen && P.Cls == 8; }
			else { LP->MaxHealth = 100.f; LP->Cls = 0; }                                             // no classes in the dungeon modes
			LP->Health = (float)P.Hp; LP->Armor = (float)P.Armor; LP->ArmorTier = P.ArmorTier; LP->Kills = P.Kills; LP->Deaths = P.Deaths; LP->RespawnIn = (float)P.RespawnIn;
			for (int32 i = 0; i < 10; i++) { LP->bHas[i] = ((P.Owned >> i) & 1) ? 1 : 0; LP->Ammo[i] = P.Ammo[i]; }
			if (!LP->bHas[LP->Cur]) { if (GameKind == 2 && Cl.Guns.Num() > 0) LP->Select(Cl.Guns.Last()); else for (int32 i = 9; i >= 0; i--) if (LP->bHas[i]) { LP->Select(i); break; } }
			if (P.Seq != ULocalSeq)                                                                  // the host (re)spawned us: go where it says
			{
				const bool bFirst = ULocalSeq == 255; ULocalSeq = P.Seq; UE_LOG(LogTemp, Display, TEXT("Q3 UNITY spawn seq=%d unitypos=%s alive=%d"), (int32)P.Seq, *P.Pos.ToString(), (int32)P.bAlive);
				if (LP->Stance != 0) LP->SetStance(0);
				LP->SetActorLocation(UCentre(P.Pos), false, nullptr, ETeleportType::TeleportPhysics);      // forced: a teleport that finds something in the way would leave us behind LP->GetCharacterMovement()->StopMovementImmediately();
				{ const FRotator Cr = LP->GetController() ? LP->GetController()->GetControlRotation() : LP->GetActorRotation(); LP->ClientRespawned(bFirst ? FRotator(0.f, YawToUe(P.Yaw), 0.f) : Cr); }      // the same reset a normal respawn does
				if (!bFirst && P.bAlive) { if (GameKind == 2 && Cl.Guns.Num() > 0) LP->Select(Cl.Guns.Last()); else for (int32 i = 9; i >= 0; i--) if (LP->bHas[i]) { LP->Select(i); break; } }
				if (bFirst) if (AController* C = LP->GetController()) C->SetControlRotation(FRotator(0.f, YawToUe(P.Yaw), 0.f));
			}
			if (!P.bAlive && !LP->bDead) { LP->bDead = true; LP->Cam->SetRelativeLocation(FVector(0.f, 0.f, -55.f)); }
			else if (P.bAlive && LP->bDead) { LP->bDead = false; LP->OnRep_Dead(); }
			continue;
		}
		// somebody else (a person or one of the host's bots): a soldier that does what the snapshots say
		const int32 PTeam = GameKind == 1 ? (P.Id & 1) : P.Team;                                       // PvP has no teams: alternate the uniform colours so people can be told apart
		const FString Key = FString::Printf(TEXT("%d|%d|%s"), PTeam, P.Cls, *P.Look);
		AQ3Bot* B = Puppets.Contains(P.Id) ? Puppets[P.Id].Get() : nullptr;
		if (B && PuppetKey.FindRef(P.Id) != Key) { B->Destroy(); B = nullptr; }                      // a new team, class or face: build the body again
		if (!B)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			B = GetWorld()->SpawnActor<AQ3Bot>(UCentre(P.Pos), FRotator(0.f, YawToUe(P.Yaw), 0.f), SP);
			if (!B) continue;
			B->SetupPuppet(PTeam, P.Cls, P.Look); Puppets.Add(P.Id, B); PuppetKey.Add(P.Id, Key);
		}
		B->PupTarget = UCentre(P.Pos); B->PupYaw = YawToUe(P.Yaw); B->PupPitch = -P.Pitch;
		B->bDuck = P.bAlive && P.Stance >= 1; B->bHasFlag = P.bFlag; B->bCloak = P.bUnseen && P.Cls == 8;
		if (B->bDead == P.bAlive) { B->bDead = !P.bAlive; B->OnRep_Dead(); if (P.bAlive) B->SetActorLocation(B->PupTarget); }
	}
	if (GameKind != 2)                                                                              // the monsters and pickups of a dungeon
	{
		int32 NAlive = 0;
		for (int32 i = 0; i < UEnemies.Num() && i < S.Enemies.Num(); i++)
		{
			AQ3Enemy* E = UEnemies[i].Get(); if (!E) continue;
			const FUSnap::FEnemy& Se = S.Enemies[i];
			E->PupTarget = UGround(Se.Pos) + FVector(0, 0, 0); E->PupYaw = YawToUe(Se.Yaw);
			if (Se.bAlive) NAlive++; else E->PuppetDie();
		}
		Alive = NAlive; TotalEnemies = UEnemies.Num();
		for (int32 i = 0; i < S.PickupOn.Num(); i++)
		{
			const bool bOn = S.PickupOn[i] != 0;
			if (i < ULevelPickups)
			{
				if (AQ3Pickup* Pk = UPickups.IsValidIndex(i) ? UPickups[i].Get() : nullptr) { Pk->bTaken = !bOn; Pk->OnRep_Taken(); }
			}
			else if (UPickups.IsValidIndex(i))                                                      // the host's pool of dropped boxes: show one only while it lies somewhere
			{
				const int32 Slot = i - ULevelPickups; AQ3Pickup* Pk = UPickups[i].Get();
				const int32 Cell = S.Drops.IsValidIndex(Slot) ? S.Drops[Slot] : -1;
				if (bOn && UOpen.IsValidIndex(Cell))
				{
					if (!Pk || FVector::DistSquared(Pk->GetActorLocation(), UOpen[Cell]) > 100.f * 100.f)
					{
						if (Pk) Pk->Destroy();
						FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
						Pk = GetWorld()->SpawnActor<AQ3Pickup>(UOpen[Cell], FRotator::ZeroRotator, SP);
						if (Pk) { Pk->Init(UPoolCode[Slot]); Pk->bPuppet = true; }
						UPickups[i] = Pk;
					}
				}
				else if (Pk) { Pk->Destroy(); UPickups[i] = nullptr; }
			}
		}
	}

	for (auto It = Puppets.CreateIterator(); It; ++It)                                               // somebody left
		if (!InSnap.Contains(It.Key())) { if (It.Value().IsValid()) It.Value()->Destroy(); PuppetKey.Remove(It.Key()); It.RemoveCurrent(); }

	{ static double LogAt = 0.0; const double Tn = FPlatformTime::Seconds(); if (Tn > LogAt && FParse::Param(FCommandLine::Get(), TEXT("netlog"))) { LogAt = Tn + 3.0; UE_LOG(LogTemp, Display, TEXT("Q3 UNITY snap menu=%d en=%d/%d pk=%d/%d players=%d puppets=%d score=%d:%d hp=%.0f armor=%.0f team=%d cls=%d cur=%d ammo=%d pos=%s"), (int32)Menu, S.Enemies.Num(), UEnemies.Num(), S.PickupOn.Num(), UPickups.Num(), S.Players.Num(), Puppets.Num(), S.Score[0], S.Score[1], LP ? LP->Health : -1.f, LP ? LP->Armor : -1.f, LP ? LP->Team : -1, LP ? LP->Cls : -1, LP ? LP->Cur : -1, LP ? LP->Ammo[LP->Cur] : -1, LP ? *LP->GetActorLocation().ToString() : TEXT("-")); } }
	for (int32 f = 0; f < 2; f++)                                                                    // the flags
	{
		if (!Flags[f]) continue;
		FVector T = UGround(S.FlagPos[f]);
		if (S.FlagState[f] == 1)
		{
			const int32 Cid = S.FlagCarrier[f];
			if (Cid == L.LocalId && LP) T = LP->GetActorLocation() + FVector(0, 0, 40.f);
			else if (Puppets.Contains(Cid) && Puppets[Cid].IsValid()) T = Puppets[Cid]->GetActorLocation() + FVector(0, 0, 40.f);
		}
		Flags[f]->Target = T; FlagState[f] = S.FlagState[f]; FlagPos[f] = T;
	}
}

// Co-op or PvP on a Unity host: build the very dungeon the host built (same level number, difficulty and mode give the same map), then put in
// a puppet for every monster and pickup, in the order Unity makes them, so the snapshot's lists line up with ours.
void AQ3GameMode::UnityLoadDungeon(int32 Level)
{
	for (auto& E : Puppets) if (E.Value.IsValid()) E.Value->Destroy();
	Puppets.Reset(); PuppetKey.Reset(); UEnemies.Reset(); UPickups.Reset(); UOpen.Reset(); UPoolCode.Reset();
	ClearActors();
	GameKind = ULink->Mode; bTeam = false; bMatchOver = false; Winner = -1; OverText.Empty(); LevelIndex = Level; ULoadedLevel = Level;
	TeamScore[0] = TeamScore[1] = 0; Alive = 0; TotalEnemies = 0; Kills = 0; SecretsFound = 0; SecretsTotal = 0; LevelClock = 0.f; LevelEnemies.Reset(); LevelPickups.Reset();
	BuildLocal();
	{ FNetRandom T(4242); const int32 A = T.Next(14, 30), B = T.Next(2, 38); const float C = T.NextDouble(), D = T.NextDouble(); UE_LOG(LogTemp, Display, TEXT("Q3 UNITY rngtest %d %d %.6f %.6f (expect 27 19 0.875078 0.983073)"), A, B, C, D); }
	if (FParse::Param(FCommandLine::Get(), TEXT("mapdump"))) { for (int32 y = 0; y < Lvl.Size; y++) { FString R1, R2s; for (int32 x = 0; x < Lvl.Size; x++) { R1.AppendChar(Lvl.At(x, y)); R2s.AppendChar(Lvl.UAt(x, y)); } UE_LOG(LogTemp, Display, TEXT("Q3 MAP %02d %s   %s"), y, *R1, *R2s); } }
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Floor = 0; Floor < (Lvl.bStairs ? 2 : 1); Floor++)
		for (int32 Y = 0; Y < Lvl.Size; Y++)
			for (int32 X = 0; X < Lvl.Size; X++)
			{
				const TCHAR C = Floor == 0 ? Lvl.At(X, Y) : Lvl.UAt(X, Y);
				const float Z0 = Floor == 0 ? 0.f : Q3::UpZ;
				if (C == TEXT('E') || C == TEXT('B'))
				{
					if (GameKind != 0) continue;
					const FVector At = Q3::CellCentre(X, Y, Z0 + 110.f);
					if (AQ3Enemy* E = GetWorld()->SpawnActor<AQ3Enemy>(At, FRotator::ZeroRotator, SP))
					{
						const int32 Mix = (UEnemies.Num() + Level) % (Level >= 1 ? 4 : 3);             // the same species rule as the Unity game
						E->Setup(Level, Difficulty, C == TEXT('B') ? EQ3Type::Boss : Mix == 3 ? EQ3Type::Undead : (EQ3Type)Mix);
						E->bPuppet = true; E->PupTarget = At; UEnemies.Add(E);
					}
				}
				else if (C == TEXT('H') || C == TEXT('A') || (C >= TEXT('1') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f')))
				{
					if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(Q3::CellCentre(X, Y, Z0 + 55.f), FRotator::ZeroRotator, SP)) { P->Init(C); P->bPuppet = true; UPickups.Add(P); }
				}
			}
	ULevelPickups = UPickups.Num();
	// the spots where the host drops fresh health, ammo and armor: every open floor cell, ground floor first (this is Unity's order)
	for (int32 Floor = 0; Floor < (Lvl.bStairs ? 2 : 1); Floor++)
		for (int32 Y = 0; Y < Lvl.Size; Y++) for (int32 X = 0; X < Lvl.Size; X++)
			if ((Floor == 0 ? Lvl.At(X, Y) : Lvl.UAt(X, Y)) == TEXT('.')) UOpen.Add(Q3::CellCentre(X, Y, (Floor == 0 ? 0.f : Q3::UpZ) + 55.f));
	// the host keeps a pool of 5 health boxes, 5 ammo crates and one armor of each tier; the snapshot lists them after the level's own pickups
	for (int32 k = 0; k < 5; k++) UPoolCode.Add(TEXT('H'));
	for (int32 k = 0; k < 5; k++) UPoolCode.Add(TEXT('A'));
	for (int32 t = 0; t < 6; t++) UPoolCode.Add((TCHAR)(TEXT('a') + t));
	for (int32 k = 0; k < UPoolCode.Num(); k++) UPickups.Add(nullptr);
	++SetupSeq; ULocalSeq = 255;
	UE_LOG(LogTemp, Display, TEXT("Q3 UNITY dungeon level %d mode %d size=%d stairs=%d enemies=%d pickups=%d open=%d"), Level + 1, GameKind, Lvl.Size, Lvl.bStairs ? 1 : 0, UEnemies.Num(), ULevelPickups, UOpen.Num());
}

void AQ3GameMode::GenCheck()
{
	for (int32 l = 0; l < 24; l++)
		for (int32 pv = 0; pv < 2; pv++)
		{
			const FQ3Level D = Q3Levels::Generate(l, 1, true, pv != 0);
			int32 En = 0, Bs = 0, Pl = 0, Wp = 0;
			for (TCHAR c : D.G) { if (c == TEXT('E')) En++; else if (c == TEXT('B')) Bs++; else if (c == TEXT('P') || c == TEXT('S')) Pl++; else if (c >= TEXT('1') && c <= TEXT('9')) Wp++; }
			if (D.bStairs) for (TCHAR c : D.U) { if (c == TEXT('E')) En++; else if (c >= TEXT('1') && c <= TEXT('9')) Wp++; }
			UE_LOG(LogTemp, Display, TEXT("Q3 GEN level %d pvp=%s size=%d enemies=%d bosses=%d spawns=%d weapons=%d stairs=%s links=%d"), l + 1, pv ? TEXT("True") : TEXT("False"), D.Size, En, Bs, Pl, Wp, D.bStairs ? TEXT("True") : TEXT("False"), D.Links.Num());
		}
}

void AQ3GameMode::JoinAny(const FString& Address)
{
	// the host may be the Unity game or another Unreal game: ask it the Unity way for a moment, and if nobody answers join it the Unreal way
	JoinUnity(Address);
	if (ULink.IsValid() && ULink->State == FQ3UnityLink::EState::Connecting) { bUFallback = true; UFallbackAt = FPlatformTime::Seconds() + 2.5; UFallbackAddr = Address; UnityStatus = TEXT("Connecting ..."); }
	else JoinGame(Address);
}

void AQ3GameMode::UnityFieldPickups()
{
	for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) It->Destroy();
	UEnemies.Reset(); UPickups.Reset(); UOpen.Reset(); UPoolCode.Reset();
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Y = 0; Y < Lvl.Size; Y++) for (int32 X = 0; X < Lvl.Size; X++)                       // Unity's Open Field only has health and ammo lying around
	{
		const TCHAR C = Lvl.At(X, Y);
		if (C != TEXT('H') && C != TEXT('A')) continue;
		if (AQ3Pickup* P = GetWorld()->SpawnActor<AQ3Pickup>(Q3::CellCentre(X, Y, 55.f), FRotator::ZeroRotator, SP)) { P->Init(C); P->bPuppet = true; UPickups.Add(P); }
	}
	ULevelPickups = UPickups.Num();
	for (int32 Y = 0; Y < Lvl.Size; Y++) for (int32 X = 0; X < Lvl.Size; X++)
	{
		const TCHAR C = Lvl.At(X, Y);
		if (C == TEXT('.') || (C >= TEXT('a') && C <= TEXT('f')) || (C >= TEXT('1') && C <= TEXT('9'))) UOpen.Add(Q3::CellCentre(X, Y, 55.f));   // Unreal-only items stand where Unity has plain floor
	}
	for (int32 k = 0; k < 5; k++) UPoolCode.Add(TEXT('H'));
	for (int32 k = 0; k < 5; k++) UPoolCode.Add(TEXT('A'));
	for (int32 t = 0; t < 6; t++) UPoolCode.Add((TCHAR)(TEXT('a') + t));
	for (int32 k = 0; k < UPoolCode.Num(); k++) UPickups.Add(nullptr);
	UE_LOG(LogTemp, Display, TEXT("Q3 UNITY field pickups=%d open=%d"), ULevelPickups, UOpen.Num());
}
