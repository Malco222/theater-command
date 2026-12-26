// The effects kit's quicker way (Battle::SetBrisk, Effects/TheaterFxBrisk.inl; the speed thread, 25 December 2026):
// whatever it lays is what the kit lays without it, to the last bit. The kit's own code (Effects/TheaterFxCore), no
// engine, with the game's recipe (Content/Effects/battle-fx.json) and the overlays each kind of battle lays on it.
//
// A made battle on land, one in the air and one at sea are each told, call for call, to two kits, one with SetBrisk and
// one without, and every frame both lay is held to the other: how many puffs, how many were asked for, every point,
// every byte of colour, the filmed fires' pictures and the lamps. The eye goes from close by to far off and turns, so
// the small pieces' six-sided rings, the strips of smoke and what stands off the screen all come by. Then:
//
//   - the same battles with a recipe of 6, 16 and 24 sides a puff (the game's is 12), and one of 7;
//   - with colours written as plain bytes (no SetSrgbBytes), where only the kept rows of the recipe are left of it;
//   - with it switched on and off again in the middle of the battle, as the console may;
//   - with a kit set up a second time.
//
// The time lines say what a frame of each cost. The two kits take turns at going first, so neither has the other's
// warm memory to itself. They are told, not judged: a cloud machine is not the owner's Mac.
//
//     Tools/fx_brisk/run.sh [out folder]
//     fx_brisk_test <battle-fx.json> <folder of the overlays> [land, air or sea: that one alone]
#include "fx_scenes.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace FxScenes;

namespace
{
	enum class Way
	{
		Whole, // (the one with it from the start, the other without)
		PlainBytes, // (and neither with SetSrgbBytes)
		OnAndOff, // (switched every two seconds)
		SetUpTwice, // (told before Setup, and set up again)
	};

	/** Fights a scene with two kits side by side, this share of its length, and holds each frame of the one to the other's. */
	void Fight(const Scene& S, int Sides, Way How, const char* Named, double Share)
	{
		JsonRecipe Fx = With(S.Over);
		Fx.Numbers["game.puff_sides"] = Sides;
		Battle Old, New;
		S.Begin(Old, Fx);
		if (How == Way::SetUpTwice)
		{
			New.SetBrisk(true);
			JsonRecipe Other = With(S.Over);
			Other.Numbers["game.puff_sides"] = Sides + 4;
			S.Begin(New, Other);
			S.Begin(New, Fx); // (the other recipe, and its sides, are gone from here on)
		}
		else
		{
			S.Begin(New, Fx);
			New.SetBrisk(true);
		}
		const bool bGamma = How != Way::PlainBytes;
		Old.SetSrgbBytes(bGamma);
		New.SetSrgbBytes(bGamma);
		const auto TellOld = S.Teller(), TellNew = S.Teller();
		int Frames = 0, Most = 0, FirstBad = -1;
		long long Puffs = 0;
		const char* Unlike = "";
		std::vector<double> MsOld, MsNew;
		for (int No = 1; No * S.Step < S.Seconds * Share && FirstBad < 0; ++No)
		{
			const double Now = No * S.Step;
			TellOld(Old, Now, S.Step);
			TellNew(New, Now, S.Step);
			if (How == Way::OnAndOff && No % 40 == 0)
			{
				New.SetBrisk(!New.Brisk());
			}
			const Battle::View Eye = S.Eye(Now);
			int LaidOld = 0, LaidNew = 0;
			auto Timed = [Now, &Eye](Battle& Kit, int& Laid)
			{
				const auto From = std::chrono::steady_clock::now();
				Laid = Kit.Draw(Now, Eye);
				return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
			};
			if (No % 2 == 0)
			{
				MsOld.push_back(Timed(Old, LaidOld));
				MsNew.push_back(Timed(New, LaidNew));
			}
			else
			{
				MsNew.push_back(Timed(New, LaidNew));
				MsOld.push_back(Timed(Old, LaidOld));
			}
			++Frames;
			Puffs += LaidOld;
			Most = std::max(Most, LaidOld);
			Unlike = UnlikeIn(Old, LaidOld, New, LaidNew, Now);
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
			std::snprintf(Got, sizeof(Got), "%d frames, %d puffs at most", Frames, Most);
		}
		const std::string What = std::string(S.Name) + ", " + std::to_string(Sides) + " sides" + (Named[0] != '\0' ? std::string(", ") + Named : std::string());
		Check(FirstBad < 0 && Most > 200, What + ": the same to the last bit", Got);
		auto Middle = [](std::vector<double> V) { std::sort(V.begin(), V.end()); return V.empty() ? 0.0 : V[V.size() / 2]; };
		std::printf("       time: %.2f ms a frame without, %.2f with (the middle frame; %.0f puffs a frame)\n", Middle(MsOld), Middle(MsNew), Frames > 0 ? static_cast<double>(Puffs) / Frames : 0.0);
	}
}

int main(int Count, char** Args)
{
	if (Count < 3)
	{
		std::printf("fx_brisk_test <battle-fx.json> <folder of the overlays> [land, air or sea]\n");
		return 2;
	}
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	Base = Args[1];
	Overlays = Args[2];
	const std::string Only = Count > 3 ? Args[3] : "";
	for (const Scene& S : { LandScene(), AirScene(), SeaScene() })
	{
		if (!Only.empty() && Only != S.Name)
		{
			continue;
		}
		Fight(S, 12, Way::Whole, "", 1.0);
		for (const int Sides : { 6, 7, 16, 24 })
		{
			Fight(S, Sides, Way::Whole, "", 0.5);
		}
		Fight(S, 12, Way::PlainBytes, "plain bytes", 0.5);
		Fight(S, 12, Way::OnAndOff, "on and off", 0.5);
		Fight(S, 12, Way::SetUpTwice, "set up twice", 0.5);
	}
	std::printf("fx_brisk_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
