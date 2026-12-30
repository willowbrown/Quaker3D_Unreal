#include "Q3Player.h"
#include "Q3Secret.h"
#include "Q3GunModel.h"
#include "Q3Human.h"
#include "Q3Look.h"
#include "Q3Common.h"
#include "Q3Enemy.h"
#include "Q3Rocket.h"
#include "Q3Fx.h"
#include "Q3Sfx.h"
#include "Q3Team.h"
#include "Q3Mirror.h"
#include "Q3GameMode.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

static const float StR[3] = { 34.f, 34.f, 28.f }, StHH[3] = { 88.f, 65.f, 35.f }, StEye[3] = { 152.f, 100.f, 42.f }, StSpeed[3] = { 1.f, .5f, .25f };
static const FKey NumKeys[10] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };

// A stick with a dead zone: 0 inside it, then rescaled to 0..1.
static FVector2D PadStick(APlayerController* PC, const FKey& KX, const FKey& KY)
{
	FVector2D V(PC->GetInputAnalogKeyState(KX), PC->GetInputAnalogKeyState(KY)); const float M = V.Size();
	if (M < .2f) return FVector2D::ZeroVector;
	return V / M * FMath::Min(1.f, (M - .2f) / .8f);
}

AQ3Player::AQ3Player()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(60.f); SetMinNetUpdateFrequency(20.f); SetNetCullDistanceSquared(4.0e10f);
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // enemy shots are handled by hand, not by this capsule

	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(GetCapsuleComponent());
	Cam->SetRelativeLocation(FVector(0.f, 0.f, StEye[0] - StHH[0]));
	Cam->bUsePawnControlRotation = true;
	Cam->SetFieldOfView(100.f);

	Torch = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(Cam);
	Torch->SetIntensity(500.f);
	Torch->SetAttenuationRadius(900.f);
	Torch->SetCastShadows(false);
	Torch->SetLightColor(FLinearColor(1.f, .85f, .65f));
	GunLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GunLight"));
	GunLight->SetupAttachment(Cam); GunLight->SetRelativeLocation(FVector(10.f, -10.f, 18.f));
	GunLight->SetIntensity(420.f); GunLight->SetAttenuationRadius(220.f); GunLight->SetCastShadows(false); GunLight->SetLightColor(FLinearColor(1.f, .92f, .8f));
	GunLight->LightingChannels.bChannel0 = false; GunLight->LightingChannels.bChannel1 = true;

	Gun = CreateDefaultSubobject<USceneComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Cam);

	bUseControllerRotationYaw = true;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 700.f; M->JumpZVelocity = 620.f; M->AirControl = 0.45f;
	M->BrakingDecelerationWalking = 2600.f; M->GroundFriction = 9.f; M->GravityScale = 1.4f;
}

void AQ3Player::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQ3Player, bHasKey); DOREPLIFETIME(AQ3Player, Health); DOREPLIFETIME(AQ3Player, MaxHealth); DOREPLIFETIME(AQ3Player, ArmorTier); DOREPLIFETIME(AQ3Player, Cur);
	DOREPLIFETIME(AQ3Player, bDead); DOREPLIFETIME(AQ3Player, Team); DOREPLIFETIME(AQ3Player, Cls); DOREPLIFETIME(AQ3Player, Kills); DOREPLIFETIME(AQ3Player, Deaths);
	DOREPLIFETIME(AQ3Player, bHasFlag); DOREPLIFETIME(AQ3Player, bCloak); DOREPLIFETIME(AQ3Player, LookStr); DOREPLIFETIME(AQ3Player, bAimUp);
	DOREPLIFETIME_CONDITION(AQ3Player, Stance, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AQ3Player, Armor, COND_OwnerOnly); DOREPLIFETIME_CONDITION(AQ3Player, bHas, COND_OwnerOnly); DOREPLIFETIME_CONDITION(AQ3Player, Ammo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AQ3Player, CloakE, COND_OwnerOnly); DOREPLIFETIME_CONDITION(AQ3Player, ClassSpeed, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AQ3Player, RespawnIn, COND_OwnerOnly); DOREPLIFETIME_CONDITION(AQ3Player, NextCls, COND_OwnerOnly);
}

void AQ3Player::BeginPlay()
{
	Super::BeginPlay();
}

void AQ3Player::OnRep_Cur() {}
void AQ3Player::OnRep_Dead() { if (!bDead && Body) Body->SetRelativeRotation(FRotator::ZeroRotator); }

void AQ3Player::ResetForNewGame()
{
	if (Stance != 0) SetStance(0);
	Health = 100.f; MaxHealth = 100.f; Armor = 0.f; ArmorTier = -1; bDead = false; Cur = 0; bHasFlag = false; bCloak = false; ClassSpeed = 1.f; JumpMaxCount = 1;
	bFiring = false; bWantCloak = false; bSprinting = false; RespawnIn = 0.f; Cool = 0.f;
	for (int32 i = 0; i < 10; i++) { bHas[i] = (i == 0); Ammo[i] = (i == 0) ? 50 : 0; }
	Cam->SetRelativeLocation(FVector(0.f, 0.f, StEye[0] - StHH[0]));
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	OnRep_Cur();
}

FVector AQ3Player::EyePos() const { return GetActorLocation() + FVector(0.f, 0.f, StEye[Stance] - StHH[Stance]); }
FVector AQ3Player::AimFwd() const { return GetController() ? GetController()->GetControlRotation().Vector() : GetActorForwardVector(); }

