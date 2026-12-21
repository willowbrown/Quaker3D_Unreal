#include "Q3GameMode.h"
#include "Q3UnityLink.h"
#include "Q3Player.h"
#include "Q3Team.h"
#include "Q3Pickup.h"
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
	LoadOutdoor();                                                                                  // the same field the Unity host built (its crates come from .NET's random numbers, see Q3NetRandom.h)
	for (TActorIterator<AQ3Pickup> It(GetWorld()); It; ++It) It->Destroy();                          // the host owns the pickups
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
	if (!bUnity)
	{
		if (L.State == FQ3UnityLink::EState::Connecting || L.State == FQ3UnityLink::EState::Failed) UnityStatus = L.Status;
		if (L.State == FQ3UnityLink::EState::Joined)
		{
			if (L.Mode != UnityTeamMode || L.Level != UnityOpenField)
			{
				UnityStatus = FString::Printf(TEXT("That game is not Team Battle on the Open Field (mode %d, level %d). Start Team Battle on the host."), L.Mode, L.Level);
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
		Q3Fx::LocalTracer(GetWorld(), A, B, W.Color, W.Kind == 2, S.Weapon);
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
	TeamScore[0] = S.Score[0]; TeamScore[1] = S.Score[1]; CapLimit = FMath::Max(1, S.CapLimit); MatchLeft = S.MatchLeft < 0.f ? 0.f : S.MatchLeft;
	bMatchOver = S.Phase == 1; Winner = S.Winner;
	OverText = bMatchOver ? (S.Winner == 0 ? TEXT("RED WINS") : S.Winner == 1 ? TEXT("BLUE WINS") : TEXT("MATCH OVER")) : FString();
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
			LP->Team = P.Team; LP->Cls = P.Cls; LP->NextCls = P.Cls; LP->MaxHealth = (float)Cl.Hp; LP->Health = (float)P.Hp; LP->ClassSpeed = Cl.Speed;
			LP->Armor = (float)P.Armor; LP->ArmorTier = P.ArmorTier; LP->Kills = P.Kills; LP->Deaths = P.Deaths; LP->bHasFlag = P.bFlag; LP->RespawnIn = (float)P.RespawnIn;
			LP->bCloak = P.bUnseen && P.Cls == 8;
			for (int32 i = 0; i < 10; i++) { LP->bHas[i] = ((P.Owned >> i) & 1) ? 1 : 0; LP->Ammo[i] = P.Ammo[i]; }
			if (!LP->bHas[LP->Cur] && Cl.Guns.Num() > 0) LP->Select(Cl.Guns.Last());
			if (P.Seq != ULocalSeq)                                                                  // the host (re)spawned us: go where it says
			{
				const bool bFirst = ULocalSeq == 255; ULocalSeq = P.Seq;
				if (LP->Stance != 0) LP->SetStance(0);
				LP->TeleportTo(UCentre(P.Pos), LP->GetActorRotation()); LP->GetCharacterMovement()->StopMovementImmediately();
				{ const FRotator Cr = LP->GetController() ? LP->GetController()->GetControlRotation() : LP->GetActorRotation(); LP->ClientRespawned(bFirst ? FRotator(0.f, YawToUe(P.Yaw), 0.f) : Cr); }      // the same reset a normal respawn does
				if (!bFirst && P.bAlive) { LP->Select(Cl.Guns.Num() > 0 ? Cl.Guns.Last() : 0); }
				if (bFirst) if (AController* C = LP->GetController()) C->SetControlRotation(FRotator(0.f, YawToUe(P.Yaw), 0.f));
			}
			if (!P.bAlive && !LP->bDead) { LP->bDead = true; LP->Cam->SetRelativeLocation(FVector(0.f, 0.f, -55.f)); }
			else if (P.bAlive && LP->bDead) { LP->bDead = false; LP->OnRep_Dead(); }
			continue;
		}
		// somebody else (a person or one of the host's bots): a soldier that does what the snapshots say
		const FString Key = FString::Printf(TEXT("%d|%d|%s"), P.Team, P.Cls, *P.Look);
		AQ3Bot* B = Puppets.Contains(P.Id) ? Puppets[P.Id].Get() : nullptr;
		if (B && PuppetKey.FindRef(P.Id) != Key) { B->Destroy(); B = nullptr; }                      // a new team, class or face: build the body again
		if (!B)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			B = GetWorld()->SpawnActor<AQ3Bot>(UCentre(P.Pos), FRotator(0.f, YawToUe(P.Yaw), 0.f), SP);
			if (!B) continue;
			B->SetupPuppet(P.Team, P.Cls, P.Look); Puppets.Add(P.Id, B); PuppetKey.Add(P.Id, Key);
		}
		B->PupTarget = UCentre(P.Pos); B->PupYaw = YawToUe(P.Yaw); B->PupPitch = -P.Pitch;
		B->bDuck = P.bAlive && P.Stance >= 1; B->bHasFlag = P.bFlag; B->bCloak = P.bUnseen && P.Cls == 8;
		if (B->bDead == P.bAlive) { B->bDead = !P.bAlive; B->OnRep_Dead(); if (P.bAlive) B->SetActorLocation(B->PupTarget); }
	}
	for (auto It = Puppets.CreateIterator(); It; ++It)                                               // somebody left
		if (!InSnap.Contains(It.Key())) { if (It.Value().IsValid()) It.Value()->Destroy(); PuppetKey.Remove(It.Key()); It.RemoveCurrent(); }

	{ static double LogAt = 0.0; const double Tn = FPlatformTime::Seconds(); if (Tn > LogAt && FParse::Param(FCommandLine::Get(), TEXT("netlog"))) { LogAt = Tn + 3.0; UE_LOG(LogTemp, Display, TEXT("Q3 UNITY snap menu=%d players=%d puppets=%d score=%d:%d hp=%.0f armor=%.0f team=%d cls=%d cur=%d ammo=%d pos=%s"), (int32)Menu, S.Players.Num(), Puppets.Num(), S.Score[0], S.Score[1], LP ? LP->Health : -1.f, LP ? LP->Armor : -1.f, LP ? LP->Team : -1, LP ? LP->Cls : -1, LP ? LP->Cur : -1, LP ? LP->Ammo[LP->Cur] : -1, LP ? *LP->GetActorLocation().ToString() : TEXT("-")); } }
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
