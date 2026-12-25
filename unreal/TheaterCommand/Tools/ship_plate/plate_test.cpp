// The ships' plating test (the row "shipplates": Battle/ShipPlateInk.inl, Battle/ShipPlateCore.h): every finer ship's own
// points through the ink, near and far. No Unreal and no graphics chip; the ink is the shader's own text compiled as C++.
//
//   plate_test <Source/TheaterCommand> <Content/Models/Ships/Fine> <Content/Data/Battle/ship-openings.json>
#include "../ship_grit/chip.h"
#include "../ship_grit/ship_file.h"

#include "Battle/ShipOpenings.h"
#include "Battle/ShipPlateCore.h"

#include <algorithm>
#include <filesystem>
#include <set>

using Chip::float3;
using ShipGritCore::Kind;

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const std::string& What, const std::string& Said = std::string())
	{
		(bGood ? Passed : Failed) += 1;
		if (!bGood)
		{
			std::printf("  FAILED: %s%s%s\n", What.c_str(), Said.empty() ? "" : ": ", Said.c_str());
		}
	}
	struct Got
	{
		float3 Colour, Finish, Lean;
	};
	Got Lay(const ShipPlateCore::Laid& Hers, float Much, double Long, float3 At, float3 Face, float3 Paint, Kind What, float Piece, float Foot)
	{
		Chip::ShipPlateFns Ink;
		const ShipPlateCore::Four P = ShipPlateCore::PlatesOf(Hers, Much, Long), S = ShipPlateCore::StrakesOf(Hers);
		Got Out;
		Out.Colour = Ink.Plated(At, Face, float3(Foot, Foot, Foot), Paint, static_cast<float>(What), Piece, 0.37f, P.X, P.Y, P.Z, P.W, S.X, S.Y, S.Z, S.W, Out.Finish, Out.Lean);
		return Out;
	}
	bool Same(float3 A, float3 B) { return A.x == B.x && A.y == B.y && A.z == B.z; }
	float Long(float3 A) { return std::sqrt(A.x * A.x + A.y * A.y + A.z * A.z); }
	std::string Num(double X) { return std::to_string(X); }
}