void AQ3Player::ApplyMoveParams()
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	GetCharacterMovement()->MaxWalkSpeed = (bSprinting ? 1000.f : 700.f) * ClassSpeed * StSpeed[Stance] * (Stance != 0 && bSprinting ? .7f : 1.f);
	JumpMaxCount = (GM && GM->bTeam && Cls == 0) ? 2 : 1;
}

static int32 BodyKeyOf(bool bT, int32 Team, int32 Cls, int32 Pid, const FString& Look) { return (int32)HashCombine(GetTypeHash(Look), (uint32)((bT ? 1000 : 0) + Team * 100 + Cls + Pid * 10000)); }

// ------------------------------------------------------------------ how you look to others
void AQ3Player::BuildBody()
{
	if (Body) { TArray<USceneComponent*> Kids; Body->GetChildrenComponents(true, Kids); for (USceneComponent* K : Kids) K->DestroyComponent(); Body->DestroyComponent(); Body = nullptr; }
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const int32 Pid = GetPlayerState() ? GetPlayerState()->GetPlayerId() : 0;
	const bool bT = GM && GM->bTeam;
	const FLinearColor TC = bT ? Q3Team::Color(Team) : FLinearColor::MakeFromHSV8((uint8)((Pid * 53) % 256), 200, 220), CC = bT ? Q3Team::Class(Cls).Color : TC;
	const FLinearColor Skin(.8f, .6f, .45f), Dark(.12f, .12f, .14f), Pants = TC * .45f;
	Body = Q3::Pivot(this, GetCapsuleComponent(), 0, 0, 0);
	const FQ3Look Lk = LookStr.IsEmpty() ? FQ3Look::Random(Pid * 7 + 3) : FQ3Look::Parse(LookStr);
	const Q3Human::FHuman H = Q3Human::Build(this, Body, TC, CC, Cls, Lk, bT && (Cls == 1 || Cls == 4 || Cls == 5), nullptr);
	if (bT) Q3Human::UseSoldier(this, Body, H, Lk, TC, nullptr);
	BodyLegL = H.LegL; BodyLegR = H.LegR; BodyArmL = H.ArmL; BodyArmR = H.ArmR; BodyForeL = H.ForeL; BodyForeR = H.ForeR; BodyRifle = H.Rifle; BodyGripL = H.GripL; BodyGripR = H.GripR;
	BodyKey = BodyKeyOf(bT, Team, Cls, Pid, LookStr);
}

void AQ3Player::UpdateView()
{
	{
		if (!bDead && GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround()) { StepD += GetVelocity().Size2D() * GetWorld()->GetDeltaSeconds(); if (StepD > (Stance == 0 ? 210.f : 280.f)) { StepD = 0.f; if (Stance != 2) { if (IsLocallyControlled()) Q3Sfx::Play2D(GetWorld(), Q3Sfx::Footstep, Stance == 1 ? .2f : .4f); else Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::Footstep, GetActorLocation(), .5f); } } }
	}
	const bool bLocal = IsLocallyControlled();
	if (!bViewInit || bLocal != bViewLocal)
	{
		bViewInit = true; bViewLocal = bLocal;
		Gun->SetVisibility(bLocal); Torch->SetVisibility(bLocal); GunLight->SetVisibility(bLocal);
		Cam->SetActive(bLocal);
	}
	if (bLocal && GunModels.Num() == 0) { for (int32 w = 0; w < Q3Weapons::Count; w++) { USceneComponent* M = Q3Gun::Build(this, Gun, w, true); M->SetVisibility(false, true); GunModels.Add(M); } GunShown = -1; }
	if (bLocal && GunShown != Cur) { if (GunModels.IsValidIndex(GunShown)) GunModels[GunShown]->SetVisibility(false, true); GunShown = Cur; if (GunModels.IsValidIndex(Cur)) GunModels[Cur]->SetVisibility(true, true); }
	if (bLocal && !bLookSent) { bLookSent = true; LookStr = FQ3Look::Mine().ToStr(); if (!HasAuthority()) ServerSetLook(LookStr); }
	if (bLocal && !AQ3Mirror::bAny) { if (Body) Body->SetVisibility(false, true); return; }
	// with a mirror in the level the local player has a body too, drawn for the mirror camera only (the player's own eyes do not see it)
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const int32 Pid = GetPlayerState() ? GetPlayerState()->GetPlayerId() : 0; (void)Pid;
	const int32 Key = BodyKeyOf(GM && GM->bTeam, Team, Cls, Pid, LookStr);
	if (!Body || Key != BodyKey) { BuildBody(); if (bLocal) { TArray<USceneComponent*> Kids; Body->GetChildrenComponents(true, Kids); for (USceneComponent* K : Kids) if (UPrimitiveComponent* Pc = Cast<UPrimitiveComponent>(K)) Pc->SetOwnerNoSee(true); } }
	const AQ3Player* Me = Cast<AQ3Player>(UGameplayStatics::GetPlayerPawn(this, 0));
	const bool bHide = bCloak && GM && GM->bTeam && (!Me || Me->Team != Team);
	Body->SetVisibility(!bHide, true);
	const float K = Stance == 1 ? .72f : Stance == 2 ? .4f : 1.f;                                  // stance and death
	Body->SetRelativeScale3D(FVector(1.f, 1.f, K));
	Body->SetRelativeLocation(FVector(0, 0, bDead ? -60.f : (Stance == 0 ? 0.f : -(88.f - StHH[Stance]) * .5f)));
	if (bDead) Body->SetRelativeRotation(FRotator(0, 0, 90.f));
	WalkT += GetWorld()->GetDeltaSeconds() * (2.f + GetVelocity().Size2D() / 700.f * 9.f);
	const float Sw = FMath::Sin(WalkT) * 38.f * FMath::Min(1.f, GetVelocity().Size2D() / 450.f);
	if (BodyLegL) BodyLegL->SetRelativeRotation(FRotator(Sw, 0, 0));
	if (BodyLegR) BodyLegR->SetRelativeRotation(FRotator(-Sw, 0, 0));
	if (BodyRifle) { Q3Human::FHuman Hh; Hh.ArmL = BodyArmL; Hh.ArmR = BodyArmR; Hh.ForeL = BodyForeL; Hh.ForeR = BodyForeR; Hh.Rifle = BodyRifle; Hh.GripL = BodyGripL; Hh.GripR = BodyGripR; RaiseK = FMath::FInterpConstantTo(RaiseK, (bAimUp || FlashT > 0.f) ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 5.f); Q3Human::PoseArms(Hh, Body, FMath::ClampAngle(GetBaseAimRotation().Pitch, -80.f, 80.f), RaiseK); }
}

