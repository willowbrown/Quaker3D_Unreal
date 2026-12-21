#include "Q3UnityLink.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "HAL/PlatformTime.h"

namespace
{
	constexpr uint8 Magic = 0x51;
	enum EMsg : uint8 { Join = 1, Input = 2, Fire = 3, Leave = 4, Choose = 5, Welcome = 10, Snapshot = 11, Shot = 12, Full = 13 };

	// reads what .NET's BinaryWriter wrote
	struct FReader
	{
		const uint8* P; int32 N, I = 0; bool bBad = false;
		FReader(const uint8* D, int32 Len) : P(D), N(Len) {}
		bool Has(int32 K) { if (I + K > N) { bBad = true; return false; } return true; }
		uint8 U8() { if (!Has(1)) return 0; return P[I++]; }
		int32 S8() { return (int8)U8(); }
		int32 S16() { if (!Has(2)) return 0; const int16 V = (int16)(P[I] | (P[I + 1] << 8)); I += 2; return V; }
		uint16 U16() { if (!Has(2)) return 0; const uint16 V = (uint16)(P[I] | (P[I + 1] << 8)); I += 2; return V; }
		float F() { if (!Has(4)) return 0.f; float V; FMemory::Memcpy(&V, P + I, 4); I += 4; return V; }
		bool B() { return U8() != 0; }
		FVector Vec() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }
		FString Str()
		{
			int32 Len = 0, Shift = 0; for (;;) { const uint8 B = U8(); if (bBad) return FString(); Len |= (B & 0x7F) << Shift; if (!(B & 0x80)) break; Shift += 7; if (Shift > 28) { bBad = true; return FString(); } }
			if (!Has(Len)) return FString();
			FString S = FString(FUTF8ToTCHAR((const ANSICHAR*)(P + I), Len)); I += Len; return S;
		}
	};
}

void FQ3UnityLink::Begin(uint8 Msg) { Out.Reset(); Out.Add(Magic); Out.Add(Msg); }
void FQ3UnityLink::WriteVec(const FVector& V) { const float F[3] = { (float)V.X, (float)V.Y, (float)V.Z }; Out.Append((const uint8*)F, 12); }
void FQ3UnityLink::WriteString(const FString& S)
{
	const FTCHARToUTF8 U(*S); int32 Len = U.Length();
	do { uint8 B = Len & 0x7F; Len >>= 7; if (Len) B |= 0x80; Out.Add(B); } while (Len);
	Out.Append((const uint8*)U.Get(), U.Length());
}
void FQ3UnityLink::SendBuf()
{
	if (!Sock || !Server.IsValid()) return;
	int32 Sent = 0; Sock->SendTo(Out.GetData(), Out.Num(), Sent, *Server);
}

bool FQ3UnityLink::Open(const FString& Address, const FString& Name, const FString& Look)
{
	Close(false);
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS) { State = EState::Failed; Status = TEXT("No network available."); return false; }
	FString A = Address; A.TrimStartAndEndInline();
	int32 Port = 7777; FString Host = A; int32 C;
	if (A.FindLastChar(TEXT(':'), C) && A.Find(TEXT(":")) == C) { Port = FCString::Atoi(*A.Mid(C + 1)); Host = A.Left(C); }
	TSharedRef<FInternetAddr> Addr = SS->CreateInternetAddr(); bool bOk = false; Addr->SetIp(*Host, bOk);
	if (!bOk)
	{
		TSharedPtr<FInternetAddr> R = SS->GetAddressFromString(Host);
		if (R.IsValid() && R->IsValid()) { Addr = R.ToSharedRef(); bOk = true; }
	}
	if (!bOk) { State = EState::Failed; Status = FString::Printf(TEXT("Bad address: %s"), *Host); return false; }
	Addr->SetPort(Port); Server = Addr;
	Sock = SS->CreateSocket(NAME_DGram, TEXT("q3unity"), false);
	if (!Sock) { State = EState::Failed; Status = TEXT("Could not open a network socket."); return false; }
	Sock->SetNonBlocking(true);
	TSharedRef<FInternetAddr> Any = SS->CreateInternetAddr(); Any->SetAnyAddress(); Any->SetPort(0); Sock->Bind(*Any);
	JoinText = Name + TEXT("\u001f") + Look; JoinStart = FPlatformTime::Seconds(); NextJoin = 0.0; LocalId = -1; bNewSnap = false; Shots.Reset();
	State = EState::Connecting; Status = FString::Printf(TEXT("Connecting to %s ..."), *Server->ToString(true));
	return true;
}

void FQ3UnityLink::Close(bool bSayGoodbye)
{
	if (Sock)
	{
		if (bSayGoodbye && State == EState::Joined) { Begin(Leave); SendBuf(); }
		Sock->Close(); if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) SS->DestroySocket(Sock); Sock = nullptr;
	}
	if (State != EState::Failed) State = EState::Idle;
}

