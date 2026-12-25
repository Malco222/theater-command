// The sun on the sea under an air battle (AIR-SCENE.md item 167; Battle/AirShine.h, AAirStage::AirShine): M_StageSea's sums for
// how much its water leans and how rough it is between (Tools/build_content.py, build_stage_sea), as the sea was made and as an
// air battle has it, held to what is known of a real sea: the slopes of a 7.5 m/s wind, and a sun's patch that sparkles and is not
// a white sheet when a dive bomber looks down on it.
// Usage: air_shine_test --source <Source/TheaterCommand>
#include "Battle/AirShine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
	bool bFailed = false;
	constexpr double Pi = 3.14159265358979323846;

	void Check(bool bGood, const char* Says)
	{
		std::printf("  %s: %s\n", bGood ? "pass" : "FAIL", Says);
		bFailed = bFailed || !bGood;
	}

	/** The material's numbers: as made (MovingSea with no wind of its own given), and AirShine's over them. */
	struct Sea
	{
		double Chop = 1.0, Ripples = 1.0, Rough = 0.07, RoughFar = 0.22, Far = 6000.0, FarLean = 0.35, Slick = 0.3, Gust = 1.35, SlickGives = 0.7, GustGives = 0.4;
	};
	Sea InTheAir()
	{
		Sea Out;
		Out.Chop = AirShine::Chop; Out.Ripples = AirShine::Ripples; Out.Rough = AirShine::Rough; Out.RoughFar = AirShine::RoughFar;
		Out.Far = AirShine::Far; Out.FarLean = AirShine::FarLean; Out.Slick = AirShine::Slick; Out.Gust = AirShine::Gust;
		Out.SlickGives = AirShine::SlickGives; Out.GustGives = AirShine::GustGives;
		return Out;
	}

	/** The ripples picture's mean square slope (CampaignTextures::MakeWaterBumps, 512 points a side), whole and in each of its
	 * smaller copies: what is left of the waves where a point of the screen takes in 1, 2, 4 ... of the picture's. */
	constexpr double Slopes[10] = { 0.1447, 0.1387, 0.1209, 0.0894, 0.0531, 0.0225, 0.0053, 0.0004, 0.0001, 0.0 };
	double SlopeOf(double Taken)
	{
		const double Level = std::clamp(std::log2(std::max(Taken, 1.0)), 0.0, 8.999);
		const int At = static_cast<int>(Level);
		return Slopes[At] + (Slopes[At + 1] - Slopes[At]) * (Level - At);
	}

	/** What the water does Off metres straight under the eye, in the middling wind (Gust 0 a slick, 1 a gust). */
	struct Water
	{
		double Drawn = 0.0, Between = 0.0, Rough = 0.0, Gives = 0.0;
	};
	Water Under(const Sea& Of, double Off, double Gust)
	{
		// (a point of the Mac's window: 2,881 across some 60 degrees)
		const double Point = Off * 2.0 * std::tan(Pi / 6.0) / 2881.0, Far = std::clamp(Off / Of.Far, 0.0, 1.0), Gusty = 0.45 + 0.95 * Gust;
		struct FRead { double Long, Lean; };
		const FRead Reads[6] = { { 320.0, 0.10 }, { 410.0, 0.08 }, { 64.0, 0.11 * Of.Chop * Gusty }, { 80.0, 0.09 * Of.Chop * Gusty }, { 13.0, 0.08 * Of.Ripples * Gusty }, { 17.0, 0.07 * Of.Ripples * Gusty } };
		Water Out;
		for (const FRead& Read : Reads)
		{
			Out.Drawn += Read.Lean * Read.Lean * SlopeOf(Point / (Read.Long / 512.0));
		}
		const double Kept = 1.0 + (Of.FarLean - 1.0) * Far;
		Out.Drawn *= Kept * Kept;
		Out.Rough = (Of.Rough + (Of.RoughFar - Of.Rough) * Far) * (Of.Slick + (Of.Gust - Of.Slick) * Gust);
		// (the engine squares its roughness, and the square of that is the mean square slope of what it stands for)
		Out.Between = std::pow(Out.Rough, 4.0);
		Out.Gives = 0.08 * (Of.SlickGives + (Of.GustGives - Of.SlickGives) * Gust);
		return Out;
	}

	/** How bright the sun's light (7, the battle's key) comes back from water whose drawn waves lie this far off the sun's mirror, a
	 * slope: 1 is white on the film. */
	double Shine(const Water& Of, double Slope)
	{
		const double Alpha = Of.Rough * Of.Rough, A2 = Alpha * Alpha, Cos2 = 1.0 / (1.0 + Slope * Slope), Down = Cos2 * (A2 - 1.0) + 1.0;
		return 7.0 * A2 / (Pi * Down * Down) * 0.25 * Of.Gives;
	}

	/** Of the water whose level lies Away (a slope) off the sun's mirror: how much is burnt out (over 2), and its brightness. */
	struct Seen
	{
		double Burnt = 0.0, Bright = 0.0;
	};
	Seen Patch(const Water& Of, double Away)
	{
		// (the drawn waves' slopes as they fall: a bell each way, half the mean square along each)
		const double Wide = std::sqrt(0.5 * Of.Drawn);
		constexpr int Steps = 400;
		Seen Out;
		double Sum = 0.0;
		for (int Y = 0; Y < Steps; ++Y)
		{
			for (int X = 0; X < Steps; ++X)
			{
				const double U = (X + 0.5) / Steps * 8.0 - 4.0, V = (Y + 0.5) / Steps * 8.0 - 4.0, Often = std::exp(-0.5 * (U * U + V * V));
				const double Light = Shine(Of, std::hypot(U * Wide - Away, V * Wide));
				Sum += Often;
				Out.Burnt += Light > 2.0 ? Often : 0.0;
				Out.Bright += Often * std::min(Light, 2.0);
			}
		}
		Out.Burnt /= Sum;
		Out.Bright /= Sum;
		return Out;
	}

	std::string Read(const std::string& File)
	{
		std::ifstream In(File);
		std::ostringstream All;
		All << In.rdbuf();
		return All.str();
	}

	void TheScene(const std::string& Root)
	{
		std::printf("== the scene's side\n");
		const std::string Stage = Read(Root + "/Battle/AirStage.cpp"), Battle = Read(Root + "/Battle/AirBattle.cpp"), Fleet = Read(Root + "/Battle/SeaBattle.cpp"), Made = Read(Root + "/../../Tools/build_content.py");
		const size_t At = Stage.find("void AAirStage::AirShine()");
		const std::string Shine = At == std::string::npos ? std::string() : Stage.substr(At, Stage.find("\n}\n", At) - At);
		bool bAll = !Shine.empty();
		for (const char* const Name : { "ChopA", "ChopB", "RippleA", "RippleB", "Roughness", "RoughFar", "FarDepth", "FarLean", "SlickRough", "GustRough", "SlickSpecular", "GustSpecular" })
		{
			// (a number the material does not know by that name is set without a word)
			const std::string Quoted = std::string("\"") + Name + "\"";
			const size_t Sea = Made.find("def build_stage_sea()"), Next = Made.find("\ndef ", Sea);
			const std::string Ink = Sea == std::string::npos ? std::string() : Made.substr(Sea, Next - Sea);
			if (Shine.find("TEXT(" + Quoted + ")") == std::string::npos || (Ink.find("scalar(m, " + Quoted) == std::string::npos && Ink.find("read(" + Quoted) == std::string::npos))
			{
				std::printf("  not on both sides: %s\n", Name);
				bAll = false;
			}
		}
		Check(bAll, "every number it sets is one of the material's");
		const size_t Calls = Battle.find("Stage->AirShine();"), Off = Battle.find("TEXT(\"TheaterAirOldShine\")");
		Check(Calls != std::string::npos && Off != std::string::npos && Off < Calls && Calls - Off < 80, "an air battle asks for it as it raises its stage, but for -TheaterAirOldShine");
		Check(Fleet.find("AirShine") == std::string::npos, "and a sea battle does not: its water is its own");
		// (what the sums above take for the sea as made, held to where it is made)
		bool bAsMade = true;
		for (const char* const Line : { "scalar(m, \"Roughness\", 0.07,", "scalar(m, \"RoughFar\", 0.22,", "scalar(m, \"FarLean\", 0.35,", "scalar(m, \"SlickRough\", 0.3,", "scalar(m, \"GustRough\", 1.35,", "scalar(m, \"SlickSpecular\", 0.7,",
			"scalar(m, \"GustSpecular\", 0.4,", "lerp(m, 0.45, 1.4, gust," })
		{
			bAsMade = bAsMade && Made.find(Line) != std::string::npos;
		}
		for (const char* const Line : { "TEXT(\"SwellA\"), 320.0, 0.0, 8.4, 0.10 }", "TEXT(\"SwellB\"), 410.0, 14.0, 9.5, 0.08 }", "TEXT(\"ChopA\"), 64.0, 25.0, 3.8, 0.11 }", "TEXT(\"ChopB\"), 80.0, -18.0, 4.2, 0.09 }",
			"TEXT(\"RippleA\"), 13.0, -40.0, 1.7, 0.08 }", "TEXT(\"RippleB\"), 17.0, 55.0, 1.9, 0.07 }", "TEXT(\"FarDepth\"), static_cast<float>(6000.0 * WorldPerMetre)" })
		{
			bAsMade = bAsMade && Stage.find(Line) != std::string::npos;
		}
		Check(bAsMade, "the sea as made is what these sums take it for");
	}
}