// ------------------------------------------------------------------ the server's part of every frame
void AQ3Player::ServerTick(float Dt)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	if (bDead) { RespawnIn = RespawnAt > 0.f ? FMath::Max(0.f, RespawnAt - (float)FPlatformTime::Seconds()) : 0.f; return; }
	if (GM && GM->bTeam)
	{
		if (Cls != 8 || CloakE <= 0.f) bWantCloak = false;
		if (bWantCloak) { bCloak = true; CloakE = FMath::Max(0.f, CloakE - Dt); if (CloakE <= 0.f) { bCloak = false; bWantCloak = false; } }
		else { bCloak = false; CloakE = FMath::Min(6.f, CloakE + .7f * Dt); }
	}
	{ const float Nw = GetWorld()->GetTimeSeconds(); if (bFiring) AimUntil = Nw + 2.5f; bAimUp = Nw < AimUntil; }
	if (bFiring && !bCloak && Cool <= 0.f && !(GM && GM->bMatchOver)) FireServer();
}

void AQ3Player::Tick(float Dt)
{
	Super::Tick(Dt);
	FlashT = FMath::Max(0.f, FlashT - Dt); DamageT = FMath::Max(0.f, DamageT - Dt); Cool = FMath::Max(0.f, Cool - Dt);
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	UpdateView();
	if (!IsLocallyControlled() && Stance != AppliedStance) SetStance(Stance);                         // somebody else sat down or lay prone
	ApplyMoveParams();
	if (HasAuthority() && !(GM && GM->bUnity)) ServerTick(Dt);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!IsLocallyControlled() || !PC) return;
	if (!bInputSet) { bInputSet = true; PC->SetInputMode(FInputModeGameOnly()); PC->bShowMouseCursor = false; }
	const bool bMenu = GM && GM->Menu != EQ3Menu::None;
	if (GM && FMath::Abs(GM->AimStrength - LastAimSent) > .001f) { LastAimSent = GM->AimStrength; if (HasAuthority()) AimK = LastAimSent; else ServerSetAim(LastAimSent); }
	if (bDead)
	{
		Cam->SetRelativeLocation(FVector(0.f, 0.f, -55.f));
		if (bLastFire) { bLastFire = false; if (HasAuthority()) bFiring = false; else ServerSetFiring(false); }
		if (PC->WasInputKeyJustPressed(EKeys::R) && GM && !GM->IsNetGame() && GM->GameKind == 0) GM->RestartLevel();
		return;
	}
	if (GM && GM->GameKind == 0 && GM->bCleared() && PC->WasInputKeyJustPressed(EKeys::N)) { ServerNextLevel(); return; }

	// test hook: -stairbot walks up the first staircase and back down
	if (FParse::Param(FCommandLine::Get(), TEXT("stairbot")) && GM && (!FString(FCommandLine::Get()).Contains(TEXT("joinunity")) || (GM->bUnity && !GM->Lvl.bStairs)) && (GM->Lvl.bStairs || GM->Lvl.Links.Num() > 0))
	{
		static int32 St = 0; static double T0 = 0; int32 LI = 0; FParse::Value(FCommandLine::Get(), TEXT("link="), LI); LI = FMath::Clamp(LI, 0, GM->Lvl.Links.Num() - 1);
		const FQ3Link& Lk = GM->Lvl.Links[LI]; const FVector Dir(Lk.DX, Lk.DZ, 0.f); const FVector Foot = Q3::CellCentre(Lk.X, Lk.Z, 100.f) - Dir * Q3::Cell * 1.5f;
		const double Now = FPlatformTime::Seconds();
		if (FParse::Param(FCommandLine::Get(), TEXT("upview"))) { if (St == 0) { St = 9; T0 = Now; const FVector Land = Q3::CellCentre(Lk.X + Lk.Len * Lk.DX, Lk.Z + Lk.Len * Lk.DZ, Q3::UpZ + 100.f); TeleportTo(Land + Dir * Q3::Cell * 2.f, (-Dir).Rotation()); PC->SetControlRotation(FRotator(-8.f, (-Dir).Rotation().Yaw, 0.f)); } }
		else if (St == 0) { TeleportTo(Foot, Dir.Rotation()); PC->SetControlRotation(Dir.Rotation()); St = 1; T0 = Now; UE_LOG(LogTemp, Display, TEXT("Q3 stairbot start ramp=%d"), Lk.bRamp ? 1 : 0); }
		else if (St == 1) { PC->SetControlRotation(Dir.Rotation()); AddMovementInput(Dir, 1.f); if (GetActorLocation().Z > (GM->Lvl.bStairs ? Q3::UpZ : Q3::WallH + 40.f) + 60.f) { UE_LOG(LogTemp, Display, TEXT("Q3 LINK UP OK z=%.0f"), GetActorLocation().Z); St = 2; } }
		else if (St == 2) { PC->SetControlRotation((-Dir).Rotation()); AddMovementInput(-Dir, 1.f); if (GetActorLocation().Z < 150.f) { UE_LOG(LogTemp, Display, TEXT("Q3 LINK DOWN OK z=%.0f"), GetActorLocation().Z); FPlatformMisc::RequestExit(false); } }
		if (Now - T0 > 40.0 && St != 3) { St = 3; UE_LOG(LogTemp, Display, TEXT("Q3 LINK FAIL z=%.0f"), GetActorLocation().Z); FPlatformMisc::RequestExit(false); }
	}
	if (bMenu)                                                                                // a menu is open: nothing you press reaches the game
	{
		if (bLastFire) { bLastFire = false; if (HasAuthority()) bFiring = false; else ServerSetFiring(false); }
		return;
	}
	// look
	{
		const float Sens = GM ? GM->Sens : 0.09f; const float Inv = (GM && GM->bInvertY) ? -1.f : 1.f;
		if (GM) Cam->SetFieldOfView(GM->Fov);
		FRotator R = PC->GetControlRotation();
		const FVector2D PL = PadStick(PC, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY); const float PM = PL.Size();      // right stick: finer aim near the centre
		R.Yaw += PL.X * PM * 150.f * Dt;
		R.Yaw += PC->GetInputAnalogKeyState(EKeys::MouseX) * Sens;
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + PC->GetInputAnalogKeyState(EKeys::MouseY) * Sens * Inv, -89.f, 89.f);
		R.Pitch = FMath::Clamp(R.Pitch + PL.Y * PM * 105.f * Dt * Inv, -89.f, 89.f);
		PC->SetControlRotation(R);
	}
	// move
	const FVector2D PMv = PadStick(PC, EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY);
	const float Fwd = FMath::Clamp((PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f) + (float)PMv.Y, -1.f, 1.f);
	const float Rgt = FMath::Clamp((PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + (float)PMv.X, -1.f, 1.f);
	AddMovementInput(GetActorForwardVector(), Fwd);
	AddMovementInput(GetActorRightVector(), Rgt);
	{
		const bool bSp = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick);
		if (bSp != bLastSprint) { bLastSprint = bSp; bSprinting = bSp; if (!HasAuthority()) ServerSetSprint(bSp); }
	}
	// stance
	{
		int32 Want = Stance; bool bJump = PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
		if (PC->WasInputKeyJustPressed(EKeys::Z) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) Want = Stance == 1 ? 0 : 1;
		else if (PC->WasInputKeyJustPressed(EKeys::X) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)) Want = Stance == 2 ? 0 : 2;
		else if (bJump && Stance != 0) { Want = 0; bJump = false; }
		if (Want != Stance && (Want > Stance || RoomFor(Want))) { SetStance(Want); if (!HasAuthority()) ServerSetStance(Want); }
		if (bJump) Jump();
	}
	bool bWantCl = false;
	if (GM && GM->bTeam)                                                                      // Team Battle extras: class menu (C), cloak (Ctrl), zoom (right mouse)
	{
		if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) GM->OpenMenu(EQ3Menu::Class);
		if (Cls == 8 && PC->WasInputKeyJustPressed(EKeys::LeftControl)) bCloakKey = !bCloakKey;
		if (Cls != 8 || CloakE <= 0.f) bCloakKey = false;
		bWantCl = Cls == 8 && (bCloakKey || PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .5f) && CloakE > 0.f;
		if (Cls == 7 && (PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .5f)) Cam->SetFieldOfView(22.f);
	}
	if (bWantCl != bLastCloak) { bLastCloak = bWantCl; if (HasAuthority()) bWantCloak = bWantCl; else ServerSetCloak(bWantCl); }
	if (GM && (PC->WasInputKeyJustPressed(EKeys::M) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))) GM->MapMode = (GM->MapMode + 1) % 3;
	if (GM && !GM->IsNetGame() && PC->WasInputKeyJustPressed(EKeys::F5)) GM->SaveGame();
	if (GM && !GM->IsNetGame() && PC->WasInputKeyJustPressed(EKeys::F9)) GM->LoadGame();

	// weapons
	for (int32 i = 0; i < 10; i++) if (PC->WasInputKeyJustPressed(NumKeys[i])) Select(i);
	int32 Step = 0;
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) || PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder)) Step = 1;
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) || PC->WasInputKeyJustPressed(EKeys::Q) || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)) Step = -1;
	for (int32 k = 1; Step != 0 && k < 10; k++) { const int32 I = (Cur + Step * k + 100) % 10; if (bHas[I]) { Select(I); break; } }

	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("autofire"));
	static bool bGave = false;
	if (!bGave && HasAuthority() && FParse::Param(FCommandLine::Get(), TEXT("giveall"))) { bGave = true; for (int32 i = 0; i < 10; i++) { bHas[i] = true; Ammo[i] = Q3Weapons::Get(i).MaxAmmo; } int32 WN = 0; if (FParse::Value(FCommandLine::Get(), TEXT("weapon="), WN)) Select(WN); }
	const bool bWantFire = !bCloak && (PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .5f || bAuto) && !(GM && GM->JustClosedMenu());
	if (GM && GM->bUnity)                                                                      // joined to a Unity host: ask it to fire (it keeps the ammo and the damage); it answers with the shot to draw
	{
		if (bWantFire && Cool <= 0.f && (Cur == 7 || Ammo[Cur] > 0)) { const FQ3Weapon& Wp = Q3Weapons::Get(Cur); Cool = Wp.Rate; FlashT = .07f; AimUntil = GetWorld()->GetTimeSeconds() + 2.5f; Q3Sfx::Play2D(GetWorld(), Q3Sfx::ForWeapon(Cur), Wp.Kind == 3 || Wp.Kind == 4 ? .5f : .9f); GM->UnityFire(this, Cur); }
		bAimUp = GetWorld()->GetTimeSeconds() < AimUntil;
	}
	if (bWantFire != bLastFire) { bLastFire = bWantFire; if (HasAuthority()) bFiring = bWantFire; else ServerSetFiring(bWantFire); }
	if (!HasAuthority() && bWantFire && Cool <= 0.f && (Cur == 7 || Ammo[Cur] > 0))             // a client shows its own shot at once; the server decides what it really did
	{
		const FQ3Weapon& W = Q3Weapons::Get(Cur);
		Cool = W.Rate; FlashT = .07f; Q3Sfx::Play2D(GetWorld(), Q3Sfx::ForWeapon(Cur), W.Kind == 3 || W.Kind == 4 ? .5f : .9f);
	}

	// view model: kick back when firing
	const float Kick = Cool > 0.f ? FMath::Min(1.f, Cool / FMath::Max(.05f, Q3Weapons::Get(Cur).Rate)) : 0.f;
	Gun->SetRelativeScale3D(FVector(.72f)); Gun->SetRelativeLocation(FVector(48.f - 6.f * Kick, 21.f, -21.f + 1.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f) * FMath::Min(1.f, GetVelocity().Size2D() / 700.f)));
	Q3Fx::ShakeMag = FMath::FInterpConstantTo(Q3Fx::ShakeMag, 0.f, Dt, 28.f); Cam->SetRelativeLocation(FVector(0.f, 0.f, StEye[Stance] - StHH[Stance]) + FMath::VRand() * Q3Fx::ShakeMag);
	Torch->SetIntensity(FlashT > 0.f ? 4000.f : 500.f);
}

