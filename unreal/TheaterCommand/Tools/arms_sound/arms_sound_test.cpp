// The arms' cloud test (run.sh): Battle/ArmsSound.h by itself, and Content/Data/Sound/mix-arms.json as the game lays it,
// over mix.json and over mix.json with mix-deep.json. Prints each check that fails and a line of what was tried.

#include "Battle/ArmsSound.h"
#include "Battle/LandSound.h"

#include <cstdio>
#include <fstream>
#include <set>

namespace
{
	using LandJson::Json;

	int Checks = 0, Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("FAILED: %s\n", What.c_str());
	}

	Json Read(const std::string& Text)
	{
		Json Out;
		std::string Error;
		Check(LandJson::Parse(Text, Out, Error), "reads: " + Text.substr(0, 60) + " (" + Error + ")");
		return Out;
	}

	bool Ours(const std::string& Name) { return Name.rfind("arms_", 0) == 0; }

	/** Every name of ours anywhere under J, a list's entry, a word by itself or a field's name; notes left out. */
	void NamesUnder(const Json& J, std::set<std::string>& Out)
	{
		if (J.IsString() && Ours(J.Text)) Out.insert(J.Text);
		for (const Json& One : J.Items) NamesUnder(One, Out);
		for (size_t K = 0; K < J.Keys.size(); ++K)
		{
			if (J.Keys[K].empty() || J.Keys[K][0] == '_') continue;
			if (Ours(J.Keys[K])) Out.insert(J.Keys[K]);
			NamesUnder(J.Values[K], Out);
		}
	}

	void TheAir(const Json& Today, const Json& With)
	{
		ArmsSound::Air Off;
		Off.Read(Today);
		Check(!Off.bOn && Off.Takes.empty() && !Off.Collide.Any(), "today's mix: the row's block is not there");
		Check(Off.Next(7) == 7 && Off.Next(7) == 7 && Off.Next(3) == 3, "off: today's pick of a take, whatever it is");
		Check(!Off.Crashes("struck", 100.0) && !Off.Crashes("collide", 100.0), "off: a collision makes no sound, as today");

		ArmsSound::Air On;
		On.Read(With);
		Check(On.bOn && On.Next(7) == 0 && On.Next(7) == 1 && On.Next(7) == 2, "on: the takes in turn");
		Check(On.Crashes("struck", 0.0) && On.Crashes("collide", 0.0), "either of the two aircraft is a crash");
		for (const char* Way : { "", "explode", "burn", "spin", "dive", "wing", "Struck" }) Check(!On.Crashes(Way, 0.0), std::string("no crash for another way down: ") + Way);
		On.CollidedAt = 10.0;
		Check(!On.Crashes("collide", 10.0) && !On.Crashes("collide", 10.9) && On.Crashes("collide", 11.0), "the pair is heard once");
		Check(On.Collide.Takes.size() >= 2 && !On.Collide.Far.empty() && On.Collide.bBig, "a crash has takes near and far and is a big moment");
		const std::string Family = On.Collide.Family.empty() ? "aircraft" : On.Collide.Family;
		const double Silent = With["distance"][Family.c_str()]["silent"].Num(0.0);
		Check(Silent > On.Collide.FarFrom, "a crash's far takes begin inside its family's reach (" + Family + ")");

		// (every list of the aircraft's guns is ours, and the next take is another one until a list has gone round)
		const Json& Guns = With["air"]["gunsByCalibre"];
		const std::vector<std::pair<std::string, std::vector<std::string>>> Lists{
			{ "a fighter's .50s", DeepSound::NamesOf(Guns["heavy"]["wing"]) }, { "a turret's .50s", DeepSound::NamesOf(Guns["heavy"]["turret"]) },
			{ "a waist gunner's .50", DeepSound::NamesOf(Guns["heavy"]["handHeld"]) }, { "a cannon", DeepSound::NamesOf(Guns["cannon"]["take"]) },
			{ "a fighter's rifle-calibre guns", DeepSound::NamesOf(Guns["rifle"]["takes"]) }, { "a gunner's rifle-calibre gun", DeepSound::NamesOf(Guns["handHeldRifle"]["takes"]) },
			{ "a round striking an aircraft", DeepSound::NamesOf(With["air"]["roundsHit"]["takes"]) } };
		const std::set<std::string> Fetched(On.Takes.begin(), On.Takes.end());
		for (const auto& List : Lists)
		{
			Check(List.second.size() >= 3, List.first + ": three takes or more");
			for (const std::string& Name : List.second) Check(Ours(Name) && Fetched.count(Name), List.first + ": a take of ours, fetched as the battle opens: " + Name);
			Check(2520 % static_cast<int>(List.second.size()) == 0, List.first + ": the roll for a take falls on each as often"); // (AirBattle.cpp, 2519)
		}
		// (each .50 take's own stretch, and none longer than the pause to its next would leave silent)
		for (const char* Kind : { "wing", "turret", "handHeld" })
			for (const std::string& Name : DeepSound::NamesOf(Guns["heavy"][Kind]))
			{
				const Json& Part = Guns["heavy"]["partByTake"][Name.c_str()];
				Check(Part.At(0).IsNumber() && Part.At(1).Num() > Part.At(0).Num() + 0.3, "its stretch of firing: " + Name);
			}
	}

	struct Burst
	{
		const char* Army;
		const char* Role;
		const char* Mount;
		int Rounds;
		double PerSecond;
	};

	/** What Battle/LandPlay asks for: the infantry's section guns, a tank's guns and the support teams' (each army's own
	 * rates and rounds a burst), and the longest burst of each. */
	const std::vector<Burst>& Bursts()
	{
		static const std::vector<Burst> All{
			{ "GER", "mg", "", 8, 20.0 }, { "GER", "hmg", "", 10, 20.0 }, { "USA", "mg", "", 4, 8.0 }, { "USA", "hmg", "", 6, 8.0 }, { "SOV", "mg", "", 6, 10.0 }, { "SOV", "hmg", "", 8, 10.0 },
			{ "UK", "mg", "", 5, 8.0 }, { "FRA", "mg", "", 5, 8.0 }, { "JAP", "mg", "", 5, 8.0 }, { "ITA", "mg", "", 5, 8.0 }, { "CHN", "mg", "", 5, 8.0 },
			{ "GER", "tank", "coax", 9, 15.0 }, { "USA", "tank", "coax", 6, 8.0 }, { "USA", "tank", "roof_mg", 7, 9.0 }, { "SOV", "tank", "coax", 7, 10.0 }, { "UK", "tank", "coax", 7, 13.0 }, { "FRA", "tank", "coax", 7, 9.0 }, { "ITA", "tank", "hull_mg", 7, 9.0 },
			{ "GER", "hmg", "HmgMG42", 18, 20.0 }, { "GER", "hmg", "HmgMG34", 13, 15.0 }, { "USA", "hmg", "HmgM1919", 7, 8.0 }, { "USA", "hmg", "HmgM1917", 7, 8.0 }, { "UK", "hmg", "HmgVickers", 6, 8.0 },
			{ "SOV", "hmg", "HmgMaxim", 8, 10.0 }, { "JAP", "hmg", "HmgType92", 6, 7.5 }, { "FRA", "hmg", "HmgHotchkiss", 6, 7.5 }, { "ITA", "hmg", "HmgBreda37", 6, 7.5 } };
		return All;
	}

	void OnTheGround(const std::string& Mix, const std::string& Name)
	{
		LandSound::Mixer Mixer;
		std::string Error;
		Check(Mixer.Begin(Mix, 1944, Error), Name + ": the mixer reads the mix: " + Error);
		const Json M = Read(Mix);
		const Json& Parts = M["land"]["mgClose"]["parts"];
		LandSound::Listener Ear;
		double Now = 0.0;
		int Heard = 0;
		std::map<std::string, std::set<std::string>> Used;
		for (const Burst& B : Bursts())
		{
			const std::string Who = std::string(B.Army) + " " + B.Role + " " + B.Mount;
			for (int K = 0; K < 40; ++K)
			{
				Now += 3.0; // (each by itself: nothing to crowd it out)
				LandPlay::Noise N;
				N.T = Now;
				N.Weapon = "mg";
				N.Army = B.Army;
				N.Role = B.Role;
				N.Mount = B.Mount;
				N.Rounds = B.Rounds;
				N.PerSecond = B.PerSecond;
				N.At = N.From = LandPlay::Vec(60.0, 20.0, 1.0);
				N.To = LandPlay::Vec(60.0, 400.0, 1.0);
				std::vector<LandSound::Take> Takes;
				Mixer.Hear(N, Now, Now, 1.0, Ear, Takes);
				const LandSound::Take* Gun = nullptr;
				for (const LandSound::Take& T : Takes)
					if (!Gun && Parts.Has(T.Name.c_str())) Gun = &T;
				if (!Gun)
				{
					Check(false, Name + ": " + Who + " is not heard, or by a take with no stretch of firing");
					continue;
				}
				++Heard;
				Used[Who].insert(Gun->Name);
				Check(Ours(Gun->Name), Name + ": " + Who + " fires a take of ours, not " + Gun->Name);
				const double A = Parts[Gun->Name.c_str()].At(0).Num(), Z = Parts[Gun->Name.c_str()].At(1).Num(), Want = B.Rounds / B.PerSecond;
				// (a machine gun section with no gun of its own named takes its army's list, where a light gun's shorter take may
				// come up: it then fires a round fewer and rings out, never one more)
				const double Short = std::string(B.Role) == "hmg" && !*B.Mount ? 1.5 / B.PerSecond : 0.0;
				Check(Z - A >= Want - Short - 1e-9, Name + ": " + Who + ": the take outlasts the burst, so that it can be cut to its rounds: " + Gun->Name);
				Check(Gun->Cut <= 0.0 ? Z - A <= Want + 0.5 / B.PerSecond : Gun->From + Gun->Cut + Gun->CutFade <= A + Want + 1e-6, Name + ": " + Who + ": no round heard past the burst's last: " + Gun->Name);
			}
		}
		for (const auto& One : Used) Check(One.second.size() > 1 || One.first == "SOV hmg HmgMaxim" || *One.second.begin() == "arms_maxim_01", Name + ": more than one take for " + One.first);
		// (rifles: each army's own, never one twice running)
		for (const char* Army : { "GER", "POL", "CHN", "UK", "CAN", "AUS", "USA", "SOV", "JAP", "FRA", "ITA", "FIN", "HUN" })
		{
			std::set<std::string> All;
			for (int K = 0; K < 60; ++K)
			{
				Now += 2.0;
				LandPlay::Noise N;
				N.T = Now;
				N.Weapon = "rifle";
				N.Army = Army;
				N.Role = "rifle";
				N.At = N.From = LandPlay::Vec(60.0, 20.0, 1.0);
				N.To = LandPlay::Vec(60.0, 400.0, 1.0);
				std::vector<LandSound::Take> Takes;
				Mixer.Hear(N, Now, Now, 1.0, Ear, Takes);
				for (const LandSound::Take& T : Takes)
					if (T.Name.rfind("arms_crack", 0) != 0 && Ours(T.Name)) All.insert(T.Name);
			}
			Check(All.size() >= 3, Name + ": three rifle takes or more for " + Army);
		}
		std::printf("%s: %d bursts of %d kinds of machine gun, each by a take that outlasts it\n", Name.c_str(), Heard, static_cast<int>(Bursts().size()));
	}

	void TheFile(const std::string& Root, const Json& Today, const Json& Arms, bool bSayTakes)
	{
		// Every field of the file is one mix.json has too, but for the few this row brings (Battle/ArmsSound.h reads them).
		const std::set<std::string> New{ "air.collide", "air.gunsByCalibre.inTurn", "air.gunsByCalibre.cannon.take", "byNation.mg.USA", "byNation.mg.CAN", "byNation.mg.AUS" };
		std::function<void(const Json&, const Json&, const std::string&)> Walk = [&](const Json& Mine, const Json& Theirs, const std::string& At)
		{
			for (size_t K = 0; K < Mine.Keys.size(); ++K)
			{
				const std::string& Key = Mine.Keys[K];
				const std::string Here = At.empty() ? Key : At + "." + Key;
				if (Key[0] == '_' || Ours(Key) || New.count(Here)) continue;
				Check(Theirs.Has(Key.c_str()), "nothing in mix.json is called " + Here);
				if (Mine.Values[K].IsObject()) Walk(Mine.Values[K], Theirs[Key.c_str()], Here);
			}
		};
		Walk(Arms, Today, "");
		// (an army that has guns of its own today keeps them its own)
		// (submachine guns are today's: the player liked the old ones better, 26 December 2026)
		Check(!Arms["byNation"].Has("smg") && !Arms["land"].Has("smgCue"), "submachine guns as they were");
		for (const char* List : { "rifle", "mg" })
			for (const std::string& Army : Today["byNation"][List].Keys)
				if (Army[0] != '_') Check(Arms["byNation"][List].Has(Army.c_str()) || Arms["byNation"][List].Has("*"), std::string("byNation.") + List + " has no row for " + Army);

		std::set<std::string> Named;
		NamesUnder(Arms, Named);
		Check(Named.size() > 60, "the file names its takes");
		int Missing = 0;
		for (const std::string& Take : Named)
		{
			std::ifstream File(Root + "/Sounds/Real/" + Take + ".wav");
			if (File.good()) continue;
			++Missing;
			if (bSayTakes) std::printf("not in Sounds/Real: %s\n", Take.c_str());
		}
		std::printf("mix-arms.json: %d takes named, %d of them not in Sounds/Real (--takes says which; the row needs them all)\n", static_cast<int>(Named.size()), Missing);
	}
}

