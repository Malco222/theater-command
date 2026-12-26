// The ships' alarms over the recorded sea battles (run.sh): each battle is played through the game's own show, and
// Battle/SeaAlarm.h tells Battle/ShipAlarm.h what the game tells it, heard from beside several of its ships at once.
// Prints, for each battle, how often each alarm sounded an ear and how much of the time one rang; holds that no two sound
// at once and that each was sounded for a danger that was there.

#include "Battle/SeaAlarm.h"
#include "Battle/SeaFeed.h"

#include <chrono>
#include <cstdio>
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

	const std::map<std::string, double> Long = { { "ship_alarm_general", 7.8 }, { "ship_alarm_gong", 9.0 }, { "ship_alarm_siren", 6.0 }, { "alert_planes", 13.8 }, { "alert_submarine", 15.7 }, { "alert_torpedo", 4.7 }, { "alert_fire", 10.5 }, { "alert_abandon", 12.6 } };

	/** One who listens, 150 m off a ship, and goes with her; with another when she is gone. */
	struct Ear
	{
		ShipAlarm::Watch Watch;
		int By = 0;
		double X = 0.0, Y = 0.0;
		std::map<std::string, int> Heard;
		double Till = -1.0, Rang = 0.0;
		int On = 0;
	};

	std::map<std::string, int> Ever;

	void Play(const std::string& Path, const LandJson::Json& Block)
	{
		const std::string Name = Path.substr(Path.find_last_of('/') + 1);
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(File(Path), Rec, Error) || Rec.Views.size() < 2)
		{
			Check(false, Name + " reads: " + Error);
			return;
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
		const double From = Rec.Views.front().Head.T, To = Rec.Views.back().Head.T, Dt = 1.0 / 30.0;
		std::vector<Ear> Ears;
		std::set<int> Faint;
		int Twice = 0, NoReason = 0;
		double Cost = 0.0, Worst = 0.0;
		long Looks = 0;
		std::map<int, double> FoundAt;
		for (double T = From; T <= To; T += Dt)
		{
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			Show.Advance(T);
			const double Now = T - From;
			if (Ears.empty())
			{
				const size_t Many = Show.Ships().size(), Every = std::max<size_t>(1, Many / 8);
				for (size_t K = 0; K < Many; K += Every)
				{
					Ear One;
					One.Watch.Read(Block, false);
					One.Watch.Dice.Seed(K + 1);
					One.By = Show.Ships()[K].Key;
					Ears.push_back(std::move(One));
				}
			}
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind == SeaShow::FxKind::TrackStart && E.What == "wakeless") Faint.insert(E.Key);
				if (E.Kind == SeaShow::FxKind::Sound && E.What == "sea_asdic_ping") FoundAt[E.Key] = Now;
				for (Ear& One : Ears) SeaAlarm::Hear(E, Show, Now, false, One.Watch);
			}
			Show.Effects.clear(); // (each is told once, as ASeaBattle::PlayEffects empties them)
			for (Ear& One : Ears)
			{
				const SeaShow::ShipOut* By = Show.Ship(One.By);
				if (!By || By->Doing == SeaShow::Fate::Gone)
				{
					double Best = 1e18;
					for (const SeaShow::ShipOut& Ship : Show.Ships())
					{
						const double D = std::hypot(Ship.At.X - One.X, Ship.At.Y - One.Y);
						if (Ship.Doing != SeaShow::Fate::Gone && D < Best) { Best = D; By = &Ship; One.By = Ship.Key; }
					}
				}
				if (By) { One.X = By->At.X + 150.0; One.Y = By->At.Y; }
				if (!One.Watch.Looks(Now)) continue;
				const auto At = std::chrono::steady_clock::now();
				const std::vector<ShipAlarm::Ship> Ships = SeaAlarm::Ships(Show, One.Watch,
					[&One](double X, double Y) { return std::hypot(X - One.X, Y - One.Y, 30.0); }, [](int) { return false; }, [&Faint](int Track) { return Faint.count(Track) != 0; });
				std::vector<ShipAlarm::Cue> Cues;
				std::vector<int> Hush;
				One.Watch.Frame(Now, Ships, Cues, Hush);
				const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - At).count();
				Cost += Ms;
				Worst = std::max(Worst, Ms);
				++Looks;
				for (const int Key : Hush)
					if (Key == One.On && Now < One.Till) { One.Rang -= One.Till - Now; One.Till = Now; }
				for (const ShipAlarm::Cue& Cue : Cues)
				{
					if (!Cue.bAlarm && !Cue.bHull) continue;
					++One.Heard[Cue.bHull ? "hull_groan" : Cue.Take];
					++Ever[Cue.bHull ? "hull_groan" : Cue.Take];
					const ShipAlarm::Ship* Her = nullptr;
					for (const ShipAlarm::Ship& Each : Ships)
						if (Each.Key == Cue.Ship) Her = &Each;
					const bool bReason = Her && (Cue.Take == "alert_torpedo" ? Her->Torpedo <= 25.0 || Her->FaintTorpedo <= 8.0 : Cue.Take == "alert_planes" ? Her->Planes <= 3500.0
						: Cue.Take == "alert_submarine" ? FoundAt.count(Cue.Ship) && Now - FoundAt[Cue.Ship] <= 12.1 && Her->Class != "mv" && Her->Class != "ss" : Cue.Take == "alert_fire" ? Her->bFire
						: Cue.Take == "alert_abandon" || Cue.bHull ? Her->bSinking : true);
					if (!bReason) ++NoReason;
					if (!Cue.bAlarm) continue;
					if (Now < One.Till - 0.05) ++Twice;
					One.On = Cue.Ship;
					One.Till = Now + Long.at(Cue.Take);
					One.Rang += Long.at(Cue.Take);
				}
			}
		}
		Check(Twice == 0, Name + ": two alarms at once, " + std::to_string(Twice) + " times");
		Check(NoReason == 0, Name + ": an alarm for a danger that is not there, " + std::to_string(NoReason) + " times");
		std::map<std::string, int> All;
		double Rang = 0.0, Most = 0.0;
		for (const Ear& One : Ears)
		{
			for (const std::pair<const std::string, int>& Each : One.Heard) All[Each.first] += Each.second;
			Rang += One.Rang;
			Most = std::max(Most, One.Rang);
		}
		const double For = std::max(1.0, To - From), Many = static_cast<double>(std::max<size_t>(1, Ears.size()));
		std::printf("%-34s %4.1f min, %d ears, one rings %2.0f%% of the time (most %2.0f%%), a look %.4f ms (worst %.2f):", Name.c_str(), For / 60.0, static_cast<int>(Ears.size()), 100.0 * Rang / Many / For, 100.0 * Most / For, Cost / static_cast<double>(std::max(1L, Looks)), Worst);
		for (const std::pair<const std::string, int>& Each : All) std::printf(" %s %.1f", Each.first.substr(Each.first.find_last_of('_') + 1).c_str(), Each.second / Many);
		std::printf("  (heard by an ear)\n");
	}
}

int main(int Many, char** Words)
{
	if (Many < 3) return 2;
	std::string Whole, Error;
	LandJson::Json Mix;
	const std::string Folder = std::string(Words[1]) + "/Content/Data/Sound/";
	if (!DeepSound::LayOver(File(Folder + "mix.json"), File(Folder + "mix-alarm.json"), Whole, Error) || !LandJson::Parse(Whole, Mix, Error)) return 2;
	for (int K = 2; K < Many; ++K) Play(Words[K], Mix["shipAlarm"]);
	std::printf("over all: ");
	for (const std::pair<const std::string, int>& Each : Ever) std::printf(" %s %d", Each.first.c_str(), Each.second);
	std::printf("\nsea battles' alarms: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