// ------------------------------------------------------------------ remote calls
void AQ3Player::ServerSetFiring_Implementation(bool bOn) { bFiring = bOn && !bDead; }
void AQ3Player::ServerSelect_Implementation(int32 I) { Select(I); }
void AQ3Player::ServerSetLook_Implementation(const FString& S) { LookStr = S.Left(80); }
void AQ3Player::ServerSetStance_Implementation(int32 S) { SetStance(S); }
void AQ3Player::ServerSetSprint_Implementation(bool bOn) { bSprinting = bOn; }
void AQ3Player::ServerSetCloak_Implementation(bool bOn) { bWantCloak = bOn && Cls == 8; }
void AQ3Player::ServerSetAim_Implementation(float K) { AimK = FMath::Clamp(K, 0.f, 1.f); }
void AQ3Player::ServerChooseClass_Implementation(int32 C) { if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->ChooseClass(this, C); }
void AQ3Player::ServerNextLevel_Implementation() { AQ3GameMode* GM = AQ3GameMode::Get(GetWorld()); if (GM && GM->GameKind == 0 && GM->bCleared()) GM->NextLevel(); }
void AQ3Player::ServerRestart_Implementation() { AQ3GameMode* GM = AQ3GameMode::Get(GetWorld()); if (GM && GM->GameKind == 0 && bDead) GM->RestartLevel(); }
void AQ3Player::ClientRespawned_Implementation(FRotator Rot)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController())) PC->SetControlRotation(Rot);
	if (Stance != 0) SetStance(0);
	bCloakKey = false; bLastFire = false; bLastCloak = false; Cool = 0.f;
	Cam->SetRelativeLocation(FVector(0.f, 0.f, StEye[0] - StHH[0]));
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}
void AQ3Player::ClientLaunch_Implementation(FVector V) { LaunchCharacter(V, true, true); }
void AQ3Player::ClientHurt_Implementation() { DamageT = .35f; Q3Sfx::Play2D(GetWorld(), Q3Sfx::Hurt, .8f); Q3Fx::LocalShake(GetActorLocation(), GetActorLocation(), 10.f); }
void AQ3Player::ClientSfx_Implementation(int32 Id, float Vol) { Q3Sfx::Play2D(GetWorld(), Id, Vol); }