void FQ3UnityLink::Pump()
{
	if (!Sock) return;
	const double Now = FPlatformTime::Seconds();
	if (State == EState::Connecting)
	{
		if (Now >= NextJoin) { NextJoin = Now + .5; Begin(Join); WriteString(JoinText); SendBuf(); }
		if (Now - JoinStart > 8.0) { Close(false); State = EState::Failed; Status = TEXT("Could not connect (no reply). Check the IP and that the host has UDP 7777 open."); return; }
	}
	uint32 Size = 0; static uint8 Buf[65536];
	while (Sock && Sock->HasPendingData(Size))
	{
		int32 Read = 0; if (!Sock->Recv(Buf, sizeof(Buf), Read) || Read < 2) break;
		Handle(Buf, Read);
	}
	if (State == EState::Joined && Now - LastRecv > 8.0) { Close(false); State = EState::Failed; Status = TEXT("Connection lost."); }
}

void FQ3UnityLink::Handle(const uint8* D, int32 N)
{
	if (D[0] != Magic) return;
	FReader R(D + 2, N - 2);
	switch (D[1])
	{
	case Welcome:
		if (State != EState::Connecting) break;
		LocalId = R.U8(); Mode = R.U8(); Level = R.U8(); Difficulty = R.U8();
		if (R.bBad) break;
		State = EState::Joined; LastRecv = FPlatformTime::Seconds(); Status = TEXT("Joined.");
		break;
	case Full: Close(false); State = EState::Failed; Status = TEXT("The server is full."); break;
	case Snapshot:
	{
		if (State != EState::Joined) break;
		FUSnap S;
		S.Level = R.U8(); S.Phase = R.U8(); S.Winner = R.S8(); S.PhaseLeft = R.F();
		S.Score[0] = R.U8(); S.Score[1] = R.U8(); S.CapLimit = R.U8(); S.MatchLeft = R.F();
		for (int32 f = 0; f < 2; f++) { S.FlagState[f] = R.U8(); S.FlagCarrier[f] = R.S8(); S.FlagPos[f] = R.Vec(); }
		S.Event = R.Str();
		const int32 Count = R.U8();
		for (int32 i = 0; i < Count && !R.bBad; i++)
		{
			FUPlayer P; P.Id = R.U8();
			const FString NL = R.Str(); FString L; if (!NL.Split(TEXT("\u001f"), &P.Name, &L)) P.Name = NL; P.Look = L;
			P.Pos = R.Vec(); P.Yaw = R.F(); P.Pitch = R.F(); P.Hp = R.S16(); P.Kills = R.S16(); P.Deaths = R.S16();
			const int32 AliveByte = R.U8(); P.bAlive = (AliveByte & 1) != 0; P.Stance = FMath::Min(2, (AliveByte >> 1) & 3); P.Seq = R.U8(); P.RespawnIn = R.U8();
			const int32 TC = R.U8(); P.Team = TC & 1; P.Cls = (TC >> 1) & 15; P.bFlag = (TC & 32) != 0; P.bUnseen = (TC & 64) != 0; P.bBot = (TC & 128) != 0;
			P.Owned = R.U16(); for (int32 k = 0; k < 10; k++) if ((P.Owned >> k) & 1) P.Ammo[k] = R.S16();
			P.Armor = R.S16(); P.ArmorTier = R.S8();
			if (!R.bBad) S.Players.Add(P);
		}
		const int32 NEn = R.U8();
		for (int32 i = 0; i < NEn && !R.bBad; i++) { FUSnap::FEnemy E; E.bAlive = R.B(); E.Pos = R.Vec(); E.Yaw = R.F(); E.Pct = R.U8(); S.Enemies.Add(E); }
		const int32 NPk = R.U8(); for (int32 i = 0; i < NPk && !R.bBad; i++) S.PickupOn.Add(R.B() ? 1 : 0);
		const int32 NDr = R.U8(); for (int32 i = 0; i < NDr && !R.bBad; i++) S.Drops.Add(R.S16());
		if (R.bBad) break;                                                                // a damaged packet: keep the last good picture
		Snap = MoveTemp(S); bNewSnap = true; LastRecv = FPlatformTime::Seconds();
		break;
	}
	case Shot:
	{
		if (State != EState::Joined) break;
		FUShot S; S.Who = R.U8(); S.From = R.Vec(); S.To = R.Vec(); S.bHit = R.B(); S.Weapon = R.U8();
		if (!R.bBad && Shots.Num() < 200) Shots.Add(S);
		break;
	}
	}
}

void FQ3UnityLink::SendInput(const FVector& UPos, float UYaw, float UPitch, bool bCloak, int32 Stance)
{
	const double Now = FPlatformTime::Seconds(); if (State != EState::Joined || Now < NextInput) return; NextInput = Now + .05;
	Begin(Input); WriteVec(UPos); Out.Append((const uint8*)&UYaw, 4); Out.Append((const uint8*)&UPitch, 4);
	Out.Add((uint8)((bCloak ? 1 : 0) | (FMath::Clamp(Stance, 0, 2) << 1))); SendBuf();
}
void FQ3UnityLink::SendFire(const FVector& UDir, int32 Weapon) { if (State != EState::Joined) return; Begin(Fire); WriteVec(UDir); Out.Add((uint8)Weapon); SendBuf(); }
void FQ3UnityLink::SendChoose(int32 Cls, int32 Team) { if (State != EState::Joined) return; Begin(Choose); Out.Add((uint8)Cls); Out.Add((uint8)Team); SendBuf(); }
