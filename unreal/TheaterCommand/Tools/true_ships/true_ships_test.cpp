// The campaign map's fleets in the sea battles' own ships (tc.Map.TrueShips), built by the game's own code against the stand-ins of
// Tools/true_armies: each class of ship of each navy, as the map shows her.
// 1. She is the ship she should be: her navy's own file where there is one, about as long as the old one, her bows the same way, her
//    funnels where her funnels end, her keel no deeper than the old ships', her sides in her navy's grey, her decks free of chips.
// 2. A carrier has her aircraft: on her deck, on their wheels, clear of each other and of the island.
// 3. A fleet: her ships, her wakes and her funnels lie where the old ones lay, and it is no heavier than the old one with the plain
//    fighters on deck (tc.Speed.DeckPlanes).
// 4. The switch: off, every fleet is the old one to the last point; the files are read aside and the old ships stand until then.
// 5. Her shading (Campaign/MapShips.h): it darkens and never bleaches, her decks lie in pieces of five metres and are worn, wood in
//    her navy's tone; cutting them up opens no gap and loses no deck.
// 6. Torn foam (bLaceWake): the same wake to the point, and every point knows whose beam it is measured in.
// 7. A destroyer whose guns are turned (FTrueShip::Train, for a landing): each turret whole, with its barrels, about its own middle;
//    nothing of it left where it stood, and nothing else of her moved.
#include "Battle/CardShip.h"
#include "Battle/NavyKin.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/MapShips.h"
#include "Campaign/TheaterSpeed.h"
#include "HAL/IConsoleManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int32 Checks = 0, Faults = 0;

	void Check(bool bHolds, const char* Fault, const std::string& Where)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("  FAULT: %s: %s\n", Fault, Where.c_str());
		}
	}

	std::string Text(const FString& From) { return TCHAR_TO_UTF8(*From); }

	bool Same(const FMiniatureMesh& A, const FMiniatureMesh& B)
	{
		if (A.Vertices.Num() != B.Vertices.Num() || A.Triangles.Num() != B.Triangles.Num() || A.FunnelTops.Num() != B.FunnelTops.Num() || A.Ships.Num() != B.Ships.Num())
		{
			return false;
		}
		for (int32 K = 0; K < A.Vertices.Num(); ++K)
		{
			if (!(A.Vertices[K] == B.Vertices[K]) || !(A.Normals[K] == B.Normals[K]) || std::memcmp(&A.Colors[K], &B.Colors[K], sizeof(FColor)) != 0)
			{
				return false;
			}
		}
		for (int32 K = 0; K < A.Triangles.Num(); ++K)
		{
			if (A.Triangles[K] != B.Triangles[K])
			{
				return false;
			}
		}
		for (int32 Way = 0; Way < 2; ++Way)
		{
			if (A.Wake[Way].Vertices.Num() != B.Wake[Way].Vertices.Num())
			{
				return false;
			}
			for (int32 K = 0; K < A.Wake[Way].Vertices.Num(); ++K)
			{
				if (!(A.Wake[Way].Vertices[K] == B.Wake[Way].Vertices[K]))
				{
					return false;
				}
			}
		}
		return true;
	}

	FMiniatureMesh Fleet(const int32 (&Of)[5], const char* Nation, bool bUnderWay)
	{
		FMiniatureMesh Out;
		Out.Fleet(Of[0], Of[1], Of[2], Of[3], Of[4], 14.0, FLinearColor::White, FString(Nation), bUnderWay, true);
		return Out;
	}

	/** How far the highest of her stands under a place, metres: what a funnel's top or a wheel stands on. */
	double Under(const FMiniatureMesh& Of, const FVector& Place, double Reach, int32 Most)
	{
		double Best = 1e9;
		for (int32 K = 0; K < Most; ++K)
		{
			const FVector& P = Of.Vertices[K];
			if (std::hypot(P.X - Place.X, P.Y - Place.Y) < Reach)
			{
				Best = std::min(Best, std::fabs(P.Z - Place.Z));
			}
		}
		return Best;
	}
}

