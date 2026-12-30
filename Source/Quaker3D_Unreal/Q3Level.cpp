#include "Q3Level.h"
#include "Q3NetRandom.h"

namespace Q3Levels
{
	const TCHAR* const Names[Count] =
	{
		TEXT("Entry Hall"), TEXT("The Cellars"), TEXT("Rusty Works"), TEXT("Warden's Keep  [BOSS]"),
		TEXT("Frozen Vaults"), TEXT("Toxic Sewers"), TEXT("Ember Foundry"), TEXT("Iron Citadel  [BOSS]"),
		TEXT("Shadow Maze"), TEXT("Crimson Halls"), TEXT("Void Gate"), TEXT("The Overlord  [BOSS]"),
		TEXT("Violet Crypt"), TEXT("Bone Ossuary"), TEXT("Sunken Temple"), TEXT("Gargoyle Keep  [BOSS]"),
		TEXT("Blood Aqueduct"), TEXT("Frostbitten Mines"), TEXT("Haunted Armory"), TEXT("Doom Spire  [BOSS]"),
		TEXT("Nightmare Warren"), TEXT("Black Cathedral"), TEXT("Abyssal Gate"), TEXT("The Dread Emperor  [FINAL BOSS]")
	};

	namespace
	{
		struct FRoom
		{
			int32 X, Y, W, H;
			int32 XMax() const { return X + W; }
			int32 YMax() const { return Y + H; }
			int32 CX() const { return X + W / 2; }
			int32 CY() const { return Y + H / 2; }
			bool Has(int32 PX, int32 PY) const { return PX >= X && PX < XMax() && PY >= Y && PY < YMax(); }
		};
		bool Overlaps(const FRoom& R, const FRoom& O) { return R.X - 1 < O.XMax() && R.XMax() + 1 > O.X && R.Y - 1 < O.YMax() && R.YMax() + 1 > O.Y; }
	}

