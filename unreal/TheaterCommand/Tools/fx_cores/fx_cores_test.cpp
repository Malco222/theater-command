// The effects kit laid over several cores (Battle::SetRun, tc.Speed.PuffsCores; the speed thread, 26 December 2026):
// whatever it lays is what the kit lays on one core, to the last bit. The kit's own code (Effects/TheaterFxCore), no
// engine, with the game's recipe and the made battles of ../fx_brisk/fx_scenes.h.
//
// Two kits are told the same battle, call for call; one lays its pieces one after another, the other in stretches, by
// four threads or, to be sure that no stretch waits for another's numbers, by one thread from the last stretch to the
// first. Every frame of the one is held to the other's: the puffs, every point, every byte of colour, the filmed
// fires' pictures, the lamps, the smoke's own count. The battles: land, air, sea, and a raid as thick as the owner's
// Mac had it. Each is fought
//
//   - with the kit's quicker way (tc.Speed.BriskPuffs) and without it;
//   - in a room so small that it is full, where the last stretches come out too many and are laid again; on land also
//     from the general's height, where a low piece keeps the ground it asked for when it was first laid;
//   - with the smoke's budget thinning the big smoke, so its sums matter to the next frame;
//   - with the cores given and taken away again, and the filmed fires switched off and on, in the middle of it.
//
// That the threads never write the same place is held by the same battles under the compiler's thread check (run.sh).
// The time lines are told, not judged: a cloud machine is not the owner's Mac.
//
//     Tools/fx_cores/run.sh [out folder]
//     fx_cores_test <battle-fx.json> <folder of the overlays> <land, air, sea or raid> [share of its length, 0 to 1]
#include "../fx_brisk/fx_scenes.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace FxScenes;

namespace
{
	/** Four threads that take jobs as they come, as the engine's own do. */
	class Crew
	{
	public:
		Crew()
		{
			for (int I = 0; I < 3; ++I)
			{
				Hands.emplace_back([this]() { Work(); });
			}
		}
		~Crew()
		{
			{
				const std::lock_guard<std::mutex> Lock(Door);
				bOver = true;
			}
			Come.notify_all();
			for (std::thread& Hand : Hands)
			{
				Hand.join();
			}
		}
		void Do(int InCount, const std::function<void(int)>& InJob)
		{
			{
				const std::lock_guard<std::mutex> Lock(Door);
				Job = &InJob;
				Count = InCount;
				Next = Done = 0;
			}
			Come.notify_all();
			std::unique_lock<std::mutex> Lock(Door);
			Take(Lock);
			Ready.wait(Lock, [this]() { return Done == Count; });
			Job = nullptr;
		}

	private:
		void Take(std::unique_lock<std::mutex>& Lock)
		{
			while (Job && Next < Count)
			{
				const int Mine = Next++;
				const std::function<void(int)>& Is = *Job;
				Lock.unlock();
				Is(Mine);
				Lock.lock();
				if (++Done == Count)
				{
					Ready.notify_all();
				}
			}
		}
		void Work()
		{
			std::unique_lock<std::mutex> Lock(Door);
			while (!bOver)
			{
				Come.wait(Lock, [this]() { return bOver || (Job && Next < Count); });
				Take(Lock);
			}
		}
		std::mutex Door;
		std::condition_variable Come, Ready;
		std::vector<std::thread> Hands;
		const std::function<void(int)>* Job = nullptr;
		int Count = 0, Next = 0, Done = 0;
		bool bOver = false;
	};

	struct Told
	{
		const char* Named;
		bool bBrisk = true, bThreads = true, bOnAndOff = false;
		double Room = 0.0; // (0: the recipe's)
		double Screens = 0.0; // (0: the recipe's: no thinning. Far under what any battle lays, so the few big puffs of a sky are thinned too)
		double Share = 1.0;
		bool bHigh = false; // (seen from a general's height all along, not by the battle's own eyes)
	};