// ------------------------------------------------------------------ shooting (server)
void AQ3Player::FireServer()
{
	const FQ3Weapon& W = Q3Weapons::Get(Cur);
	if (Cur != 7 && Ammo[Cur] <= 0)
	{
		if (IsLocallyControlled()) Q3Sfx::Play2D(GetWorld(), Q3Sfx::Click, .6f); else ClientSfx(Q3Sfx::Click, .6f);
		Cool = .25f;
		for (int32 i = 9; i >= 0; i--) if (bHas[i] && (Ammo[i] > 0 || i == 7)) { Select(i); Cool = .25f; break; }
		return;
	}
	Cool = W.Rate; if (Cur != 7) Ammo[Cur]--;
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const float SfxVol = W.Kind == 3 || W.Kind == 4 ? .5f : .9f;
	if (IsLocallyControlled()) { Q3Sfx::Play2D(GetWorld(), Q3Sfx::ForWeapon(Cur), SfxVol); FlashT = .07f; }
	if (GM && GM->IsNetGame()) Q3Sfx::Play(GetWorld(), Q3Sfx::ForWeapon(Cur), EyePos(), SfxVol * .8f, this);       // everybody else hears it
	const FVector From = EyePos(), Fwd = AimDir(AimFwd());
	const FRotator Rot = Fwd.Rotation(); const FVector Right = FRotationMatrix(Rot).GetScaledAxis(EAxis::Y), Up = FRotationMatrix(Rot).GetScaledAxis(EAxis::Z);
	const FVector Muzzle = From + Fwd * 70.f + Right * 22.f - Up * 18.f;
	auto Dmg = [&]() { return FMath::RandRange(W.DmgMin, W.DmgMax); };
	switch (W.Kind)
	{
	case 0:
		for (int32 p = 0; p < W.Pellets; p++)
		{
			const FVector D = W.Spread > 0.f ? FMath::VRandCone(Fwd, FMath::DegreesToRadians(W.Spread)) : Fwd;
			HitScan(Muzzle, From, D, 6000.f, Dmg(), false, W.Color);
		}
		break;
	case 1:
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQ3Rocket* R = GetWorld()->SpawnActor<AQ3Rocket>(Muzzle, Fwd.Rotation(), SP)) { R->Shooter = this; R->Vel = Fwd * 8000.f; R->Weapon = Cur; }
		break;
	}
	case 2: HitScan(Muzzle, From, Fwd, 30000.f, Dmg(), true, W.Color); break;
	case 3: case 4: Melee(Cur); break;
	case 5: HitScan(Muzzle, From, FMath::VRandCone(Fwd, FMath::DegreesToRadians(1.5f)), 1800.f, Dmg(), false, W.Color); break;
	}
}

