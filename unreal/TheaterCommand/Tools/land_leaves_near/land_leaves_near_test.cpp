// The cloud test of a beet field's folded leaves only near the eye (tc.Speed.LeavesNear, 0 as it comes): the game's own
// LandField, LandCarpet and LandLeavesNear, no engine. What it holds:
//
//  1. Which kinds are taken: the beet row and no other, in farmland, in Normandy, on the steppe and at a city's edge with
//     its gardens; without the row "beetrows" none.
//  2. The flat form (LandLeavesNear::Lean). Each leaf's sheet keeps every section of the whole leaf's outline to the bit,
//     its edges' normals too; the underside lies within 25 mm of the whole one's; every triangle turns the way the whole
//     leaf's do at that place (nothing inside out: clutter is drawn from one side only); no point goes unused; fewer than
//     half the triangles and points; nothing else of the base changes; a flat row is not taken again.
//  3. The carpet with the kind's line at LandLeavesNear::To and a twin, walked through the thickest beet: nothing lost and
//     nothing twice beside a carpet without the line; no row whose square is within To less the sway of the eye lies in
//     the lean mesh, none past To and the sway in the whole one.
//  4. Said: what all the beet round the eye sends with and without, and the places changed a metre walked.
//
// Not held here: the engine's half (ALandBattle::LayThings and LayClutter in Battle/LandBattle.cpp), which only Unreal's
// compiler and the Mac can check; tests/waste-leaves-near.test.ts holds its lines in the sources. Nor what can be seen:
// the pictures drawn both ways (Tools/land_field's LAND_FIELD_LEAVES_NEAR) and the Mac's stills.
// Usage: land_leaves_near_test <normandy recording.json>. LAND_FIELD_TRIAL: the land rows on.
#include "Battle/LandCarpet.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandGrass.h"
#include "Battle/LandJson.h"
#include "Battle/LandLeavesNear.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Fails = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (!bOk)
		{
			++Fails;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	/** The land rows on in the update of 26 December 2026 (the Mac update manager's ship list). */
	const char* const Saturday = "houses,church,walltop,spruce,edge,rice,plain,america,leaftrees,filmtrees,gritty,rollingground,farhills,bankfaces,armourskin,openhatches,runs,crouch,tagroom,deserthouses,"
		"southhouses,desertland,leave,findmen,sprucedepth,fullcorn,beetrows,haycocks,fieldmonths,loosesoil,city,citywalls,ruinash,lowsunshade,worndown,openroads,farcrowns,cityfar,outskirts,citywrecks,fieldrows,"
		"thickgrass,longshadows,filmsky,trenches,riverwater,hours,wallwork,trackprints,openshot,climate,builtcells,rivers,bridgeonly,knockdown,bigtrees,trigh,wet,worn,captured,landtracers,hotscraps,launchers,screenfilm";

	using V = double[3];
	void Way(const LandField::Mesh& M, size_t T, V& Out)
	{
		const uint32_t* P = &M.Triangles[3 * T];
		V A, B;
		for (size_t K = 0; K < 3; ++K)
		{
			A[K] = static_cast<double>(M.Positions[3 * P[1] + K]) - M.Positions[3 * P[0] + K];
			B[K] = static_cast<double>(M.Positions[3 * P[2] + K]) - M.Positions[3 * P[0] + K];
		}
		Out[0] = A[1] * B[2] - A[2] * B[1];
		Out[1] = A[2] * B[0] - A[0] * B[2];
		Out[2] = A[0] * B[1] - A[1] * B[0];
	}
	double Dot(const V& A, const V& B) { return A[0] * B[0] + A[1] * B[1] + A[2] * B[2]; }
	/** How far a point lies from a triangle's three sides and corners, metres, whichever is nearest. */
	double Off(const LandField::Mesh& M, size_t P, const LandField::Mesh& Of, size_t From, size_t To)
	{
		double Least = 1e9;
		for (size_t T = From; T < To; ++T)
		{
			const uint32_t* I = &Of.Triangles[3 * T];
			for (double A = 0.0; A <= 1.0; A += 0.05)
			{
				for (double B = 0.0; A + B <= 1.0001; B += 0.05)
				{
					double S = 0.0;
					for (size_t K = 0; K < 3; ++K)
					{
						const double X = (1.0 - A - B) * Of.Positions[3 * I[0] + K] + A * Of.Positions[3 * I[1] + K] + B * Of.Positions[3 * I[2] + K] - M.Positions[3 * P + K];
						S += X * X;
					}
					Least = std::min(Least, S);
				}
			}
		}
		return std::sqrt(Least);
	}

	void TestForm(const LandField::BaseMesh& Whole, const std::string& Name)
	{
		const LandField::BaseMesh Lean = LandLeavesNear::Lean(Whole);
		const LandField::Mesh& W = Whole.Near;
		const LandField::Mesh& L = Lean.Near;
		const std::vector<LandLeavesNear::Leaf> Leaves = LandLeavesNear::LeavesOf(W);
		std::printf("  a metre of row whole: %zu triangles on %zu points, %zu leaves; flat: %zu on %zu; drawn to %.0f m\n", W.Tris(), W.Points(), Leaves.size(), L.Tris(), L.Points(), static_cast<double>(Whole.FarFrom));
		Check(2 * L.Tris() < W.Tris() && 2 * L.Points() < W.Points(), Name + ": a flat row is less than half the triangles and points");
		Check(L.Normals.size() == 3 * L.Points() && L.Colours.size() == L.Points() && L.Uvs.size() == (W.Uvs.empty() ? 0 : 2 * L.Points()) && L.Marks.size() == (W.Marks.empty() ? 0 : L.Points()), Name + ": each point has all the whole one's have");
		std::vector<int> Used(L.Points(), 0);
		bool bIn = true;
		for (const uint32_t I : L.Triangles)
		{
			bIn = bIn && I < L.Points();
			if (I < L.Points()) ++Used[I];
		}
		Check(bIn && std::count(Used.begin(), Used.end(), 0) == 0, Name + ": every triangle's points are there and no point goes unused");
		size_t P = 0, T = 0;
		bool bOutline = true, bTurned = true, bUnder = true;
		double Farthest = 0.0;
		for (const LandLeavesNear::Leaf& One : Leaves)
		{
			const size_t N = One.Left.Sections, Sheet = 2 * N - 3;
			for (size_t S = 0; S < N; ++S)
			{
				const size_t A = One.Left.Point0 + 2 * S + 1, B = One.Right.Point0 + 2 * S + 1;
				bOutline = bOutline && std::memcmp(&L.Positions[3 * P], &W.Positions[3 * A], 12) == 0 && std::memcmp(&L.Normals[3 * P], &W.Normals[3 * A], 12) == 0;
				++P;
				if (S + 1 == N) break;
				bOutline = bOutline && std::memcmp(&L.Positions[3 * P], &W.Positions[3 * B], 12) == 0 && std::memcmp(&L.Normals[3 * P], &W.Normals[3 * B], 12) == 0;
				++P;
			}
			// (a sheet's triangle against the two halves' between the same sections; the underside's against the whole one's
			// that lie nearest along it)
			for (size_t K = 0; K < Sheet; ++K)
			{
				V Is, A, B;
				Way(L, T + K, Is);
				Way(W, One.Left.Tri0 + std::min(K, One.Left.Tris - 1), A);
				Way(W, One.Right.Tri0 + std::min(K, One.Right.Tris - 1), B);
				bTurned = bTurned && Dot(Is, A) + Dot(Is, B) > 0.0;
			}
			T += Sheet;
			for (size_t K = 0; K < 3; ++K)
			{
				V Is, A;
				Way(L, T + K, Is);
				Way(W, One.Under.Tri0 + (K < 2 ? 0 : One.Under.Tris - 1), A);
				bTurned = bTurned && Dot(Is, A) > 0.0;
			}
			for (size_t K = 0; K < 5; ++K)
			{
				const double D = Off(L, P + K, W, One.Under.Tri0, One.Under.Tri0 + One.Under.Tris);
				Farthest = std::max(Farthest, D);
			}
			bUnder = bUnder && std::memcmp(&L.Positions[3 * P], &W.Positions[3 * One.Under.Point0], 24) == 0;
			P += 5;
			T += 3;
		}
		std::printf("  the undersides' points at most %.0f mm from the whole ones'\n", 1000.0 * Farthest);
		Check(P == L.Points() && T == L.Tris(), Name + ": a flat row is its leaves' sheets and undersides and nothing else");
		Check(bOutline, Name + ": each sheet has every section of the whole leaf's outline, places and normals to the bit");
		Check(bTurned, Name + ": no triangle is turned the other way from the whole leaf's");
		Check(bUnder && Farthest < 0.025, Name + ": the undersides keep their feet, and lie within 25 mm of the whole ones");
		Check(Lean.Name == Whole.Name && Lean.FarFrom == Whole.FarFrom && Lean.Radius == Whole.Radius && Lean.Height == Whole.Height && Lean.bGrass == Whole.bGrass && Lean.Paint == Whole.Paint && Lean.Class == Whole.Class
			&& Lean.Cards.Empty() && Lean.Far.Empty() && Lean.Mid.Empty(), Name + ": nothing else of the row changes");
		Check(!LandLeavesNear::Leafy(Lean) && LandLeavesNear::Flat(L).Triangles == L.Triangles, Name + ": a flat row is not taken again");
	}

	/** A carpet with the meshes its steps make of it (kept packed, as the game keeps them). */
	struct Laid
	{
		LandCarpet::Squares Carpet;
		std::vector<std::vector<LandField::Placed>> Meshes;
		long long Changes = 0;
		void SetUp(const LandField::Ground& G, bool bLine)
		{
			const size_t Kinds = static_cast<size_t>(LandField::Base::Count), Beet = static_cast<size_t>(LandField::Base::Beet);
			const bool bSlabs = G.BaseOf(LandField::Base::Wheat).bGrass;
			Carpet.Reach.assign(Kinds, 1e9);
			Carpet.Close.assign(Kinds, 0);
			Carpet.Clear.assign(Kinds, 0.0);
			Carpet.ShadowTo.assign(Kinds, 0.0);
			Carpet.Twin.assign(2 * Kinds, -1);
			Carpet.EyeReach = bSlabs ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf;
			for (size_t K = 0; K < Kinds; ++K)
			{
				const LandField::BaseMesh& M = G.BaseOf(static_cast<LandField::Base>(K));
				if (M.Far.Empty()) Carpet.Reach[K] = static_cast<double>(M.FarFrom) + 12.0;
				Carpet.Close[K] = bSlabs && !M.bGrass ? 1 : 0;
			}
			Carpet.CopyOf = [](const LandField::Placed& One) -> int32_t { return One.Kind == LandField::Base::Beet ? static_cast<int32_t>(One.Kind) : -1; };
			if (bLine)
			{
				Carpet.ShadowTo[Beet] = LandLeavesNear::To;
				Carpet.Twin[Beet] = static_cast<int32_t>(Kinds + Beet);
			}
			Meshes.assign(2 * Kinds, {});
		}
		void Step(const LandField::Ground& G, double X, double Y, bool bCut, double Now)
		{
			std::vector<LandCarpet::Op> Ops;
			const LandCarpet::Tally T = Carpet.Update(G, X, Y, X + 10.0, Y, bCut, 4, Now, Ops);
			Changes += T.Put + T.Moved;
			for (const LandCarpet::Op& O : Ops)
			{
				if (O.Copy < 0)
				{
					for (std::vector<LandField::Placed>& M : Meshes) M.clear();
					continue;
				}
				std::vector<LandField::Placed>& M = Meshes[static_cast<size_t>(O.Copy)];
				if (O.bPop) M.pop_back();
				else if (static_cast<size_t>(O.Slot) == M.size()) M.push_back(O.Thing);
				else M[static_cast<size_t>(O.Slot)] = O.Thing;
			}
		}
		std::map<std::pair<float, float>, int> Things() const
		{
			std::map<std::pair<float, float>, int> Out;
			for (const std::vector<LandField::Placed>& M : Meshes)
				for (const LandField::Placed& P : M) ++Out[{ P.X, P.Y }];
			return Out;
		}
	};

	/** A thing's square's nearest point to the eye; Slack: the most or the least of the squares it may be in (a place on
	 * a square's very edge can count for either after rounding). */
	double NearestOf(const LandField::Placed& P, double EyeX, double EyeY, bool bMost)
	{
		const double Side = LandCarpet::Squares::Side;
		double Got = bMost ? 0.0 : 1e9;
		for (const double DX : { -0.01, 0.01 })
			for (const double DY : { -0.01, 0.01 })
			{
				const double X0 = std::floor((P.X + DX) / Side) * Side, Y0 = std::floor((P.Y + DY) / Side) * Side;
				const double D = std::hypot(std::max({ X0 - EyeX, 0.0, EyeX - (X0 + Side) }), std::max({ Y0 - EyeY, 0.0, EyeY - (Y0 + Side) }));
				Got = bMost ? std::max(Got, D) : std::min(Got, D);
			}
		return Got;
	}

	void TestCarpet(const LandField::Ground& G, const LandField::Field& Words, const std::string& Name)
	{
		double BestX = 0.0, BestY = 0.0;
		size_t Best = 0;
		std::vector<LandField::Placed> Box;
		for (double Y = 128.0; Y + 192.0 < Words.Rows * Words.Cell; Y += 64.0)
			for (double X = 128.0; X + 192.0 < Words.Cols * Words.Cell; X += 64.0)
			{
				Box.clear();
				G.Clutter(X, Y, X + 64.0, Y + 64.0, Box);
				const size_t Here = static_cast<size_t>(std::count_if(Box.begin(), Box.end(), [](const LandField::Placed& P) { return P.Kind == LandField::Base::Beet; }));
				if (Here > Best)
				{
					Best = Here;
					BestX = X + 32.0;
					BestY = Y + 32.0;
				}
			}
		if (Best < 1000)
		{
			std::printf("  no beet field to stand in here (at most %zu metres of row in a square of 64 m)\n", Best);
			return;
		}
		Laid With, Today;
		With.SetUp(G, true);
		Today.SetUp(G, false);
		const LandField::BaseMesh& Whole = G.BaseOf(LandField::Base::Beet);
		const LandField::Mesh Flat = LandLeavesNear::Flat(Whole.Near);
		const size_t Own = static_cast<size_t>(LandField::Base::Beet), Twin = Own + static_cast<size_t>(LandField::Base::Count);
		const double Sway = LandCarpet::Squares::ReachSway;
		double X = BestX - 12.0, Y = BestY - 5.0, Now = 0.0, Walked = 0.0;
		bool bSame = true, bNear = true, bFar = true;
		double Lean = 0.0, All = 0.0;
		const auto Shown = [&X, &Y, &Whole](const LandField::Placed& P) { return std::hypot(P.X - X, P.Y - Y) <= Whole.FarFrom; };
		With.Step(G, X, Y, true, Now);
		Today.Step(G, X, Y, true, Now);
		for (int K = 0; K < 60 + 600; ++K)
		{
			// (stood two seconds, then a man walking some 32 m)
			const double DX = K < 60 ? 0.0 : 0.05, DY = K < 60 ? 0.0 : 0.02;
			X += DX;
			Y += DY;
			Walked += std::hypot(DX, DY);
			Now += 1.0 / 30.0;
			With.Step(G, X, Y, false, Now);
			Today.Step(G, X, Y, false, Now);
			if (K == 59)
			{
				With.Changes = 0;
				Today.Changes = 0;
			}
			if (K % 20 != 0) continue;
			bSame = bSame && With.Things() == Today.Things();
			for (const LandField::Placed& P : With.Meshes[Own])
			{
				bNear = bNear && NearestOf(P, X, Y, true) > LandLeavesNear::To - Sway - 1e-6;
				if (K >= 60 && Shown(P)) Lean += 1.0;
			}
			for (const LandField::Placed& P : With.Meshes[Twin])
			{
				bFar = bFar && NearestOf(P, X, Y, false) < LandLeavesNear::To + Sway + 1e-6;
				if (K >= 60 && Shown(P)) All += 1.0;
			}
		}
		All += Lean;
		Check(bSame, Name + ": the same rows are laid as without the line, none lost and none twice");
		Check(bNear, Name + ": no row whose square is within 16 m of the eye is flat");
		Check(bFar, Name + ": none whose square is past 24 m is whole");
		const double Steps = 30.0, Was = All * static_cast<double>(Whole.Near.Tris()) / Steps, Is = Was - Lean * static_cast<double>(Whole.Near.Tris() - Flat.Tris()) / Steps;
		const double WasP = All * static_cast<double>(Whole.Near.Points()) / Steps, IsP = WasP - Lean * static_cast<double>(Whole.Near.Points() - Flat.Points()) / Steps;
		Check(Is < 0.8 * Was, Name + ": in a beet field a fifth of its triangles and more go");
		std::printf("  round an eye walking %.0f m from %.0f, %.0f: %.0f metres of row, %.0f %% of them flat; %.2f million triangles for %.2f (%.0f %% fewer), %.2f million points for %.2f; places changed a metre walked %.0f for %.0f\n",
			Walked, BestX - 12.0, BestY - 5.0, All / Steps, 100.0 * Lean / All, Is / 1e6, Was / 1e6, 100.0 * (1.0 - Is / Was), IsP / 1e6, WasP / 1e6, static_cast<double>(With.Changes) / Walked, static_cast<double>(Today.Changes) / Walked);
	}
}

