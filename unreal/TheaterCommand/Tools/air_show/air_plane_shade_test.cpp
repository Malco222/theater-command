// The aircraft's paint shaded and worn (the Battle rules card's rows flyPlaneShade and flyPlaneWorn; Brian, 15 December
// 2026: "use blender of whatever you need to help improving the graphics to make it look even more realistic";
// Battle/AirLooks.h, Tools/plane_shade.py). Usage:
//   air_plane_shade_test <Source/TheaterCommand> <Content>
// Checks:
//   P1 AirLooks::ShadeKept, how much of a point's light its shade leaves at the row's strength: all of it open to the
//      sky or at strength 0, the file's own at 1, never under ShadeLeast, the development word held to ShadeStrengthMost.
//   P2 Every aircraft file in Content/Models carries a baked shade for its near shape and its far one, a number a point,
//      0.40 to 1, the last list of each shape (nothing else in the file moved); its airscrews, glass and lamps are left
//      alone; and its coat (the paints upper, upper2 and under, or a plain build's 0, 1 and 2) is mostly open: most of
//      its near points with neither blend nor soot keep 1, so the commonest colour of each is still the paint's own
//      (what the kill bars' ink is read from, AirParts::TakeTally).
//   P3 The earned colours' reader (AirUnitColours::ReadModel) reads the same shade, whole or not at all.
//   P4 The game's side read from its source (it cannot be built here): the two rows on the card with their launch
//      words, shipped ON, read once a battle; the shade laid by the miniatures only behind its flag and kept in the
//      shapes' keys; the worn ink on the aircraft's own meshes only, the far copies in the plain ink; and with the
//      rows off every line of before still there.
#include "Battle/AirLooks.h"
#include "Battle/AirUnitColours.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}

	std::string Fmt(const char* F, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof Buf, F, A, B, C, D);
		return Buf;
	}

	/** Where a shape's own object runs in the file's text ("near":{ ... }): it holds only lists of numbers, so its first
	 * closing brace is its own. False where the file has no such shape. */
	bool ShapeSpan(const std::string& Text, const char* Shape, size_t& From, size_t& To)
	{
		From = Text.find(std::string("\"") + Shape + "\":{");
		To = From == std::string::npos ? From : Text.find('}', From);
		return To != std::string::npos;
	}

	/** The numbers of the list Key inside the span From to To; bLast, whether it is the span's last list. */
	std::vector<double> ListIn(const std::string& Text, size_t From, size_t To, const char* Key, bool* bLast = nullptr)
	{
		std::vector<double> Out;
		const size_t Found = Text.find(std::string("\"") + Key + "\":[", From);
		if (Found == std::string::npos || Found > To) return Out;
		const size_t Open = Text.find('[', Found);
		const size_t Close = Text.find(']', Open);
		if (Close == std::string::npos || Close > To) return Out;
		if (bLast) *bLast = Close + 1 == To;
		const char* P = Text.c_str() + Open + 1;
		const char* End = Text.c_str() + Close;
		while (P < End)
		{
			char* Next = nullptr;
			const double V = std::strtod(P, &Next);
			if (Next == P) { ++P; continue; }
			Out.push_back(V);
			P = Next;
		}
		return Out;
	}

	/** The strings of a top-level list (paint_names), in order. */
	std::vector<std::string> TopStrings(const std::string& Text, const char* Key)
	{
		std::vector<std::string> Out;
		const size_t At = Text.find(std::string("\"") + Key + "\"");
		const size_t Open = At == std::string::npos ? At : Text.find('[', At);
		const size_t Close = Open == std::string::npos ? Open : Text.find(']', Open);
		if (Close == std::string::npos) return Out;
		for (size_t Q = Text.find('"', Open); Q != std::string::npos && Q < Close;)
		{
			const size_t E = Text.find('"', Q + 1);
			if (E == std::string::npos || E > Close) break;
			Out.push_back(Text.substr(Q + 1, E - Q - 1));
			Q = Text.find('"', E + 1);
		}
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: air_plane_shade_test <Source/TheaterCommand> <Content>\n");
		return 2;
	}
	const std::string Source = Argv[1], Content = Argv[2];

	// ---- P1 ----
	std::printf("P1 how much of a point's light its shade leaves\n");
	{
		using AirLooks::ShadeKept;
		Check(ShadeKept(1.0, 1.0) == 1.0 && ShadeKept(1.0, 1.5) == 1.0 && ShadeKept(0.4, 0.0) == 1.0, "open to the sky, or at strength 0: all of it");
		Check(std::fabs(ShadeKept(0.4, 1.0) - 0.4) < 1e-12 && std::fabs(ShadeKept(0.85, 1.0) - 0.85) < 1e-12, "at strength 1: the file's own shade");
		Check(std::fabs(ShadeKept(0.8, 1.5) - 0.7) < 1e-12 && ShadeKept(0.8, 9.0) == ShadeKept(0.8, AirLooks::ShadeStrengthMost) && ShadeKept(0.8, -3.0) == 1.0,
			"the development word's strength deepens it, held to 0 to ShadeStrengthMost");
		Check(ShadeKept(0.0, 1.5) == AirLooks::ShadeLeast && ShadeKept(0.4, 1.5) == AirLooks::ShadeLeast && ShadeKept(0.6, 1.5) > AirLooks::ShadeLeast && ShadeKept(2.0, 1.0) == 1.0, "never under ShadeLeast, never over 1");
		bool bRises = true;
		for (int K = 0; K < 100; ++K) bRises = bRises && ShadeKept(K / 100.0, 1.0) <= ShadeKept((K + 1) / 100.0, 1.0);
		Check(bRises, "a point more open is never darker");
	}

	// ---- P2 and P3 ----
	std::printf("P2 every aircraft file's baked shade; P3 as the earned colours read it\n");
	int Files = 0, Whole = 0, Read = 0;
	{
		std::vector<std::string> Paths;
		for (const auto& Entry : std::filesystem::directory_iterator(Content + "/Models"))
		{
			if (Entry.is_regular_file() && Entry.path().extension() == ".json") Paths.push_back(Entry.path().string());
		}
		std::sort(Paths.begin(), Paths.end());
		double LeastOpen = 1.0;
		std::string LeastOpenIs;
		for (const std::string& Path : Paths)
		{
			std::string Text;
			if (!ReadText(Path, Text) || Text.find("\"kind\":\"aircraft\"") == std::string::npos) continue;
			size_t NearFrom = 0, NearTo = 0;
			if (!ShapeSpan(Text, "near", NearFrom, NearTo)) continue;
			++Files;
			const std::string Name = std::filesystem::path(Path).stem().string();
			const std::vector<std::string> Names = TopStrings(Text, "paint_names");
			bool bOk = true;
			std::string Why;
			for (const char* Shape : { "near", "far" })
			{
				size_t From = 0, To = 0;
				if (!ShapeSpan(Text, Shape, From, To))
				{
					if (std::string(Shape) == "near") { bOk = false; Why += " no near shape;"; }
					continue;
				}
				bool bLast = false;
				const std::vector<double> Shade = ListIn(Text, From, To, "shade", &bLast);
				const std::vector<double> Paints = ListIn(Text, From, To, "paints");
				if (Shade.size() != Paints.size() || Shade.empty()) { bOk = false; Why += std::string(" ") + Shape + Fmt(": %.0f shades for %.0f points;", double(Shade.size()), double(Paints.size())); continue; }
				if (!bLast) { bOk = false; Why += std::string(" ") + Shape + ": shade is not the shape's last list;"; }
				double Least = 1.0, Most = 0.0;
				for (const double V : Shade) { Least = std::min(Least, V); Most = std::max(Most, V); }
				if (Least < 0.40 - 1e-9 || Most > 1.0) { bOk = false; Why += std::string(" ") + Shape + Fmt(": shade %.2f to %.2f;", Least, Most); }
				// (what turns, shines or is looked through takes no shade)
				for (size_t K = 0; K < Paints.size(); ++K)
				{
					const size_t Paint = static_cast<size_t>(Paints[K]);
					const std::string Is = Paint < Names.size() ? Names[Paint] : "";
					if ((Is == "glass" || Is == "glint" || Is == "lens" || Is == "blur" || Is == "blur_tip" || Is == "blade" || Is == "blade_tip" || Is == "hub") && Shade[K] < 1.0)
					{
						bOk = false;
						Why += std::string(" ") + Shape + ": a point of " + Is + " is shaded;";
						break;
					}
				}
				if (std::string(Shape) != "near") continue;
				// (the coat: a named file's upper, upper2 and under; a plain build's paints 0, 1 and 2)
				const std::vector<double> Blend = ListIn(Text, From, To, "blend"), Soot = ListIn(Text, From, To, "soot");
				std::map<int, std::map<int, int>> Seen;
				for (size_t K = 0; K < Paints.size(); ++K)
				{
					const int Paint = static_cast<int>(Paints[K]);
					const std::string Is = static_cast<size_t>(Paint) < Names.size() ? Names[static_cast<size_t>(Paint)] : "";
					const bool bCoat = Names.empty() ? Paint <= 2 : Is == "upper" || Is == "upper2" || Is == "under";
					if (!bCoat || (K < Blend.size() && Blend[K] > 0) || (K < Soot.size() && Soot[K] > 0)) continue;
					++Seen[Paint][static_cast<int>(std::lround(Shade[K] * 100.0))];
				}
				for (const auto& [Paint, Shades] : Seen)
				{
					int All = 0, Open = 0, Commonest = 0, CommonestIs = 100;
					for (const auto& [Value, N] : Shades)
					{
						All += N;
						if (Value >= 100) Open += N;
						if (N > Commonest) { Commonest = N; CommonestIs = Value; }
					}
					if (All < 30) continue;
					const double Share = double(Open) / All;
					if (Share < LeastOpen) { LeastOpen = Share; LeastOpenIs = Name + Fmt(" paint %.0f", Paint); }
					if (CommonestIs < 100 || Share < 0.4) { bOk = false; Why += Fmt(" coat paint %.0f: %.0f%% of its plain points open, its commonest shade %.2f;", Paint, Share * 100.0, CommonestIs / 100.0); }
				}
			}
			if (bOk) ++Whole;
			else Check(false, Name + ": its baked shade", Why);
			// P3
			AirUnitColours::Model M;
			std::string NotRead;
			if (AirUnitColours::ReadModel(Text, Name, M, NotRead))
			{
				size_t From = 0, To = 0;
				ShapeSpan(Text, "near", From, To);
				const std::vector<double> Shade = ListIn(Text, From, To, "shade");
				bool bSame = M.Near.Shade.size() == M.Near.Count() && M.Near.Shade.size() == Shade.size();
				for (size_t K = 0; bSame && K < Shade.size(); K += 97) bSame = M.Near.Shade[K] == Shade[K];
				bSame = bSame && (M.Far.Count() == 0 || M.Far.Shade.size() == M.Far.Count());
				if (bSame) ++Read;
				else Check(false, Name + ": the earned colours read its shade", Fmt("%.0f of %.0f near, %.0f of %.0f far", double(M.Near.Shade.size()), double(M.Near.Count()), double(M.Far.Shade.size()), double(M.Far.Count())));
			}
			else
			{
				Check(false, Name + ": the earned colours read the file", NotRead);
			}
		}
		Check(Files >= 30 && Whole == Files, "every aircraft file's shade whole, 0.40 to 1, the last list of each shape, its airscrews and glass unshaded, its coat mostly open", Fmt("%.0f of %.0f files", Whole, Files));
		Check(LeastOpen >= 0.4, "the coat's plain points open to the sky, the least of any paint", Fmt("%.0f%% (", LeastOpen * 100.0) + LeastOpenIs + ")");
		Check(Read == Files, "P3 the earned colours' reader reads each shade whole", Fmt("%.0f of %.0f files", Read, Files));
		// (a list of the wrong length is no shade at all, never a wrong one)
		{
			const std::string Short = "{\"kind\":\"aircraft\",\"name\":\"T\",\"span\":10,\"paint_names\":[\"upper\"],\"colours\":[\"808080\"],\"near\":{\"points\":[0,0,0,1,0,0,0,1,0],\"facings\":[0,0,1,0,0,1,0,0,1],"
				"\"paints\":[0,0,0],\"triangles\":[0,1,2],\"shade\":[1,0.5]}}";
			AirUnitColours::Model M;
			std::string NotRead;
			const bool bRead = AirUnitColours::ReadModel(Short, "T", M, NotRead);
			Check(bRead && M.Near.Count() == 3 && M.Near.Shade.empty(), "a shade of the wrong length is read as none", NotRead);
		}
	}

	// ---- P4 ----
	std::printf("P4 the game's side, read from its source\n");
	{
		std::string Live, Ship, State, Battle, Head, Minis, MinisHead, Art, Earned, Looks;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Live) && ReadText(Source + "/Release2Ship.cpp", Ship) && ReadText(Source + "/Battle/AirBattleState.h", State)
			&& ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/AirBattle.h", Head) && ReadText(Source + "/Campaign/CampaignMiniatures.cpp", Minis)
			&& ReadText(Source + "/Campaign/CampaignMiniatures.h", MinisHead) && ReadText(Source + "/Battle/AirBattleNoseArt.cpp", Art)
			&& ReadText(Source + "/Battle/AirBattleUnitColours.cpp", Earned) && ReadText(Source + "/Battle/AirLooks.h", Looks);
		Check(bRead, "the source read");
		Check(Count(Live, "{ TEXT(\"flyPlaneShade\"), TEXT(\"Shadow in the aircraft's corners\"), TEXT(\"") == 1 && Count(Live, "TEXT(\"TheaterAirNoPlaneShade\"), false, TEXT(\"TheaterAirPlaneShade\") },") == 1
				&& Count(Live, "{ TEXT(\"flyPlaneWorn\"), TEXT(\"Worn paint on aircraft\"), TEXT(\"") == 1 && Count(Live, "TEXT(\"TheaterAirNoPlaneWorn\"), false, TEXT(\"TheaterAirPlaneWorn\") },") == 1
				&& Count(Live, "RuleKey.StartsWith(TEXT(\"fly\")") == 1,
			"their rows on the Battle rules card, off unless shipped, each with its two launch words; never sent to the land rules (their keys begin \"fly\")");
		Check(Count(Ship, "{ TEXT(\"flyPlaneShade\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPlaneShade\"), true,") == 1
				&& Count(Ship, "{ TEXT(\"flyPlaneWorn\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPlaneWorn\"), true,") == 1, "both shipped ON (Release2Ship.cpp)");
		Check(Count(State, "int PlaneShadeOn = -1;") == 1 && Count(State, "double PlaneShadeStrength = 1.0;") == 1 && Count(State, "int PlaneWornOn = -1;") == 1
				&& Count(Battle, "S.PlaneShadeOn = FLandLive::RuleNow(TEXT(\"flyPlaneShade\")) ? 1 : 0;") == 1 && Count(Battle, "S.PlaneWornOn = FLandLive::RuleNow(TEXT(\"flyPlaneWorn\")) ? 1 : 0;") == 1
				&& Count(Battle, "S.PlaneShadeStrength = FMath::Clamp(static_cast<double>(ShadeStrength), 0.0, AirLooks::ShadeStrengthMost);") == 1,
			"each read once a battle into the battle's own state, the shade's strength 1 unless the development word gives another");
		// the shade: laid by the miniatures behind their flag, the shapes kept apart by it
		Check(Count(MinisHead, "static bool bPlaneShade;") == 1 && Count(MinisHead, "static float PlaneShadeBy;") == 1
				&& Count(Minis, "bool FMiniatureMesh::bPlaneShade = false;") == 1 && Count(Minis, "float FMiniatureMesh::PlaneShadeBy = 1.0f;") == 1
				&& Count(Minis, "if (bPlaneShade && Raw->Worn.IsValidIndex(K) && Raw->Worn[K] < 1.0f)") == 1
				&& Count(Minis, "const float PlaneKept = 1.0f - FMath::Clamp(PlaneShadeBy, 0.0f, 1.5f) * (1.0f - Raw->Worn[K]);") == 1
				&& Count(Minis, "const float PlaneLit = FMath::Clamp(PlaneKept, 0.2f, 1.0f);") == 1
				&& Count(Minis, "bPlaneShade") == 4,
			"the miniatures darken an aircraft's paint by its file's shade only behind their flag (off unless the air battle sets it), as AirLooks::ShadeKept does");
		Check(AirLooks::ShadeStrengthMost == 1.5 && AirLooks::ShadeLeast == 0.2, "the miniatures' own numbers are ShadeKept's (1.5 and 0.2)");
		Check(Count(Minis, "+ (bPlaneShade && Raw->bAircraft && Raw->Worn.Num() > 0 ? FString::Printf(TEXT(\"|shade%d\"), FMath::RoundToInt(PlaneShadeBy * 100.0f)) : FString());") == 1
				&& Count(Battle, "const bool bShade = State && State->PlaneShadeOn == 1;") == 1
				&& Count(Battle, "+ (bShade ? FString::Printf(TEXT(\"|shade%d\"), FMath::RoundToInt(State->PlaneShadeStrength * 100.0)) : FString());") == 1,
			"a shaded shape is kept under a key of its own, by the miniatures and by the battle: a battle with the row off draws what it drew");
		Check(Count(Battle, "FMiniatureMesh::bPlaneShade = bShade;") == 1 && Count(Battle, "FMiniatureMesh::PlaneShadeBy = bShade ? static_cast<float>(State->PlaneShadeStrength) : 1.0f;") == 1
				&& Count(Battle, "FMiniatureMesh::bPlaneShade = false;") == 1 && Count(Battle, "FMiniatureMesh::PlaneShadeBy = 1.0f;") == 1,
			"the flag set only while a battle's shape is made, and put back after (the map's miniatures never shaded)");
		Check(Count(Earned, "const bool bShadeKept = S.PlaneShadeOn == 1 && static_cast<int32>(File.Shade.size()) == Count;") == 1
				&& Count(Earned, "LightOf[K] = AirLooks::ShadeKept(File.Shade[static_cast<size_t>(K)], S.PlaneShadeStrength);") == 1
				&& Count(Earned, "C = Shaded(Each.second.R, Each.second.G, Each.second.B, C.A, LightOf.IsValidIndex(Each.first) ? LightOf[Each.first] : 1.0);") == 1,
			"an earned colour keeps the shade of the paint it covers; off, or no shade in the file, laid flat as before");
		// the worn paint: a second ink on the aircraft's own meshes; the far copies, the holes and the still blades plain
		Check(Count(Head, "TObjectPtr<UMaterialInstanceDynamic> PlaneWornInk;") == 1
				&& Count(Head, "UMaterialInstanceDynamic* SkinInk() const { return PlaneWornInk ? PlaneWornInk.Get() : PlaneInk.Get(); }") == 1
				&& Count(Battle, "PlaneWornInk = Ink(static_cast<float>(PaintRough), static_cast<float>(PaintSpec));") == 1
				&& Count(Battle, "if (S.PlaneWornOn != 1)\n\t{\n\t\tPlaneWornInk = nullptr;\n\t}") == 1,
			"the worn ink PlaneInk's own finish, let go with the row off: the aircraft's own meshes then in PlaneInk as before");
		Check(Count(Battle, "PlaneWornInk->SetScalarParameterValue(TEXT(\"Wear\"), static_cast<float>(AskedWear));") == 1
				&& Count(Battle, "PlaneWornInk->SetScalarParameterValue(TEXT(\"BlotTiling\"), static_cast<float>(AskedBlot));") == 1
				&& Count(Battle, "PlaneWornInk->SetScalarParameterValue(TEXT(\"ChipAt\"), static_cast<float>(AskedChipAt));") == 1
				&& Count(Battle, "PlaneWornInk->SetScalarParameterValue(TEXT(\"TopLight\"), static_cast<float>(AirLooks::WornTopLight));") == 1
				&& Count(Battle, "PlaneWornInk->SetVectorParameterValue(TEXT(\"ChipColour\"),") == 1
				&& Count(Battle, "FParse::Value(FCommandLine::Get(), TEXT(\"TheaterAirPlaneWornLook=\"), WornAsked, false)") == 1,
			"its worn paint the surface's own parameters (Wear, BlotTiling, ChipAt, TopLight, ChipColour), AirLooks' numbers unless the development word gives others");
		Check(AirLooks::WornWear > 0.0 && AirLooks::WornWear <= 0.7 && AirLooks::WornTopLight == 0.0 && AirLooks::WornChipAt <= -0.78 && AirLooks::WornBlotTiling > 0.0,
			"the wear moderate (the patches within about a tenth of the paint), no paler top (the patches' mean the paint's own), chips no readier than the pieces'",
			Fmt("wear %.2f: patches %.2f to %.2f of the paint", AirLooks::WornWear, 1.0 + AirLooks::WornWear * (0.80 - 1.0), 1.0 + AirLooks::WornWear * (1.22 - 1.0)));
		// (pass 3, the rows flyB17Sheen and flyMustangMetal: each mesh's ink through AAirBattle::InkFor, which is SkinInk on
		// her own mesh and PlaneInk on her copies for every shape not made with her own finish, as before)
		Check(Count(Battle, "Mesh->SetMaterial(0, InkFor(ShapeKey, false));") == 1 && Count(Battle, "Mesh->SetMaterial(1, InkFor(Made->Shape, false));") == 1
				&& Count(Battle, "Mesh->SetMaterial(2 + K, InkFor(Made->Shape, false));") == 1 && Count(Battle, "Mesh->SetMaterial(4, InkFor(Made->Shape, false));") == 1
				&& Count(Battle, "return bCopies ? PlaneInk.Get() : SkinInk();") == 1 && Count(Art, "Art->SetMaterial(Section, SkinInk());") == 1,
			"on the aircraft's own meshes: its far and near shapes, its bay's doors and racked load, its painted nose art");
		Check(Count(Battle, "CopiesFor(CopiesKey, Lit->bShadow, Still, bLight ? PlaneInk.Get() : InkFor(Lit->Shape, true))") == 1
				&& Count(Battle, "AirParts::StillOf(this, *From, bLight ? PlaneInk.Get() : InkFor(Shape, true),") == 1 && Count(Battle, "Mesh->SetMaterial(6, PlaneInk);") == 1,
			"the far copies and the still blades keep the plain ink (the surface's patches are laid in a mesh's own space, which copies share)");
	}

	std::printf("%s: %d failed\n", Bad == 0 ? "PASS" : "FAIL", Bad);
	return Bad == 0 ? 0 : 1;
}