// One bullet: trace from the eye, draw a tracer from the muzzle. A rail shot passes through every enemy.
void AQ3Player::HitScan(const FVector& Muzzle, const FVector& Eye, const FVector& Dir, float Range, int32 Dmg, bool bPierce, const FLinearColor& Col)
{
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Shot), true, this);
	FVector End = Eye + Dir * Range;
	for (int32 Pass = 0; Pass < 12; Pass++)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, P)) break;
		End = Hit.ImpactPoint;
		if (AQ3Enemy* E = Cast<AQ3Enemy>(Hit.GetActor()))
		{
			UGameplayStatics::ApplyDamage(E, (float)Dmg, GetController(), this, nullptr);
			if (bPierce) { P.AddIgnoredActor(E); End = Eye + Dir * Range; continue; }
		}
		else if (AQ3Bot* Bt = Cast<AQ3Bot>(Hit.GetActor()))
		{
			UGameplayStatics::ApplyDamage(Bt, (float)Dmg, GetController(), this, nullptr);
			if (bPierce) { P.AddIgnoredActor(Bt); End = Eye + Dir * Range; continue; }
		}
		else if (AQ3SecretWall* Sw = Cast<AQ3SecretWall>(Hit.GetActor())) Sw->Crack((float)Dmg);
		else Q3Fx::Blast(GetWorld(), Hit.ImpactPoint + Hit.ImpactNormal * 4.f, 9.f, Col, .18f);
		break;
	}
	// other people: the closest point on the ray (their capsule ignores the visibility channel)
	const float Reach = FVector::Dist(Eye, End);
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		AQ3Player* V = *It; if (V == this || V->bDead || !Q3Combat::CanHurt(this, V)) continue;
		const FVector C = V->GetActorLocation(); const FVector2D H2(Dir.X, Dir.Y);                // the point of the ray over the target's standing position, against the capsule
		const float T = (H2.SizeSquared() < 1e-4f) ? FVector::DotProduct(C - Eye, Dir) : ((C.X - Eye.X) * Dir.X + (C.Y - Eye.Y) * Dir.Y) / H2.SizeSquared();
		if (T < 0.f || T > Reach + 40.f) continue;
		const FVector Pt = Eye + Dir * T;
		if (FVector::Dist2D(Pt, C) < 48.f && FMath::Abs(Pt.Z - C.Z) < 95.f) UGameplayStatics::ApplyDamage(V, (float)Dmg, GetController(), this, nullptr);
	}
	Q3Fx::Tracer(GetWorld(), Muzzle, End, Col, bPierce, Cur);
}

// Flamethrower and chainsaw: hurt every enemy in a cone in front of you.
void AQ3Player::Melee(int32 WI)
{
	const FQ3Weapon& W = Q3Weapons::Get(WI);
	const FVector From = EyePos(), Fwd = AimFwd();
	const float Range = W.Splash * 100.f;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Melee), true, this);
	auto InCone = [&](AActor* E) { const FVector To = E->GetActorLocation() - From; const float D = To.Size(); return !(D > Range || D < 1.f || FVector::DotProduct(Fwd, To / D) < (W.Kind == 4 ? .8f : .88f)); };
	for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It)
	{
		AQ3Enemy* E = *It; if (E->bDead || !InCone(E)) continue;
		FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, From, E->GetActorLocation(), ECC_Visibility, P) && H.GetActor() != E) continue;
		UGameplayStatics::ApplyDamage(E, (float)FMath::RandRange(W.DmgMin, W.DmgMax), GetController(), this, nullptr);
	}
	for (TActorIterator<AQ3Bot> It(GetWorld()); It; ++It)
	{
		AQ3Bot* E = *It; if (E->bDead || !Q3Combat::CanHurt(this, E) || !InCone(E)) continue;
		UGameplayStatics::ApplyDamage(E, (float)FMath::RandRange(W.DmgMin, W.DmgMax), GetController(), this, nullptr);
	}
	for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It)
	{
		AQ3Player* E = *It; if (E == this || E->bDead || !Q3Combat::CanHurt(this, E) || !InCone(E)) continue;
		UGameplayStatics::ApplyDamage(E, (float)FMath::RandRange(W.DmgMin, W.DmgMax), GetController(), this, nullptr);
	}
	{
		const FRotator Rt = Fwd.Rotation(); const FVector Mz = From + Fwd * 70.f + FRotationMatrix(Rt).GetScaledAxis(EAxis::Y) * 22.f - FRotationMatrix(Rt).GetScaledAxis(EAxis::Z) * 18.f;
		if (W.Kind == 3) Q3Fx::Tracer(GetWorld(), Mz, From + Fwd * FMath::FRandRange(450.f, Range * .9f) - FVector(0, 0, 25.f), W.Color, false, WI);   // a jet of flame
		else Q3Fx::Tracer(GetWorld(), Mz, From + Fwd * 125.f, W.Color, false, WI);                                                                           // sparks off the chain
	}
}

