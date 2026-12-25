// Where each ship's crew stands (the row "deckcrew"; Battle/ShipCrewCore.h, Battle/DECK-CREW.md). The ship modeller stood
// some sixty to three hundred still figures on every finer ship, each at his work: at a light gun's sights, with a clip in
// his arms behind her breech, on the bridge wing with his glasses. This reads them out of her near form, man by man, into
// Content/Models/Ships/Fine/<Name>.crew.json, so that living men can take their places and the figures be left out.
//
// A figure is a run of points painted in a set order (tools/battle-models/shipfit.py's man, and the older one of the big
// ships): his trunk, his vest, his head and his hat between his limbs. From the middles of those runs come where he stands,
// the way he faces, what he does with his hands and what he holds. With them go her guard rails: the top wire's places, from
// forward aft, for the men who crowd to it when she is lost.
//
// Usage: stations FOLDER-OF-Fine OUT-FOLDER [NAME ...]     (no names: every ship in the folder)
#include "Battle/LandJson.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipFineCore.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
	struct V3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	double Apart(const V3& A, const V3& B) { return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z)); }

	struct Run
	{
		std::string Paint;
		size_t First = 0, Many = 0;
		V3 Mid;
		double Low = 0.0, Top = 0.0;
	};

	std::vector<uint8_t> Whole(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}

	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::vector<uint8_t> Packed = Whole(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(Packed.data(), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, Packed.data() + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	/** What he does, by where his seat and his hands are (his own axes over the soles of his feet, metres). */
	const char* Does(double Seat, double FeetAhead, const V3& Left, const V3& Right)
	{
		const double Ahead = 0.5 * (Left.X + Right.X), Wide = 0.5 * std::fabs(Left.Y - Right.Y), Up = 0.5 * (Left.Z + Right.Z);
		if (Seat < 0.70) return FeetAhead > 0.25 ? "sit" : "kneel";
		if (Up > 1.75) return "reach";
		if (Up > 1.48) return "look";
		if (Ahead < 0.0) return "ease";
		if (Seat < 0.93 && Up < 1.12 && Ahead > 0.45) return "haul";
		if (Ahead > 0.44 && Up > 1.12) return "gun";
		if (Up > 1.27 && Wide > 0.20) return "point";
		if (Ahead > 0.36 && Wide > 0.20) return "rail";
		if (Ahead > 0.22) return "load";
		return "stand";
	}

	bool One(const std::string& From, const std::string& Into, const std::string& Name)
	{
		ShipFineCore::Mesh M;
		const std::vector<uint8_t> Told = Whole(From + "/" + Name + ".json");
		LandJson::Json Head;
		std::string Error;
		if (!Mesh(From + "/" + Name + ".near.shp", M) || !LandJson::Parse(std::string(Told.begin(), Told.end()), Head, Error))
		{
			std::printf("%s: cannot be read\n", Name.c_str());
			return false;
		}
		std::vector<std::string> Paints;
		for (const LandJson::Json& P : Head["paint_names"].Items) Paints.push_back(P.Str());
		std::vector<int> Group(M.Points, 0);
		for (size_t G = 0; G < M.Groups.size(); ++G)
		{
			for (uint32_t I = 0; I < M.Groups[G].Indices; ++I) Group[M.Index[M.Groups[G].FirstIndex + I]] = static_cast<int>(G);
		}
		// (the file's own axes, as its sockets have them: ahead, starboard, up)
		auto At = [&M](size_t I) { return V3{ -static_cast<double>(M.At[I * 3]), -static_cast<double>(M.At[I * 3 + 1]), static_cast<double>(M.At[I * 3 + 2]) }; };
		std::vector<Run> Runs;
		for (size_t I = 0; I < M.Points; ++I)
		{
			const std::string& P = Paints[M.Paint[I]];
			if (Runs.empty() || Runs.back().Paint != P) Runs.push_back({ P, I, 0, {}, 1e9, -1e9 });
			Run& R = Runs.back();
			const V3 Here = At(I);
			++R.Many;
			R.Mid = { R.Mid.X + Here.X, R.Mid.Y + Here.Y, R.Mid.Z + Here.Z };
			R.Low = std::min(R.Low, Here.Z);
			R.Top = std::max(R.Top, Here.Z);
		}
		for (Run& R : Runs)
		{
			const double By = 1.0 / static_cast<double>(R.Many);
			R.Mid = { R.Mid.X * By, R.Mid.Y * By, R.Mid.Z * By };
		}
		auto Is = [&Runs](size_t I, std::initializer_list<const char*> Any) { return I < Runs.size() && std::any_of(Any.begin(), Any.end(), [&](const char* W) { return Runs[I].Paint == W; }); };
		std::vector<size_t> Heads;
		for (size_t I = 2; I + 1 < Runs.size(); ++I)
		{
			if (Is(I, { "skin" }) && Is(I - 1, { "vest", "shirt" }) && Is(I - 2, { "suit" }) && Is(I + 1, { "helmet", "flash", "gunmetal", "hair" }) && Apart(Runs[I].Mid, Runs[I - 1].Mid) < 0.6
				&& Runs[I].Mid.Z > Runs[I - 1].Mid.Z + 0.1 && Runs[I].Top - Runs[I].Low > 0.08)
			{
				Heads.push_back(I);
			}
		}
		std::string Men;
		size_t Count = 0, Broken = 0;
		for (size_t Q = 0; Q < Heads.size(); ++Q)
		{
			const size_t H = Heads[Q], Trunk = H - 2, Stop = Q + 1 < Heads.size() ? Heads[Q + 1] - 2 : Runs.size();
			// (the older figures have their legs before the trunk and their arms after it; the newer a leg and an arm, twice, after)
			const bool bOlder = Is(H + 2, { "shirt", "skin" });
			size_t First = Trunk, Last = H + 1;
			while (bOlder && First > 0 && Trunk - First < 4 && Is(First - 1, { "suit", "gunmetal" })) --First;
			while (Last + 1 < Stop && Last - H - 1 < (bOlder ? 4u : 8u) && Is(Last + 1, { "suit", "gunmetal", "shirt", "skin" })) ++Last;
			std::vector<size_t> Legs, Feet, Arms, Hands;
			for (size_t I = First; I <= Last; ++I)
			{
				if (I >= Trunk && I <= H + 1) continue;
				(Runs[I].Paint == "suit" ? Legs : Runs[I].Paint == "gunmetal" ? Feet : Runs[I].Paint == "shirt" ? Arms : Hands).push_back(I);
			}
			if (Legs.size() != 2 || Arms.size() != 2)
			{
				++Broken;
				continue;
			}
			const char* Holds = "";
			if (Last + 1 < Stop && Is(Last + 1, { "ammo", "gunmetal", "brass" }) && Apart(Runs[Last + 1].Mid, Runs[H - 1].Mid) < 0.75)
			{
				++Last;
				Holds = Is(Last, { "gunmetal" }) ? "drum" : "round";
			}
			// (his left side's limbs come first)
			V3 Side{ Runs[Arms[1]].Mid.X - Runs[Arms[0]].Mid.X + Runs[Legs[1]].Mid.X - Runs[Legs[0]].Mid.X, Runs[Arms[1]].Mid.Y - Runs[Arms[0]].Mid.Y + Runs[Legs[1]].Mid.Y - Runs[Legs[0]].Mid.Y, 0.0 };
			const double Long = std::hypot(Side.X, Side.Y);
			if (Long < 1e-3)
			{
				++Broken;
				continue;
			}
			Side = { Side.X / Long, Side.Y / Long, 0.0 };
			const V3 Ahead{ Side.Y, -Side.X, 0.0 }, Seat = Runs[Trunk].Mid;
			double Sole = 1e9;
			for (const size_t F : Feet.empty() ? Legs : Feet) Sole = std::min(Sole, Runs[F].Low);
			auto Own = [&](const V3& P) { return V3{ (P.X - Seat.X) * Ahead.X + (P.Y - Seat.Y) * Ahead.Y, (P.X - Seat.X) * Side.X + (P.Y - Seat.Y) * Side.Y, P.Z - Sole }; };
			V3 Hand[2] = { Own(Runs[Hands.empty() ? Arms[0] : Hands[0]].Mid), Own(Runs[Hands.size() > 1 ? Hands[1] : Arms[1]].Mid) };
			const V3 Foot = Feet.empty() ? V3() : Own(Runs[Feet[0]].Mid);
			const bool bCap = Is(H + 1, { "flash" });
			const char* Wears = Is(H + 1, { "helmet" }) ? "helmet" : bCap ? (Runs[H + 1].Top - Runs[H + 1].Low > 0.2 ? "hood" : "cap") : "bare";
			const size_t P0 = Runs[First].First, P1 = Runs[Last].First + Runs[Last].Many;
			char Line[320];
			std::snprintf(Line, sizeof(Line), "%s\n  {\"at\": [%.2f, %.2f, %.2f], \"yaw\": %.0f, \"does\": \"%s\", \"seat\": %.2f, \"wears\": \"%s\", \"vest\": %s, \"holds\": \"%s\", \"group\": %d, \"points\": [%zu, %zu]}",
				Count > 0 ? "," : "", Seat.X, Seat.Y, Sole, std::atan2(Ahead.Y, Ahead.X) * 57.29577951308232, Does(Seat.Z - Sole, Foot.X, Hand[0], Hand[1]), Seat.Z - Sole, Wears, Is(H - 1, { "vest" }) ? "true" : "false", Holds,
				Group[P0], P0, P1 - P0);
			Men += Line;
			++Count;
		}
		// Her rails: the wires are painted as rope, the topmost about a metre over the deck beside it; of those abreast of one
		// another the outermost counts.
		const ShipDecks::Grid Decks = ShipDecks::Of(M.At.data(), M.Points, M.Index.data(), M.Index.size());
		std::string Rails[2];
		for (const int S : { 0, 1 })
		{
			const double Side = S == 1 ? 1.0 : -1.0;
			std::vector<V3> Best(static_cast<size_t>(std::max(0, Decks.Cols)), V3{ 0.0, 0.0, -1.0 });
			for (size_t I = 0; I < M.Points; ++I)
			{
				const V3 P = At(I);
				if (Paints[M.Paint[I]] != "rope" || P.Y * Side < 0.5) continue;
				const int C = static_cast<int>(std::floor((-P.X - Decks.X0) / Decks.Cell));
				if (C < 0 || C >= Decks.Cols) continue;
				bool bRail = false;
				for (const double In : { 0.3, 0.8 })
				{
					double Deck = 0.0;
					bRail = bRail || (ShipDecks::DeckAt(Decks, -P.X, -(P.Y - In * Side), Deck) && P.Z - Deck > 0.88 && P.Z - Deck < 1.25);
				}
				// (nothing of a deck farther out than a metre: else it is a rail within her)
				double Deck = 0.0;
				if (!bRail || (ShipDecks::DeckAt(Decks, -P.X, -(P.Y + 1.2 * Side), Deck) && std::fabs(P.Z - Deck) < 2.0)) continue;
				V3& B = Best[static_cast<size_t>(C)];
				if (B.Z < 0.0 || P.Y * Side > B.Y * Side) B = P;
			}
			double Last = 1e9;
			for (const V3& P : Best)
			{
				if (P.Z < 0.0 || Last - P.X < 0.6) continue;
				Last = P.X;
				char Line[64];
				std::snprintf(Line, sizeof(Line), "%s[%.2f, %.2f, %.2f]", Rails[S].empty() ? "" : ", ", P.X, P.Y, P.Z);
				Rails[S] += Line;
			}
		}
		std::ofstream File(Into + "/" + Name + ".crew.json");
		File << "{\"name\": \"" << Name << "\", \"about\": \"Made by Tools/ship_crew (stations): the men her modeller stood on her, read off her near form. Metres; x ahead, y starboard, z up from her waterline; yaw degrees from her bow toward starboard; "
			<< "seat, his hips over his soles; group, the part of her he stands on (0 her hull, 1 + 2K a turret's house); points, the figure's in her near form. Rails: places of the top wire, from forward aft.\", \"near_points\": " << M.Points << ",\n\"rails\": {\"port\": [" << Rails[0] << "],\n\"starboard\": [" << Rails[1] << "]},\n\"men\": [" << Men << "\n]}\n";
		std::printf("%-18s %3zu men, %zu + %zu places of rail%s\n", Name.c_str(), Count, static_cast<size_t>(std::count(Rails[0].begin(), Rails[0].end(), '[')), static_cast<size_t>(std::count(Rails[1].begin(), Rails[1].end(), '[')), Broken > 0 ? (", " + std::to_string(Broken) + " figures not whole, left as they are").c_str() : "");
		return File.good() && Count > 0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("stations FOLDER-OF-Fine OUT-FOLDER [NAME ...]\n");
		return 2;
	}
	std::vector<std::string> Names(Argv + 3, Argv + Argc);
	if (Names.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Argv[1]))
		{
			const std::string File = E.path().filename().string();
			const std::string Ends = ".near.shp";
			if (File.size() > Ends.size() && File.compare(File.size() - Ends.size(), Ends.size(), Ends) == 0) Names.push_back(File.substr(0, File.size() - Ends.size()));
		}
		std::sort(Names.begin(), Names.end());
	}
	bool bGood = true;
	for (const std::string& N : Names) bGood = One(Argv[1], Argv[2], N) && bGood;
	return bGood ? 0 : 1;
}
