// The cloud test of the far shell holes without their loose soil (tc.Speed.FarHolesBare, 0 as it comes): the game's own
// LandCrater, LandCraterFar, LandFeed, LandPlay and LandField, no engine. What it holds:
//
//  1. Lay tells where a hole's loose soil lies (its OutLoose) and lays nothing differently for being asked: the same
//     mesh to the byte with it and without it, for every kind of round on every ground, with the crater variety and
//     the loose soil and without; and a fresh hole's loose soil is bodies of their own, sharing no point with its bowl,
//     its thrown soil or a flooded hole's water.
//  2. Both recordings played as the game plays them (the holes laid as ALandBattle::MakeCraters lays them), looked at
//     every 30 s of battle and at the end, piece by piece: Field::LooseFaces marks every triangle that has a corner
//     among a hole's own loose points and no other; none of them is longer than a clod, and none lies off its hole;
//     a breach and scorched ground have no loose soil; water is never loose. And loose soil that stands out from the
//     soil it lies on is not marked: each hole's clods and spray, and its lumps, are measured here again (each point's
//     tone against the nearest point of the hole's own bowl and thrown soil) and held against what LooseFaces kept.
//     The first recording is played once more under snow, where dark clods and sooty spray lie on white: there nearly
//     every hole must keep them, and only the lumps go.
//  3. LandCraterFar::Bare makes of a piece the same piece without those triangles: every triangle kept, in its order,
//     corner for corner with its place, its normal and its colour to the bit and its winding; no point kept that
//     nothing uses; the painted surface's colours (LandField::ThinPaint) carried over point for point. So the far level
//     draws nothing the whole one does not, and what it does draw it draws the same.
//  4. What it takes off, said: the triangles and points of all the holes whole and bare, and how many of them the
//     general's view would draw bare by the rule the engine goes by (a piece's bounding sphere, its nearest point
//     LandCraterFar::From metres off at the 50 degree lens).
//
// Not held here: the engine's half (ALandBattle::SettleTorn and LandParts::GroundMesh in Battle/LandBattle.cpp), which
// only Unreal's compiler and the Mac can check; tests/waste-far-holes.test.ts holds its lines in the sources.
// Usage: land_crater_far_test <recording.json> [...]. LAND_FIELD_TRIAL, LAND_FIELD_LOOK, LAND_FIELD_LATLON,
// LAND_FIELD_MONTH, LAND_FIELD_SNOW, LAND_FIELD_TERRAIN: the field's words, as Tools/land_field reads them.
#include "Battle/LandCrater.h"
#include "Battle/LandCraterFar.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandJson.h"
#include "Battle/LandPlay.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	long long Checks = 0;
	int Faults = 0;

	void Hold(bool bOk, const char* Format, ...)
	{
		++Checks;
		if (bOk)
		{
			return;
		}
		++Faults;
		if (Faults <= 40)
		{
			va_list Args;
			va_start(Args, Format);
			std::printf("FAULT: ");
			std::vprintf(Format, Args);
			std::printf("\n");
			va_end(Args);
		}
	}

	template <typename T>
	bool SameBytes(const std::vector<T>& A, const std::vector<T>& B)
	{
		return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(T)) == 0);
	}

	bool SameMesh(const LandField::Mesh& A, const LandField::Mesh& B)
	{
		return SameBytes(A.Positions, B.Positions) && SameBytes(A.Normals, B.Normals) && SameBytes(A.Colours, B.Colours) && SameBytes(A.Uvs, B.Uvs)
			&& SameBytes(A.Marks, B.Marks) && SameBytes(A.Triangles, B.Triangles);
	}

	bool IsWater(const LandField::Rgb8& C)
	{
		const LandField::Rgb8 W = LandCrater::PuddleWater, S = LandCrater::PuddleShore;
		return (C.R == W.R && C.G == W.G && C.B == W.B) || (C.R == S.R && C.G == S.G && C.B == S.B);
	}

	/** Part 1: Lay alone. */
	void LayAlone()
	{
		struct Round { const char* Name; double Mm; };
		const Round Rounds[] = { { "grenade", 0.0 }, { "light", 50.0 }, { "mortar", 81.0 }, { "gun75", 75.0 }, { "gun75", 88.0 }, { "howitzer", 105.0 }, { "heavy", 150.0 } };
		const char* Grounds[] = { "earth", "woods", "mud", "town", "sand", "snow", "blackearth" };
		const LandCrater::HeightFn Height = [](double X, double Y) { return 0.02 * X + 0.4 * std::sin(0.11 * X) * std::cos(0.07 * Y); };
		const LandCrater::ColourFn Under = [](double X, double Y) {
			return LandField::Rgb8{ static_cast<uint8_t>(90 + static_cast<int>(std::fabs(X)) % 20), static_cast<uint8_t>(110 + static_cast<int>(std::fabs(Y)) % 20), 60 };
		};
		int Laid = 0, Flooded = 0;
		long long Loose = 0, All = 0;
		for (const Round& R : Rounds)
		{
			for (const char* Ground : Grounds)
			{
				for (int Variety = 0; Variety < 3; ++Variety)
				{
					for (uint64_t Seed = 1; Seed <= 3; ++Seed)
					{
						LandCrater::Size S = LandCrater::SizeOf(R.Name, R.Mm);
						if (Variety > 0)
						{
							S.Vary = Seed * 7919u + 13u;
							S.Long = 1.0 + 0.2 * static_cast<double>(Seed);
							S.Heading = 0.7 * static_cast<double>(Seed);
							S.Throw = 0.3 * static_cast<double>(Seed);
							S.Scorch = 0.5;
							S.Subsoil = 0.4;
							S.Spray = 8 * static_cast<int>(Seed);
							S.Puddle = Seed == 2 ? 0.4 : 0.0;
						}
						if (Variety > 1)
						{
							S.Lumps = 12 * static_cast<int>(Seed);
						}
						const LandCrater::Soil Paint = LandCrater::SoilOf(Ground);
						const double X = 31.0 * static_cast<double>(Seed), Y = -17.0 * static_cast<double>(Seed);
						LandField::Mesh Plain, Asked;
						uint32_t L[4] = { 9, 9, 9, 9 };
						LandCrater::Lay(X, Y, S, Paint, Seed, Height, 0.004, Plain, Under);
						LandCrater::Lay(X, Y, S, Paint, Seed, Height, 0.004, Asked, Under, nullptr, LandCrater::UpFn(), LandCrater::HeightFn(), std::function<bool(double, double)>(), L);
						++Laid;
						Hold(SameMesh(Plain, Asked), "Lay with OutLoose lays another mesh (%s on %s, variety %d, seed %d)", R.Name, Ground, Variety, static_cast<int>(Seed));
						const uint32_t Points = static_cast<uint32_t>(Asked.Points());
						Hold(L[0] <= L[1] && L[1] <= L[2] && L[2] <= L[3] && L[3] == Points, "OutLoose out of order: %u %u %u %u of %u points (%s on %s)", L[0], L[1], L[2], L[3], Points, R.Name, Ground);
						if (Asked.Empty())
						{
							continue;
						}
						Hold(L[0] > 0, "a hole with no bowl before its loose soil (%s on %s)", R.Name, Ground);
						Hold(S.Lumps > 0 || L[2] == L[3], "lumps laid where none were asked (%s on %s)", R.Name, Ground);
						// (the same hole laid behind another: the same numbers, further on by the first one's points)
						LandField::Mesh Two;
						uint32_t First[4], Second[4];
						LandCrater::Lay(X + 40.0, Y, S, Paint, Seed + 5, Height, 0.0, Two, Under, nullptr, LandCrater::UpFn(), LandCrater::HeightFn(), std::function<bool(double, double)>(), First);
						const uint32_t Before = static_cast<uint32_t>(Two.Points());
						LandCrater::Lay(X, Y, S, Paint, Seed, Height, 0.004, Two, Under, nullptr, LandCrater::UpFn(), LandCrater::HeightFn(), std::function<bool(double, double)>(), Second);
						Hold(Second[0] == L[0] + Before && Second[1] == L[1] + Before && Second[2] == L[2] + Before && Second[3] == L[3] + Before,
							"a second hole's loose soil is not told by the mesh's own points (%s on %s)", R.Name, Ground);
						// (water between the two halves, and nothing else there)
						for (uint32_t P = L[1]; P < L[2]; ++P)
						{
							Hold(IsWater(Asked.Colours[P]), "a point between the clods and the lumps that is not water (%s on %s, point %u)", R.Name, Ground, P);
						}
						Flooded += L[2] > L[1] ? 1 : 0;
						// (loose soil is bodies of their own: a triangle is wholly of one half's points or of none of them)
						const auto HalfOf = [&L](uint32_t P) { return P >= L[0] && P < L[1] ? 1 : P >= L[2] && P < L[3] ? 2 : 0; };
						for (size_t T = 0; T < Asked.Tris(); ++T)
						{
							const uint32_t* Tr = &Asked.Triangles[3 * T];
							const int A = HalfOf(Tr[0]), B = HalfOf(Tr[1]), C = HalfOf(Tr[2]);
							Hold(A == B && B == C, "a fresh hole's triangle shares points between its loose soil and the rest (%s on %s, triangle %zu)", R.Name, Ground, T);
							Loose += A != 0 ? 1 : 0;
							++All;
						}
					}
				}
			}
		}
		Hold(Flooded > 0, "no flooded hole was laid: the water's check checked nothing");
		std::printf("Lay alone: %d holes laid twice, the same to the byte asked or not; %d flooded; %lld of %lld triangles loose soil (%.0f %%)\n", Laid, Flooded, Loose, All,
			All ? 100.0 * static_cast<double>(Loose) / static_cast<double>(All) : 0.0);
	}

	struct Sums
	{
		long long Tris = 0, Points = 0, BareTris = 0, BarePoints = 0, Pieces = 0, PiecesBare = 0, Water = 0, CutLeft = 0;
		/** Lots of loose soil (a hole's clods and spray; its lumps): all of them, and those that stand out and stay. */
		long long Lots[2] = { 0, 0 }, Stay[2] = { 0, 0 };
		double LongestEdge = 0.0, FarthestOff = 0.0, MostShown[2] = { 0.0, 0.0 };
	};

	/** How a lot of a hole's loose soil stands out, worked out here again: LandCrater.h, Field::LooseFaces. */
	float ShowsOf(const LandField::Mesh& M, const LandCrater::Field::Hole& H, int Half)
	{
		const auto Tone = [&M](size_t P) { return 0.299 * M.Colours[P].R + 0.587 * M.Colours[P].G + 0.114 * M.Colours[P].B; };
		const size_t From = H.Loose[2 * Half], To = std::min<size_t>(H.Loose[2 * Half + 1], M.Points());
		double Sum = 0.0;
		for (size_t P = From; P < To; ++P)
		{
			double Best = 1e30;
			size_t Near = H.First;
			for (size_t Q = H.First; Q < std::min<size_t>(H.Loose[0], M.Points()); ++Q)
			{
				const double Dx = static_cast<double>(M.Positions[3 * P]) - static_cast<double>(M.Positions[3 * Q]);
				const double Dy = static_cast<double>(M.Positions[3 * P + 1]) - static_cast<double>(M.Positions[3 * Q + 1]);
				if (Dx * Dx + Dy * Dy < Best)
				{
					Best = Dx * Dx + Dy * Dy;
					Near = Q;
				}
			}
			Sum += std::fabs(Tone(P) - Tone(Near));
		}
		return To > From ? static_cast<float>(Sum / static_cast<double>(To - From)) : 0.0f;
	}

	/** Parts 2 and 3: every piece of the holes as it stands. */
	void Pieces(LandCrater::Field& Holes, const char* Key, double Battle, Sums& Out, std::vector<LandField::Mesh>* OutBare, std::vector<float>& Shown)
	{
		Out = Sums();
		const std::vector<LandCrater::Field::Hole>& All = Holes.All();
		Shown.resize(2 * All.size(), -1.0f);
		for (int Patch = 0; Patch < Holes.Patches(); ++Patch)
		{
			const int Sections = static_cast<int>(Holes.PatchAt(Patch).Sections.size());
			for (int Section = 0; Section < Sections; ++Section)
			{
				const LandField::Mesh& M = Holes.Section({ Patch, Section });
				if (M.Empty())
				{
					continue;
				}
				const size_t Points = M.Points(), Tris = M.Tris();
				++Out.Pieces;
				Out.Tris += static_cast<long long>(Tris);
				Out.Points += static_cast<long long>(Points);
				// (the game's answer first: it works out how each hole's loose soil stands out as it is first asked)
				std::vector<uint8_t> Faces;
				const size_t Found = Holes.LooseFaces({ Patch, Section }, Faces);
				// (whose loose soil each point is, worked out here from the holes' own numbers: a hole's number + 1; and
				// which of it stands out and stays)
				std::vector<int> Whose(Points, 0);
				std::vector<uint8_t> Stays(Points, 0);
				for (size_t K = 0; K < All.size(); ++K)
				{
					const LandCrater::Field::Hole& H = All[K];
					if (H.In.Patch != Patch || H.In.Section != Section)
					{
						continue;
					}
					const uint32_t* L = H.Loose;
					if (L[3] == 0)
					{
						Hold(L[0] == 0 && L[1] == 0 && L[2] == 0, "%s %.0f s: hole %zu has half its loose soil's numbers", Key, Battle, K);
						continue;
					}
					Hold(H.First < L[0] && L[0] <= L[1] && L[1] <= L[2] && L[2] <= L[3] && L[3] <= Points, "%s %.0f s: hole %zu's loose soil out of order: first %u, %u %u %u %u of %zu", Key,
						Battle, K, H.First, L[0], L[1], L[2], L[3], Points);
					for (int Half = 0; Half < 2; ++Half)
					{
						if (L[2 * Half + 1] <= L[2 * Half])
						{
							continue;
						}
						float& Mine = Shown[2 * K + static_cast<size_t>(Half)];
						if (Mine < 0.0f)
						{
							Mine = ShowsOf(M, H, Half);
						}
						Hold(std::fabs(H.LooseShows[Half] - Mine) < 1e-3f, "%s %.0f s: hole %zu's %s stand out by %.3f here, by %.3f in the game", Key, Battle, K, Half ? "lumps" : "clods and spray",
							static_cast<double>(Mine), static_cast<double>(H.LooseShows[Half]));
						const bool bStays = Mine > LandCrater::Field::LooseShowsOver;
						++Out.Lots[Half];
						Out.Stay[Half] += bStays ? 1 : 0;
						Out.MostShown[Half] = std::max(Out.MostShown[Half], static_cast<double>(Mine));
						for (size_t P = L[2 * Half]; P < std::min<size_t>(L[2 * Half + 1], Points); ++P)
						{
							Hold(Whose[P] == 0, "%s %.0f s: point %zu is two holes' loose soil", Key, Battle, P);
							Whose[P] = static_cast<int>(K) + 1;
							Stays[P] = bStays ? 1 : 0;
						}
					}
					for (size_t P = L[1]; P < std::min<size_t>(L[2], Points); ++P)
					{
						Hold(IsWater(M.Colours[P]), "%s %.0f s: hole %zu has a point between its clods and its lumps that is not water", Key, Battle, K);
					}
				}
				Hold(Faces.size() == Tris, "%s %.0f s: LooseFaces gives %zu bytes for %zu triangles", Key, Battle, Faces.size(), Tris);
				if (Faces.size() != Tris)
				{
					continue;
				}
				size_t Counted = 0;
				for (size_t T = 0; T < Tris; ++T)
				{
					const uint32_t* Tr = &M.Triangles[3 * T];
					const int A = Whose[Tr[0]], B = Whose[Tr[1]], C = Whose[Tr[2]];
					// (left out: a corner in loose soil that does not stand out)
					const bool bLoose = (A != 0 && !Stays[Tr[0]]) || (B != 0 && !Stays[Tr[1]]) || (C != 0 && !Stays[Tr[2]]);
					Hold((Faces[T] != 0) == bLoose, "%s %.0f s: piece %d.%d triangle %zu: LooseFaces says %d, its corners say %d", Key, Battle, Patch, Section, T, Faces[T], bLoose ? 1 : 0);
					const bool bWater = IsWater(M.Colours[Tr[0]]) && IsWater(M.Colours[Tr[1]]) && IsWater(M.Colours[Tr[2]]);
					if (bWater)
					{
						++Out.Water;
						Hold(Faces[T] == 0, "%s %.0f s: piece %d.%d triangle %zu: water taken for loose soil", Key, Battle, Patch, Section, T);
					}
					if (!bLoose)
					{
						continue;
					}
					++Counted;
					const int Mine = A != 0 ? A : B != 0 ? B : C;
					Hold((A == 0 || A == Mine) && (B == 0 || B == Mine) && (C == 0 || C == Mine), "%s %.0f s: piece %d.%d triangle %zu joins two holes' loose soil", Key, Battle, Patch, Section, T);
					Out.CutLeft += (A == 0 || B == 0 || C == 0) ? 1 : 0; // (what a later hole's cut left of a clod: new corners)
					const LandCrater::Field::Hole& H = All[static_cast<size_t>(Mine - 1)];
					for (int Corner = 0; Corner < 3; ++Corner)
					{
						const float* P = &M.Positions[3 * Tr[Corner]];
						const float* Q = &M.Positions[3 * Tr[(Corner + 1) % 3]];
						Out.LongestEdge = std::max(Out.LongestEdge, std::sqrt(static_cast<double>((P[0] - Q[0]) * (P[0] - Q[0]) + (P[1] - Q[1]) * (P[1] - Q[1]) + (P[2] - Q[2]) * (P[2] - Q[2]))));
						Out.FarthestOff = std::max(Out.FarthestOff, std::hypot(static_cast<double>(P[0]) - H.X, static_cast<double>(P[1]) - H.Y) - H.Out);
					}
				}
				Hold(Counted == Found, "%s %.0f s: piece %d.%d: LooseFaces counts %zu, %zu are marked", Key, Battle, Patch, Section, Found, Counted);

				// (the painted surface's colours, stood in for: each point's own number in them, so a point carried over
				// with another's paint shows)
				LandField::ThinPaint Thin;
				Thin.Colours.resize(Points);
				Thin.Whole.resize(Points);
				Thin.Lit.resize(2 * Points);
				for (size_t P = 0; P < Points; ++P)
				{
					Thin.Colours[P] = { static_cast<uint8_t>(P % 251), static_cast<uint8_t>((P / 251) % 251), static_cast<uint8_t>((P / 63001) % 251) };
					Thin.Whole[P] = static_cast<uint8_t>(P % 256);
					Thin.Lit[2 * P] = 0.5f * static_cast<float>(P);
					Thin.Lit[2 * P + 1] = -1.0f - static_cast<float>(P);
				}
				LandField::Mesh Bare, BareUnpainted;
				LandField::ThinPaint BarePaint, None;
				const bool bMade = LandCraterFar::Bare(M, Faces, &Thin, Bare, BarePaint);
				Hold(bMade == (Found > 0 && Found < Tris), "%s %.0f s: piece %d.%d: Bare %s with %zu of %zu triangles loose", Key, Battle, Patch, Section, bMade ? "made a level" : "made none", Found, Tris);
				if (OutBare)
				{
					OutBare->push_back(bMade ? Bare : LandField::Mesh());
				}
				if (!bMade)
				{
					Out.BareTris += static_cast<long long>(Tris);
					Out.BarePoints += static_cast<long long>(Points);
					continue;
				}
				++Out.PiecesBare;
				Out.BareTris += static_cast<long long>(Bare.Tris());
				Out.BarePoints += static_cast<long long>(Bare.Points());
				Hold(LandCraterFar::Bare(M, Faces, nullptr, BareUnpainted, None) && SameMesh(Bare, BareUnpainted) && None.Colours.empty() && None.Whole.empty() && None.Lit.empty(),
					"%s %.0f s: piece %d.%d: Bare without paint makes another mesh", Key, Battle, Patch, Section);
				Hold(Bare.Tris() == Tris - Found, "%s %.0f s: piece %d.%d: %zu triangles kept of %zu less %zu", Key, Battle, Patch, Section, Bare.Tris(), Tris, Found);
				const size_t Kept = Bare.Points();
				Hold(Bare.Positions.size() == 3 * Kept && Bare.Normals.size() == 3 * Kept && Bare.Uvs.size() == (M.Uvs.empty() ? 0 : 2 * Kept) && Bare.Marks.size() == (M.Marks.empty() ? 0 : Kept)
					&& BarePaint.Colours.size() == Kept && BarePaint.Whole.size() == Kept && BarePaint.Lit.size() == 2 * Kept,
					"%s %.0f s: piece %d.%d: the bare level's lists do not fit its %zu points", Key, Battle, Patch, Section, Kept);
				if (Bare.Tris() != Tris - Found || Bare.Positions.size() != 3 * Kept || Bare.Normals.size() != 3 * Kept || BarePaint.Colours.size() != Kept || BarePaint.Whole.size() != Kept
					|| BarePaint.Lit.size() != 2 * Kept)
				{
					continue;
				}
				// (every triangle kept, in its order: corner for corner the same point, and the point's paint its own)
				std::vector<uint8_t> Used(Kept, 0);
				size_t Next = 0;
				bool bSame = true;
				uint32_t Highest = 0;
				bool bRising = true;
				std::vector<uint32_t> WasOf(Kept, 0xFFFFFFFFu);
				for (size_t T = 0; T < Tris && bSame; ++T)
				{
					if (Faces[T])
					{
						continue;
					}
					for (int Corner = 0; Corner < 3 && bSame; ++Corner)
					{
						const uint32_t Was = M.Triangles[3 * T + static_cast<size_t>(Corner)], Is = Bare.Triangles[3 * Next + static_cast<size_t>(Corner)];
						if (Is >= Kept)
						{
							bSame = false;
							break;
						}
						Used[Is] = 1;
						if (WasOf[Is] != 0xFFFFFFFFu && WasOf[Is] != Was)
						{
							bSame = false;
						}
						WasOf[Is] = Was;
						bSame = bSame && std::memcmp(&M.Positions[3 * Was], &Bare.Positions[3 * Is], 3 * sizeof(float)) == 0
							&& std::memcmp(&M.Normals[3 * Was], &Bare.Normals[3 * Is], 3 * sizeof(float)) == 0
							&& std::memcmp(&M.Colours[Was], &Bare.Colours[Is], sizeof(LandField::Rgb8)) == 0
							&& std::memcmp(&Thin.Colours[Was], &BarePaint.Colours[Is], sizeof(LandField::Rgb8)) == 0 && Thin.Whole[Was] == BarePaint.Whole[Is]
							&& Thin.Lit[2 * Was] == BarePaint.Lit[2 * Is] && Thin.Lit[2 * Was + 1] == BarePaint.Lit[2 * Is + 1]
							&& (M.Uvs.empty() || (M.Uvs[2 * Was] == Bare.Uvs[2 * Is] && M.Uvs[2 * Was + 1] == Bare.Uvs[2 * Is + 1])) && (M.Marks.empty() || M.Marks[Was] == Bare.Marks[Is]);
					}
					++Next;
				}
				Hold(bSame && Next == Bare.Tris(), "%s %.0f s: piece %d.%d: a kept triangle is not the whole level's own, corner for corner", Key, Battle, Patch, Section);
				for (size_t P = 0; P < Kept; ++P)
				{
					if (!Used[P])
					{
						Hold(false, "%s %.0f s: piece %d.%d: the bare level keeps a point nothing uses", Key, Battle, Patch, Section);
						break;
					}
					bRising = bRising && (P == 0 || WasOf[P] > Highest);
					Highest = WasOf[P];
					if (Whose[WasOf[P]] != 0 && !Stays[WasOf[P]])
					{
						Hold(false, "%s %.0f s: piece %d.%d: the bare level keeps a point of loose soil that does not stand out", Key, Battle, Patch, Section);
						break;
					}
				}
				Hold(bRising, "%s %.0f s: piece %d.%d: the bare level's points are not in the order they had", Key, Battle, Patch, Section);
			}
		}
	}

	/** What the general's view would draw bare: a piece's bounding sphere (the box's middle, the farthest point from it, as
	 * the engine bounds a mesh), bare where its nearest point is From metres or more off. */
	void FromAbove(const LandCrater::Field& Holes, const std::vector<LandField::Mesh>& Bare, double EyeX, double EyeY, double EyeZ, long long& OutWhole, long long& OutDrawn, int& OutBare)
	{
		OutWhole = OutDrawn = 0;
		OutBare = 0;
		size_t Piece = 0;
		for (int Patch = 0; Patch < Holes.Patches(); ++Patch)
		{
			for (const LandField::Mesh& M : Holes.PatchAt(Patch).Sections)
			{
				if (M.Empty())
				{
					continue;
				}
				double Lo[3] = { 1e30, 1e30, 1e30 }, Hi[3] = { -1e30, -1e30, -1e30 };
				for (size_t P = 0; P < M.Points(); ++P)
				{
					for (int Axis = 0; Axis < 3; ++Axis)
					{
						Lo[Axis] = std::min(Lo[Axis], static_cast<double>(M.Positions[3 * P + static_cast<size_t>(Axis)]));
						Hi[Axis] = std::max(Hi[Axis], static_cast<double>(M.Positions[3 * P + static_cast<size_t>(Axis)]));
					}
				}
				const double Mid[3] = { 0.5 * (Lo[0] + Hi[0]), 0.5 * (Lo[1] + Hi[1]), 0.5 * (Lo[2] + Hi[2]) };
				double Reach = 0.0;
				for (size_t P = 0; P < M.Points(); ++P)
				{
					const float* At = &M.Positions[3 * P];
					Reach = std::max(Reach, std::sqrt((At[0] - Mid[0]) * (At[0] - Mid[0]) + (At[1] - Mid[1]) * (At[1] - Mid[1]) + (At[2] - Mid[2]) * (At[2] - Mid[2])));
				}
				const double Off = std::sqrt((EyeX - Mid[0]) * (EyeX - Mid[0]) + (EyeY - Mid[1]) * (EyeY - Mid[1]) + (EyeZ - Mid[2]) * (EyeZ - Mid[2]));
				const LandField::Mesh& Far = Bare[Piece++];
				OutWhole += static_cast<long long>(M.Tris());
				if (!Far.Empty() && Off >= LandCraterFar::From + Reach)
				{
					OutDrawn += static_cast<long long>(Far.Tris());
					++OutBare;
				}
				else
				{
					OutDrawn += static_cast<long long>(M.Tris());
				}
			}
		}
	}

	bool Play(const char* Path, bool bSoil, bool bSnow)
	{
		std::string Text, Error;
		if (!LandJson::ReadFile(Path, Text))
		{
			std::printf("FAULT: cannot read %s\n", Path);
			return false;
		}
		LandFeed::AddPatrolMen(Text);
		LandFeed::Recording Rec;
		if (!LandFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("FAULT: %s is no recording: %s\n", Path, Error.c_str());
			return false;
		}
		LandField::Field Words = LandSight::FieldOf(Rec);
		if (const char* V = std::getenv("LAND_FIELD_LOOK")) Words.Look = V;
		if (const char* V = std::getenv("LAND_FIELD_LATLON")) std::sscanf(V, "%lf %lf", &Words.Lat, &Words.Lon);
		if (const char* V = std::getenv("LAND_FIELD_SNOW")) Words.Snow = std::atof(V);
		if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Words.Trial = V;
		if (const char* V = std::getenv("LAND_FIELD_MONTH")) Words.Month = std::atoi(V);
		if (const char* V = std::getenv("LAND_FIELD_TERRAIN")) Words.Terrain = V;
		if (bSnow)
		{
			// (the same fight in a Russian December: farmland and woods under snow)
			Words.Look = "farmland";
			Words.Lat = 54.2;
			Words.Lon = 37.6;
			Words.Month = 12;
			Words.Snow = 0.8;
			Words.Terrain = "forest";
		}
		const LandField::Ground Field(Words);
		const LandField::Ground* Fp = &Field;
		LandPlay::World Seen;
		Seen.Height = [Fp](double X, double Y) { return Fp->HeightAt(X, Y); };
		Seen.GroundWord = [Fp](double X, double Y) { return std::string(Fp->At(X, Y).Fx); };
		LandPlay::Replay Replay;
		Replay.Begin(Rec, Seen);
		// (the holes as ALandBattle::BeginBattle sets them up; bSoil: with the crater variety and the loose soil, as the
		// update has them, or with neither, as release 1 laid them)
		LandCrater::Field Holes;
		Holes.Begin([Fp](double X, double Y) { return Fp->HeightAt(X, Y); }, Rec.Seed ? Rec.Seed : 1, [Fp](double X, double Y) { return Fp->ColourAt(X, Y); });
		Holes.Lit = [Fp](double X, double Y, double& NX, double& NY, double& NZ) { Fp->DrawnUp(X, Y, NX, NY, NZ); };
		Holes.Drawn = [Fp](double X, double Y) { return Fp->DrawnZ(X, Y); };
		Holes.bVariety = bSoil;
		Holes.bLoose = bSoil;
		Holes.Dig = LandCrater::Field::DigOn(Field, Holes.bLoose);
		Holes.Worn = [Fp](const LandField::Rgb8& C) { return Fp->Worn(C); };
		if (Rec.Ground.Steppe.bOn)
		{
			Holes.SetEarth("blackearth");
		}
		else if (*Field.EarthWord())
		{
			Holes.SetEarth(Field.EarthWord());
		}
		std::vector<LandPlay::Effect> Fx;
		std::vector<LandPlay::Noise> Noises;
		std::vector<LandPlay::Loss> Losses;
		const double Step = 0.05;
		double Battle = 0.0, NextLook = 30.0;
		long long Looked = 0;
		Sums Now;
		std::vector<float> Shown;
		while (Battle < Rec.End + 6.0)
		{
			const double From = Battle;
			Battle += Step;
			Fx.clear();
			Noises.clear();
			Losses.clear();
			Replay.Step(From, Battle, Fx, Noises, Losses);
			for (const LandPlay::Effect& E : Fx)
			{
				if ((E.Kind != LandPlay::FxKind::Shell && E.Kind != LandPlay::FxKind::Size) || E.bArmour)
				{
					continue;
				}
				const LandField::Surface Under = Field.At(E.At.X, E.At.Y);
				if (Under.What == LandField::Drawn::Floor || Under.What == LandField::Drawn::Wall || Under.What == LandField::Drawn::Water)
				{
					continue;
				}
				if (Holes.Add(E.At.X, E.At.Y, E.Name, E.CalibreMm, std::string(Under.Fx), E.Way.X, E.Way.Y))
				{
					Holes.TakeCuts();
					Holes.TakeChanged();
				}
			}
			if (Battle >= NextLook)
			{
				Pieces(Holes, Rec.Key.c_str(), Battle, Now, nullptr, Shown);
				Looked += Now.Pieces;
				NextLook += 30.0;
			}
		}
		std::vector<LandField::Mesh> Bare;
		Pieces(Holes, Rec.Key.c_str(), Battle, Now, &Bare, Shown);
		Looked += Now.Pieces;
		Hold(Holes.Count() > 100, "%s: only %d holes were laid: the recording was not played", Rec.Key.c_str(), Holes.Count());
		// (with loose lumps in every hole, every piece has something to leave out)
		Hold(Now.Pieces > 0 && (!bSoil || Now.PiecesBare * 10 >= Now.Pieces * 9), "%s: only %lld of %lld pieces of the holes get a bare level", Rec.Key.c_str(), Now.PiecesBare, Now.Pieces);
		const double TrisOff = 1.0 - static_cast<double>(Now.BareTris) / static_cast<double>(std::max(1LL, Now.Tris));
		const double PointsOff = 1.0 - static_cast<double>(Now.BarePoints) / static_cast<double>(std::max(1LL, Now.Points));
		// (a clod is under 0.6 m, a lump under a hand: no loose triangle longer than a metre, none thrown far past the soil)
		Hold(Now.LongestEdge < 1.0, "%s: a triangle taken for loose soil is %.2f m long", Rec.Key.c_str(), Now.LongestEdge);
		Hold(Now.FarthestOff < 6.0, "%s: a triangle taken for loose soil lies %.1f m past its hole's thrown soil", Rec.Key.c_str(), Now.FarthestOff);
		const char* const Told = bSnow ? "under snow" : bSoil ? "variety and loose soil" : "release 1's holes";
		const double ClodsStay = static_cast<double>(Now.Stay[0]) / static_cast<double>(std::max(1LL, Now.Lots[0])), LumpsStay = static_cast<double>(Now.Stay[1]) / static_cast<double>(std::max(1LL, Now.Lots[1]));
		if (bSnow)
		{
			// (dark clods and sooty spray on white: they show from far off and must stay; the lumps lie on the soil and go)
			Hold(ClodsStay > 0.8 && LumpsStay < 0.02, "%s, %s: %.0f %% of the holes keep their clods and spray and %.0f %% their lumps (looked for: nearly all, and nearly none)", Rec.Key.c_str(), Told,
				100.0 * ClodsStay, 100.0 * LumpsStay);
			Hold(TrisOff > 0.28 && TrisOff < 0.45, "%s, %s: the bare level takes %.0f %% of the triangles off (looked for: the lumps, about 37)", Rec.Key.c_str(), Told, 100.0 * TrisOff);
		}
		else if (bSoil)
		{
			// (how many holes' clods stand out goes by the field's looks, and is said below; the lumps lie on the hole's
			// own soil in every land, and with them alone a third is off)
			Hold(LumpsStay < 0.1, "%s, %s: %.0f %% of the holes keep their lumps (looked for: none: they lie on the hole's own soil)", Rec.Key.c_str(), Told, 100.0 * LumpsStay);
			Hold(TrisOff > 0.30 && TrisOff < 0.70 && PointsOff > 0.30 && PointsOff < 0.80, "%s: the bare level takes %.0f %% of the triangles and %.0f %% of the points off (looked for: 37 to 57 and 40 to 70)",
				Rec.Key.c_str(), 100.0 * TrisOff, 100.0 * PointsOff);
		}
		else
		{
			Hold(TrisOff > 0.05 && TrisOff < 0.50, "%s, release 1's holes: the bare level takes %.0f %% of the triangles off (looked for: their clods where they do not stand out, up to a fifth)",
				Rec.Key.c_str(), 100.0 * TrisOff);
		}
		std::printf("%s (%s): %d holes in %lld pieces at %.0f s, %lld triangles on %lld points whole; bare %lld on %lld (%.0f %% and %.0f %% off); %lld pieces looked at in all\n", Rec.Key.c_str(),
			Told, Holes.Count(), Now.Pieces, Battle, Now.Tris, Now.Points, Now.BareTris, Now.BarePoints, 100.0 * TrisOff, 100.0 * PointsOff, Looked);
		// (the lengths on a line of their own: a hole's middle and its lumps' tops take two random numbers in one call's
		// arguments (LandCrater.cpp's Lay), which g++ and clang++ draw in a different order, so the two lay those points
		// up to 3 cm apart and run.sh leaves this line out when it holds one compiler's holes against the other's)
		std::printf("  (lengths) loose soil's longest edge %.2f m, its farthest %.1f m past the thrown soil\n", Now.LongestEdge, Now.FarthestOff);
		std::printf("  %lld triangles of water, all kept; %lld pieces of cut clods taken with them\n", Now.Water, Now.CutLeft);
		std::printf("  standing out and kept: the clods and spray of %lld holes in %lld (the most %.0f of 255 against %.0f), the lumps of %lld in %lld (the most %.0f)\n", Now.Stay[0], Now.Lots[0],
			Now.MostShown[0], static_cast<double>(LandCrater::Field::LooseShowsOver), Now.Stay[1], Now.Lots[1], Now.MostShown[1]);
		// (the general's two views: 250 m over the fight's middle, 225 m back from it, from the south and from the north)
		std::vector<double> Xs, Ys;
		for (const LandCrater::Field::Hole& H : Holes.All())
		{
			Xs.push_back(H.X);
			Ys.push_back(H.Y);
		}
		if (!Xs.empty())
		{
			std::nth_element(Xs.begin(), Xs.begin() + static_cast<std::ptrdiff_t>(Xs.size() / 2), Xs.end());
			std::nth_element(Ys.begin(), Ys.begin() + static_cast<std::ptrdiff_t>(Ys.size() / 2), Ys.end());
			const double Cx = Xs[Xs.size() / 2], Cy = Ys[Ys.size() / 2], Cz = Field.HeightAt(Cx, Cy);
			for (int Side = -1; Side <= 1; Side += 2)
			{
				long long Whole = 0, Drawn = 0;
				int Far = 0;
				FromAbove(Holes, Bare, Cx, Cy + 225.0 * Side, Cz + 250.0, Whole, Drawn, Far);
				std::printf("  the general's height, from the %s: %lld triangles of holes whole, %lld with the far level (%d of %lld pieces bare, %.0f %% off)\n", Side < 0 ? "south" : "north", Whole,
					Drawn, Far, Now.Pieces, Whole ? 100.0 * (1.0 - static_cast<double>(Drawn) / static_cast<double>(Whole)) : 0.0);
				if (bSoil)
				{
					Hold(Drawn * 10 < Whole * 8, "%s, %s: from the general's height the far level takes under a fifth off", Rec.Key.c_str(), Told);
				}
			}
		}
		return true;
	}
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::printf("usage: land_crater_far_test <recording.json> [...]\n");
		return 2;
	}
	// (Bare refuses what does not fit)
	{
		LandField::Mesh One, Out;
		LandField::ThinPaint Paint;
		One.Positions = { 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0 };
		One.Normals = { 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1 };
		One.Colours.assign(4, LandField::Rgb8{ 1, 2, 3 });
		One.Triangles = { 0, 1, 2, 1, 3, 2 };
		Hold(!LandCraterFar::Bare(One, { 0, 0 }, nullptr, Out, Paint) && Out.Empty(), "Bare makes a level of a mesh with no loose soil");
		Hold(!LandCraterFar::Bare(One, { 1, 1 }, nullptr, Out, Paint) && Out.Empty(), "Bare makes a level with nothing in it");
		Hold(!LandCraterFar::Bare(One, { 1 }, nullptr, Out, Paint) && Out.Empty(), "Bare takes a list that does not fit the mesh");
		LandField::ThinPaint Short;
		Short.Colours.assign(3, LandField::Rgb8{ 0, 0, 0 });
		Short.Whole.assign(3, 0);
		Hold(!LandCraterFar::Bare(One, { 0, 1 }, &Short, Out, Paint) && Out.Empty(), "Bare takes paint that does not fit the mesh");
		Hold(LandCraterFar::Bare(One, { 0, 1 }, nullptr, Out, Paint) && Out.Tris() == 1 && Out.Points() == 3, "Bare does not make the one triangle left");
	}
	LayAlone();
	for (int K = 1; K < Count; ++K)
	{
		if (!Play(Words[K], true, false) || !Play(Words[K], false, false) || (K == 1 && !Play(Words[K], true, true)))
		{
			++Faults;
		}
	}
	std::printf("%lld checks, %d faults\n", Checks, Faults);
	return Faults == 0 ? 0 : 1;
}
