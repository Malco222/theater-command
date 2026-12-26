// The ships' alarms' cloud test (run.sh): Battle/ShipAlarm.h with the game's own mix-alarm.json, frame by frame as the sea
// and the air scenes ask it. Prints each check that fails and a line of what was tried.

#include "Battle/ShipAlarm.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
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
		F.Add(4, "UK", "mv", 360.0);
		F.Run(60.0);
		const std::vector<Heard> A = F.Alarms();
		Check(A.size() == 1, "one call to battle stations in a fight, not " + std::to_string(A.size()));
		if (!A.empty())
		{
			Check(A[0].What.Ship == 2 && A[0].What.Take == "ship_alarm_gong", "from the nearest ship (no submarine): " + A[0].What.Take);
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
		LandJson::Json NoRaid = Mix["shipAlarm"], Off_;
		std::string Error;
		Check(LandJson::Parse(R"({"alerts":{"planes":{"on":false}}})", Off_, Error), "reads");
		DeepSound::Lay(NoRaid, Off_);
		Fight Air(true, 5, &NoRaid);
		Air.Add(1, "USA", "cv", 9000.0);
		Air.Run(200.0);
		Air.Ships[0].Metres = 800.0;
		Air.Run(201.0);
		Check(Air.Alarms().size() == 1 && Air.Alarms()[0].What.Take == "ship_alarm_gong", "without the raid's own alarm an air battle's ships call as the ear reaches them, however long that took");
		Fight Raid(true);
		Raid.Add(1, "USA", "cv", 800.0);
		Raid.Run(100.0);
		Check(Raid.Alarms().empty(), "with it no gong");
		Raid.Ships[0].Planes = 3000.0;
		Raid.Run(130.0);
		Check(Raid.Alarms().size() == 1 && Raid.Alarms()[0].What.Take == "alert_planes" && Raid.Alarms()[0].At < 100.3, "the raid's alarm is their call, as the aircraft come near");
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
			Check(!A.empty() && A.front().What.Take == "ship_alarm_gong" && A.back().What.Take == "ship_alarm_siren", std::string("the same two on every nation's ships: ") + Nation);
			Check(F.Said("charge_cry", 44.5, 44.7), std::string("men cry out as it fades: ") + Nation);
			const bool bSpoken = F.Said("order", 40.0, 60.0) || F.Said("german", 40.0, 60.0) || F.Said("crew", 40.0, 60.0);
			Check(bSpoken == (std::string(Nation) == "USA" || std::string(Nation) == "UK" || std::string(Nation) == "GER"), std::string("words only in a tongue the pack has for her: ") + Nation);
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
		F.Watch.Struck(2, true, F.Now);
		F.Run(60.0);
		Check(F.Alarms().size() == 2, "another ship 20 s later: too soon after the first");
		F.Run(70.0);
		F.Watch.Struck(2, true, F.Now);
		F.Run(72.0);
		Check(F.Alarms().size() == 3 && F.Alarms().back().What.Ship == 2, "another ship after 35 s: hers");
		F.Run(110.0);
		F.Watch.Struck(1, true, F.Now);
		F.Run(115.0);
		Check(F.Alarms().size() == 3, "the same ship again within 90 s: not again");
		F.Run(125.0);
		F.Watch.Struck(1, true, F.Now);
		F.Run(128.0);
		Check(F.Alarms().size() == 4, "and once they are over she does");
	}

	std::string Told(const Fight& F, size_t K)
	{
		const std::vector<Heard> A = F.Alarms();
		return K < A.size() ? A[K].What.Take + " on " + std::to_string(A[K].What.Ship) + " at " + std::to_string(A[K].At) : std::string("nothing");
	}
	bool Is(const Fight& F, size_t K, const char* Take, int Ship, double From, double Till)
	{
		const std::vector<Heard> A = F.Alarms();
		return K < A.size() && A[K].What.Take == Take && A[K].What.Ship == Ship && A[K].At >= From && A[K].At <= Till;
	}

	/** Each danger alone: its own sound, the same on every nation's ships and either side's, once, and again when due. */
	void Dangers()
	{
		for (const char* Nation : { "USA", "UK", "GER", "JAP", "nowhere" })
		{
			const std::string Of = std::string(" (") + Nation + ")";
			auto Quiet = [Nation](Fight& F) { F.Add(1, Nation, "dd", 200.0); F.Run(30.0); };
			Fight Planes;
			Quiet(Planes);
			Planes.Ships[0].Planes = 4000.0;
			Planes.Run(40.0);
			Check(Planes.Alarms().size() == 1, "aircraft far off: nothing yet" + Of);
			Planes.Ships[0].Planes = 3400.0;
			Planes.Run(300.0);
			Check(Planes.Alarms().size() == 2 && Is(Planes, 1, "alert_planes", 1, 40.0, 40.3), "aircraft near: once, however long they stay: " + Told(Planes, 1) + Of);
			Planes.Run(345.0);
			Check(Planes.Alarms().size() == 3 && Is(Planes, 2, "alert_planes", 1, 339.9, 340.5), "and again after five minutes of them" + Of);
			Fight Sonar;
			Quiet(Sonar);
			Sonar.Watch.Found(1, Sonar.Now);
			Sonar.Run(60.0);
			Check(Sonar.Alarms().size() == 2 && Is(Sonar, 1, "alert_submarine", 1, 30.0, 30.3), "a boat found: the sonar: " + Told(Sonar, 1) + Of);
			Sonar.Watch.Found(1, Sonar.Now);
			Sonar.Run(119.0);
			Check(Sonar.Alarms().size() == 2, "found again within a minute and a half: not again" + Of);
			Sonar.Run(140.0);
			Sonar.Watch.Found(1, Sonar.Now);
			Sonar.Run(142.0);
			Check(Sonar.Alarms().size() == 3, "found again later: again" + Of);
			Fight Torpedo;
			Quiet(Torpedo);
			Torpedo.Ships[0].Torpedo = 30.0;
			Torpedo.Ships[0].FaintTorpedo = 20.0;
			Torpedo.Run(40.0);
			Check(Torpedo.Alarms().size() == 1, "a torpedo half a minute off, one with no track 20 s off: not seen yet" + Of);
			Torpedo.Ships[0].Torpedo = 24.0;
			Torpedo.Run(70.0);
			Check(Torpedo.Alarms().size() == 2 && Is(Torpedo, 1, "alert_torpedo", 1, 40.0, 40.3), "a torpedo running at her: the klaxon: " + Told(Torpedo, 1) + Of);
			Torpedo.Ships[0].Torpedo = ShipAlarm::Never;
			Torpedo.Run(110.0);
			Torpedo.Ships[0].FaintTorpedo = 7.0;
			Torpedo.Run(112.0);
			Check(Torpedo.Alarms().size() == 3, "one with no track: at the last moment" + Of);
			Fight Fire;
			Quiet(Fire);
			Fire.Ships[0].bFire = true;
			Fire.Run(35.0);
			Fire.Ships[0].bFire = false;
			Fire.Run(36.0);
			Fire.Ships[0].bFire = true;
			Fire.Run(44.5);
			Check(Fire.Alarms().size() == 1, "a fire soon out: nothing" + Of);
			Fire.Run(1000.0);
			Check(Fire.Alarms().size() == 2 && Is(Fire, 1, "alert_fire", 1, 44.9, 45.6), "a fire that has taken hold: the bell, once a ship: " + Told(Fire, 1) + Of);
			Fight Sinks;
			Quiet(Sinks);
			Sinks.Ships[0].bSinking = true;
			Sinks.Ships[0].bFire = true;
			Sinks.Ships[0].Planes = 500.0;
			Sinks.Ships[0].Torpedo = 5.0;
			Sinks.Run(50.0);
			Check(Sinks.Alarms().size() == 2 && Is(Sinks, 1, "alert_abandon", 1, 32.9, 33.4), "she is going down: the order to leave her, and no other alarm: " + Told(Sinks, 1) + Of);
			Sinks.Ships[0].Down = 0.41;
			Sinks.Ships[0].bUp = false;
			Sinks.Run(50.5);
			auto Groans = [](const Fight& F) { int Out = 0; for (const Heard& One : F.Began) Out += One.What.bHull && One.What.Family == "sea_hull" && One.What.Take.rfind("hull_groan_", 0) == 0; return Out; };
			Check(Groans(Sinks) == 1, "well down: her hull groans" + Of);
			Sinks.Run(120.0);
			Check(Groans(Sinks) == 1, "not again at once" + Of);
			Sinks.Run(130.0);
			Check(Groans(Sinks) == 2, "and again after a while" + Of);
			Sinks.Ships[0].Down = 0.95;
			Sinks.Run(200.0);
			Check(Groans(Sinks) == 2 && Sinks.Alarms().size() == 2, "all but under: no more" + Of);
		}
	}

	/** One at a time; which goes first. */
	void Together()
	{
		Fight All;
		All.Add(1, "USA", "dd", 200.0);
		All.Ships[0].Planes = 1000.0;
		All.Ships[0].bFire = true;
		All.Watch.Found(1, 0.0);
		All.Run(4.0);
		Check(Is(All, 0, "ship_alarm_gong", 1, 0.9, 1.1), "battle stations come first: " + Told(All, 0));
		All.Run(200.0);
		const std::vector<Heard> A = All.Alarms();
		Check(A.size() == 3 && Is(All, 1, "alert_planes", 1, 15.9, 17.0) && Is(All, 2, "alert_fire", 1, 37.0, 39.5), "then the aircraft, then the fire, each after the last has ended; the find is long stale: " + Told(All, 1) + ", " + Told(All, 2));
		Check(All.Hushed.empty(), "and none is cut short");

		Fight Cut;
		Cut.Add(1, "USA", "dd", 300.0);
		Cut.Add(2, "UK", "ca", 500.0);
		Cut.Run(30.0);
		Cut.Ships[0].Planes = 900.0;
		Cut.Run(33.0);
		Cut.Ships[1].Torpedo = 20.0;
		Cut.Run(34.0);
		Check(Is(Cut, 2, "alert_torpedo", 2, 33.0, 33.3) && Cut.Hushed.size() == 1 && Cut.Hushed[0].second == 1, "a torpedo's cuts the raid's short, on another ship too: " + Told(Cut, 2));
		Cut.Watch.Struck(1, true, Cut.Now);
		Cut.Run(36.5);
		Check(Cut.Alarms().size() == 3 && Cut.Hushed.size() == 1, "a hit on another ship does not cut that warning");
		Cut.Ships[1].Torpedo = ShipAlarm::Never;
		Cut.Watch.Struck(2, true, Cut.Now);
		Cut.Run(39.0);
		Check(Is(Cut, 3, "ship_alarm_siren", 2, 38.1, 38.4), "her own does: " + Told(Cut, 3));

		Fight Hurt;
		Hurt.Add(1, "GER", "ca", 200.0);
		Hurt.Run(30.0);
		Hurt.Watch.Struck(1, true, Hurt.Now);
		Hurt.Ships[0].bSinking = true;
		Hurt.Ships[0].bFire = true;
		Hurt.Run(80.0);
		Check(Hurt.Alarms().size() == 3 && Is(Hurt, 1, "ship_alarm_siren", 1, 31.6, 31.9) && Is(Hurt, 2, "alert_abandon", 1, 40.0, 43.0), "a blow that sinks her: the siren, her men, then the order to leave her: " + Told(Hurt, 2));
		int Groans = 0;
		for (const Heard& One : Hurt.Began) Groans += One.What.bHull;
		Check(Groans == 1, "going down 45 s and still high in the water, she groans too");

		Fight Torn;
		Torn.Add(1, "GER", "ca", 200.0);
		Torn.Run(30.0);
		Torn.Watch.Lost(1);
		Torn.Ships[0].bSinking = true;
		Torn.Ships[0].bFire = true;
		Torn.Ships[0].Down = 0.5;
		Torn.Run(40.0);
		Check(Torn.Alarms().size() == 1 && Torn.Began.back().What.bHull, "one that blew up rings nothing; her steel is still heard");
		Torn.Ships[0].bUp = false;
		Torn.Run(41.0);
		Check(Torn.Hushed.empty(), "and no Hush takes that away");

		// (a groan waiting or sounding is no part of an alarm: neither holds the next one up nor is dropped with one)
		Fight Two;
		Two.Add(1, "GER", "ca", 200.0);
		Two.Add(2, "GER", "ca", 400.0);
		Two.Run(30.0);
		Two.Ships[0].bSinking = true;
		Two.Ships[0].bUp = false;
		Two.Ships[0].Down = 0.5;
		Two.Ships[1].Torpedo = 10.0;
		Two.Run(30.5);
		Check(Two.Alarms().size() == 2 && Two.Began.size() >= 3, "a groan lies under another ship's alarm");

		Fight Far;
		Far.Add(1, "USA", "dd", 5000.0);
		Far.Run(30.0);
		Far.Ships[0].Planes = 100.0;
		Far.Ships[0].Torpedo = 5.0;
		Far.Ships[0].bFire = true;
		Far.Watch.Found(1, Far.Now);
		Far.Run(100.0);
		Check(Far.Began.empty(), "out of hearing: nothing");
		Fight Boat;
		Boat.Add(1, "GER", "ss", 100.0);
		Boat.Run(30.0);
		Boat.Ships[0].Planes = 100.0;
		Boat.Ships[0].bFire = true;
		Boat.Ships[0].Torpedo = 5.0;
		Boat.Run(60.0);
		Boat.Ships[0].bSinking = true;
		Boat.Ships[0].Down = 0.5;
		Boat.Run(100.0);
		Check(Boat.Began.empty(), "a submarine sounds none of these: her klaxon is her dive's");
		Fight Merchant;
		Merchant.Add(1, "UK", "mv", 100.0);
		Merchant.Run(50.0);
		Merchant.Watch.Found(1, Merchant.Now);
		Merchant.Ships[0].Torpedo = 20.0;
		Merchant.Run(52.0);
		Merchant.Ships[0].bSinking = true;
		Merchant.Run(70.0);
		Check(Merchant.Alarms().size() == 3 && Is(Merchant, 0, "ship_alarm_gong", 1, 1.0, 1.3) && Is(Merchant, 1, "alert_torpedo", 1, 50.0, 50.3) && Is(Merchant, 2, "alert_abandon", 1, 55.0, 58.0),
			"a merchant ship, with no warship near: the gong, the torpedo and the order to leave her, no sonar: " + Told(Merchant, 1));
		Fight Struck;
		Struck.Add(1, "UK", "mv", 100.0);
		Struck.Run(20.0);
		Struck.Watch.Struck(1, true, Struck.Now);
		Struck.Run(40.0);
		Check(Struck.Alarms().size() == 2 && Is(Struck, 1, "ship_alarm_siren", 1, 20.0, 23.0), "a merchant ship struck by a torpedo sounds the siren: " + Told(Struck, 1));

		Fight Late;
		Late.Add(1, "UK", "mv", 1000.0); // (near enough to be warned of a torpedo by, too far for the call)
		Late.Add(2, "UK", "ca", 5000.0);
		Late.Run(5.0);
		Late.Ships[0].Torpedo = 10.0;
		Late.Run(20.0);
		Late.Ships[1].Metres = 200.0;
		Late.Run(44.0);
		Check(Late.Alarms().size() == 1 && Is(Late, 0, "alert_torpedo", 1, 5.0, 5.3), "no call to battle stations once a danger has been told: " + Told(Late, 1));

		// (however thick the dangers come, never two alarms at once, and quiet between them)
		uint64_t Dice = 12345;
		auto Roll = [&Dice]() { Dice = Dice * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(Dice >> 33) / 2147483648.0; };
		Fight Wild;
		for (int K = 1; K <= 12; ++K) Wild.Add(K, K % 2 ? "USA" : "JAP", K % 3 ? "dd" : "bb", 100.0 + 60.0 * K);
		while (Wild.Now < 600.0)
		{
			ShipAlarm::Ship& One = Wild.Ships[static_cast<size_t>(Roll() * 12.0) % 12];
			const double What = Roll();
			if (What < 0.2) One.Planes = Roll() < 0.5 ? 800.0 : ShipAlarm::Never;
			else if (What < 0.4) One.Torpedo = Roll() < 0.3 ? 15.0 : ShipAlarm::Never;
			else if (What < 0.6) One.bFire = Roll() < 0.5;
			else if (What < 0.75) Wild.Watch.Struck(One.Key, Roll() < 0.4, Wild.Now);
			else if (What < 0.95) Wild.Watch.Found(One.Key, Wild.Now);
			else if (Roll() < 0.3) One.bSinking = true;
			Wild.Run(Wild.Now + 1.0);
		}
		const std::map<std::string, double> Long = { { "ship_alarm_general", 7.8 }, { "ship_alarm_gong", 9.0 }, { "ship_alarm_siren", 6.0 }, { "alert_planes", 13.8 }, { "alert_submarine", 15.7 }, { "alert_torpedo", 4.7 }, { "alert_fire", 10.5 }, { "alert_abandon", 12.6 } };
		const std::vector<Heard> W = Wild.Alarms();
		std::set<std::string> Kinds;
		double Rang = 0.0;
		int Over = 0;
		for (size_t K = 0; K < W.size(); ++K)
		{
			Kinds.insert(W[K].What.Take);
			double Ends = W[K].At + Long.at(W[K].What.Take);
			for (const std::pair<double, int>& H : Wild.Hushed)
				if (H.first >= W[K].At && H.first < Ends && H.second == W[K].What.Ship) Ends = H.first;
			if (K + 1 < W.size() && W[K + 1].At < Ends - 0.05) ++Over;
			Rang += Ends - W[K].At;
		}
		Check(Over == 0, "ten wild minutes: never two alarms at once, not " + std::to_string(Over) + " times");
		Check(Kinds.size() == 7, "and all seven are heard in them: " + std::to_string(Kinds.size()));
		std::printf("ten wild minutes, 12 ships near the ear: %d alarms, ringing %.0f%% of the time\n", static_cast<int>(W.size()), Rang / 6.0);
	}

	void Tracks()
	{
		using ShipAlarm::Mover;
		using ShipAlarm::Never;
		using ShipAlarm::RunsAtHer;
		const Mover Still{ 0.0, 0.0, 0.0, 0.0 };
		Check(Near(RunsAtHer({ 0.0, -500.0, 0.0, 20.0 }, Still, 120.0, 60.0), 25.0), "straight at her: 500 m at 20 m/s, 25 s");
		Check(Near(RunsAtHer({ 110.0, -500.0, 0.0, 20.0 }, Still, 120.0, 60.0), 25.0), "110 m ahead of her middle: close enough to fear");
		Check(RunsAtHer({ 130.0, -500.0, 0.0, 20.0 }, Still, 120.0, 60.0) >= Never, "130 m: wide");
		Check(RunsAtHer({ 0.0, 100.0, 0.0, 20.0 }, Still, 120.0, 60.0) >= Never, "past her and running on: nothing");
		Check(RunsAtHer({ 0.0, -500.0, 0.0, 20.0 }, { 0.0, 0.0, 15.0, 0.0 }, 120.0, 60.0) >= Never, "she steams clear of it");
		Check(Near(RunsAtHer({ 375.0, -500.0, 0.0, 20.0 }, { 0.0, 0.0, 15.0, 0.0 }, 120.0, 60.0), 25.0), "laid ahead of her as she steams: at her");
		Check(RunsAtHer(Still, Still, 120.0, 60.0) >= Never, "neither moving: nothing");
	}

	/** What a frame costs the scene: a quiet sea is looked over five times a second, not sixty. */
	void Cheap()
	{
		ShipAlarm::Watch Watch;
		Watch.Read(Mix["shipAlarm"], false);
		std::vector<ShipAlarm::Cue> Play;
		std::vector<int> Hush;
		std::vector<ShipAlarm::Ship> Ships(1);
		Ships[0].Nation = "USA";
		Ships[0].Class = "ca";
		Ships[0].Metres = 5000.0;
		int Looked = 0;
		for (int K = 0; K < 6000; ++K)
		{
			const double Now = K / 60.0;
			if (!Watch.Looks(Now)) continue;
			if (K >= 3000) ++Looked;
			Watch.Frame(Now, Ships, Play, Hush);
		}
		Check(Looked >= 200 && Looked <= 252, "a quiet sea: five looks a second: " + std::to_string(Looked) + " in 50 s");
		Check(Watch.Has("torpedo") && Watch.Has("hull") && !Watch.Has("stations"), "it knows which dangers have a sound");
	}

	/** Brian's stamps: one word in the file leaves a sound out, and nothing else changes. */
	void Dropped()
	{
		for (const char* Kind : { "torpedo", "abandon", "planes", "submarine", "fire", "hull" })
		{
			LandJson::Json Block = Mix["shipAlarm"], No;
			std::string Error;
			Check(LandJson::Parse("{\"alerts\":{\"" + std::string(Kind) + "\":{\"on\":false}}}", No, Error), "reads");
			DeepSound::Lay(Block, No);
			ShipAlarm::Watch Without, With;
			Without.Read(Block, false);
			With.Read(Mix["shipAlarm"], false);
			Check(!Without.Has(Kind) && With.Has(Kind) && Without.Names().size() + (std::string(Kind) == "hull" ? 2 : 1) == With.Names().size(), std::string("on: false leaves out: ") + Kind);
		}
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
		Check(New == std::set<std::string>{ "sea_alarm", "sea_hull", "sea_voices" }, "it adds three families and changes none");
		Check(Mix["distance"]["voices"]["silent"].Num() == Was["distance"]["voices"]["silent"].Num() && Mix["variety"]["pitchPercent"]["mg"].Num() == Was["variety"]["pitchPercent"]["mg"].Num(), "the field's own stay");
		ShipAlarm::Watch Watch;
		Watch.Read(Mix["shipAlarm"], false);
		Check(Watch.bOn && Watch.Names().size() >= 6, "the file has its alarms: " + std::to_string(Watch.Names().size()) + " takes");
		int Missing = 0;
		for (const std::string& Name : Watch.Names())
			if (!std::ifstream(Root + "/Sounds/Real/" + Name + ".wav").good())
			{
				++Missing;
				if (bTakes) std::printf("  not in Sounds/Real: %s\n", Name.c_str());
			}
		std::printf("%d of its %d takes are not in Sounds/Real%s\n", Missing, static_cast<int>(Watch.Names().size()), Missing && !bTakes ? " (--takes lists them)" : "");
	}

	/** What the player dropped on the listening page (26 December) is not heard, what he kept is, and a battle opens with
	 * the alarm he picked there. */
	void Marks()
	{
		Fight F;
		F.Add(1, "USA", "ca", 100.0);
		F.Add(2, "UK", "dd", 150.0);
		F.Run(20.0);
		Check(F.Began.size() == 2 && F.Began[0].What.Take == "ship_alarm_general" && F.Began[0].What.bAlarm && F.Began[0].What.Ship == 1 && Near(F.Began[0].At, 1.0), "a battle opens with the alarm he picked");
		Check(F.Began.size() == 2 && F.Began[1].What.Take == "ship_call_stations_us" && F.Began[1].What.Family == "sea_alarm" && F.Began[1].What.Ship == 1 && Near(F.Began[1].At, 7.55), "then the Navy's call over the same loudspeakers, once the alarm has rung");
		// (the row "seaopening": BEGIN rings it over 15 s of men running to their guns, and both are over by its end)
		Check(!F.Began.empty() && F.Began.back().At + 4.6 < 15.0, "all of it inside the opening's 15 seconds");
		for (const char* Nation : { "UK", "GER", "JAP", "ITA", "SOV", "FRA" })
		{
			Fight G;
			G.Add(1, Nation, "ca", 100.0);
			G.Run(20.0);
			Check(!G.Began.empty() && G.Began[0].What.Take == "ship_alarm_general" && G.Alarms().size() == 1, std::string("the same alarm on every nation's ships: ") + Nation);
			for (const Heard& One : G.Began) Check(One.What.Take != "ship_call_stations_us", std::string("the American call on American ships alone: ") + Nation);
			const std::string Tongue = std::string(Nation) == "UK" ? "order_" : std::string(Nation) == "GER" ? "german_" : "";
			Check(G.Began.size() == (Tongue.empty() ? 1u : 3u), std::string("her own men's shouts, or none: ") + Nation);
			for (size_t K = 1; K < G.Began.size(); ++K) Check(G.Began[K].What.Take.rfind(Tongue, 0) == 0, "in her own tongue: " + G.Began[K].What.Take);
		}
		F.Watch.Struck(1, true, F.Now);
		F.Watch.Found(2, F.Now);
		F.Run(60.0);
		Check(F.Began.size() == 2 && F.Hushed.empty() && !F.Watch.Busy(), "no siren after a heavy hit, no sonar");
		for (const std::string& Name : F.Watch.Names())
			Check(Name != "ship_alarm_gong" && Name != "ship_alarm_siren" && Name != "alert_submarine" && Name != "order_english_11" && Name.rfind("crew_", 0) != 0, "not even loaded: " + Name);
		for (const char* Kept : { "torpedo", "fire", "abandon", "hull", "planes" }) Check(F.Watch.Has(Kept), std::string("he kept: ") + Kept);
		F.Ships[0].Torpedo = 20.0;
		F.Run(62.0);
		Check(F.Alarms().size() == 2 && F.Alarms()[1].What.Take == "alert_torpedo", "a torpedo's klaxon rings");
	}
}

int main(int Many, char** Words)
{
	if (Many < 2) return 2;
	Files(Words[1], Many > 2 && !std::strcmp(Words[2], "--takes"));
	Marks();
	LandJson::Json Whole;
	std::string Error;
	Check(LandJson::Parse(File(std::string(Words[1]) + "/Tools/ship_alarm/all-on.json"), Whole, Error), "the test's stand-in reads: " + Error);
	DeepSound::Lay(Mix, Whole);
	Opening();
	Hits();
	Dangers();
	Together();
	Tracks();
	Cheap();
	Dropped();
	Ends();
	Weights();
	Off();
	std::printf("ship alarms: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