int main(int Argc, char** Argv)
{
	std::string Text, Error;
	LandFeed::Recording Rec;
	if (Argc < 2 || !LandJson::ReadFile(Argv[1], Text))
	{
		std::printf("usage: land_leaves_near_test <normandy recording.json>\n");
		return 2;
	}
	LandFeed::AddPatrolMen(Text);
	if (!LandFeed::ReadRecording(Text, Rec, Error))
	{
		std::printf("FAULT: %s\n", Error.c_str());
		return 2;
	}
	const char* Asked = std::getenv("LAND_FIELD_TRIAL");
	const std::string Trial = Asked && *Asked ? Asked : Saturday;
	struct Land
	{
		const char* Name;
		const char* Look; // (null: the recording's own)
		double Lat, Lon;
		int Month;
		const char* Terrain;
		bool bRows;
	};
	const Land Lands[] = { { "Normandy", nullptr, 0.0, 0.0, 0, nullptr, true }, { "Normandy as farmland in July", "farmland", 49.2, 28.5, 7, "plains", true }, { "the steppe in July", "steppe", 51.0, 36.7, 7, "plains", true },
		{ "Changsha in June", "rice", 28.2, 113.0, 6, "plains", true }, { "Cassino in May", "med", 41.5, 13.8, 5, "hills", true }, { "Normandy without the row", nullptr, 0.0, 0.0, 0, nullptr, false } };
	for (const Land& Of : Lands)
	{
		LandField::Field Words = LandSight::FieldOf(Rec);
		if (Of.Look)
		{
			Words.Look = Of.Look;
			Words.Lat = Of.Lat;
			Words.Lon = Of.Lon;
			Words.Month = Of.Month;
			Words.Terrain = Of.Terrain;
		}
		Words.Trial = Trial;
		if (!Of.bRows)
		{
			const size_t At = Words.Trial.find("beetrows,");
			if (At != std::string::npos) Words.Trial.erase(At, 9);
		}
		const LandField::Ground G(Words);
		std::string Taken;
		int Others = 0;
		for (int K = 0; K < static_cast<int>(LandField::Base::Count); ++K)
		{
			if (!LandLeavesNear::Leafy(G.BaseOf(static_cast<LandField::Base>(K)))) continue;
			Taken += (Taken.empty() ? "" : ", ") + G.BaseOf(static_cast<LandField::Base>(K)).Name;
			Others += K != static_cast<int>(LandField::Base::Beet) ? 1 : 0;
		}
		std::printf("%s: taken: %s\n", Of.Name, Taken.empty() ? "nothing" : Taken.c_str());
		Check(Others == 0, std::string(Of.Name) + ": nothing but the beet row is taken");
		const bool bBeet = LandLeavesNear::Leafy(G.BaseOf(LandField::Base::Beet));
		Check(bBeet || Of.Name != Lands[0].Name, std::string(Of.Name) + ": the beet row is taken");
		Check(!bBeet || Of.bRows, std::string(Of.Name) + ": without the row \"beetrows\" nothing is");
		if (bBeet)
		{
			TestForm(G.BaseOf(LandField::Base::Beet), Of.Name);
			TestCarpet(G, Words, Of.Name);
		}
	}
	std::printf("%d checks, %d failed\n", Checks, Fails);
	return Fails == 0 ? 0 : 1;
}
