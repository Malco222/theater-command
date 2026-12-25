// The unit cards' machines in the battles' worn paint (Battle/UnitCard, release 2, the row "cardpaint"), checked for every one the
// build has the files of: the land vehicles with a worn skin, each in her own army's coat and in a small country's (its emblem
// and paint, Battle/NationKit); the five vehicles with no battle model, in the same ink; and every aircraft with a painted hull,
// with one of her own marks laid on her skin and her airscrews found. Asked of each: every surface whole (a facing, a colour and
// its places on the sheet for every point, no corner past the points, nothing that is no number), its triangles facing out, few
// enough points for a card, the mark on her skin and as large as it was painted, blades wherever she has engines with screws,
// and the few points that a picture is framed on reaching as far as all of them do. Then what she stands before on her card
// (Battle/CardGround: a field, a sky, a sea), through every camera of the studio: nothing seen past it, light enough round her
// outline to tell a dark machine by, and no ship or aircraft cut off at the picture's edge. The warships are the sea battles'
// (Battle/CardShip), each file that one of ten navies sails, a carrier with her aircraft on her deck; and the ones that the game
// builds in code (built_ships), which stand on a card until a file is read.
// Usage: unit_card_test <Content folder> [name ...]

#include "Battle/AirHullKinds.h"
#include "Battle/CardShip.h"
#include "Battle/LandKit.h"
#include "Battle/NationKit.h"
#include "Battle/UnitCard.h"
#include "built_ships/built_ships.h"
#include "card_ground_check.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using UnitCard::Paint;
using UnitCard::Picture;
using UnitCard::Surface;
using V3 = AirHullPack::V3;
using Value = LandKit::Json::Value;

