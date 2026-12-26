// The cloud test of the paddy's single blades only near the eye (tc.Speed.BladesNear, 0 as it comes): the game's own
// LandField, LandGrass, LandCarpet and LandBladesNear, no engine. What it holds:
//
//  1. Which kinds are taken. In rice country (Changsha in May, June and October, Kyushu's hills in August, Korea in
//     October) one kind of clutter is cards and many thin solid blades (LandBladesNear::Bladed): the patch of rice. The
//     paddy's bank beside it, a slab of grass too, is not (its solid part is its earth), nor any tuft, bundle or drill
//     row. In Normandy, on the steppe, in farmland, the jungle, the desert and the Mediterranean no kind is: there
//     the switch makes nothing and changes nothing.
//  2. The lean form (LandBladesNear::Lean). Its cards are the whole patch's to the bit; its solid part is the whole
//     one's first blade, both its faces, the same points and triangles to the bit and in the same order, and not
//     empty (a thing with no solid blade at all is laid by neither the game nor the painter); nothing else of the base
//     changes (where it ends, its size, how it is painted).
//  3. The carpet, set up as ALandBattle::MakeField sets it up (the kind's line at LandBladesNear::To, a twin for its
//     mesh), walked, ridden and cut through the rice beside a carpet without the line: after every update the same
//     things are laid as without it, none lost and none twice; every patch whose square's nearest point is within
//     To less the carpet's sway (21 m) of the eye is whole, and none is whole whose square is past To and the sway
//     (29 m); each mesh holds what the carpet says it holds.
//  4. Turned to 2 and back as ALandBattle::LayClutter turns it (the line moved out, the squares marked): a second
//     later every patch is whole; turned back, a second later the same as before.
//  5. Said: a patch's triangles and points whole and lean, its blades' breadth, what the squares round a low eye send
//     with and without, and how many more patches change mesh a metre walked.
//
//  6. The corn. Where the thick grass is on, a bundle of corn (Base::Wheat) is cards and a few thin solid blades in
//     every land: too few to be taken for a twin of its own (not Bladed), but cards and thin blades (ThinBlades), so
//     the game makes its unshadowed mesh lean, since the corn has its shadowed twin already. Its lean form is held as
//     the rice's is. In a field with corn to stand in, the carpet as the game sets it up today (the corn's line at 25
//     m, its twin) is walked: no bundle whose square is within 21 m of the eye lies in the unshadowed mesh, the one
//     that is lean, and none past 29 m in the shadowed one; said: the bundles in each and what they send.
//
// Not held here: the engine's half (ALandBattle::MakeField and LayClutter in Battle/LandBattle.cpp), which only
// Unreal's compiler and the Mac can check; tests/waste-blades-near.test.ts holds its lines in the sources. Nor what
// can be seen: the pictures drawn both ways (Tools/land_field's LAND_FIELD_BLADES_NEAR) and the Mac's stills.
// Usage: land_blades_near_test <normandy recording.json> [<steppe recording.json>]. LAND_FIELD_TRIAL: the land rows
// on (default: those of the update of 26 December 2026).
#include "Battle/LandBladesNear.h"
#include "Battle/LandCarpet.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandGrass.h"
#include "Battle/LandJson.h"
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

	std::string Said0(const char* Pattern, double A)
	{
		char Buf[200];
		std::snprintf(Buf, sizeof(Buf), Pattern, A);
		return Buf;
	}

	/** The land rows on in the update of 26 December 2026 (the Mac update manager's ship list). */
	const char* const Saturday = "houses,church,walltop,spruce,edge,rice,plain,america,leaftrees,filmtrees,gritty,rollingground,farhills,bankfaces,armourskin,openhatches,runs,crouch,tagroom,deserthouses,"
		"southhouses,desertland,leave,findmen,sprucedepth,fullcorn,beetrows,haycocks,fieldmonths,loosesoil,city,citywalls,ruinash,lowsunshade,worndown,openroads,farcrowns,cityfar,outskirts,citywrecks,fieldrows,"
		"thickgrass,longshadows,filmsky,trenches,riverwater,hours,wallwork,trackprints,openshot,climate,builtcells,rivers,bridgeonly,knockdown,bigtrees,trigh,wet,worn,captured,landtracers,hotscraps,launchers,screenfilm";

	struct Land
	{
		const char* Name;
		const char* Look;
		double Lat, Lon;
		int Month;
		const char* Terrain;
		int Bladed; // how many kinds must be taken (-1: the recording's own land, none)
	};

	bool Read(const char* Path, LandFeed::Recording& Rec)
	{
		std::string Text, Error;
		if (!LandJson::ReadFile(Path, Text))
		{
			std::printf("FAULT: cannot read %s\n", Path);
			return false;
		}
		LandFeed::AddPatrolMen(Text);
		if (!LandFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("FAULT: %s is no recording: %s\n", Path, Error.c_str());
			return false;
		}
		return true;
	}

	uint64_t KeyOf(const LandField::Placed& P)
	{
		uint32_t X = 0, Y = 0;
		std::memcpy(&X, &P.X, 4);
		std::memcpy(&Y, &P.Y, 4);
		return (static_cast<uint64_t>(X) << 32 | Y) ^ (static_cast<uint64_t>(P.Kind) * 0x9E3779B97F4A7C15ull);
	}

	/** A carpet with the meshes its steps make of it (kept packed, as the game keeps them). */
	struct Laid
	{
		LandCarpet::Squares Carpet;
		std::vector<std::vector<LandField::Placed>> Meshes;
		long long Changes = 0;
		bool bSound = true;

		void Step(const LandField::Ground& G, double EyeX, double EyeY, double LookX, double LookY, bool bCut, double Now)
		{
			std::vector<LandCarpet::Op> Ops;
			const LandCarpet::Tally T = Carpet.Update(G, EyeX, EyeY, LookX, LookY, bCut, 4, Now, Ops);
			Changes += T.Put + T.Moved;
			for (const LandCarpet::Op& O : Ops)
			{
				if (O.Copy < 0)
				{
					for (std::vector<LandField::Placed>& M : Meshes) M.clear();
					continue;
				}
				if (Meshes.size() <= static_cast<size_t>(O.Copy)) Meshes.resize(static_cast<size_t>(O.Copy) + 1);
				std::vector<LandField::Placed>& M = Meshes[static_cast<size_t>(O.Copy)];
				if (O.bPop)
				{
					bSound = bSound && !M.empty() && static_cast<size_t>(O.Slot) + 1 == M.size();
					if (!M.empty()) M.pop_back();
				}
				else if (static_cast<size_t>(O.Slot) == M.size()) M.push_back(O.Thing);
				else if (static_cast<size_t>(O.Slot) < M.size()) M[static_cast<size_t>(O.Slot)] = O.Thing;
				else bSound = false;
			}
			for (size_t K = 0; K < Meshes.size(); ++K) bSound = bSound && Carpet.Count(static_cast<int32_t>(K)) == static_cast<int32_t>(Meshes[K].size());
		}
	};

	/** The carpet as ALandBattle::MakeField sets it up: a mesh a kind (the game's nine shades of it are nine such), each
	 * kind's reach, the slabs' wider box, the corn's shadows' line; bBlades: the bladed kinds' line and twins too. */
	void SetUp(Laid& L, const LandField::Ground& G, const std::vector<int>& Bladed, bool bBlades)
	{
		const int Kinds = static_cast<int>(LandField::Base::Count);
		const bool bSlabs = G.BaseOf(LandField::Base::Wheat).bGrass;
		L.Carpet.Reach.assign(static_cast<size_t>(Kinds), 1e9);
		L.Carpet.Close.assign(static_cast<size_t>(Kinds), 0);
		L.Carpet.EyeReach = bSlabs ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf;
		for (int K = 0; K < Kinds; ++K)
		{
			const LandField::BaseMesh& M = G.BaseOf(static_cast<LandField::Base>(K));
			if (M.Far.Empty()) L.Carpet.Reach[static_cast<size_t>(K)] = static_cast<double>(M.FarFrom) + 12.0;
			L.Carpet.Close[static_cast<size_t>(K)] = bSlabs && !M.bGrass ? 1 : 0;
		}
		L.Carpet.CopyOf = [&G](const LandField::Placed& One) -> int32_t { return G.BaseOf(One.Kind).Near.Empty() ? -1 : static_cast<int32_t>(One.Kind); };
		L.Carpet.Clear.assign(static_cast<size_t>(Kinds), 0.0);
		L.Carpet.ShadowTo.assign(static_cast<size_t>(Kinds), 0.0);
		L.Carpet.Twin.assign(static_cast<size_t>(2 * Kinds), -1);
		L.Carpet.ShadowTo[static_cast<size_t>(LandField::Base::Wheat)] = 25.0;
		L.Carpet.Twin[static_cast<size_t>(LandField::Base::Wheat)] = Kinds + static_cast<int32_t>(LandField::Base::Wheat);
		if (bBlades)
		{
			for (const int K : Bladed)
			{
				L.Carpet.ShadowTo[static_cast<size_t>(K)] = LandBladesNear::To;
				L.Carpet.Twin[static_cast<size_t>(K)] = Kinds + K;
			}
		}
	}

	double NearestOf(const LandField::Placed& P, double EyeX, double EyeY)
	{
		const double Side = LandCarpet::Squares::Side;
		const double X0 = std::floor(static_cast<double>(P.X) / Side) * Side, Y0 = std::floor(static_cast<double>(P.Y) / Side) * Side;
		return std::hypot(std::max({ X0 - EyeX, 0.0, EyeX - (X0 + Side) }), std::max({ Y0 - EyeY, 0.0, EyeY - (Y0 + Side) }));
	}

	/** The same for a thing that may lie on its square's very edge (a place worked out in doubles and kept as a float
	 * can land on the next square's first line): the nearest and the farthest of the squares it may be in. */
	void NearestsOf(const LandField::Placed& P, double EyeX, double EyeY, double& Least, double& Most)
	{
		Least = 1e9;
		Most = 0.0;
		for (const double DX : { -0.01, 0.01 })
		{
			for (const double DY : { -0.01, 0.01 })
			{
				LandField::Placed Q = P;
				Q.X = static_cast<float>(static_cast<double>(P.X) + DX);
				Q.Y = static_cast<float>(static_cast<double>(P.Y) + DY);
				const double D = NearestOf(Q, EyeX, EyeY);
				Least = std::min(Least, D);
				Most = std::max(Most, D);
			}
		}
	}

	/** The things a carpet has laid, by what they are (a thing laid in a kind's twin counts as the kind's). */
	std::map<uint64_t, int> Things(const Laid& L)
	{
		std::map<uint64_t, int> Out;
		for (const std::vector<LandField::Placed>& M : L.Meshes)
		{
			for (const LandField::Placed& P : M) ++Out[KeyOf(P)];
		}
		return Out;
	}

	/** 6. The corn: its lean form, and where the game's carpet lays it lean (the unshadowed mesh past the shadows' line). */
	void TestCorn(const LandField::Ground& G, const LandField::Field& Words, const std::string& Name)
	{
		const LandField::BaseMesh& Whole = G.BaseOf(LandField::Base::Wheat);
		if (!Whole.bGrass || Whole.Cards.Empty())
		{
			std::printf("  the corn: no slab of cards here (the thick grass off), so nothing is made of it\n");
			Check(!LandBladesNear::ThinBlades(Whole), Name + ": corn that is no slab of cards is not taken");
			return;
		}
		Check(LandBladesNear::ThinBlades(Whole), Name + ": a bundle of corn is cards and nothing else but thin solid blades");
		Check(!LandBladesNear::Bladed(Whole), Name + ": and too few of them for a twin of its own (it has the shadowed one)");
		const LandField::BaseMesh Lean = LandBladesNear::Lean(Whole);
		const size_t LP = Lean.Near.Points(), LT = Lean.Near.Tris();
		std::printf("  a bundle of corn whole: %zu triangles of blades on %zu points and %zu of cards on %zu; lean: %zu of blades on %zu points and the same cards (%zu triangles on %zu points for %zu on %zu); drawn to %.0f m\n",
			Whole.Near.Tris(), Whole.Near.Points(), Whole.Cards.Tris(), Whole.Cards.Points(), LT, LP, LT + Lean.Cards.Tris(), LP + Lean.Cards.Points(),
			Whole.Near.Tris() + Whole.Cards.Tris(), Whole.Near.Points() + Whole.Cards.Points(), static_cast<double>(Whole.FarFrom));
		// (Its height is not said: LandGrass draws several random numbers inside one call's arguments, which g++ and
		// clang++ take in a different order, so a bundle is 1.01 m high built by the one and 0.99 m by the other, and this
		// test's lines must be the same from both.)
		Check(Lean.Cards.Positions == Whole.Cards.Positions && Lean.Cards.Normals == Whole.Cards.Normals && Lean.Cards.Uvs == Whole.Cards.Uvs && Lean.Cards.Triangles == Whole.Cards.Triangles
			&& Lean.Cards.Colours.size() == Whole.Cards.Colours.size() && std::memcmp(Lean.Cards.Colours.data(), Whole.Cards.Colours.data(), Whole.Cards.Colours.size() * sizeof(LandField::Rgb8)) == 0,
			Name + ": the lean bundle's cards are the whole one's to the bit");
		Check(LT > 0 && LT < Whole.Near.Tris() && LP > 0 && LP < Whole.Near.Points() && LT <= 20 && LP <= 32, Name + ": the lean bundle keeps one solid blade (at most 20 triangles on 32 points), fewer than the whole one's");
		bool bFirst = Lean.Near.Positions.size() == 3 * LP && Lean.Near.Normals.size() == 3 * LP && std::equal(Lean.Near.Positions.begin(), Lean.Near.Positions.end(), Whole.Near.Positions.begin())
			&& std::equal(Lean.Near.Normals.begin(), Lean.Near.Normals.end(), Whole.Near.Normals.begin()) && std::equal(Lean.Near.Triangles.begin(), Lean.Near.Triangles.end(), Whole.Near.Triangles.begin())
			&& std::memcmp(Lean.Near.Colours.data(), Whole.Near.Colours.data(), LP * sizeof(LandField::Rgb8)) == 0 && Lean.Near.Uvs.size() == std::min(Whole.Near.Uvs.size(), 2 * LP)
			&& Lean.Near.Marks.size() == std::min(Whole.Near.Marks.size(), LP);
		for (const uint32_t I : Lean.Near.Triangles) bFirst = bFirst && I < LP;
		Check(bFirst, Name + ": that blade is the whole bundle's first, its points and triangles the same to the bit and in the same order");
		Check(LP % 2 == 0 && LT % 2 == 0 && std::equal(Lean.Near.Positions.begin(), Lean.Near.Positions.begin() + static_cast<std::ptrdiff_t>(3 * LP / 2), Lean.Near.Positions.begin() + static_cast<std::ptrdiff_t>(3 * LP / 2)),
			Name + ": the blade the bundle keeps has both its faces");
		Check(Lean.Name == Whole.Name && Lean.FarFrom == Whole.FarFrom && Lean.Radius == Whole.Radius && Lean.Height == Whole.Height && Lean.bGrass == Whole.bGrass && Lean.Paint == Whole.Paint
			&& Lean.Class == Whole.Class && Lean.Far.Empty() && Lean.Mid.Empty() && Lean.bSight == Whole.bSight,
			Name + ": nothing else of the bundle changes (where it ends, its size, how it is painted)");
		Check(LandBladesNear::Lean(Lean).Near.Tris() == LT, Name + ": a lean bundle is not made leaner again");

		// An eye where the corn stands thickest (the field searched in squares of 64 m), in the carpet as the game has it.
		double BestX = 0.0, BestY = 0.0;
		size_t Best = 0;
		std::vector<LandField::Placed> Box;
		const double Wide = Words.Cols * Words.Cell, Deep = Words.Rows * Words.Cell;
		for (double Y = 128.0; Y + 192.0 < Deep; Y += 64.0)
		{
			for (double X = 128.0; X + 192.0 < Wide; X += 64.0)
			{
				Box.clear();
				G.Clutter(X, Y, X + 64.0, Y + 64.0, Box);
				const size_t Corn = static_cast<size_t>(std::count_if(Box.begin(), Box.end(), [](const LandField::Placed& P) { return P.Kind == LandField::Base::Wheat; }));
				if (Corn > Best)
				{
					Best = Corn;
					BestX = X + 32.0;
					BestY = Y + 32.0;
				}
			}
		}
		if (Best <= 500)
		{
			std::printf("  the corn: none to stand in here (at most %zu bundles in a square of 64 m)\n", Best);
			return;
		}
		Laid Game;
		SetUp(Game, G, {}, false);
		const int Kinds = static_cast<int>(LandField::Base::Count);
		const size_t Own = static_cast<size_t>(LandField::Base::Wheat), Twin = static_cast<size_t>(Kinds) + Own;
		const double Sway = LandCarpet::Squares::ReachSway, To = LandBladesNear::To;
		bool bNearWhole = true, bFarLean = true;
		double Now = 0.0, EyeX = BestX - 40.0, EyeY = BestY - 20.0, Walked = 0.0;
		long long Steps = 0, WholeSum = 0, LeanSum = 0;
		const std::vector<LandField::Placed> None;
		const auto Look = [&](bool bCount)
		{
			const std::vector<LandField::Placed>& Unshadowed = Game.Meshes.size() > Own ? Game.Meshes[Own] : None;
			const std::vector<LandField::Placed>& Shadowed = Game.Meshes.size() > Twin ? Game.Meshes[Twin] : None;
			double Least = 0.0, Most = 0.0;
			for (const LandField::Placed& P : Unshadowed)
			{
				NearestsOf(P, EyeX, EyeY, Least, Most);
				bNearWhole = bNearWhole && Most > To - Sway - 1e-6;
			}
			for (const LandField::Placed& P : Shadowed)
			{
				NearestsOf(P, EyeX, EyeY, Least, Most);
				bFarLean = bFarLean && Least < To + Sway + 1e-6 && P.Kind == LandField::Base::Wheat;
			}
			if (bCount)
			{
				++Steps;
				WholeSum += static_cast<long long>(Shadowed.size());
				LeanSum += static_cast<long long>(Unshadowed.size());
			}
		};
		Game.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, true, Now);
		for (int K = 0; K < 40 + 1200 + 300; ++K)
		{
			// (stood a moment, then a man walking 65 m, then a ride of 124 m looking 60 m ahead)
			const double DX = K < 40 ? 0.0 : K < 1240 ? 0.05 : 0.4, DY = K < 40 ? 0.0 : K < 1240 ? 0.02 : -0.1, Ahead = K < 1240 ? 10.0 : 60.0;
			EyeX += DX;
			EyeY += DY;
			Now += 1.0 / 30.0;
			const double Far = std::hypot(DX, DY) > 0.0 ? Ahead / std::hypot(DX, DY) : 0.0;
			Game.Step(G, EyeX, EyeY, EyeX + (K < 40 ? 10.0 : DX * Far), EyeY + DY * Far, false, Now);
			Walked += std::hypot(DX, DY);
			Look(K >= 40);
		}
		Check(Game.bSound, Name + ": the corn's meshes hold what the carpet says they hold");
		Check(bNearWhole, Name + Said0(": no bundle of corn whose square is within %.0f m of the eye lies in the unshadowed mesh, the lean one", To - Sway));
		Check(bFarLean, Name + Said0(": none whose square is past %.0f m lies in the shadowed mesh, and only corn is in it", To + Sway));
		const double WholeTris = static_cast<double>(Whole.Near.Tris() + Whole.Cards.Tris()), LeanTris = static_cast<double>(LT + Lean.Cards.Tris());
		const double WholePoints = static_cast<double>(Whole.Near.Points() + Whole.Cards.Points()), LeanPoints = static_cast<double>(LP + Lean.Cards.Points());
		const double W = static_cast<double>(WholeSum) / std::max(1LL, Steps), L = static_cast<double>(LeanSum) / std::max(1LL, Steps);
		Check(L > W, Name + ": in standing corn more bundles lie past the line than within it");
		std::printf("  the corn round the eye (all sides, %lld steps over %.0f m from %.0f, %.0f): %.0f bundles in the shadowed meshes and %.0f in the unshadowed; lean those send %.0f triangles and %.0f points for the %.0f and %.0f they were (%.0f %% and %.0f %% fewer); no more places changed, the carpet is the game's own\n",
			Steps, Walked, BestX - 40.0, BestY - 20.0, W, L, W * WholeTris + L * LeanTris, W * WholePoints + L * LeanPoints, (W + L) * WholeTris, (W + L) * WholePoints,
			100.0 * L * (WholeTris - LeanTris) / std::max(1.0, (W + L) * WholeTris), 100.0 * L * (WholePoints - LeanPoints) / std::max(1.0, (W + L) * WholePoints));
	}

	void TestLand(const LandFeed::Recording& Rec, const Land& Of, const std::string& Trial)
	{
		LandField::Field Words = LandSight::FieldOf(Rec);
		if (Of.Bladed >= 0)
		{
			Words.Look = Of.Look;
			Words.Lat = Of.Lat;
			Words.Lon = Of.Lon;
			Words.Month = Of.Month;
			Words.Terrain = Of.Terrain;
		}
		Words.Trial = Trial;
		const LandField::Ground G(Words);
		const std::string Name = Of.Name;
		const int Kinds = static_cast<int>(LandField::Base::Count);

		// 1. Which kinds are taken.
		std::vector<int> Bladed;
		int Slabs = 0;
		for (int K = 0; K < Kinds; ++K)
		{
			const LandField::BaseMesh& M = G.BaseOf(static_cast<LandField::Base>(K));
			Slabs += M.bGrass ? 1 : 0;
			if (LandBladesNear::Bladed(M)) Bladed.push_back(K);
		}
		std::printf("%s: %d kinds are slabs of grass, %d of them cards and many thin blades", Name.c_str(), Slabs, static_cast<int>(Bladed.size()));
		for (const int K : Bladed) std::printf(" (kind %d, \"%s\")", K, G.BaseOf(static_cast<LandField::Base>(K)).Name.c_str());
		std::printf("\n");
		Check(static_cast<int>(Bladed.size()) == std::max(0, Of.Bladed), Name + (Of.Bladed > 0 ? ": one kind is taken, the patch of rice" : ": no kind is taken, so the switch makes nothing here"));
		for (const int K : Bladed)
		{
			Check(K >= static_cast<int>(LandField::Base::Clut0) && K != static_cast<int>(LandField::Base::Wheat) && K != static_cast<int>(LandField::Base::Stalks), Name + ": the kind taken is a region's own clutter, not the corn");
		}
		TestCorn(G, Words, Name);
		if (Bladed.empty())
		{
			return;
		}

		// 2. The lean form.
		const int Kind = Bladed[0];
		const LandField::BaseMesh& Whole = G.BaseOf(static_cast<LandField::Base>(Kind));
		const LandField::BaseMesh Lean = LandBladesNear::Lean(Whole);
		double Broadest = 0.0;
		for (size_t T = 0; T < Whole.Near.Tris(); ++T) Broadest = std::max(Broadest, LandBladesNear::Breadth(Whole.Near, T));
		const float* P0 = &Whole.Near.Positions[0];
		const float* P1 = &Whole.Near.Positions[3];
		const double Foot = std::hypot(static_cast<double>(P1[0]) - P0[0], static_cast<double>(P1[1]) - P0[1], static_cast<double>(P1[2]) - P0[2]);
		std::printf("  a patch whole: %zu triangles of blades on %zu points and %zu of cards on %zu; lean: %zu of blades on %zu points and the same cards; a blade %.1f mm across at its foot, no triangle broader than %.1f mm; %.2f m high, drawn to %.0f m\n",
			Whole.Near.Tris(), Whole.Near.Points(), Whole.Cards.Tris(), Whole.Cards.Points(), Lean.Near.Tris(), Lean.Near.Points(), 1000.0 * Foot, 1000.0 * Broadest, static_cast<double>(Whole.Height), static_cast<double>(Whole.FarFrom));
		Check(Lean.Cards.Positions == Whole.Cards.Positions && Lean.Cards.Normals == Whole.Cards.Normals && Lean.Cards.Uvs == Whole.Cards.Uvs && Lean.Cards.Triangles == Whole.Cards.Triangles
			&& Lean.Cards.Colours.size() == Whole.Cards.Colours.size() && std::memcmp(Lean.Cards.Colours.data(), Whole.Cards.Colours.data(), Whole.Cards.Colours.size() * sizeof(LandField::Rgb8)) == 0,
			Name + ": the lean patch's cards are the whole one's to the bit");
		const size_t LP = Lean.Near.Points(), LT = Lean.Near.Tris();
		Check(LT > 0 && LT < Whole.Near.Tris() && LP > 0 && LP < Whole.Near.Points(), Name + ": the lean patch keeps a solid blade, and fewer than the whole one's");
		Check(LT <= 20 && LP <= 32, Name + ": what it keeps is one blade (at most 20 triangles on 32 points)");
		bool bFirst = Lean.Near.Positions.size() == 3 * LP && Lean.Near.Normals.size() == 3 * LP && std::equal(Lean.Near.Positions.begin(), Lean.Near.Positions.end(), Whole.Near.Positions.begin())
			&& std::equal(Lean.Near.Normals.begin(), Lean.Near.Normals.end(), Whole.Near.Normals.begin()) && std::equal(Lean.Near.Triangles.begin(), Lean.Near.Triangles.end(), Whole.Near.Triangles.begin())
			&& std::memcmp(Lean.Near.Colours.data(), Whole.Near.Colours.data(), LP * sizeof(LandField::Rgb8)) == 0 && Lean.Near.Uvs.size() == std::min(Whole.Near.Uvs.size(), 2 * LP)
			&& Lean.Near.Marks.size() == std::min(Whole.Near.Marks.size(), LP);
		for (const uint32_t I : Lean.Near.Triangles) bFirst = bFirst && I < LP;
		Check(bFirst, Name + ": that blade is the whole patch's first, its points and triangles the same to the bit and in the same order");
		// (both its faces: the second half of its points lies on the first half's places)
		Check(LP % 2 == 0 && LT % 2 == 0 && std::equal(Lean.Near.Positions.begin(), Lean.Near.Positions.begin() + static_cast<std::ptrdiff_t>(3 * LP / 2), Lean.Near.Positions.begin() + static_cast<std::ptrdiff_t>(3 * LP / 2)),
			Name + ": the blade kept has both its faces");
		Check(Lean.Name == Whole.Name && Lean.FarFrom == Whole.FarFrom && Lean.Radius == Whole.Radius && Lean.Height == Whole.Height && Lean.bGrass == Whole.bGrass && Lean.Paint == Whole.Paint
			&& Lean.Class == Whole.Class && Lean.Far.Empty() && Lean.Mid.Empty() && Lean.bSight == Whole.bSight,
			Name + ": nothing else of the patch changes (where it ends, its size, how it is painted)");
		Check(!LandBladesNear::Bladed(Lean), Name + ": a lean patch is not taken again");

		// 3. The carpet. An eye where the rice stands thickest (the field searched in squares of 64 m).
		double BestX = 0.0, BestY = 0.0;
		size_t Best = 0;
		std::vector<LandField::Placed> Box;
		const double Wide = Words.Cols * Words.Cell, Deep = Words.Rows * Words.Cell;
		for (double Y = 128.0; Y + 192.0 < Deep; Y += 64.0)
		{
			for (double X = 128.0; X + 192.0 < Wide; X += 64.0)
			{
				Box.clear();
				G.Clutter(X, Y, X + 64.0, Y + 64.0, Box);
				const size_t Rice = static_cast<size_t>(std::count_if(Box.begin(), Box.end(), [Kind](const LandField::Placed& P) { return static_cast<int>(P.Kind) == Kind; }));
				if (Rice > Best)
				{
					Best = Rice;
					BestX = X + 32.0;
					BestY = Y + 32.0;
				}
			}
		}
		Check(Best > 500, Name + ": the field has rice to walk through");
		Laid With, Without;
		SetUp(With, G, Bladed, true);
		SetUp(Without, G, Bladed, false);
		const int Twin = Kinds + Kind;
		const double Sway = LandCarpet::Squares::ReachSway, To = LandBladesNear::To;
		bool bSame = true, bNearWhole = true, bFarLean = true, bOnce = true;
		double Now = 0.0, EyeX = BestX - 60.0, EyeY = BestY - 30.0;
		long long Steps = 0, WholeSum = 0, LeanSum = 0;
		double Walked = 0.0;
		const auto Look = [&](bool bCount)
		{
			const std::map<uint64_t, int> A = Things(With), B = Things(Without);
			bSame = bSame && A == B;
			for (const auto& [K, N] : A) bOnce = bOnce && N == 1;
			const std::vector<LandField::Placed> None;
			const std::vector<LandField::Placed>& Own = With.Meshes.size() > static_cast<size_t>(Kind) ? With.Meshes[static_cast<size_t>(Kind)] : None;
			const std::vector<LandField::Placed>& Twinned = With.Meshes.size() > static_cast<size_t>(Twin) ? With.Meshes[static_cast<size_t>(Twin)] : None;
			for (const LandField::Placed& P : Own) bNearWhole = bNearWhole && NearestOf(P, EyeX, EyeY) > To - Sway - 1e-6;
			for (const LandField::Placed& P : Twinned) bFarLean = bFarLean && NearestOf(P, EyeX, EyeY) < To + Sway + 1e-6 && static_cast<int>(P.Kind) == Kind;
			if (bCount)
			{
				++Steps;
				WholeSum += static_cast<long long>(Twinned.size());
				LeanSum += static_cast<long long>(Own.size());
			}
		};
		const auto Go = [&](double DX, double DY, int Times, double LookAhead, bool bCount)
		{
			for (int K = 0; K < Times; ++K)
			{
				EyeX += DX;
				EyeY += DY;
				Now += 1.0 / 30.0;
				const double Far = std::hypot(DX, DY) > 0.0 ? LookAhead / std::hypot(DX, DY) : 0.0;
				With.Step(G, EyeX, EyeY, EyeX + DX * Far, EyeY + DY * Far, false, Now);
				Without.Step(G, EyeX, EyeY, EyeX + DX * Far, EyeY + DY * Far, false, Now);
				if (bCount) Walked += std::hypot(DX, DY);
				Look(bCount);
			}
		};
		// (a first frame, then the far squares follow a few a frame)
		With.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, true, Now);
		Without.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, true, Now);
		Look(false);
		Go(0.0, 0.0, 40, 10.0, false);
		const long long Before = With.Changes, BeforeWithout = Without.Changes;
		Go(0.05, 0.02, 1200, 10.0, true);  // a man walking, 1.6 m a second, 65 m
		Go(0.4, -0.1, 300, 60.0, true);    // a ride at 12 m a second, looking 60 m ahead, 124 m
		Go(-0.3, 0.35, 300, 20.0, true);   // and back across it
		const long long Moved = With.Changes - Before, MovedWithout = Without.Changes - BeforeWithout;
		// (a cut to the far side of the patch and back)
		EyeX += 90.0;
		Now += 1.0 / 30.0;
		With.Step(G, EyeX, EyeY, EyeX - 30.0, EyeY, true, Now);
		Without.Step(G, EyeX, EyeY, EyeX - 30.0, EyeY, true, Now);
		Look(false);
		Go(0.0, 0.0, 40, 30.0, false);
		EyeX = BestX;
		EyeY = BestY;
		Now += 1.0 / 30.0;
		With.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, true, Now);
		Without.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, true, Now);
		Look(false);
		Go(0.0, 0.0, 40, 10.0, false);
		Check(With.bSound && Without.bSound, Name + ": each mesh holds what the carpet says it holds, a place given back off its end");
		Check(bSame, Name + ": with the line the carpet lays the same things as without it, at every step");
		Check(bOnce, Name + ": nothing is laid twice");
		Check(bNearWhole, Name + Said0(": every patch whose square is within %.0f m of the eye is whole", To - Sway));
		Check(bFarLean, Name + Said0(": no patch is whole whose square is past %.0f m, and only rice is in the rice's twin", To + Sway));

		// 4. Turned to 2 and back, as LayClutter turns it.
		const std::vector<LandField::Placed> Stood = With.Meshes[static_cast<size_t>(Twin)];
		const size_t StoodLean = With.Meshes[static_cast<size_t>(Kind)].size();
		With.Carpet.ShadowTo[static_cast<size_t>(Kind)] = 1.0e9;
		With.Carpet.Mark(EyeX, EyeY, 96.0);
		With.Carpet.Mark(EyeX + 10.0, EyeY, 48.0);
		Now += 1.05;
		With.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, false, Now);
		Without.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, false, Now);
		Check(With.Meshes[static_cast<size_t>(Kind)].empty() && With.Meshes[static_cast<size_t>(Twin)].size() == Stood.size() + StoodLean && Things(With) == Things(Without) && With.bSound,
			Name + ": turned to 2, a second later every patch is laid whole, and the same patches");
		With.Carpet.ShadowTo[static_cast<size_t>(Kind)] = To;
		With.Carpet.Mark(EyeX, EyeY, 96.0);
		With.Carpet.Mark(EyeX + 10.0, EyeY, 48.0);
		Now += 1.05;
		With.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, false, Now);
		Without.Step(G, EyeX, EyeY, EyeX + 10.0, EyeY, false, Now);
		bNearWhole = bFarLean = bSame = bOnce = true;
		Look(false);
		Check(bNearWhole && bFarLean && bSame && bOnce && With.Meshes[static_cast<size_t>(Twin)].size() == Stood.size() && With.Meshes[static_cast<size_t>(Kind)].size() == StoodLean && With.bSound,
			Name + ": turned back to 1, a second later as many whole and lean as before");

		// 5. Said.
		const double WholeTris = static_cast<double>(Whole.Near.Tris() + Whole.Cards.Tris()), LeanTris = static_cast<double>(Lean.Near.Tris() + Lean.Cards.Tris());
		const double WholePoints = static_cast<double>(Whole.Near.Points() + Whole.Cards.Points()), LeanPoints = static_cast<double>(Lean.Near.Points() + Lean.Cards.Points());
		const double W = static_cast<double>(WholeSum) / std::max(1LL, Steps), L = static_cast<double>(LeanSum) / std::max(1LL, Steps);
		std::printf("  round the eye (all sides, %lld steps over %.0f m): %.0f patches whole and %.0f lean; %.0f triangles and %.0f points for the %.0f and %.0f they were (%.0f %% and %.0f %% fewer)\n",
			Steps, Walked, W, L, W * WholeTris + L * LeanTris, W * WholePoints + L * LeanPoints, (W + L) * WholeTris, (W + L) * WholePoints,
			100.0 * L * (WholeTris - LeanTris) / std::max(1.0, (W + L) * WholeTris), 100.0 * L * (WholePoints - LeanPoints) / std::max(1.0, (W + L) * WholePoints));
		std::printf("  places changed in the meshes over those %.0f m: %lld with the line, %lld without (%.0f more a metre)\n", Walked, Moved, MovedWithout, static_cast<double>(Moved - MovedWithout) / std::max(1.0, Walked));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("usage: land_blades_near_test <normandy recording.json> [<steppe recording.json>]\n");
		return 2;
	}
	const char* Asked = std::getenv("LAND_FIELD_TRIAL");
	const std::string Trial = Asked ? Asked : Saturday;
	LandFeed::Recording Rec;
	if (!Read(Argv[1], Rec)) return 2;
	const Land Lands[] = {
		{ "rice country, Changsha in June", "rice", 28.2, 113.0, 6, "plains", 1 },
		{ "rice country, Changsha in May (young rice)", "rice", 28.2, 113.0, 5, "plains", 1 },
		{ "rice country, Changsha in October", "rice", 28.2, 113.0, 10, "plains", 1 },
		{ "rice country, Kyushu's hills in August", "rice", 33.5, 130.5, 8, "hills", 1 },
		{ "rice country, Korea in October", "rice", 37.5, 127.0, 10, "plains", 1 },
		{ "Normandy as recorded", "", 0.0, 0.0, 0, "", -1 },
		{ "farmland, Vinnitsa in July", "farmland", 49.2, 28.5, 7, "plains", 0 },
		{ "the jungle, Burma in March", "jungle", 21.0, 96.0, 3, "forest", 0 },
		{ "the desert, Alamein in October", "desert", 30.9, 28.9, 10, "desert", 0 },
		{ "the Mediterranean, Cassino in May", "med", 41.5, 13.8, 5, "hills", 0 },
	};
	for (const Land& Each : Lands) TestLand(Rec, Each, Trial);
	if (Argc > 2)
	{
		LandFeed::Recording Steppe;
		if (!Read(Argv[2], Steppe)) return 2;
		TestLand(Steppe, { "the steppe as recorded (Prokhorovka)", "", 0.0, 0.0, 0, "", -1 }, Trial);
	}
	std::printf("%d checks, %d failed\n", Checks, Fails);
	return Fails == 0 ? 0 : 1;
}
