// The ships' alarms' cloud test (run.sh): Battle/ShipAlarm.h with the game's own mix-alarm.json, frame by frame as the sea
// and the air scenes ask it. Prints each check that fails and a line of what was tried.

#include "Battle/ShipAlarm.h"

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

	std::string File(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Out;
		Out << In.rdbuf();
		return Out.str();
	}

	LandJson::Json Mix;

	struct Heard
	{
		double At = 0.0;
		ShipAlarm::Cue What;
	};

	/** A fight played at 30 frames a second: its ships, moved by whoever tests, and all that was begun or cut short. */
	struct Fight
	{
		ShipAlarm::Watch Watch;
		std::vector<ShipAlarm::Ship> Ships;
		std::vector<Heard> Began;
		std::vector<std::pair<double, int>> Hushed;
		double Now = 0.0;

		explicit Fight(bool bAir = false, uint64_t Seed = 5, const LandJson::Json* Block = nullptr)
		{
			Watch.Read(Block ? *Block : Mix["shipAlarm"], bAir);
			Watch.Dice.Seed(Seed);
		}
		void Add(int Key, const std::string& Nation, const std::string& Class, double Metres)
		{
			ShipAlarm::Ship One;
			One.Key = Key;
			One.Nation = Nation;
			One.Class = Class;
			One.Metres = Metres;
			Ships.push_back(One);
		}
		void Run(double Till)
		{
			for (; Now < Till; Now += 1.0 / 30.0)
			{
				std::vector<ShipAlarm::Cue> Play;
				std::vector<int> Hush;
				Watch.Frame(Now, Ships, Play, Hush);
				for (const ShipAlarm::Cue& One : Play) Began.push_back({ Now, One });
				for (const int One : Hush) Hushed.push_back({ Now, One });
			}
		}
		std::vector<Heard> Alarms() const
		{
			std::vector<Heard> Out;
			for (const Heard& One : Began)
				if (One.What.bAlarm) Out.push_back(One);
			return Out;
		}
		bool Said(const std::string& Part, double From, double Till) const
		{
			for (const Heard& One : Began)
				if (!One.What.bAlarm && One.At >= From && One.At <= Till && One.What.Take.find(Part) != std::string::npos) return true;
			return false;
		}
	};

	bool Near(double A, double B) { return std::abs(A - B) < 0.05; }

	void Opening()
	{
		Fight F;
		F.Add(1, "GER", "bb", 700.0);
		F.Add(2, "USA", "ca", 300.0);
		F.Add(3, "USA", "ss", 40.0);
		F.Add(4, "UK", "mv", 60.0);
		F.Run(60.0);
		const std::vector<Heard> A = F.Alarms();
		Check(A.size() == 1, "one call to battle stations in a fight, not " + std::to_string(A.size()));
		if (!A.empty())
		{
			Check(A[0].What.Ship == 2 && A[0].What.Take == "ship_alarm_gong", "from the nearest warship (no submarine, no merchant), her navy's own: " + A[0].What.Take);
			Check(Near(A[0].At, 1.0) && A[0].What.Family == "sea_alarm" && A[0].What.Db == -4.0, "a second in, in the alarms' family, at its level");
		}
		Check(F.Said("order_english_11", 4.0, 4.4) && F.Said("order_english_11", 7.2, 7.6), "her men answer it");
		Check(F.Hushed.empty() && !F.Watch.Busy(), "it plays out, and nothing is left to watch");

		Fight Far;
		Far.Add(1, "USA", "ca", 5000.0);
		Far.Run(40.0);
		Check(Far.Alarms().empty() && Far.Watch.Busy(), "nobody near: no call yet");
		Far.Ships[0].Metres = 200.0;
		Far.Run(42.0);
		Check(Far.Alarms().size() == 1, "the ear comes near within the opening: the call");
		Fight Late;
		Late.Add(1, "USA", "ca", 5000.0);
		Late.Run(60.0);
		Late.Ships[0].Metres = 200.0;
		Late.Run(80.0);
		Check(Late.Alarms().empty() && !Late.Watch.Busy(), "past the opening: no call in the middle of a sea fight");
		Fight Air(true);
		Air.Add(1, "USA", "cv", 9000.0);
		Air.Run(200.0);
		Air.Ships[0].Metres = 800.0;
		Air.Run(201.0);
		Check(Air.Alarms().size() == 1, "an air battle's ships call as the aircraft reach them, however long that took");
		Fight Struck;
		Struck.Add(1, "USA", "ca", 5000.0);
		Struck.Run(5.0);
		Struck.Watch.Struck(1, false, Struck.Now);
		Struck.Ships[0].Metres = 100.0;
		Struck.Run(30.0);
		Check(Struck.Alarms().empty(), "after the first hit the call is over");
	}

	void Hits()
	{
		for (const char* Nation : { "USA", "UK", "GER", "JAP", "SOV", "ITA", "nowhere" })
		{
			Fight F;
			F.Add(7, Nation, "ca", 120.0);
			F.Run(20.0);
			const size_t Before = F.Began.size();
			F.Watch.Struck(7, false, F.Now);
			F.Run(40.0);
			Check(F.Began.size() == Before, std::string("a small hit sets off nothing: ") + Nation);
			F.Watch.Struck(7, true, F.Now);
			F.Watch.Struck(7, true, F.Now);
			F.Run(60.0);
			const std::vector<Heard> A = F.Alarms();
			Check(A.size() == 2 && Near(A.back().At, 41.7), std::string("a heavy one, told twice, sounds one alarm 1.7 s after it: ") + Nation);
			const std::string Want = std::string(Nation) == "USA" ? "ship_alarm_siren" : std::string(Nation) == "UK" ? "ship_alarm_rattler_hit" : "ship_alarm_bell_hit";
			Check(!A.empty() && A.back().What.Take == Want, std::string("her navy's own: ") + Nation + " " + (A.empty() ? "" : A.back().What.Take));
			Check(F.Said("charge_cry", 44.5, 44.7), std::string("men cry out as it fades: ") + Nation);
			const bool bSpoken = F.Said("order", 40.0, 60.0) || F.Said("german", 40.0, 60.0) || F.Said("crew", 40.0, 60.0);
			Check(bSpoken == (Want != "ship_alarm_bell_hit" || std::string(Nation) == "GER"), std::string("words only in a tongue the pack has for her: ") + Nation);
			for (const Heard& One : F.Began)
				Check(One.What.bAlarm ? One.What.Family == "sea_alarm" : One.What.Family == "sea_voices", "each in its own family");
		}
		Fight F;
		F.Add(1, "UK", "bb", 200.0);
		F.Add(2, "GER", "bb", 400.0);
		F.Add(3, "USA", "dd", 3000.0);
		F.Run(20.0);
		F.Watch.Struck(3, true, F.Now);
		F.Run(30.0);
		Check(F.Alarms().size() == 1, "one struck out of hearing: nothing");
		F.Watch.Struck(2, true, F.Now);
		F.Watch.Struck(1, true, F.Now);
		F.Run(50.0);
		Check(F.Alarms().size() == 2 && F.Alarms().back().What.Ship == 1, "two struck together: the nearer sounds, not both");
		F.Watch.Struck(1, true, F.Now);
		F.Run(60.0);
		Check(F.Alarms().size() == 2, "the same ship again within 45 s: not again");
		F.Watch.Struck(2, true, F.Now);
		F.Run(62.0);
		Check(F.Alarms().size() == 3 && F.Alarms().back().What.Ship == 2, "another ship after 14 s: hers");
		F.Run(100.0);
		F.Watch.Struck(1, true, F.Now);
		F.Run(103.0);
		Check(F.Alarms().size() == 4, "and the first again once the 45 s are over");
	}

	void Ends()
	{
		Fight F;
		F.Add(1, "USA", "ca", 100.0);
		F.Add(2, "USA", "ca", 100.0);
		F.Run(4.6);
		const double Blow = F.Now; // (a frame or so past 4.6)
		F.Watch.Struck(2, true, Blow);
		F.Run(8.0);
		Check(F.Hushed.size() == 1 && F.Hushed[0].second == 1 && Near(F.Hushed[0].first, Blow + 1.7), "a ship struck while another calls to stations: the call stops for her alarm");
		Check(F.Alarms().size() == 2 && !F.Said("order_english_11", 7.2, 7.6), "and the shout that belonged to it is not heard");
		F.Watch.Lost(2);
		const size_t Then = F.Began.size();
		F.Run(20.0);
		Check(F.Hushed.size() == 2 && F.Hushed[1].second == 2 && F.Began.size() == Then, "a ship that blows up falls silent, her men too");
		F.Watch.Struck(2, true, F.Now);
		F.Run(70.0);
		Check(F.Alarms().size() == 2, "and never sounds again");
		Fight Quick;
		Quick.Add(1, "UK", "bb", 100.0);
		Quick.Run(20.0);
		Quick.Watch.Struck(1, true, Quick.Now);
		Quick.Watch.Lost(1);
		Quick.Run(40.0);
		Check(Quick.Alarms().size() == 1, "one that blows up at the blow sounds nothing");
		Fight Under;
		Under.Add(1, "GER", "dd", 100.0);
		Under.Run(20.0);
		Under.Watch.Struck(1, true, Under.Now);
		Under.Run(23.0);
		Under.Ships[0].bUp = false;
		Under.Run(40.0);
		Check(Under.Hushed.size() == 1 && !Under.Said("german", 24.0, 40.0), "one that goes under takes her alarm with her");
	}

	void Weights()
	{
		using ShipAlarm::HeavyBlow;
		Check(HeavyBlow("torpedo", 0.0, "bb") && HeavyBlow("torpedo", 0.0, "dd"), "a torpedo is heavy for any ship");
		Check(HeavyBlow("shell", 381.0, "bb") && !HeavyBlow("shell", 203.0, "ca") && HeavyBlow("shell", 203.0, "dd") && !HeavyBlow("shell", 127.0, "dd"), "a shell by its calibre and her class");
		Check(HeavyBlow("bomb", 454.0, "bb") && !HeavyBlow("bomb", 250.0, "bb") && HeavyBlow("bomb", 250.0, "cv") && HeavyBlow("bomb", 250.0, "dd") && !HeavyBlow("bomb", 60.0, "dd"), "a bomb by its weight and her class");
		Check(!HeavyBlow("bomb", 0.0, "dd") && !HeavyBlow("", 900.0, "dd"), "one not known is not");
	}

	void Off()
	{
		ShipAlarm::Watch Watch;
		std::vector<ShipAlarm::Cue> Play;
		std::vector<int> Hush;
		Watch.Struck(1, true, 0.0);
		Watch.Lost(1);
		ShipAlarm::Ship One;
		One.Nation = "USA";
		One.Class = "ca";
		Watch.Frame(5.0, { One }, Play, Hush);
		Check(!Watch.bOn && !Watch.Busy() && Play.empty() && Hush.empty() && Watch.Names().empty(), "the row off: nothing, ever");
		Watch.Read(LandJson::Json(), false);
		Check(!Watch.bOn, "a mix without the block: off");
		// (Brian's other answer, "only after a heavy hit", is one word in the file)
		LandJson::Json Block = Mix["shipAlarm"], No;
		std::string Error;
		Check(LandJson::Parse(R"({"stations":{"on":false}})", No, Error), "reads");
		DeepSound::Lay(Block, No);
		Fight F(false, 5, &Block);
		F.Add(1, "USA", "ca", 100.0);
		F.Run(10.0);
		Check(F.Began.empty() && !F.Watch.Busy(), "stations off: a quiet opening");
		F.Watch.Struck(1, true, F.Now);
		F.Run(20.0);
		Check(F.Alarms().size() == 1, "and an alarm after a hit all the same");
		// (a game without the recordings: silent, no shouting over nothing)
		Fight Bare;
		Bare.Watch.Dice.Has = [](const std::string& Name) { return Name.find("ship_alarm") == std::string::npos; };
		Bare.Add(1, "USA", "ca", 100.0);
		Bare.Run(20.0);
		Bare.Watch.Struck(1, true, Bare.Now);
		Bare.Run(40.0);
		Check(Bare.Began.empty() && !Bare.Watch.Busy(), "a game without the recordings: silent");
	}

	void Files(const std::string& Root, bool bTakes)
	{
		const std::string Folder = Root + "/Content/Data/Sound/";
		std::string Whole, Deep, Error;
		const std::string Base = File(Folder + "mix.json"), Alarm = File(Folder + "mix-alarm.json");
		Check(DeepSound::LayOver(Base, Alarm, Whole, Error), "mix-alarm.json lies over mix.json: " + Error);
		Check(LandJson::Parse(Whole, Mix, Error), "and reads: " + Error);
		Check(DeepSound::LayOver(Base, File(Folder + "mix-deep.json"), Deep, Error) && DeepSound::LayOver(Deep, Alarm, Deep, Error), "and over the deep mix too: " + Error);
		LandJson::Json Was, Both;
		Check(LandJson::Parse(Base, Was, Error) && LandJson::Parse(Deep, Both, Error), "both read");
		Check(Both["sea"]["guns"].IsObject() && Both["shipAlarm"].IsObject(), "each keeps what is its own");
		std::set<std::string> New;
		for (const std::string& Name : Mix["distance"].Keys)
			if (!Was["distance"].Has(Name.c_str())) New.insert(Name);
		Check(New == std::set<std::string>{ "sea_alarm", "sea_voices" }, "it adds two families and changes none");
		Check(Mix["distance"]["voices"]["silent"].Num() == Was["distance"]["voices"]["silent"].Num() && Mix["variety"]["pitchPercent"]["mg"].Num() == Was["variety"]["pitchPercent"]["mg"].Num(), "the field's own stay");
		ShipAlarm::Watch Watch;
		Watch.Read(Mix["shipAlarm"], false);
		Check(Watch.bOn && Watch.Names().size() >= 18, "the file has its navies: " + std::to_string(Watch.Names().size()) + " takes");
		int Missing = 0;
		for (const std::string& Name : Watch.Names())
			if (!std::ifstream(Root + "/Sounds/Real/" + Name + ".wav").good())
			{
				++Missing;
				if (bTakes) std::printf("  not in Sounds/Real: %s\n", Name.c_str());
			}
		std::printf("%d of its %d takes are not in Sounds/Real%s\n", Missing, static_cast<int>(Watch.Names().size()), Missing && !bTakes ? " (--takes lists them)" : "");
	}
}

int main(int Many, char** Words)
{
	if (Many < 2) return 2;
	Files(Words[1], Many > 2 && !std::strcmp(Words[2], "--takes"));
	Opening();
	Hits();
	Ends();
	Weights();
	Off();
	std::printf("ship alarms: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