	void Fight(const Scene& S, const Told& How, Crew& Cores, double Length)
	{
		JsonRecipe Fx = With(S.Over);
		if (How.Room > 0.0)
		{
			Fx.Numbers["game.max_puffs"] = How.Room;
		}
		if (How.Screens > 0.0)
		{
			Fx.Numbers["game.smoke_budget.on"] = 1.0;
			Fx.Numbers["game.smoke_budget.thin"] = 1.0;
			Fx.Numbers["game.smoke_budget.screens"] = How.Screens;
			Fx.Numbers["game.smoke_budget.thin_from_px"] = 4.0;
		}
		Battle One, Many;
		// (each Draw that is shared comes here twice: for the stretches, then for those that stand)
		int Shared = 0, Refused = 0, Before = 0;
		const Battle::RunFn Run = [&](int Count, const std::function<void(int)>& Job)
		{
			if (Before == 0)
			{
				++Shared;
				Before = Count;
			}
			else
			{
				Refused += Before - Count;
				Before = 0;
			}
			if (How.bThreads)
			{
				Cores.Do(Count, Job);
				return;
			}
			for (int K = Count - 1; K >= 0; --K)
			{
				Job(K);
			}
		};
		for (Battle* Kit : { &One, &Many })
		{
			S.Begin(*Kit, Fx);
			Kit->SetBrisk(How.bBrisk);
			Kit->SetSrgbBytes(true);
		}
		Many.SetRun(Run);
		const auto TellOne = S.Teller(), TellMany = S.Teller();
		int Frames = 0, Most = 0, FirstBad = -1;
		double Thinned = 0.0;
		const char* Unlike = "";
		std::vector<double> MsOne, MsMany;
		for (int No = 1; No * S.Step < S.Seconds * How.Share * Length && FirstBad < 0; ++No)
		{
			const double Now = No * S.Step;
			TellOne(One, Now, S.Step);
			TellMany(Many, Now, S.Step);
			if (How.bOnAndOff && No % 40 == 0)
			{
				Many.SetRun(Many.HasRun() ? Battle::RunFn() : Run);
			}
			if (How.bOnAndOff && No % 90 == 0)
			{
				for (Battle* Kit : { &One, &Many })
				{
					Kit->SetFilm(No % 180 != 0, No % 180 != 0);
					Kit->SetFilmFires(false, No % 180 != 0);
				}
			}
			const Battle::View Eye = How.bHigh ? Aim(Vec(-250.0, -420.0, 190.0), Vec(0.0, 60.0, 2.0), 70.0) : S.Eye(Now);
			const auto Timed = [Now, &Eye](Battle& Kit, int& Laid)
			{
				const auto From = std::chrono::steady_clock::now();
				Laid = Kit.Draw(Now, Eye);
				return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
			};
			int LaidOne = 0, LaidMany = 0;
			Before = 0; // (a Draw whose first stretch was refused asked once)
			const double MsFirst = No % 2 == 0 ? Timed(One, LaidOne) : 0.0;
			MsMany.push_back(Timed(Many, LaidMany));
			MsOne.push_back(No % 2 == 0 ? MsFirst : Timed(One, LaidOne));
			++Frames;
			Most = std::max(Most, LaidOne);
			Thinned = std::max(Thinned, One.SmokeThinned());
			Unlike = UnlikeIn(One, LaidOne, Many, LaidMany, Now);
			if (Unlike[0] == '\0' && (One.SmokeScreens() != Many.SmokeScreens() || One.SmokeThinned() != Many.SmokeThinned()))
			{
				Unlike = "the smoke's count";
			}
			if (Unlike[0] != '\0')
			{
				FirstBad = No;
			}
		}
		char Got[200];
		if (FirstBad >= 0)
		{
			std::snprintf(Got, sizeof(Got), "unlike in %s, frame %d", Unlike, FirstBad);
		}
		else
		{
			std::snprintf(Got, sizeof(Got), "%d frames, %d of them shared, %d stretches laid again, %d puffs at most", Frames, Shared, Refused, Most);
		}
		// (the kit counts a big puff as two before it knows, so in the air the last places are never all asked for: there
		// no stretch comes out too many)
		const bool bFills = How.Room > 0.0 && (std::string(S.Name) == "land" || std::string(S.Name) == "sea");
		Check(FirstBad < 0 && Shared > Frames / 4 && (Refused > 0 || !bFills) && (Thinned > 0.0 || !(How.Screens > 0.0)), std::string(S.Name) + ", " + How.Named, Got);
		const auto Middle = [](std::vector<double> V) { std::sort(V.begin(), V.end()); return V.empty() ? 0.0 : V[V.size() / 2]; };
		// (the last quarter of the battle, its thickest)
		const auto Late = [&Middle](const std::vector<double>& V) { return Middle(std::vector<double>(V.begin() + static_cast<std::ptrdiff_t>(V.size() * 3 / 4), V.end())); };
		std::printf("       time: %.2f ms a frame on one core, %.2f %s (the last quarter's middle frame)\n", Late(MsOne), Late(MsMany), How.bThreads ? "with four threads" : "in stretches on one");
	}
}

int main(int Count, char** Args)
{
	if (Count < 4)
	{
		std::printf("fx_cores_test <battle-fx.json> <folder of the overlays> <land, air, sea or raid> [share of its length]\n");
		return 2;
	}
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	Base = Args[1];
	Overlays = Args[2];
	const std::string Only = Args[3];
	const double Length = Count > 4 ? std::atof(Args[4]) : 1.0;
	Crew Cores;
	for (const Scene& S : { LandScene(), AirScene(), SeaScene(), RaidScene() })
	{
		if (Only != S.Name)
		{
			continue;
		}
		Fight(S, Told{ "four threads", true, true }, Cores, Length);
		Fight(S, Told{ "four threads, point by point", false, true }, Cores, Length);
		Fight(S, Told{ "from the last stretch to the first", true, false }, Cores, Length);
		Fight(S, Told{ "a room that is full", true, false, false, 500.0 }, Cores, Length);
		Fight(S, Told{ "a room that is full, four threads", false, true, false, 900.0 }, Cores, Length);
		if (Only == "land")
		{
			// (from up there a low piece asks for the ground under it, once, when it is first laid: a stretch that came
			// out too many must not have asked for it. 26 December: one puff of 900 stood a quarter of a millimeter off)
			for (const double Room : { 700.0, 900.0, 1100.0 })
			{
				Fight(S, Told{ "a room that is full, from the general's height", true, true, false, Room, 0.0, 1.0, true }, Cores, Length);
			}
		}
		Fight(S, Told{ "the smoke thinned", true, true, false, 0.0, 0.0002 }, Cores, Length);
		Fight(S, Told{ "on and off", true, true, true }, Cores, Length);
	}
	std::printf("fx_cores_test, %s: %d checks, %d failed\n", Only.c_str(), Checks, Failed);
	return Failed == 0 && Checks > 0 ? 0 : 1;
}