void AQ3Player::Explode(const FVector& At, int32 WI, AActor* Direct)
{
	AQ3GameMode* GM = AQ3GameMode::Get(GetWorld());
	const bool bBomber = Cls == 3 && GM && GM->bTeam;
	const FQ3Weapon& W = Q3Weapons::Get(WI);
	const float R = W.Splash * 100.f;
	Q3Sfx::Play(GetWorld(), Q3Sfx::Explosion, At, 1.f);
	Q3Fx::Blast(GetWorld(), At, R * .6f, W.Color, .45f);
	for (TActorIterator<AQ3SecretWall> It(GetWorld()); It; ++It) if (FVector::Dist(It->GetActorLocation(), At) < R + 200.f) It->Crack(60.f);
	Q3Combat::Splash(GetWorld(), At, WI, this, this, bBomber ? 1.35f : 1.f, bBomber ? 1.3f : 1.f);
	// rocket jump: the blast throws you, and hurts a little
	const float D = FVector::Dist(GetActorLocation(), At);
	if (D < R * .85f && !bDead)
	{
		const float F = 1.f - D / (R * .85f);
		FVector Dir = (GetActorLocation() - At).GetSafeNormal(); if (Dir.Z < .15f) Dir.Z = .15f;
		const FVector V = Dir.GetSafeNormal() * 1500.f * F;
		if (IsLocallyControlled()) LaunchCharacter(V, true, true); else ClientLaunch(V);
		FDamageEvent SelfHit; TakeDamage(W.SplashDmg * .25f * F, SelfHit, nullptr, this);
	}
}

bool AQ3Player::GiveItem(TCHAR C)
{
	const bool Ok = GiveItemInner(C);
	if (Ok) { const int32 Snd = C == TEXT('H') ? Q3Sfx::PickHealth : C == TEXT('A') ? Q3Sfx::PickAmmo : (C >= TEXT('a') && C <= TEXT('g')) ? Q3Sfx::PickArmor : Q3Sfx::Pickup; if (IsLocallyControlled()) Q3Sfx::Play2D(GetWorld(), Snd, .7f); else ClientSfx(Snd, .7f); }
	return Ok;
}

bool AQ3Player::GiveItemInner(TCHAR C)
{
	if (C == TEXT('k'))
	{
		if (bHasKey) return false;
		bHasKey = true;
		if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->Say(TEXT("GOLD KEY"));
		return true;
	}
	if (C == TEXT('H')) { if (Health >= MaxHealth) return false; Health = FMath::Min(MaxHealth, Health + 25.f); return true; }
	if (C == TEXT('A'))
	{
		bool Any = false;
		for (int32 i = 0; i < 10; i++) if (bHas[i] && i != 7 && Ammo[i] < Q3Weapons::Get(i).MaxAmmo) { Ammo[i] = FMath::Min(Q3Weapons::Get(i).MaxAmmo, Ammo[i] + Q3Weapons::Get(i).BoxAmmo); Any = true; }
		return Any;
	}
	if (C == TEXT('Q'))                                                              // the Dragon Heart: more life until you die
	{
		MaxHealth = FMath::Max(MaxHealth, 150.f); Health = FMath::Max(Health, MaxHealth);
		if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->Say(TEXT("DRAGON HEART  -  maximum health 150"));
		return true;
	}
	if (C == TEXT('M')) { if (Health >= 200.f) return false; Health = FMath::Min(200.f, Health + 100.f); return true; }        // mega health goes over the maximum
	if (C == TEXT('N'))                                                              // ammunition cache: every gun you carry, filled
	{
		bool Any = false;
		for (int32 i = 0; i < 10; i++) if (bHas[i] && i != 7 && Ammo[i] < Q3Weapons::Get(i).MaxAmmo) { Ammo[i] = Q3Weapons::Get(i).MaxAmmo; Any = true; }
		return Any;
	}
	if (C >= TEXT('a') && C <= TEXT('g'))
	{
		const int32 T = C - TEXT('a');
		if (Q3Armors::Get(T).Points <= Armor) return false;                       // a better armor is worn already
		ArmorTier = T; Armor = (float)Q3Armors::Get(T).Points;
		if (C == TEXT('g')) if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->Say(TEXT("DRAGON ARMOR"));
		return true;
	}
	if (C >= TEXT('1') && C <= TEXT('9'))
	{
		const int32 I = C - TEXT('0');
		const bool New = !bHas[I];
		if (!New && Ammo[I] >= Q3Weapons::Get(I).MaxAmmo) return false;
		bHas[I] = true; Ammo[I] = FMath::Min(Q3Weapons::Get(I).MaxAmmo, Ammo[I] + FMath::Max(1, Q3Weapons::Get(I).PickupAmmo));
		if (New) { Cur = I; OnRep_Cur(); }
		return true;
	}
	return false;
}