namespace
{
	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::ostringstream All;
		All << In.rdbuf();
		Out = All.str();
		return static_cast<bool>(In) && !Out.empty();
	}

	std::mutex Saying;
	std::atomic<int> Faults{ 0 };

	struct Line
	{
		std::string Name, Said, Why;
		void Fault(const std::string& What)
		{
			if (Why.empty()) Why = What;
		}
		void Tell()
		{
			const std::lock_guard<std::mutex> Lock(Saying);
			std::printf("  %-24s %s%s%s\n", Name.c_str(), Said.c_str(), Why.empty() ? "  ok" : "  FAIL: ", Why.c_str());
			if (!Why.empty()) ++Faults;
		}
	};

	V3 At(const std::vector<float>& From, size_t K) { return { From[K * 3], From[K * 3 + 1], From[K * 3 + 2] }; }

	double AreaOf(const Surface& S)
	{
		double Sum = 0.0;
		for (size_t T = 0; T + 2 < S.Corners.size(); T += 3)
		{
			const V3 A = At(S.At, S.Corners[T]);
			Sum += 0.5 * (At(S.At, S.Corners[T + 1]) - A).Cross(At(S.At, S.Corners[T + 2]) - A).Size();
		}
		return Sum;
	}

	void CheckWhole(const Picture& P, Line& L, bool bAircraft)
	{
		static const char* const Names[] = { "armour", "sheet A", "sheet B", "glass", "marks A", "marks B", "plain" };
		double Low[3] = { 1e9, 1e9, 1e9 }, High[3] = { -1e9, -1e9, -1e9 };
		std::vector<float> All;
		for (const Surface& S : P.Of)
		{
			const std::string Of = Names[static_cast<int>(S.Of)];
			const size_t Points = S.Points();
			const bool bSheet = S.Of == Paint::SheetA || S.Of == Paint::SheetB || S.Of == Paint::MarksA || S.Of == Paint::MarksB;
			if (Points == 0 || S.Corners.empty() || S.Corners.size() % 3 != 0) L.Fault(Of + ": empty");
			if (S.Out.size() != Points * 3 || S.Colour.size() != Points * 4) L.Fault(Of + ": facings or colours missing");
			if (bSheet && (S.Uv[0].size() != Points * 2 || S.Along.size() != Points * 3 || S.Mirrored.size() != Points)) L.Fault(Of + ": no place on the sheet");
			for (const std::vector<float>& Uv : S.Uv)
			{
				if (S.Of == Paint::Armour && Uv.size() != Points * 2) L.Fault(Of + ": one of its four pairs is missing");
			}
			if (std::any_of(S.Corners.begin(), S.Corners.end(), [Points](uint32_t C) { return C >= Points; })) L.Fault(Of + ": a corner past the points");
			if (!L.Why.empty()) return;
			for (const std::vector<float>* Each : { &S.At, &S.Out, &S.Along, &S.Uv[0], &S.Uv[1], &S.Uv[2], &S.Uv[3] })
			{
				if (!std::all_of(Each->begin(), Each->end(), [](float V) { return std::isfinite(V) && std::fabs(V) < 1000.0f; })) L.Fault(Of + ": something that is no number");
			}
			double Out = 0.0, Area = 0.0;
			for (size_t T = 0; T < S.Corners.size(); T += 3)
			{
				const uint32_t* C = &S.Corners[T];
				const V3 Face = (At(S.At, C[1]) - At(S.At, C[0])).Cross(At(S.At, C[2]) - At(S.At, C[0]));
				const V3 Way = At(S.Out, C[0]) + At(S.Out, C[1]) + At(S.Out, C[2]);
				Area += Face.Size();
				Out += Face.Dot(Way) > 0.0 ? Face.Size() : 0.0;
			}
			if (Out < 0.97 * Area) L.Fault(Of + ": only " + std::to_string(Out / Area) + " of its skin faces out");
			for (size_t K = 0; K < Points; ++K)
			{
				const V3 A = At(S.At, K);
				const double V[3] = { A.X, A.Y, A.Z };
				for (int X = 0; X < 3; ++X)
				{
					Low[X] = std::min(Low[X], V[X]);
					High[X] = std::max(High[X], V[X]);
				}
			}
			All.insert(All.end(), S.At.begin(), S.At.end());
		}
		// (what a picture is framed on: from any side, within a hundredth of her length of her real outline)
		const UnitCard::Frame Framed = UnitCard::FrameOf(P, bAircraft);
		const std::vector<float> Few = UnitCard::Farthest(All);
		const double Size = std::max({ High[0] - Low[0], High[1] - Low[1], High[2] - Low[2] });
		double Short = 0.0;
		for (int W = 0; W < 97; ++W)
		{
			const double Up = -1.0 + 2.0 * (W + 0.5) / 97.0, Flat = std::sqrt(1.0 - Up * Up), Turn = W * 1.7;
			const V3 Way{ Flat * std::cos(Turn), Flat * std::sin(Turn), Up };
			double Far[2] = { -1e9, -1e9 };
			for (size_t K = 0; K < All.size() / 3; ++K) Far[0] = std::max(Far[0], At(All, K).Dot(Way));
			for (size_t K = 0; K < Few.size() / 3; ++K) Far[1] = std::max(Far[1], At(Few, K).Dot(Way));
			Short = std::max(Short, Far[0] - Far[1]);
		}
		if (Few.empty() || Few.size() > 400 * 3 || Short > 0.01 * Size) L.Fault("framed " + std::to_string(Short * 100.0) + " cm short");
		// (and she stands in the middle of it: her box as she is, a vehicle's without what stands thin over her)
		for (int X = 0; X < 3; ++X)
		{
			const double Half = 0.5 * (High[X] - Low[X]), Off = 0.5 * (High[X] + Low[X]) - Framed.Middle[X];
			if (Off < -1e-6 || Off > (X == 2 && !bAircraft ? 0.6 * Half : 1e-6) || Framed.Half[X] > Half + Off + 1e-6 || Framed.Half[X] < 0.2 * Half) L.Fault("not in the middle of her picture");
		}
		if (Framed.Outermost.size() != Few.size() || Framed.Radius > Size || Framed.Radius < 0.4 * Size) L.Fault("framed at another size");
		char Said[160];
		std::snprintf(Said, sizeof(Said), "%zu surfaces %6zu points %6zu triangles  %5.1f x %4.1f x %4.1f m", P.Of.size(), P.Points(), P.Triangles(), High[0] - Low[0], High[1] - Low[1], High[2] - Low[2]);
		L.Said = Said + L.Said;
	}

	/** Her card's field or sky behind her, through every camera (UNIT_CARD_PICTURES: a folder for the pictures). */
	void CheckGround(const Picture& P, Line& L, bool bAircraft)
	{
		const UnitCard::Frame Framed = UnitCard::FrameOf(P, bAircraft);
		CardGroundCheck::Shape S;
		S.Name = L.Name;
		S.Of = bAircraft ? CardGround::Place::Sky : CardGround::Place::Field;
		S.Radius = Framed.Radius * 100.0;
		S.Ground = Framed.Middle[2] * -100.0; // (a vehicle's file has her on the ground at 0)
		for (int X = 0; X < 3; ++X) S.Half[X] = Framed.Half[X] * 100.0;
		const double Way[3] = { -100.0, -100.0, 100.0 };
		for (size_t K = 0; K < Framed.Outermost.size(); ++K) S.Outermost.push_back(static_cast<float>(Framed.Outermost[K] * Way[K % 3]));
		double Low = 1e9;
		for (const Surface& Each : P.Of)
		{
			const uint32_t First = static_cast<uint32_t>(S.At.size() / 3);
			for (size_t K = 0; K < Each.At.size(); ++K) S.At.push_back(static_cast<float>((Each.At[K] - Framed.Middle[K % 3]) * Way[K % 3]));
			for (size_t K = 2; K < Each.At.size(); K += 3) Low = std::min(Low, static_cast<double>(Each.At[K]));
			S.Colour.insert(S.Colour.end(), Each.Colour.begin(), Each.Colour.end());
			for (const uint32_t C : Each.Corners) S.Corners.push_back(First + C);
		}
		const char* const Pictures = std::getenv("UNIT_CARD_PICTURES");
		const std::string Wrong = CardGroundCheck::Look(S, Pictures ? Pictures : "", L.Said);
		if (!Wrong.empty()) L.Fault(Wrong);
		// (a gun's spade is dug in)
		if (!bAircraft && (Low < -0.30 || Low > 0.10)) L.Fault("she stands " + std::to_string(Low) + " m off her ground");
	}

	/** An aircraft or a plain vehicle's near shape (or another: Form) out of her own file: the file's colours, no country's. */
	bool FlatFrom(const Value& Root, UnitCard::Flat& Out, std::vector<bool>* Metal, const char* Form = "near")
	{
		const Value Near = Root[Form];
		const Value Points = Near["points"], Facings = Near["facings"], Paints = Near["paints"], Triangles = Near["triangles"], Colours = Root["colours"];
		std::vector<int> Paint, Corner;
		if (!Points.Numbers(Out.At) || !Facings.Numbers(Out.Out) || !Paints.Numbers(Paint) || !Triangles.Numbers(Corner) || Out.Out.size() != Out.At.size() || Paint.size() * 3 != Out.At.size()) return false;
		for (const int Each : Paint)
		{
			const std::string Hex = Each >= 0 ? Colours.At(static_cast<size_t>(Each)).Str() : std::string();
			const unsigned long Rgb = Hex.size() >= 6 ? std::strtoul(Hex.substr(Hex.size() - 6).c_str(), nullptr, 16) : 0x606860ul;
			for (const int Shift : { 16, 8, 0 }) Out.Colour.push_back(static_cast<uint8_t>(Rgb >> Shift));
			Out.Colour.push_back(255);
			if (Metal) Metal->push_back(Each <= 2);
		}
		// (some of the older files wind their triangles inward: the game turns each by its facings, FMiniatureMesh::Face)
		for (size_t T = 0; T + 2 < Corner.size(); T += 3)
		{
			const uint32_t A = static_cast<uint32_t>(Corner[T]), B = static_cast<uint32_t>(Corner[T + 1]), C = static_cast<uint32_t>(Corner[T + 2]);
			const V3 Face = (At(Out.At, B) - At(Out.At, A)).Cross(At(Out.At, C) - At(Out.At, A));
			const bool bOut = Face.Dot(At(Out.Out, A) + At(Out.Out, B) + At(Out.Out, C)) >= 0.0;
			for (const uint32_t Each : { A, bOut ? B : C, bOut ? C : B }) Out.Corners.push_back(Each);
		}
		return true;
	}

	void Vehicle(const std::string& Content, const std::string& Kind, const std::string& Nation)
	{
		Line L;
		std::string Text, Skin, Why;
		if (!ReadFile(Content + "/Models/Battle/" + Kind + ".json", Text) || !ReadFile(Content + "/Models/Battle/Skin/" + Kind + ".skin", Skin)) L.Fault("a file cannot be read");
		LandKit::Dress D;
		D.Nation = Nation;
		if (Nation.empty())
		{
			const size_t From = Text.find("\"nation\":\"");
			D.Nation = From == std::string::npos ? std::string("USA") : Text.substr(From + 10, Text.find('"', From + 10) - From - 10);
			if (D.Nation == "any" || D.Nation.empty()) D.Nation = "USA";
		}
		D.Year = 1942;
		D.bMarks = true;
		if (!NationKit::HasOwnDress(D.Nation))
		{
			D.Own.Paint = 0x5B6148;
			D.Own.bPaint = true;
			const std::vector<std::string> Lent = NationKit::Tanks();
			D.bOwnMachine = std::find(Lent.begin(), Lent.end(), Kind) != Lent.end();
		}
		L.Name = Kind + ":" + D.Nation;
		Picture P;
		const auto Began = std::chrono::steady_clock::now();
		if (L.Why.empty() && !UnitCard::Vehicle(Text, Skin, D, 7u, true, P, Why)) L.Fault(Why);
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		if (L.Why.empty()) CheckWhole(P, L, false);
		if (L.Why.empty()) CheckGround(P, L, false);
		if (L.Why.empty() && (P.Of.size() != 1 || P.Of[0].Of != Paint::Armour || P.Kind.empty())) L.Fault("not one surface of the vehicles' ink");
		if (L.Why.empty() && P.Points() > 140000) L.Fault("too many points for a card");
		L.Said += "  " + std::to_string(static_cast<int>(Ms)) + " ms";
		L.Tell();
	}

	/** Every country's heavy tank (NationKit::HeavyTankOf) is another picture than its tanks' card shows beside it, with a file of
	 * its own, in any year its designers can have reached; or none, where no heavier one of its make is modelled yet. */
	void HeavyTanks(const std::string& Content)
	{
		// (FMiniatureMesh::MainTankOf's own lines, for those it does not leave to the tables)
		const auto Line = [](const std::string& Of, int Reached) -> std::string
		{
			if (Of == "GER") return Reached >= 1944 ? "Panther" : "PanzerIV";
			if (Of == "SOV") return Reached >= 1944 ? "T34-85" : Reached >= 1941 ? "T34" : NationKit::LightTankOf(Of, Reached);
			if (Of == "USA") return Reached >= 1942 ? "Sherman" : NationKit::LightTankOf(Of, Reached);
			if (Of == "FRA" || Of == "VIC" || Of == "FFR") return "CharB1";
			if (Of == "ITA") return "M13";
			if (Of == "JAP") return "Type97";
			if (Of == "POL") return "7TP";
			if (Of == "AUS") return "Matilda";
			if (Of == "UK" || Of == "CAN" || Of == "NZL" || Of == "SAF" || Of == "IND") return Reached >= 1943 ? "Sherman" : "Matilda";
			return Reached >= 1942 ? NationKit::MediumTankOf(Of, Reached) : NationKit::LightTankOf(Of, Reached);
		};
		std::string Without, Same;
		int Many = 0;
		for (const char* Of : { "GER", "SOV", "USA", "UK", "CAN", "AUS", "NZL", "SAF", "IND", "FRA", "VIC", "FFR", "ITA", "JAP", "POL", "HUN", "SVK", "CZE", "BUL", "AUT", "SWE", "SUI", "IRN", "PER", "LIT", "LAT", "EST",
			"IRL", "ROM", "YUG", "TUR", "BEL", "LUX", "NED", "DEN", "NOR", "FIN", "ESP", "POR", "GRE", "THA", "MAN", "MGL", "CHN", "BRA", "MEX", "ARG", "CHL", "COL", "VEN", "BOL", "PAR", "CUB", "NEP", "AFG", "IRQ", "SAU" })
		{
			for (int Reached = 1939; Reached <= 1945; ++Reached)
			{
				const std::string Heavy = NationKit::HeavyTankOf(Of, Reached);
				++Many;
				if (Heavy.empty())
				{
					Without += std::string(" ") + Of + " " + std::to_string(Reached);
					continue;
				}
				if (Heavy == Line(Of, Reached)) Same += std::string(" ") + Of + " " + std::to_string(Reached);
				if (!std::filesystem::exists(Content + "/Models/" + Heavy + ".json")) Same += " (no file of " + Heavy + ")";
			}
		}
		std::printf("  heavy tanks: %d looked at; none of its own yet:%s\n", Many, Without.c_str());
		if (!Same.empty()) { std::printf("  FAIL: the heavy tank is the line tank again:%s\n", Same.c_str()); ++Faults; }
	}

	void Plain(const std::string& Content, const std::string& Kind)
	{
		Line L;
		L.Name = Kind;
		std::string Text, Why;
		LandKit::Json Doc;
		UnitCard::Flat Shape;
		std::vector<bool> Metal;
		Picture P;
		if (!ReadFile(Content + "/Models/" + Kind + ".json", Text) || !Doc.Parse(Text, Why) || !FlatFrom(Doc.Root(), Shape, &Metal)) L.Fault("her file cannot be read " + Why);
		if (L.Why.empty() && !UnitCard::Plain(std::move(Shape.At), std::move(Shape.Out), std::move(Shape.Colour), Metal, std::move(Shape.Corners), P, Why)) L.Fault(Why);
		if (L.Why.empty()) CheckWhole(P, L, false);
		if (L.Why.empty()) CheckGround(P, L, false);
		L.Tell();
	}

	/** A ship in the studio's axes, centimetres: laid on the stage as StageModel lays her, and her sea looked at. */
	void AtSea(Line& L, std::vector<float> Points, std::vector<uint8_t> Colour, std::vector<uint32_t> Corners)
	{
		CardGroundCheck::Shape S;
		S.Name = L.Name;
		S.Of = CardGround::Place::Sea;
		double Slant = 0.0, Middle[3] = { 0.0, 0.0, 0.0 };
		for (size_t X = 0; X < 3; ++X)
		{
			std::vector<float> Along;
			for (size_t K = X; K < Points.size(); K += 3) Along.push_back(Points[K]);
			std::sort(Along.begin(), Along.end());
			Middle[X] = 0.5 * (static_cast<double>(Along.front()) + Along.back());
			Slant += std::pow(Along.back() - Middle[X], 2.0);
			// (StagedExtent: without the outermost hundredth of her points each way)
			const size_t Skip = Along.size() / 100;
			S.Half[X] = std::max(std::fabs(Along[Skip] - Middle[X]), std::fabs(Along[Along.size() - 1 - Skip] - Middle[X]));
		}
		S.Radius = std::sqrt(Slant);
		S.Ground = -Middle[2];
		for (size_t K = 0; K < Points.size(); ++K) S.At.push_back(static_cast<float>(Points[K] - Middle[K % 3]));
		S.Colour = std::move(Colour);
		S.Corners = std::move(Corners);
		S.Outermost = S.At;
		const char* const Pictures = std::getenv("UNIT_CARD_PICTURES");
		const std::string Wrong = CardGroundCheck::Look(S, Pictures ? Pictures : "", L.Said);
		if (!Wrong.empty()) L.Fault(Wrong);
	}

	/** A ship of the sea battles as Campaign/CampaignCardShips.cpp builds her: Plane, if any, is ranged on her deck. */
	void Ship(const std::string& Content, const std::string& File, const std::string& Plane)
	{
		Line L;
		L.Name = File + (Plane.empty() ? "" : "+" + Plane);
		std::string Text, Why;
		LandKit::Json Doc;
		UnitCard::Flat Shape;
		if (!ReadFile(Content + "/Models/Ships/" + File + ".json", Text) || !Doc.Parse(Text, Why) || !FlatFrom(Doc.Root(), Shape, nullptr)) L.Fault("her file cannot be read " + Why);
		std::vector<float> Points;
		for (size_t K = 0; K < Shape.At.size(); ++K) Points.push_back(Shape.At[K] * (K % 3 == 2 ? 100.0f : -100.0f));
		if (L.Why.empty() && !Plane.empty())
		{
			LandKit::Json PlaneDoc;
			UnitCard::Flat Machine;
			if (!ReadFile(Content + "/Models/" + Plane + ".json", Text) || !PlaneDoc.Parse(Text, Why) || !FlatFrom(PlaneDoc.Root(), Machine, nullptr, "far")) L.Fault("the plane on her deck cannot be read " + Why);
			const std::vector<CardShip::Spot> Spots = CardShip::Park(Points, Shape.Corners, 100.0);
			L.Said += "  " + std::to_string(Spots.size()) + " aircraft on her deck";
			if (Spots.size() != 10) L.Fault("not ten aircraft on her deck");
			double Low = 0.0;
			for (size_t K = 2; K < Machine.At.size(); K += 3) Low = std::min(Low, static_cast<double>(Machine.At[K]));
			if (Low + CardShip::Stands < 0.05 || Low + CardShip::Stands > 0.8) L.Fault("her aircraft stand in the deck or hang over it");
			for (const CardShip::Spot& Spot : Spots)
			{
				const uint32_t First = static_cast<uint32_t>(Points.size() / 3);
				const double Where[3] = { Spot.X, Spot.Y, Spot.Deck + CardShip::Stands * 100.0 };
				for (size_t K = 0; K < Machine.At.size(); ++K) Points.push_back(static_cast<float>(Where[K % 3] + static_cast<double>(Machine.At[K]) * (K % 3 == 2 ? 100.0 : -100.0)));
				Shape.Colour.insert(Shape.Colour.end(), Machine.Colour.begin(), Machine.Colour.end());
				for (const uint32_t Corner : Machine.Corners) Shape.Corners.push_back(First + Corner);
			}
		}
		if (L.Why.empty()) AtSea(L, std::move(Points), std::move(Shape.Colour), std::move(Shape.Corners));
		L.Tell();
	}

	/** A warship as the game builds her in code, which stands on her card until her file is read (her aircraft the plain fighter, whole: a third of a battleship's points and
	 * nearly all of a carrier's). */
	void Built(const std::string& Content, const std::string& Kind, const std::string& Nation)
	{
		Line L;
		L.Name = Kind + ":" + Nation;
		BuiltShips::Shape Ship;
		{
			static std::mutex Yard;
			static BuiltShips::Shape Plane;
			const std::lock_guard<std::mutex> Lock(Yard);
			if (Plane.At.empty())
			{
				std::string Text, Why;
				LandKit::Json Doc;
				UnitCard::Flat Shape;
				if (!ReadFile(Content + "/Models/Fighter.json", Text) || !Doc.Parse(Text, Why) || !FlatFrom(Doc.Root(), Shape, nullptr)) L.Fault("the plane on her deck cannot be read " + Why);
				Plane.At.assign(Shape.At.begin(), Shape.At.end());
				Plane.Out.assign(Shape.Out.begin(), Shape.Out.end());
				Plane.Colour = Shape.Colour;
				Plane.Corners = Shape.Corners;
			}
			if (L.Why.empty() && !BuiltShips::Make(Kind, Nation, Plane, Ship)) L.Fault("she is not built");
		}
		if (L.Why.empty())
		{
			std::vector<float> Points;
			for (const double V : Ship.At) Points.push_back(static_cast<float>(V * 100.0));
			AtSea(L, std::move(Points), std::move(Ship.Colour), std::move(Ship.Corners));
		}
		L.Tell();
	}

	void Aircraft(const std::string& Content, const std::string& Kind)
	{
		Line L;
		L.Name = Kind;
		std::string Text, Bytes, Why;
		LandKit::Json Doc;
		UnitCard::Flat Shape;
		const std::string File = Kind == "B17New" ? "Hull/B17New" : Kind;
		if (!ReadFile(Content + "/Models/" + File + ".json", Text) || !Doc.Parse(Text, Why) || !FlatFrom(Doc.Root(), Shape, nullptr)) L.Fault("her file cannot be read " + Why);
		if (!ReadFile(Content + "/Models/Hull/" + Kind + ".hull", Bytes)) L.Fault("her pack cannot be read");
		// (one of her own marks, as her country would paint it: a disc on the wing, or wherever her file has its first)
		double Radius = 0.0;
		if (L.Why.empty())
		{
			const Value Marks = Doc.Root()["marks"];
			size_t Which = Marks.Count();
			for (size_t K = Marks.Count(); K-- > 0;)
			{
				// (not one painted to the shape of a fin or a rudder, which is no disc)
				if (!Marks.At(K)["quad"].IsNull()) continue;
				if (Which >= Marks.Count() || (Marks.At(K)["place"].Is("wing") && Marks.At(K)["facing"].At(2).Num() > 0.5)) Which = K;
			}
			if (Which < Marks.Count())
			{
				const Value M = Marks.At(Which);
				Radius = M["radius"].Num();
				const V3 Middle{ M["at"].At(0).Num(), M["at"].At(1).Num(), M["at"].At(2).Num() }, Up = V3{ M["facing"].At(0).Num(), M["facing"].At(1).Num(), M["facing"].At(2).Num() }.Unit({});
				const V3 Side = Up.Cross(std::fabs(Up.X) < 0.9 ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 0.0, 1.0 }).Unit({}), Other = Up.Cross(Side);
				const uint32_t First = static_cast<uint32_t>(Shape.At.size() / 3);
				const auto Add = [&](const V3& P)
				{
					for (const double V : { P.X, P.Y, P.Z }) Shape.At.push_back(static_cast<float>(V));
					for (const double V : { Up.X, Up.Y, Up.Z }) Shape.Out.push_back(static_cast<float>(V));
					for (const int V : { 200, 30, 30, 255 }) Shape.Colour.push_back(static_cast<uint8_t>(V));
				};
				Add(Middle);
				for (int K = 0; K < 32; ++K) Add(Middle + (Side * std::cos(K * 0.19634954) + Other * std::sin(K * 0.19634954)) * Radius);
				for (uint32_t K = 0; K < 32; ++K)
				{
					for (const uint32_t C : { First, First + 1 + K, First + 1 + (K + 1) % 32 }) Shape.Corners.push_back(C);
				}
			}
		}
		AirHullPack::Hull Hull;
		std::vector<AirHullPack::Painted> Marks;
		Surface Blades;
		Picture P;
		if (L.Why.empty() && !AirHullPack::Read(reinterpret_cast<const uint8_t*>(Bytes.data()), Bytes.size(), Hull, Why)) L.Fault(Why);
		if (L.Why.empty() && !UnitCard::TakeFlat(Text, Shape, Hull.NearPoints, Marks, Blades, Why)) L.Fault(Why);
		const AirHullPack::Group* Body = Hull.Find("body");
		if (L.Why.empty() && !Body) L.Fault("no part named body");
		const size_t BladeCorners = Blades.Corners.size();
		if (L.Why.empty())
		{
			const auto Began = std::chrono::steady_clock::now();
			AirHullPack::Skin Skin;
			Skin.Make(Hull);
			if (!UnitCard::Aircraft(Hull, Skin, Marks, std::move(Blades), 45000, AirHullKinds::HalfOf(Body->Low, Body->High), P, Why)) L.Fault(Why);
			L.Said = "  " + std::to_string(static_cast<int>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count())) + " ms";
		}
		if (L.Why.empty()) CheckWhole(P, L, true);
		if (L.Why.empty()) CheckGround(P, L, true);
		if (L.Why.empty())
		{
			double Laid = 0.0;
			bool bGlass = false;
			for (const Surface& S : P.Of)
			{
				bGlass = bGlass || S.Of == Paint::Glass;
				Laid += S.Of == Paint::MarksA || S.Of == Paint::MarksB ? AreaOf(S) : 0.0;
			}
			const double Share = Radius > 0.0 ? Laid / (3.1214452 * Radius * Radius) : 0.0; // (a disc of 32 sides)
			char Said[96];
			std::snprintf(Said, sizeof(Said), "  mark %3.0f%% laid  %4zu blade triangles%s", Share * 100.0, BladeCorners / 3, bGlass ? "" : "  no glass");
			L.Said += Said;
			// (a mark over a wing's edge or a hatch loses a little of itself; on a curved side it covers a little more)
			if (Share < 0.85 || Share > 1.25) L.Fault("her mark is not on her as it was painted");
			if (Doc.Root()["engines"].Num() > 0.0 && Doc.Root()["jets"].Num() < 1.0 && BladeCorners == 0) L.Fault("no airscrew");
			if (!bGlass) L.Fault("no glass");
			if (P.Points() > 100000) L.Fault("too many points for a card");
		}
		L.Tell();
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::printf("usage: unit_card_test <Content folder> [name ...]\n");
		return 2;
	}
	const std::string Content = argv[1];
	const std::vector<std::string> Only(argv + 2, argv + argc);
	const auto Wanted = [&Only](const std::string& Name) { return Only.empty() || std::find(Only.begin(), Only.end(), Name) != Only.end(); };
	HeavyTanks(Content);
	const auto Named = [](const std::string& Folder, const std::string& Ending)
	{
		std::vector<std::string> Out;
		for (const auto& Each : std::filesystem::directory_iterator(Folder))
		{
			if (Each.path().extension() == Ending) Out.push_back(Each.path().stem().string());
		}
		std::sort(Out.begin(), Out.end());
		return Out;
	};
	struct Job
	{
		int Sort;
		std::string Name, Nation;
	};
	std::vector<Job> Jobs;
	for (const std::string& Kind : Named(Content + "/Models/Battle/Skin", ".skin"))
	{
		if (!Wanted(Kind)) continue;
		Jobs.push_back({ 0, Kind, "" });
		Jobs.push_back({ 0, Kind, "GRE" });
	}
	// ("Tiger:HUN": a vehicle in one country's service, where that is asked for by name)
	for (const std::string& Each : Only)
	{
		const size_t Colon = Each.find(':');
		if (Colon != std::string::npos) Jobs.push_back({ 0, Each.substr(0, Colon), Each.substr(Colon + 1) });
	}
	for (const char* Kind : { "25pdr", "KV1", "KV1Cast", "T34-85", "MediumTank" })
	{
		if (Wanted(Kind)) Jobs.push_back({ 1, Kind, "" });
		if (!UnitCard::PlainInInk(Kind)) ++Faults;
	}
	for (const std::string& Kind : Named(Content + "/Models/Hull", ".hull"))
	{
		if (Wanted(Kind)) Jobs.push_back({ 2, Kind, "" });
	}
	const auto Afloat = [&](const std::string& File, const std::string& Plane)
	{
		const bool bHad = std::any_of(Jobs.begin(), Jobs.end(), [&](const Job& Each) { return Each.Sort == 3 && Each.Name == File && Each.Nation == Plane; });
		if (!bHad && Wanted(File)) Jobs.push_back({ 3, File, Plane });
	};
	const auto Sails = [&](const std::string& File) { return std::filesystem::exists(Content + "/Models/Ships/" + File + ".json"); };
	if (!Sails("Battleship")) std::printf("  (the sea battles' ships are not in this checkout: they are not looked at)\n");
	else
	{
		Afloat("Troopship", "");
		for (const std::string& Kind : BuiltShips::Names())
		{
			if (!CardShip::OnCards(Kind)) { std::printf("  %s has no card of the sea battles' own\n", Kind.c_str()); ++Faults; }
			for (const char* Nation : { "UK", "USA", "GER", "JAP", "ITA", "FRA", "SOV", "HUN", "CAN", "VIC" })
			{
				const std::vector<std::string> Files = CardShip::FilesOf(Kind, Nation);
				const auto Hers = std::find_if(Files.begin(), Files.end(), Sails);
				if (Hers == Files.end()) { std::printf("  %s:%s has no file\n", Kind.c_str(), Nation); ++Faults; continue; }
				for (const int Year : { 1939, 1944 }) Afloat(*Hers, Kind == "Carrier" ? CardShip::DeckPlane(Nation, Year) : std::string());
			}
		}
	}
	for (const std::string& Kind : BuiltShips::Names())
	{
		// (each navy with layouts of her own, and one with the plain ones)
		for (const char* Nation : { "UK", "USA", "GER", "JAP", "ITA", "FRA", "HUN" })
		{
			if (Wanted(Kind)) Jobs.push_back({ 4, Kind, Nation });
		}
	}
	std::printf("THE CARDS' MACHINES IN THE BATTLES' PAINT: %zu to put together\n", Jobs.size());
	std::atomic<size_t> Next{ 0 };
	const auto Work = [&]()
	{
		for (size_t K = Next++; K < Jobs.size(); K = Next++)
		{
			const Job& J = Jobs[K];
			J.Sort == 0 ? Vehicle(Content, J.Name, J.Nation) : J.Sort == 1 ? Plain(Content, J.Name) : J.Sort == 2 ? Aircraft(Content, J.Name) : J.Sort == 3 ? Ship(Content, J.Name, J.Nation) : Built(Content, J.Name, J.Nation);
		}
	};
	std::vector<std::thread> Hands;
	for (int K = 0; K < 3; ++K) Hands.emplace_back(Work);
	for (std::thread& Each : Hands) Each.join();
	std::printf("%s: %zu machines, %d at fault\n", Faults ? "SOME FAILED" : "all ok", Jobs.size(), Faults.load());
	return Faults ? 1 : 0;
}
