// The deep sound's cloud test (run.sh): Battle/DeepSound.h by itself, Battle/LandSound with the deep mix laid over the
// game's own and without, and the two files as they stand. Prints each check that fails and a line of what was tried.

#include "Battle/DeepSound.h"
#include "Battle/LandSound.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>

namespace
{
	int Checks = 0, Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("FAILED: %s\n", What.c_str());
	}

	bool Close(double A, double B, double Within = 1e-9) { return std::abs(A - B) <= Within; }

	LandJson::Json Read(const std::string& Text)
	{
		LandJson::Json Out;
		std::string Error;
		Check(LandJson::Parse(Text, Out, Error), "reads: " + Text.substr(0, 60) + " (" + Error + ")");
		return Out;
	}

	bool Same(const LandJson::Json& A, const LandJson::Json& B)
	{
		if (A.Kind != B.Kind || A.Flag != B.Flag || A.Text != B.Text || A.Keys != B.Keys || A.Items.size() != B.Items.size() || A.Values.size() != B.Values.size()) return false;
		if (A.IsNumber() && std::abs(A.Value - B.Value) > 1e-12 * std::max(1.0, std::abs(A.Value))) return false;
		for (size_t K = 0; K < A.Items.size(); ++K)
			if (!Same(A.Items[K], B.Items[K])) return false;
		for (size_t K = 0; K < A.Values.size(); ++K)
			if (!Same(A.Values[K], B.Values[K])) return false;
		return true;
	}

	void Laying()
	{
		std::string Out, Error;
		const std::string Base = R"({"a":{"x":1,"y":[1,2,3],"z":"keep"},"n":-1.94,"t":true,"q":"say \"hi\"\n","e":null})";
		Check(DeepSound::LayOver(Base, "{}", Out, Error), "nothing laid over a mix: read");
		Check(Same(Read(Base), Read(Out)), "nothing laid over a mix leaves it as it is: " + Out);
		Check(DeepSound::LayOver(Base, R"({"a":{"y":[9],"new":{"k":0.1}},"n":2})", Out, Error), "one laid over the other");
		const LandJson::Json J = Read(Out);
		Check(J["a"]["x"].Num() == 1.0 && J["a"]["z"].Str() == "keep", "a field not named stays");
		Check(J["a"]["y"].Items.size() == 1 && J["a"]["y"].At(0).Num() == 9.0, "a list is replaced whole");
		Check(Close(J["a"]["new"]["k"].Num(), 0.1, 1e-15) && J["n"].Num() == 2.0, "a new field is added, a number replaced");
		Check(J["q"].Str() == "say \"hi\"\n", "words keep their quotes and line ends");
		const std::string Before = Out;
		Check(!DeepSound::LayOver(Base, R"({"a":)", Out, Error) && !Error.empty() && Out == Before, "a broken deep mix is refused, the text left as it was");
		Check(!DeepSound::LayOver(Base, "[1]", Out, Error), "a deep mix that is no object is refused");
	}

	void Picking()
	{
		const DeepSound::Choice Row = DeepSound::ReadChoice(Read(R"({"takes":["a","b","c","d"],"far":["f","g"],"farFrom":1200,"db":-2,"family":"sea_guns","big":true,"within":900})"));
		Check(Row.Takes.size() == 4 && Row.Far.size() == 2 && Row.Db == -2.0 && Row.Family == "sea_guns" && Row.bBig && Row.Within == 900.0, "a row is read whole");
		DeepSound::Picker Dice;
		Dice.Seed(7);
		std::map<std::string, int> Near, Far;
		std::string Last, Before;
		bool bAgain = false, bSoon = false;
		for (int K = 0; K < 4000; ++K)
		{
			const std::string Name = Dice.Pick(Row, 300.0);
			bAgain = bAgain || Name == Last;
			bSoon = bSoon || Name == Before;
			Before = Last;
			Last = Name;
			++Near[Name];
		}
		Check(!bAgain, "never the same take twice running");
		Check(!bSoon, "of four takes, neither of the last two");
		Check(Near.size() == 4 && !Near.count("f") && !Near.count("g"), "near: all four near takes, no far one");
		for (const auto& Pair : Near) Check(Pair.second > 800 && Pair.second < 1200, "near takes come about as often as each other: " + Pair.first);
		Last.clear();
		for (int K = 0; K < 100; ++K)
		{
			const std::string Name = Dice.Pick(Row, 1200.1);
			Check(Name != Last, "two far takes take turns");
			Last = Name;
			++Far[Name];
		}
		Check(Far.size() == 2 && Far.count("f") && Far.count("g"), "past farFrom: the far takes alone");
		Check(Near.count(Dice.Pick(Row, 1200.0)) == 1, "at farFrom itself: a near one");

		// A row that stands aside past its farFrom: today's take plays there (empty), whatever far takes it names.
		const DeepSound::Choice Aside = DeepSound::ReadChoice(Read(R"({"takes":["a","b"],"far":["f"],"farFrom":1200,"farToday":true})"));
		Check(Aside.bFarToday && !Row.bFarToday, "farToday is read, and off where it is not named");
		Check(!Dice.Pick(Aside, 1200.0).empty() && Dice.Pick(Aside, 1200.1).empty() && Dice.Pick(Aside, 9000.0).empty(), "past the farFrom of a row that keeps today's there: today's plays");

		// Two rows of the same takes (two of today's takes both swapped for one list) share their memory.
		const DeepSound::Choice Twin = DeepSound::ReadChoice(Read(R"({"takes":["a","b","c","d"]})"));
		bAgain = false;
		Last.clear();
		for (int K = 0; K < 1000; ++K)
		{
			const std::string Name = Dice.Pick(K % 2 ? Row : Twin, 10.0);
			bAgain = bAgain || Name == Last;
			Last = Name;
		}
		Check(!bAgain, "two rows of one list: still never the same twice running");

		// What the game has not.
		std::set<std::string> There{ "b", "g" };
		Dice.Has = [&There](const std::string& Name) { return There.count(Name) > 0; };
		Check(Dice.Pick(Row, 0.0) == "b" && Dice.Pick(Row, 0.0) == "b", "one take in the game: that one");
		Check(Dice.Pick(Row, 5000.0) == "g", "the one far take in the game");
		There = { "b" };
		Check(Dice.Pick(Row, 5000.0) == "b", "no far take in the game: a near one");
		There = { "g" };
		Check(Dice.Pick(Row, 0.0).empty(), "only far takes in the game: near, today's plays");
		There.clear();
		Check(Dice.Pick(Row, 0.0).empty() && Dice.Pick(Row, 5000.0).empty() && Dice.Loop(Row, 3).empty(), "none in the game: today's plays");
		Dice.Has = nullptr;
		Check(Dice.Loop(Row, 5) == "b" && Dice.Loop(Row, 5) == "b" && Dice.Loop(Row, -1) == "d", "a loop's take goes by its own number");

		const auto Rows = DeepSound::ReadChoices(Read(R"({"_how":"words","none":{"takes":[]},"one":{"takes":"alone"}})"));
		Check(Rows.size() == 1 && Rows.count("one") && Rows.at("one").Takes.size() == 1, "notes and empty rows are left out, a take alone is a list of one");
	}

	void Dipping()
	{
		DeepSound::Duck Dip;
		Dip.Moment(1.0);
		Check(Dip.DbAt(1.5) == 0.0, "no sea.duck: nothing dips");
		Dip.Read(Read(R"({"within":1500,"bedDb":-8,"attackMs":40,"holdMs":900,"releaseMs":1800})"));
		Check(Dip.DbAt(0.0) == 0.0 && Dip.DbAt(100.0) == 0.0, "before any moment: level");
		Dip.Moment(10.0);
		Check(Close(Dip.DbAt(10.02), -4.0, 1e-6) && Dip.DbAt(10.1) == -8.0 && Dip.DbAt(10.9) == -8.0, "down over the attack, held");
		Check(Close(Dip.DbAt(10.0 + 0.94 + 0.9), -4.0, 1e-6) && Dip.DbAt(12.8) == 0.0, "given back over the release");
		double Most = 0.0, Was = Dip.DbAt(11.8);
		Dip.Moment(11.8);
		for (double T = 11.8; T < 16.0; T += 0.001)
		{
			const double Db = Dip.DbAt(T);
			Most = std::max(Most, std::abs(Db - Was));
			Was = Db;
		}
		Check(Most < 0.25, "a second moment while it comes back: on from there, no jump");
		Check(Was == 0.0, "and level again in the end");
	}

	void Burning()
	{
		using DeepSound::Fire;
		Check(DeepSound::LouderBy(0.0) == 0.0 && DeepSound::LouderBy(1.0) == 0.0 && Close(DeepSound::LouderBy(2.0), 3.0) && DeepSound::LouderBy(4.0) == 6.0 && DeepSound::LouderBy(40.0) == 6.0, "3 dB a doubling, 6 at the most");
		const std::vector<Fire> Ships{ { 11, 100.0, 0.0, 0.0, 1.0 }, { 12, 300.0, 0.0, 0.0, 1.0 }, { 13, 200.0, 0.0, 0.0, 1.0 }, { 14, 5000.0, 0.0, 0.0, 1.0 } };
		std::vector<size_t> Near = DeepSound::NearestFires(Ships, 0.0, 0.0, 0.0, 1000.0, 2, {});
		Check(Near == std::vector<size_t>({ 0, 2 }), "the two nearest");
		Near = DeepSound::NearestFires(Ships, 0.0, 0.0, 0.0, 1000.0, 8, {});
		Check(Near.size() == 3, "none past the family's reach");
		// (12 is 300 m off and heard, 13 at 260 m is not: 12 keeps its loop until another is a fifth nearer)
		const std::vector<Fire> Beside{ { 12, 300.0, 0.0, 0.0, 1.0 }, { 13, 260.0, 0.0, 0.0, 1.0 } };
		Check(DeepSound::NearestFires(Beside, 0.0, 0.0, 0.0, 1000.0, 1, { 12 }) == std::vector<size_t>({ 0 }), "one heard keeps its loop from one a little nearer");
		Check(DeepSound::NearestFires(Beside, 0.0, 0.0, 0.0, 1000.0, 1, {}) == std::vector<size_t>({ 1 }), "none heard yet: the nearer");
		Check(DeepSound::NearestFires(Beside, 100.0, 0.0, 0.0, 1000.0, 1, { 12 }) == std::vector<size_t>({ 1 }), "a fifth nearer takes it");
		Check(DeepSound::NearestFires(Beside, 0.0, 0.0, 0.0, 280.0, 2, { 12 }).size() == 2 && DeepSound::NearestFires(Beside, 0.0, 0.0, 0.0, 280.0, 2, {}).size() == 1, "one heard is let go only past the reach and a tenth");

		std::vector<Fire> City{ { 0, 0.0, 0.0, 5.0, 1.0 }, { 1, 300.0, 0.0, 5.0, 1.0 }, { 2, 2000.0, 0.0, 9.0, 1.0 }, { 3, 390.0, 0.0, 5.0, 1.0 }, { 4, 600.0, 0.0, 5.0, 1.0 } };
		std::vector<Fire> Groups = DeepSound::FiresTogether(City, 400.0);
		Check(Groups.size() == 3 && Groups[0].Number == 0 && Groups[0].Size == 3.0 && Close(Groups[0].X, 230.0) && Groups[1].Number == 2 && Groups[1].Z == 9.0 && Groups[2].Number == 4, "fires within 400 m of the first are one, at their middle");
		City.push_back({ 5, 10.0, 0.0, 5.0, 1.0 });
		Groups = DeepSound::FiresTogether(City, 400.0);
		Check(Groups.size() == 3 && Groups[0].Number == 0 && Groups[0].Size == 4.0, "the next one lit there makes it bigger, its number kept");
		const DeepSound::Blaze Near_ = DeepSound::ReadBlaze(Read(R"({"take":"t","within":1200})")), Wide = DeepSound::ReadBlaze(Read(R"({"take":"t"})"));
		Check(Near_.Reach(6000.0) == 1200.0 && Near_.Reach(800.0) == 800.0 && Wide.Reach(6000.0) == 6000.0, "a fire is heard no farther than its own within, where it names one");
	}

	void Rows()
	{
		Check(DeepSound::GunRow("ss") == "gun" && DeepSound::GunRow("mv") == "gun" && DeepSound::GunRow("bb") == "bb" && DeepSound::GunRow("cl") == "cl", "guns by the ship that fires");
		Check(!std::strcmp(DeepSound::ShellRow(406.0), "heavy") && !std::strcmp(DeepSound::ShellRow(280.0), "heavy") && !std::strcmp(DeepSound::ShellRow(203.0), "medium") && !std::strcmp(DeepSound::ShellRow(127.0), "light"), "shells by their calibre");
		Check(!std::strcmp(DeepSound::BombRow("dive", 500.0), "heavy") && !std::strcmp(DeepSound::BombRow("dive", 250.0), "bomb") && !std::strcmp(DeepSound::BombRow("level", 0.0), "bomb") && !std::strcmp(DeepSound::BombRow("torpedo", 0.0), "heavy"), "bombs by their weight, a torpedo heavy");
		DeepSound::Kit Kit;
		Check(!Kit.Of(Kit.Swap, "a") && !Kit.Struck("torpedo", 0.0) && !Kit.BlowUpFor("explode"), "an empty kit gives nothing");
		Kit.Read(Read(R"({"swap":{"a":{"takes":["x"]}},"guns":{"bb":{"takes":["g"],"big":true}},"hits":{"heavy":{"takes":["h"],"big":true,"within":70}},"blowUp":{"takes":["m"]},
			"duck":{"within":1234},"fires":{"take":"loop","most":2},"farBed":true,"beds":[{"name":"naval_guns_far_loop","gainDb":-11}]})"), true);
		Check(Kit.bOn && Kit.Of(Kit.Swap, "a") && !Kit.Of(Kit.Swap, "b") && Kit.Of(Kit.Guns, "bb"), "the sea's rows");
		Check(Kit.BigWithin(*Kit.Of(Kit.Guns, "bb")) == 1234.0 && Kit.BigWithin(*Kit.Of(Kit.Hits, "heavy")) == 70.0 && Kit.BigWithin(*Kit.Of(Kit.Swap, "a")) == 0.0, "a big moment within the row's own metres, else the duck's");
		Check(Kit.BlowUpFor("explode") && Kit.BlowUpFor("break") && !Kit.BlowUpFor("settle"), "a blast for the ends that show one");
		Check(Kit.ShipFires.Any() && Kit.ShipFires.Most == 2 && Kit.ShipFires.Family == "fire" && !Kit.CityFires.Any() && Kit.bFarBed && Kit.FarBedDb == -11.0, "the fires and the far bed");
		Check(Kit.Names() == std::vector<std::string>({ "g", "h", "loop", "m", "x" }), "every take named, once");
		Kit.bOn = false;
		Check(!Kit.Of(Kit.Swap, "a") && !Kit.Struck("torpedo", 0.0) && !Kit.BlowUpFor("explode"), "off, nothing though it is read");
		DeepSound::Kit Air;
		Air.Read(Read(R"({"shipHits":{"torpedo":{"takes":["t"]},"heavy":{"takes":["h"]}},"blowUp":{"takes":["m"],"ways":["settle"]},"cityFires":{"takes":["c","d"],"together":100}})"), false);
		Check(Air.Struck("torpedo", 0.0)->Takes[0] == "t" && Air.Struck("", 500.0)->Takes[0] == "h" && !Air.Struck("", 250.0), "the air's hits, a torpedo's own row first");
		Check(Air.BlowUpFor("settle") && !Air.BlowUpFor("explode") && Air.CityFires.Together == 100.0, "the ways a blast is heard for, as the mix says");

		DeepSound::Kit Sheds;
		Check(!Sheds.Shed("torpedo", 0.0), "an empty kit sheds nothing");
		Sheds.Read(Read(R"({"debris":{"_gap":2,"torpedo":{"takes":["t"],"after":3},"heavy":{"takes":["h"]},"blowUp":{"takes":["b"],"after":99}}})"), false);
		const DeepSound::Choice* Falls = Sheds.Shed(DeepSound::Kit::ShedBy("torpedo", 0.0), 10.0);
		Check(Falls && Falls->Takes[0] == "t" && Falls->After == 3.0, "a torpedo's debris, three seconds after it");
		Check(!Sheds.Shed("heavy", 11.9) && Sheds.Shed("blowUp", 11.9) && !Sheds.Shed("heavy", 13.8) && Sheds.Shed("heavy", 13.95), "one shower at a time, a blown up ship's always");
		Check(!Sheds.Shed(DeepSound::Kit::ShedBy("dive", 250.0), 30.0) && Sheds.Shed(DeepSound::Kit::ShedBy("dive", 500.0), 30.0), "debris by the bomb's weight; none where the mix has no row");
		Check(Sheds.Of(Sheds.Debris, "blowUp")->After == 20.0 && Sheds.Names() == std::vector<std::string>({ "b", "h", "t" }), "never later than 20 s, and its takes are named");
		Sheds.bOn = false;
		Check(!Sheds.Shed("torpedo", 99.0), "off, no debris");

		DeepSound::Timber Trees;
		Check(!Trees.Any() && !Trees.Due(1.0, 0.0, 0.0), "no land.trees: no tree is heard");
		Trees.Read(Read(R"({"takes":["t"],"heavy":["o"],"db":-3,"within":250,"gap":0.35})"));
		Check(Trees.Due(0.3, 100.0, 1.0)->Takes[0] == "t" && !Trees.Due(1.0, 100.0, 1.2) && Trees.Due(1.0, 100.0, 1.4)->Takes[0] == "o", "light and heavy trees, a gap between");
		Check(!Trees.Due(0.0, 10.0, 9.0) && !Trees.Due(1.0, 251.0, 9.0) && Trees.Due(1.0, 249.0, 9.0), "no bush, none too far");
		Check(DeepSound::Timber::Softer(1.0) == 0.0 && Close(DeepSound::Timber::Softer(0.5), -3.0), "a lighter tree is softer");
	}

	/** The ground battle's mixer played a made-up fight: every take as it was asked for, in words. */
	std::string Fight(const std::string& MixText, bool bTrees, const std::function<bool(const std::string&)>& Has, LandSound::Mixer& Mix)
	{
		std::string Error, Out;
		Check(Mix.Begin(MixText, 1944, Error), "the mixer reads the mix: " + Error);
		Mix.DeepDice.Has = Has;
		LandSound::Listener Ear;
		std::vector<LandSound::Take> Takes;
		for (int K = 0; K < 1500; ++K)
		{
			const double Now = K * 0.21;
			LandPlay::Noise N;
			N.T = Now;
			N.Kind = K % 3 == 0 ? LandPlay::NoiseKind::Shot : K % 11 == 0 ? LandPlay::NoiseKind::KnockedOut : LandPlay::NoiseKind::Landing;
			N.Weapon = K % 6 ? "gun" : "rifle";
			N.Size = K % 5 ? "field_gun" : "mortar";
			N.Army = K % 2 ? "GER" : "USA";
			N.At = N.From = LandPlay::Vec(20.0 + (K * 37) % 900, (K * 53) % 300, 0.0);
			N.To = LandPlay::Vec(0.0, 40.0, 0.0);
			const size_t Were = Takes.size();
			Mix.Hear(N, Now, Now, 1.0, Ear, Takes);
			if (bTrees) Mix.HearTree(0.2 + 0.1 * (K % 9), LandPlay::Vec(30.0, 10.0, 0.0), Now, 1.0, Ear, Takes);
			for (size_t I = Were; I < Takes.size(); ++I)
			{
				char Line[400];
				const LandSound::Take& T = Takes[I];
				std::snprintf(Line, sizeof(Line), "%d %s %s %s %.17g %.17g %.17g %.17g %.17g %.17g %.17g %d\n", K, T.Name.c_str(), T.Family.c_str(), T.Bus.c_str(), T.Delay, T.Db, T.Pitch, T.From, T.Cut, T.CutFade, T.FadeIn, T.bBig ? 1 : 0);
				Out += Line;
			}
		}
		return Out;
	}

	int Times(const std::string& Text, const std::string& Word)
	{
		int Many = 0;
		for (size_t At = Text.find(Word); At != std::string::npos; At = Text.find(Word, At + 1)) ++Many;
		return Many;
	}

	void OnTheGround(const std::string& Mix, const std::string& Deep)
	{
		std::string Laid, Error;
		// The mix written back by itself reads the same: the fight is the same to the last digit of the last roll.
		Check(DeepSound::LayOver(Mix, "{}", Laid, Error), "the game's mix, nothing over it");
		Check(Same(Read(Mix), Read(Laid)), "the game's mix written back reads the same");
		LandSound::Mixer Plain, Again, Without, With, Few;
		const std::string Today = Fight(Mix, false, nullptr, Plain);
		Check(Plain.DeepSwaps.empty() && !Plain.DeepTrees.Any() && Plain.DeepNames().empty(), "mix.json alone has no deep row");
		Check(Today == Fight(Mix, true, nullptr, Again) && Again.TreesHeard == 0, "without the deep mix a tree is silent and rolls nothing");
		Check(Today.size() > 100000 && Times(Today, "deep_") == 0, "today's fight has takes, none deep");

		Check(DeepSound::LayOver(Mix, Deep, Laid, Error), "the game's deep mix laid over it: " + Error);
		// No deep take in the game yet: every take is today's own, to the letter (the picks are on other dice).
		LandJson::Json Swap = Read(Deep), Only;
		Only.Kind = LandJson::Json::Type::Object;
		Only.Keys.push_back("land");
		Only.Values.emplace_back();
		Only.Values.back().Kind = LandJson::Json::Type::Object;
		Only.Values.back().Keys.push_back("swap");
		Only.Values.back().Values.push_back(Swap["land"]["swap"]);
		std::string OnlySwap, SwapLaid;
		DeepSound::Write(OnlySwap, Only);
		Check(DeepSound::LayOver(Mix, OnlySwap, SwapLaid, Error), "its land.swap alone laid over");
		Check(Today == Fight(SwapLaid, false, [](const std::string&) { return false; }, Without) && Without.Swapped == 0, "with none of the deep takes in the game, today's fight to the last digit");

		const std::string Deeper = Fight(Laid, true, nullptr, With);
		Check(With.Swapped > 0, "deep takes heard");
		Check((With.TreesHeard > 0) == With.DeepTrees.Any(), "trees heard when the deep mix has land.trees, and none without");
		for (const auto& Row : With.DeepSwaps)
		{
			// (a take whose row is in the game is never heard from its start any more: only a later piece of it)
			const std::string Word = " " + Row.first + " ";
			for (size_t At = Deeper.find(Word); At != std::string::npos; At = Deeper.find(Word, At + 1))
			{
				const size_t End = Deeper.find('\n', At);
				char Name[80] = "", FamilyOf[40] = "", Bus[40] = "";
				double Delay = 0.0, Db = 0.0, Pitch = 0.0, From = 0.0;
				std::sscanf(Deeper.substr(At, End - At).c_str(), " %79s %39s %39s %lf %lf %lf %lf", Name, FamilyOf, Bus, &Delay, &Db, &Pitch, &From);
				Check(From > 0.0, "still today's take from its start: " + Row.first);
			}
		}
		std::printf("the ground's fight: %d takes today, %d with the deep mix, %d of them deep, %d trees\n", Times(Today, "\n"), Times(Deeper, "\n"), With.Swapped, With.TreesHeard);

		// land.duck alone laid over: the same takes, the big moments at their own level, what starts under one near the ear
		// softer by closeDb at the most, and all of it given back after.
		LandSound::Mixer Dips;
		std::string DuckLaid;
		Check(DeepSound::LayOver(Mix, "{\"land\":{\"duck\":{\"within\":300,\"bedDb\":-9,\"closeDb\":-6,\"attackMs\":30,\"holdMs\":100,\"releaseMs\":300}}}", DuckLaid, Error), "a land.duck laid over");
		const std::string Dipped = Fight(DuckLaid, false, nullptr, Dips);
		std::istringstream Now(Today), Under(Dipped);
		std::string A, B;
		int Level = 0, Softer = 0, Wrong = 0;
		while (std::getline(Now, A))
		{
			double DbNow = 0.0, DbUnder = 0.0;
			int BigNow = 0, BigUnder = 0;
			char HeadNow[160] = "", HeadUnder[160] = "";
			const bool bRead = static_cast<bool>(std::getline(Under, B)) && std::sscanf(A.c_str(), "%159s %*s %*s %*s %*s %lf %*s %*s %*s %*s %*s %d", HeadNow, &DbNow, &BigNow) == 3
				&& std::sscanf(B.c_str(), "%159s %*s %*s %*s %*s %lf %*s %*s %*s %*s %*s %d", HeadUnder, &DbUnder, &BigUnder) == 3;
			const double Down = DbNow - DbUnder;
			if (!bRead || std::string(HeadNow) != HeadUnder || BigNow != BigUnder || Down < -1e-9 || Down > 6.0 + 1e-9 || (BigNow && Down > 1e-9)) ++Wrong;
			Down > 1e-9 ? ++Softer : ++Level;
		}
		Check(Wrong == 0 && !std::getline(Under, B), "land.duck: the same takes, none louder, none more than closeDb softer, a big moment never");
		Check(Softer > 20 && Level > 50, "land.duck: some give way and it is given back");
		std::printf("land.duck alone: %d takes softer, %d at their level\n", Softer, Level);
		Check(Plain.DeepDipCloseDb(1.0) == 0.0 && Dips.DeepDip.BedDb == -9.0, "no dip without land.duck");
		double Db = 0.0;
		std::string FamilyName = "fire";
		Check(Plain.DeepLoop("fire_loop", 3, Db, FamilyName) == "fire_loop" && Db == 0.0 && FamilyName == "fire", "a wreck's loop is today's without the deep mix");
	}

	void TheFiles(const std::string& Root, const std::string& Mix, const std::string& Deep, bool bSayTakes)
	{
		// Every row of the game's deep mix is one the code reads, names a family the mix has, and names takes.
		std::string Laid, Error;
		Check(DeepSound::LayOver(Mix, Deep, Laid, Error), "the two files, one over the other: " + Error);
		const LandJson::Json Over = Read(Deep), M = Read(Laid);
		const std::map<std::string, std::set<std::string>> Known{
			{ "sea", { "swap", "guns", "hits", "blowUp", "debris", "duck", "fires", "farBed", "farBedBattleDb", "beds" } },
			{ "air", { "swap", "shipHits", "blowUp", "debris", "duck", "shipFires", "cityFires" } },
			{ "land", { "swap", "trees", "duck", "depth" } } };
		std::set<std::string> Named;
		for (const auto& Battle : Known)
		{
			const LandJson::Json& Rows = Over[Battle.first];
			for (const std::string& Key : Rows.Keys)
			{
				if (Key[0] == '_' || Battle.second.count(Key) || M[Battle.first][Key].IsNull()) continue;
				// (a key mix.json itself has may be laid over too; one nobody reads is a slip of the pen)
				LandJson::Json Base = Read(Mix);
				Check(Base[Battle.first].Has(Key.c_str()), "nothing reads " + Battle.first + "." + Key);
			}
			std::vector<const DeepSound::Choice*> All;
			DeepSound::Kit Kit;
			DeepSound::Timber Trees;
			Kit.Read(M[Battle.first], Battle.first == "sea");
			if (Battle.first == "land")
			{
				Trees.Read(M["land"]["trees"]);
				All.push_back(&Trees.Light);
				All.push_back(&Trees.Heavy);
			}
			for (const auto* Table : { &Kit.Swap, &Kit.Guns, &Kit.Hits, &Kit.Debris })
				for (const auto& Row : *Table) All.push_back(&Row.second);
			for (const DeepSound::Choice* One : { &Kit.BlowUp, &Kit.ShipFires.Loops, &Kit.CityFires.Loops }) All.push_back(One);
			for (const DeepSound::Choice* One : All)
			{
				if (!One->Family.empty()) Check(M["distance"][One->Family]["silent"].IsNumber(), Battle.first + ": no distance family " + One->Family);
				for (const auto* List : { &One->Takes, &One->Far }) Named.insert(List->begin(), List->end());
				for (const std::string& Name : One->Takes) Check(!Kit.Swap.count(Name), Battle.first + ": a take that is itself swapped stands in for another: " + Name);
			}
			if (Kit.ShipFires.Any()) Check(M["distance"][Kit.ShipFires.Family]["silent"].IsNumber(), Battle.first + ": the ship fires' family");
			if (Kit.CityFires.Any()) Check(M["distance"][Kit.CityFires.Family]["silent"].IsNumber(), Battle.first + ": the city fires' family");
		}
		int Missing = 0;
		for (const std::string& Name : Named)
		{
			std::ifstream File(Root + "/Sounds/Real/" + Name + ".wav");
			if (File.good()) continue;
			++Missing;
			if (bSayTakes) std::printf("not in Sounds/Real: %s\n", Name.c_str());
		}
		std::printf("mix-deep.json: %d takes named, %d of them not in Sounds/Real (--takes says which; today's play in their place)\n", static_cast<int>(Named.size()), Missing);
	}
}

