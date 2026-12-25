// A ship's light guns heard (run.sh): Battle/ShipGunSound.h by itself with the game's own numbers, and with --battles the
// recorded sea battles whose ships fire at aircraft, played through the game's own show and heard from beside one ship.

#include "Battle/SeaFeed.h"
#include "Battle/ShipGunSound.h"

#include <cmath>
#include <cstdio>
#include <fstream>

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

	struct Heard
	{
		double At = 0.0;
		ShipGunSound::Cue What;
	};

	/** A listener thirty times a second: what fires is told each frame, as the scenes tell it. */
	struct Deck
	{
		struct Stream { int Key, Slot; double Mv, Metres; };
		ShipGunSound::Guns Guns;
		std::vector<Stream> Firing;
		std::vector<Heard> Played;
		std::vector<std::pair<double, int>> Hushed;
		double Now = 0.0, Faster = 1.0;

		explicit Deck(const LandJson::Json& Block) { Guns.Read(Block); }

		void Run(double Till)
		{
			for (; Now < Till; Now += 1.0 / 30.0)
			{
				for (const Stream& One : Firing) Guns.Fire(One.Key, One.Slot, One.Mv, One.Metres, 0.0, 0.0, One.Metres, Now, Faster);
				std::vector<ShipGunSound::Cue> Play;
				std::vector<int> Hush;
				Guns.Frame(Now, Play, Hush);
				for (ShipGunSound::Cue& Cue : Play) Played.push_back({ Now, std::move(Cue) });
				for (const int One : Hush) Hushed.push_back({ Now, One });
			}
		}

		void Cease(int Key)
		{
			for (size_t K = 0; K < Firing.size(); ++K)
				if (Firing[K].Key == Key) Firing.erase(Firing.begin() + static_cast<long>(K--));
			Guns.Stop(Key, Now);
		}

		bool AllLike(const std::string& Of) const
		{
			for (const Heard& One : Played)
				if (One.What.Take.rfind(Of, 0) != 0) return false;
			return !Played.empty();
		}
	};

	/** Every light gun the navies' ships carry, by the year: a 20 mm has the 20 mm's takes, a 25 mm the 25 mm's, the bigger ones,
	 * the American 1.1-inch among them as in the effects kit, the 40 mm's. */
	void EveryNavy(const LandJson::Json& Block)
	{
		std::set<std::string> Seen;
		for (const char* Nation : { "USA", "JAP", "UK", "GER", "ITA", "SOV", "FRA", "SWE" })
			for (const char* Class : { "bb", "cv", "ca", "dd", "ss", "ag" })
				for (int Year = 1939; Year <= 1946; ++Year)
					for (const ShipGuns::Mount& M : ShipGuns::BatteryOf(Nation, Class, Year, 6).Mounts)
					{
						const int Slot = M.Gun->bHeavy ? 3 : ShipGuns::KindSlot(M.Gun->Kind);
						if ((Slot != 1 && Slot != 2) || !Seen.insert(std::string(Nation) + " " + M.Gun->Name).second) continue;
						Deck One(Block);
						One.Firing = { { ShipGuns::StreamKey(1, 0), Slot, M.Gun->Mv, 100.0 } };
						One.Run(0.2);
						Check(One.AllLike(M.Gun->Mm < 22.0 ? "ship_aa20_0" : M.Gun->Mm < 26.0 ? "ship_aa25_0" : "ship_aa40_0"), std::string(Nation) + " " + M.Gun->Name + " heard as another gun");
					}
		Check(Seen.size() > 15, "the navies' light guns: " + std::to_string(Seen.size()));
		std::printf("%d kinds of light gun aboard the navies' ships, each heard by its size\n", static_cast<int>(Seen.size()));
	}

	bool Near(double A, double B, double By = 0.05) { return std::abs(A - B) <= By; }

	void Alone(const LandJson::Json& Block)
	{
		const int Ship = ShipGuns::StreamKey(3, 0), Second = ShipGuns::StreamKey(3, 1);
		Deck One(Block);
		Check(One.Guns.bOn && One.Guns.Plays(1) && One.Guns.Plays(2) && !One.Guns.Plays(0) && !One.Guns.Plays(3), "20 to 40 mm have takes of their own, a heavy machine gun and a heavy gun have not");
		One.Firing = { { Ship, 2, 881.0, 100.0 } };
		One.Run(20.0);
		Check(One.AllLike("ship_aa40_0"), "a 40 mm near the ear plays its near takes");
		Check(One.Played.size() >= 6 && One.Played.size() <= 11 && Near(One.Played[0].At, 0.0), "from its first round, a take every 2 to 3 seconds: " + std::to_string(One.Played.size()));
		for (size_t K = 1; K < One.Played.size(); ++K)
		{
			Check(One.Played[K].What.Take != One.Played[K - 1].What.Take, "never the take just heard");
			const double Part = Block["part"][One.Played[K - 1].What.Take.c_str()].Num(0.0);
			Check(Part > 1.0 && Near(One.Played[K].At - One.Played[K - 1].At, Part, 0.07), "the next begins as the last one's firing ends: " + One.Played[K - 1].What.Take);
		}
		Check(One.Hushed.empty(), "nothing cut while it fires");
		// (a second mount of the same guns fires on as the first stops: one battery, no break)
		One.Firing.push_back({ Second, 2, 881.0, 100.0 });
		One.Run(21.0);
		One.Cease(Ship);
		One.Run(25.0);
		Check(One.Hushed.empty(), "a battery is silent only with its last mount");
		const size_t Many = One.Played.size();
		One.Cease(Second);
		One.Run(35.0);
		Check(One.Hushed.size() == 1 && Near(One.Hushed[0].first, 25.2, 0.08) && One.Hushed[0].second == ShipGuns::HeardKey(Ship, 2), "and is let go once, as it stops");
		Check(One.Played.size() == Many, "nothing begun after that");

		Deck Broken(Block);
		Broken.Firing = { { Ship, 1, 900.0, 60.0 } };
		Broken.Run(2.0);
		Broken.Cease(Ship);
		Broken.Run(2.1);
		Broken.Firing = { { Second, 1, 900.0, 60.0 } };
		Broken.Run(6.0);
		Check(Broken.Hushed.empty() && Broken.AllLike("ship_aa25_0"), "a tenth of a second between two mounts is no end; 25 mm takes");

		Deck Fast(Block);
		Fast.Firing = { { Ship, 1, 830.0, 60.0 } };
		Fast.Run(8.0);
		Check(Fast.AllLike("ship_aa20_0"), "a 20 mm by its rounds' speed");

		Deck Lost(Block);
		Lost.Firing = { { Ship, 2, 881.0, 100.0 } };
		Lost.Run(3.0);
		Lost.Firing.clear(); // (never told to stop)
		Lost.Run(10.0);
		Check(Lost.Hushed.size() == 1 && Lost.Hushed[0].first < 4.4, "a gun that ends without a word is let go within a second and a half");
	}

	void FarOff(const LandJson::Json& Block)
	{
		const int Ship = ShipGuns::StreamKey(4, 0);
		Deck Far(Block);
		Far.Firing = { { Ship, 2, 881.0, 1372.0 } };
		Far.Run(5.0);
		Far.Cease(Ship);
		Far.Run(20.0);
		Check(Far.AllLike("ship_aa40_far_"), "past farFrom the far takes");
		Check(!Far.Played.empty() && Near(Far.Played[0].At, 4.0) && Far.Hushed.size() == 1 && Near(Far.Hushed[0].first, 9.2, 0.08), "heard its way over the water later, its end too");
		Deck Quick(Block);
		Quick.Faster = 4.0;
		Quick.Firing = { { Ship, 2, 881.0, 1372.0 } };
		Quick.Run(5.0);
		Check(!Quick.Played.empty() && Near(Quick.Played[0].At, 1.0), "sooner where the battle runs faster");
		Deck Out(Block);
		Out.Firing = { { Ship, 2, 881.0, 9000.0 } };
		Out.Run(30.0);
		Check(Out.Played.empty(), "nothing out of hearing");
	}

	void Fleet(const LandJson::Json& Block)
	{
		Deck All(Block);
		for (int K = 0; K < 16; ++K) All.Firing.push_back({ ShipGuns::StreamKey(K, 0), 2, 881.0, 100.0 + 200.0 * K });
		All.Run(30.0);
		std::set<int> Who;
		double Nearest = -99.0, Farthest = 0.0;
		for (const Heard& One : All.Played)
		{
			Who.insert(One.What.Battery);
			if (One.What.Battery == ShipGuns::HeardKey(ShipGuns::StreamKey(0, 0), 2)) Nearest = One.What.Db;
			if (One.What.Battery == ShipGuns::HeardKey(ShipGuns::StreamKey(1, 0), 2)) Farthest = One.What.Db;
		}
		Check(Who.size() == static_cast<size_t>(Block["most"].Int(0)), "of sixteen ships firing the nearest are heard: " + std::to_string(Who.size()));
		Check(Near(Nearest, 0.0) && Near(Farthest, -Block["softer"].Num(0.0)), "the nearest at its full level, the next a little under it");
	}

	void Off(LandJson::Json Block)
	{
		for (size_t K = 0; K < Block.Keys.size(); ++K)
			if (Block.Keys[K] == "on") Block.Values[K].Flag = false;
		Deck None(Block);
		None.Firing = { { ShipGuns::StreamKey(1, 0), 2, 881.0, 100.0 } };
		Check(!None.Guns.bOn && !None.Guns.Plays(2) && None.Guns.Names().empty(), "off: today's take plays, and no recording is fetched");
		None.Guns.Read(LandJson::Json());
		Check(!None.Guns.bOn, "no block at all: off");
	}

	/** The battle at Path heard from 120 m beside the first ship to fire guns of kind Slot; false: none did. */
	bool Battle(const std::string& Path, const LandJson::Json& Block, int Slot)
	{
		std::string Text, Error;
		SeaFeed::Recording Rec;
		if (!LandJson::ReadFile(Path, Text) || !SeaFeed::ReadRecording(Text, Rec, Error) || Rec.Views.size() < 2)
		{
			Check(false, Path + " reads: " + Error);
			return false;
		}
		SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
		Show.SetField(Rec.Board);
		Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const SeaFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
		};
		TakeNext();
		TakeNext();
		const double From = Rec.Views.front().Head.T, To = Rec.Views.back().Head.T;
		ShipGunSound::Guns Guns;
		Guns.Read(Block);
		std::map<int, double> Till;
		std::map<std::string, int> Of;
		std::set<int> Streams;
		double EarX = 0.0, EarY = 0.0, Fired = 0.0, Busy = 0.0, MostDb = 0.0;
		bool bPlaced = false;
		int Told = 0, Begun = 0, Cut = 0, Together = 0;
		for (double T = From; T <= To; T += 1.0 / 30.0)
		{
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			Show.Effects.clear();
			Show.Advance(T);
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind == SeaShow::FxKind::Gun && Guns.Plays(ShipGuns::KindSlot(E.What)))
				{
					if (!bPlaced && ShipGuns::KindSlot(E.What) == Slot) { EarX = E.At.X + 120.0; EarY = E.At.Y; bPlaced = true; }
					Guns.Fire(E.Key, ShipGuns::KindSlot(E.What), E.Mv, E.At.X, E.At.Y, E.At.Z, bPlaced ? std::hypot(E.At.X - EarX, E.At.Y - EarY, 30.0) : 1e6, T, 1.0);
					Streams.insert(E.Key);
					++Told;
				}
				if (E.Kind == SeaShow::FxKind::GunStop)
				{
					Guns.Stop(E.Key, T);
					Streams.erase(E.Key);
				}
			}
			std::vector<ShipGunSound::Cue> Play;
			std::vector<int> Hush;
			Guns.Frame(T, Play, Hush);
			Cut += static_cast<int>(Hush.size());
			for (const int One : Hush) Till.erase(One);
			for (const ShipGunSound::Cue& Cue : Play)
			{
				Check(!Till.count(Cue.Battery) || T >= Till[Cue.Battery] - 0.05, Path + ": two takes of one battery fire at once");
				Till[Cue.Battery] = T + Block["part"][Cue.Take.c_str()].Num(2.0);
				++Of[Cue.Take.substr(0, 9)];
				MostDb = std::min(MostDb, Cue.Db);
				++Begun;
			}
			int Now = 0;
			for (const auto& One : Till) Now += One.second > T;
			Together = std::max(Together, Now);
			if (!Streams.empty()) Fired += 1.0 / 30.0;
			if (Now) Busy += 1.0 / 30.0;
		}
		if (!bPlaced) return false;
		std::printf("%s: light guns fire %.0f s, heard %.0f s from beside a ship with %s mm: %d takes begun, %d let go, at most %d at once:", Path.substr(Path.find_last_of('/') + 1).c_str(), Fired, Busy, Slot == 2 ? "40" : "20 or 25", Begun, Cut, Together);
		for (const auto& One : Of) std::printf(" %s %d", One.first.c_str(), One.second);
		std::printf("\n");
		Check(Told > 0 && Begun > 0 && Together <= Block["most"].Int(0) + 2, Path + ": the guns that fire are heard, a few at a time");
		Check(Of.count(Slot == 2 ? "ship_aa40" : "ship_aa25") + (Slot == 1 ? Of.count("ship_aa20") : 0) > 0, Path + ": her own guns' takes among them");
		return true;
	}
}