float AQ3Player::TakeDamage(float D, const FDamageEvent& Ev, AController* By, AActor* Causer)
{
	static const bool bGod = FParse::Param(FCommandLine::Get(), TEXT("god"));
	if (AQ3GameMode* Gm = AQ3GameMode::Get(GetWorld())) if (Gm->bUnity) return 0.f;      // the Unity host does the damage
	if (!HasAuthority() || bDead || D <= 0.f || bGod) return 0.f;
	if (Causer && Causer != this && !Q3Combat::CanHurt(Causer, this)) return 0.f;
	const float Soak = ArmorTier >= 0 ? FMath::Min(Armor, D * Q3Armors::Get(ArmorTier).Absorb) : 0.f;
	if (IsLocallyControlled()) { DamageT = .35f; Q3Sfx::Play2D(GetWorld(), Q3Sfx::Hurt, .8f); Q3Fx::LocalShake(GetActorLocation(), GetActorLocation(), FMath::Clamp(D * .5f, 4.f, 20.f)); } else ClientHurt();
	Armor -= Soak; if (Armor <= 0.5f) { Armor = 0.f; ArmorTier = -1; } Health -= (D - Soak);
	if (Causer && Causer != this && Cast<AQ3Player>(Causer)) Q3Fx::Blood(GetWorld(), GetActorLocation(), FVector::UpVector, 4, 260.f);
	if (Health <= 0.f) Die(Causer);
	return D;
}

void AQ3Player::Die(AActor* Killer)
{
	if (Stance != 0) SetStance(0);
	Health = 0.f; bDead = true; bFiring = false; bWantCloak = false; bCloak = false;
	++Deaths;
	GetCharacterMovement()->DisableMovement();
	Cam->SetRelativeLocation(FVector(0.f, 0.f, -55.f));
	if (Cast<AQ3Player>(Killer) && Killer != this) Q3Fx::Gibs(GetWorld(), GetActorLocation(), FLinearColor(.5f, .02f, .02f), .5f);
	if (AQ3GameMode* GM = AQ3GameMode::Get(GetWorld())) GM->OnPlayerDied(this, Killer);
}

// ------------------------------------------------------------------ sitting (Z) and lying prone (X): the feet stay put, the capsule and the eye shrink

void AQ3Player::SetStance(int32 S)
{
	S = FMath::Clamp(S, 0, 2);
	UCapsuleComponent* C = GetCapsuleComponent();
	const float OldHH = C->GetScaledCapsuleHalfHeight();
	C->SetCapsuleSize(StR[S], StHH[S]);
	AddActorWorldOffset(FVector(0, 0, StHH[S] - OldHH), false);
	Cam->SetRelativeLocation(FVector(0.f, 0.f, StEye[S] - StHH[S]));
	Stance = S; AppliedStance = S;
}

bool AQ3Player::RoomFor(int32 S) const
{
	const float Feet = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Room), false, this);
	const FVector Centre(GetActorLocation().X, GetActorLocation().Y, Feet + StHH[S] + 8.f);
	return !GetWorld()->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(StR[S] - 3.f, StHH[S] - 10.f), P);
}

// Auto aim: the shot is pulled toward the enemy nearest the crosshair (inside a small cone, in clear view). Options > Aiming sets the strength.
FVector AQ3Player::AimDir(const FVector& Fwd) const
{
	const float K = AimK;
	if (K <= .01f) return Fwd;
	const FVector Eye = EyePos();
	const float Cone = 3.f + 12.f * K; float Best = Cone; FVector BestDir = Fwd;
	FCollisionQueryParams P(SCENE_QUERY_STAT(Q3Aim), true, this);
	for (TActorIterator<AQ3Enemy> It(GetWorld()); It; ++It)
	{
		AQ3Enemy* E = *It; if (E->bDead) continue;
		const FVector V = E->GetActorLocation() - Eye; const float D = V.Size();
		if (D < 120.f || D > 7000.f) continue;
		const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Fwd, V / D), -1.f, 1.f)));
		if (Ang >= Best) continue;
		FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, Eye, E->GetActorLocation(), ECC_Visibility, P) && H.GetActor() != E) continue;
		Best = Ang; BestDir = V / D;
	}
	if (Best >= Cone) return Fwd;
	return (Fwd + (BestDir - Fwd) * K).GetSafeNormal();
}

void AQ3Player::Select(int32 I)
{
	if (I < 0 || I >= 10 || !bHas[I] || I == Cur) return;
	Cur = I; Cool = FMath::Max(Cool, .15f); OnRep_Cur();
	if (IsLocallyControlled() && GetWorld() && GetWorld()->GetTimeSeconds() > 2.f) Q3Sfx::Play2D(GetWorld(), Q3Sfx::Switch, .5f);
	if (!HasAuthority()) ServerSelect(I);
}

void AQ3Player::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (GetWorld() && GetWorld()->GetTimeSeconds() > 2.f && !bDead) { if (IsLocallyControlled()) Q3Sfx::Play2D(GetWorld(), Q3Sfx::Land, .5f); else Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::Land, GetActorLocation(), .5f); }
}
void AQ3Player::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	if (IsLocallyControlled()) Q3Sfx::Play2D(GetWorld(), Q3Sfx::Jump, .45f); else Q3Sfx::LocalPlay(GetWorld(), Q3Sfx::Jump, GetActorLocation(), .45f);
}

float AQ3Player::FeetZ() const { return GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
