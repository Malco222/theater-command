#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * (Release 2, tc.Map.TrueWoods; Brian, 24 December 2026, of all the game's graphics: "Make it look great", "Make this the
 * new go forward standard on all graphics".) THE CAMPAIGN MAP'S TREES, PAINTED LEAF BY LEAF. On the Mac's pictures of
 * that morning a wood was a scatter of bright green beads. A tree of the map is some fifteen dots high on the screen, up
 * to a hundred close in, and no ball or lump of a few flat faces looks like leaves at that size. So the trees are painted
 * once, when the map opens, onto one sheet: thousands of tufts of leaves set on the boughs of a crown, seen as the map's
 * eye sees them, from above and in front; and each tree on the map is one small card that always faces the eye.
 * What the sheet holds is not a colour but the tree itself: which way each tuft faces (red and green, right and up as the
 * eye sees it), how open it lies to the light (blue), and where there are leaves at all (alpha). The lamp, the moon, the
 * season's colours and the snow are laid on it in the game. Plain numbers without Unreal, so that Tools/true_land can
 * draw them.
 */
namespace TheaterMapCrowns
{
	constexpr int Across = 4, Down = 4, CellSide = 256, Fine = 2; // the sheet; and how much finer it is painted than kept
	constexpr int SheetSide = Across * CellSide;
	/** The sheet's cells: eight broad-leaved crowns, four firs, four bare trees. */
	enum class EKind { Leafy, Fir, Bare };
	inline EKind KindOf(int Cell) { return Cell < 8 ? EKind::Leafy : Cell < 12 ? EKind::Fir : EKind::Bare; }
	/** How far down the eye looks in the pictures, in the middle of what the map's eye does (40 degrees close in, 74 far out). */
	constexpr float LooksSin = 0.788f, LooksCos = 0.616f;
	/** A card's half breadth and half height, and how high over the tree's foot its middle is, for a tree 1 high. */
	struct FCard { float HalfWide, HalfHigh, Middle; };
	inline FCard CardOf(EKind Kind)
	{
		return Kind == EKind::Fir ? FCard{ 0.335f, 0.475f, 0.36f } : Kind == EKind::Bare ? FCard{ 0.60f, 0.60f, 0.52f } : FCard{ 0.62f, 0.62f, 0.56f };
	}