	FQ3Level GenerateImpl(int32 Level, int32 Diff, bool bCompat, bool bPvp)
	{
		FGenRand Rng(Level * 7919 + 13, bCompat);
		const int32 S = 21 + 2 * ((FMath::Min(Level, 17) * 9) / 11);                   // 21 .. 47 cells, always odd
		FQ3Level Out; Out.Size = S; Out.Level = Level; Out.G.Init(TEXT('#'), S * S);

		TArray<FRoom> Rooms;
		const int32 Target = 7 + FMath::Min(Level, 17) / 2;
		for (int32 T = 0; T < 300 && Rooms.Num() < Target; T++)
		{
			const int32 W = Rng.Range(3, 7), H = Rng.Range(3, 7);
			const int32 X = Rng.Range(1, S - W - 1), Y = Rng.Range(1, S - H - 1);
			FRoom R{ X, Y, W, H }; bool Bad = false;
			for (const FRoom& O : Rooms) if (Overlaps(R, O)) { Bad = true; break; }
			if (!Bad) Rooms.Add(R);
		}
		if (Rooms.Num() < 3)
		{
			Rooms.Reset();
			Rooms.Add({ 2, 2, 5, 5 }); Rooms.Add({ S - 8, 2, 5, 5 }); Rooms.Add({ S / 2 - 2, S - 8, 5, 5 });
		}
		for (const FRoom& R : Rooms)
			for (int32 X = R.X; X < R.XMax(); X++) for (int32 Y = R.Y; Y < R.YMax(); Y++) Out.Set(X, Y, TEXT('.'));

		auto H = [&](int32 X0, int32 X1, int32 Y) { for (int32 X = FMath::Min(X0, X1); X <= FMath::Max(X0, X1); X++) Out.Set(X, Y, TEXT('.')); };
		auto V = [&](int32 Y0, int32 Y1, int32 X) { for (int32 Y = FMath::Min(Y0, Y1); Y <= FMath::Max(Y0, Y1); Y++) Out.Set(X, Y, TEXT('.')); };
		auto Corridor = [&](const FRoom& A, const FRoom& B)
		{
			if (Rng.RandHelper(2) == 0) { H(A.CX(), B.CX(), A.CY()); V(A.CY(), B.CY(), B.CX()); }
			else { V(A.CY(), B.CY(), A.CX()); H(A.CX(), B.CX(), B.CY()); }
		};
		const int32 N = Rooms.Num();
		for (int32 i = 1; i < N; i++) Corridor(Rooms[i - 1], Rooms[i]);
		for (int32 i = 0; i < N / 3; i++)                                                                  // loops
		{
			if (bCompat) { const int32 A = Rng.RandHelper(N); const int32 B = Rng.RandHelper(N); Corridor(Rooms[A], Rooms[B]); }      // C# draws the first one first
			else Corridor(Rooms[Rng.RandHelper(N)], Rooms[Rng.RandHelper(N)]);
		}

		// ---- connectors: a staircase (3 cells) and a ramp (5 cells, gentler). Each is a straight run with an approach cell before it and a landing room beyond.
		static const int32 DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
		TArray<FQ3Link> Links; TSet<FIntPoint> Used;
		// True when, walking from the start room (stairs are not walkable here), every room and the foot of the stairs at (AX,AY) can be reached.
		auto LowerConnected = [&](int32 AX, int32 AY) -> bool
		{
			TArray<bool> Seen; Seen.Init(false, S * S); TArray<int32> Q;
			Seen[Rooms[0].CY() * S + Rooms[0].CX()] = true; Q.Add(Rooms[0].CY() * S + Rooms[0].CX());
			for (int32 Hd = 0; Hd < Q.Num(); Hd++)
			{
				const int32 CX = Q[Hd] % S, CY = Q[Hd] / S;
				for (int32 K = 0; K < 4; K++)
				{
					const int32 NX = CX + DX[K], NY = CY + DY[K];
					if (NX < 0 || NY < 0 || NX >= S || NY >= S || Seen[NY * S + NX] || !Out.Walkable(NX, NY)) continue;
					Seen[NY * S + NX] = true; Q.Add(NY * S + NX);
				}
			}
			if (!Seen[AY * S + AX]) return false;
			for (int32 X = 0; X < S; X++) for (int32 Y = 0; Y < S; Y++) if (Out.Walkable(X, Y) && !Seen[Y * S + X]) return false;   // no pocket may be cut off
			return true;
		};
		for (int32 Li = 0; Li < 2; Li++)
		{
			const int32 Len = Li == 0 ? 3 : 5;
			TArray<FIntVector> Cands;
			for (int32 X = 2; X < S - 2; X++)
				for (int32 Y = 2; Y < S - 2; Y++)
					for (int32 K = 0; K < 4; K++)
					{
						const int32 dx = DX[K], dy = DY[K], px = -dy, py = dx;
						const int32 ex = X + (Len + 2) * dx, ey = Y + (Len + 2) * dy;
						if (ex - px < 1 || ex + px < 1 || ex - px > S - 2 || ex + px > S - 2 || ey - py < 1 || ey + py < 1 || ey - py > S - 2 || ey + py > S - 2 || ex < 1 || ey < 1 || ex > S - 2 || ey > S - 2) continue;
						if (Out.At(X - dx, Y - dy) != TEXT('.')) continue;
						bool Ok = true;
						for (int32 i = 0; i < Len && Ok; i++) { const int32 cx = X + i * dx, cy = Y + i * dy; if (Out.At(cx, cy) != TEXT('.') || Rooms[0].Has(cx, cy)) Ok = false; }
						if (!Ok) continue;
						for (int32 i = -1; i <= Len + 2 && Ok; i++) for (int32 l = -1; l <= 1; l++) if (Used.Contains(FIntPoint(X + i * dx + l * px, Y + i * dy + l * py))) Ok = false;
						if (Ok) Cands.Add(FIntVector(X, Y, K));
					}
			if (Cands.Num() == 0) continue;
			for (int32 Tries = 0; Tries < 60 && Cands.Num() > 0; Tries++)
			{
				const int32 Ci = Rng.RandHelper(Cands.Num()); const FIntVector C = Cands[Ci]; Cands.RemoveAt(Ci);
				const int32 ddx = DX[C.Z], ddy = DY[C.Z];
				for (int32 i = 0; i < Len; i++) Out.Set(C.X + i * ddx, C.Y + i * ddy, TEXT('='));
				if (!LowerConnected(C.X - ddx, C.Y - ddy))                          // the stairs would cut the ground floor in two: try another spot
				{
					for (int32 i = 0; i < Len; i++) Out.Set(C.X + i * ddx, C.Y + i * ddy, TEXT('.'));
					continue;
				}
				FQ3Link Lk; Lk.X = C.X; Lk.Z = C.Y; Lk.DX = ddx; Lk.DZ = ddy; Lk.Len = Len; Lk.bRamp = Li == 1; Links.Add(Lk);
				for (int32 i = -1; i <= Len + 2; i++) for (int32 l = -1; l <= 1; l++) Used.Add(FIntPoint(C.X + i * ddx - l * ddy, C.Y + i * ddy + l * ddx));
				break;
			}
		}
		const bool bHasStairs = Links.Num() > 0;

		auto Put = [&](const FRoom& R, TCHAR C)
		{
			for (int32 K = 0; K < 30; K++)
			{
				const int32 X = Rng.Range(R.X, R.XMax()), Y = Rng.Range(R.Y, R.YMax());
				if (Out.At(X, Y) == TEXT('.')) { Out.Set(X, Y, C); return; }
			}
		};

		const FRoom& Start = Rooms[0];
		Out.Set(Start.CX(), Start.CY(), TEXT('P'));
		if (bCompat)                                                                                 // the Unity generator also draws spawn points (they only matter here because they use up random numbers)
		{
			if (bPvp) for (const FRoom& R : Rooms) { Put(R, TEXT('S')); if (R.W * R.H > 20) Put(R, TEXT('S')); }
			else { Put(Rooms[0], TEXT('S')); Put(Rooms[0], TEXT('S')); }
		}
		const int32 Items = FMath::Max(1, 2 + Level / 3 + (bPvp ? 2 : Q3Levels::PickupBonus(Diff)));
		for (int32 i = 0; i < Items; i++) { Put(Rooms[Rng.RandHelper(N)], TEXT('H')); Put(Rooms[Rng.RandHelper(N)], TEXT('A')); }
		for (int32 i = 0; i < Items / 2 + 2; i++) Put(Rooms[Rng.RandHelper(N)], TEXT('H'));

		// weapons: the shotgun from level 1, then a new one every two levels. The newest weapon and armor wait on the upper floor when there is one.
		int32 MaxW = 0;
		if (bPvp) MaxW = 5; else for (int32 K = 1; K <= 5; K++) if (Level >= (K - 1) * 2) MaxW = K;
		int32 UpW = 0, UpA = -1; bool UpFlame = false;
		for (int32 K = 1; K <= MaxW; K++)
		{
			if (bHasStairs && K == MaxW && (bPvp || MaxW >= 2)) { UpW = K; continue; }
			Put(Rooms[Rng.RandHelper(N)], (TCHAR)(TEXT('0') + K));
		}
		if (bPvp || Level >= 4) { if (bHasStairs) UpFlame = true; else Put(Rooms[Rng.RandHelper(N)], TEXT('6')); }     // flamethrower
		if (bPvp || Level >= 5) Put(Rooms[Rng.RandHelper(N)], TEXT('8'));          // minigun
		if (bPvp || Level >= 7) Put(Rooms[Rng.RandHelper(N)], TEXT('9'));          // lightning gun
		Put(Rooms[Rng.RandHelper(N)], TEXT('7'));                           // chainsaw, on every map
		int32 MaxT = 0;
		if (bPvp) MaxT = 5; else for (int32 K = 0; K < 6; K++) if (Level >= K * 2) MaxT = K;
		for (int32 K = bPvp ? 0 : FMath::Max(0, MaxT - 1); K <= MaxT; K++)
		{
			if (bHasStairs && K == MaxT && MaxT >= 1) { UpA = K; continue; }
			Put(Rooms[Rng.RandHelper(N)], (TCHAR)(TEXT('a') + K));
		}
		{                                                                                  // a second helping, the same in the Unity game: twice the armor lying around
			for (int32 K2 = bPvp ? 0 : FMath::Max(0, MaxT - 1); K2 <= MaxT; K2++) if (!(bHasStairs && K2 == MaxT && MaxT >= 1)) Put(Rooms[Rng.RandHelper(N)], (TCHAR)(TEXT('a') + K2)); }

		auto Rnd = [&](float V) { return bCompat ? (int32)FMath::RoundHalfToEven(V) : FMath::RoundToInt(V); };      // .NET rounds halves to even
		int32 NE = 0, UpEnemies = 0;
		if (!bPvp)
		{
		int32 Base = IsBoss(Level) ? 3 + FMath::Min(Level, 16) / 2 : 4 + FMath::Min(Level, 16);
		if (Level < 6) Base = (Rnd(Base * 1.8f) + 3) * 2; else Base = Rnd(Base * 2.f) + 6;
		NE = FMath::Max(2, Rnd(Base * CountMul(Diff)));
		for (int32 K = 0; K < NE; K++) Put(Rooms[1 + K % (N - 1)], TEXT('E'));
		if (IsBoss(Level)) Put(Rooms[N - 1], TEXT('B'));
		UpEnemies = bHasStairs ? FMath::Max(2, Rnd((2 + FMath::Min(Level, 16) / 2) * (Level < 6 ? 4.f : 1.f) * CountMul(Diff))) : 0;
		}

		// secrets and the locked vault are carved last, once everything else is placed (run for levels with and without an upper floor)
		auto Extras = [&]()
		{
		// ---- secrets: a sealed one-cell alcove behind a cracked wall, holding armor, health or ammo (one from level 2, two from level 9)
		{
			struct FCand { int32 X, Y, DX, DY; };
			TArray<FCand> Cands;
			static const int32 Dx[4] = { 1, -1, 0, 0 }, Dy[4] = { 0, 0, 1, -1 };
			auto Rock = [&](int32 X, int32 Y) { return X >= 2 && Y >= 2 && X < S - 2 && Y < S - 2 && Out.At(X, Y) == TEXT('#') && Out.UAt(X, Y) != TEXT('w'); };
			for (int32 Y = 2; Y < S - 2; Y++) for (int32 X = 2; X < S - 2; X++)
			{
				if (Out.At(X, Y) != TEXT('.')) continue;
				for (int32 D = 0; D < 4; D++)
				{
					const int32 WX = X + Dx[D], WY = Y + Dy[D], PX = X + 2 * Dx[D], PY = Y + 2 * Dy[D], QX = Dy[D] != 0 ? 1 : 0, QY = Dx[D] != 0 ? 1 : 0;
					if (!Rock(WX, WY) || !Rock(WX + QX, WY + QY) || !Rock(WX - QX, WY - QY)) continue;
					bool bOk = true;
					for (int32 A = -1; A <= 1 && bOk; A++) for (int32 B = 0; B <= 1; B++) if (!Rock(PX + A * QX + B * Dx[D], PY + A * QY + B * Dy[D])) { bOk = false; break; }
					if (bOk) Cands.Add({ X, Y, Dx[D], Dy[D] });
				}
			}
			const int32 NSecrets = bCompat ? 0 : Level >= 9 ? 2 : Level >= 2 ? 1 : 0;       // the Unity game has no secrets
			// a secret is worth finding: armor a grade better than any lying about, a gun ahead of its time, mega health and an ammunition cache
			const TCHAR BetterArmor = (TCHAR)(TEXT('a') + FMath::Min(MaxT + 1, 5));
			const TCHAR BetterGun[2] = { MaxW < 5 ? (TCHAR)(TEXT('1') + MaxW) : TEXT('5'), MaxW < 4 ? (TCHAR)(TEXT('2') + MaxW) : TEXT('9') };
			for (int32 K = 0; K < NSecrets && Cands.Num() > 0; K++)
			{
				const int32 Pick = Rng.RandHelper(Cands.Num()); const FCand C = Cands[Pick];
				Out.SecretWalls.Add(FIntPoint(C.X + C.DX, C.Y + C.DY));
				const int32 AX = C.X + 2 * C.DX, AY = C.Y + 2 * C.DY;
				Out.Set(AX, AY, BetterArmor);
				Out.Loot.Add({ AX, AY, BetterGun[K], 110.f, 0.f });
				Out.Loot.Add({ AX, AY, TEXT('M'), -110.f, 0.f });
				Out.Loot.Add({ AX, AY, TEXT('N'), 0.f, 110.f });
				Cands.RemoveAll([&](const FCand& O) { return FMath::Abs(O.X - C.X) + FMath::Abs(O.Y - C.Y) < 8; });      // keep them well apart
			}
		}
		// ---- a locked vault from level 5: an iron door in a room wall, two cells of prizes behind it, and the gold key lying in another room
		if (Level >= 4 && !bPvp)
		{
			struct FCand2 { int32 X, Y, DX, DY; };
			TArray<FCand2> Cands;
			static const int32 Dx[4] = { 1, -1, 0, 0 }, Dy[4] = { 0, 0, 1, -1 };
			auto Rock = [&](int32 X, int32 Y) { return X >= 2 && Y >= 2 && X < S - 2 && Y < S - 2 && Out.At(X, Y) == TEXT('#') && Out.UAt(X, Y) != TEXT('w') && !Out.IsSecret(X, Y); };
			for (int32 Y = 2; Y < S - 2; Y++) for (int32 X = 2; X < S - 2; X++)
			{
				if (Out.At(X, Y) != TEXT('.')) continue;
				for (int32 D = 0; D < 4; D++)
				{
					const int32 QX = Dy[D] != 0 ? 1 : 0, QY = Dx[D] != 0 ? 1 : 0;
					const int32 WX = X + Dx[D], WY = Y + Dy[D];
					if (!Rock(WX, WY) || !Rock(WX + QX, WY + QY) || !Rock(WX - QX, WY - QY)) continue;
					bool bOk = true;
					for (int32 Dp = 2; Dp <= 4 && bOk; Dp++) for (int32 A = -1; A <= 1; A++) if (!Rock(X + Dp * Dx[D] + A * QX, Y + Dp * Dy[D] + A * QY)) { bOk = false; break; }
					if (bOk) Cands.Add({ X, Y, Dx[D], Dy[D] });
				}
			}
			if (Cands.Num() > 0 && N > 2)
			{
				const FCand2 C = Cands[Rng.RandHelper(Cands.Num())];
				if (!bCompat) Out.DoorCells.Add(FIntPoint(C.X + C.DX, C.Y + C.DY));              // a Unity game has no vault door: the cell stays solid rock
				const TCHAR Gun = Level >= 7 ? TEXT('9') : TEXT('8');
				if (bCompat)
				{
					Out.Set(C.X + 2 * C.DX, C.Y + 2 * C.DY, (TCHAR)(TEXT('a') + MaxT));
					Out.Set(C.X + 3 * C.DX, C.Y + 3 * C.DY, Gun);
				}
				else
				{
					// the gold key's prize, found nowhere else: Dragon Armor and the Dragon Heart, with a strong gun and ammunition
					const int32 X1 = C.X + 2 * C.DX, Y1 = C.Y + 2 * C.DY, X2 = C.X + 3 * C.DX, Y2 = C.Y + 3 * C.DY;
					Out.Set(X1, Y1, TEXT('g'));
					Out.Set(X2, Y2, TEXT('Q'));
					Out.Loot.Add({ X1, Y1, TEXT('N'), 110.f * C.DY, 110.f * C.DX });
					Out.Loot.Add({ X2, Y2, Gun, 110.f * C.DY, 110.f * C.DX });
				}
				for (int32 Try = 0; Try < 20; Try++)
				{
					const int32 Ri = 1 + Rng.RandHelper(N - 1); const FRoom& R = Rooms[Ri];
					if (C.X >= R.X - 1 && C.X <= R.XMax() && C.Y >= R.Y - 1 && C.Y <= R.YMax()) continue;      // not the room with the door
					Put(R, TEXT('k')); break;
				}
			}
		}
		};
		if (!bHasStairs) { Extras(); return Out; }
		Out.bStairs = true; Out.Links = Links;

		// ---- upper floor: built around the landings so each stairwell has solid walls beside and behind it
		FGenRand R2(Level * 104729 + 31, bCompat);
		Out.U.Init(TEXT('#'), S * S);
		auto USet = [&](int32 X, int32 Y, TCHAR C) { Out.U[Y * S + X] = C; };
		TSet<FIntPoint> Forbid; TArray<FRoom> Rooms2; TArray<FIntPoint> Landings, Wells;
		for (const FQ3Link& L : Links)
		{
			const int32 ddx = L.DX, ddy = L.DZ, ppx = -ddy, ppy = ddx;
			Forbid.Add(FIntPoint(L.X - ddx, L.Z - ddy));
			for (int32 i = 0; i < L.Len; i++)
			{
				const int32 cx = L.X + i * ddx, cy = L.Z + i * ddy;
				Forbid.Add(FIntPoint(cx, cy)); Forbid.Add(FIntPoint(cx + ppx, cy + ppy)); Forbid.Add(FIntPoint(cx - ppx, cy - ppy));
				Wells.Add(FIntPoint(cx, cy));
			}
			const int32 lx = L.X + L.Len * ddx, ly = L.Z + L.Len * ddy; Landings.Add(FIntPoint(lx, ly));
			const int32 ex = lx + 2 * ddx, ey = ly + 2 * ddy;
			const int32 xa = FMath::Min(lx - ppx, ex + ppx), xb = FMath::Max(lx - ppx, ex + ppx), ya = FMath::Min(ly - ppy, ey + ppy), yb = FMath::Max(ly - ppy, ey + ppy);
			Rooms2.Add({ xa, ya, xb - xa + 1, yb - ya + 1 });
		}
		const int32 FirstExtra = Rooms2.Num(), Want = bPvp ? 5 : 3 + Level / 3;
		for (int32 T = 0; T < 400 && Rooms2.Num() < Want + FirstExtra; T++)
		{
			const int32 W = R2.Range(3, 7), Hh = R2.Range(3, 7);
			const int32 X = R2.Range(1, S - W - 1), Y = R2.Range(1, S - Hh - 1);
			FRoom R{ X, Y, W, Hh }; bool Bad = false;
			for (const FRoom& O : Rooms2) if (Overlaps(R, O)) { Bad = true; break; }
			if (!Bad) for (const FIntPoint& F : Forbid) if (R.Has(F.X, F.Y)) { Bad = true; break; }
			if (!Bad) Rooms2.Add(R);
		}
		for (const FRoom& R : Rooms2) for (int32 X = R.X; X < R.XMax(); X++) for (int32 Y = R.Y; Y < R.YMax(); Y++) USet(X, Y, TEXT('.'));
		auto Cor2 = [&](const FRoom& A, const FRoom& B)
		{
			const bool HFirst = R2.RandHelper(2) == 0;
			auto H2 = [&](int32 X0, int32 X1, int32 Y) { for (int32 X = FMath::Min(X0, X1); X <= FMath::Max(X0, X1); X++) USet(X, Y, TEXT('.')); };
			auto V2 = [&](int32 Y0, int32 Y1, int32 X) { for (int32 Y = FMath::Min(Y0, Y1); Y <= FMath::Max(Y0, Y1); Y++) USet(X, Y, TEXT('.')); };
			if (HFirst) { H2(A.CX(), B.CX(), A.CY()); V2(A.CY(), B.CY(), B.CX()); } else { V2(A.CY(), B.CY(), A.CX()); H2(A.CX(), B.CX(), B.CY()); }
		};
		for (int32 i = 1; i < Rooms2.Num(); i++) Cor2(Rooms2[i - 1], Rooms2[i]);
		for (int32 i = 0; i < Rooms2.Num() / 3; i++)
		{
			if (bCompat) { const int32 A = R2.RandHelper(Rooms2.Num()); const int32 B = R2.RandHelper(Rooms2.Num()); Cor2(Rooms2[A], Rooms2[B]); }
			else Cor2(Rooms2[R2.RandHelper(Rooms2.Num())], Rooms2[R2.RandHelper(Rooms2.Num())]);
		}
		for (const FIntPoint& F : Forbid) USet(F.X, F.Y, TEXT('#'));                    // solid walls round the stairwells
		// keep only what can be reached from the landings
		{
			TArray<bool> Seen; Seen.Init(false, S * S); TArray<int32> Q;
			for (const FIntPoint& L : Landings) { if (Out.U[L.Y * S + L.X] == TEXT('#')) USet(L.X, L.Y, TEXT('.')); Seen[L.Y * S + L.X] = true; Q.Add(L.Y * S + L.X); }
			for (int32 Hd = 0; Hd < Q.Num(); Hd++)
			{
				const int32 CX = Q[Hd] % S, CY = Q[Hd] / S;
				for (int32 K = 0; K < 4; K++)
				{
					const int32 NX = CX + DX[K], NY = CY + DY[K];
					if (NX < 0 || NY < 0 || NX >= S || NY >= S || Seen[NY * S + NX] || Out.U[NY * S + NX] == TEXT('#')) continue;
					Seen[NY * S + NX] = true; Q.Add(NY * S + NX);
				}
			}
			for (int32 X = 0; X < S; X++) for (int32 Y = 0; Y < S; Y++) if (!Seen[Y * S + X]) USet(X, Y, TEXT('#'));
		}
		for (const FIntPoint& Wv : Wells) USet(Wv.X, Wv.Y, TEXT('w'));

		const int32 NR = Rooms2.Num();
		auto Put2 = [&](int32 Ri, TCHAR C)
		{
			const FRoom& R = Rooms2[FMath::Clamp(Ri, 0, NR - 1)];
			for (int32 K = 0; K < 40; K++)
			{
				const int32 X = R2.Range(R.X, R.XMax()), Y = R2.Range(R.Y, R.YMax());
				if (Out.U[Y * S + X] == TEXT('.')) { USet(X, Y, C); return; }
			}
		};
		const int32 Span = FMath::Max(1, NR - 1);
		if (UpFlame) Put2(1 + R2.RandHelper(Span), TEXT('6'));
		if (UpW > 0) Put2(1 + R2.RandHelper(Span), (TCHAR)(TEXT('0') + UpW));
		if (UpA >= 0) Put2(1 + R2.RandHelper(Span), (TCHAR)(TEXT('a') + UpA));
		const int32 UpItems = FMath::Max(1, Items / 2 + 1);
		for (int32 i = 0; i < UpItems; i++) { Put2(1 + R2.RandHelper(Span), TEXT('H')); Put2(R2.RandHelper(NR), TEXT('A')); }
		for (int32 K = 0; K < UpEnemies; K++) Put2(NR > 1 ? 1 + K % (NR - 1) : 0, TEXT('E'));
		if (bPvp) for (int32 K = 0; K < 3; K++) Put2(R2.RandHelper(NR), TEXT('S'));
		Extras();
		return Out;
	}
}

