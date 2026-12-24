// The countries' own machines in the air battles (release 2, 24 December 2026; Brian of the Greek fighter: "They look old
// compared to our new onee"; the row "ownmachines", Battle/NationKit.h, Campaign/OwnMachines). Which machine a country's
// plain fighter, bomber or tank is drawn as is a table; this reads the whole of it, every country in every year the
// designs can reach, and looks that each machine it names has every file the game draws it from.
//
// And the row must change what is seen and nothing that is counted: a recorded raid is given to small countries (its
// aircraft renamed to the plain ones the rules send, "Bomber:GRE" and "Fighter:FIN") and flown through the game's own
// flight core twice, with the row off and on. The same number of each side's aircraft fall, and each bomber lets go her
// own type's load, from her own engines' places.
//
// Usage: air_own_machines_test <Content folder> <he111-1940.json>
// Build: with the flight core's own files, as Tools/air_show/run.sh builds it. Exit 1 when a check fails.

#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/NationKit.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const std::string& What, const std::string& Said = std::string())
	{
		++(bGood ? Passed : Failed);
		std::printf("  %s %s%s%s\n", bGood ? "ok  " : "FAIL", What.c_str(), Said.empty() ? "" : ": ", Said.c_str());
	}
	bool Have(const std::string& Path)
	{
		return std::ifstream(Path, std::ios::binary).good();
	}
	std::string Swap(std::string In, const std::string& Out, const std::string& Put)
	{
		for (size_t At = In.find(Out); At != std::string::npos; At = In.find(Out, At + Put.size())) In.replace(At, Out.size(), Put);
		return In;
	}

	/** Every country the campaign knows, both ways the rules write some of them. */
	const char* const Countries[] = { "AFG", "ARG", "AUS", "AUT", "BEL", "BOL", "BRA", "BUL", "CAN", "CHI", "CHL", "CHN", "COL", "COS", "CUB", "CZE", "DEN", "DOM", "ECU", "EGY", "ELS", "ESP",
		"EST", "FFR", "FIN", "FRA", "GER", "GRE", "GUA", "HAI", "HOL", "HON", "HUN", "IND", "IRL", "IRN", "IRQ", "ITA", "JAP", "JPN", "LAT", "LBR", "LIT", "LUX", "MAN", "MEX", "MGL", "NED",
		"NEP", "NIC", "NOR", "NZL", "PAN", "PAR", "PER", "POL", "POR", "ROM", "SAF", "SAU", "SOV", "SUI", "SVK", "SWE", "THA", "TIB", "TUR", "UK", "URU", "USA", "VEN", "VIC", "YEM", "YUG" };

	void Tables(const std::string& Content)
	{
		std::set<std::string> Air, Land;
		size_t Asked = 0, None = 0;
		for (const char* Of : Countries)
		{
			for (int Year = 1936; Year <= 1946; ++Year)
			{
				NationKit::Reach R;
				R.Year = Year;
				for (const char* Kind : { "Fighter", "Bomber", "BomberFine", "LightTank", "MediumTank" })
				{
					const std::string Name = NationKit::KindFor(std::string(Kind) + ":" + Of, "", R), Apart = NationKit::KindFor(Kind, Of, R);
					const std::string Twice = NationKit::KindFor(std::string(Kind) + ":" + Of + ":" + Of, "", R);
					++Asked;
					if (Name.empty() || Name != Apart || Name != Twice) ++None;
					(std::string(Kind).find("Tank") == std::string::npos ? Air : Land).insert(Name);
				}
			}
		}
		Check(None == 0, "every country has a machine of each kind in every year, however its name is written", std::to_string(Asked) + " asked, " + std::to_string(None) + " without");

		std::string Lacking;
		const std::vector<std::string> Listed = NationKit::Aircraft();
		for (const std::string& Kind : Air)
		{
			if (std::find(Listed.begin(), Listed.end(), Kind) == Listed.end()) Lacking += " " + Kind + " (not in the list)";
			// (drawn from the modeller's newer file where there is one, the row flyPlanesFine, which ships on)
			const std::string File = AirShow::FinePlaneFileOf(Kind, true);
			for (const char* End : { "_A_Colour.png", "_A_Normal.png", "_A_Finish.png", ".hull" })
			{
				if (!Have(Content + "/Models/Hull/" + File + End)) Lacking += " " + File + End;
			}
			if (!Have(Content + "/Models/" + File + ".json") || !Have(Content + "/Models/" + Kind + ".json")) Lacking += " " + Kind + ".json";
		}
		Check(Lacking.empty(), "every aircraft named has its model, its painted hull and the hull's three sheets", Lacking.empty() ? std::to_string(Air.size()) + " types" : Lacking);
		Lacking.clear();
		for (const std::string& Kind : Land)
		{
			if (!Have(Content + "/Models/Battle/" + Kind + ".json")) Lacking += " Battle/" + Kind + ".json";
			if (!Have(Content + "/Models/Battle/Skin/" + Kind + ".skin")) Lacking += " " + Kind + ".skin";
			if (!Have(Content + "/Models/Battle/Skin/T_Armour_" + Kind + ".png")) Lacking += " T_Armour_" + Kind + ".png";
			if (!Have(Content + "/Models/" + Kind + ".json")) Lacking += " " + Kind + ".json";
		}
		Check(Lacking.empty(), "every tank named has its battle model, its worn skin and its piece for the map", Lacking.empty() ? std::to_string(Land.size()) + " types" : Lacking);

		NationKit::Reach R;
		size_t Wrong = 0;
		for (const char* Not : { "Fighter", "Bomber", "Bf109", "Spitfire:GRE", "Torpedo:ITA", "Dive:ITA", "Infantry:GRE", "", ":" }) Wrong += NationKit::KindFor(Not, "", R).empty() ? 0 : 1;
		Check(Wrong == 0, "a named type, a carrier's plain aircraft and a kind without its country stay as they are");
	}

	void Paint()
	{
		// (a coat's own colour and a country's, each every mixture of dark to light in linear light)
		double Lilac = 0.0, Darkest = 10.0, Lightest = 0.0;
		size_t Mixed = 0;
		const double Steps[] = { 0.02, 0.06, 0.15, 0.35, 0.70 };
		for (double Red : Steps) for (double Green : Steps) for (double Blue : Steps) for (double Own : Steps) for (double OwnBlue : Steps)
		{
			const std::array<double, 3> T = NationKit::Tint({ 0.11, 0.12, 0.07 }, { Red, Green, Blue }), Second = NationKit::Tint({ Own, Own, OwnBlue }, { Red, Green, Blue });
			for (const std::array<double, 3>& Each : { T, Second })
			{
				Lilac = std::max(Lilac, std::min(Each[0], Each[2]) / Each[1]);
				Darkest = std::min(Darkest, std::min({ Each[0], Each[1], Each[2] }));
				Lightest = std::max(Lightest, std::max({ Each[0], Each[1], Each[2] }));
				++Mixed;
			}
		}
		char Said[160];
		std::snprintf(Said, sizeof(Said), "%zu mixtures: red and blue over green by %.3f at the most, multiplied by %.2f to %.2f", Mixed, Lilac, Darkest, Lightest);
		Check(Lilac <= 1.0501 && Darkest > 0.3 && Lightest < 2.8, "no country's paint turns a grey or a pale belly lilac, none blacks a coat out or bleaches it", Said);
		Check(NationKit::Borrowed("UK-A1", "GRE") && NationKit::Borrowed("GER", "FIN") && !NationKit::Borrowed("UK-A1", "AUS") && !NationKit::Borrowed("GER", "GER") && !NationKit::Borrowed("*", "GRE")
			&& !NationKit::Borrowed("#", "GRE") && !NationKit::Borrowed("FRA-FIN", "VIC"), "a bought aircraft loses its maker's marks, a dominion's and Vichy's keep them, and nobody's own go");
	}

	/** What one flight of a raid came to. */
	struct Flight
	{
		std::set<int> Seen[2], Fell[2];
		std::map<int, int> LetGo;               // each bomber's bombs
		std::map<int, std::string> Model;
		std::set<int> Engines;                  // every number of an engine that died on a bomber
		bool bFlown = false;
	};
	Flight Fly(const std::string& Json, std::string& Why)
	{
		Flight Out;
		AirFeed::Recording Rec;
		if (!AirFeed::ReadRecording(Json, Rec, Why) || Rec.Views.size() < 2) return Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		const auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		Next();
		Next();
		const double End = Rec.Views.back().Head.T;
		for (double T = Rec.Views.front().Head.T; T < End - 1e-9;)
		{
			T = std::min(End, T + 0.1);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			Show.Effects.clear();
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				const size_t Side = P.Side == 0 ? 0 : 1;
				Out.Seen[Side].insert(P.Key);
				Out.Model[P.Key] = P.Model;
				if (P.bFalling) Out.Fell[Side].insert(P.Key);
				if (!P.bFighter)
				{
					int& Gone = Out.LetGo[P.Key];
					Gone = std::max(Gone, P.StickAway);
					for (int Each : P.DeadEngines) Out.Engines.insert(Each);
				}
			}
		}
		Out.bFlown = true;
		return Out;
	}

	void Raid(const std::string& Json, const std::string& From, const std::string& To, int Year)
	{
		std::string Its = Swap(Swap(Swap(Json, "\"model\":\"He111\"", "\"model\":\"Bomber:" + From + "\""), "\"model\":\"Bf109\"", "\"model\":\"Fighter:" + From + "\""),
			"\"model\":\"Spitfire\"", "\"model\":\"Fighter:" + To + "\"");
		Its = Swap(Swap(Its, "\"nat\":\"GER\"", "\"nat\":\"" + From + "\""), "\"nat\":\"UK\"", "\"nat\":\"" + To + "\"");
		NationKit::Reach R;
		R.Year = Year;
		const std::string Bomber = NationKit::BomberOf(From, Year), Hers = NationKit::FighterOf(From, Year), Theirs = NationKit::FighterOf(To, Year);
		std::printf("%s (%s, %s) over %s (%s), %d\n", From.c_str(), Bomber.c_str(), Hers.c_str(), To.c_str(), Theirs.c_str(), Year);
		std::string Why;
		AirShow::SetOwnMachines(false, R);
		const Flight Off = Fly(Its, Why);
		AirShow::SetOwnMachines(true, R);
		const Flight On = Fly(Its, Why);
		Check(Off.bFlown && On.bFlown, "flown with the row off and on", Why);
		if (!Off.bFlown || !On.bFlown) return;
		Check(On.Seen[0].size() == Off.Seen[0].size() && On.Seen[1].size() == Off.Seen[1].size(), "as many aircraft fly", std::to_string(On.Seen[0].size()) + " and " + std::to_string(On.Seen[1].size()));
		Check(On.Fell[0].size() == Off.Fell[0].size() && On.Fell[1].size() == Off.Fell[1].size(), "as many of each side fall",
			std::to_string(On.Fell[0].size()) + " and " + std::to_string(On.Fell[1].size()) + " (off: " + std::to_string(Off.Fell[0].size()) + " and " + std::to_string(Off.Fell[1].size()) + ")");
		int Most = 0;
		std::set<std::string> Names;
		for (const auto& Each : On.LetGo) Most = std::max(Most, Each.second);
		for (const auto& Each : On.Model) Names.insert(Each.second);
		const AirShow::Shape S = AirShow::ShapeOf("Bomber:" + From, false), Own = AirShow::ShapeOf(Bomber, false);
		const int Load = AirShow::Show::BombsOf(Bomber, Own.Span, false);
		Check(Most == Load, "a bomber lets go her own type's load", std::to_string(Most) + " of " + std::to_string(Load));
		Check(S.Span == Own.Span && S.Engines.size() == Own.Engines.size() && Own.Engines.size() == 2, "she is as wide as her type, with its two engines");
		Check(On.Engines.empty() || (*On.Engines.begin() >= 1 && *On.Engines.rbegin() <= 2), "an engine that dies is one of the two");
		Check(Names.size() == (From == To ? 2u : 3u) && Names.count("Bomber:" + From) == 1, "the rules' own names for them are kept");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_own_machines_test <Content folder> <he111-1940.json>\n");
		return 2;
	}
	std::printf("THE TABLES\n");
	Tables(Argv[1]);
	std::printf("THE PAINT\n");
	Paint();
	std::ifstream In(Argv[2], std::ios::binary);
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	const std::string Json = Buffer.str();
	Raid(Json, "GRE", "FIN", 1941);
	Raid(Json, "SWE", "SUI", 1939);
	Raid(Json, "CHN", "BRA", 1943);
	std::printf("air_own_machines_test: %d passed, %d failed\n", Passed, Failed);
	return Failed ? 1 : 0;
}