int main(int Count, char** Words)
{
	const std::string Root = Count > 1 ? Words[1] : ".";
	const bool bSayTakes = Count > 2 && std::string(Words[2]) == "--takes";
	std::string Mix, Deep, Arms, Alarm, Error;
	for (const auto& One : { std::pair<const char*, std::string*>{ "mix.json", &Mix }, { "mix-deep.json", &Deep }, { "mix-arms.json", &Arms }, { "mix-alarm.json", &Alarm } })
	{
		if (LandJson::ReadFile(Root + "/Content/Data/Sound/" + One.first, *One.second)) continue;
		std::printf("FAILED: Content/Data/Sound/%s cannot be read\n", One.first);
		return 1;
	}
	std::string WithArms, WithDeep, WithAll;
	Check(DeepSound::LayOver(Mix, Arms, WithArms, Error), "mix-arms.json over mix.json: " + Error);
	Check(DeepSound::LayOver(Mix, Deep, WithDeep, Error) && DeepSound::LayOver(WithDeep, Arms, WithAll, Error) && DeepSound::LayOver(WithAll, Alarm, WithAll, Error), "all four, as the game lays them: " + Error);
	TheAir(Read(Mix), Read(WithArms));
	TheAir(Read(WithDeep), Read(WithAll));
	OnTheGround(WithArms, "over today's mix");
	OnTheGround(WithAll, "over the deep mix, the alarms on top");
	TheFile(Root, Read(Mix), Read(Arms), bSayTakes);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