namespace
{
	/** The player's marks on the listening page, 26 December 2026: what he liked better as it was, and what he threw out. */
	void Marks(const std::string& Mix, const std::string& Deep)
	{
		std::string Laid, Error;
		Check(DeepSound::LayOver(Mix, Deep, Laid, Error), "the two files, one over the other: " + Error);
		const LandJson::Json M = Read(Laid);
		DeepSound::Kit Air, Sea;
		Air.Read(M["air"], false);
		Sea.Read(M["sea"], true);
		Check(!Air.Of(Air.Swap, "flak_burst_01") && !Air.Of(Air.Swap, "plane_explode"), "flak and a plane blown up: as they were");
		for (const char* Name : { "bomb_stick_01", "shell_impact_near", "shell_impact_near_02", "shell_impact_near_03", "shell_impact_far", "explosion_far_01", "explosion_far_02" })
		{
			const DeepSound::Choice* Row = Air.Of(Air.Swap, Name);
			Check(Row && !Air.Dice.Pick(*Row, 500.0).empty() && Air.Dice.Pick(*Row, 1850.0).empty(), std::string("bombs: deep from low down, as they were from the bombers: ") + Name);
		}
		Check(Air.CityFires.Reach(6000.0) == 1200.0, "a burning city is not heard from the bombers");
		Check(Air.Debris.empty() && Sea.Debris.empty(), "nothing is heard falling in the sea (\"sounds horrible like chewing\")");
		Check(Sea.BlowUp.Any() && Sea.Guns.count("bb") && Sea.ShipFires.Any(), "what he likes stays: the guns, the ship that blows up, the fires");
	}
}

int main(int Count, char** Words)
{
	const std::string Root = Count > 1 ? Words[1] : ".";
	const bool bSayTakes = Count > 2 && std::string(Words[2]) == "--takes";
	std::string Mix, Deep;
	if (!LandJson::ReadFile(Root + "/Content/Data/Sound/mix.json", Mix) || !LandJson::ReadFile(Root + "/Content/Data/Sound/mix-deep.json", Deep))
	{
		std::printf("FAILED: Content/Data/Sound/mix.json or mix-deep.json cannot be read\n");
		return 1;
	}
	Laying();
	Picking();
	Dipping();
	Burning();
	Rows();
	OnTheGround(Mix, Deep);
	TheFiles(Root, Mix, Deep, bSayTakes);
	Marks(Mix, Deep);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
