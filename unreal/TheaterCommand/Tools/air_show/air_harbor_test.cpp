// A strike on a harbour that is no set piece (AIR-SCENE.md item 216, 26 December 2026; Brian, 24 November: "i want every air
// battle playable"). The rules lay a bay on the province's own coast (src/battle/air/harbours.ts); the scene lays the board's
// painted country round it, cut along the shore, over water that moves and has ships on it.
//
//   A. the cut (Battle/AirShore): the sheets hold the land and nothing but the land, whatever the squares, less what a finer
//      sheet holds, every triangle facing up; two rings that meet are one land; the shore runs down on the water's side, and
//      along the quay it is a wall;
//   B. the board (Battle/AirFeed): a harbour's raid is told from a fleet's at sea and from a raid over land;
//   C. the harbour of the recorded raid: every ship in the water, clear of the piers and breakwaters, the works on dry land,
//      the piers out in the bay;
//   D. the painted country (Battle/AirLand): the town behind the quay, the shore where it was cut, no water painted on dry land;
//   E. what lies on the quays (AirShore::OnTheQuay): rails, wagons and goods, on the quays and clear of the sheds and cranes;
//      the breakwaters' tipped rock (AirShore::Tipped), whole and in its place;
//   F. the torpedo planes (Battle/AirShow): in over the breakwater, their torpedoes let go in the harbour's own water.
//
// Usage: air_harbor_test <a harbour's recording> <a strike's at sea> <a raid's over land> <towns.json>
//        air_harbor_test --source <Source/TheaterCommand>: the scene's side, read from its source.
// Exit 1 on a failure.

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLand.h"
#include "Battle/AirShore.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	using AirShore::Pt;
	constexpr double Pi = 3.14159265358979323846;

	int Failures = 0;

	void Check(bool bOk, const std::string& What, const std::string& Found)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Found.c_str());
		Failures += bOk ? 0 : 1;
	}

	template <typename... T>
	std::string Said(const char* Form, T... V)
	{
		char B[400];
		std::snprintf(B, sizeof B, Form, V...);
		return B;
	}

	std::string ReadText(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream S;
		S << In.rdbuf();
		return S.str();
	}

	/** How a sheet's triangles add up: their area, how many face down, and how many of their middles are not on land. */
	struct Sum
	{
		double Area = 0.0;
		int Down = 0, Wet = 0, Many = 0;
	};

	Sum Of(const AirShore::Sheet& Cut, const AirGround::BoardLand& Land, const AirShore::Box* Hole = nullptr)
	{
		Sum S;
		for (size_t K = 0; K + 2 < Cut.Tris.size(); K += 3)
		{
			const Pt &A = Cut.At[static_cast<size_t>(Cut.Tris[K])], &B = Cut.At[static_cast<size_t>(Cut.Tris[K + 1])], &C = Cut.At[static_cast<size_t>(Cut.Tris[K + 2])];
			const double Twice = (B.first - A.first) * (C.second - A.second) - (B.second - A.second) * (C.first - A.first);
			S.Area += 0.5 * Twice;
			S.Down += Twice < 0.0 ? 1 : 0;
			const double X = (A.first + B.first + C.first) / 3.0, Y = (A.second + B.second + C.second) / 3.0;
			// (a sliver under a tenth of a square metre may lie on the shore's own line)
			if (Twice > 0.2 && (Land.At(X, Y) <= 0.0 || (Hole && X > Hole->X0 && X < Hole->X1 && Y > Hole->Y0 && Y < Hole->Y1)))
			{
				++S.Wet;
			}
			++S.Many;
		}
		return S;
	}

	/** The land in a box, by the flight core's own reading of it, Step metres apart. */
	double Dry(const AirGround::BoardLand& Land, const AirShore::Box& In, double Step)
	{
		double Area = 0.0;
		for (double Y = In.Y0 + Step * 0.5; Y < In.Y1; Y += Step)
		{
			for (double X = In.X0 + Step * 0.5; X < In.X1; X += Step)
			{
				Area += Land.At(X, Y) > 0.0 ? Step * Step : 0.0;
			}
		}
		return Area;
	}

	void TheCut()
	{
		std::printf("A. the cut\n");
		// (a round island with a bay in it, one of its own beside it, and a headland that lies half over the first)
		std::vector<Pt> Isle;
		for (int K = 0; K < 300; ++K)
		{
			const double A = 2.0 * Pi * K / 300.0, R = 3000.0 + 260.0 * std::sin(A * 7.0) - 1900.0 * std::exp(-std::pow((A - 2.0) / 0.35, 2.0));
			Isle.emplace_back(R * std::cos(A), R * std::sin(A));
		}
		const std::vector<std::vector<Pt>> Rings = { Isle, { { 4203.0, -901.0 }, { 5207.0, -704.0 }, { 4706.0, 401.0 } }, { { 1500.0, -200.0 }, { 3900.0, -260.0 }, { 3900.0, 240.0 }, { 1500.0, 300.0 } } };
		const AirGround::BoardLand Truth(Rings);
		const AirShore::Land Land(Rings);
		const AirShore::Box Whole{ -6000.0, -6000.0, 6000.0, 6000.0 }, Hole{ -2000.0, -1500.0, 2500.0, 2000.0 };
		const double All = Dry(Truth, Whole, 10.0), Inside = Dry(Truth, Hole, 10.0);
		for (const double Cell : { 500.0, 1000.0, 6000.0 })
		{
			const Sum S = Of(Land.Lay(Whole, nullptr, Cell), Truth);
			Check(std::fabs(S.Area - All) < All * 0.001 && S.Down == 0 && S.Wet == 0, Said("the sheet is the land and nothing but the land, in squares of %.0f m", Cell),
				Said("%.3f km2 of %.3f; %d triangles, %d face down, %d on the water", S.Area / 1.0e6, All / 1.0e6, S.Many, S.Down, S.Wet));
		}
		const Sum Less = Of(Land.Lay(Whole, &Hole, 500.0), Truth, &Hole);
		Check(std::fabs(Less.Area - (All - Inside)) < All * 0.001 && Less.Down == 0 && Less.Wet == 0, "less what a finer sheet holds",
			Said("%.3f km2 of %.3f, %d triangles in the hole or the water", Less.Area / 1.0e6, (All - Inside) / 1.0e6, Less.Wet));
		{
			const std::vector<uint8_t> Squares = Land.Squares(-6000.0, -6000.0, 25.0, 480, 480);
			int Wrong = 0;
			for (int J = 0; J < 480; ++J)
			{
				for (int I = 0; I < 480; ++I)
				{
					Wrong += (Squares[static_cast<size_t>(J) * 480 + static_cast<size_t>(I)] != 0) != (Truth.At(-6000.0 + (I + 0.5) * 25.0, -6000.0 + (J + 0.5) * 25.0) > 0.0) ? 1 : 0;
				}
			}
			Check(Wrong == 0, "as squares, each by its middle", Said("%d of %d otherwise", Wrong, 480 * 480));
		}
		Check(AirShore::Land({}).IsEmpty() && AirShore::Land({}).Lay(Whole, nullptr, 500.0).Tris.empty(), "no land: no sheet", "none");
	}

	/** Whether a point lies on a row of the yard (x, y, ground, length, width, height, heading, kind), Out metres round it too. */
	bool On(const std::vector<double>& Row, double X, double Y, double Out)
	{
		const double A = Row[6] * Pi / 180.0, DX = X - Row[0], DY = Y - Row[1];
		return std::fabs(DX * std::sin(A) + DY * std::cos(A)) <= Row[3] * 0.5 + Out && std::fabs(DX * std::cos(A) - DY * std::sin(A)) <= Row[4] * 0.5 + Out;
	}

	void TheHarbour(const AirFeed::Recording& R)
	{
		std::printf("C. the harbour of %s\n", R.Board.Port.Port.c_str());
		const AirFeed::Sky& B = R.Board;
		const AirGround::BoardLand Truth(B.Land);
		const AirShore::Land Land(B.Land);
		// The four pictures' sheets, as the scene lays them, over all of the raid's country.
		{
			AirLand::Place P;
			P.AimX = B.TargetX;
			P.AimY = B.TargetY;
			const std::vector<AirLand::Frame> Frames = AirLand::Frames(P);
			const double Cells[3] = { 512.0, 2048.0, 8192.0 };
			for (size_t K = 0; K < Frames.size(); ++K)
			{
				auto BoxOf = [](const AirLand::Frame& F) { return AirShore::Box{ F.X0, F.Y0, F.X1(), F.Y1() }; };
				const AirShore::Box Whole = BoxOf(Frames[K]), Hole = K ? BoxOf(Frames[K - 1]) : AirShore::Box();
				const Sum S = Of(Land.Lay(Whole, K ? &Hole : nullptr, Cells[K]), Truth, K ? &Hole : nullptr);
				const double Is = Dry(Truth, Whole, Frames[K].Step * 4.0) - (K ? Dry(Truth, Hole, Frames[K].Step * 4.0) : 0.0);
				Check(std::fabs(S.Area - Is) < Is * 0.004 + 1.0e5 && S.Down == 0 && S.Wet == 0 && S.Many < 20000, Said("picture %d of the country ends at the shore", static_cast<int>(K)),
					Said("%.1f km2 of %.1f; %d triangles, %d on the water", S.Area / 1.0e6, Is / 1.0e6, S.Many, S.Wet));
			}
			const AirShore::Box Far{ B.TargetX - 200000.0, B.TargetY - 200000.0, B.TargetX + 200000.0, B.TargetY + 200000.0 };
			const Sum S = Of(Land.Lay(Far, nullptr, 20000.0), Truth);
			Check(S.Area > 0.0 && S.Down == 0 && S.Wet == 0 && S.Many < 60000, "the plain land under them reaches 200 km", Said("%.0f km2, %d triangles, %d on the water", S.Area / 1.0e6, S.Many, S.Wet));
		}
		// The shore: on the land's edge, down into the water, and a wall for as long as the quay is.
		{
			const AirShore::Edge Shore = Land.Shore(B.TargetX, B.TargetY, 40000.0, 9.0, B.Port.Quay, 6.0);
			double Wall = 0.0, Beach = 0.0;
			int Inland = 0;
			for (size_t K = 0; K + 1 < Shore.Top.size(); ++K)
			{
				if (!Shore.bJoined[K]) continue;
				const double Long = std::hypot(Shore.Top[K + 1].first - Shore.Top[K].first, Shore.Top[K + 1].second - Shore.Top[K].second);
				(Shore.bQuay[K] ? Wall : Beach) += Long;
				if (Shore.bQuay[K] || Long < 1.0) continue;
				const double X = (Shore.Foot[K].first + Shore.Foot[K + 1].first) * 0.5, Y = (Shore.Foot[K].second + Shore.Foot[K + 1].second) * 0.5;
				Inland += Truth.At(X, Y) > 0.0 ? 1 : 0;
			}
			const double Quay = std::hypot(B.Port.Quay[1].first - B.Port.Quay[0].first, B.Port.Quay[1].second - B.Port.Quay[0].second);
			Check(std::fabs(Wall - Quay) < 10.0 && Quay > 500.0, "the quay is a wall from end to end", Said("%.0f m of wall, the quay %.0f m", Wall, Quay));
			Check(Beach > 5000.0 && Inland * 50 <= static_cast<int>(Shore.Top.size()), "and the rest a beach that runs down into the water", Said("%.1f km of it; %d of %d stretches with their foot on land", Beach / 1000.0, Inland, static_cast<int>(Shore.Top.size() / 2)));
		}
		// The works, by kind: what stands on land, what stands in the water.
		std::map<int, std::pair<int, int>> Stand; // kind: on land, in the water
		for (const std::vector<double>& Row : B.Port.Yard)
		{
			(Truth.At(Row[0], Row[1]) > 0.0 ? Stand[static_cast<int>(Row[7])].first : Stand[static_cast<int>(Row[7])].second)++;
		}
		Check(Stand[2].first == 1 && Stand[4].first == 0 && Stand[4].second >= 2 && Stand[5].first == 0 && Stand[5].second >= 4 && Stand[7].second == 2 && Stand[0].first >= 3,
			"the quayside and its sheds on land; the piers, breakwaters and lights in the water",
			Said("sheds %d on land and %d on piers, piers %d, breakwaters %d in lengths, cranes %d, lights %d", Stand[0].first, Stand[0].second, Stand[4].second, Stand[5].second, Stand[6].first + Stand[6].second, Stand[7].second));
		int High = 0;
		for (const std::vector<double>& Tank : B.Port.Tanks)
		{
			High += Truth.At(Tank[0], Tank[1]) > 0.0 && Tank[3] > 5.0 && Tank[4] > 4.0 ? 1 : 0;
		}
		Check(High == static_cast<int>(B.Port.Tanks.size()) && High >= 4, "the oil tanks on land", Said("%d of %d", High, static_cast<int>(B.Port.Tanks.size())));
		// The ships: afloat along their whole length, and clear of everything that stands in the water.
		int Ships = 0, Aground = 0, Struck = 0;
		const std::map<std::string, std::pair<double, double>> Sizes = { { "cv", { 260.0, 30.0 } }, { "bb", { 240.0, 32.0 } }, { "ca", { 190.0, 20.0 } }, { "dd", { 110.0, 11.0 } }, { "ss", { 85.0, 8.0 } } };
		for (const AirFeed::Frame& View : R.Views)
		{
			if (View.ShipRows.empty()) continue;
			for (const AirFeed::ShipRow& Row : View.ShipRows)
			{
				const auto Size = Sizes.find(Row.Class);
				const double Long = Size == Sizes.end() ? 120.0 : Size->second.first, Wide = Size == Sizes.end() ? 14.0 : Size->second.second;
				bool bAground = false, bStruck = false;
				for (int K = -4; K <= 4; ++K)
				{
					for (int J = -1; J <= 1; ++J)
					{
						const double Ahead = Long * 0.5 * K / 4.0, Aside = Wide * 0.5 * J * (std::abs(K) == 4 ? 0.2 : 1.0);
						const double X = Row.X + std::sin(Row.Face) * Ahead + std::cos(Row.Face) * Aside, Y = Row.Y + std::cos(Row.Face) * Ahead - std::sin(Row.Face) * Aside;
						bAground = bAground || Truth.At(X, Y) > 0.0;
						for (const std::vector<double>& Block : B.Port.Yard)
						{
							const int Kind = static_cast<int>(Block[7]);
							bStruck = bStruck || ((Kind == 4 || Kind == 5) && On(Block, X, Y, Kind == 5 ? 7.0 : 0.0));
						}
					}
				}
				++Ships;
				Aground += bAground ? 1 : 0;
				Struck += bStruck ? 1 : 0;
			}
			break;
		}
		Check(Ships > 0 && Aground == 0 && Struck == 0, "every ship afloat, clear of the piers and the breakwaters", Said("%d ships, %d aground, %d on a pier or a breakwater", Ships, Aground, Struck));
	}

	void TheCountry(const AirFeed::Recording& R, const std::string& Plans)
	{
		std::printf("D. the painted country\n");
		const AirFeed::Sky& B = R.Board;
		const AirGround::BoardLand Truth(B.Land);
		AirLand::Place P;
		P.AimX = B.TargetX;
		P.AimY = B.TargetY;
		P.NorthX = B.NorthX;
		P.NorthY = B.NorthY;
		P.Terrain = B.Terrain.empty() ? std::string("plains") : B.Terrain;
		P.Name = B.Port.Port + " harbour";
		P.Month = B.Month + 1;
		P.Latitude = B.Latitude;
		P.Longitude = B.Longitude;
		P.Seed = R.Seed ? R.Seed : 238;
		P.bStreets = P.bCountry = P.bCraters = true;
		P.Land = B.Land;
		P.Rivers = B.Rivers;
		P.Bay = 6000.0;
		P.Quay[0] = B.Port.Quay[0];
		P.Quay[1] = B.Port.Quay[1];
		const AirLand::Painter Painter(P, Plans);
		// What the flight core and the bombs ask of it, against the land itself, to the metre by the shore.
		int Asked = 0, Wrong = 0, Town = 0, Back = 0;
		for (double Y = -3000.0; Y <= 3000.0; Y += 60.0)
		{
			for (double X = -3000.0; X <= 3000.0; X += 60.0)
			{
				const bool bLand = Truth.At(B.TargetX + X, B.TargetY + Y) > 0.0;
				// (a point within 12 m of the shore may fall either side of the painter's squares)
				bool bBy = false;
				for (int K = 0; K < 8; ++K)
				{
					bBy = bBy || (Truth.At(B.TargetX + X + 13.0 * std::cos(K * Pi / 4.0), B.TargetY + Y + 13.0 * std::sin(K * Pi / 4.0)) > 0.0) != bLand;
				}
				if (bBy) continue;
				++Asked;
				const int What = Painter.What(B.TargetX + X, B.TargetY + Y);
				Wrong += (What == 0) == bLand ? 1 : 0;
			}
		}
		Check(Wrong == 0, "it knows water from land as the board does", Said("%d of %d points otherwise", Wrong, Asked));
		const double QX = P.Quay[1].first - P.Quay[0].first, QY = P.Quay[1].second - P.Quay[0].second, Long = std::hypot(QX, QY);
		double InX = -QY / Long, InY = QX / Long;
		if (Truth.At((P.Quay[0].first + P.Quay[1].first) * 0.5 + InX * 60.0, (P.Quay[0].second + P.Quay[1].second) * 0.5 + InY * 60.0) <= 0.0)
		{
			InX = -InX;
			InY = -InY;
		}
		for (double Behind = 60.0; Behind <= 1500.0; Behind += 60.0)
		{
			for (double Along = 0.05; Along < 1.0; Along += 0.05)
			{
				const int What = Painter.What(P.Quay[0].first + QX * Along + InX * Behind, P.Quay[0].second + QY * Along + InY * Behind);
				++Back;
				Town += What >= 4 ? 1 : 0;
			}
		}
		Check(Town * 10 >= Back * 8, "the town stands behind the quay", Said("%d of %d points in the 1.5 km behind it", Town, Back));
		// The close picture: no sea's paint inland of the shore's own strip.
		AirLand::Place Round = P;
		Round.AimX = (P.Quay[0].first + P.Quay[1].first) * 0.5;
		Round.AimY = (P.Quay[0].second + P.Quay[1].second) * 0.5;
		const AirLand::Frame F = AirLand::TownFrame(Round);
		Check(F.Holds(P.Quay[0].first, P.Quay[0].second) && F.Holds(P.Quay[1].first, P.Quay[1].second), "the target seen close holds the whole quay", Said("%.0f m of quay, the picture %.0f m across", Long, F.X1() - F.X0));
	}

	void TheQuays(const AirFeed::Recording& R)
	{
		std::printf("E. on the quays\n");
		const std::vector<std::vector<double>>& Yard = R.Board.Port.Yard;
		const std::vector<AirShore::Load> Loads = AirShore::OnTheQuay(Yard), Again = AirShore::OnTheQuay(Yard);
		int Off = 0, In = 0, Other = Loads.size() == Again.size() ? 0 : 1, Wagons = 0;
		double Highest = 0.0;
		for (size_t K = 0; K < Loads.size(); ++K)
		{
			const AirShore::Load& L = Loads[K];
			Other += Again.size() > K && Again[K].X == L.X && Again[K].Top == L.Top && Again[K].Paint == L.Paint ? 0 : 1;
			const bool bFlat = L.Top - L.Low < 0.1; // (a rail, a track's bed: under the cranes and along the sheds' doors)
			Wagons += L.Long == 9.0 && L.Wide == 2.7 ? 1 : 0;
			Highest = std::max(Highest, L.Top);
			const double A = L.Heading * Pi / 180.0;
			for (const double End : { -0.5, 0.0, 0.5 })
			{
				const double X = L.X + std::sin(A) * L.Long * End, Y = L.Y + std::cos(A) * L.Long * End;
				bool bOn = false;
				for (const std::vector<double>& Row : Yard)
				{
					const int Kind = static_cast<int>(Row[7]);
					bOn = bOn || ((Kind == 2 || Kind == 4) && On(Row, X, Y, -L.Wide * 0.5));
					In += !bFlat && (Kind == 0 || Kind == 1) && On(Row, X, Y, 0.0) ? 1 : 0;
				}
				Off += bOn ? 0 : 1;
			}
		}
		Check(Loads.size() > 150 && Loads.size() < 2500 && Wagons > 30, "a working quay", Said("%d things on it, %d wagons, the highest %.1f m over the sea", static_cast<int>(Loads.size()), Wagons, Highest));
		Check(Off == 0 && In == 0, "all of it on the quay or a pier, none in a shed", Said("%d ends off it, %d in a shed", Off, In));
		Check(Other == 0, "the same yard gives the same quay", Said("%d otherwise", Other));
		// The breakwaters' rock: whole, in its place, under the sea at its foot, and the same twice.
		int Stones = 0, Astray = 0, Gaps = 0, Changed = 0, Moles = 0;
		double Peak = -1e9, Foot = 1e9;
		for (const std::vector<double>& Row : Yard)
		{
			const std::vector<AirShore::Stone> Laid = AirShore::Tipped(Row), Twice = AirShore::Tipped(Row);
			if (static_cast<int>(Row[7]) != 5)
			{
				Changed += Laid.empty() ? 0 : 1; // (only a breakwater is made of it)
				continue;
			}
			++Moles;
			Stones += static_cast<int>(Laid.size());
			Changed += Laid.size() == Twice.size() && !Laid.empty() ? 0 : 1;
			const double Turn = Row[6] * 3.14159265358979323846 / 180.0, Out = Row[5] * 1.7 + 2.5, Top = Row[2] + Row[5];
			std::map<std::array<long, 6>, int> Edges;
			for (size_t K = 0; K < Laid.size() && K < Twice.size(); ++K)
			{
				Changed += Laid[K].Paint == Twice[K].Paint && Laid[K].At[2][2] == Twice[K].At[2][2] ? 0 : 1;
				for (int J = 0; J < 3; ++J)
				{
					const double* const A = Laid[K].At[J];
					const double* const B = Laid[K].At[(J + 1) % 3];
					const double DX = A[0] - Row[0], DY = A[1] - Row[1];
					Astray += std::fabs(DX * std::sin(Turn) + DY * std::cos(Turn)) > Row[3] * 0.5 + Out || std::fabs(DX * std::cos(Turn) - DY * std::sin(Turn)) > Row[4] * 0.5 + Out ? 1 : 0;
					Peak = std::max(Peak, A[2] - Top);
					Foot = std::min(Foot, A[2] - Row[2]);
					// (each edge has a stone on either side of it, but along the roadway's, where the two are cut in other lengths, and the foot's)
					if ((A[2] < Top - 1e-9 || B[2] < Top - 1e-9) && (A[2] > Row[2] - 1.1 || B[2] > Row[2] - 1.1))
					{
						std::array<long, 6> Edge = { std::lround(A[0] * 1000), std::lround(A[1] * 1000), std::lround(A[2] * 1000), std::lround(B[0] * 1000), std::lround(B[1] * 1000), std::lround(B[2] * 1000) };
						if (std::array<long, 3>{ Edge[3], Edge[4], Edge[5] } < std::array<long, 3>{ Edge[0], Edge[1], Edge[2] })
						{
							Edge = { Edge[3], Edge[4], Edge[5], Edge[0], Edge[1], Edge[2] };
						}
						++Edges[Edge];
					}
				}
			}
			for (const auto& Edge : Edges)
			{
				Gaps += Edge.second == 2 ? 0 : 1;
			}
		}
		Check(Moles > 0 && Stones > 1000 && Stones < 30000, "the breakwaters are tipped rock", Said("%d stones in %d lengths", Stones, Moles));
		Check(Astray == 0 && Peak < 0.05 && Foot < -1.0, "the rock lies where its breakwater does, no higher than its roadway, its foot under the sea", Said("%d corners astray, the highest %.2f m over the roadway, the foot %.1f m", Astray, Peak, Foot));
		Check(Gaps == 0, "no gap between the stones", Said("%d open edges", Gaps));
		Check(Changed == 0, "the same breakwater gives the same stones, and nothing else is made of them", Said("%d otherwise", Changed));
		// How high it all goes, for what flies over it.
		const AirShore::Standing Stands(Yard, R.Board.Port.Tanks);
		int Low = 0;
		for (const std::vector<double>& Row : Yard)
		{
			Low += static_cast<int>(Row[7]) != 2 && Stands.At(Row[0], Row[1]) < Row[2] + Row[5] ? 1 : 0;
		}
		for (const std::vector<double>& Tank : R.Board.Port.Tanks)
		{
			Low += Stands.At(Tank[0], Tank[1]) < Tank[2] + Tank[4] ? 1 : 0;
		}
		Check(Low == 0 && Stands.At(R.Board.TargetX, R.Board.TargetY) == 0.0, "whatever stands there is known by its height", Said("%d told too low", Low));
	}

	struct RunIn
	{
		int Drops = 0, Box = 0, Wet = 0, Shut = 0; // torpedoes let go; the groups' own; of those, in open water, and with land or a breakwater close ahead
		double Farthest = 0.0, First = -1.0, Struck = -1.0, Least = 1e9;
		int Hits = 0, Ends = 0;
	};

	/** The raid as the scene flies it (Battle/AirBattle.cpp; the settings air_night_test holds against its source). */
	RunIn FlyIn(const AirFeed::Recording& R, bool bWorks)
	{
		const AirFeed::Sky& B = R.Board;
		AirShow::Show Show(R.Seed);
		AirFeed::Apply(B, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetFallLooks(true);
		Show.SetFlakHits(true);
		Show.SetNoStall(true);
		Show.SetBoxApart(true);
		Show.SetCrashes(true);
		Show.SetGunTrue(true);
		Show.SetPressOn(true);
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		Show.SetShipStruck(true);
		Show.SetGunsTurn(true);
		Show.SetShipFlak(true);
		const AirGround::BoardLand Truth(B.Land);
		const AirShore::Standing Stands(B.Port.Yard, B.Port.Tanks);
		Show.Ground = [&Truth](double X, double Y) { return Truth.At(X, Y); };
		if (bWorks)
		{
			Show.Works = [&Stands](double X, double Y) { return Stands.At(X, Y); };
		}
		Show.Eye = TheaterFx::Vec(B.TargetX, B.TargetY - 3000.0, 3000.0);
		RunIn Out;
		size_t Taken = 0;
		std::map<int, int> Torpedo; // (the torpedo groups)
		for (double T = R.Views.front().Head.T; T <= R.Views.back().Head.T; T += 1.0 / 30.0)
		{
			for (; Taken < R.Views.size() && R.Views[Taken].Head.T <= T + 1.0; ++Taken)
			{
				const AirFeed::Frame& F = R.Views[Taken];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
				for (const AirShow::Group& G : F.Groups)
				{
					if (G.Strike == "torpedo") Torpedo[G.Id] = 1;
				}
			}
			Show.Advance(T);
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::ShipHit && E.What == "torpedo")
				{
					Out.Hits++;
					Out.Struck = Out.Struck < 0.0 ? Show.AirNow() : Out.Struck;
				}
				Out.Ends += E.Kind == AirShow::FxKind::ShipSunk ? 1 : 0;
				if (E.What != "torpedo" || E.Kind != AirShow::FxKind::Splash) continue;
				Out.Drops++;
				const double Off = std::hypot(E.At.X - B.TargetX, E.At.Y - B.TargetY);
				// (one who fell behind her group lets hers go where she is, to save herself)
				if (Off > 2600.0) continue;
				Out.Box++;
				Out.First = Out.First < 0.0 ? Show.AirNow() : Out.First;
				Out.Farthest = std::max(Out.Farthest, Off);
				Out.Wet += Truth.At(E.At.X, E.At.Y) <= 0.0 && Stands.At(E.At.X, E.At.Y) == 0.0 ? 1 : 0;
				bool bShut = false;
				for (double D = 0.0; D <= 200.0; D += 10.0)
				{
					bShut = bShut || Truth.At(E.At.X, E.At.Y + D) > 0.0 || Stands.At(E.At.X, E.At.Y + D) > 0.0;
				}
				Out.Shut += bShut ? 1 : 0;
			}
			Show.Effects.clear();
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bFalling || P.bOnGround || P.bFighter || !Torpedo.count(P.Group)) continue;
				const double Top = Stands.At(P.At.X, P.At.Y);
				if (Top > 0.0) Out.Least = std::min(Out.Least, P.At.Z - Top);
			}
		}
		return Out;
	}

	void TheTorpedoes(const AirFeed::Recording& R)
	{
		std::printf("F. the torpedo planes\n");
		const RunIn In = FlyIn(R, true), Sea = FlyIn(R, false);
		if (Sea.Drops == 0)
		{
			std::printf("  none in this raid\n");
			return;
		}
		Check(In.Drops == Sea.Drops && In.Box == Sea.Box && In.Wet == In.Box && In.Farthest < 1300.0 && Sea.Farthest > 1700.0, "their torpedoes go into the harbour's own water, not the sea outside it",
			Said("%d dropped, the %d of the group within %.0f m of the ships' middle; at the battle's call it was %.0f m", In.Drops, In.Box, In.Farthest, Sea.Farthest));
		Check(In.Shut == 0, "with open water ahead of them", Said("%d with land, a pier or a breakwater within 200 m", In.Shut));
		Check(In.Hits == Sea.Hits && In.Ends == Sea.Ends && (In.Hits == 0 || (In.Struck > In.First + 2.0 && In.Struck < In.First + 25.0)), "the ships are struck as the battle has it, once a torpedo could be there",
			Said("%d hits and %d ends in either; the first %.1f s after the first torpedo", In.Hits, In.Ends, In.Struck - In.First));
		Check(In.Least > 4.0, "and no torpedo plane flies through a breakwater, a crane or a shed", In.Least > 1e8 ? std::string("none came over one") : Said("%.1f m over it at the least", In.Least));
	}

	void TheSource(const std::string& Root)
	{
		std::printf("the scene's side\n");
		const std::string Main = ReadText(Root + "/Battle/AirBattle.cpp"), Own = ReadText(Root + "/Battle/AirBattleHarbour.cpp"), Town = ReadText(Root + "/Battle/AirBattleTown.cpp"),
			Stage = ReadText(Root + "/Battle/AirStage.cpp"), Head = ReadText(Root + "/Battle/AirStage.h"), Home = ReadText(Root + "/Battle/AirBattleHome.cpp");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		auto Times = [](const std::string& In, const std::string& What)
		{
			int N = 0;
			for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
			return N;
		};
		Check(Has(Main, "Stage->SetHarbour(S.Board.Land, S.Board.Port.Yard, S.Board.Port.Tanks);") && Main.find("Stage->SetHarbour(") < Main.find("Stage->Raise(AirParts::Wide"), "the stage is told of the harbour before it is raised", "SetHarbour, Raise");
		Check(Times(Main, "LayHarbour(") == 1 && Times(Main, "CutToCoast(") == 1 && Times(Town, "CutToCoast(") == 1 && Times(Own, "CutToCoast(") == 2, "the plain land, the country's pictures and the close one are all cut along its shore", "LayGround, LayLand, TownStep");
		Check(Has(Main, "P.Bay = 6000.0;") && Has(Main, "P.Quay[0] = S.Board.Port.Quay[0];"), "the painter is told of the bay and the quay", "PaintLand");
		Check(Times(Main, "StageKey.empty()") == 3 && Has(Main, "const bool bSea = !State->Board.StageKey.empty() && !State->Board.Painted();") && !Has(Home, "Stage->IsRaised()"), "nowhere is a raid over land told by its having no stage", "Painted, HasGround");
		Check(Has(Head, "HasGround() const { return bRaised && StageKey != TEXT(\"harbour\"); }") && Has(Stage, "if (StageKey == TEXT(\"harbour\"))\n	{\n		return; //"), "the stage lays no ground of its own there", "HasGround, BuildGround");
		Check(Has(Stage, "case StageParts::Mole:") && Has(Stage, "case StageParts::Crane:") && Has(Stage, "case StageParts::Light:") && Has(Stage, "constexpr int32 Mole = 5, Crane = 6, Light = 7;") && Has(Stage, ": AirShore::OnTheQuay(Rows))") && Has(Stage, ": AirShore::Tipped(std::vector<double>("), "breakwaters, cranes and lights are built, and the quays loaded", "BuildWorks");
		Check(Has(Main, "std::make_shared<const AirShore::Standing>(S.Board.Port.Yard, S.Board.Port.Tanks)") && Times(Main, "S.Show.Works = ") == 1, "the flight core is told what stands in the harbour, and only there", "Works");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source")
	{
		TheSource(Argv[2]);
	}
	else if (Argc == 5)
	{
		TheCut();
		AirFeed::Recording Here, Sea, Inland;
		std::string Why;
		if (!AirFeed::ReadRecording(ReadText(Argv[1]), Here, Why) || !AirFeed::ReadRecording(ReadText(Argv[2]), Sea, Why) || !AirFeed::ReadRecording(ReadText(Argv[3]), Inland, Why))
		{
			std::printf("FAIL: a recording cannot be read: %s\n", Why.c_str());
			return 1;
		}
		std::printf("B. the board\n");
		const AirFeed::Sky& B = Here.Board;
		Check(B.StageKey == "harbour" && B.Painted() && !B.Port.Port.empty() && B.Port.Yard.size() > 20 && B.StageAimX == B.TargetX && B.StageAimY == B.TargetY && B.StageTurn == 0.0,
			"a harbour with no stage is laid as one of its own", Said("\"%s\", %s, %d works, %d tanks", B.StageKey.c_str(), B.Port.Port.c_str(), static_cast<int>(B.Port.Yard.size()), static_cast<int>(B.Port.Tanks.size())));
		Check(Sea.Board.StageKey == "sea" && !Sea.Board.Painted() && Sea.Board.Port.Yard.empty(), "a fleet at sea still has the open sea", Said("\"%s\"", Sea.Board.StageKey.c_str()));
		Check(Inland.Board.StageKey.empty() && Inland.Board.Painted() && Inland.Board.Port.Yard.empty(), "a raid over land has no stage", Said("\"%s\"", Inland.Board.StageKey.c_str()));
		TheHarbour(Here);
		TheCountry(Here, ReadText(Argv[4]));
		TheQuays(Here);
		TheTorpedoes(Here);
	}
	else
	{
		std::printf("usage: air_harbor_test <harbour.json> <sea.json> <land.json> <towns.json> | --source <Source/TheaterCommand>\n");
		return 1;
	}
	std::printf(Failures ? "%d failures\n" : "all pass\n", Failures);
	return Failures ? 1 : 0;
}