	inline float Throw(uint32_t A, uint32_t B)
	{
		uint32_t H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u) * 0x85EBCA77u;
		H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 12; H *= 0x297A2D39u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFF) / 16777216.0f;
	}
	inline float Ease(float A, float B, float X) { const float T = X <= A ? 0.0f : X >= B ? 1.0f : (X - A) / (B - A); return T * T * (3.0f - 2.0f * T); }

	/** A place or a way: right, away from the eye along the ground, and up. */
	struct FWay { float X = 0, Y = 0, Z = 0; };
	inline FWay operator+(const FWay& A, const FWay& B) { return FWay{ A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	inline FWay operator*(const FWay& A, float By) { return FWay{ A.X * By, A.Y * By, A.Z * By }; }
	inline FWay Unit(const FWay& A) { const float L = 1.0f / std::sqrt(A.X * A.X + A.Y * A.Y + A.Z * A.Z + 1.0e-12f); return A * L; }

	/** The picture of one tree in the making: for each dot how near it is, which way it faces, and how light it is. */
	struct FEasel
	{
		int Side = 0;
		FCard Card;
		std::vector<float> Near, FaceX, FaceY, FaceZ, Light;
		explicit FEasel(EKind Kind) : Side(CellSide * Fine), Card(CardOf(Kind))
		{
			const size_t All = static_cast<size_t>(Side) * Side;
			Near.assign(All, -1.0e9f); FaceX.assign(All, 0.0f); FaceY.assign(All, 0.0f); FaceZ.assign(All, 0.0f); Light.assign(All, 0.0f);
		}
		/** Where a place falls on the picture, in dots, and how near the eye it is. */
		void Put(const FWay& At, float& PX, float& PY, float& Nearness) const
		{
			const float Up = (At.Z - Card.Middle) * LooksCos + At.Y * LooksSin;
			PX = (At.X / Card.HalfWide + 1.0f) * 0.5f * Side;
			PY = (1.0f - Up / Card.HalfHigh) * 0.5f * Side;
			Nearness = (At.Z - Card.Middle) * LooksSin - At.Y * LooksCos;
		}
		/** A tuft: a small ragged patch of leaves, Long by Broad (of a tree's height), turned on the picture, facing Out. */
		void Tuft(const FWay& At, const FWay& Out, float Long, float Broad, float Turn, float Tone, uint32_t Seed)
		{
			float PX, PY, Depth;
			Put(At, PX, PY, Depth);
			const float PerX = 0.5f * Side / Card.HalfWide, PerY = 0.5f * Side / Card.HalfHigh;
			const float C = std::cos(Turn), S = std::sin(Turn), Reach = std::max(Long, Broad) * 1.25f;
			const int X0 = std::max(0, static_cast<int>(PX - Reach * PerX)), X1 = std::min(Side - 1, static_cast<int>(PX + Reach * PerX) + 1);
			const int Y0 = std::max(0, static_cast<int>(PY - Reach * PerY)), Y1 = std::min(Side - 1, static_cast<int>(PY + Reach * PerY) + 1);
			// (as the eye sees it: right, up on the picture, and toward the eye)
			const float VX = Out.X, VY = Out.Z * LooksCos + Out.Y * LooksSin, VZ = Out.Z * LooksSin - Out.Y * LooksCos;
			const float A1 = 6.2831853f * Throw(Seed, 1u), A2 = 6.2831853f * Throw(Seed, 2u);
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				for (int X = X0; X <= X1; ++X)
				{
					const float DX = (X + 0.5f - PX) / PerX, DY = -(Y + 0.5f - PY) / PerY;
					const float U = (DX * C + DY * S) / Long, V = (-DX * S + DY * C) / Broad, R = std::sqrt(U * U + V * V);
					// (its rim is leaves, not a circle)
					const float Around = std::atan2(V, U), Rim = 0.80f + 0.16f * std::cos(3.0f * Around + A1) + 0.15f * std::cos(7.0f * Around + A2);
					if (R > Rim) { continue; }
					const float Bulge = 1.0f - R / Rim, Depth2 = Depth + 0.35f * Long * Bulge;
					const size_t O = static_cast<size_t>(Y) * Side + X;
					if (Depth2 <= Near[O]) { continue; }
					Near[O] = Depth2;
					const float TX = VX + 0.35f * U * C - 0.35f * V * S, TY = VY + 0.35f * U * S + 0.35f * V * C, L = 1.0f / std::sqrt(TX * TX + TY * TY + VZ * VZ + 1.0e-9f);
					FaceX[O] = TX * L; FaceY[O] = TY * L; FaceZ[O] = VZ * L;
					Light[O] = Tone * (0.78f + 0.30f * Bulge);
				}
			}
		}
		/** A branch: a tapering line from one place to another. */
		void Branch(const FWay& From, const FWay& To, float ThickFrom, float ThickTo, float Tone)
		{
			float AX, AY, AN, BX, BY, BN;
			Put(From, AX, AY, AN); Put(To, BX, BY, BN);
			const float PerX = 0.5f * Side / Card.HalfWide, Run = std::max(1.0f, std::sqrt((BX - AX) * (BX - AX) + (BY - AY) * (BY - AY)));
			const int Steps = static_cast<int>(Run * 1.6f) + 1;
			for (int K = 0; K <= Steps; ++K)
			{
				const float T = static_cast<float>(K) / Steps, PX = AX + (BX - AX) * T, PY = AY + (BY - AY) * T, N = AN + (BN - AN) * T;
				const float R = std::max(0.62f, (ThickFrom + (ThickTo - ThickFrom) * T) * PerX);
				for (int Y = std::max(0, static_cast<int>(PY - R)); Y <= std::min(Side - 1, static_cast<int>(PY + R)); ++Y)
				{
					for (int X = std::max(0, static_cast<int>(PX - R)); X <= std::min(Side - 1, static_cast<int>(PX + R)); ++X)
					{
						const float DX = (X + 0.5f - PX) / R, DY = (Y + 0.5f - PY) / R;
						if (DX * DX + DY * DY > 1.0f) { continue; }
						const size_t O = static_cast<size_t>(Y) * Side + X;
						if (N <= Near[O]) { continue; }
						Near[O] = N;
						const float FZ = std::sqrt(std::max(0.05f, 1.0f - DX * DX - DY * DY)), Lift = 0.35f, L = 1.0f / std::sqrt(DX * DX + (Lift - DY) * (Lift - DY) + FZ * FZ);
						FaceX[O] = DX * L; FaceY[O] = (Lift - DY) * L; FaceZ[O] = FZ * L;
						Light[O] = Tone;
					}
				}
			}
		}
	};

	/** A broad-leaved crown: some boughs of leaves about a stem, each covered in tufts, dark between and underneath. */
	inline void PaintLeafy(FEasel& On, uint32_t Seed)
	{
		struct FBough { FWay At; float R; };
		std::vector<FBough> Boughs;
		const int Rings = 3, Each[3] = { 7, 6, 3 };
		const float High[3] = { 0.40f, 0.62f, 0.82f }, Far[3] = { 0.32f, 0.27f, 0.11f }, Size[3] = { 0.165f, 0.175f, 0.155f };
		Boughs.push_back({ FWay{ 0.0f, 0.0f, 0.54f }, 0.27f });
		for (int R = 0; R < Rings; ++R)
		{
			for (int K = 0; K < Each[R]; ++K)
			{
				const uint32_t Own = Seed * 97u + static_cast<uint32_t>(R * 16 + K);
				const float Turn = 6.2831853f * (K + 0.7f * Throw(Own, 1u) + 0.37f * R) / Each[R], Out = Far[R] * (0.72f + 0.5f * Throw(Own, 2u));
				Boughs.push_back({ FWay{ Out * std::cos(Turn), Out * std::sin(Turn), High[R] + 0.13f * (Throw(Own, 3u) - 0.5f) }, Size[R] * (0.72f + 0.52f * Throw(Own, 4u)) });
			}
		}
		// the stem, seen under the crown's near rim
		On.Branch(FWay{ 0.0f, 0.0f, 0.0f }, FWay{ 0.01f, 0.0f, 0.45f }, 0.028f, 0.018f, 0.42f);
		for (size_t B = 0; B < Boughs.size(); ++B)
		{
			const FBough& Bough = Boughs[B];
			const int Tufts = static_cast<int>(11500.0f * Bough.R * Bough.R) + 60;
			const float Own = 0.86f + 0.30f * Throw(Seed * 31u + static_cast<uint32_t>(B), 9u);
			for (int T = 0; T < Tufts; ++T)
			{
				const uint32_t Mine = Seed * 7919u + static_cast<uint32_t>(B) * 4099u + static_cast<uint32_t>(T);
				const float Up = 1.0f - 1.72f * Throw(Mine, 1u), Turn = 6.2831853f * Throw(Mine, 2u), Ring = std::sqrt(std::max(0.0f, 1.0f - Up * Up));
				const FWay Way{ Ring * std::cos(Turn), Ring * std::sin(Turn), Up };
				// (leaves lie all through the outer half of a bough, and a few twigs stand out of it)
				const float Deep = Throw(Mine, 3u), Stands = Throw(Mine, 4u) > 0.93f ? 1.0f + 0.22f * Throw(Mine, 5u) : 0.74f + 0.30f * std::sqrt(Deep);
				const FWay Place = Bough.At + FWay{ Way.X, Way.Y, 0.84f * Way.Z } * (Bough.R * Stands);
				const FWay Shaken = Unit(Way * 1.0f + FWay{ Throw(Mine, 6u) - 0.5f, Throw(Mine, 7u) - 0.5f, Throw(Mine, 8u) - 0.22f } * 1.05f);
				const float S = 0.0085f + 0.0105f * Throw(Mine, 10u);
				const float Under = 0.30f + 0.70f * Ease(0.12f, 0.88f, Place.Z) * (0.42f + 0.58f * Ease(-0.6f, 0.75f, Up)), In = 0.55f + 0.45f * Ease(0.76f, 1.04f, Stands);
				On.Tuft(Place, Shaken, S * 1.35f, S * 0.85f, 6.2831853f * Throw(Mine, 11u), Own * Under * In * (0.72f + 0.56f * Throw(Mine, 12u)), Mine);
			}
		}
	}

	/** A fir: whorls of boughs hanging from a stem, each a feather of needles, light at the tips. */
	inline void PaintFir(FEasel& On, uint32_t Seed)
	{
		const int Whorls = 15;
		const float Widest = 0.285f * (0.90f + 0.2f * Throw(Seed, 1u));
		On.Branch(FWay{ 0.0f, 0.0f, 0.0f }, FWay{ 0.0f, 0.0f, 1.0f }, 0.016f, 0.004f, 0.35f);
		for (int W = 0; W < Whorls; ++W)
		{
			const float Share = static_cast<float>(W) / (Whorls - 1), Up = 0.09f + 0.86f * std::pow(Share, 0.92f);
			const float Reach = Widest * (1.0f - 0.95f * std::pow(Share, 1.12f)) * (0.86f + 0.26f * Throw(Seed * 13u + static_cast<uint32_t>(W), 2u));
			const int Count = 11 - static_cast<int>(5.5f * Share);
			for (int B = 0; B < Count; ++B)
			{
				const uint32_t Own = Seed * 131u + static_cast<uint32_t>(W * 16 + B);
				const float Turn = 6.2831853f * (B + 0.8f * Throw(Own, 1u) + 0.43f * W) / Count, Long = Reach * (0.72f + 0.48f * Throw(Own, 2u));
				const FWay Way{ std::cos(Turn), std::sin(Turn), 0.0f };
				const float Hang = 0.42f + 0.25f * Throw(Own, 3u);
				const int Tufts = 5 + static_cast<int>(26.0f * Long / 0.28f);
				for (int T = 0; T < Tufts; ++T)
				{
					const uint32_t Mine = Own * 61u + static_cast<uint32_t>(T);
					const float Along = std::sqrt((T + Throw(Mine, 1u)) / Tufts), Side = (Throw(Mine, 2u) - 0.5f) * 0.34f * Long * (1.25f - Along) * 1.6f;
					// (a bough sinks as it goes out and lifts again at its tip)
					const float Sinks = Hang * Long * (Along * Along - 0.45f * Along * Along * Along * Along);
					const FWay At{ Way.X * Long * Along - Way.Y * Side, Way.Y * Long * Along + Way.X * Side, Up - Sinks + 0.010f * Throw(Mine, 3u) };
					const FWay Out = Unit(FWay{ Way.X * 0.62f + 0.7f * (Throw(Mine, 4u) - 0.5f), Way.Y * 0.62f + 0.7f * (Throw(Mine, 5u) - 0.5f), 0.80f });
					const float S = 0.0105f + 0.0085f * Throw(Mine, 6u);
					const float Seen = std::atan2(Way.Y * LooksSin - 0.25f, Way.X);
					On.Tuft(At, Out, S * 1.9f, S * 0.62f, Seen + 0.9f * (Throw(Mine, 7u) - 0.5f), (0.34f + 0.72f * Along * Along) * (0.70f + 0.38f * Share) * (0.74f + 0.52f * Throw(Mine, 8u)), Mine);
				}
			}
		}
	}

	/** A bare tree: a stem that parts and parts again into a broom of twigs. */
	inline void Fork(FEasel& On, const FWay& From, const FWay& Way, float Long, float Thick, int Left, uint32_t Seed)
	{
		const FWay To = From + Way * Long;
		On.Branch(From, To, Thick, Thick * 0.68f, 0.52f + 0.09f * (5 - Left) + 0.2f * Throw(Seed, 1u));
		if (Left <= 0) { return; }
		const int Count = Left >= 4 ? 4 : 3;
		for (int K = 0; K < Count; ++K)
		{
			const uint32_t Own = Seed * 5u + static_cast<uint32_t>(K) + 11u;
			const float Turn = 6.2831853f * (K + 0.8f * Throw(Own, 2u)) / Count, Open = 0.42f + 0.42f * Throw(Own, 3u);
			// (across the way it goes: any two ways square to it)
			const FWay A = Unit(std::fabs(Way.Z) < 0.9f ? FWay{ -Way.Y, Way.X, 0.0f } : FWay{ 1.0f, 0.0f, 0.0f });
			const FWay B{ Way.Y * A.Z - Way.Z * A.Y, Way.Z * A.X - Way.X * A.Z, Way.X * A.Y - Way.Y * A.X };
			const FWay Next = Unit(Way + (A * std::cos(Turn) + B * std::sin(Turn)) * Open + FWay{ 0.0f, 0.0f, 0.10f });
			const float Start = Left >= 4 ? 1.0f : 0.62f + 0.38f * Throw(Own, 4u);
			Fork(On, From + Way * (Long * Start), Next, Long * (0.64f + 0.20f * Throw(Own, 5u)), Thick * 0.60f, Left - 1, Own * 2654435761u);
		}
	}

	/** One tree's cell of the sheet, painted into `Sheet` (SheetSide squared, four bytes a dot: red, green, blue, alpha). */
	inline void PaintCell(int Cell, std::vector<uint8_t>& Sheet)
	{
		const EKind Kind = KindOf(Cell);
		const uint32_t Seed = 17u + static_cast<uint32_t>(Cell) * 7u;
		FEasel On(Kind);
		if (Kind == EKind::Leafy) { PaintLeafy(On, Seed); }
		else if (Kind == EKind::Fir) { PaintFir(On, Seed); }
		else { Fork(On, FWay{ 0.0f, 0.0f, 0.0f }, Unit(FWay{ 0.10f * (Throw(Seed, 1u) - 0.5f), 0.10f * (Throw(Seed, 2u) - 0.5f), 1.0f }), 0.34f, 0.026f, 5, Seed); }

		// How open each dot lies: leaves that stand nearer the eye close about it darken it, and more those toward the lamp
		// (low in the left of the picture, as the map's lamp stands in the west).
		const int Side = On.Side;
		std::vector<float> Open(On.Light.size(), 0.0f);
		for (int Y = 0; Y < Side; ++Y)
		{
			for (int X = 0; X < Side; ++X)
			{
				const size_t O = static_cast<size_t>(Y) * Side + X;
				if (On.Near[O] < -1.0e8f) { continue; }
				float Shut = 0.0f, Thrown = 0.0f;
				for (int R = 1; R <= 3; ++R)
				{
					const int Far = R == 1 ? 5 : R == 2 ? 13 : 30;
					for (int K = 0; K < 6; ++K)
					{
						const float A = 1.0471976f * K + 0.5f * R;
						const int QX = X + static_cast<int>(Far * std::cos(A)), QY = Y + static_cast<int>(Far * std::sin(A));
						if (QX < 0 || QY < 0 || QX >= Side || QY >= Side) { continue; }
						const float Over = On.Near[static_cast<size_t>(QY) * Side + QX] - On.Near[O];
						if (Over > 0.0f) { Shut += std::min(1.0f, Over / (0.0042f * Far)) / 18.0f; }
					}
				}
				for (int S = 1; S <= 9; ++S)
				{
					const int QX = X - 7 * S, QY = Y - 2 * S;
					if (QX < 0 || QY < 0) { break; }
					const float Over = On.Near[static_cast<size_t>(QY) * Side + QX] - On.Near[O] - 0.0060f * S;
					if (Over > 0.0f) { Thrown = std::max(Thrown, std::min(1.0f, Over / 0.05f)); }
				}
				Open[O] = Kind == EKind::Bare ? 1.0f - 0.35f * Shut : (1.0f - 0.85f * Shut) * (1.0f - 0.55f * Thrown);
			}
		}

		// Down to the sheet's own dots: what faces where, and how much of each dot is leaves.
		const int Left = (Cell % Across) * CellSide, Top = (Cell / Across) * CellSide;
		for (int J = 0; J < CellSide; ++J)
		{
			for (int I = 0; I < CellSide; ++I)
			{
				float N = 0.0f, FX = 0.0f, FY = 0.0f, Lit = 0.0f;
				for (int B = 0; B < Fine; ++B)
				{
					for (int A = 0; A < Fine; ++A)
					{
						const size_t O = static_cast<size_t>(J * Fine + B) * Side + static_cast<size_t>(I * Fine + A);
						if (On.Near[O] < -1.0e8f) { continue; }
						N += 1.0f; FX += On.FaceX[O]; FY += On.FaceY[O]; Lit += On.Light[O] * Open[O];
					}
				}
				uint8_t* Dot = &Sheet[(static_cast<size_t>(Top + J) * SheetSide + static_cast<size_t>(Left + I)) * 4];
				auto Byte = [](float V) { return static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, V * 255.0f + 0.5f))); };
				// (a dot's rim of the cell stays empty, or a neighbour's leaves would show at its edge)
				const bool bRim = I < 2 || J < 2 || I >= CellSide - 2 || J >= CellSide - 2;
				if (N <= 0.0f || bRim) { Dot[0] = Dot[1] = 128; Dot[2] = 60; Dot[3] = 0; continue; }
				Dot[0] = Byte(0.5f + 0.5f * FX / N); Dot[1] = Byte(0.5f + 0.5f * FY / N); Dot[2] = Byte(Lit / N); Dot[3] = Byte(N / (Fine * Fine));
			}
		}
	}

	/** Where the leaves' cut lies in the alpha: the material clips there. */
	constexpr float Cut = 0.45f;

	/**
	 * The sheet's next smaller copy. A plain average eats a tree away as it shrinks (its rags fall under the cut), so that
	 * far woods grow thin: the leaves are averaged over what is leaf, and the alpha is raised until as much of each cell
	 * lies over the cut as did at full size (`Share`, a cell's own).
	 */
	inline float ShareOver(const std::vector<uint8_t>& Level, int Side, int Cell)
	{
		const int Of = Side / Across;
		if (Of < 1) { return 0.0f; }
		int Over = 0;
		for (int J = 0; J < Of; ++J) { for (int I = 0; I < Of; ++I) { Over += Level[(static_cast<size_t>((Cell / Across) * Of + J) * Side + static_cast<size_t>((Cell % Across) * Of + I)) * 4 + 3] > Cut * 255.0f ? 1 : 0; } }
		return static_cast<float>(Over) / (Of * Of);
	}
	inline void Smaller(const std::vector<uint8_t>& From, int Side, const float (&Share)[Across * Down], std::vector<uint8_t>& To)
	{
		const int Half = std::max(1, Side / 2);
		To.assign(static_cast<size_t>(Half) * Half * 4, 0);
		for (int J = 0; J < Half; ++J)
		{
			for (int I = 0; I < Half; ++I)
			{
				float Sum[3] = {}, All = 0.0f;
				for (int K = 0; K < 4; ++K)
				{
					const uint8_t* Dot = &From[(static_cast<size_t>(std::min(Side - 1, 2 * J + K / 2)) * Side + static_cast<size_t>(std::min(Side - 1, 2 * I + K % 2))) * 4];
					const float W = Dot[3] + 0.5f;
					for (int C = 0; C < 3; ++C) { Sum[C] += W * Dot[C]; }
					All += W;
				}
				uint8_t* Out = &To[(static_cast<size_t>(J) * Half + I) * 4];
				for (int C = 0; C < 3; ++C) { Out[C] = static_cast<uint8_t>(Sum[C] / All + 0.5f); }
				Out[3] = static_cast<uint8_t>(std::min(255.0f, All / 4.0f));
			}
		}
		const int Of = Half / Across;
		if (Of < 2) { return; } // (a tree of a dot: nothing to keep)
		for (int Cell = 0; Cell < Across * Down; ++Cell)
		{
			// (how much each cell's alpha must be raised: by halves)
			float Low = 0.5f, High = 6.0f;
			std::vector<uint8_t> Alphas;
			for (int J = 0; J < Of; ++J) { for (int I = 0; I < Of; ++I) { Alphas.push_back(To[(static_cast<size_t>((Cell / Across) * Of + J) * Half + static_cast<size_t>((Cell % Across) * Of + I)) * 4 + 3]); } }
			for (int Try = 0; Try < 12; ++Try)
			{
				const float Mid = 0.5f * (Low + High);
				int Over = 0;
				for (const uint8_t Each : Alphas) { Over += Each * Mid > Cut * 255.0f ? 1 : 0; }
				(static_cast<float>(Over) / Alphas.size() < Share[Cell] ? Low : High) = Mid;
			}
			for (int J = 0; J < Of; ++J)
			{
				for (int I = 0; I < Of; ++I)
				{
					uint8_t& Each = To[(static_cast<size_t>((Cell / Across) * Of + J) * Half + static_cast<size_t>((Cell % Across) * Of + I)) * 4 + 3];
					Each = static_cast<uint8_t>(std::min(255.0f, Each * High));
				}
			}
		}
	}
}