int main(int Count, char** Words)
{
	const std::string Root = Count > 1 ? Words[1] : ".";
	std::string Mix, Deep, Whole, Error;
	LandJson::Json M;
	if (!LandJson::ReadFile(Root + "/Content/Data/Sound/mix.json", Mix) || !LandJson::ReadFile(Root + "/Content/Data/Sound/mix-deep.json", Deep)
		|| !DeepSound::LayOver(Mix, Deep, Whole, Error) || !LandJson::Parse(Whole, M, Error))
	{
		std::printf("FAILED: the mix cannot be read (%s)\n", Error.c_str());
		return 1;
	}
	LandJson::Json Block = M["shipLightGuns"];
	std::printf("shipLightGuns is %s in mix-deep.json\n", Block["on"].Truth(false) ? "on" : "off");
	for (size_t K = 0; K < Block.Keys.size(); ++K)
		if (Block.Keys[K] == "on") Block.Values[K].Flag = true;
	Check(M["distance"][Block["family"].Str("").c_str()]["silent"].Num(0.0) == Block["reach"].Num(-1.0), "its distance family, silent where its reach ends");
	ShipGunSound::Guns All;
	All.Read(Block);
	int Missing = 0;
	for (const std::string& Name : All.Names())
	{
		Check(Block["part"][Name.c_str()].Num(0.0) >= 1.0, "a part for " + Name);
		Missing += !std::ifstream(Root + "/Sounds/Real/" + Name + ".wav").good();
	}
	std::printf("%d takes named, %d of them not in Sounds/Real\n", static_cast<int>(All.Names().size()), Missing);
	EveryNavy(Block);
	Alone(Block);
	FarOff(Block);
	Fleet(Block);
	Off(Block);
	bool bAny = Count <= 2;
	for (int K = 2; K < Count; ++K)
		for (const int Slot : { 1, 2 }) bAny = Battle(Words[K], Block, Slot) || bAny;
	Check(bAny, "a recorded battle in which light guns fire");
	std::printf("ships' light guns: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