// ------------------------------------------------------------------ the Open Field (Team Battle): a big grass field with solid buildings
// Red headquarters in the west, Blue in the east, each with a flag room at the back and a spawn hall at the front. Between them: a town hall,
// two flank buildings, tall walls to make lanes and low crates for cover. Drawn for the west half and mirrored.
FQ3Level Q3Levels::GenerateOutdoor()
{
	constexpr int32 W = 60, H = 40, S = 60;
	FQ3Level L; L.Size = S; L.Level = 99; L.bOutdoor = true; L.bStairs = false;
	L.G.Init(TEXT('#'), S * S); L.Roof.Init(false, S * S);
	auto g = [&](int32 x, int32 z) -> TCHAR& { return L.G[z * S + x]; };
	auto rf = [&](int32 x, int32 z) -> bool& { return L.Roof[z * S + x]; };
	for (int32 z = 0; z < H; z++) for (int32 x = 0; x < W; x++) g(x, z) = TEXT('.');
	for (int32 x = 0; x < W; x++) { g(x, 0) = TEXT('#'); g(x, H - 1) = TEXT('#'); }
	for (int32 z = 0; z < H; z++) { g(0, z) = TEXT('#'); g(W - 1, z) = TEXT('#'); }
	auto Box = [&](int32 x0, int32 z0, int32 w, int32 h) { for (int32 z = z0; z < z0 + h; z++) for (int32 x = x0; x < x0 + w; x++) { const bool e = z == z0 || z == z0 + h - 1 || x == x0 || x == x0 + w - 1; g(x, z) = e ? TEXT('#') : TEXT(','); rf(x, z) = !e; } };
	auto Door = [&](int32 x, int32 z) { g(x, z) = TEXT(','); rf(x, z) = true; };
	auto Put = [&](int32 x, int32 z, TCHAR c) { g(x, z) = c; if (c != TEXT('H') && c != TEXT('A') && c != TEXT('.')) rf(x, z) = true; };

	Box(4, 14, 10, 12);                                                                       // Red headquarters
	for (int32 z = 15; z <= 24; z++) { g(7, z) = TEXT('#'); rf(7, z) = false; }              // wall between the flag room (west) and the spawn hall (east)
	Door(7, 17); Door(7, 18); Door(7, 21); Door(7, 22); Door(13, 17); Door(13, 18); Door(13, 21); Door(13, 22); Door(10, 14); Door(10, 25);
	Put(5, 19, TEXT('R')); Put(5, 20, TEXT(','));
	for (int32 x : { 9, 11, 12 }) for (int32 z : { 16, 19, 23 }) Put(x, z, TEXT('r'));
	Put(9, 20, TEXT('H')); Put(11, 17, TEXT('A'));
	Box(25, 15, 10, 10); Door(25, 19); Door(25, 20); Door(28, 15); Door(28, 24);               // town hall
	Put(27, 18, TEXT('H')); Put(27, 21, TEXT('A')); Put(29, 19, TEXT('H')); Put(29, 20, TEXT('A')); Put(28, 17, TEXT('d'));      // Plate Armor in the contested town hall
	Box(21, 4, 18, 6); Door(26, 9); Door(26, 4); Door(21, 6); Door(29, 9); Put(24, 6, TEXT('H')); Put(28, 6, TEXT('A')); Put(26, 7, TEXT('c'));      // flank buildings (Combat Armor inside)
	Box(21, 30, 18, 6); Door(26, 30); Door(26, 35); Door(21, 33); Door(29, 30); Put(24, 33, TEXT('H')); Put(28, 33, TEXT('A')); Put(26, 32, TEXT('c'));
	for (int32 z = 8; z <= 10; z++) g(16, z) = TEXT('#');                                      // tall free-standing walls: lanes
	for (int32 z = 29; z <= 31; z++) g(16, z) = TEXT('#');
	for (int32 z = 17; z <= 22; z++) g(20, z) = TEXT('#');
	for (int32 x = 17; x <= 19; x++) { g(x, 3) = TEXT('#'); g(x, 36) = TEXT('#'); }
	Put(17, 19, TEXT('H')); Put(17, 20, TEXT('A')); Put(11, 20, TEXT('b')); Put(18, 13, TEXT('A')); Put(18, 26, TEXT('A')); Put(12, 9, TEXT('H')); Put(12, 30, TEXT('H'));
	for (int32 z = 0; z < H; z++) for (int32 x = 0; x < W / 2; x++)                           // mirror west -> east
	{
		const int32 mx = W - 1 - x; const TCHAR c = g(x, z);
		g(mx, z) = c == TEXT('R') ? TEXT('U') : c == TEXT('r') ? TEXT('u') : c; rf(mx, z) = rf(x, z);
	}
	FNetRandom Rng(4242);                                                                       // .NET's own random numbers, so the crates stand exactly where the Unity game puts them
	for (int32 tries = 0, placed = 0; tries < 400 && placed < 26; tries++)
	{
		const int32 x = Rng.Next(14, W / 2), z = Rng.Next(2, H - 2); bool clear = true;
		for (int32 dz = -1; dz <= 1 && clear; dz++) for (int32 dx = -1; dx <= 1; dx++) if (g(x + dx, z + dz) != TEXT('.')) { clear = false; break; }
		if (!clear) continue;
		const float cx = ((x + .5f) * 4.f + (Rng.NextDouble() - .5f) * 1.5f) * 100.f, cz = ((z + .5f) * 4.f + (Rng.NextDouble() - .5f) * 1.5f) * 100.f;
		const float w = 1.6f + Rng.NextDouble() * 2.2f, d = 1.6f + Rng.NextDouble() * 1.4f, yaw = Rng.NextDouble() * 90.f;
		L.Crates.Add({ cx, cz, w, d, yaw }); L.Crates.Add({ W * 400.f - cx, cz, w, d, -yaw }); placed++;
	}
	auto Stair = [&](int32 x, int32 z, int32 dx, int32 dz)                                     // stairs up to the roof inside every building
	{
		for (int32 i = 0; i < 2; i++) { g(x + dx * i, z + dz * i) = TEXT('='); rf(x + dx * i, z + dz * i) = false; }
		FQ3Link K; K.X = x; K.Z = z; K.DX = dx; K.DZ = dz; K.Len = 2; L.Links.Add(K);
	};
	Stair(8, 19, 0, 1); Stair(W - 1 - 8, 19, 0, 1); Stair(26, 21, 0, 1); Stair(23, 8, 1, 0); Stair(23, 31, 1, 0);
	for (int32 z = 0; z < H; z++) for (int32 x = 0; x < W; x++)
	{
		const TCHAR c = g(x, z);
		if (c == TEXT('R')) L.FlagCell[0] = FIntPoint(x, z); else if (c == TEXT('U')) L.FlagCell[1] = FIntPoint(x, z);
		else if (c == TEXT('r')) L.Spawn[0].Add(FIntPoint(x, z)); else if (c == TEXT('u')) L.Spawn[1].Add(FIntPoint(x, z));
	}
	return L;
}

// A dungeon. With bCompat it is the very dungeon the Unity game builds for the same level number (.NET random numbers, Unity's PvP rules, no secrets and
// no vault); the vault key is only there to keep the random numbers in step, so it becomes plain floor (the S spawn marks stay: Unity does not count them as open floor either).
FQ3Level Q3Levels::Generate(int32 Level, int32 Diff, bool bCompat, bool bPvp)
{
	FQ3Level L = GenerateImpl(Level, Diff, bCompat, bPvp);
	if (bCompat)
	{
		for (TCHAR& C : L.G) if (C == TEXT('k')) C = TEXT('.');
		for (TCHAR& C : L.U) if (C == TEXT('k')) C = TEXT('.');
	}
	return L;
}
