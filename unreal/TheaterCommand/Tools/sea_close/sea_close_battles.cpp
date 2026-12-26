// The sea from close by over the recorded sea battles (run.sh --battles): each battle is played through the game's own show
// with its ships carried by the waves (HullSea), and Battle/SeaClose.h is told what the game tells it, heard from beside a
// ship that changes every 20 seconds, as the film's camera goes. Prints how often each kind is heard, and holds that no ear
// is flooded.

#include "Battle/HullSeaRide.h"
#include "Battle/SeaCloseHeard.h"
#include "Battle/SeaFeed.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

namespace
{
	std::string File(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Out;
		Out << In.rdbuf();
		return Out.str();
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("sea_close_battles <project> <recording.json>\n");
		return 2;
	}
	LandJson::Json Mix;
	SeaFeed::Recording Rec;
	std::string Error;
	const std::string Path = Argv[2], Name = Path.substr(Path.find_last_of('/') + 1);
	if (!LandJson::Parse(File(std::string(Argv[1]) + "/Content/Data/Sound/mix-sea-close.json"), Mix, Error) || !SeaFeed::ReadRecording(File(Path), Rec, Error) || Rec.Views.size() < 2)
	{
		std::printf("%s: FAILED to read: %s\n", Name.c_str(), Error.c_str());
		return 1;
	}
	const uint64_t Seed = Rec.Seed ? Rec.Seed : 239;
	SeaShow::Show Show(Seed);
	HullSea::Riders Riders;
	Show.SetField(Rec.Board);
	Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const SeaFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
	};
	TakeNext();
	Riders.Begin(Show.WindSpeed(), std::atan2(Show.Wind().Y, Show.Wind().X), Seed, nullptr);
	Show.SetRider(&Riders);

	SeaClose::Ears Ears;
	Ears.Read(Mix["seaClose"]);
	Ears.Dice.Seed(Seed);
	const double From = Rec.Views.front().Head.T, To = Rec.Views.back().Head.T;
	std::vector<HullSea::Hit> Hits;
	std::vector<SeaClose::Cue> Cues;
	std::vector<double> Begun;
	std::map<std::string, int> Kinds;
	int Strikes = 0, Strong = 0, Splashes = 0;
	size_t Most = 0;
	double Cost = 0.0;
	long Frames = 0;
	for (double T = From; T <= To; T += 1.0 / 30.0)
	{
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		double X = 0.0, Y = -3000.0;
		const double Z = 14.0;
		int LookAt = -1;
		if (!Show.Ships().empty())
		{
			const SeaShow::ShipOut& By = Show.Ships()[static_cast<size_t>((T - From) / 20.0) % Show.Ships().size()];
			X = By.At.X + 70.0;
			Y = By.At.Y + 40.0;
			LookAt = By.Key;
		}
		Show.Eye = SeaShow::Vec(X, Y, Z);
		Riders.Step(T, X, Y, LookAt);
		Show.Advance(T);
		const SeaClose::Metres Off = [&](const SeaClose::Place& At) { return std::hypot(At.X - X, At.Y - Y, At.Z - Z); };
		const double Now = T - From;
		const auto Start = std::chrono::steady_clock::now();
		Cues.clear();
		Riders.TakeHits(Hits);
		const std::vector<SeaClose::Blow> Blows = SeaClose::Blows(Hits, Off);
		for (const SeaClose::Blow& One : Blows)
		{
			Strikes += One.Metres < 160.0;
			Strong += One.Metres < 160.0 && One.Strength >= 0.45;
		}
		Ears.Waves(Now, Blows, Cues);
		for (const SeaShow::Fx& E : Show.Effects)
		{
			Splashes += E.Kind == SeaShow::FxKind::Splash || E.Kind == SeaShow::FxKind::NearMiss;
			SeaClose::Hear(E, Now, true, 1.0, Off, Ears);
		}
		Show.Effects.clear();
		Ears.Sinks(Now, SeaClose::Sinkings(Show, Off), Cues);
		Ears.Due(Now, Cues);
		Cost += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		++Frames;
		for (const SeaClose::Cue& C : Cues)
		{
			Begun.push_back(Now);
			++Kinds[C.Take.substr(0, C.Take.find_last_of('_'))];
		}
		while (!Begun.empty() && Begun.front() < Now - 5.0) Begun.erase(Begun.begin());
		Most = std::max(Most, Begun.size());
	}
	const double Minutes = (To - From) / 60.0;
	std::printf("%-44s %5.1f min, wind %4.1f m/s; within 160 m of the ear %4.1f waves a minute strike, %4.1f of them hard; %d misses; heard a minute:", Name.c_str(), Minutes, Show.WindSpeed(), Strikes / Minutes, Strong / Minutes, Splashes);
	for (const auto& [Kind, Times] : Kinds)
	{
		std::printf(" %s %.1f", Kind.c_str(), Times / Minutes);
	}
	std::printf("; at most %d in 5 s; %.4f ms a picture\n", static_cast<int>(Most), Cost / static_cast<double>(std::max(1L, Frames)));
	if (Most > 12)
	{
		std::printf("%s: FAILED: %d sounds begun within five seconds\n", Name.c_str(), static_cast<int>(Most));
		return 1;
	}
	return 0;
}
