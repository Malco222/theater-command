// A ship that is hit in a sea battle rocks, and wreckage flies off her (release 2, the rows "searock" and "seawreckage",
// -TheaterSeaRock=1 and -TheaterSeaWreckage=1; the owner, 25 December 2026: "if a boat gets hit shouldnt it rock a bit or a
// lot?" and "i also think debris should come off"). The motion is Battle/ShipRock.h's, the air battles' as well
// (Tools/air_show/air_ship_rock_test.cpp); here what the sea adds to it, and the sea's own wreckage, no engine:
//
//   - a heavy shell makes a battleship shudder and a destroyer shake hard, away from the gun; a torpedo makes either lurch, a
//     destroyer more; the smaller the shell, the less; no jump from one frame to the next, and still again within a minute;
//   - in a long gun action a dozen near misses do not end a torpedo's roll at once;
//   - every size the looks table (Content/Data/Battle/fates.json) throws at a ship at sea tears something off her, the more the
//     bigger the gun; it is seen from where a battle is watched, comes down round her and splashes;
//   - off a ship at full speed it starts with her way on it and falls astern as the air slows it; off one that lies still, and
//     with no number for a speed, every frame is the same to the byte;
//   - three times the hits of the worst recorded battle, while two ships burn, stay within what the kit has room for;
//   - and that the scene lays and calls all this.
//
//     Tools/sea_fire/run.sh [out folder]
//     sea_rock_test <the project's folder>
#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/ShipRock.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using ShipRock::Blow;
	using ShipRock::Body;
	using ShipRock::Lean;
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	void Check(bool bOk, const std::string& What, const std::string& Measured = std::string())
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Measured.empty() ? "" : ": ", Measured.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}
	std::string ReadAll(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream Text;
		Text << File.rdbuf();
		return Text.str();
	}
	bool Read(const std::string& Path, LandJson::Json& Out)
	{
		std::string Error;
		if (LandJson::Parse(ReadAll(Path), Out, Error))
		{
			return true;
		}
		std::printf("%s: %s\n", Path.c_str(), Error.c_str());
		return false;
	}

	// ---- how she moves ----
	const Body Battleship{ 225.0, 33.0, true, 1 }, Cruiser{ 185.0, 18.5, true, 2 }, Destroyer{ 106.0, 11.0, true, 3 };

	struct Seen
	{
		double First = 0.0, Back = 0.0, Step = 0.0, Late = 0.0;
	};
	/** One blow on her model's +Y side, a fifth of her length forward of the middle: her first roll, the way back, the furthest
	 * any end of her goes from one frame to the next, and how far off level she still is a minute after. */
	Seen Watch(const Body& Ship, Blow What)
	{
		ShipRock::Rock Rocks;
		Rocks.Take({ 100.0, What, 1.0, -0.2, 1.0 });
		Seen Out;
		Lean Was;
		const double Half = 0.5 * ShipRock::RollSeconds(Ship);
		for (int F = 0; F < 60 * 70; ++F)
		{
			const double Since = F / 60.0;
			const Lean Is = Rocks.Lies(Ship, 100.0 + Since, 0.0);
			double& Of = Since < Half ? Out.First : Out.Back;
			Of = std::fabs(Is.List) > std::fabs(Of) ? Is.List : Of;
			Out.Step = std::max(Out.Step, ShipRock::Apart(Ship, Is, Was));
			Out.Late = Since > 60.0 ? std::max(Out.Late, ShipRock::Apart(Ship, Is, Lean())) : Out.Late;
			Was = Is;
		}
		return Out;
	}

	void Rocks()
	{
		std::printf("how a ship takes a hit\n");
		const Seen Big = Watch(Battleship, Blow::HeavyShell), Small = Watch(Destroyer, Blow::HeavyShell);
		Check(Big.First < -0.7 && Big.First > -1.6, "a battleship's shell on a battleship: a shudder, about a degree away from the gun", Say("%.1f degrees, then %.1f", Big.First, Big.Back));
		Check(Small.First < -2.0 && Small.First > -4.0, "on a destroyer: a hard shake, two or three", Say("%.1f degrees, then %.1f", Small.First, Small.Back));
		const Seen Fish = Watch(Battleship, Blow::Torpedo), SmallFish = Watch(Destroyer, Blow::Torpedo);
		Check(Fish.First < -2.8 && Fish.First > -4.8 && Fish.Back > 1.0, "a torpedo: a battleship lurches three or four degrees and rolls back", Say("%.1f degrees, then %.1f", Fish.First, Fish.Back));
		Check(SmallFish.First < -6.5 && SmallFish.First > -11.0 && SmallFish.Back > 2.5, "a destroyer about eight", Say("%.1f degrees, then %.1f", SmallFish.First, SmallFish.Back));
		double Step = 0.0, Late = 0.0;
		bool bLess = true;
		std::string Rolls;
		for (const Body& Ship : { Battleship, Cruiser, Destroyer })
		{
			const Seen Heavy = Watch(Ship, Blow::HeavyShell), Medium = Watch(Ship, Blow::MediumShell), Light = Watch(Ship, Blow::LightShell);
			bLess = bLess && std::fabs(Heavy.First) > 1.8 * std::fabs(Medium.First) && std::fabs(Medium.First) > 2.0 * std::fabs(Light.First);
			Rolls += Say("%.1f, %.1f, %.2f; ", std::fabs(Heavy.First), std::fabs(Medium.First), std::fabs(Light.First));
			for (int W = 0; W < static_cast<int>(Blow::Count); ++W)
			{
				const Seen One = Watch(Ship, static_cast<Blow>(W));
				Step = std::max(Step, One.Step);
				Late = std::max(Late, One.Late);
			}
		}
		Check(bLess, "a cruiser's shell does less, and a destroyer's hardly anything", Rolls + "degrees, on a battleship, a cruiser, a destroyer");
		Check(Step < 0.45, "no jump, whatever strikes her", Say("%.2f m from one frame to the next at most, at her end", Step));
		Check(Late < 0.25, "all but still again after a minute", Say("%.2f m", Late));
		Check(ShipRock::BlowOf("shell_heavy") == Blow::HeavyShell && ShipRock::BlowOf("shell_medium") == Blow::MediumShell && ShipRock::BlowOf("shell_light") == Blow::LightShell && ShipRock::BlowOf("torpedo") == Blow::Torpedo && ShipRock::BlowOf("dive") == Blow::Bomb && ShipRock::BlowOf("level") == Blow::HeavyBomb, "each word the show has for a hit is its own blow");
		// A torpedo, and shells close beside her every third of a second after it: her roll goes on.
		ShipRock::Rock Many;
		Many.Take({ 0.0, Blow::Torpedo, 1.0, 0.0, 1.0 });
		double Jump = 0.0;
		Lean Was;
		for (int F = 0; F < 60 * 20; ++F)
		{
			const double T = F / 60.0;
			if (F % 20 == 10) { Many.Take({ T, Blow::Near, F % 40 == 10 ? 1.0 : -1.0, 0.1, 0.15 }); }
			const Lean Is = Many.Lies(Destroyer, T, 0.0);
			Jump = std::max(Jump, std::fabs(Is.List - Was.List));
			Was = Is;
		}
		Check(Jump < 0.5, "sixty near misses do not end a torpedo's roll at once", Say("%.2f degrees from one frame to the next at most", Jump));
	}

	// ---- what comes off her ----
	double Flat(void*, double, double) { return 0.0; }

	Battle::View Looking(const Vec& Eye, const Vec& At)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = (At - Eye).Unit(Vec(1.0, 0.0, 0.0));
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0));
		V.Up = V.Forward.Cross(V.Right);
		V.Up = V.Up.Z < 0.0 ? V.Up * -1.0 : V.Up;
		V.PixelsPerRadian = 1700.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}
	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe)
	{
		Kit.Setup(&Recipe, &Flat, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetWind(Vec(-2.0, 1.0, 0.0));
		Kit.SetFilm(true, true);
		Kit.SetFilmWater(true);
	}
	constexpr double Long = 225.0, Beam = 33.0, Deck = 11.0;
	Battle::Hulk Ship(const Vec& Middle, const Vec& Goes)
	{
		Battle::Hulk Is;
		Is.Middle = Middle;
		Is.HalfLong = 0.5 * Long;
		Is.HalfBeam = 0.5 * Beam;
		Is.Goes = Goes;
		return Is;
	}
	/** The middles of what is drawn. */
	std::vector<Vec> Middles(Battle& Kit, double Now, const Battle::View& Eye)
	{
		std::vector<Vec> Out;
		const int Laid = Kit.Draw(Now, Eye), Each = Kit.PerPuff(), Ring = Kit.Ring();
		for (int K = 0; K < Laid; ++K)
		{
			Vec At;
			for (int I = 0; I < Ring; ++I) { At = At + Kit.Points()[static_cast<size_t>(K * Each + Each - Ring + I)] * (1.0 / Ring); }
			Out.push_back(At);
		}
		return Out;
	}
	uint64_t Film(const FxLamps::JsonRecipe& Recipe, const Vec& Goes)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		const Battle::View Eye = Looking(Vec(0.0, 420.0, 60.0), Vec(0.0, 0.0, 25.0));
		uint64_t Sum = 1469598103934665603ull;
		auto Add = [&Sum](const void* What, size_t Bytes)
		{
			const unsigned char* P = static_cast<const unsigned char*>(What);
			for (size_t I = 0; I < Bytes; ++I) { Sum = (Sum ^ P[I]) * 1099511628211ull; }
		};
		for (int F = 0; F < 240; ++F)
		{
			const double Now = F / 30.0;
			if (F % 60 == 4) { Kit.ShipBits(Now, Vec(20.0, 2.0, Deck), "bomb500", Ship(Vec(), Goes)); }
			const int Laid = Kit.Draw(Now, Eye);
			Add(&Laid, sizeof Laid);
			Add(Kit.Points().data(), static_cast<size_t>(Laid * Kit.PerPuff()) * sizeof(Vec));
			Add(Kit.Colours().data(), static_cast<size_t>(Laid * Kit.PerPuff()) * 4);
		}
		return Sum;
	}

	void Wreckage(const FxLamps::JsonRecipe& Struck, const FxLamps::JsonRecipe& Sea, const LandJson::Json& Fates)
	{
		std::printf("what flies off her\n");
		const Battle::View Eye = Looking(Vec(0.0, 420.0, 60.0), Vec(0.0, 0.0, 25.0));
		std::vector<std::string> Kinds = { "torpedo", "boom", "magazine" };
		for (const char* Weapon : { "bomb", "bomb_heavy", "shell_heavy", "shell_medium", "shell_light" })
		{
			const std::string Size = Fates["sizes"]["sea"][Weapon].Str();
			Check(!Size.empty(), std::string("the looks table has a size for ") + Weapon, Size);
			if (std::find(Kinds.begin(), Kinds.end(), Size) == Kinds.end()) { Kinds.push_back(Size); }
		}
		std::vector<std::pair<std::string, int>> Most;
		for (const std::string& Kind : Kinds)
		{
			Battle Kit, Old;
			Begin(Kit, Sea);
			Begin(Old, Struck);
			const bool bSide = Kind == "torpedo";
			const Vec At = bSide ? Vec(10.0, 0.5 * Beam + 1.0, 3.0) : Vec(10.0, 1.0, Deck);
			Kit.Draw(0.0, Eye);
			Kit.ShipBits(0.5, At, Kind.c_str(), Ship(Vec(), Vec()), bSide ? Vec(0.0, 1.0, 0.0) : Vec());
			Old.ShipBits(0.5, At, Kind.c_str(), Ship(Vec(), Vec()), bSide ? Vec(0.0, 1.0, 0.0) : Vec());
			int Many = 0;
			double High = 0.0, Last = 0.0, Low = 1.0e9;
			bool bInSea = false;
			for (double T = 0.5; T < 28.0; T += 1.0 / 30.0)
			{
				const std::vector<Vec> Is = Middles(Kit, T, Eye);
				Many = std::max(Many, static_cast<int>(Is.size()));
				for (const Vec& P : Is)
				{
					High = std::max(High, P.Z);
					Low = std::min(Low, P.Z);
					Last = T - 0.5;
					bInSea = bInSea || (P.Z < 3.0 && std::fabs(P.Y) > 0.5 * Beam);
				}
			}
			Most.push_back({ Kind, Many });
			Check(Old.Draw(1.0, Eye) == 0, Kind + ": without the sea's rows nothing");
			Check(Many >= 15 && Many <= (Kind == "magazine" ? 620 : 190) && High > 18.0 && High < (Kind == "magazine" ? 280.0 : 120.0), Kind + ": pieces", Say("%.0f at once at most, up to %.0f m high, the last gone after %.0f s", Many, High, Last));
			Check(bInSea && Low > -5.0 && Last > 3.0 && Last < 25.0, Kind + ": they come down in the sea round her, and none is left hanging");
		}
		auto Of = [&Most](const std::string& Kind) { for (const auto& One : Most) { if (One.first == Kind) { return One.second; } } return 0; };
		Check(Of("bomb500") > Of("how150") && Of("how150") > Of("how105") && Of("magazine") > 2 * Of("bomb500"), "the bigger the gun the more, and most of all when she blows up");

		// Off a ship at 28 knots: seen from the ship, what it does a moment after is what it does off one that lies still, and
		// then it falls astern. On her deck only what came down on her as she is by then.
		const Vec Goes(14.4, 0.0, 0.0);
		const Battle::View Off = Looking(Vec(0.0, 700.0, 120.0), Vec(0.0, 0.0, 25.0));
		auto Mean = [](const std::vector<Vec>& All) { double Sum = 0.0; for (const Vec& P : All) { Sum += P.X; } return All.empty() ? 0.0 : Sum / static_cast<double>(All.size()); };
		// (the kit's dice go by the place, and it throws other pieces for a ship under way than for one that lies still, so one throw
		// of each says little: eight, a step apart along her)
		constexpr int Throws = 8;
		double Soon = 0.0, Then = 0.0;
		for (int Throw = 0; Throw < Throws; ++Throw)
		{
			Battle Run, Lies;
			Begin(Run, Sea);
			Begin(Lies, Sea);
			Run.Draw(0.0, Off);
			Lies.Draw(0.0, Off);
			for (int K = 0; K < 6; ++K)
			{
				Run.ShipBits(1.0, Vec(-60.0 + 20.0 * K + 0.7 * Throw, 2.0, Deck), "bomb500", Ship(Vec(), Goes));
				Lies.ShipBits(1.0, Vec(-60.0 + 20.0 * K + 0.7 * Throw, 2.0, Deck), "bomb500", Ship(Vec(), Vec()));
			}
			Soon += (Mean(Middles(Run, 1.5, Off)) - Mean(Middles(Lies, 1.5, Off))) / Throws;
			Then += (Mean(Middles(Run, 3.5, Off)) - Mean(Middles(Lies, 3.5, Off))) / Throws;
		}
		Check(Soon > 0.6 * 0.5 * Goes.X && Soon < 1.05 * 0.5 * Goes.X, "off a ship under way it goes on with her at first", Say("%.1f m on in half a second, she %.1f", Soon, 0.5 * Goes.X));
		Check(Then > Soon && Then < 0.8 * 2.5 * Goes.X, "and is left astern", Say("%.1f m in two and a half, she %.1f", Then, 2.5 * Goes.X));
		const uint64_t Still = Film(Sea, Vec());
		Check(Still == Film(Sea, Vec(std::sqrt(-1.0), 0.0, 0.0)) && Still == Film(Sea, Vec(4000.0, 0.0, 0.0)), "a speed that is no number, or no ship's, is none, to the byte");
		Check(Still != Film(Sea, Goes), "(and a ship's own is not)");

		// (the room: two ships ablaze, and four that take eight hits each in ten seconds, three times in half a minute: the most
		// of any recorded battle, the escort carriers' off Samar, is nine in ten seconds on the whole field)
		double Load[2] = {}, Room = 0.0;
		for (const bool bBits : { false, true })
		{
			Battle Kit;
			Begin(Kit, Sea);
			const Battle::View Far = Looking(Vec(0.0, 1500.0, 200.0), Vec(0.0, 0.0, 30.0));
			Kit.Draw(0.0, Far);
			Room = Kit.Room();
			for (int K = 0; K < 2; ++K) { Kit.ShipFire(0.0, 7 + K, Vec(-500.0 + 1000.0 * K, 0.0, Deck), 0.6 * Long, "wall", Vec(0.5 * Long, 0.0, 0.0), 0.42 * Beam, 0.0, 0.0, 0.3); }
			for (int F = 0; F < 30 * 45; ++F)
			{
				const double Now = F / 30.0;
				const int In = F % 300;
				if (In < 296 && In % 37 == 0 && F < 900)
				{
					for (int K = 0; K < 4; ++K)
					{
						const Vec Middle(-300.0 + 200.0 * K, 200.0, 0.0), At = Middle + Vec(8.0 * (In / 37.0), 0.0, Deck), Way(13.0, 0.0, 0.0);
						const char* const Size = K % 2 ? "how150" : "bomb500";
						Kit.Shell(Now, At, Size, "town", true, Vec(), Way);
						if (bBits) { Kit.ShipBits(Now, At, Size, Ship(Middle, Way)); }
					}
				}
				Load[bBits] = std::max(Load[bBits], static_cast<double>(Kit.Draw(Now, Far)));
			}
		}
		Check(Load[1] < 0.97 * Room && Load[1] - Load[0] < 700.0, "two ships ablaze and ninety-six hits in half a minute stay in the kit's room", Say("%.0f pieces of %.0f at most, %.0f without the wreckage", Load[1], Room, Load[0]));
	}

	// ---- the scene's side ----
	void Scene(const std::string& Root)
	{
		std::printf("the scene (its source)\n");
		const std::string Src = Root + "/Source/TheaterCommand/", Open = ReadAll(Src + "Battle/SeaBattle.cpp"), Stage = ReadAll(Src + "Battle/AirStage.cpp"), Looks = ReadAll(Src + "Battle/ShipLooks.cpp"), Kit = ReadAll(Src + "Effects/BattleEffects.cpp"), Rows = ReadAll(Src + "Release2Ship.cpp");
		auto Has = [](const std::string& In, const std::string& What) { return In.find(What) != std::string::npos; };
		const size_t Laid = Open.find("Effects->LayOver(TEXT(\"battle-fx-sea-shipbits.json\"))"), Begun = Open.find("if (!Effects->Begin(Root, UnitsPerMetre, [this](const FVector& Point)");
		Check(Laid != std::string::npos && Begun != std::string::npos && Laid < Begun && Has(Open, "\tif (bWreckage)\n\t{\n\t\tEffects->LayOver(TEXT(\"battle-fx-sea-shipbits.json\"));"), "the wreckage is laid under its own switch, before the kit begins");
		Check(Has(Open, "bRock = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaRock=\");") && Has(Open, "bWreckage = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaWreckage=\");"), "each has its switch");
		const size_t Made = Open.find("Stage = Here->SpawnActor<AAirStage>"), Asked = Open.find("Stage->SetRocking(bRock, true);"), Raised = Open.find("Stage->RaiseSea(");
		Check(Made != std::string::npos && Made < Asked && Asked < Raised, "the stage is told once it is there, before its ships are");
		Check(Has(Open, "if (E.Size >= 280.0)\n\t\t\t{\n\t\t\t\tStage->NearMiss(OnSea,") && Has(Open, "if (E.What == \"bomb250\")\n\t\t\t{\n\t\t\t\tStage->NearMiss(OnSea,"), "a heavy shell and a dive bomber's bomb close beside her shake her");
		const size_t Steers = Stage.find("if (bRockUnderWay && Ship.bUnderWay)\n"), Skips = Stage.find("if (Ship.bUnderWay || Ship.bDocked || Ship.bGone");
		Check(Steers != std::string::npos && Skips != std::string::npos && Steers < Skips && Has(Stage, "Ship.Rocks.Lies(BodyOf(Ship), Now, 0.0)"), "a ship under way takes the blows alone, her ride on the sea being the show's");
		Check(Has(Stage, "List + Ship.WayList + Struck.List") && Has(Stage, "Roll += WasList + Ship.WayList + Struck.List;"), "on top of how she is steered, afloat and going down");
		Check(Has(Looks, "Outboard, Lie.Goes);") && Has(Kit, "Ship.Goes = ToFx(Goes);"), "what flies off her has her speed");
		Check(Has(Rows, "TEXT(\"-TheaterSeaRock=1\")") && Has(Rows, "TEXT(\"-TheaterSeaWreckage=1\")"), "both stand on the release 2 list");
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".", Effects = Root + "/Content/Effects/";
	LandJson::Json Whole, Hits, Magazine, Over, Fates;
	if (!Read(Effects + "battle-fx.json", Whole) || !Read(Effects + "battle-fx-sea-struck.json", Hits) || !Read(Effects + "battle-fx-sea-magazine.json", Magazine) || !Read(Effects + "battle-fx-sea-shipbits.json", Over) || !Read(Root + "/Content/Data/Battle/fates.json", Fates))
	{
		return 1;
	}
	FxLamps::JsonRecipe Struck, Sea;
	for (FxLamps::JsonRecipe* Recipe : { &Struck, &Sea })
	{
		Recipe->Walk(Whole, "");
		Recipe->Walk(Hits, "");
		Recipe->Walk(Magazine, "");
	}
	Sea.Walk(Over, "");
	Rocks();
	Wreckage(Struck, Sea, Fates);
	Scene(Root);
	std::printf("sea_rock_test: %d failed\n", Failed);
	return Failed == 0 ? 0 : 1;
}