int main(int Count, char** Words)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	GProjectDir = PROJECT;
	GContentDir = GProjectDir + "Content/";
	Check(ConsoleByName().count("tc.Map.TrueShips") == 1 && !FMiniatureMesh::TrueShipsWanted(), "the switch is not there, or not off as it comes", "tc.Map.TrueShips");
	Check(ConsoleByName().count("tc.Speed.DeckPlanes") == 1, "the switch is not there", "tc.Speed.DeckPlanes");
	if (Faults)
	{
		return 1;
	}
	const auto Switch = [](double To) { ConsoleByName()["tc.Map.TrueShips"](To); };
	const auto DeckPlanes = [](double To) { ConsoleByName()["tc.Speed.DeckPlanes"](To); };
	const char* const Navies[] = { "UK", "USA", "GER", "JAP", "ITA", "FRA", "SOV", "SWE", "NED", "TUR", "GRE", "NOR", "DEN", "POL", "CAN", "AUS", "NZL", "SAF", "IND", "VIC", "FFR", "BRA", "ARG", "CHL", "POR", "SPA", "YUG", "ROM", "BUL", "FIN", "EST", "THA", "CHI" };
	const char* const Kinds[] = { "Battleship", "Carrier", "Cruiser", "Destroyer", "Submarine" };
	const double KeelOld = 3.6;

	// 4a. The switch off: the fleets as they were, kept to hold the others against.
	const int32 Fleets[][5] = { { 2, 1, 4, 9, 0 }, { 0, 1, 2, 6, 0 }, { 0, 0, 1, 5, 2 }, { 0, 0, 0, 3, 0 }, { 0, 0, 0, 0, 8 }, { 1, 2, 0, 0, 0 } };
	FMiniatureMesh::bDecksPlain = false;
	std::map<std::string, FMiniatureMesh> Were;
	std::map<std::string, std::string> Looked;
	for (const char* Navy : Navies)
	{
		for (int32 F = 0; F < 6; ++F)
		{
			const std::string Name = std::string(Navy) + std::to_string(F);
			Were[Name] = Fleet(Fleets[F], Navy, true);
			Looked[Name] = Text(FMiniatureMesh::FleetLook(Fleets[F][0], Fleets[F][1], Fleets[F][2], Fleets[F][3], Fleets[F][4], FString(Navy)));
		}
	}

	// 4b. On, with the files read aside: the old ships until they are there.
	Switch(1);
	Check(FMiniatureMesh::TrueShipsWanted(), "the switch turned on is not seen", "tc.Map.TrueShips");
	TheaterSpeed::ModelWarmNow = 1;
	{
		const auto From = std::chrono::steady_clock::now();
		const auto Gone = [From]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count(); };
		Check(FMiniatureMesh::TrueShipsSay(2, 1, 4, 9, 0, TEXT("GER")).IsEmpty(), "the look says the new ships are there before they are", "GER");
		const double Asked = Gone();
		const FMiniatureMesh Before = Fleet(Fleets[0], "GER", true); // (begun some microseconds after the reading: no file is through by then)
		Check(Same(Before, Were["GER0"]), "the fleet is not the old one while the files are read", "GER");
		while (FMiniatureMesh::TrueShipsSay(2, 1, 4, 9, 0, TEXT("GER")).IsEmpty() && Gone() < 30000.0)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		const double Came = Gone();
		Check(Came < 30000.0, "the files never came", "GER");
		const FMiniatureMesh After = Fleet(Fleets[0], "GER", true);
		Check(!Same(After, Were["GER0"]), "the files are there and the old ships still stand", "GER");
		Check(FMiniatureMesh::FleetLook(2, 1, 4, 9, 0, TEXT("GER")) != FString(Looked["GER0"].c_str()), "the look does not say that the ships are others", "GER");
		std::printf("a German fleet's files read aside: asked for in %.1f ms, there within %.0f ms on this machine\n", Asked, Came);
	}
	FMiniatureMesh::StopWarm();
	TheaterSpeed::ModelWarmNow = 0;

	// 1 and 2. Each ship.
	std::map<std::string, std::string> Files;
	std::printf("%-22s %8s %8s %8s %8s %8s %8s %6s\n", "ship", "faces", "were", "water", "long", "were", "beam", "stacks");
	for (const char* Navy : Navies)
	{
		for (int32 K = 0; K < 5; ++K)
		{
			const std::string Name = std::string(Kinds[K]) + ":" + Navy;
			const FMiniatureMesh::FTrueShip* She = FMiniatureMesh::TrueShip(Kinds[K], Navy);
			Check(She != nullptr, "no ship", Name);
			if (!She)
			{
				continue;
			}
			FMiniatureMesh Old;
			{
				TGuardValue<bool> Decks(FMiniatureMesh::bDecksPlain, true);
				Old.Vehicle(FString(Name.c_str()), FVector::ZeroVector, 1.0, 0.0);
			}
			const FMiniatureMesh& M = She->Model;
			const FBox Box(M.Vertices), Was(Old.Vertices);
			const double OldLong = Was.GetSize().X;
			TArray<FString> Asked;
			FMiniatureMesh::TrueShipFiles(Kinds[K], Navy, Asked);
			if (Files.emplace(Text(Asked[0]) + Text(FString(Navy)), "").second && (std::string(NavyKin::ShipsOf(Navy)) == Navy))
			{
				std::printf("%-22s %8d %8d %8.0f %8.0f %8.0f %8.1f %6d  %s\n", Name.c_str(), M.Triangles.Num() / 3, Old.Triangles.Num() / 3, She->Long, Box.GetSize().X, OldLong, She->Beam, M.FunnelTops.Num(), Text(Asked[0]).c_str());
			}
			// (a point for every colour and normal, and every corner a point)
			bool bWhole = M.Vertices.Num() > 0 && M.Normals.Num() == M.Vertices.Num() && M.Colors.Num() == M.Vertices.Num() && M.Triangles.Num() % 3 == 0;
			for (int32 T = 0; bWhole && T < M.Triangles.Num(); ++T)
			{
				bWhole = M.Vertices.IsValidIndex(M.Triangles[T]);
			}
			Check(bWhole, "a corner that is no point of hers", Name);
			// (her size, against the old ship's: the old wakes, berths and smoke were made for that)
			Check(She->Long > 0.78 * OldLong && She->Long < 1.22 * OldLong, "her length is far from the old ship's", Name);
			Check(She->Beam > 0.06 * She->Long && She->Beam < 0.18 * She->Long, "her beam at the waterline is no ship's", Name);
			Check(std::fabs(Box.Min.X + Box.Max.X) < 0.03 * She->Long, "she does not lie about her own middle", Name);
			// (her bows toward -X: a ship is fuller aft than forward, at the water)
			double Fore = 0.0, Aft = 0.0;
			for (const FVector& P : M.Vertices)
			{
				if (P.Z > -1.5 && P.Z < 2.5)
				{
					(P.X < -0.44 * She->Long ? Fore : P.X > 0.44 * She->Long ? Aft : Fore) = std::max(P.X < -0.44 * She->Long ? Fore : P.X > 0.44 * She->Long ? Aft : Fore, P.X < -0.44 * She->Long || P.X > 0.44 * She->Long ? std::fabs(P.Y) : 0.0);
				}
			}
			Check(K == 4 || Aft > Fore, "her stern is finer than her bows: is she the wrong way round?", Name);
			// (what lies deep is left out: nothing hangs lower than a face that reaches up over the old keel)
			int32 Deep = 0;
			for (int32 T = 0; T + 2 < M.Triangles.Num(); T += 3)
			{
				Deep += std::max({ M.Vertices[M.Triangles[T]].Z, M.Vertices[M.Triangles[T + 1]].Z, M.Vertices[M.Triangles[T + 2]].Z }) < -KeelOld ? 1 : 0;
			}
			Check(Deep == 0, "faces the sea hides are still drawn", Name);
			// (funnels)
			Check(K == 4 ? M.FunnelTops.Num() == 0 : M.FunnelTops.Num() > 0 && M.FunnelTops.Num() <= 4, "she has no funnels, or too many", Name);
			for (const FVector& Top : M.FunnelTops)
			{
				Check(Under(M, Top, 4.5, M.Vertices.Num()) < 1.5, "a funnel's top hangs in the air", Name);
				Check(std::fabs(Top.X) < 0.35 * She->Long && Top.Z > 5.0, "a funnel stands where none does", Name);
			}
			// (her navy's greys: on most of what stands up along her sides, hull and upper works)
			FLinearColor Hull, Upper;
			FMiniatureMesh::NavyGreys(Navy, Hull, Upper);
			const FColor Coat = Hull.ToFColor(true); // (a boat has the one grey, her hull four fifths of it: Tools/battle_ships_in.py's files)
			const FColor Two[] = { K == 4 ? FColor(static_cast<uint8>(Coat.R * 0.8), static_cast<uint8>(Coat.G * 0.8), static_cast<uint8>(Coat.B * 0.8)) : Coat, K == 4 ? Coat : Upper.ToFColor(true) };
			// (how far a colour is from a paint, whatever light the shading has left it: that light is Light)
			const auto Far = [](const FColor& A, const FColor& B, double& Light)
			{
				Light = std::clamp((A.R * B.R + A.G * B.G + A.B * B.B) / std::max(1.0 * (B.R * B.R + B.G * B.G + B.B * B.B), 1.0), std::pow(TheaterMapShips::Deepest, 1.0 / 2.2) - 0.01, 1.06);
				return std::max({ std::fabs(A.R - Light * B.R), std::fabs(A.G - Light * B.G), std::fabs(A.B - Light * B.B) });
			};
			int32 Painted = 0, Decks = 0;
			for (int32 V = 0; V < M.Vertices.Num(); ++V)
			{
				const FColor& C = M.Colors[V];
				Painted += C.A == 128 ? 1 : 0;
				Decks += C.A == 128 && M.Normals[V].Z > 0.6 ? 1 : 0;
				Check(C.A == 128 || C.A == 255, "a point whose finish is neither", Name);
			}
			Check(Painted > M.Vertices.Num() / 8 && Decks == 0, "her sides are no painted metal, or her decks are", Name);
			double Sides = 0.0, Hers = 0.0, HullHers = 0.0, Lit = 0.0;
			double Deck = 0.0, Dark = 0.0, Widest = 0.0;
			std::vector<double> Tones;
			for (int32 T = 0; T + 2 < M.Triangles.Num(); T += 3)
			{
				const FVector &A = M.Vertices[M.Triangles[T]], &B = M.Vertices[M.Triangles[T + 1]], &D = M.Vertices[M.Triangles[T + 2]];
				const FVector Middle = (A + B + D) / 3.0, Across = FVector::CrossProduct(B - A, D - A);
				if (Middle.Z > (K == 4 ? 0.3 : 1.5) && std::fabs(Across.Y) > 0.7 * Across.Size() && std::fabs(Middle.X) < 0.45 * She->Long)
				{
					const FColor& C = M.Colors[M.Triangles[T]];
					double Hull1 = 0.0, Upper1 = 0.0;
					const bool bHull = Far(C, Two[0], Hull1) <= 6, bUpper = Far(C, Two[1], Upper1) <= 6;
					Sides += Across.Size();
					Hers += bHull || bUpper ? Across.Size() : 0.0;
					HullHers += bHull ? Across.Size() : 0.0;
					Lit += Across.Size() * (bHull ? Hull1 : bUpper ? Upper1 : 0.0);
				}
				if (T / 3 < She->Faces && M.Normals[M.Triangles[T]].Z > 0.92 && M.Normals[M.Triangles[T + 1]].Z > 0.92 && M.Normals[M.Triangles[T + 2]].Z > 0.92 && Middle.Z > 0.5)
				{
					const FColor& C = M.Colors[M.Triangles[T]];
					const double Tone = 0.3 * C.R + 0.59 * C.G + 0.11 * C.B;
					Deck += Across.Size();
					Dark += Across.Size() * Tone;
					Tones.push_back(Tone);
					Widest = std::max({ Widest, (A - B).Size(), (B - D).Size(), (D - A).Size() });
				}
			}
			char Told[96];
			std::snprintf(Told, sizeof(Told), " (%.0f %% of them, %.0f %% her hull's)", 100.0 * Hers / std::max(Sides, 1.0), 100.0 * HullHers / std::max(Sides, 1.0));
			Check(Hers > 0.55 * Sides && HullHers > 0.1 * Sides, "her sides are not her navy's grey", Name + Told);
			// (a carrier's are half under the edge of her flight deck)
			Check(Lit > (K == 1 ? 0.70 : 0.86) * Hers, "her sides are left in the dark", Name + " " + std::to_string(Lit / std::max(Hers, 1.0)));
			// (her decks: darker than half of white, in pieces, and no two hundred metres of one tone)
			Check(Deck > 0.0 && Dark < 105.0 * Deck && Dark > 40.0 * Deck, "her decks are bright, or black", Name + " " + std::to_string(Dark / std::max(Deck, 1.0)));
			Check(Widest <= TheaterMapShips::Cell + 0.001, "a deck is not cut up", Name + " " + std::to_string(Widest));
			std::sort(Tones.begin(), Tones.end());
			Check(!Tones.empty() && Tones[Tones.size() * 9 / 10] - Tones[Tones.size() / 10] > 8.0, "her decks are one flat tone", Name);
			// (a carrier's aircraft: what stands on the ship as her file has her, from the first point after it)
			if (K == 1)
			{
				FMiniatureMesh Bare;
				Bare.Sculpted(Asked[0], Navy, FVector::ZeroVector, 1.0, 0.0, true);
				std::vector<float> At;
				std::vector<uint32_t> Corners(Bare.Triangles.GetData(), Bare.Triangles.GetData() + Bare.Triangles.Num());
				for (const FVector& P : Bare.Vertices)
				{
					At.insert(At.end(), { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) });
				}
				const std::vector<CardShip::Spot> Spots = CardShip::Park(At, Corners, 1.0);
				Check(Spots.size() >= 5, "fewer than five aircraft on deck", Name + " " + std::to_string(Spots.size()));
				int32 Wheels = 0;
				for (size_t S = 0; S < std::min<size_t>(Spots.size(), 8); ++S)
				{
					double Lowest = 1e9, Highest = -1e9;
					for (int32 V = M.Vertices.Num() - 1; V >= 0 && V >= M.Vertices.Num() - 9000; --V)
					{
						const FVector& P = M.Vertices[V];
						if (std::hypot(P.X - Spots[S].X, P.Y - Spots[S].Y) < 1.6 && P.Z > Spots[S].Deck - 0.2)
						{
							Lowest = std::min(Lowest, P.Z);
							Highest = std::max(Highest, P.Z);
						}
					}
					Wheels += std::fabs(Lowest - Spots[S].Deck) < 0.15 && Highest > Spots[S].Deck + 2.0 && Highest < Spots[S].Deck + 5.0 ? 1 : 0;
				}
				Check(Wheels == static_cast<int32>(std::min<size_t>(Spots.size(), 8)), "an aircraft does not stand on the deck", Name);
			}
		}
	}

	// 5. Cutting a deck up: every ship's own file.
	{
		std::map<std::string, bool> Cut;
		double Slowest = 0.0;
		for (const char* Navy : Navies)
		{
			for (int32 K = 0; K < 5; ++K)
			{
				TArray<FString> Asked;
				FMiniatureMesh::TrueShipFiles(Kinds[K], Navy, Asked);
				if (Asked.Num() == 0 || !Cut.emplace(Text(Asked[0]), true).second)
				{
					continue;
				}
				FMiniatureMesh Bare;
				Bare.Sculpted(Asked[0], Navy, FVector::ZeroVector, 1.0, 0.0, true);
				TheaterMapShips::FShape S;
				for (int32 V = 0; V < Bare.Vertices.Num(); ++V)
				{
					S.Points.push_back({ Bare.Vertices[V].X, Bare.Vertices[V].Y, Bare.Vertices[V].Z });
					S.Facings.push_back({ Bare.Normals[V].X, Bare.Normals[V].Y, Bare.Normals[V].Z });
					S.Paints.push_back({ Bare.Colors[V].R, Bare.Colors[V].G, Bare.Colors[V].B, Bare.Colors[V].A });
				}
				S.Triangles.assign(Bare.Triangles.GetData(), Bare.Triangles.GetData() + Bare.Triangles.Num());
				// (what her decks cover, and how long all their outer edges are: a side that two faces share, whatever points they have it by, is no edge)
				const auto Measured = [](const TheaterMapShips::FShape& Of, double& Area, double& Edge)
				{
					using FAt = std::array<int64_t, 3>;
					std::map<std::pair<FAt, FAt>, int32> Sides;
					Area = Edge = 0.0;
					const auto At = [&Of](int32 V) { return FAt{ std::llround(Of.Points[V][0] * 1.0e5), std::llround(Of.Points[V][1] * 1.0e5), std::llround(Of.Points[V][2] * 1.0e5) }; };
					for (size_t T = 0; T + 2 < Of.Triangles.size(); T += 3)
					{
						const int32_t* C = &Of.Triangles[T];
						if (Of.Facings[C[0]][2] > TheaterMapShips::Level && Of.Facings[C[1]][2] > TheaterMapShips::Level && Of.Facings[C[2]][2] > TheaterMapShips::Level)
						{
							const auto &A = Of.Points[C[0]], &B = Of.Points[C[1]], &D = Of.Points[C[2]];
							Area += 0.5 * std::hypot((B[1] - A[1]) * (D[2] - A[2]) - (B[2] - A[2]) * (D[1] - A[1]), (B[2] - A[2]) * (D[0] - A[0]) - (B[0] - A[0]) * (D[2] - A[2]), (B[0] - A[0]) * (D[1] - A[1]) - (B[1] - A[1]) * (D[0] - A[0]));
							for (int32 E = 0; E < 3; ++E)
							{
								Sides[std::minmax(At(C[E]), At(C[(E + 1) % 3]))] ^= 1;
							}
						}
					}
					for (const auto& Side : Sides)
					{
						const FAt &P = Side.first.first, &Q = Side.first.second;
						Edge += Side.second ? 1.0e-5 * std::hypot(static_cast<double>(P[0] - Q[0]), static_cast<double>(P[1] - Q[1]), static_cast<double>(P[2] - Q[2])) : 0.0;
					}
				};
				double Area = 0.0, Edge = 0.0, AreaCut = 0.0, EdgeCut = 0.0;
				Measured(S, Area, Edge);
				const auto From = std::chrono::steady_clock::now();
				TheaterMapShips::Shade(S);
				Slowest = std::max(Slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count());
				Measured(S, AreaCut, EdgeCut);
				Check(Area > 0.0 && std::fabs(AreaCut - Area) < 0.001 * Area + 0.01, "cutting her decks up lost some of them, or laid some twice", Text(Asked[0]));
				Check(std::fabs(EdgeCut - Edge) < 0.002 * Edge + 0.05, "cutting her decks up opened a gap", Text(Asked[0]) + " " + std::to_string(Edge) + " " + std::to_string(EdgeCut));
			}
		}
		std::printf("%zu files shaded, the slowest in %.1f ms on this machine\n", Cut.size(), Slowest);
	}

	// 7. Her guns turned.
	{
		std::map<std::string, bool> Turned;
		for (const char* Navy : Navies)
		{
			TArray<FString> Asked;
			FMiniatureMesh::TrueShipFiles("Destroyer", Navy, Asked);
			const FMiniatureMesh::FTrueShip* She = FMiniatureMesh::TrueShip("Destroyer", Navy);
			if (!She || !Turned.emplace(Text(Asked[0]), true).second)
			{
				continue;
			}
			const FMiniatureMesh& M = She->Model;
			std::map<std::string, std::vector<int32>> Turrets;
			for (int32 K = 0; K < She->Muzzles.Num(); ++K) { Turrets[Text(She->Muzzles[K].Turret)].push_back(K); }
			Check(Turrets.size() >= 3 && Turrets.size() <= 6, "a destroyer with fewer than three turrets, or more than six", Text(Asked[0]));
			int32 Fewest = 1 << 30, Most = 0;
			for (const double Bears : { -140.0, -105.0, -90.0, -60.0, 60.0, 90.0, 105.0, 140.0 })
			{
				const std::string Name = Text(Asked[0]) + " toward " + std::to_string(static_cast<int32>(Bears));
				FMiniatureMesh Now;
				TArray<FVector> Muzzles;
				She->Train(Bears, Now, Muzzles);
				Check(Now.Vertices.Num() == M.Vertices.Num() && Now.Triangles.Num() == M.Triangles.Num() && Now.FunnelTops.Num() == M.FunnelTops.Num() && Muzzles.Num() == She->Muzzles.Num(), "she has other points, funnels or muzzles", Name);
				const FVector Toward(-std::cos(FMath::DegreesToRadians(Bears)), -std::sin(FMath::DegreesToRadians(Bears)), 0.0); // (her bows toward -X, her right hand at -Y)
				std::vector<bool> Moved;
				for (int32 V = 0; V < M.Vertices.Num(); ++V) { Moved.push_back((Now.Vertices[V] - M.Vertices[V]).Size() > 1.0e-6); }
				// (no face is torn: its corners stay as far apart as they were)
				double Torn = 0.0;
				for (int32 T = 0; T < M.Triangles.Num(); ++T)
				{
					const int32 A = M.Triangles[T], B = M.Triangles[T % 3 == 2 ? T - 2 : T + 1];
					Torn = std::max(Torn, std::fabs((M.Vertices[A] - M.Vertices[B]).Size() - (Now.Vertices[A] - Now.Vertices[B]).Size()));
				}
				Check(Torn < 1.0e-6, "a face is torn", Name);
				for (const auto& Turret : Turrets)
				{
					const FMiniatureMesh::FTrueShip::FMuzzle& First = She->Muzzles[Turret.second[0]];
					const double Aft = First.bAft ? 1.0 : -1.0;
					int32 Hers = 0, Left = 0, Reaches = 0;
					FBox House(ForceInit);
					for (int32 V = 0; V < M.Vertices.Num(); ++V)
					{
						const FVector& P = M.Vertices[V];
						const double Behind = Aft * (First.At.X - P.X);
						if (Moved[V] && Behind > -0.2 && Behind < 10.6 && std::fabs(P.Z - First.At.Z) < 1.5) { ++Hers; }
						if (Moved[V] && Behind > 4.7 && Behind < 10.6 && std::fabs(P.Z - First.At.Z) < 1.5) { House += P; }
						for (const int32 K : Turret.second) // (capstans and the foot of a stay lie right under the muzzles)
						{
							const FVector& At = She->Muzzles[K].At;
							Left += !Moved[V] && Aft * (At.X - P.X) > 1.3 && Aft * (At.X - P.X) < 3.5 && std::fabs(P.Y - At.Y) < 0.3 && std::fabs(P.Z - At.Z) < 0.3 ? 1 : 0;
						}
					}
					Fewest = std::min(Fewest, Hers);
					Most = std::max(Most, Hers);
					Check(Hers >= 60 && House.IsValid && House.GetSize().Y > 2.0, "a turret did not turn, or only its barrels did", Name + ", turret " + Turret.first + " " + std::to_string(Hers));
					Check(Left == 0, "a piece of a barrel stays where it was", Name + ", turret " + Turret.first + " " + std::to_string(Left));
					int32 Stays = 0;
					for (int32 V = 0; House.IsValid && V < M.Vertices.Num(); ++V)
					{
						const FVector& P = M.Vertices[V];
						Stays += !Moved[V] && std::fabs(P.X - House.GetCenter().X) < 0.3 * House.GetSize().X && std::fabs(P.Y) < 0.3 * House.GetSize().Y && P.Z > First.At.Z - 0.3 && P.Z < House.Max.Z - 0.1 ? 1 : 0;
					}
					Check(Stays == 0, "a piece of a turret's house stays where it was", Name + ", turret " + Turret.first + " " + std::to_string(Stays));
					for (const int32 K : Turret.second)
					{
						// (at the muzzle and for three metres behind it there is a barrel, and it points where it should)
						double Nearest = 1.0e9;
						for (int32 V = 0; V < Now.Vertices.Num(); ++V)
						{
							const FVector Off = Now.Vertices[V] - Muzzles[K];
							Nearest = std::min(Nearest, Moved[V] ? Off.Size() : 1.0e9);
							const double Back = -FVector::DotProduct(Off, Toward);
							Reaches += Moved[V] && Back > 1.5 && Back < 7.0 && (Off + Toward * Back).Size() < 0.45 ? 1 : 0;
						}
						Check(Nearest < 0.6, "a muzzle hangs in the air", Name + ", turret " + Turret.first + " " + std::to_string(Nearest));
					}
					Check(Reaches > 0, "a barrel does not point where it should", Name + ", turret " + Turret.first);
				}
				// (and nothing else: every point that moved is a turret's, none is of her hull or bridge)
				int32 Strays = 0;
				for (int32 V = 0; V < M.Vertices.Num(); ++V)
				{
					bool bTurret = !Moved[V];
					for (int32 K = 0; !bTurret && K < She->Muzzles.Num(); ++K)
					{
						const FMiniatureMesh::FTrueShip::FMuzzle& Muzzle = She->Muzzles[K];
						const double Behind = (Muzzle.bAft ? 1.0 : -1.0) * (Muzzle.At.X - M.Vertices[V].X);
						bTurret = Behind > -0.25 && Behind < 10.7 && std::fabs(M.Vertices[V].Z - Muzzle.At.Z) < 1.5 && std::fabs(M.Vertices[V].Y) < 2.0;
					}
					Strays += bTurret ? 0 : 1;
				}
				Check(Strays == 0, "something that is no turret turns with them", Name + " " + std::to_string(Strays));
			}
			std::printf("%s: %zu turrets turned, of %d to %d points\n", Text(Asked[0]).c_str(), Turrets.size(), Fewest, Most);
		}
	}

	// 3. The fleets.
	int64 New = 0, Fine = 0, Plain = 0;
	for (const char* Navy : Navies)
	{
		for (int32 F = 0; F < 6; ++F)
		{
			const std::string Name = std::string(Navy) + std::to_string(F);
			const FMiniatureMesh Now = Fleet(Fleets[F], Navy, true);
			const FMiniatureMesh& Then = Were[Name];
			FMiniatureMesh Light;
			{
				DeckPlanes(1);
				Switch(0);
				Light = Fleet(Fleets[F], Navy, true);
				Switch(1);
				DeckPlanes(0);
			}
			New += Now.Triangles.Num() / 3;
			Fine += Then.Triangles.Num() / 3;
			Plain += Light.Triangles.Num() / 3;
			Check(Now.Ships.Num() == Then.Ships.Num() && Now.Ships.Num() > 0, "not as many ships", Name);
			for (int32 S = 0; S < Now.Ships.Num() && S < Then.Ships.Num(); ++S)
			{
				const FMiniatureMesh::FShip &A = Now.Ships[S], &B = Then.Ships[S];
				Check(A.Middle == B.Middle && A.Ahead == B.Ahead && A.Class == B.Class, "a ship lies elsewhere", Name);
				Check(A.Long > 0.7 * B.Long && A.Long < 1.25 * B.Long && A.Beam > 0.5 * B.Beam && A.Beam < 1.4 * B.Beam, "a ship's length or beam is far from the old one's", Name);
				Check((A.FunnelCount > 0) == (B.FunnelCount > 0) && A.FirstFunnel + A.FunnelCount <= Now.FunnelTops.Num(), "her smoke is lost", Name);
				Check(A.FirstVertex + A.VertexCount <= Now.Vertices.Num() && A.FirstIndex + A.IndexCount <= Now.Triangles.Num(), "her run of points is not hers", Name);
			}
			Check(Now.Wake[0].Vertices.Num() > 0 && Now.Wake[1].Vertices.Num() > 0, "a fleet under way has no wake", Name);
			FMiniatureMesh WakeOnly;
			WakeOnly.Fleet(Fleets[F][0], Fleets[F][1], Fleets[F][2], Fleets[F][3], Fleets[F][4], 14.0, FLinearColor::White, FString(Navy), true, false);
			bool bSameWake = WakeOnly.Vertices.Num() == 0 && WakeOnly.Wake[0].Vertices.Num() == Now.Wake[0].Vertices.Num();
			for (int32 V = 0; bSameWake && V < Now.Wake[0].Vertices.Num(); ++V)
			{
				bSameWake = Now.Wake[0].Vertices[V] == WakeOnly.Wake[0].Vertices[V];
			}
			Check(bSameWake, "her wake laid alone (tc.Speed.KeepShips) is another", Name);
			// 6. Torn foam, on the sea it is for.
			TGuardValue<bool> Windy(FMiniatureMesh::bWindSea, true);
			FMiniatureMesh Whole, Torn;
			Whole.Fleet(Fleets[F][0], Fleets[F][1], Fleets[F][2], Fleets[F][3], Fleets[F][4], 14.0, FLinearColor::White, FString(Navy), true, false);
			{
				TGuardValue<bool> Lace(FMiniatureMesh::bLaceWake, true);
				Torn.Fleet(Fleets[F][0], Fleets[F][1], Fleets[F][2], Fleets[F][3], Fleets[F][4], 14.0, FLinearColor::White, FString(Navy), true, false);
			}
			for (int32 Way = 0; Way < 2; ++Way)
			{
				const auto &A = Whole.Wake[Way], &B = Torn.Wake[Way];
				bool bAlike = A.Vertices.Num() > 0 && A.Vertices.Num() == B.Vertices.Num() && A.Triangles.Num() == B.Triangles.Num() && A.Beams.Num() == 0 && B.Beams.Num() == B.Vertices.Num();
				for (int32 V = 0; bAlike && V < A.Vertices.Num(); ++V)
				{
					bool bOfHers = false;
					for (const FMiniatureMesh::FShip& Ship : Now.Ships)
					{
						bOfHers = bOfHers || std::fabs(Ship.Beam - B.Beams[V]) < 0.001 * Ship.Beam;
					}
					bAlike = bOfHers && A.Vertices[V] == B.Vertices[V] && A.UVs[V] == B.UVs[V] && A.Colors[V].R == B.Colors[V].R && A.Colors[V].B == B.Colors[V].B && A.Colors[V].A == B.Colors[V].A;
				}
				Check(bAlike, "the torn wake lies elsewhere, or a point does not know its ship's beam", Name);
			}
		}
	}
	const int32 Navs = static_cast<int32>(sizeof(Navies) / sizeof(Navies[0]));
	std::printf("%d fleets: %lld faces; the old ones %lld, and %lld with the plain fighters on deck\n", Navs * 6, static_cast<long long>(New), static_cast<long long>(Fine), static_cast<long long>(Plain));
	Check(New < Fine, "the new fleets are heavier than the old", "all");

	// (the years: a navy's deck aircraft change, and the look says so)
	FMiniatureMesh::Year = 1940;
	const FString Early = FMiniatureMesh::FleetLook(0, 1, 0, 0, 0, TEXT("USA"));
	FMiniatureMesh::Year = 1944;
	const FString Late = FMiniatureMesh::FleetLook(0, 1, 0, 0, 0, TEXT("USA"));
	FMiniatureMesh::Year = 1939;
	Check(Early != Late, "America's deck aircraft do not change with the years", "USA");

	// 4c. Off again: the old fleets, to the last point.
	Switch(0);
	for (const char* Navy : Navies)
	{
		for (int32 F = 0; F < 6; ++F)
		{
			const std::string Name = std::string(Navy) + std::to_string(F);
			Check(Same(Fleet(Fleets[F], Navy, true), Were[Name]), "with the switch off again the fleet is not the old one", Name);
			Check(Text(FMiniatureMesh::FleetLook(Fleets[F][0], Fleets[F][1], Fleets[F][2], Fleets[F][3], Fleets[F][4], FString(Navy))) == Looked[Name], "with the switch off again its look is another", Name);
		}
	}
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