int main(int Count, char** Said)
{
	if (Count < 4)
	{
		std::fprintf(stderr, "plate_test <Source/TheaterCommand> <Fine> <ship-openings.json>\n");
		return 2;
	}
	const std::string Source = Said[1], Fine = Said[2];
	const float3 Grey(0.21f, 0.23f, 0.25f);

	std::printf("The table\n");
	std::set<std::string> Models;
	for (const auto& Each : std::filesystem::directory_iterator(Fine))
	{
		if (Each.path().extension() == ".json") Models.insert(Each.path().stem().string());
	}
	std::set<std::string> Rows;
	for (const ShipPlateCore::Laid& Each : ShipPlateCore::Table)
	{
		Check(Rows.insert(Each.Name).second, "each ship once", Each.Name);
		Check(Models.count(Each.Name) == 1, "each has a model", Each.Name);
		Check(Each.Welded >= 0.0f && Each.Welded <= 1.0f && Each.Bow >= 0.0f && Each.Bow <= 0.6f && Each.HullHigh > 1.2f && Each.HullHigh < 2.7f && Each.UpperHigh > 1.2f && Each.UpperHigh < 2.7f && Each.HullLift >= 0.0f && Each.HullLift < 1.0f && Each.UpperLift >= 0.0f && Each.UpperLift < 1.0f,
			"plates of a size that a yard can roll", Each.Name);
	}
	for (const std::string& Each : Models)
	{
		Check(Rows.count(Each) == 1, "each finer model has its plates (Tools/ship_plate/fit.cpp prints a new one's row)", Each);
	}
	Check(ShipPlateCore::Of("NoSuchShip").HullHigh > 1.0f && std::string(ShipPlateCore::Of("Iowa").Name) == "Iowa", "one that is not in it is plated all the same");

	std::printf("Her own points\n");
	long Asked = 0;
	int Ships = 0;
	double Darkest = 0.0, Brightest = 0.0, Steepest = 0.0, Drift = 0.0;
	std::string Which;
	for (const std::string& Name : Models)
	{
		ShipFile Ship;
		if (!Ship.Read(Fine, Name, ShipFineCore::Form::Far))
		{
			Check(false, "she reads", Name);
			continue;
		}
		++Ships;
		const ShipPlateCore::Laid& Hers = ShipPlateCore::Of(Name);
		const double Length = Ship.Mesh.Most[0] - Ship.Mesh.Least[0];
		bool bOff = true, bWood = true, bFar = true, bWhole = true;
		double Means[3] = { 0.0, 0.0, 0.0 };
		long Walls = 0;
		for (size_t K = 0; K + 2 < Ship.Mesh.Index.size(); K += 3)
		{
			const uint32_t I[3] = { Ship.Mesh.Index[K], Ship.Mesh.Index[K + 1], Ship.Mesh.Index[K + 2] };
			auto P = [&Ship](uint32_t At) { return float3(-Ship.Mesh.At[At * 3], -Ship.Mesh.At[At * 3 + 1], Ship.Mesh.At[At * 3 + 2]); };
			const float3 A = P(I[0]), B = P(I[1]), C = P(I[2]), U = B - A, V = C - A;
			float3 N(U.y * V.z - U.z * V.y, U.z * V.x - U.x * V.z, U.x * V.y - U.y * V.x);
			const float Twice = Long(N);
			if (Twice < 1e-6f) continue;
			N = N * (1.0f / Twice);
			const Kind What = Ship.KindAt(I[0]);
			// (a few places on each of her triangles, by its size, and each asked as near, middling and far)
			const int Places = std::clamp(static_cast<int>(Twice * 0.4f), 1, 40);
			for (int S = 0; S < Places; ++S)
			{
				float X = std::fmod(0.5f + 0.7548777f * static_cast<float>(S + 1), 1.0f), Y = std::fmod(0.5f + 0.5698403f * static_cast<float>(S + 1), 1.0f);
				if (X + Y > 1.0f) { X = 1.0f - X; Y = 1.0f - Y; }
				const float3 At = A + U * X + V * Y;
				++Asked;
				const Got None = Lay(Hers, 0.0f, Length, At, N, Grey, What, 0.0f, 0.02f), Gone = Lay(Hers, 1.0f, Length, At, N, Grey, What, 0.0f, 1.6f);
				bOff = bOff && Same(None.Colour, Grey) && Long(None.Lean) == 0.0f;
				bFar = bFar && Same(Gone.Colour, Grey) && Long(Gone.Lean) == 0.0f;
				const float Feet[3] = { 0.006f, 0.05f, 0.4f };
				for (int F = 0; F < 3; ++F)
				{
					const Got It = Lay(Hers, 1.0f, Length, At, N, Grey, What, 0.0f, Feet[F]);
					const double Share = It.Colour.y / Grey.y, Lean = Long(It.Lean);
					bWhole = bWhole && std::isfinite(Share) && std::isfinite(Lean) && std::isfinite(It.Finish.x) && It.Finish.x > 0.2f && It.Finish.x < 0.8f && It.Finish.y > 0.3f && It.Finish.y <= 0.8f;
					if (What == Kind::Planks || What == Kind::Flight) bWood = bWood && Same(It.Colour, Grey) && Lean == 0.0;
					Darkest = std::min(Darkest, Share - 1.0);
					Brightest = std::max(Brightest, Share - 1.0);
					Steepest = std::max(Steepest, Lean);
					if (What == Kind::Hull && std::fabs(N.z) < 0.5f) Means[F] += Share;
				}
				Walls += What == Kind::Hull && std::fabs(N.z) < 0.5f ? 1 : 0;
			}
		}
		Check(bOff, "with none asked for she keeps her paint to the last bit", Name);
		Check(bFar, "nor does anything lie on her from far off", Name);
		Check(bWood, "wood is left alone", Name);
		Check(bWhole, "nothing goes out of bounds", Name);
		if (Walls > 200)
		{
			// (her side must not turn darker or paler as the camera comes and goes)
			const double Close = Means[0] / static_cast<double>(Walls), Mid = Means[1] / static_cast<double>(Walls), Off = Means[2] / static_cast<double>(Walls);
			const double Most = std::max({ std::fabs(Close - Mid), std::fabs(Mid - Off), std::fabs(1.0 - Close), std::fabs(1.0 - Off) });
			if (Most > Drift) { Drift = Most; Which = Name; }
			Check(Most < 0.045, "her side is as pale near as far", Name + " " + Num(Close) + " " + Num(Mid) + " " + Num(Off));
		}
	}
	std::printf("  %d ships, %ld places; paint from %.0f%% to +%.0f%%, leaning up to %.2f; a side's mean moves %.1f%% at most (%s)\n", Ships, Asked, 100.0 * Darkest, 100.0 * Brightest, Steepest, 100.0 * Drift, Which.c_str());
	Check(Ships >= 44 && Asked > 200000, "they were all asked", Num(Ships) + " " + Num(static_cast<double>(Asked)));
	Check(Darkest > -0.85 && Brightest < 0.08 && Steepest < 1.6, "a seam is a seam, not a black stripe, and nothing glows");

	std::printf("Her portholes\n");
	{
		ShipOpenings::Table Openings;
		std::string Wrong;
		Check(Openings.Read(ShipFile::Text(Said[3]), Wrong), "the openings read", Wrong);
		long All = 0, Cut = 0;
		std::string Worst;
		double Most = 0.0;
		for (const std::string& Name : Models)
		{
			const std::vector<ShipOpenings::Opening>* Hers = Openings.Of(Name);
			ShipFile Ship;
			if (!Hers || !Ship.Read(Fine, Name, ShipFineCore::Form::Far)) continue;
			const ShipPlateCore::Laid& Laid = ShipPlateCore::Of(Name);
			const double Half = 0.5 * (Ship.Mesh.Most[0] - Ship.Mesh.Least[0]);
			long Here = 0, Bad = 0;
			for (const ShipOpenings::Opening& Each : *Hers)
			{
				if (Each.What != ShipOpenings::Kind::Window || std::fabs(Each.WayZ) > 0.6) continue;
				// (the wall she is in, by the nearest point of either paint: her hull's strakes, or her upper works')
				double Near = 9.0;
				bool bHull = false;
				for (uint32_t K = 0; K < Ship.Mesh.Points; ++K)
				{
					const Kind Is = Ship.KindAt(K);
					if ((Is != Kind::Hull && Is != Kind::Upper) || std::fabs(Ship.Mesh.At[K * 3 + 1] - Each.Y) > 0.6) continue;
					const double D = std::hypot(Ship.Mesh.At[K * 3] - Each.X, Ship.Mesh.At[K * 3 + 2] - Each.Z);
					if (D < Near) { Near = D; bHull = Is == Kind::Hull; }
				}
				if (Near > 8.9 || !bHull) continue;
				const double T = std::clamp(-Each.X / Half, 0.0, 1.0), Fan = 1.0 + Laid.Bow * T * T, S = Each.Z / (Laid.HullHigh * Fan) + Laid.HullLift;
				++Here;
				Bad += std::fabs(S - std::floor(S + 0.5)) * Laid.HullHigh * Fan < 0.5 * Each.High ? 1 : 0;
			}
			All += Here;
			Cut += Bad;
			if (Here >= 8 && static_cast<double>(Bad) / static_cast<double>(Here) > Most) { Most = static_cast<double>(Bad) / static_cast<double>(Here); Worst = Name; }
		}
		std::printf("  %ld in the ships' hulls, a lap through %ld of them; the worst ship %s, %.0f in 100\n", All, Cut, Worst.c_str(), 100.0 * Most);
		Check(All > 500 && Cut * 25 < All && Most < 0.35, "no lap runs through a row of them", Num(static_cast<double>(Cut)) + " of " + Num(static_cast<double>(All)));
	}

	std::printf("The game's own lines\n");
	{
		auto Text = [&Source](const char* File) { return ShipFile::Text(Source + File); };
		const std::string Sea = Text("/Battle/SeaBattle.cpp"), Air = Text("/Battle/AirBattle.cpp"), Stage = Text("/Battle/AirStage.cpp"), Head = Text("/Battle/AirStage.h"), Switches = Text("/Battle/SeaLookSwitches.h"), List = Text("/Release2Ship.cpp");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		Check(Has(Sea, "bShipPlates = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaShipPlates=\", bFineShips, &bRefused);") && Has(Switches, "{ \"TheaterSeaShipPlates=\", \"0\", \"with FineShips\","), "the sea battle takes its switch only with the finer ships, off by itself");
		Check(Has(Sea, "bShipGrit, bShipScars, bShipPlates);") && Has(Air, "TEXT(\"TheaterSeaShipPlates=\"), Plates, false) && Plates == TEXT(\"1\");") && Has(Air, "false, true, bPlates);"), "both battles hand it to their stage");
		Check(Has(Head, "bool bPlated = false);") && Has(Head, "return bPlatedSteel && !bWornSteel && WornInk != nullptr;"), "never on a worn ship, whose own ink lays plates");
		const size_t Ink = Stage.find("UMaterialInterface* AAirStage::FineInk("), Asks = Stage.find("if (PlatedSteel())", Ink), Sets = Stage.find("TEXT(\"Plates\")", Ink), Ends = Stage.find("return Hers;", Ink);
		Check(Ink != std::string::npos && Ink < Asks && Asks < Sets && Sets < Ends && Has(Stage, "FineInk(Ship.Given.Id, Name, Head->Long);"), "off, the ink is told nothing of it");
		const size_t Row = List.find("TEXT(\"shipplates\"), EKind::Launch,");
		Check(Row != std::string::npos && List.find("TEXT(\"-TheaterSeaShipPlates=1\"),", Row) < List.find('\n', Row), "its row is on the release 2 list");
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