int main(int Argc, char** Argv)
{
	const Sea Old, New = InTheAir();
	std::printf("== the whole slope of the water, its mean square (a 7.5 m/s wind's is 0.041)\n");
	bool bReal = true, bWas = true;
	for (const double Off : { 100.0, 430.0, 1200.0, 3000.0, 8000.0 })
	{
		const Water Was = Under(Old, Off, 0.65), Now = Under(New, Off, 0.65);
		std::printf("  from %5.0f m: as made %.4f (%.4f of it drawn), in an air battle %.4f (%.4f drawn)\n", Off, Was.Drawn + Was.Between, Was.Drawn, Now.Drawn + Now.Between, Now.Drawn);
		bReal = bReal && Now.Drawn + Now.Between > 0.008 && Now.Drawn + Now.Between < 0.041;
		bWas = bWas && Now.Drawn + Now.Between > 1.5 * (Was.Drawn + Was.Between);
	}
	Check(bReal, "never steeper than a real sea, nor under a fifth of one");
	Check(bWas, "steeper than it was from every height");
	std::printf("== the sun's patch from 430 m over it (a dive bomber's), how much of the water is burnt out\n");
	const Water Was = Under(Old, 430.0, 0.65), Now = Under(New, 430.0, 0.65);
	for (const double Away : { 0.0, 0.05, 0.1, 0.2, 0.3 })
	{
		const Seen A = Patch(Was, Away), B = Patch(Now, Away);
		std::printf("  %4.0f m from its middle: as made %.1f%%, bright %.2f; in an air battle %.1f%%, bright %.2f\n", 2.0 * Away * 430.0, 100.0 * A.Burnt, A.Bright, 100.0 * B.Burnt, B.Bright);
	}
	Check(Patch(Now, 0.0).Burnt < 0.7 * Patch(Was, 0.0).Burnt, "in its middle a third less of the water burnt white");
	Check(Patch(Now, 0.2).Bright > 3.0 * Patch(Was, 0.2).Bright, "and it thins out softly: sparkle where there was none");
	const double Before = Patch(Under(Old, 3000.0, 0.65), 0.0).Bright, After = Patch(Under(New, 3000.0, 0.65), 0.0).Bright;
	std::printf("  its middle from 3,000 m (a bomber's): as made bright %.2f, in an air battle %.2f\n", Before, After);
	Check(After < 0.75 * Before && After > 0.2, "from a bomber's height a gleam, not a white disc");
	if (Argc > 2 && std::string(Argv[1]) == "--source")
	{
		TheScene(Argv[2]);
	}
	std::printf("%s\n", bFailed ? "FAILED" : "all pass");
	return bFailed ? 1 : 0;
}
